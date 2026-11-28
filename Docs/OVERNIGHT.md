# Overnight run (2026-11-27 → 28)

The owner left the session open overnight with three asks, in order:
1. Fix the swimming animation (body was still sitting / facing down while swimming).
2. Stop cleanly at the usage limit and resume after the 5-hour reset.
3. Finish the game: Chapters 4 and 5, with two different endings.

## Resume protocol
- An hourly cron in this session (minute 23) re-prompts Claude when the session is idle.
- On each wake: check plan usage (`get_usage`). If the 5-hour window is at 90%+ and has not reset,
  stop at once (nothing to do until the reset). If the weekly limit is at 97%+, write `Docs/HANDOFF.md`,
  push, and stop for good.
- Otherwise read this file, `git status`, and the progress log below, then carry on with the next step.
- Before the 5-hour window passes ~90%: finish the current small step, commit, push, update the log, stop.

## Progress log
- 04:51Z **Swim fixed.** Cause: the animation blueprint's leg IK reaches for the `ik_foot_*` bones, which
  the procedural clips never moved, so the legs were pulled to the standing-pose feet (straight down under
  the flat torso = "sitting face down"). `BuildMannequinAnims.py` now keys `ik_foot_*`/`ik_hand_*` onto the
  real feet/hands in every clip. Checked with `quickshots.sh people -HeistSwimOnly` (new flag; hides the
  opaque water for the swim shots). Car get-in/out unchanged.
- 06:00Z Branch `chapters-4-5`. Chapters 4-5 written (`HeistStoryFinale.cpp`): Landfall, The Meridian Job,
  Undertow, Open Water. Branch steps (`OnlyIfDecision`), new people/objects placed at runtime
  (`HeistStoryStage`), vault cut-away (start-screen vault reused), ending card (HUD). Builds; not yet
  played through. Next: `HeistFinaleShots.cpp` (`quickshots.sh finale`), both endings.
