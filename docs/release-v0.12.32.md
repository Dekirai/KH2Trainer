# KH2 Trainer 0.12.32

## Drive Forms

**Sora → Drive Forms** now shows the saved first-unlock counter and the threshold for an eligible Final Form roll. In the original Steam tables the successive thresholds are **3%, 9%, 27% and 75%**. The first draw uses the current counter. The party, combat, story and gauge checks determine whether KH2 reaches this draw at all. The story condition is set by the follow-up event after Sora’s story duel with Roxas in The World That Never Was. The display is then available while Final Form is still locked. [Story event and rematch evidence](research/drive-and-rescue-20261208/final-story.md) Once Final Form is owned, its saved counter becomes ordinary form experience.

**Advance the first Final Form roll** adds one step if it improves the threshold. In an unmodified game one use can move the threshold from 9% to 27%. The action displays its current gain in percentage points. It rechecks ownership, the save, the story condition and Sora’s state when pressed. Saving retains the change. [Original conditional roll](research/drive-and-rescue-20261208/final-unlock-review.md) Twitch offers the same action as **A Step Toward Final Form** (Über-Form-Los).

**Clear an active Anti Points tier** resets five or more saved points to zero. An ordinary Anti roll then starts at a base chance of zero. The game can still apply the special weapon rule. Twitch offers **Antiform Break** (Anti-Form-Pause). [Party and form-selection evidence](research/drive-and-rescue-20261208/party-eligibility.md)

## Mickey and the party

**Missions → Mission ID** adds the boss and room for the eleven original missions with rescue permission. Other IDs keep their numeric value. Xaldin’s story battle on the Bridge is mission 153. His rematch in the same room is mission 440 and lacks the original rescue permission. The **Mickey Rescue** and **Drive Forms** tabs now show the two party checks separately. A missing partner is allowed in Mickey’s check. The ordinary Antiform party check requires both partners, although a separate mission rule can waive it. [Eleven rescue fights with their English and German names](research/drive-and-rescue-20261208/rescue-missions.md)

## Equipment

**Progression → Inventory → Open a Moogle equipment crate** adds one Ability Ring, Expert’s Ring, Elven Bandanna or Protect Belt to Sora’s bag. Choose an item or draw uniformly among the stacks with room. The list shows which items can be received. **Moogle Equipment Crate** (Mogry-Ausrüstungskiste) uses the random draw. A full set of stacks results in a refund. Equipping the item is a separate choice in KH2. [Original equipment data](research/drive-and-rescue-20261208/moogle-equipment.json)

## Verification

This release contains **620 trainer entries and 141 local reward templates**. The package includes the original-data checks, isolated native and managed tests, offscreen UI renders, source archive and checksums. The original-game comparison used the Steam 1.0.0.2 executable and installed HED/PKG resources. The optional party fixture loads code bytes from the original executable as data. Gameplay and Twitch were tested with fixtures. In-game FPS and channel redemptions have yet to be measured. Restart KH2 before connecting if an older trainer has already connected to it.
