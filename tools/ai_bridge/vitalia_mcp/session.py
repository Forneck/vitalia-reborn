"""Game sessions: login / character creation state machine and command pacing."""

from __future__ import annotations

import asyncio
import contextlib
import json
import os
import re
import secrets
import stat
import tempfile
import time
import uuid
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any

from .telnet import TelnetClient

CLASSES = {
    "clerigo": "C", "ladrao": "L", "guerreiro": "G", "mago": "M",
    "druida": "D", "bardo": "B", "ranger": "R",
}
HOMETOWNS = {"midgaard": "1", "nova thalos": "2", "thewster": "3", "bhogavati": "4"}
SEXES = {"m": "M", "masculino": "M", "male": "M", "f": "F", "feminino": "F", "female": "F"}

# Prompts sent by the server during login (see src/interpreter.c nanny()).
P_NAME = r"(Personagem|Nome)\s*:"
P_BRIDGE_OK = r"AIBRIDGE OK"
P_BRIDGE_FAIL = r"AIBRIDGE FAIL"
P_PASSWORD = r"Senha\s*:"
P_NAME_CONFIRM = r"O nome est. correto"
P_INVALID_NAME = r"Nome invalido"
P_NEW_PASSWORD = r"Digite uma senha"
P_CONFIRM_PASSWORD = r"Digite novamente a senha"
P_SEX = r"Qual o seu sexo"
P_CLASS = r"\nClasse\s*:"
P_HOMETOWN = r"4\)\s*Bhogavati"
P_PRESS_ENTER = r"APERTE ENTER"
P_MENU = r"\[0\]\s*Deixar este mundo"
P_WRONG_PASSWORD = r"Senha incorreta"
P_DENIED = r"(Desculpe-me|nao tem permissao|restrito)"
P_RECONNECT = r"Reconectando"

MAX_COMMAND_LENGTH = 256


class BridgeError(Exception):
    pass


@dataclass
class Settings:
    host: str = "127.0.0.1"
    port: int = 4000
    key: str = ""
    credentials_file: Path = Path("~/.vitalia_ai_bridge/credentials.json").expanduser()
    commands_per_second: float = 2.0
    burst: int = 4
    max_sessions: int = 8
    max_buffer_chars: int = 200_000

    @classmethod
    def from_env(cls) -> "Settings":
        key = os.environ.get("VITALIA_AIBRIDGE_KEY", "")
        key_file = os.environ.get("VITALIA_AIBRIDGE_KEY_FILE")
        if not key and key_file:
            key = Path(key_file).expanduser().read_text(encoding="utf-8").splitlines()[0].strip()
        return cls(
            host=os.environ.get("VITALIA_HOST", "127.0.0.1"),
            port=int(os.environ.get("VITALIA_PORT", "4000")),
            key=key,
            credentials_file=Path(
                os.environ.get("VITALIA_CREDENTIALS_FILE", "~/.vitalia_ai_bridge/credentials.json")
            ).expanduser(),
            commands_per_second=float(os.environ.get("VITALIA_COMMANDS_PER_SECOND", "2")),
            burst=int(os.environ.get("VITALIA_COMMAND_BURST", "4")),
            max_sessions=int(os.environ.get("VITALIA_MAX_SESSIONS", "8")),
        )


class CredentialStore:
    """Character passwords kept on the bridge host (file mode 0600), never returned to agents."""

    def __init__(self, path: Path) -> None:
        self.path = path

    def _load(self) -> dict[str, str]:
        if not self.path.exists():
            return {}
        return json.loads(self.path.read_text(encoding="utf-8"))

    def get(self, name: str) -> str | None:
        return self._load().get(name.lower())

    def put(self, name: str, password: str) -> None:
        data = self._load()
        data[name.lower()] = password
        self.path.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
        fd, tmp_name = tempfile.mkstemp(dir=self.path.parent, prefix=".creds-", suffix=".tmp")
        try:  # mkstemp creates the file exclusively with mode 0600 before any secret is written
            with os.fdopen(fd, "w", encoding="utf-8") as fh:
                json.dump(data, fh, indent=2)
            os.chmod(tmp_name, stat.S_IRUSR | stat.S_IWUSR)
            os.replace(tmp_name, self.path)
        except BaseException:
            with contextlib.suppress(OSError):
                os.unlink(tmp_name)
            raise

    def names(self) -> list[str]:
        return sorted(self._load())


class TokenBucket:
    def __init__(self, rate: float, burst: int) -> None:
        self.rate = rate
        self.capacity = float(burst)
        self.tokens = float(burst)
        self.updated = time.monotonic()

    async def acquire(self) -> None:
        while True:
            now = time.monotonic()
            self.tokens = min(self.capacity, self.tokens + (now - self.updated) * self.rate)
            self.updated = now
            if self.tokens >= 1:
                self.tokens -= 1
                return
            await asyncio.sleep((1 - self.tokens) / self.rate)


def sanitize_command(command: str) -> str:
    if "\n" in command or "\r" in command:
        raise BridgeError("Envie um comando por vez (sem quebras de linha).")
    command = "".join(ch for ch in command if ch.isprintable())
    if len(command) > MAX_COMMAND_LENGTH:
        raise BridgeError(f"Comando maior que {MAX_COMMAND_LENGTH} caracteres.")
    if command.lstrip().lower().startswith("@aibridge"):
        raise BridgeError("Comando reservado.")
    return command


def validate_name(name: str) -> str:
    name = name.strip()
    if not re.fullmatch(r"[A-Za-z]{2,20}", name):
        raise BridgeError("Nome deve ter de 2 a 20 letras sem acento, sem espaços.")
    return name.capitalize()


@dataclass
class GameSession:
    id: str
    name: str
    client: TelnetClient
    bucket: TokenBucket
    created: float = field(default_factory=time.time)
    lock: asyncio.Lock = field(default_factory=asyncio.Lock)

    def status(self) -> dict[str, Any]:
        return {
            "session_id": self.id,
            "character": self.name,
            "connected": not self.client.closed,
            "msdp": self.client.msdp,
            "gmcp": self.client.gmcp,
        }


class SessionManager:
    def __init__(self, settings: Settings) -> None:
        self.settings = settings
        self.credentials = CredentialStore(settings.credentials_file)
        self.sessions: dict[str, GameSession] = {}
        self._opening = 0  # connections being authenticated/logged in, counted against max_sessions

    @contextlib.asynccontextmanager
    async def _slot(self):
        """Reserve a session slot synchronously (before any await) and release it afterwards."""
        active = sum(1 for s in self.sessions.values() if not s.client.closed)
        if active + self._opening >= self.settings.max_sessions:
            raise BridgeError("Limite de sessões simultâneas da ponte atingido.")
        self._opening += 1
        try:
            yield
        finally:
            self._opening -= 1

    # -- helpers ---------------------------------------------------------
    def get(self, session_id: str) -> GameSession:
        sess = self.sessions.get(session_id)
        if not sess:
            raise BridgeError("Sessão desconhecida. Faça login de novo.")
        if sess.client.closed:
            self.sessions.pop(session_id, None)
            raise BridgeError("A conexão com o jogo foi encerrada. Faça login de novo.")
        return sess

    async def _open(self) -> TelnetClient:
        if not self.settings.key:
            raise BridgeError("Ponte sem chave: defina VITALIA_AIBRIDGE_KEY ou VITALIA_AIBRIDGE_KEY_FILE.")
        client = TelnetClient(self.settings.host, self.settings.port, self.settings.max_buffer_chars)
        await client.connect()
        idx, text = await client.wait_for([P_NAME], timeout=20)
        if idx < 0:
            await client.close()
            raise BridgeError("O servidor não mostrou o prompt de nome.")
        await client.send_line(f"@aibridge {self.settings.key}")
        idx, text = await client.wait_for([P_BRIDGE_OK, P_BRIDGE_FAIL], timeout=10)
        if idx != 0:
            await client.close()
            raise BridgeError("O servidor recusou a autenticação da ponte (chave diferente ou ponte desativada).")
        return client

    async def _enter_game(self, client: TelnetClient, name: str) -> tuple[GameSession, str]:
        idx, text = await client.wait_for([P_MENU], timeout=10)
        if idx < 0:
            await client.close()
            raise BridgeError("Menu principal não apareceu.\n" + text[-500:])
        await client.send_line("1")
        await client.wait_quiet(0.5, 4.0)
        intro = client.take_text()
        return self._register(client, name), intro

    def _register(self, client: TelnetClient, name: str) -> GameSession:
        sess = GameSession(
            id=uuid.uuid4().hex,
            name=name,
            client=client,
            bucket=TokenBucket(self.settings.commands_per_second, self.settings.burst),
        )
        self.sessions[sess.id] = sess
        return sess

    async def _leave_menu(self, session_id: str, sess: GameSession) -> None:
        """The character is back at the main menu: leave the game and close the session.

        The bridge never forwards agent input to the menu (where it could delete the
        character or change the password)."""
        self.sessions.pop(session_id, None)
        with contextlib.suppress(ConnectionError, OSError):
            await sess.client.send_line("0")
            await sess.client.wait_quiet(0.3, 2.0)
        await sess.client.close()

    @staticmethod
    async def _step(client: TelnetClient, line: str, expect: list[str], error: str, timeout: float = 10) -> int:
        await client.send_line(line)
        idx, text = await client.wait_for(expect, timeout=timeout)
        if idx < 0:
            await client.close()
            raise BridgeError(f"{error}\n{text[-500:]}")
        return idx

    # -- public API ------------------------------------------------------
    async def create_character(self, name: str, sex: str, char_class: str, hometown: str) -> tuple[GameSession, str]:
        async with self._slot():
            return await self._create_character(name, sex, char_class, hometown)

    async def _create_character(self, name: str, sex: str, char_class: str, hometown: str) -> tuple[GameSession, str]:
        name = validate_name(name)
        sex_c = SEXES.get(sex.strip().lower())
        class_c = CLASSES.get(char_class.strip().lower().replace("é", "e").replace("ã", "a"))
        town_c = HOMETOWNS.get(hometown.strip().lower())
        if not sex_c:
            raise BridgeError("Sexo deve ser M ou F.")
        if not class_c:
            raise BridgeError("Classe inválida. Opções: " + ", ".join(CLASSES))
        if not town_c:
            raise BridgeError("Cidade natal inválida. Opções: " + ", ".join(HOMETOWNS))
        if self.credentials.get(name):
            raise BridgeError("A ponte já tem esse personagem; use login.")

        password = secrets.token_urlsafe(9)[:10]
        client = await self._open()
        await client.send_line(name)
        idx, text = await client.wait_for([P_NAME_CONFIRM, P_PASSWORD, P_INVALID_NAME, P_DENIED], timeout=10)
        if idx != 0:
            await client.close()
            if idx == 1:
                raise BridgeError("Esse nome já pertence a um personagem existente.")
            raise BridgeError("Nome recusado pelo servidor.\n" + text[-300:])
        await self._step(client, "S", [P_NEW_PASSWORD], "Servidor não pediu senha (criação bloqueada?).")
        await self._step(client, password, [P_CONFIRM_PASSWORD], "Senha recusada.")
        await self._step(client, password, [P_SEX], "Confirmação de senha falhou.")
        await self._step(client, sex_c, [P_CLASS], "Sexo recusado.")
        await self._step(client, class_c, [P_HOMETOWN], "Classe recusada.")
        await self._step(client, town_c, [P_PRESS_ENTER], "Cidade natal recusada.")
        self.credentials.put(name, password)
        await client.send_line("")
        return await self._enter_game(client, name)

    async def login(self, name: str) -> tuple[GameSession, str]:
        async with self._slot():
            return await self._login(name)

    async def _login(self, name: str) -> tuple[GameSession, str]:
        name = validate_name(name)
        password = self.credentials.get(name)
        if not password:
            raise BridgeError("A ponte não tem credenciais desse personagem. Crie-o com create_character.")
        for sess in list(self.sessions.values()):
            if sess.name == name and not sess.client.closed:
                raise BridgeError(f"Já existe sessão aberta para {name}: {sess.id}")
        client = await self._open()
        idx = await self._step(client, name, [P_PASSWORD, P_NAME_CONFIRM, P_INVALID_NAME], "Nome não aceito.")
        if idx != 0:
            await client.close()
            raise BridgeError("Personagem não existe no servidor.")
        await client.send_line(password)
        idx, text = await client.wait_for([P_PRESS_ENTER, P_RECONNECT, P_WRONG_PASSWORD, P_DENIED], timeout=10)
        if idx == 1:
            # character was still in the world (link-dead): the server reconnects straight into play
            return self._register(client, name), text
        if idx != 0:
            await client.close()
            raise BridgeError("Login recusado pelo servidor.")
        await client.send_line("")
        return await self._enter_game(client, name)

    async def command(self, session_id: str, command: str, wait: float = 3.0) -> str:
        sess = self.get(session_id)
        command = sanitize_command(command)
        if command.split()[:1] and command.split()[0].lower() == "quit":
            raise BridgeError("Use a ferramenta logout para sair do jogo.")
        async with sess.lock:
            await sess.bucket.acquire()
            pending = sess.client.take_text()
            await sess.client.send_line(command)
            await sess.client.wait_quiet(0.4, max(0.5, min(wait, 10.0)))
            out = sess.client.take_text()
            at_menu = re.search(P_MENU, out) is not None
            if at_menu:
                await self._leave_menu(session_id, sess)
        if pending.strip():
            out = "[antes do comando]\n" + pending + "\n[resposta]\n" + out
        if at_menu:
            out += "\n[ponte] O personagem saiu do jogo; a sessão foi encerrada. Use login para voltar."
        return out[-self.settings.max_buffer_chars :]

    async def read(self, session_id: str, wait: float = 0.0) -> str:
        sess = self.get(session_id)
        async with sess.lock:
            if wait > 0 and not sess.client.peek_text():
                await sess.client.wait_quiet(min(wait, 30.0), min(wait, 30.0))
            out = sess.client.take_text()
            if re.search(P_MENU, out):
                await self._leave_menu(session_id, sess)
                out += "\n[ponte] O personagem saiu do jogo; a sessão foi encerrada. Use login para voltar."
        return out[-self.settings.max_buffer_chars :]

    async def logout(self, session_id: str) -> str:
        sess = self.sessions.pop(session_id, None)
        if not sess:
            raise BridgeError("Sessão desconhecida.")
        client = sess.client
        out = ""
        try:
            if not client.closed:
                async with sess.lock:
                    client.take_text()
                    await client.send_line("quit")
                    idx, out = await client.wait_for([P_MENU, r"lutando pela sua vida"], timeout=8)
                    if idx == 0:
                        await client.send_line("0")
                        await client.wait_quiet(0.3, 2.0)
                    elif idx == 1:
                        self.sessions[session_id] = sess  # keep it: cannot quit mid-fight
                        raise BridgeError("Não dá para sair durante uma luta. Fuja ou termine a luta antes.")
        finally:
            if session_id not in self.sessions:
                await client.close()
        return out

    async def close_all(self) -> None:
        for sid in list(self.sessions):
            try:
                await self.logout(sid)
            except BridgeError:
                await self.sessions.pop(sid).client.close()
