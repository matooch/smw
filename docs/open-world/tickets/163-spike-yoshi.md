# 163 — Spike: Yoshis in the open world (F7)

Phase: spike · Depends on: 145 · Branch: ow/163-spike-yoshi (from ow/int-1222) · Status: accepted; spike, code not merged · Owner: Codex

A test, not a feature. Read [FARMING.md](../FARMING.md) section 4. The owner wants to raise several Yoshis, keep them at home, and
lose them for good if they die. The original game expects one Yoshi.

## Find out, with evidence
1. Does one Yoshi work here: mount, run, jump, tongue, swallow, dismount, water, lava, world window moves, zones and rollback?
2. What breaks with two, four and eight at once, and two players each riding one? List each global the original uses for Yoshi.
3. Compare: (a) stock Yoshi made per player, (b) stock Yoshi only while ridden and a simple drawn animal at home, (c) a new Yoshi
   of our own. For each: work, risk, what the player loses.
4. How the Mario-on-Yoshi pictures work for the other co-op characters.

## Deliver
A recommendation with a step list, frames of what works and what breaks, and the smallest debug switch needed to repeat it.
Keep the code change small, off by default, and correct under rollback.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass; self-check 0 mismatches with the switch off.
- [ ] Each question answered with a log line or a frame.
