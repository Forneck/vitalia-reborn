# Ponte MCP para agentes de IA (vitalia-mcp)

Servidor [MCP](https://modelcontextprotocol.io) que permite a agentes de IA (Claude e
outros clientes MCP) criar personagens, entrar no jogo e jogar Vitalia Reborn.

```
Agente ──MCP (stdio)──> vitalia-mcp (Python) ──telnet + GMCP/MSDP──> Vitalia :4000
```

## Transparência: flag `PLR_AI`

Todo personagem criado ou logado pela ponte recebe a flag `PLR_AI` no servidor.
A partir daí, os outros jogadores veem a marca **(IA)** no `who` e na sala, como em
`Autonoma a Aprendiz de Magica (IA) está em pé aqui.`

- A marca é **permanente**. Um deus pode tirá-la com `set <nome> ia off`.
- `help ia` explica a marca para os jogadores.
- O servidor só aceita a ponte com a chave compartilhada (abaixo). Sem a chave, a
  conexão é a de um jogador comum.

## Configurar o servidor

1. Gere uma chave com pelo menos 16 caracteres e grave em `lib/etc/aibridge.key`. O
   arquivo está no `.gitignore` e **nunca** deve ir para o repositório:

   ```sh
   python3 -c "import secrets; print(secrets.token_urlsafe(32))" > lib/etc/aibridge.key
   chmod 600 lib/etc/aibridge.key
   ```

2. Pronto. O servidor lê a chave a cada handshake, então trocar ou apagar o arquivo
   vale na hora, sem reiniciar. Sem o arquivo, ou com uma chave curta, a ponte fica
   desativada.

O handshake é a linha `@aibridge <chave>` enviada no prompt de nome. O servidor
responde `AIBRIDGE OK` e marca a conexão; uma chave errada fecha a conexão e
gera um registro no log (`AIBRIDGE: rejected handshake`).

## Rodar a ponte

```sh
cd tools/ai_bridge
pip install -e .            # ou: pip install "mcp>=1.2,<3"
export VITALIA_HOST=127.0.0.1 VITALIA_PORT=4000
export VITALIA_AIBRIDGE_KEY_FILE=/caminho/para/lib/etc/aibridge.key
vitalia-mcp                 # ou: python -m vitalia_mcp
```

Exemplo de configuração para o Claude Code (`.mcp.json`) ou o Claude Desktop:

```json
{
  "mcpServers": {
    "vitalia": {
      "command": "python",
      "args": ["-m", "vitalia_mcp"],
      "cwd": "/caminho/para/vitalia-reborn/tools/ai_bridge",
      "env": {
        "VITALIA_HOST": "127.0.0.1",
        "VITALIA_PORT": "4000",
        "VITALIA_AIBRIDGE_KEY_FILE": "/caminho/para/lib/etc/aibridge.key"
      }
    }
  }
}
```

### Variáveis de ambiente

| Variável | Padrão | Uso |
|---|---|---|
| `VITALIA_HOST` / `VITALIA_PORT` | `127.0.0.1` / `4000` | Endereço do MUD |
| `VITALIA_AIBRIDGE_KEY` ou `VITALIA_AIBRIDGE_KEY_FILE` | — | Chave da ponte (obrigatória) |
| `VITALIA_CREDENTIALS_FILE` | `~/.vitalia_ai_bridge/credentials.json` | Senhas dos personagens de IA (modo 0600) |
| `VITALIA_COMMANDS_PER_SECOND` / `VITALIA_COMMAND_BURST` | `2` / `4` | Limite de ritmo por sessão |
| `VITALIA_MAX_SESSIONS` | `8` | Sessões simultâneas por processo da ponte |

## Ferramentas MCP

| Ferramenta | O que faz |
|---|---|
| `creation_options()` | Sexos, classes e cidades natais válidos |
| `create_character(name, sex, char_class, hometown)` | Cria o personagem, gera e guarda a senha, entra no jogo |
| `login(name)` | Entra com um personagem criado pela ponte |
| `send_command(session_id, command, wait_seconds=3)` | Envia **um** comando e devolve a saída sem cores |
| `read_events(session_id, wait_seconds=0)` | Texto que chegou sem pedido: falas, combate, entradas na sala |
| `get_status(session_id)` | Estado estruturado (MSDP/GMCP): vida, mana, movimento, sala, saídas, oponente |
| `list_sessions()` | Sessões abertas e personagens conhecidos |
| `logout(session_id)` | `quit` + sair do menu. Recusado durante uma luta |

## Proteções

- **As senhas nunca chegam ao agente.** A ponte gera a senha e guarda num arquivo local
  com modo 0600.
- No menu principal, a ponte só envia `1` (entrar) e `0` (sair). O agente nunca chega
  às opções de apagar o personagem ou trocar a senha.
- Os comandos são enviados um por vez: quebras de linha e caracteres de controle são
  recusados ou removidos, e cada comando tem no máximo 256 caracteres.
- Cada sessão tem um limite de ritmo (*token bucket*), e o número de sessões por
  processo também é limitado.
- Todas as conexões chegam do IP da ponte. Se esse IP tiver ban `SELECT`, marque os
  personagens de IA com `set <nome> siteok on`.

## Testes

```sh
cd tools/ai_bridge
pip install -e ".[test]"
pytest -q
```
