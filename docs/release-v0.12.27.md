# KH2 Trainer 0.12.27

This release brings the newly researched combat and Halloween Town mechanics
into the trainer: **11 new manual actions, 53 catalog entries and 10 Twitch
rewards**. The complete catalog contains **509 entries and 110 rewards**.

## Manual controls

- **Combat → Attack mechanics:** adjust natural horizontal launches, vertical
  launches and recoil on the locked eligible enemy; repeat a registered action
  that the enemy naturally starts through attack contact; or combine both.
  These sessions last 1–30 seconds and offer a separate manual stop.
- **Combat → Attack mechanics:** separate brush, dice and card attack profiles
  control first-hit power, follow-up power and repeat-hit interval. A manual
  profile can last up to 120 seconds, or use a zero timer until reset. These
  modify the traced original attack data wherever it is used. The separate
  card contact probe remains unchanged. The dice second-phase power is retained;
  its repeat-hit interval follows the dice profile.
- **World → Gifts:** drop 1–3 carried gifts in the supported Halloween Town
  collection mission. Only confirmed creations reduce carried stock. The normal
  mission counter and pickup rules remain active. This is not an inventory grant.
- **Advanced → Combat:** inspect the most recently observed reaction parameters,
  effective reaction, native movement and registered contact action.

Settings that depend on a target, active mission or loaded resources become
available only in a suitable context. Attack-profile power values are coefficients,
not a promise of fixed HP damage. Stopping a reaction modifier does not reverse
movement or actions the game has already accepted.

## Twitch rewards

Heavy Enemy Knockback, High Enemy Launch, Enemy Contact Echo, Heavy Dice,
Gentle Dice, Rapid Cards, Gentle Cards, Heavy Brush, Gentle Brush and Drop One Gift.
Each timed reward has its own native ownership and duration. Ending it cannot
reset another reward or a manual session. Unconfirmed requests are not repeated
automatically. Gift drops can reduce the active collection mission's progress.

## Validation and delivery

The package is built from the current native bridge and includes its matching
managed application, feature catalog, user guide, sources and validation logs.
Native fixtures, Core tests, Twitch simulations and offscreen WPF tests cover
positive paths, invalid inputs, ownership, context changes, partial failure and
cleanup. These checks **do not replace live gameplay or live Twitch testing**;
neither was performed for this release.

Restart KH2 before connecting this version so its newly embedded bridge is loaded.
The shared-memory layout remains protocol 5; older bridges do not advertise the
new capabilities. The previous v0.12.26 package is preserved.

The project instruction now records the user's preference: **“weiter” means
continue the investigation and integrate usable findings, including suitable
rewards, into a new tested portable build.**

See the contracts and evidence under `research/mechanics-implementation-20261102`
and the earlier findings under `research/mechanics-discovery-20261102`.
