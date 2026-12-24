#!/bin/bash
# Unattended open-world ticket runner: OpenCode + the local Qwen (Atomic Chat) works through a queue of tickets.
# Usage: tools/ow-night.sh [QUEUE]   (default QUEUE: $NIGHT/queue.txt)
# Queue lines: "TICKET BASE"  e.g. "013-frame-dump feat/open-world"; BASE "prev" = the previous ticket's branch.
# Lines starting with # are skipped; a finished ticket is marked by its line in $NIGHT/done.txt.
# Per ticket: worktree ../smw-ow-NNN on ow/TICKET, opencode run with a time limit, then checks: commits exist, no
# ROM files, line endings kept, make -j8 without warnings, make test. Stops at the first failure. Never merges or
# pushes: git pushes from the agent are pointed at a dead URL through GIT_CONFIG_* env vars.
set -u
DOCS=$(cd "$(dirname "$0")/.." && pwd)/docs/open-world   # tickets are read from this (planning) checkout
REPO=/Users/bigman/Github/smw
NIGHT=${NIGHT:-/Users/bigman/Github/smw-night}
QUEUE=${1:-$NIGHT/queue.txt}
LIMIT=${OW_NIGHT_LIMIT:-5400}          # seconds per ticket
MODEL=${OW_NIGHT_MODEL:-}              # e.g. atomic/Qwen4-35B-A3B-AD-IQ4_XS; empty = OpenCode's default
SERVER=${OW_NIGHT_SERVER:-http://localhost:1337/v1/models}
# A model server on another machine: OPENCODE_CONFIG names a config with that provider, and --standalone makes
# opencode read it (the shared background service ignores it), e.g. OW_NIGHT_STANDALONE=1
# OPENCODE_CONFIG=$NIGHT/opencode-remote.jsonc OW_NIGHT_MODEL=atomicr/... OW_NIGHT_SERVER=http://HOST:1337/v1/models
STANDALONE=${OW_NIGHT_STANDALONE:+--standalone}
mkdir -p "$NIGHT/logs"; touch "$NIGHT/done.txt"
STATUS=$NIGHT/status.md
log() { echo "- $(date '+%m-%d %H:%M') $*" | tee -a "$STATUS"; }

wait_server() {  # pauses (up to 2 h) while the model server is down
  local i=0
  until curl -s -m 5 "$SERVER" | grep -q '"data"'; do
    [ $i -eq 0 ] && log "model server down, waiting"
    i=$((i + 1)); [ $i -gt 240 ] && { log "STOP: model server down for 2 h"; exit 1; }
    sleep 30
  done
}

check() {  # $1 worktree, $2 base ref; prints failures, returns 1 on any
  local W=$1 B=$2 bad=0 n
  cd "$W" || return 1
  n=$(git rev-list --count "$B"..HEAD); [ "$n" -gt 0 ] || { echo "no commits"; bad=1; }
  git status --porcelain | grep -v 'smw_assets.dat' | grep -q . && echo "uncommitted changes: $(git status --porcelain | head -5 | tr '\n' ' ')"
  git diff --name-only "$B"..HEAD | grep -E '\.(sfc|smc)$|smw_assets\.dat|AppImage|smw\.apk\.zip' && { echo "ROM-type file committed"; bad=1; }
  for f in $(git diff --name-only "$B"..HEAD -- '*.c' '*.h'); do  # CRLF files must stay CRLF
    [ -f "$f" ] || continue
    if git show "$B:$f" 2>/dev/null | head -1 | grep -q $'\r$' && ! head -1 "$f" | grep -q $'\r$'; then
      echo "line endings changed: $f"; bad=1; fi
  done
  make -j8 > "$NIGHT/logs/$T.build.log" 2>&1 || { echo "build failed"; bad=1; }
  grep -i 'warning:' "$NIGHT/logs/$T.build.log" | grep -v 'ld: warning' | head -3 | grep . && { echo "build warnings"; bad=1; }
  make test > "$NIGHT/logs/$T.test.log" 2>&1 || { echo "make test failed"; bad=1; }
  return $bad
}

PREV=feat/open-world
log "runner start, queue $QUEUE"
# Stops games still running in a ticket's worktree (the time limit stops the agent, not the games it started with &).
reap() {
  for p in $(pgrep -x smw); do
    [ "$(lsof -a -p "$p" -d cwd -Fn 2>/dev/null | sed -n 's/^n//p')" = "$1" ] && kill "$p" 2>/dev/null && log "$T: stopped leftover game $p"
  done
}
while read -r T BASE; do
  [ -z "${T:-}" ] || [ "${T:0:1}" = "#" ] && continue
  grep -qx "$T" "$NIGHT/done.txt" && { PREV=ow/$T; continue; }
  [ "$BASE" = prev ] && BASE=$PREV
  N=${T%%-*}; W=/Users/bigman/Github/smw-ow-$N
  [ -f "$DOCS/tickets/$T.md" ] || { log "STOP: no ticket file $T"; exit 1; }
  if [ ! -d "$W" ]; then
    git -C "$REPO" worktree add -q -b "ow/$T" "$W" "$BASE" || { log "STOP: worktree for $T"; exit 1; }
    ln -s "$REPO/smw_assets.dat" "$W/smw_assets.dat"
  fi
  wait_server
  log "$T: start on $BASE (limit ${LIMIT}s)"
  PROMPT="You are implementing ONE ticket in the smw repository (a C port of Super Mario World), working unattended.
Your ticket: $DOCS/tickets/$T.md (read it fully; read-only, it lives in another checkout). Then $DOCS/WORKFLOW.md section 4.
Your worktree: $W, branch ow/$T. Read only the files the ticket names unless it tells you to look for something.
Rules:
1. Work only in this worktree and branch. Do only what the ticket says; anything else goes under Notes in your report.
2. Never commit ROM data: no *.sfc, *.smc, smw_assets.dat, extracted graphics, AppImages, android/smw.apk.zip. Run git status before every commit and add files by name.
3. Small commits. Never push, merge, rebase or open a PR.
4. Stop only processes you started, by PID. Never killall. The game opens a window: run it in the background, with a time limit, then kill its PID.
5. Do not touch any folder outside this worktree except /private/tmp for scratch files.
6. Simulation code: integers only, no rand/time/floats. Keep each file's line endings (CRLF files stay CRLF).
7. Run every acceptance command you can. Nobody can answer questions tonight: if stuck, commit what works and write the report.
8. Finish by writing your report to $NIGHT/logs/$T.report.md: Branch, Commits, Acceptance (each with the command and real output), Notes."
  cd "$W"
  for ATTEMPT in 1 2; do
    # A dead push URL for every git the agent runs; the local repo config is untouched.
    GIT_CONFIG_COUNT=1 GIT_CONFIG_KEY_0=remote.origin.pushurl GIT_CONFIG_VALUE_0=/dev/null/no-push-tonight \
      perl -e 'setpgrp; exec @ARGV' opencode run $STANDALONE --auto --archived --title "ow $T" ${MODEL:+--model "$MODEL"} "$PROMPT" \
      >> "$NIGHT/logs/$T.opencode.log" 2>&1 &
    PID=$!; START=$(date +%s)
    # Waits for the whole process group: on 12-19 the client died (ECONNRESET) while its agent kept working.
    while kill -0 $PID 2>/dev/null || pgrep -g $PID >/dev/null; do
      if [ $(( $(date +%s) - START )) -gt "$LIMIT" ]; then
        kill -TERM -- -$PID 2>/dev/null; sleep 5; kill -KILL -- -$PID 2>/dev/null
        log "$T: time limit hit, process group $PID stopped"; break
      fi
      sleep 20
    done
    wait $PID 2>/dev/null
    [ "$(git -C "$W" rev-list --count "$BASE"..HEAD)" -gt 0 ] && break
    # No commits: a dropped connection or a truncated reply (12-19, 030 and 032); one more go from where it stopped.
    [ $ATTEMPT = 1 ] && { log "$T: no commits ($(tail -c 3000 "$NIGHT/logs/$T.opencode.log" | grep -oE 'ECONNRESET|truncated|Error: [^.]*' | tail -1)), retrying once"; wait_server
      PROMPT="An earlier attempt at this ticket was cut off (dropped connection or a too-long reply). Check git log and git status in the worktree first and continue from there; write files in smaller edits.
$PROMPT"; }
  done
  reap "$W"
  # `make clean` deletes the assets link and agents run it; put it back so the checks can build.
  [ -e "$W/smw_assets.dat" ] || ln -sf "$REPO/smw_assets.dat" "$W/smw_assets.dat"
  # Built tools (tools/ow_preview) are not work: drop untracked executables before the clean-tree check.
  git -C "$W" ls-files --others --exclude-standard tools | while read -r f; do [ -x "$W/$f" ] && [ ! -d "$W/$f" ] && rm -f "$W/$f"; done
  if R=$(check "$W" "$BASE"); then
    log "$T: PASS checks ($(git -C "$W" rev-list --count "$BASE"..HEAD) commits) — needs Claude review"
    echo "$T" >> "$NIGHT/done.txt"; PREV=ow/$T
  else
    log "$T: FAIL — $(echo "$R" | tr '\n' ';')"
    [ -n "${OW_NIGHT_KEEP_GOING:-}" ] && continue   # For tickets that don't build on each other.
    log "STOP"; exit 1
  fi
done < "$QUEUE"
log "queue finished"
