# KH2 Trainer v0.12.24

## Correct protection and audio readouts

Later source changes reused two audio snapshot slots for lethal-hit protection.
The frame publisher writes combat values first and audio request counters later,
so an audio counter could replace the displayed protection value and the value
observed by the reward engine. The packaged v0.12.23 predates these additions.

The audio request counters retain slots 482–484. Lethal-only protection and its
mode now use slots 499–500, and the lethal-only command uses 1499. The catalog,
native publisher and Twitch reader agree on these separate values. A bridge that
does not publish the new capabilities cannot report the new protection state.

## Current features

This source includes 388 feature entries and 72 reward definitions. Additions
since the older package include Guardian Angel, Ouch!, Walk Only, Overtime,
Time Out!, Time Crunch and Score Bonus, together with mission-clock freezing and
additional play-time, STATUS, Gummi and actor-observer readouts.

The Twitch Drive reward Revert lock remains included. The Asset Explorer remains
absent from normal navigation; its retained source files and Core parsers do not
provide an accessible Asset Browser page. The README now reflects that layout.

## Regression coverage

The targeted frame test publishes different audio counters and protection values
together, changes the counters, and then invalidates the audio signature while
checking that the protection state remains independent. Decoder tests reject
legacy audio observations as protection state.

The Gummi test compile failure came from a duplicated block declaring the same
locals twice. Removing its second copy preserves the unique tests. The frame-time
integration fixture explicitly requests fresh snapshots for its two observations,
while retaining the production 100 ms publication cadence.

The missing historical code-behind for the retained Inspector test view was
restored unchanged. Its private BDX/Motion/contact fixtures also pass independently
of the normal navigation, which still has no Asset Browser entry.

The package's Validation directory records the complete native, Core, Twitch and
offscreen UI test results for the packaged source. These use private memory and
fixtures; no live KH2 session, Twitch account or save file is used. Restart KH2
before connecting the new bridge.

## Research status

Three independently reviewed studies add concrete findings for retained texture
pointers, the packed-pointer region table and animation-controller writes. The
global ledger now records specific findings for 2,564 of 36,451 native functions.
A specific finding is not proof of a complete function or game-wide semantics.

The production Motion read scope and host payload transport remain incomplete.
This release does not enable dynamic MSET replacement on the strength of these
bounded studies. The original executable remains unchanged.
