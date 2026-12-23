# Static validation (Symbian S60 edition)

Run: `python -W ignore -I tools/qa/contract-check.py --mutate` (2026-12-21).

| Check | Method | Result |
| --- | --- | --- |
| Routes, argument names, JSON types, required arguments | client source parsed as text vs live backend signatures and accepted calls | PASS (20 operations) |
| Response fields read | every literal key must appear in a live reply | PASS |
| Rating constants, age and deductible tables, claim status machine (25 pairs) | client text vs backend `rules.py` evaluation | PASS |
| Self-test expected premiums | compared with `Rating.rate` output | PASS |
| Permission names | must exist in `dbtool.PERMS` | PASS |
| Call arity, member existence, era bans, brace balance | text rules | PASS |
| Mutations | 16 deliberate breakages | 16 of 16 caught |

**What this cannot show:** that the code compiles, links, or behaves on Symbian S60; types, overloads, definite assignment, SDK signatures, UI behaviour. False positives/negatives of the text rules are possible; the leave-naming rule for Symbian is a heuristic that only prints notes.
