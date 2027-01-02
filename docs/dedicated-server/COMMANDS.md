# Commands, PvP and MCP

Whoever runs the world can change it while people play: a player who hosts from the game, in the `~` prompt, and a dedicated server through its admin port. World changes run on every machine on the same frame. The host handles connection and access decisions locally.

| Command | What it does |
| --- | --- |
| `KICK ALICE` | Disconnect Alice with a reason. She can return to her seat |
| `BAN P2` | Kick P2, block the profile until unbanned and block its last address for one hour |
| `BANS`, `UNBAN ALICE` | List bans or remove a ban and its address block |
| `FREE ALICE`, then `FREE ALICE YES` | Preview the loss, then permanently clear an offline player's seat, pack, coins, home, Yoshis and personal progress. Shared world edits remain |
| `PLAYERS` | Who is here, their number and place, the day, and whether PvP is on |
| `GIVE ALICE TORCH 20`, `KIT ALICE NOVA` | Items, or all armor and tools of a metal |
| `COINS ALICE 500`, `KEYS ALICE`, `HEAL ALICE` | Coins, the fort keys, full health |
| `TP ALICE BOB`, `TP ALICE VILLAGE` | To another player, or a place: HOME, VILLAGE, TOWN, FORT 3, CASTLE, a biome, a column |
| `SPAWN ALICE GOOMBA 3`, `BOSS ALICE LEMMY` | Enemies or a boss where a player is |
| `RAID ALICE`, `HAUNT ALICE` | A raid on the village they are in, ghosts in an empty house near them |
| `PVP ON`, `DIFFICULTY HARD`, `TIME NIGHT` | For the whole world. PvP and difficulty are saved with it |

A player goes by name or by number (`P2`). Put quotes around a name with spaces in it. A host who leaves the name out means their own player. Players set their name on the page JOIN A FRIEND.

With PvP on, swords, tools, thrown weapons, fireballs and stomps hurt other players, except in boss rooms. The host's menu has the switch too: Play, then PvP. Bombs hurt everyone near them either way.

## Joining a protected world

On the New World or World page, edit Password before hosting. Leave it empty for open access. The game remembers this setting in `smw-menu.cfg`. A dedicated server reads `SMW_JOIN_PASSWORD` or, if unset or empty, the first line of `saves/join-password`. Use 1 to 32 printable ASCII characters. Restart the server after changing it.

A guest enters the password when asked. The game remembers a successful entry per IPv4 address and port in `saves/`. Five wrong guesses in a minute block that address for a minute. Address blocks can affect everyone sharing a router.

**Traffic is unencrypted. Use a password you use nowhere else.** Protect the settings and save files too. A player can make a new profile, so use a password to keep strangers out and change it when revoking access. Bans persist in `saves/bans` across restarts. Banning someone keeps their seat until you free it. Freeing a seat leaves bans in force.

## Admin port

Off unless the server is started with it:

```sh
./smw --coop-server 47861 --open-world 12345 --admin 47862
```

It listens on 127.0.0.1; `--admin 0.0.0.0:47862` makes it reachable from other containers or machines. It is plain TCP. The first line a program sends is the token, then one command a line; each gets one line back. The token is `SMW_ADMIN_TOKEN` (16 to 64 characters), or else the one the server makes in `saves/admin-token` on its first start. Whoever has it controls the world, and it is sent unencrypted: never open this port to the internet.

## MCP

`tools/smw_mcp.py` offers the commands to an agent. It needs Python 3 and nothing else. Use `kick`, `ban`, `unban` and `free` with a `player` name or number, or `bans` without arguments. Call `free` again with `confirm` set to true only after reviewing the warning.

```sh
SMW_ADMIN_TOKEN_FILE=saves/admin-token python3 tools/smw_mcp.py                       # over stdin and stdout
SMW_ADMIN_TOKEN_FILE=saves/admin-token python3 tools/smw_mcp.py --http 127.0.0.1:47863  # http://127.0.0.1:47863/mcp
```

Over HTTP the agent sends `Authorization: Bearer TOKEN`, with `SMW_MCP_TOKEN` or, without one, the admin token. `SMW_ADMIN_HOST` and `SMW_ADMIN_PORT` say where the game server is (127.0.0.1 and 47862).

In a compose file, with both tokens in `.env`, and `tools/smw_mcp.py` and `python3` added to the image:

```yaml
services:
  smw:
    command: ["--coop-server", "47861", "--open-world", "12345", "--players", "8", "--admin", "0.0.0.0:47862"]
    environment:
      SMW_ADMIN_TOKEN: ${SMW_ADMIN_TOKEN:?}
    # 47862 is not under ports: only the other service reaches it.
  smw-mcp:
    image: smw-server:local
    entrypoint: ["python3", "/usr/local/bin/smw_mcp.py", "--http", "0.0.0.0:47863"]
    environment:
      SMW_ADMIN_HOST: smw
      SMW_ADMIN_TOKEN: ${SMW_ADMIN_TOKEN:?}
      SMW_MCP_TOKEN: ${SMW_MCP_TOKEN:?}
    ports:
      - "127.0.0.1:47863:47863/tcp"  # Or the Tailscale address, if the agent runs elsewhere.
    depends_on: [smw]
    restart: unless-stopped
```

### Updates

With `SMW_UPDATE_DIR` set, the agent also gets `update_server` and `update_status`. The MCP server can't update anything itself and must not get the Docker socket, which is as good as root on the host. It only leaves an empty file, and the host does the rest:

| In `SMW_UPDATE_DIR` | Written by | What it is |
| --- | --- | --- |
| `request/update`, `request/force` | the MCP server | "Update now". `force`: even while people play |
| `status/status` | the host | Text for the agent. First line: `RUNNING`, `UPDATED`, `UP TO DATE`, `REFUSED` or `FAILED`, then details |

```yaml
  smw-mcp:
    environment:
      SMW_UPDATE_DIR: /update
    volumes:
      - ./update/request:/update/request
      - ./update/status:/update/status:ro
```

`request` belongs to the container's user, `status` to root. On the host a systemd path unit with `PathExistsGlob=…/update/request/*` starts the update script. The script writes `RUNNING` first, then empties `request`, so that an old result is never taken for the new one. It must go by the names of the files alone, never by what is in them.
