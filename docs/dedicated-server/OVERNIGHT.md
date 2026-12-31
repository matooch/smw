# Overnight local Qwen run

The runner uses the machine's Qwen Code CLI and `qwen4-server.service`. It checks `/health` on `127.0.0.1:8080`; if the service is down, it starts it with `systemctl --user start qwen4-server.service` and waits for it to load. Qwen Code gets its `qwen4-coder` model and OpenAI-compatible API key from `~/.qwen/settings.json`. The runner does not use OpenCode or Atomic Chat.

It applies briefs 01–07 in order, one Qwen Code run per brief. Each run is confined with bubblewrap to a separate Git worktree: that worktree is writable, other files are read-only, and unrelated credential folders are hidden. The runner builds after each brief, marks it complete, and makes a local commit. It never pushes. Brief 08 is a manual owner acceptance run.

## Start

From the repository root:

```sh
./tools/run_dedicated_server_briefs.sh --dry-run
./tools/run_dedicated_server_briefs.sh
```

To leave it running after closing the terminal:

```sh
mkdir -p "$HOME/.local/state/smw-dedicated-server-qwen"
nohup ./tools/run_dedicated_server_briefs.sh \
  >"$HOME/.local/state/smw-dedicated-server-qwen/launcher.log" 2>&1 </dev/null &
```

The server can also be started manually with the configured Fish helper `qwen-server start`. The runner does this itself when the health check fails. `BUILD_JOBS` controls build parallelism. Each brief has a three-hour default timeout (`BRIEF_TIMEOUT`); startup waits up to 15 minutes (`QWEN_SERVER_START_TIMEOUT`).

## Review and resume

The runner prints its worktree, branch, and log folder. Agent and build logs are stored under `$HOME/.local/state/smw-dedicated-server-qwen/`. The isolated worktree is kept for review. To resume a clean worktree after an interruption, pass its printed path:

```sh
./tools/run_dedicated_server_briefs.sh --resume /tmp/smw-dedicated-server-qwen-YYYYMMDDTHHMMSSZ-PID
```

If the run stopped with uncommitted changes, review those changes before continuing. The runner refuses to resume a dirty worktree. When the automated queue completes, inspect the branch and run brief 08 with the required assets and client machines.

## Stop conditions

- A timeout, Qwen error, no-change result, whitespace error, or failed build stops the queue and keeps the worktree and logs for review.
- The runner does not run the test suite. It runs the build required by each code brief.
- It does not copy unrelated untracked files from the original checkout into the worktree.
