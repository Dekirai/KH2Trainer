# KH2 Trainer v0.12.25

## Command challenges

**Combat > Practice > Command challenge** offers one choice: Off, Attack blocked,
Magic blocked or Items blocked. A nearby status shows whether the challenge is
effective, paused or restoring commands, and whether it was started manually or
by a Twitch reward.

The three new timed rewards are **Angriffsverbot / Attack Lock**,
**Magiesperre / Magic Lock** and **Itemverbot / Item Lock**. They share one queue
group, so viewers cannot stack all three restrictions. A manual trainer change
cannot replace a Twitch-owned challenge. End the reward in the Twitch live
effects panel or use Reset All to stop it.

The challenge uses the game's existing command availability checks. It applies
to ordinary commands and shortcuts while controlling base Sora. Already started
actions finish. Scripts, partner AI, direct trainer actions and special commands
are outside the validated scope. Root submenus can remain accessible while their leaf
commands are unavailable.

A manual Drive Form temporarily pauses challenge effectiveness and the reward
timer. Switching to another player character ends the challenge and releases
its restriction. Twitch form rewards and command challenges wait for one another. Magic
Lock and Unlimited MP also wait for one another; the other challenges can be
combined with Unlimited MP. Existing manual settings are not changed for this
coordination.

Only base-form bit 0 in the selected command root is added. Original form bits
are preserved. Ending a challenge removes only the trainer's own change after
checking that the same command table and expected value still exist. Cleanup
can finish without a playable scene and after the host heartbeat expires. A
foreign table or mask change is not overwritten or automatically reacquired.

The command table is not scanned while the challenge is off. Full active checks
use the existing snapshot cadence rather than adding table scans on each frame.
This is a code-level performance property, not a measured live FPS result.

## Gummi Air Support

**Gumi-Luftunterstützung / Gummi Air Support** requests the installed special
weapon once, using existing ammunition. It waits for a living ship, available
stock and the ready weapon phase. It does not grant ammunition or automatically
continue a combo. Outside a Gummi mission the redemption is refunded.

An acknowledged request is not proof that a shot hit or even fired: the native
ship update still decides whether to consume it. An unconfirmed dispatch is
refunded and never repeated automatically, preventing a lost acknowledgement
from firing the same redemption twice.

## Retained behavior and evidence

The Twitch Drive reward **Zurück / Revert** lock, unrestricted manual Drive
controls, second-Keyblade safeguards, dark UI, real world names and brightness
5000 for Flashbang remain included. The Asset Browser stays absent from normal
navigation. No live game, Twitch account or save file is used by the automated
validation workflow.

The focused IDA study is in
[command-challenges-20261101/report.md](research/command-challenges-20261101/report.md).
It verifies 11 complete menu/shortcut bodies against the original executable and
reuses the existing reviewed root-mask mechanism. Exhaustive binary coverage is
no longer the research objective; the retained global ledger is historical
research context, not a release completion target.

The package's Validation directory records the tests for its exact source. Those
tests use private native memory, fake Twitch redemptions and offscreen WPF
rendering. They do not substitute for a live gameplay test. Restart KH2 before
connecting the new EXE so that the updated native bridge can be loaded.
