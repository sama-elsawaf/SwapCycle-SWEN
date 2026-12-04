# Exchange module (Sama)

Direct two-way swaps with reservations, availability recheck, condition snapshots,
expiry and revision. Migrations 011 and 012 (004 and 005 were merged empty, so new numbers were used).

## How it works
- `POST /api/exchanges` holds every book (RESERVED), saves its condition and photos, and counts the proposer as accepted.
- The last `accept` rechecks every book under a row lock, then the exchange becomes ACTIVE (or CANCELLED if a book is gone).
- `reject` and `withdraw` release the books. `ExpiryJob` releases overdue proposals every 60 s (48 h limit).
- `revise` cancels the old offer and creates the new one in one transaction.
- A unique index on `reservations(copy_id) WHERE status='ACTIVE'` stops a book joining two exchanges even if the code has a bug.

## Placeholders for teammates (search the code for `TODO(`)
| Who | Where | What |
|---|---|---|
| Nujood | `ExchangeHooks.h` `ExchangeNotifier`, `main.cc` | send alerts on every exchange change |
| Lujain | `ExchangeHooks.h` `HandoverStatus`, `ExchangeTypes.cc` `transferred`, `ExchangePage.tsx` | block cancelling after a handover, show handed-over books, link to meeting page |
| Amna | `ExchangeService::propose` (`explanation` argument) | matching calls `propose` for 3-way cycles with its match reason |
| Nujood | `ExchangePage.tsx` | chat link |
| Sama | `ExchangePage.tsx` | "Change this offer" form (API `revise` is done) |
| Lujain | handover migration | set reservations CONSUMED and copies TRANSFERRED |
