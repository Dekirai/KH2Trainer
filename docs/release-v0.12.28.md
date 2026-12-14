# KH2 Trainer 0.12.28

This release adds **7 manual actions, 26 catalog entries and 9 Twitch rewards**,
and expands enemy reinforcements from two to four supported types. The complete
catalog now contains **535 entries and 119 rewards**.

## Combat: hit windows

Under **Combat → Attack mechanics**, choose the player or the locked eligible
ordinary enemy and arm one rule for 1–30 seconds:

- Scale the native protection window against a different attack group (0–4×).
  This applies only to recipients that actually use the native group protection.
- Shorten a newly created repeat-hit interval to 25–100% of its original length.
- Prevent eligible attacks from repeating through newly created hit timers,
  including timers the game creates after a blocked follow-up contact.
  Existing timers, new attack objects and special bypass attacks retain their rules.

A separate button ends a manual session. The rules adjust only newly written
native tracker state from eligible contacts. Stopping prevents subsequent changes;
already accepted native timing is not rewound. The session ends on timeout,
recipient/lifetime or scene changes, connection loss, reset or hook conflict.
Twitch sessions have separate ownership and cannot be stopped by the manual button.

New rewards: **Long Hit Protection**, **No Group Hit Protection**,
**Rapid Hits on Player**, **Rapid Hits on Enemy**, **One Contact per Attack**
and **Enemy Repeat-Hit Protection**. Each has an English and German description.

## Gummi Ship: medals and Drain

Under **Gummi Ship → Flight**:

- Add 1–30 medal progress units using the original counter and level rules.
  This does not create a pickup, add pickup points or play pickup audio.
- Apply the current mission's native medal penalty without damaging ship HP.
  The best level reached is preserved. The penalty at maximum level depends
  on the native mission variant.
- Request discharge of the installed **Drain** ability while it is absorbing
  and has reached an eligible level. Confirmation means the native state changed
  from absorption to discharge; the subsequent game update controls its effects.
  This neither equips nor unlocks Drain and does not promise that a shot hits.

The three corresponding rewards are **Gummi Medal Boost**, **Gummi Medal Penalty**
and **Release Drain**. They require a suitable flight, not a controllable field
Sora. Each result is correlated to its request; an uncertain action is never
automatically repeated or reported as successful.

## Reinforcements and performance

The existing reinforcement action and reward additionally admit the original
**M_EX020 (object 302)** and **M_EX060 (object 1)** models when already loaded.
They use the factory's default appearance and verified loaded motion resources.
The existing maximum remains three owned reinforcements. For the new types,
successful allocation and initialization alone are insufficient: a matching
native child script and selected motion must be observed before confirmation.
Failed initialization requests normal retirement, with no automatic respawn.

Reinforcement readiness no longer performs its previous repeated full player
control inspection. New feature readiness is bounded and cached; the contact
interception is installed only for its active session or retained inert cleanup.
These are code-level reductions in work, **not a measured live FPS result**.

## Validation scope

The package's `Validation.json` and `Validation/` logs contain the complete
build, native synthetic tests, Core/Twitch tests and offscreen UI checks. Tests
cover original-byte guards, ownership, context changes, delayed/uncertain results
and cleanup. The private exception-routing fixture runs in its own test process.
No game was launched or injected, no save was changed, and no real Twitch reward
was triggered for this release. Static evidence and isolated tests do not establish
live gameplay stability or performance.

Restart KH2 before connecting this version so the new native bridge is loaded.
Further candidates remain open, including M_EX500/M_EX950 spawn admission and
effect/resource lifetimes. This release does not claim an exhaustive analysis.
