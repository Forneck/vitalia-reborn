import asyncio

import pytest

from vitalia_mcp.session import BridgeError, CredentialStore, TokenBucket, sanitize_command, validate_name
from vitalia_mcp.telnet import (
    DO, DONT, IAC, OPT_GMCP, OPT_MCCP2, OPT_MSDP, OPT_TTYPE, SB, SE, WILL, WONT,
    TelnetProtocolParser, build_msdp, parse_msdp, strip_ansi,
)


def make_parser():
    sent, gmcp, msdp = [], {}, {}
    p = TelnetProtocolParser(
        sent.append,
        on_gmcp=lambda k, v: gmcp.__setitem__(k, v),
        on_msdp=msdp.update,
    )
    return p, sent, gmcp, msdp


def test_text_passes_through_and_iac_iac_unescaped():
    p, sent, _, _ = make_parser()
    assert p.feed(b"Ol\xc3\xa1 " + bytes([IAC, IAC]) + b"!") == "Olá ".encode() + bytes([IAC]) + b"!"
    assert sent == []


def test_accepts_gmcp_msdp_refuses_mccp():
    p, sent, _, _ = make_parser()
    p.feed(bytes([IAC, WILL, OPT_GMCP, IAC, WILL, OPT_MCCP2, IAC, WILL, OPT_MSDP]))
    assert bytes([IAC, DO, OPT_GMCP]) in sent
    assert bytes([IAC, DONT, OPT_MCCP2]) in sent
    assert bytes([IAC, DO, OPT_MSDP]) in sent
    # MSDP REPORT request follows DO MSDP
    assert any(s.startswith(bytes([IAC, SB, OPT_MSDP])) and b"REPORT" in s for s in sent)


def test_negotiation_does_not_loop():
    p, sent, _, _ = make_parser()
    p.feed(bytes([IAC, WILL, OPT_MCCP2]) * 3)
    assert sent.count(bytes([IAC, DONT, OPT_MCCP2])) == 1


def test_ttype_cycles_to_mtts_utf8():
    p, sent, _, _ = make_parser()
    p.feed(bytes([IAC, DO, OPT_TTYPE]))
    assert bytes([IAC, WILL, OPT_TTYPE]) in sent
    request = bytes([IAC, SB, OPT_TTYPE, 1, IAC, SE])
    replies = []
    for _ in range(4):
        sent.clear()
        p.feed(request)
        replies.append(sent[0][4:-2].decode())
    assert replies == ["VitaliaAIBridge", "ANSI", "MTTS 5", "MTTS 5"]


def test_gmcp_json_split_across_chunks():
    p, _, gmcp, _ = make_parser()
    msg = bytes([IAC, SB, OPT_GMCP]) + b'Char.Vitals {"hp": 10, "maxhp": 17}' + bytes([IAC, SE])
    out = p.feed(b"antes " + msg[:7]) + p.feed(msg[7:] + b" depois")
    assert out == b"antes  depois"
    assert gmcp["Char.Vitals"] == {"hp": 10, "maxhp": 17}


def test_msdp_parsing_nested():
    payload = (
        build_msdp("HEALTH", "16")
        + bytes([1]) + b"ROOM_EXITS" + bytes([2, 3, 1]) + b"n" + bytes([2]) + b"3001"
        + bytes([1]) + b"w" + bytes([2]) + b"3002" + bytes([4])
        + bytes([1]) + b"AFFECTS" + bytes([2, 5, 2]) + b"bless" + bytes([2]) + b"armor" + bytes([6])
    )
    assert parse_msdp(payload) == {
        "HEALTH": "16",
        "ROOM_EXITS": {"n": "3001", "w": "3002"},
        "AFFECTS": ["bless", "armor"],
    }


def test_msdp_dispatch():
    p, _, _, msdp = make_parser()
    p.feed(bytes([IAC, SB, OPT_MSDP]) + build_msdp("ROOM_NAME", "Sala das Boas Vindas") + bytes([IAC, SE]))
    assert msdp == {"ROOM_NAME": "Sala das Boas Vindas"}


def test_strip_ansi():
    assert strip_ansi("\x1b[1;37mPersonagem:\x1b[0m\r\n> ") == "Personagem:\n> "


def test_sanitize_command():
    assert sanitize_command("look") == "look"
    assert sanitize_command("say oi\x07") == "say oi"
    for bad in ["look\nquit", "x" * 300, "@aibridge abc"]:
        with pytest.raises(BridgeError):
            sanitize_command(bad)


def test_validate_name():
    assert validate_name("robotina") == "Robotina"
    for bad in ["a", "Rob otina", "Joao1", "Ãngela"]:
        with pytest.raises(BridgeError):
            validate_name(bad)


def test_credentials_private_file(tmp_path):
    store = CredentialStore(tmp_path / "c" / "creds.json")
    store.put("Robotina", "segredo")
    assert store.get("robotina") == "segredo"
    assert store.names() == ["robotina"]
    assert (store.path.stat().st_mode & 0o777) == 0o600


def test_token_bucket_paces():
    async def run():
        bucket = TokenBucket(rate=20, burst=2)
        loop = asyncio.get_running_loop()
        start = loop.time()
        for _ in range(4):
            await bucket.acquire()
        return loop.time() - start

    assert asyncio.run(run()) >= 0.09


def test_ansi_escape_split_across_reads():
    from vitalia_mcp.telnet import split_incomplete_escape

    head, tail = split_incomplete_escape("texto \x1b[")
    assert (head, tail) == ("texto ", "\x1b[")
    assert strip_ansi(tail + "31mvermelho") == "vermelho"
    assert split_incomplete_escape("ok \x1b[0m") == ("ok \x1b[0m", "")


def test_msdp_report_resent_on_reannounce():
    p, sent, _, _ = make_parser()
    p.feed(bytes([IAC, WILL, OPT_MSDP]))
    sent.clear()
    p.feed(bytes([IAC, WILL, OPT_MSDP]))  # copyover re-announcement
    assert bytes([IAC, DO, OPT_MSDP]) not in sent
    assert any(b"REPORT" in s for s in sent)


def test_session_slots_reserved_before_await(tmp_path):
    from vitalia_mcp.session import SessionManager, Settings

    async def run():
        m = SessionManager(Settings(key="x" * 16, max_sessions=1, credentials_file=tmp_path / "c.json"))
        async with m._slot():
            with pytest.raises(BridgeError):
                async with m._slot():
                    pass
        async with m._slot():  # released after the first finished
            pass

    asyncio.run(run())


def test_quit_is_routed_to_logout(tmp_path):
    from vitalia_mcp.session import GameSession, SessionManager, Settings
    from vitalia_mcp.telnet import TelnetClient

    async def run():
        m = SessionManager(Settings(key="x" * 16, credentials_file=tmp_path / "c.json"))
        client = TelnetClient("127.0.0.1", 1)
        m.sessions["s"] = GameSession(id="s", name="Teste", client=client, bucket=TokenBucket(10, 1))
        with pytest.raises(BridgeError):
            await m.command("s", "quit")

    asyncio.run(run())
