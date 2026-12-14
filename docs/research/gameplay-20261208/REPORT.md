# Gameplay findings, 8 December 2026

## Original build

REA identified the original Steam executable as x64 with SHA-256 `9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed`. The IDA database represents the native view. The verification script compares 26 IDA spans totalling 2,381 bytes directly with that original executable. The hashes and REA evidence ID are recorded in [ida-spans.json](ida-spans.json).

## Natural Antiform and rescue selection

The natural Drive decision at RVA `421D60` looks up the current saved Anti Points in the form-level table. It tests the old point count before incrementing it. On the ordinary branch the chosen base percentage is multiplied by the returned mission factor. The ability/parameter flag `0x8000` takes a separate branch. The engine checks further conditions after the roll, including combat eligibility and a possible Final Form selection.

The mission loader at `3A4550` selects the first type-2 entry from the active mission archive. The function at `3F0040` returns the entry's data pointer. The getter at `3A3950` returns byte 14 of that descriptor, or 1 when no mission is active. The 303 locally named US mission archives were independently read from the installed retail HED/PKG. Of those descriptors, 47 specify ×0, 208 specify ×1, 35 specify ×2, 12 specify ×4, and one specifies ×10. The trainer shows the factor for the active mission. A published factor does not predict the eventual form on its own. [Retail results](mission-anti-factors.json) · [Retail verifier](verify-mission-anti-factors.ps1)

In the original `00battle.bin/fmlv` table the base tiers are 0%, 10% and 25%, starting at 0, 5 and 10 points. The `03system.bin/pref/sstm` parameters deduct 6 points on the Antiform outcome and 10 on the Final outcome, stopping at zero. The manual editor and Twitch wager operate on the saved point count and leave the actual form decision to KH2.

Mickey’s rescue decision at `3FC7A0` and `3FCE10` uses the higher of a minimum threshold and a decay factor raised to the saved number of uses. The parameters in the original `sstm` are 0.5 and 0.8 respectively. For zero through four uses, this gives thresholds of 100%, 80%, 64%, 51.2% and 50%. The use and appearance counters are separate. A confirmed Twitch reset changes the use count while retaining the appearance statistic and checks the published threshold. The mission and party must still allow rescue.

Run `python verify.py "path/to/KINGDOM HEARTS II FINAL MIX.exe" --assets "path/to/extracted/kh2"` for the executable and gameplay-table checks.

The only ×10 descriptor in this set is `EH24_MS110`. Program `0x47` in the original `eh24.ard` selects mission `0x010E` and spawn set `b_40`. The 48-byte descriptor contains that mission ID at offset 2, message `0x4C9B` at offset 10 and multiplier 10 at offset 14. The corresponding English and German room messages name Xemnas. The retail mission archive SHA-256 is `19ddabe0d5fbf3feaed8d956bf4644eb63f852f436c79814d082a20fa2fea975`. Other Xemnas missions use their own descriptors.

## Dschafar / Jafar

The original object table, journal, mission programs, placed objects, flight paths and script establish two identifiable routes for the ordinary Jafar combat model in Agrabah. The actor owns its path. Native path setup and retirement update the registry, and a direction lock takes precedence over path-target comparisons. See the [mission-specific evidence](jafar-assets.md) and [original asset verifier](verify-jafar-assets.ps1). The monitor reads the segment, target and direction. At the configured upper bound of 192 actors and 96 paths, 100 synthetic observations averaged 0.180 ms with a maximum of 0.345 ms. A deliberately fragmented fixture reached the region-query budget and stopped at a mean of 0.017 ms. Another room exited in less than 0.0001 ms on average. Each sample starts fresh. The packaged native fixture records its own run and timings. The exact route timing in live gameplay has yet to be measured.

## Xemnas, stasis, mission thresholds and score

The pause for one targeted enemy stops its ordinary actions and action-script timers while other actors and previously emitted projectiles continue. The Xemnas dragon-flight control requests only an existing neighboring route section. A managed receipt now checks both the native dispatch identity and the sign of the observed section change. Switching the selected direction in the UI immediately re-evaluates that direction’s availability.

The laser fixture used 2,000 callbacks per run and the same three actors for both measurements. Sharing a single list-validation pass for the three actor-generation checks reduced the measured mean from 3.597 ms to 1.468 ms per active callback on this machine. The original-function body was a fixture. The 600-step cadence test returned 800, 792, 400 and 201 primary emissions for spacings of 100%, 101%, 200% and 400% in both runs. These are isolated callback measurements. Game FPS is unmeasured.

The original mission counter path at `3FBAE0` leads to threshold handling at `3FA230`. A single increment can finish an objective or trigger an event, so the mission joker uses the acknowledged command as its receipt. The Gummi score path at `207A50` preserves the low damage digit for awards in units of ten. Its reward checks a score increase on the same route and variant after dispatch. Ordinary scoring during that interval can also contribute to the observed total.

## Coverage

This pass covers the identified gameplay decisions, original mission descriptors and actor path variants. The typed Agrabah survey decoded 220 of 224 area-spawn sets. Four referenced entries in al08 have a different block layout. Their byte streams contain no literal little-endian 16- or 32-bit value 1593. Their record semantics and indirect links remain open. The broader function inventory also contains native routines with no verified gameplay interpretation.

