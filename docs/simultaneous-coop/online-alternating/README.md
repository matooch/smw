# Online alternating play for three and four players

Extend the two-player online mode to the local four-player alternating game. Two machines connect over the internet. Each machine seats one or more players, for example players 1 and 2 on one machine and players 3 and 4 on the other.

## Decisions

- **The current player's machine runs the game.** This is the existing turn-owner model: the machine that owns the turn simulates and streams frames, the other watches. Ownership follows the player whose turn it is, not the game's Mario and Luigi slots. A turn passing between two players on the same machine is not a handoff.
- **The host picks seats.** The connection host sets the player count, the characters and which machine each player sits at, on the party setup screen. The joining machine sees the seating before play starts. Any split works: 1 + 3, 2 + 2 or 3 + 1.
- **The watching machine shows what the current player plays.** It is the existing spectator view, with the window title and the turn notice naming whose turn it is.
- **Controllers.** On its own turns, a machine reads the player's own pad on that machine: with players 1 and 2 on one machine, player 2 plays with its second pad. A player without their own pad uses that machine's first pad.
- **Disconnects resume from the latest save.** The game saves at every turn handoff and about every ten seconds of level play. After reconnecting, play resumes there with the same seats. Up to ten seconds of the interrupted turn may need to be replayed.
- **Esc pauses only for the current player.** The current player's machine pauses the game for both machines when it opens the menu. The watching machine's menu does not pause or delay the game; it keeps watching under the menu.

## Work this needs

- **Turn ownership by player.** Replace "even turns on the host, odd turns on the joiner" with a seat table from player to machine.
- **Four-player state in checkpoints.** The rotation, every player's lives, power-up, item, coins, score and map position, and the character picks live outside the game's memory today. They must be part of checkpoints and campaign files, or a takeover or reconnect resumes with the wrong players. This raises the co-op protocol version.
- **Setup sync.** The host's seats, player count and characters are sent to the joining machine before play.
- **Pause message.** Today the menu never pauses online play, and the watcher drops the connection after ten seconds without frames. The current player's machine sends pause and resume messages, and keeps the connection alive while paused. The watcher shows that the game is paused.

## Future scope

- **Four separate machines.** The connection is one-to-one between two machines. Three or four machines need a hub-style network layer: one machine relays turns, checkpoints and frames between all the others. This is a much bigger job than the two-machine version and is left for later.
- **Online simultaneous play.**
