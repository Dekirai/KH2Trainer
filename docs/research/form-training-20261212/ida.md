# Drive and summon training on Steam

## Scope and reproducibility

The local REA PE inspection identified SHA-256 `9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed` (resource evidence `ev_71c4f1352227c563be1d364eca1214e1d783277f3ef3c8b3e1955a7b7a813d35`). The gameplay findings below come from IDA and the matching game tables. The addresses below are RVAs, relative to 0x140000000. [Reproduce the original tables](README.md) using the supplied script.

## EXP and growth

* 3E8380 checks 3A3C40, resolves the save record for the actor's current form and adds the earned amount to the record at +4. The comparison at 3E8477 uses cost +4 of the current row, keyed by 16 × form + level. On promotion the game looks up the new level and subtracts the old cost at 3E8642. 3E864A clears overflow at the current limit.
* The loop at 3E8408 starts at 2 and adds one for each of the five owned forms. 3C3EF0 reads the form IDs at 5C5D08. 3C4720 checks the unique-item bit for these entries. Locked Final's record has a separate use for unlock attempts. Training skips locked records even if a form was forced.
* 3E8526 indexes the 5 × 5 growth table by form and the rank in the new row. When the rank rises, the form receives that rank and Sora receives the preceding rank. Both replacements depend on the old slot still being present. At 3E85DF the word at +2 of the new level row supplies an additional ordinary reward when nonzero. The table shows the default progression. It cannot certify receipt in an edited ability list.
* Valor uses a qualifying hit in 3E86B0. Wisdom and Final use 3E8780 for qualifying defeated enemies. The Wisdom range 1000–2011 excludes 1047–1059 via 3BA050. Final checks 3000–4014. Limit uses the four commands verified in training.json via 3E8730. Master receives the Drive prize value from 3DCA50 via 3E8760. Rows 7 and 8 of the prize table at 5C7420 have values 1 and 3 at byte +6.
* 3C0B50 compares the old and new bar indices in gauge mode 3, adjusting the exact maximum. 40D530 accepts positive differences with EXP enabled. 3E89B0 returns the current summon row while below the limit, and 40D680 iterates the four 64-byte rows via 3E6B40. A computed limit of 6 becomes 7. The summon rows have no ability grants. Keeping the timer at its maximum prevents normal countdown training.

## Publication

The existing scheduled sampler reads a verified Sora scene twice and only emits matching observations. It validates all 42 training rows, the two sets of item IDs, the nine unique bits' source rows and the five growth groups. Anti's three tier rows are separate. No extra thread, per-frame search or game call was added.

Each of slots 171 and 172 contains three 13-bit records (3 bits level, 10 bits current EXP). Slot 171 holds summons, Valor and Wisdom. Slot 172 holds Limit, Master and Final. The repeated header uses bits 39–47 for the four charm flags followed by five form flags, 48–50 for activity (0 summons, 1–5 form, 6 neither), and 51 for the map EXP predicate. Slot 22 reflects the existing full summon timer setting. The consumer rejects stale publications, inconsistent headers, missing slots and ambiguous point totals. Both words fit exactly in a double.

The native tests cover 512 unlock masks, altered tables, scene changes and locked Final. The WPF tests exercise 36 transitions through the selector. The reward tests check both languages, timer exclusion and refunds. The overlay fixture enumerates 5,040 remaining-point states per language. These observations use original files and synthetic game state. Live behavior remains untested.
