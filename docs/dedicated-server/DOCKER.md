# Running a dedicated server in Docker

The server listens on IPv4 TCP port 47861 in this example. Use a trusted network or VPN. The game sends profile credentials over unencrypted TCP. Keep the port private and protect both client and server saves.

## Build and start

Run these commands from the repository root. Supply your own matching US game assets. The example assumes that the asset pack contains the ROM, as with the default extraction. If yours omits it, add a read-only mount for the original ROM and pass its container path after the player count.

Create a new save directory that UID 1001 can write to. The container runs as UID and GID 1001. Make sure that user can read the mounted assets.

```sh
docker build -f Dockerfile.server -t smw-server .
sudo install -d -m 0700 -o 1001 -g 1001 "$PWD/server-saves"
docker run -d --name smw-server --restart unless-stopped \
  -p 127.0.0.1:47861:47861/tcp \
  -v "$PWD/server-saves:/data/saves" \
  -v "$PWD/smw_assets.dat:/data/smw_assets.dat:ro" \
  -v "$PWD/assets:/data/assets:ro" \
  smw-server --coop-server 47861 --open-world 12345 --players 4
```

The example publishes only to the same machine. For LAN or VPN play, substitute the host's private interface address for 127.0.0.1 and allow TCP 47861 from the intended client addresses in the firewall. No router forwarding is needed on the same LAN. To use a different external port, change the host port only. Keep the internal port at 47861 for the TCP health check.

The image build context includes source files only. The runtime reads the asset pack and optional character and terrain files from the mounts. Match these files and the executable revision on all clients.

## Verify and reconnect

```sh
docker exec smw-server test -r /data/smw_assets.dat
docker exec smw-server test -w /data/saves
docker inspect --format '{{.State.Health.Status}}' smw-server
docker logs --tail 20 smw-server
./smw --coop-join 127.0.0.1 47861
docker stop -t 30 smw-server
docker start smw-server
```

The health check confirms a listening socket. Joining tests world transfer. A normal stop sends SIGTERM and lets the server flush the world. Keep the same seed, player capacity and save mount on restart. Back up the entire save directory together, including profiles.dat, the seed's seats.dat, world.dat and region files.

The source-only native build passed on Linux. Container build, health check, networking and restart still need verification on a Docker host.
