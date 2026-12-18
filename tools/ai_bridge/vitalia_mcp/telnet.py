"""Minimal asyncio telnet client for Vitalia Reborn.

Handles the option negotiation the server performs at connect time (TTYPE,
GMCP, MSDP, MCCP, MXP, ECHO, ...), refuses compression and markup, keeps GMCP
and MSDP enabled so the server reports structured character state, and turns
the remaining byte stream into plain text (ANSI escape codes removed).
"""

from __future__ import annotations

import asyncio
import json
import re
from typing import Any, Callable

# Telnet bytes
IAC, DONT, DO, WONT, WILL, SB, SE = 255, 254, 253, 252, 251, 250, 240
NOP, GA, EOR = 241, 249, 239

# Options
OPT_ECHO = 1
OPT_SGA = 3
OPT_TTYPE = 24
OPT_EOR = 25
OPT_NAWS = 31
OPT_CHARSET = 42
OPT_MSDP = 69
OPT_MSSP = 70
OPT_MCCP2 = 86
OPT_MCCP3 = 87
OPT_MSP = 90
OPT_MXP = 91
OPT_ATCP = 200
OPT_GMCP = 201

TTYPE_IS, TTYPE_SEND = 0, 1
MSDP_VAR, MSDP_VAL, MSDP_TABLE_OPEN, MSDP_TABLE_CLOSE, MSDP_ARRAY_OPEN, MSDP_ARRAY_CLOSE = 1, 2, 3, 4, 5, 6

CLIENT_NAME = "VitaliaAIBridge"
# MTTS (https://tintin.mudhalla.net/protocols/mtts/): reply list for successive TTYPE
# requests. 5 = ANSI (1) + UTF-8 (4), so the server keeps accents instead of
# converting them to ASCII.
TTYPE_REPLIES = [CLIENT_NAME, "ANSI", "MTTS 5"]

# Server options we accept (server says WILL, we say DO).
ACCEPT_WILL = {OPT_GMCP, OPT_MSDP, OPT_SGA, OPT_ECHO, OPT_EOR}
# Options we agree to perform (server says DO, we say WILL).
ACCEPT_DO = {OPT_TTYPE}

MSDP_REPORT = [
    "CHARACTER_NAME", "LEVEL", "CLASS", "ALIGNMENT", "EXPERIENCE", "EXPERIENCE_TNL",
    "HEALTH", "HEALTH_MAX", "MANA", "MANA_MAX", "MOVEMENT", "MOVEMENT_MAX",
    "MONEY", "HUNGER", "THIRST", "AC", "WIMPY", "PRACTICE",
    "OPPONENT_NAME", "OPPONENT_HEALTH", "OPPONENT_HEALTH_MAX", "OPPONENT_LEVEL",
    "ROOM_NAME", "ROOM_VNUM", "ROOM_EXITS", "ROOM_TERRAIN", "AREA_NAME", "ZONE_NAME",
    "WORLD_TIME", "FOLLOWING", "AFFECTS",
]

_ANSI_RE = re.compile(r"\x1b\[[0-9;?]*[A-Za-z]|\x1b[()][A-Za-z0-9]|\x1b[=>]")
_CTRL_RE = re.compile(r"[\x00-\x08\x0b\x0c\x0e-\x1f\x7f]")


def strip_ansi(text: str) -> str:
    """Remove ANSI escapes and stray control characters, normalise newlines."""
    text = _ANSI_RE.sub("", text)
    text = text.replace("\r\n", "\n").replace("\n\r", "\n").replace("\r", "")
    return _CTRL_RE.sub("", text)


_ESC_COMPLETE_RE = re.compile(r"\x1b(\[[0-9;?]*[A-Za-z]|[()][A-Za-z0-9]|[=>])")


def split_incomplete_escape(text: str) -> tuple[str, str]:
    """Split off a trailing ANSI escape that is still incomplete (cut between TCP reads)."""
    pos = text.rfind("\x1b")
    if pos < 0 or len(text) - pos > 32:
        return text, ""
    if _ESC_COMPLETE_RE.match(text, pos):
        return text, ""
    return text[:pos], text[pos:]


def parse_msdp(data: bytes) -> dict[str, Any]:
    """Parse an MSDP subnegotiation payload into a dict (tables and arrays nested)."""
    pos = 0

    def read_string() -> str:
        nonlocal pos
        start = pos
        while pos < len(data) and data[pos] > MSDP_ARRAY_CLOSE:
            pos += 1
        return data[start:pos].decode("utf-8", "replace")

    def read_value() -> Any:
        nonlocal pos
        if pos < len(data) and data[pos] == MSDP_TABLE_OPEN:
            pos += 1
            table: dict[str, Any] = {}
            while pos < len(data) and data[pos] != MSDP_TABLE_CLOSE:
                if data[pos] == MSDP_VAR:
                    pos += 1
                    key = read_string()
                    value: Any = ""
                    if pos < len(data) and data[pos] == MSDP_VAL:
                        pos += 1
                        value = read_value()
                    table[key] = value
                else:
                    pos += 1
            pos += 1
            return table
        if pos < len(data) and data[pos] == MSDP_ARRAY_OPEN:
            pos += 1
            items: list[Any] = []
            while pos < len(data) and data[pos] != MSDP_ARRAY_CLOSE:
                if data[pos] == MSDP_VAL:
                    pos += 1
                    items.append(read_value())
                else:
                    pos += 1
            pos += 1
            return items
        return read_string()

    result: dict[str, Any] = {}
    while pos < len(data):
        if data[pos] == MSDP_VAR:
            pos += 1
            name = read_string()
            values = []
            while pos < len(data) and data[pos] == MSDP_VAL:
                pos += 1
                values.append(read_value())
            result[name] = values[0] if len(values) == 1 else (values or "")
        else:
            pos += 1
    return result


def build_msdp(name: str, *values: str) -> bytes:
    out = bytes([MSDP_VAR]) + name.encode()
    for v in values:
        out += bytes([MSDP_VAL]) + v.encode()
    return out


class TelnetProtocolParser:
    """Incremental IAC parser. Feed raw bytes, get text bytes back.

    Negotiation replies are passed to ``send`` and subnegotiations are
    dispatched to ``on_gmcp`` / ``on_msdp``.
    """

    def __init__(
        self,
        send: Callable[[bytes], None],
        on_gmcp: Callable[[str, Any], None] | None = None,
        on_msdp: Callable[[dict[str, Any]], None] | None = None,
        on_echo: Callable[[bool], None] | None = None,
    ) -> None:
        self._send = send
        self._on_gmcp = on_gmcp
        self._on_msdp = on_msdp
        self._on_echo = on_echo
        self._state = "data"
        self._cmd = 0
        self._sb: bytearray = bytearray()
        self._enabled_remote: set[int] = set()  # options server performs (we said DO)
        self._enabled_local: set[int] = set()  # options we perform (we said WILL)
        self._refused: set[tuple[int, int]] = set()
        self._ttype_index = 0
        self.msdp_ready = False

    # -- negotiation -----------------------------------------------------
    def _reply(self, verb: int, opt: int) -> None:
        self._send(bytes([IAC, verb, opt]))

    def _handle_command(self, cmd: int, opt: int) -> None:
        if cmd == WILL:
            if opt in ACCEPT_WILL:
                if opt not in self._enabled_remote:
                    self._enabled_remote.add(opt)
                    self._reply(DO, opt)
                if opt == OPT_MSDP:
                    # Re-announced after a copyover: REPORT subscriptions are lost, ask again.
                    self._request_msdp()
                if opt == OPT_ECHO and self._on_echo:
                    self._on_echo(False)  # server echoes -> hidden input (password)
            elif (WILL, opt) not in self._refused:
                self._refused.add((WILL, opt))
                self._reply(DONT, opt)
        elif cmd == WONT:
            if opt in self._enabled_remote:
                self._enabled_remote.discard(opt)
                self._reply(DONT, opt)
            if opt == OPT_ECHO and self._on_echo:
                self._on_echo(True)
        elif cmd == DO:
            if opt in ACCEPT_DO:
                if opt not in self._enabled_local:
                    self._enabled_local.add(opt)
                    self._reply(WILL, opt)
            elif (DO, opt) not in self._refused:
                self._refused.add((DO, opt))
                self._reply(WONT, opt)
        elif cmd == DONT:
            if opt in self._enabled_local:
                self._enabled_local.discard(opt)
                self._reply(WONT, opt)

    def _request_msdp(self) -> None:
        payload = build_msdp("REPORT", *MSDP_REPORT)
        self._send(bytes([IAC, SB, OPT_MSDP]) + payload + bytes([IAC, SE]))
        self.msdp_ready = True

    def _handle_sb(self, data: bytes) -> None:
        if not data:
            return
        opt, body = data[0], data[1:]
        if opt == OPT_TTYPE and body[:1] == bytes([TTYPE_SEND]):
            reply = TTYPE_REPLIES[min(self._ttype_index, len(TTYPE_REPLIES) - 1)]
            self._ttype_index += 1
            self._send(bytes([IAC, SB, OPT_TTYPE, TTYPE_IS]) + reply.encode() + bytes([IAC, SE]))
        elif opt == OPT_GMCP and self._on_gmcp:
            text = body.decode("utf-8", "replace")
            package, _, payload = text.partition(" ")
            try:
                value: Any = json.loads(payload) if payload.strip() else None
            except json.JSONDecodeError:
                value = payload
            self._on_gmcp(package, value)
        elif opt == OPT_MSDP and self._on_msdp:
            self._on_msdp(parse_msdp(body))

    # -- byte stream -----------------------------------------------------
    def feed(self, data: bytes) -> bytes:
        out = bytearray()
        for b in data:
            st = self._state
            if st == "data":
                if b == IAC:
                    self._state = "iac"
                else:
                    out.append(b)
            elif st == "iac":
                if b == IAC:
                    out.append(IAC)
                    self._state = "data"
                elif b in (WILL, WONT, DO, DONT):
                    self._cmd = b
                    self._state = "opt"
                elif b == SB:
                    self._sb = bytearray()
                    self._state = "sb"
                else:  # GA, NOP, EOR, ... -> treat GA/EOR as prompt boundary
                    if b in (GA, EOR):
                        out.extend(b"\n")
                    self._state = "data"
            elif st == "opt":
                self._handle_command(self._cmd, b)
                self._state = "data"
            elif st == "sb":
                if b == IAC:
                    self._state = "sb_iac"
                else:
                    self._sb.append(b)
            elif st == "sb_iac":
                if b == SE:
                    self._handle_sb(bytes(self._sb))
                    self._state = "data"
                else:
                    if b == IAC:
                        self._sb.append(IAC)
                    self._state = "sb"
        return bytes(out)


class TelnetClient:
    """Async telnet connection that buffers decoded text."""

    def __init__(self, host: str, port: int, max_buffer_chars: int = 200_000) -> None:
        self.host = host
        self.port = port
        self.max_buffer_chars = max_buffer_chars
        self._ansi_tail = ""
        self.reader: asyncio.StreamReader | None = None
        self.writer: asyncio.StreamWriter | None = None
        self.gmcp: dict[str, Any] = {}
        self.msdp: dict[str, Any] = {}
        self._text = ""
        self._text_event = asyncio.Event()
        self._closed = asyncio.Event()
        self._reader_task: asyncio.Task | None = None
        self._decoder_tail = b""
        self.parser = TelnetProtocolParser(
            self._raw_send, on_gmcp=self._on_gmcp, on_msdp=self._on_msdp
        )

    @property
    def closed(self) -> bool:
        return self._closed.is_set()

    async def connect(self, timeout: float = 10.0) -> None:
        self.reader, self.writer = await asyncio.wait_for(
            asyncio.open_connection(self.host, self.port), timeout
        )
        self._reader_task = asyncio.create_task(self._read_loop())

    def _raw_send(self, data: bytes) -> None:
        if self.writer and not self.writer.is_closing():
            self.writer.write(data)

    def _on_gmcp(self, package: str, value: Any) -> None:
        self.gmcp[package] = value

    def _on_msdp(self, values: dict[str, Any]) -> None:
        self.msdp.update(values)

    async def _read_loop(self) -> None:
        assert self.reader
        try:
            while True:
                chunk = await self.reader.read(65536)
                if not chunk:
                    break
                data = self._decoder_tail + self.parser.feed(chunk)
                # keep an incomplete trailing UTF-8 sequence for the next chunk
                cut = len(data)
                for i in range(1, min(4, len(data)) + 1):
                    byte = data[-i]
                    if byte & 0xC0 == 0x80:
                        continue
                    if byte & 0x80:
                        need = 2 if byte & 0xE0 == 0xC0 else 3 if byte & 0xF0 == 0xE0 else 4
                        if need > i:
                            cut = len(data) - i
                    break
                self._decoder_tail = data[cut:]
                text = self._ansi_tail + data[:cut].decode("utf-8", "replace")
                text, self._ansi_tail = split_incomplete_escape(text)
                if text:
                    self._text += strip_ansi(text)
                    if len(self._text) > self.max_buffer_chars:
                        # keep the newest output; agents that never read must not grow memory forever
                        self._text = self._text[-self.max_buffer_chars :]
                    self._text_event.set()
        except (ConnectionError, asyncio.IncompleteReadError, OSError):
            pass
        finally:
            self._closed.set()
            self._text_event.set()

    async def send_line(self, line: str) -> None:
        if self.closed or not self.writer:
            raise ConnectionError("connection closed")
        data = line.encode("utf-8").replace(bytes([IAC]), bytes([IAC, IAC]))
        self.writer.write(data + b"\r\n")
        await self.writer.drain()

    def take_text(self) -> str:
        text, self._text = self._text, ""
        self._text_event.clear()
        return text

    def peek_text(self) -> str:
        return self._text

    async def wait_quiet(self, quiet: float = 0.4, maximum: float = 3.0) -> None:
        """Wait until no new text arrived for ``quiet`` seconds (or ``maximum`` elapsed)."""
        loop = asyncio.get_running_loop()
        deadline = loop.time() + maximum
        while not self.closed:
            self._text_event.clear()
            remaining = deadline - loop.time()
            if remaining <= 0:
                return
            try:
                await asyncio.wait_for(self._text_event.wait(), min(quiet, remaining))
            except asyncio.TimeoutError:
                return

    async def wait_for(self, patterns: list[str], timeout: float = 10.0) -> tuple[int, str]:
        """Wait until buffered text matches one of the regex ``patterns``.

        Returns (index of matching pattern, consumed text). Index is -1 on
        timeout or closed connection.
        """
        regexes = [re.compile(p, re.IGNORECASE) for p in patterns]
        loop = asyncio.get_running_loop()
        deadline = loop.time() + timeout
        while True:
            for i, rx in enumerate(regexes):
                if rx.search(self._text):
                    await self.wait_quiet(0.2, 1.0)
                    return i, self.take_text()
            remaining = deadline - loop.time()
            if remaining <= 0 or self.closed:
                return -1, self.take_text()
            self._text_event.clear()
            try:
                await asyncio.wait_for(self._text_event.wait(), remaining)
            except asyncio.TimeoutError:
                pass

    async def close(self) -> None:
        if self.writer:
            try:
                self.writer.close()
                await self.writer.wait_closed()
            except (ConnectionError, OSError):
                pass
        if self._reader_task:
            self._reader_task.cancel()
        self._closed.set()
