# Temporary shortcut input in KH2 0.12.43

Steam 1.0.0.2 x64. These are RVAs in hexadecimal, offsets in decimal. The reproducible code and table spans live in [the native evidence](../shortcuts-native-20261212/observed-spans.json). The executable identity is checked before reading any offsets.

## Why this applies only to menu 5

The three FIELD_COMMAND callbacks at 5C4C78 point to 3F29E0, 3F2470 and 3F22E0. IDA shows the first rebuilding a four-entry shortcut list. At 3F24BB the second uses bit 23 of the input object at controller +2792, checks 3B27E0 (override at +2590), and passes 5 at 3F24D7. 3B1F30 selects controller +40 + 128 × 5. The ordinary and alternate command lists occupy different addresses. List 10 takes an early path. Neither menu selection nor the cursor reset at 3B1B70 / 3B1B80 rewrites the four rows. The cursor and previous command are at +116 and +120.

For menu 5, 3B12B3 reads pad +8. Starting at list +26, the loop uses one-based position bytes to index four QWORD masks at 5C4EE0. The step is 12 bytes. The first matching row wins. At 3B12FB the command comes from list +22 + 12 × index. Empty and special command 454 take other branches. At 3B1312, 3B21D0 checks list +25 + 12 × index against 4. A lower status proceeds via the virtual callback at +32. For menu 5 the callback resolves the selected command using 3B68B0, then dispatches through 3B22D0. The game retains control of costs, targets and legality. An eligible input never guarantees that a spell was cast.

## Scope and lifetime

The existing combat callback runs only during a round or its original combat request. On a relevant edge, the filter temporarily exchanges two position bytes or changes the status of eligible nonempty commands to 5. A finally block restores matching bytes on the same list. A foreign change cancels the lease. Neither controller input, global masks, save WORDs, commands, quantities nor the other menu lists are edited. A no-edge callback validates readiness at most once per publication and does no row writes. The active flag means the callback was able to apply its rule, without claiming that the user pressed a button. It is withdrawn on a failed publication. When idle there is no installed shortcut filter.

| Slot | Contract |
| --- | --- |
| 672 | Manual action 1672 takes mode, current ticket and pair code. All zero stops a manual round. |
| 674 | Status bits 0–1 mode, 2–3 first slot, 4–5 second slot, 6 effective, 8–9 source. Mode 1 exchanges positions, 2 blocks shortcuts. Source 1 is manual, 2 is Twitch. |
| 675–678 | Two low/high 32-bit pairs for owner and bridge identity. |
| 679 | Fresh one-use ticket up to 52 bits for eligible starts only. |

Twitch action 1674 takes start flag, mode, owner and bridge halves, ticket and pair code. Pair codes are 4 × first + second with zero-based first below second, or zero for a lock. A release supplies the same identity and pair with a zero ticket. An uncertain acquisition is never replayed. A matching release can run even in menus. Normal expiry is 30 seconds from manual activation or the configured active duration for Twitch. The native fallback ends an unattended Twitch round after 15 minutes at the latest. Connection loss and changed actor, binding, form or layout end it earlier.

## Reproduce

From the source root, using the supported Steam installation, run

```powershell
$Game = 'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-'
python -B docs/research/shortcut-round-20261212/verify.py "$Game"
.\tests\KH2Trainer.Bridge.Tests\run-tests.ps1 -Suite ShortcutRoundTests,ShortcutPlannerTests,CombatExpansionTests,PlayerBridgeTests,TrainerPerformanceTests
```

The Python model covers seven statuses on each of four rows, all 16 simultaneous input masks and each eligible pair. Native tests forward to an isolated test callback, including reentry, exceptions, lost ownership, input blockers and teardown. No physical input, live game, real inventory, streaming connection or save file was used. UI labels deliberately use positions 1–4. A specific keyboard or gamepad mapping has not been established.
