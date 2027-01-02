#!/bin/sh
# Usage: fort-runs-check.sh OUT. OW_EXPECT is an unused environment variable
# for ow-runs.sh. f1 and f4 retry from the lantern. In again the first
# rematch is lost on purpose for this check. All three must then win.
# f8 covers only the castle halls. The roof has its own story run.
set -eu
out=${1:?usage: fort-runs-check.sh OUT}
failed=0
while read -r name frames expect rest; do
  log=$out/$name.log
  if [ -s "$log" ] && awk -v goal="${expect#OW_EXPECT=}" -v frames="$frames" '
    BEGIN { retry = sub(/^retry-/, "", goal) }
    tolower($0) ~ /mismatch/ || /STUCK/ { bad = 1 }
    /^ow zones selfcheck: frame [0-9]+ ok/ { checked = $5 }
    /^Open world: saved / { saved = 1 }
    /^ow fort script finished, 0 stuck,/ { done = 1 }
    # Replayed frames can print the same event twice.
    /^ow boss .* intro phase/ || /^ow bigboo .* starts,/ || /^ow side boss .* starts hp/ {
      if (!seen[$0]++) fights = fights "start "
    }
    /^ow boss .* wipe phase/ && !seen[$0]++ { fights = fights "wipe " }
    /^ow boss .* over phase .* hp 0\// || /^ow bigboo .* over, 0 left/ || /^ow side boss .* reset hp 0 / {
      if (!seen[$0]++) fights = fights "win"
    }
    /key given/ { key = 1 }
    /p0 takes the reward,/ { reward = 1 }
    /p0 sees the ending, won 1/ { ending = 1 }
    /beaten again/ { again = 1 }
    /nobody answers the bell/ && fights ~ /win$/ { bell = 1 }
    END {
      ok = fights == (retry ? "start wipe start win" : "start win")
      if (goal == "key") ok = ok && key && reward && done
      else if (goal == "ending") ok = ok && ending && reward
      else if (goal == "rematch") ok = ok && again
      else if (goal == "bell") ok = ok && again && bell
      else if (goal == "side") ok = ok && reward && done
      else if (goal == "halls") ok = !fights && done
      else ok = 0
      exit !(ok && !bad && saved && checked >= frames - 360)
    }' "$log"; then
    case "$expect" in
      OW_EXPECT=retry-*) echo "$name lost as meant, then won" ;;
      *) echo "$name won" ;;
    esac
  else
    echo "$name FAILED"
    failed=1
  fi
done < "$(dirname "$0")/fort-runs.txt"
exit "$failed"
