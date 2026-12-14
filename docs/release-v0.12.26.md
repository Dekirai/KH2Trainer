# KH2 Trainer v0.12.26

The REA expansion adds manual controls and Twitch rewards for native camera motion,
combat requests, mission combos, Gummi reactions, screen pulses, loaded sounds and
enemy action practice. New actions use the current scene and the game's actual
resources. Their results distinguish an accepted request from a completed animation.

## Controls and rewards

| Where | Manual controls | New Twitch rewards |
| --- | --- | --- |
| Camera & Display > Camera motion | Orbit or dolly a held camera; apply a normal-camera distance preset; start and stop a timed orbit | Camera Carousel Left / Right, Close Camera, Wide Camera |
| Combat > Actions | Request an available summon, partner limit or current combat reaction; distract a locked enemy; retire one eligible enemy attack object; cancel a manual pending request | Four named summons, Partner Limit, Reaction Assist, Distract Enemy, Stop One Enemy Attack |
| Combat > Practice | Repeat the target's currently registered action; show its script action name; push or pull an eligible target | Enemy Encore, Push Enemy Away, Pull Enemy Closer |
| Combat > Reinforcements | Add and retire temporary enemy reinforcements | Enemy Reinforcements |
| World > Missions | Reset or increase the registered mission combo while preserving its peak | Mission Combo Boost, Break Mission Combo |
| Gummi Ship > Flight | Bounded horizontal or vertical displacement and spin reaction | Gummi Turbulence |
| Camera & Display > Effects | Native white or black screen pulse, automatically fading away; bounded screen-image rotation | Whiteout, Blackout, Screen Spin Left / Right |
| Audio > Sound effects | Play a sound from the loaded effect bank; stop the trainer's own playback | Surprise Sound |

The existing Flashbang keeps brightness **5000**. Whiteout is a separate opaque
overlay and does not depend on the scene's brightness response. Pulse speed choices
are native fade presets, not promises of a particular wall-clock duration.

Camera orbit takes temporary ownership and releases only its own camera. It ends
on its native deadline or when the scene or camera ownership changes. It cannot
be extended indefinitely by repeated rewards. Normal-camera presets are applied
once and preserve the game's collision path; the game can subsequently adjust them.

Screen Spin rotates the captured screen image rather than changing Sora's camera.
It temporarily supplies parameters only during the normal screen draw and returns
them immediately afterwards. Story and transformation effects have priority.
The reward is confirmed only after a matching native draw returned. Its maximum
duration is 30 seconds, and repeated redemptions queue instead of extending it.

Summons and limits retain normal costs, unlock requirements and party conditions.
They are distinct from the existing unrestricted manual Drive Form controls.
Genie is rejected when no eligible unlocked form exists, avoiding a native
division-by-zero path. Reaction Assist handles an eligible combat reaction against
the locked enemy, not arbitrary story or interaction commands.

Enemy Encore repeats only the exact current registered action with an empty queue.
Its confirmation means that the native queue consumed the request. It does not
promise that a particular animation completed or that every boss phase is safe to
substitute. Target impulses use the native one-shot movement and collision path.
Attack cancellation retires one qualified attack object; animations and later
attacks can continue. Distraction changes an eligible automatic fallback target;
the enemy's script can choose a target again.

Sounds use an exclusive playback identifier and stop after three seconds if they
have not already ended. No guessed sound names are shown. The index is bounded by
the currently loaded bank. Stopping one trainer sound does not stop unrelated game
audio. Native screen fades never overwrite an active story fade.

Enemy Reinforcements adds one temporary copy matching the currently locked enemy.
It supports the verified ordinary enemy types M_EX010 and M_EX050, with their
original resources already loaded. Up to three trainer reinforcements can exist.
Each lasts at most 120 seconds; expiry or Stop All requests normal native
retirement, which may finish later while the game releases references. The reward
requires its own initialized actor and retains cleanup ownership until removal.
Manual Stop affects only manually created reinforcements. Defeating these enemies
can grant normal EXP and drops. This is not a generic enemy or boss spawner.

## Request ownership and validation

Queued rewards carry their own request identifiers. A simultaneous manual action
cannot count as the reward's successful result. An uncertain acknowledgement does
not automatically repeat a one-time action. Pending combat requests can be
cancelled by their owner during loading or connection cleanup. Timed camera cleanup
also works without playable character control.

The dark interface, real world names, second-Keyblade safeguards and Twitch
Drive-Revert lock remain included. The new readouts use the existing 100 ms
publication cadence. This is not a measured claim about live FPS.
Attack-object inspection now skips the global contact list entirely when the
target has no attack objects. Its remaining bounded list walk uses linear cycle
detection instead of repeatedly scanning the visited prefix. The temporary
enemy-motion callback is removed after each finished or cancelled impulse.

The package's Validation directory records private native fixtures, Core and Twitch
tests, and offscreen WPF checks for this source. No running game, saved game or
Twitch account is used by these tests. Live behavior remains untested.

**Restart KH2 before connecting this version.** The expanded communication layout
requires the new native bridge. An older bridge is rejected instead of interpreting
its values with the new layout.

Research and remaining limits are documented in
[expansion-implementation-20261101](research/expansion-implementation-20261101/RESULTS.txt).
