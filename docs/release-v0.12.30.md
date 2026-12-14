# KH2 Trainer 0.12.30

This release integrates **7 manual actions, 28 catalog entries and 4 Twitch
rewards**. The full catalog contains **576 entries and 128 rewards**. The new
controls use the existing dark interface.

## Missions

Under **World → Missions**, pause normal increases and decreases of the active
mission gauges for up to 120 seconds. A manual duration of zero lasts until
stopped. Direct script reinitialization and other meters remain independent;
skipped changes are discarded, not replayed later. The pause ends when its
mission, registration or configuration changes. A dedicated release control
ends manual pauses; Twitch pauses remain owned by their live effect.

Reward: **Pause Mission Gauges**, 20 seconds by default.

## Orbs

Under **Combat → Loot**, pull up to 32 eligible settled orbs to the player's
pickup position. This moves existing orbs, without creating or granting items.
The normal game pickup rules still decide the result. HP orbs are skipped in
Anti-Form. Readouts distinguish the requested maximum and actual positions
moved, including partial operations interrupted by a scene or context change.

Reward: **Pull Orbs**, up to eight existing eligible orbs. Confirmation means
positions were moved, not that any particular HP, MP or other gain is guaranteed.

## Gummi flight

Under **Gummi Ship → Flight**:

- **Hold installed Drain** for 1–30 seconds of native absorption. Requires an
  installed, idle ability and its physical input released. The timer starts
  only after native absorption is observed. It does not unlock or equip Drain.
  Release returns to normal player input; holding the physical button can keep
  the ability active afterwards.
- **Perform barrel roll** requests one normal roll. Current movement determines
  its direction. An existing roll or simultaneous physical roll input prevents
  a new request. A separate action cancels a pending manual request; it does
  not reverse an already executed roll.
- Readouts show preparation, absorption, cleanup, remaining time and the last
  roll result. Flight actions do not require a controllable field Sora.

Rewards: **Hold Gummi Drain** (10 seconds by default) and **Gummi Barrel Roll**.
The game must actually absorb or begin the roll before the corresponding reward
is confirmed. Ship replacement invalidates the old request, including a factory
reusing the same address. A missing optional follow effect is skipped only
during this trainer's own roll.

All four rewards include English and German text. Their templates are local;
this release does not create rewards on the Twitch channel. Uncertain actions
are not automatically replayed. Cleanup retains ownership until release is
confirmed, including during loading or temporary loss of usable game state.

## Verification scope

The implementation is bound to original executable bytes and checked with
isolated native fixtures, managed ownership/receipt tests, offscreen UI renders
and portable-package checks. See `Validation.json` and `Validation/` in the
package. These checks do not establish live gameplay stability or measured FPS.

No live game was launched or injected and no real reward was redeemed for this
release. Restart KH2 before connecting to load the new bridge.

The broader investigation remains open. Additional unnamed script-bank probes
and the previously documented M_EX500/M_EX950 resource lifetimes remain
unresolved; they are not exposed as placeholder controls. As requested,
subsequent “weiter” work includes implementation of usable findings and rewards.
