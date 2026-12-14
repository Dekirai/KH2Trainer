# Native command challenges: bounded evidence

The supported retail executable is SHA-256
`9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed`.
The investigation targets ordinary Sora Attack, Magic and Item commands as useful
manual challenges and timed Twitch rewards. Exhaustive binary coverage is no
longer the user objective. This study uses offline IDA and original executable
bytes; it does not claim a live-game test.

## Findings

The existing independently reviewed command-mask mechanism is reusable for roots
1, 2 and 3. `3B6CB0` follows command aliases until row ID equals row type/root,
then tests the form-index bit of WORD+44. `401D60` returns unavailable status 5
when that bit is set for the admitted actor. The original review, complete code
pins and bounded system-BAR binding remain in
`../drive-revert-lock-20261013/original-command-review.md` and the native source.
The new implementation must validate each selected terminal root at runtime;
it must not call the game's unbounded alias walker on host-provided IDs.

The additional bodies here establish the menu and shortcut consumers:

- `024560` installs the FIELD_COMMAND vtable at `5C4C68` into the global command
  object. Vtable offsets +16, +24 and +32 identify `3F29E0`, `3F2470` and
  `3F22E0`. Runtime pointer checks must account for image relocation.
- `3B2340` calls virtual +16 before virtual +24 in the ordinary update path.
  Availability is rebuilt before handling normal command-menu input.
- `3F2600` chooses command 1 for ordinary Attack. Its other branches include
  special-world command 136, Wisdom command 365 and command 541. These branches
  are not evidence that every possible attack action shares root 1.
- `3F29E0` constructs the normal Magic list at command-object +168 with
  `3B1840`, the Item list at +296 with `3B0F20`, and the four shortcut entries
  at +680 with `3B0F20`. The ordinary main menu uses roots 2 and 3. Limit Form
  replaces Magic with command 707 and also substitutes shortcut commands; it is
  outside the supported base-Sora challenge policy.
- Both list helpers call `402130`, which stores the result of `401D60` in
  entry BYTE+5. Empty items can become unavailable status 6. A parent submenu
  entry can become status 1 even when every child is unavailable: a root menu
  need not look disabled for its leaf commands to be blocked.
- `3B11E0` handles the shortcut button table as well as normal menu selection;
  both paths call `3B21D0`. That function requires selected entry BYTE+5 <4
  before virtual +32 can submit the selection. `3F22E0` then handles submenu
  navigation or forwards the selected row to `3B22D0`.

The command names are corroborated by the primary
[OpenKH command dictionary](https://openkh.dev/kh2/dictionary/commands.html).
The [system-table format](https://openkh.dev/kh2/file/type/03system.html) documents
48-byte CMD rows and the form-disable field at +44. Runtime form indexing and
control-flow conclusions here come from the original PC executable, not from
that page's form-label table.

## Implementation policy and limits

Exactly one challenge is active at a time. Attack, Magic and Items correspond
to terminal roots 1, 2 and 3. The trainer adds only bit 0 (`0x0001`), for normal
Sora; it preserves all original form bits. Acquisition requires controlled base
Sora and no pending Drive transition or Twitch Revert lock. A manual form change
retains ownership but makes the challenge ineffective, so the Twitch timer
pauses until base Sora returns. A known switch to a different player character
starts cleanup and ends ownership: another character can also use form bit 0,
so merely reporting a pause would leave the global restriction in effect.
Twitch form rewards wait for challenges to end.

The effect does not cancel already submitted actions: `405440` does not recheck
the mask. It does not promise to block partner AI, trainer actions, scripts,
every reaction command, summons or Limit Form moves. Likewise, command 1's mask
does not by itself establish a universal no-damage or pacifist mode.

Manual and Twitch ownership are distinct. A fresh snapshot must identify the
same mode, source, owner and bridge and report current effectiveness before a
Twitch start is confirmed. On cleanup, the native component revalidates the
binding and expected mask, then conditionally removes only the bits it added.
Foreign changes are never overwritten or automatically reacquired. Pending
cleanup continues without an active player and after a lost host heartbeat.
An unobserved same-value external writer or in-place ABA is not detectable.

## Reproduction

Run `py -3 -B docs/research/command-challenges-20261101/verify.py` from the repo.
The verifier checks the complete original-file hash, 11 full IDA bodies against
5,194 original bytes, all 1,347 instruction boundaries with Capstone, 48 bytes
of vtable data, completed capture counts and 14 explicit semantic instruction
anchors. `evidence.json` preserves full disassembly and pseudocode. The final
`verification.json` records success. Existing mask/alias/availability evidence
is reused explicitly rather than counted as newly discovered functions.

This is bounded static evidence plus a runtime guard design. Private native,
managed ownership and offscreen UI tests cover implementation behavior
separately. No save file, running game or real Twitch account was changed.
