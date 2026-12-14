# KH2 Trainer 0.12.29

This release adds **3 manual actions, 13 catalog entries and 5 Twitch rewards**.
The complete catalog contains **548 entries and 124 rewards**. New controls use
the existing dark interface.

## Gummi flight rules

Under **Gummi Ship → Flight**:

- Move to the next or previous normal **Teeny Ship formation** through the
  original transition. This requires one or two installed companions, the native
  formation-change ability and supported loaded parts. The native transition
  also adjusts the companions' weapon mode. Special formation modes and the
  unverified part-type-13 callback path are excluded.
- Set **automatic repair** to 0–999 HP per periodic repair tick, capped at the
  ship's maximum HP. Zero disables periodic repair. This neither heals
  immediately nor changes the original repair period or current countdown.
  Readouts show the current amount, original period and formation.

Rewards: **Switch Teeny Formation**, **Gummi Auto Repair** (5 HP per repair tick)
and **Disable Gummi Repair**. These use flight readiness, without requiring a
controllable field Sora. The repair setting lasts until the native ship state
is initialized again or another game action changes the amount.

## Mission Drive rule

Under **World → Missions**, set the active mission's **Drive factor** from
0.25× to 4×. It scales the verified native Drive-gain path. Above 1× the original
game also skips its normal party checks in the two verified Drive availability
consumers. This is a combined mission rule; it does not set Drive depletion
speed or unlock Forms. Set 1× to return these rules to the normal factor.

Rewards: **Mission Drive Boost** (2×) and **Mission Drive Drought** (0.5×).
The setting lasts until mission-state reinitialization or another change to
that value. An already matching setting does not consume viewer points.

All three actions have correlated native results. An uncertain request is never
automatically repeated. There is no delayed restoration into a replacement ship
or mission and no automatic profile replay. Each reward has English and German
text. Reward templates are included locally; no channel was modified.

## Research and verification

The new evidence also closes several resource and scheduler questions for
**M_EX500** and **M_EX950**. Both still have unguarded later allocations in the
original game. A check at spawn time cannot protect these later effects and
workers. They have therefore not been added to the reinforcement allowlist.
The new dossiers record concrete failure paths and the remaining implementation
requirements; they do not claim these candidates are impossible.

Native readiness uses bounded checks and cached observations; actions revalidate
their current context. No new persistent hook or background game scan is added.
This is not a measured live FPS result.

See the package's `Validation.json` and `Validation/` logs for the native,
Core/Twitch, offscreen UI and packaging checks. Original-byte verification and
isolated memory tests do not establish live gameplay stability. No game was
launched or injected, no save was changed, and no real Twitch reward was redeemed
for this release.

Restart KH2 before connecting to load the new bridge. The overall analysis
remains open. As requested, subsequent “weiter” work includes implementation of
usable findings, suitable rewards and a verified portable EXE.
