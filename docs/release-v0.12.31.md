# KH2 Trainer 0.12.31

This release adds 9 manual controls and 10 local Twitch reward templates. The catalog contains 612 trainer entries and 138 rewards. Restart KH2 before connecting to use the new bridge.

## Drive Forms and Mickey

Under **Sora → Drive Forms**, set the saved Anti Points to a value from 0 to 10 or choose **Raise Anti Points to 10**. The second action keeps any higher count that Sora has already earned. The current mission's ordinary Antiform multiplier appears alongside the points. With the original form table, 0–4 points give a base roll of 0%, 5–9 give 10%, and 10 or more give 25%. A later eligible Drive uses the game’s normal roll, battle modifiers and form-selection rules.

**Antiform Wager** uses **Raise Anti Points to 10** once. **Mickey’s Second Chance** resets a used rescue counter and checks that the roll threshold has returned to 100%. The game decides whether Mickey can appear in the fight. Saving in-game retains both counter edits.

## Xemnas and targeted enemies

- Under **Combat → Targeting**, pause a locked enemy’s actions and action-script timers for 1–30 seconds. Projectiles already in flight continue. Leaving the scene or removing the enemy ends the effect.
- Under **Combat → Attack mechanics**, spread out the primary shots in Xemnas’s final laser barrage or change the laser attack coefficient. An interval of 200% doubles the spacing between primary shots. The stock attack coefficient is 25. Raising it to 50 changes one input to the damage calculation.
- Under **World → Xemnas flight**, request the next or previous section of the existing dragon-flight route. The route has two ends. A switch may start battle events tied to the destination. The trainer checks the actual direction before confirming the reward.

Viewers can pause the current target, slow the primary barrage, choose gentler or stronger lasers, or request either direction of flight.

## Missions and Gummi flight

**Mission Counter Joker** advances one randomly selected counter that still has room. Reaching a target can trigger the mission’s normal events. **Gummi Flight Bonus** awards 1,000 points by default, in units of ten. It preserves the score’s damage digit and checks for a score increase on the same flight. Both rewards can affect progression.

## Jafar in Agrabah

**World → Jafar flight** shows the current segment, the target segment and direction on the two original paths used by Jafar in the Sandswept Ruins. The display is unavailable for his placement without a flight path. On the 14-point path his script can target points 4, 9 and 13. On the 3-point path it can target point 2. [Original mission and placement evidence](research/gameplay-20261208/jafar-assets.md)

## Verification

The portable package includes the offline UI renders, command and reward tests, package self-check, source and checksums. The analysis used the original Steam 1.0.0.2 executable and retail mission resources. Live gameplay, in-game frame rates and redemptions on a Twitch channel still require a live session. [Gameplay research and reproducible checks](research/gameplay-20261208/REPORT.md)

