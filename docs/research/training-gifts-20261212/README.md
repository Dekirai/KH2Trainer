# One-level Drive and summon gifts

Under **Progression → Forms & Summons**, the two actions show the eligible target and the next level. They are unavailable without a fresh, controllable Sora scene. Use an owned Drive form entered normally for a form gift. For the shared summon level, use base Sora or an active summon with at least one charm. The changes are permanent if saved. Neither action unlocks a form, adds a charm, changes equipment or accepts a custom EXP amount.

The channel rewards **Drive Level +1** and **Summon Level +1** cost 5,000 points each by default and require explicit activation. An incoming gift captures the currently published route. Queued or late requests cannot switch targets. Redemption IDs are deduplicated during the engine session. A missing or rejected target, a late request, or an unconfirmed response returns the points. No automatic retry is sent. If the response was lost after the game processed a request, check the level before making another request. A transport timeout cannot undo a completed game operation.

## Original behavior

The [Steam analysis and REA identity](../form-training-20261212/ida.md) and [original asset checks](../form-training-20261212/README.md) identify the required data. No additional game hook is installed.

- The Drive path at RVA 3E83F8 adds EXP. The loop at 3E8408 checks a limit of 2 plus the number of owned forms. At 3E8477 a shortfall ends the loop. The grant handler subtracts the old threshold at 3E8642 or clears overflow at 3E864A. A missing predecessor at 3E85AE can skip a growth replacement. The new action checks both predecessor lists and the ability capacity before handing control to KH2.
- Summon EXP is shared. At 40D561 and 40D599 the engine adds the supplied points and compares the current row. It subtracts the cost at 40D5B8. At 40D631 a capped level clears overflow. 3E89B0 calls 40D680 for a limit of 2 plus the charm count, with four charms granting level 7.
- Both counters measure EXP since gaining the current level. The bridge calculates the current row's threshold minus the live counter directly before calling the existing guarded player action 1031 or 1030. The expected result is the old level plus one with zero progress in the new level. The trainer checks that result synchronously before confirming a gift.

## Request contract

Slots 174 and 175 emit a single-use ticket, never an address. Commands 1174 and 1175 require the ticket, the exact route (0 for summons, 1–5 for forms) and the currently observed level. Other arguments must be zero. Current EXP can advance naturally without changing the level. Scene identity, scheduler, map, actor generation, ownership, form, gauge mode, level, original tables and input readiness are checked again on the game thread. The ticket is consumed before calling the original action. A trainer-initiated Drive blocks gifts until a stable return to base Sora. Anti and locked forms are excluded. This origin check covers transitions initiated by this bridge. It cannot identify unrelated third-party trainers.

Run the following checks with Python 3.10 or later from the trainer source directory. Use a PowerShell 7.4+ installation with the game's OpenKh assemblies as described in the original asset checks.

```powershell
python -B docs/research/form-training-20261212/verify-training.py $Game
python -B docs/research/training-gifts-20261212/verify-gifts.py $Game
```

The latter checks ten original code spans and all 5,040 EXP states for 36 promotions. The native FormTrainingTests substitute only the two final game calls during gift tests. Twitch uses a fake game and sink. WPF tests exercise the commands on synthetic observations with no visible game window. No live KH2 or Twitch test was performed.
