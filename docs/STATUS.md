# Status and Evidence (Symbian S60 edition)

Three states: **Verified by execution**, **Statically checked**, **Not run**. Host: Windows 11 Home, Python 3.14. No JDK, no Symbian S60 SDK or IDE, no git. Run date: 2026-12-21.

## Verified by execution
| Item | Command | Result |
| --- | --- | --- |
| Client source vs live backend | `python -W ignore -I tools/qa/contract-check.py` | Backend started on 127.0.0.1 (throw-away demo database); 69 routes known, 20 exercised; client sends 20 operations whose names, argument names, JSON types and response fields all match; 20 permission probes. PASS |
| The checker can fail | `... contract-check.py --mutate` | 16 of 16 deliberate breakages caught |
| Backend tests | `scripts/test.ps1` | Ran 78 tests, OK (12.2 seconds) |

The contract check **parses client text; it does not execute client code.**

## Statically checked (not a compile)
Same script: rating constants and the age/deductible tables equal the backend's; the client's claim status machine equals the backend table for all 25 pairs; the premiums expected in the client self-test equal `Rating.rate` output; permission names used exist in the backend; module/class call arity; era-banned constructs; brace balance. It does not check types, overloads, or any SDK API.

## Not run
Compilation of any client file (no S60 SDK, Carbide.c++ or compiler for the Symbian ABI is installed); the client self-test; the UI; any emulator or device; the project and build files (all AVKON/EIKON calls, RHTTP header helpers, CnvUtfConverter signatures, resource struct names, UID, .pkg platform id, .mmp libraries).

**Not claimed:** that any client file compiles or runs.

## Defects found and fixed during the build
Checker defects only: a parameter regex stopped at the first `)` of a function-typed parameter; a string-literal mask blanked route names it needed; (C++) char literals such as `'{'` unbalanced the brace check and `_L(` was mistaken for a leaving call. All fixed in `tools/qa/contract-check.py`. A hand-computed self-test expectation (78750) was wrong and was corrected to the backend value (83125) after running `Rating.rate`.

## Size (`scripts/count-loc.ps1`, run after the last source edit)
Application + tests code lines **4068** = client 1621 + shared Python backend 1701 + tests 746. QA tooling 737; SQL 99; PowerShell 107; project files 127. The client written for this edition is 1621 lines, far below the ~10,000 default: the user asked for a feasible scope, so this is a compact, coherent client over the shared backend and nothing was padded.

## Seed counts
`setup.ps1` was run against a throw-away database (120 customers, 140 policies, 36 claims, 118 invoices, 12 users; recorded from the run, not a target).

## Publication readiness (2026-12-21)
`scripts/publish-check.ps1` scans every file: forbidden types (databases, bytecode, keys, archives, SDK binaries, `.sis`), files over 500 KB, local user paths, non-example e-mail addresses, private-key and cloud-token patterns, hard-coded credential assignments, and required `.gitignore` entries.
Result on this repository: **0 problems, 0 warnings** (no LICENSE file, by the owner's choice: the code is all-rights-reserved by default). The scanner was mutation-tested: 6 planted leaks (e-mail, token, password, local path, database file, `.env`) in a temporary copy were all caught.
Also checked: seeded data is synthetic (all 120 customer e-mails end in `@example.invalid`; phone numbers are `555-01xx` style); demo passwords are set only from the `PINS_DEMO_PASSWORD` environment variable and stored salted and hashed; the tests generate a random password on every run (`tests/py/support.py`), so no literal password exists in the repository.
**Not covered:** git history (there is no git repository here, so a fresh `git init` has no history to leak); a manual read of every document for confidential wording; third-party licence review (all code is original sample code; no vendor SDK or binary is bundled).
**Before pushing:** run `./scripts/publish-check.ps1`; create the GitHub repository **private first**, push, review there, then decide on visibility.
