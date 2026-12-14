# Motion controller write boundaries beyond NormalBind

The current payload copier reads and later compares **440 controller bytes**. Its explicit pointer, context and output fields use **76 bytes**. Original code changes many of the other bytes during frame updates, pose preparation and blend setup. The current contract still requires all 440 bytes to be protected before the first read.

The most relevant ordering is `3C88C0 -> 3C8CD0 -> return -> C+40 = logical ID`. A NormalBind-only end marker precedes the outer logical-ID store. Queued transitions add another enclosing operation: callback, inner bind, post-bind bank/flag stores and trailing triggers.

## Finite reviewed boundaries

| Entry | Role | Concrete writes / ordering |
|---|---|---|
| 3C61B0 | birth/initialization | owner, pointers, IDs, queues, root/context/speed/flags/snapshots/counter |
| 3C8A40 / 3C8CD0 / 3C88C0 | binding and outer logical publication | current motion, trigger, IDs, root/context, duration/frame/blend/bounds/flags |
| 3C86A0 | queue-reset wrapper | QWORD C+80 before child calls and tail jump to logical bind |
| 3C6740 | frame and queued transition | C+341, C+252..267, frame/blend/flags/queue read index and conditional logical/bank fields |
| 3C8520 | root movement | C+236..267 |
| 3C6AA0 | pose evaluation | C+52 and C+360; event output outside witness |
| 3C73C0 / 3C7040 | pose preparation and snapshot clear | C+52, root vectors, snapshots C+288/+296 and selected handles |
| 3C87C0 | blend setup, reachability unproved | C+68/+72/+76 and conditional bounds C+304..324 |
| 3C63E0 / 3C7190 / 3C64A0 | borrow wrappers rejected by ordinary profile | queue reset and C+352/+40 after 3C64A0; C+44 after inner 3C65E0 |
| 3C7300 | cleanup | optional C+432 counter release/clear, handles; callback and list writes elsewhere |
| 3C7880 | primary bank release/clear | clears C+0 after conditional 39DA10 returns |
| 3C77A0 / 3C8000 | rejected direct-frame matches | node+68 and C+504/+512 outside 440; opaque callees remain |

`C = Actor + 344`; offsets are decimal. This table is a bounded review list. It is not an exhaustive hook specification. Prior primary/override setters, child-controller relationships and opaque callbacks still require their own coverage.

## Witness fields

| Offset | Bytes | Required role |
|---:|---:|---|
| 0 | 8 | primary BAR pointer and reservation containment |
| 8 | 8 | override bank must be zero |
| 16 | 8 | owner must equal admitted Actor |
| 24 | 8 | current motion must equal selected Type9 entry |
| 40 | 4 | logical ID copied to output |
| 44 | 4 | resolved outer BAR entry index |
| 48 | 4 | variant must match outer flags and resolved ID |
| 328 | 8 | root context must equal Actor+128 |
| 344 | 8 | source/borrow context must be zero |
| 352 | 8 | alternate/borrow bank must be zero |
| 432 | 8 | optional counter pointer must be zero |

A future explicit field witness could omit the 364 currently uninterpreted controller bytes to avoid treating unrelated frame or pose updates as binding changes. This study proposes no product edit and does not prove that an implementation is safe. It must retain every listed field and guard, obtain synchronization and lifetime ownership before reading, cover all relevant mutation paths and reentrancy, and keep metadata coherent. A 76-byte total does not imply one contiguous read or atomic snapshot.

A smaller witness must keep override/borrow/counter rejection, root and owner identity, logical/resolved/variant coherence, reservation ownership, decoder revisions, and all BAR/motion checks. Removing frame and pose fields does not create a lock, stop callbacks, keep an Actor alive, or prove payload bytes immutable. The present source remains unchanged.

## Outer call order

- `3BFD30` can run descriptor callbacks, update `Actor+344` through `3C6740`, run more descriptor callbacks, and then call `3C73C0`. Returning from the frame helper is not the end of the outer Actor operation.
- `3BFAB0` and the first phase of `3BEEC0` call `3C6AA0` with `Actor+344`. `3BEEC0` also submits later Actor batches to the callback `3BF4E0`; the called submission/wait helpers remain opaque in this study, so their names are not treated as synchronization proof.

## Rejected candidates and limits

`3C77A0` and `3C8000` write node+68 in a list rooted at controller+504/+512. These are not direct frame+68 stores. `3C87C0` really writes frame/blend/bounds, but its captured xref set contains only a .pdata record. Runtime reachability remains open.

The selected original-byte evidence contains **4 fresh bodies / 217 instructions / 956 bytes** and **20 reused bodies / 1,756 instructions / 7,305 bytes**. The 24 bodies contain 1,973 instructions and 8,261 bytes. The verifier checks PE identity, entire selected body extents, instruction-head agreement, direct xref target bytes and selected anchors. This is byte verification plus manual local dataflow, not a semantic VM, race test or gameplay test.

Current xref observations: 3C6740 (1 code + 3 data), 3C6AA0 (2 code + 3 data), 3C8520 (4 code + 1 data), 3C88C0 (3 code + 1 data), 3C77A0 (0 code + 3 data), 3C8000 (3 code + 1 data), 3C87C0 (0 code + 1 data). No indirect-call closure is inferred.

Reproduce with `py -3 -B verify.py --check` and `py -3 -B scan-candidates.py --check` from this directory. Native claims and their limits are in [report.json](report.json); complete normalized evidence is in [evidence.json](evidence.json); source-field requirements are in [source-witness.json](source-witness.json).


## Documentation import and independent review

The frozen study and independent review, including both manifests, are preserved byte-for-byte in `evidence.zip`. `provenance.json` maps each normalized body to its archived source. Existing complete IDA instruction lists are wrapped as one page; the original bytes, data and alignment spans remain separate from instruction counts. No new capture or semantic assertion is added.

The imported report contains 12 bounded claim records backed by 24 complete bodies, including reused evidence. These are occurrence counts; global coverage deduplicates by function address. `EvidenceNormalization` records every link adaptation, including sections preserved in `evidence.json` and raw files retained inside the archive. Run `verify.py --check` for read-only archive, original-PE, normalization and reference checks. The archived scripts retain their original paths.

The source-contract and writer-list attachments are preserved inside the archive at the exact paths in `report.json` → `archivedAttachments`. Their original relative names in the source narrative refer to those archived files.
