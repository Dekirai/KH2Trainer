# Puzzle collection and completion

The Steam build stores ownership in six 64-bit masks starting at save offset 0x24A0. The number of valid bits is 12, 12, 12, 12, 48, 48. The picture completion byte at save offset 0x4E1C has one bit per picture. The journal sets it after checking the ID and rotation of every tile. A player can collect all 144 pieces before assembling any picture.

The original 15jigsaw resource has 158 placements for 144 distinct pieces, covering 103 rooms in 15 worlds. The field pickup uses a placement’s world, room and actor argument. The journal builder filters the candidate locations using story flags. The trainer applies that filter to missing pieces and gives local placements priority. Story visibility alone does not establish that Sora currently has the movement abilities needed for a pickup.

The original object, acquisition, journal and board code spans are recorded in puzzle-ida-spans.json. The layout verifier accepts the extracted KH2 data directory as its first argument. It checks the SHA-256 fingerprints of the original tables, reconstructs all placement fields and writes puzzle-layout.json. The English/German label verifier takes the game directory with the Steam HED/PKG files and OpenKh assemblies. Run verify-hint-labels.ps1 with -Game and -VerifyOnly to compare the original names against the saved evidence. The 19 bilingual world names used by that check are recorded in world-names.json.

PuzzleJournalTests exercises masks, picture completion, alternate locations, story conditions and room priority in synthetic memory. Its optional KH2_PUZZLE_TEST_TABLE environment variable supplies the original 15jigsaw.bin as a fixture. The test verifies both the all-collected state and a missing piece whose location is known.
