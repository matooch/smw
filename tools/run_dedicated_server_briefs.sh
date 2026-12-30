#!/usr/bin/env bash
set -Eeuo pipefail
umask 077

usage() {
  cat <<'EOF'
Usage: tools/run_dedicated_server_briefs.sh [--dry-run] [--resume WORKTREE]

Starts/checks the qwen4-server user service, then applies dedicated-server
briefs 01 through 07 with Qwen Code in an isolated worktree. Brief 08 is manual.

Environment:
  BRIEF_TIMEOUT             Seconds per brief (default: 10800)
  QWEN_SERVER_START_TIMEOUT Seconds to wait for qwen-server (default: 900)
  BUILD_JOBS                make parallelism (default: nproc, or 8)
EOF
}

die() {
  printf 'dedicated-server runner: %s\n' "$*" >&2
  exit 1
}

DRY_RUN=0
RESUME_PATH=
DIRTY_RESUME=0
while (($#)); do
  case "$1" in
    --dry-run) DRY_RUN=1; shift ;;
    --resume)
      (($# >= 2)) || die '--resume needs a worktree path'
      RESUME_PATH=$2
      shift 2
      ;;
    --help|-h) usage; exit 0 ;;
    *) die "unknown argument: $1" ;;
  esac
done

ROOT=$(git rev-parse --show-toplevel 2>/dev/null) || die 'run this script inside the repository'
BRIEF_DIR="$ROOT/docs/dedicated-server"
[[ -f "$BRIEF_DIR/README.md" ]] || die "missing $BRIEF_DIR/README.md"

TIMEOUT=${BRIEF_TIMEOUT:-10800}
START_TIMEOUT=${QWEN_SERVER_START_TIMEOUT:-900}
JOBS=${BUILD_JOBS:-$(command -v nproc >/dev/null 2>&1 && nproc || echo 8)}
BRIEFS=(01 02 03 04 05 06 07)
SERVER_URL=http://127.0.0.1:8080
HEALTH_URL="$SERVER_URL/health"

if ((DRY_RUN)); then
  printf 'Agent: Qwen Code (%s)\nServer: %s\nService: qwen4-server.service\nQueue: %s\n' \
    "$(command -v qwen 2>/dev/null || echo qwen)" "$SERVER_URL" "${BRIEFS[*]}"
  if [[ -n "$RESUME_PATH" ]]; then
    printf 'Resume worktree: %s\n' "$RESUME_PATH"
  else
    printf 'A new isolated git worktree and branch will be created.\n'
  fi
  printf 'Brief 08 is manual and will be left for the owner.\n'
  exit 0
fi

command -v qwen >/dev/null 2>&1 || die 'Qwen Code CLI is not on PATH'
command -v bwrap >/dev/null 2>&1 || die 'bubblewrap (bwrap) is required for worktree confinement'
command -v systemctl >/dev/null 2>&1 || die 'systemctl is required to manage qwen4-server.service'
command -v curl >/dev/null 2>&1 || die 'curl is required for the local server health check'
command -v timeout >/dev/null 2>&1 || die 'timeout is required so a stalled brief cannot block the queue forever'
command -v make >/dev/null 2>&1 || die 'make is required for per-brief build checks'
command -v python3 >/dev/null 2>&1 || die 'python3 is required to validate config and update brief status'
[[ -f "$HOME/.qwen/settings.json" ]] || die "Qwen Code settings are missing at $HOME/.qwen/settings.json"
[[ "$TIMEOUT" =~ ^[0-9]+$ ]] && ((TIMEOUT > 0)) || die 'BRIEF_TIMEOUT must be a positive number of seconds'
[[ "$START_TIMEOUT" =~ ^[0-9]+$ ]] && ((START_TIMEOUT > 0)) || die 'QWEN_SERVER_START_TIMEOUT must be a positive number of seconds'
[[ "$JOBS" =~ ^[0-9]+$ ]] && ((JOBS > 0)) || die 'BUILD_JOBS must be a positive integer'

# Refuse to use the unrelated Atomic Chat endpoint or a stale Qwen configuration.
python3 - "$HOME/.qwen/settings.json" <<'PY' || die 'Qwen Code must be configured for qwen4-coder at http://127.0.0.1:8080/v1'
import json, sys
with open(sys.argv[1]) as f:
    cfg = json.load(f)
auth = cfg.get("security", {}).get("auth", {})
assert cfg.get("modelName") == "qwen4-coder"
assert auth.get("selectedType") == "openai"
assert auth.get("baseUrl", "").rstrip("/") == "http://127.0.0.1:8080/v1"
assert auth.get("apiKey")
PY

STATE_ROOT=${XDG_STATE_HOME:-"$HOME/.local/state"}/smw-dedicated-server-qwen
mkdir -p "$STATE_ROOT"

if ! curl --silent --fail --max-time 5 "$HEALTH_URL" >/dev/null; then
  printf 'qwen-server is down; starting qwen4-server.service...\n'
  if ! systemctl --user start qwen4-server.service; then
    die 'could not start qwen4-server.service; inspect it with: systemctl --user status qwen4-server.service'
  fi
  ready=0
  waited=0
  while ((waited < START_TIMEOUT)); do
    if curl --silent --fail --max-time 5 "$HEALTH_URL" >/dev/null; then
      ready=1
      break
    fi
    sleep 5
    waited=$((waited + 5))
  done
  if (( ! ready )); then
    die "qwen-server did not become healthy at $HEALTH_URL within ${START_TIMEOUT}s; inspect with: journalctl --user -u qwen4-server.service -n 80"
  fi
fi

if [[ -n "$RESUME_PATH" ]]; then
  if [[ ! -d "$RESUME_PATH" ]]; then
    shopt -s nullglob
    resume_matches=("$RESUME_PATH"*)
    shopt -u nullglob
    ((${#resume_matches[@]} == 1)) || die "resume path is missing or ambiguous: $RESUME_PATH"
    RESUME_PATH=${resume_matches[0]}
  fi
  WORKTREE=$(cd "$RESUME_PATH" 2>/dev/null && pwd) || die "cannot open resume worktree: $RESUME_PATH"
  [[ -f "$WORKTREE/docs/dedicated-server/README.md" ]] || die 'resume worktree has no dedicated-server brief queue'
  BRANCH=$(git -C "$WORKTREE" branch --show-current)
  [[ "$BRANCH" == codex/dedicated-server-qwen-* ]] || die "unexpected resume branch: $BRANCH"
  [[ -z "$(git -C "$WORKTREE" status --porcelain)" ]] || DIRTY_RESUME=1
else
  STAMP=$(date -u +%Y%m%dT%H%M%SZ)
  BRANCH="codex/dedicated-server-qwen-$STAMP"
  WORKTREE="${TMPDIR:-/tmp}/smw-dedicated-server-qwen-$STAMP-$$"
  [[ ! -e "$WORKTREE" ]] || die "worktree path already exists: $WORKTREE"
  git -C "$ROOT" worktree add -b "$BRANCH" "$WORKTREE" HEAD
  mkdir -p "$WORKTREE/docs/dedicated-server"
  cp "$BRIEF_DIR"/*.md "$WORKTREE/docs/dedicated-server/"
fi

# The extracted asset pack is ignored by Git and is needed by Make's `all`
# target. Reuse the owner's existing pack without copying or committing it.
[[ -f "$ROOT/smw_assets.dat" ]] || die "missing $ROOT/smw_assets.dat; provide the extracted asset pack before building"
if [[ ! -e "$WORKTREE/smw_assets.dat" ]]; then
  ln -s "$ROOT/smw_assets.dat" "$WORKTREE/smw_assets.dat"
fi

RUN_LOG_DIR="$STATE_ROOT/$(basename "$WORKTREE")"
mkdir -p "$RUN_LOG_DIR"
RECOVER_PENDING=0
if ((DIRTY_RESUME)); then
  pending_id=
  completed_briefs=$(git -C "$WORKTREE" log --format=%s)
  for id in "${BRIEFS[@]}"; do
    if ! grep -Fxq "dedicated server: complete brief $id" <<<"$completed_briefs"; then
      pending_id=$id
      break
    fi
  done
  [[ -n "$pending_id" && ( -f "$RUN_LOG_DIR/build-$pending_id.log" || -f "$RUN_LOG_DIR/brief-$pending_id.log" ) ]] || \
    die 'resume worktree has uncommitted changes without a prior Qwen or build log; inspect them manually before resuming'
  RECOVER_PENDING=1
  printf 'Found an uncommitted brief %s after its previous build attempt; will retry the build before asking Qwen to continue.\n' "$pending_id"
fi
printf 'Worktree: %s\nBranch: %s\nLogs: %s\n' "$WORKTREE" "$BRANCH" "$RUN_LOG_DIR"

# Qwen's shell and file tools run inside bwrap: the worktree is writable, the
# rest of the filesystem is read-only, and unrelated credential directories are hidden.
SANDBOX_ARGS=(--ro-bind / / --dev /dev --proc /proc --tmpfs /tmp --dir "$WORKTREE" --bind "$WORKTREE" "$WORKTREE")
for path in "$HOME/.ssh" "$HOME/.gnupg" "$HOME/.claude" "$HOME/.config" \
            "$HOME/.local/share" "$HOME/.mozilla" "$HOME/.aws" "$HOME/.docker" \
            "$HOME/Games" "$HOME/.npm"; do
  [[ -d "$path" ]] && SANDBOX_ARGS+=(--tmpfs "$path")
done
[[ -d "$HOME/.qwen" ]] || die "Qwen Code state directory is missing: $HOME/.qwen"
SANDBOX_ARGS+=(--bind "$HOME/.qwen" "$HOME/.qwen")
for path in "$HOME/.claude.json" "$HOME/.git-credentials" "$HOME/.netrc" "$HOME/.npmrc"; do
  [[ -f "$path" ]] && SANDBOX_ARGS+=(--ro-bind /dev/null "$path")
done
SANDBOX_ARGS+=(--unshare-pid --die-with-parent --chdir "$WORKTREE")

for id in "${BRIEFS[@]}"; do
  shopt -s nullglob
  matches=("$WORKTREE/docs/dedicated-server/$id-"*.md)
  shopt -u nullglob
  ((${#matches[@]} == 1)) || die "expected exactly one brief file for $id"
  brief=${matches[0]}

  if ((RECOVER_PENDING)) && [[ "$id" == "$pending_id" ]]; then
    if ! git -C "$WORKTREE" -c core.whitespace=cr-at-eol diff --check; then
      die "pending brief $id has whitespace errors; inspect the worktree before resuming"
    fi
    printf 'Retrying build for pending brief %s (%s jobs)...\n' "$id" "$JOBS"
    if ! (cd "$WORKTREE" && make -j"$JOBS") >"$RUN_LOG_DIR/build-$id.log" 2>&1; then
      printf 'Build still fails for brief %s. Build log: %s\n' "$id" "$RUN_LOG_DIR/build-$id.log" >&2
      tail -n 60 "$RUN_LOG_DIR/build-$id.log" >&2 || true
      exit 1
    fi
    python3 - "$brief" <<'PY'
import pathlib, re, sys
p = pathlib.Path(sys.argv[1])
s = p.read_text()
s2, n = re.subn(r'^(Phase: .* · Status: )(?:todo|in progress|review|done)$', r'\1done', s, count=1, flags=re.M)
if n != 1:
    raise SystemExit(f"Could not mark brief complete: {p}")
p.write_text(s2)
PY
    git -C "$WORKTREE" add -A
    git -C "$WORKTREE" commit -m "dedicated server: complete brief $id"
    RECOVER_PENDING=0
    printf 'Recovered and committed brief %s.\n' "$id"
    continue
  fi
  if ((RECOVER_PENDING)); then
    [[ "$id" < "$pending_id" ]] || die "expected to recover brief $pending_id before starting brief $id"
  fi
  if grep -Eq '^Phase: .*Status: done([[:space:]]|$)' "$brief"; then
    printf 'Skipping completed brief %s\n' "$id"
    continue
  fi

  log="$RUN_LOG_DIR/brief-$id.log"
  printf '\n=== Brief %s: %s ===\n' "$id" "$(basename "$brief")"
  prompt=$(cat <<EOF
Read docs/dedicated-server/README.md and docs/dedicated-server/$(basename "$brief"). Implement only that one brief in the current repository worktree. Follow its file scope and acceptance criteria. Do not start the next brief. Do not use git to commit, amend, checkout, or push. Do not contact external services. Do not delete unrelated files. Do not add or run tests unless the brief explicitly asks; do perform the build required by the brief. If a necessary prerequisite is missing, stop and report it instead of inventing a substitute. Finish with a concise report of changes and checks.
EOF
)
  prompt="$prompt

Brief text follows:
$(cat "$brief")"
  system_rules='Work only inside the current dedicated-server worktree. Do not read credentials or unrelated home files. Do not use git to commit or push. Make a small, reviewable implementation for this brief only. If blocked, stop and explain the blocker.'

  if ! timeout --signal=INT --kill-after=60 "$TIMEOUT" \
      bwrap "${SANDBOX_ARGS[@]}" env QWEN_CODE_MAX_OUTPUT_TOKENS=12000 \
      qwen --yolo --telemetry=false --chat-recording=false \
      --model qwen4-coder --append-system-prompt "$system_rules" "$prompt" \
      >"$log" 2>&1; then
    printf 'Brief %s stopped. Qwen output: %s\n' "$id" "$log" >&2
    tail -n 40 "$log" >&2 || true
    exit 1
  fi

  if [[ -z "$(git -C "$WORKTREE" status --porcelain)" ]]; then
    printf 'Brief %s made no repository changes. Stopping for review.\nSee %s\n' "$id" "$log" >&2
    exit 1
  fi
  if ! git -C "$WORKTREE" -c core.whitespace=cr-at-eol diff --check; then
    printf 'Whitespace/conflict-marker check failed for brief %s. See %s\n' "$id" "$log" >&2
    exit 1
  fi

  printf 'Building after brief %s (%s jobs)...\n' "$id" "$JOBS"
  if ! (cd "$WORKTREE" && make -j"$JOBS") >"$RUN_LOG_DIR/build-$id.log" 2>&1; then
    printf 'Build failed after brief %s. Build log: %s\n' "$id" "$RUN_LOG_DIR/build-$id.log" >&2
    tail -n 60 "$RUN_LOG_DIR/build-$id.log" >&2 || true
    exit 1
  fi

  python3 - "$brief" <<'PY'
import pathlib, re, sys
p = pathlib.Path(sys.argv[1])
s = p.read_text()
s2, n = re.subn(r'^(Phase: .* · Status: )(?:todo|in progress|review|done)$', r'\1done', s, count=1, flags=re.M)
if n != 1:
    raise SystemExit(f"Could not mark brief complete: {p}")
p.write_text(s2)
PY

  git -C "$WORKTREE" add -A
  git -C "$WORKTREE" commit -m "dedicated server: complete brief $id"
  printf 'Brief %s committed; build log: %s\n' "$id" "$RUN_LOG_DIR/build-$id.log"
done

printf '\nOvernight implementation queue finished through brief 07.\n'
printf 'Manual brief 08 remains: %s/docs/dedicated-server/08-end-to-end-acceptance.md\n' "$WORKTREE"
printf 'Review branch %s in %s. No changes were pushed.\n' "$BRANCH" "$WORKTREE"
