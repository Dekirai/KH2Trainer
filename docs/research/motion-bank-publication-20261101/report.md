# Motion banks and child-controller links

This study identifies the controller child list, its append/removal ordering and its recursive consumers, and distinguishes bank selection from ownership. Offsets below are decimal; `C = Actor + 344` in the observed actor call sites.

| Field | Observed role |
|---|---|
| C+0 | Primary bank pointer |
| C+8 | Override bank pointer |
| C+24 | Current motion, not cleared by the small bank setters |
| C+80 | Queue state cleared by recursive reset |
| C+216 | Direct first child controller |
| C+224 | Direct last child controller |
| C+232 | Encoded next sibling pointer |

Append is not a bank copy. The empty branch publishes parent tail and head before initializing the child's next link. Removal has different head/predecessor branches and assumes the child is actually in the list. The native membership helper only compares pointers and has no cycle limit.

Successful NormalBind propagates the selected index recursively to child controllers before the outer call returns. Several wrappers first reset descendant queues. A read boundary around only one inner invocation would therefore miss surrounding mutation.

Grouped bank resolution uses four explicit variant-priority rows. It checks the override before the primary for each candidate. The wrapper that selects a new override then searches only the primary and preserves the old override on failure. Pointer setters do not provide ownership themselves.

The evidence contains 27 complete original-PE-matched bodies, including ten fresh full captures, 1,121 independently decoded instructions, 4,554 body bytes and the complete 16-byte priority table. The 2,950-instruction scan is restricted to VA 1403C61B0..1403C8FF0; its 36 displacement candidates are not a global alias or writer inventory. Twelve claims identify exact bodies and, where useful, instruction heads.

No live KH2 execution, save changes or product activation was performed. The production read-scope and bounded payload transport remain separate unfinished work. See `source-contract.md` for concrete implications and `report.json` for claim-specific limitations.


## Documentation import and independent review

The frozen study and independent review, including both manifests, are preserved byte-for-byte in `evidence.zip`. `provenance.json` maps each normalized body to its archived source. Existing complete IDA instruction lists are wrapped as one page; the original bytes, data and alignment spans remain separate from instruction counts. No new capture or semantic assertion is added.

The imported report contains 12 bounded claim records backed by 27 complete bodies, including reused evidence. These are occurrence counts; global coverage deduplicates by function address. `EvidenceNormalization` records every link adaptation, including sections preserved in `evidence.json` and raw files retained inside the archive. Run `verify.py --check` for read-only archive, original-PE, normalization and reference checks. The archived scripts retain their original paths.

The source-contract and writer-list attachments are preserved inside the archive at the exact paths in `report.json` → `archivedAttachments`. Their original relative names in the source narrative refer to those archived files.
