# Party eligibility for natural Antiform and Mickey

The Steam build uses two different partner tests. The trainer displays both during stable base-Sora scenes. Each readout describes a single prerequisite. Eligibility for a special form also depends on combat, the form roll and the alternative Final outcome. Mickey requires a mission with the rescue permission and a successful rescue roll.

| Situation | Natural Antiform party requirement | Mickey party requirement |
| --- | --- | --- |
| Empty slot, unlisted actor, or actor with either native invalidation flag | Missing partner | The game skips that slot |
| A valid partner has a native pause/block condition or an eligible actor with a backlink to the partner | Partner unavailable | Blocked |
| A valid partner's Drive-only flag is set, or its saved world roster marks that partner unavailable | Partner unavailable | No effect on this check |
| Active mission's Drive-gain/party-rule float exceeds 1 | Waived by mission | Ordinary partner check |
| Both valid partners pass all applicable conditions | Ready | Party permits the roll |

## Static evidence

* The initial game-over decision at RVA `3FC7A0` first checks the game-over kind and the mission flag. Its party loop and the subsequent roll at `3FCE10` each skip invalid slots and reject a valid partner when `3C3950` returns false.
* `3C3950` checks partner flag +396 mask 0x4000, actor pause predicates and owner backlinks. The native actor list excludes actors with either invalidation flag (mask 0x10080000). The backlink check ignores type mask 0x40 on the holder. A blocked global window, a stopped actor or native actor update mode can therefore matter even with both party portraits present.
* `400740(6)` normally requires two valid slots whose object rows have nonzero character IDs. `3C38F0` adds actor +2488 bit 2 and the current world's saved party rules. In `3E37F0` the assembly passes the partner character ID to `3E3830`. It searches four saved selectors. The first matching slot is blocked if it is slot zero, its top bit is set, or its selector appears in the list of partners held for a form. No match passes this saved-roster part of the test.
* The mission float at active storage +1704, returned by `3A3990`, can waive the party requirement. The byte at mission descriptor +14, returned by `3A3950`, separately scales the ordinary Anti roll. An override flag 0x8000 at `421D60` makes the first random roll's threshold 100. The party test precedes this override, and combat eligibility still follows.
* `3F4C30` loads the `memt` member from the system archive. `3E2E90` binds its 52-byte rows. `3E2EB0` applies rule conditions, then updates 18 model selectors from each qualifying row. In the 37 original rows from `03system.bin`, all 94 distinct nonzero model IDs exist in the retail object table. None is a context-sensitive object alias in `3DFEB0`. Selectors 1 and 2 consistently resolve to character IDs 2 and 3, including seven model variants each. Selector 3 can represent ten different world-party character IDs. The display resolves the active object and world selectors instead of assuming Donald and Goofy fill every team.
* The former trainer ledger already documented the broad common actor test and the mission Drive-factor bypass. This pass verified the two distinct slot policies, the saved roster decision, its retail data coverage and the newly published results.

## Verification and coverage

The IDA evidence covers 27 spans and 4,053 bytes, independently compared with the original Steam PE. The readouts check the 24 decision/lookup code spans at publication. The remaining three document how the member table is loaded. Source identity, span SHA-256, native pin digests and lengths are in [party-ida-spans.json](party-ida-spans.json).

Run `python verify-party-code.py "path/to/KINGDOM HEARTS II FINAL MIX.exe"` and `./verify-world-party-models.ps1 -Game "path/to/KH2 installation"`. The model verifier reads the two retail members from HED/PKG. The [model roster](world-party-models.json) records the source hashes, selectors, character IDs and original model names.

The isolated PartyGateTests exercised 196 checks using the installed executable as a data-only code fixture. Each partner/result observation uses a single bounded actor scan, two saved-party lookups of at most four slots each, and a fresh 12-region data budget. The maximum is 192 actors. An unresolved Drive-only input leaves the independent Mickey result available. Unknown code or a broken common party list suppresses its dependent results. The shared memory reader also passed the 73 existing Jafar checks.

| Synthetic field sample | Mean | Maximum |
| --- | ---: | ---: |
| Ordinary four-actor field | 0.13946 ms | 0.43780 ms |
| Complete 192-actor list | 0.13003 ms | 0.52990 ms |
| Region budget exhausted by fragmentation | 0.11335 ms | 0.18750 ms |

The measurements include original-code verification and result publication for this observer over 100 samples each. Shared snapshots are scheduled at most once per 100 ms. These measurements cover the new observer on a synthetic field. Live game timing and FPS remain unmeasured.

