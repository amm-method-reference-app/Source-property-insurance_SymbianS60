# PINS Symbian S60 edition (Symbian C++ on S60 3rd Edition FP1 (Symbian OS 9.2))

A synthetic **field-agent client** for the PINS property-insurance training backend, written for a legacy-application sample (Method as Code modernization target: Native (SwiftUI / Jetpack Compose) or Flutter / React Native). Era profile: 2006-2009 (S60 3rd Ed 2006; requested table row says 2000-2010).

> **Status: source-complete, NOT compiled, NOT run.** no S60 SDK, Carbide.c++ or compiler for the Symbian ABI is installed; nothing was installed.
> 
> | State | What |
> | --- | --- |
> | **Verified by execution** | `tools/qa/contract-check.py` (live PINS backend started, client requests compared with it): PASS, 20 operations, 20 permission probes, 16 of 16 deliberate breakages caught; the backend's 78 Python tests pass |
> | **Statically checked** | The same script parses the client source as text: routes, argument names/types, response fields, rating constants, status machine, permissions, call arity, era-banned constructs, brace balance. **It is not a compiler** |
> | **Not run / not compiled** | Every client source file; the self-test; the UI; the app in any emulator or on a device; project/build files |
> 
> Details: [docs/STATUS.md](docs/STATUS.md), [docs/modernization/STATIC_VALIDATION.md](docs/modernization/STATIC_VALIDATION.md).

## What it does
Sign in; search and open customers; create customers and add properties; estimate a premium on the client and submit a quote; list, bind and activate policies; lodge a first notice of loss; work claims (reserve, pay, settle, deny, close, fraud flag). 20 backend operations are called. Permissions come from `auth/whoami` and gate the UI; the server still enforces them. There is **no offline mode** in this edition (online only, deliberately smaller than the BlackBerry / Windows Mobile editions).

## Layout
```
src/ inc/               Symbian C++: Rules, Json, ApiClient (RHTTPSession), PinsApp (AVKON menu + dialogs)
group/                  bld.inf, PinsMobile.mmp, PinsSelfTest.mmp, PinsMobile.rss (UNVERIFIED)
sis/PinsMobile.pkg      makesis package (UNVERIFIED)
tests/sym/SelfTest.cpp  RTest console self-test (not compiled, not run)
backend/ db/ config/    the shared PINS backend (Python, SQLite), copied unchanged from the other PINS editions
tests/py                the backend's 78 Python tests
tools/qa/               contract-check.py + live_scenario.py (live backend vs client source)
scripts/                setup / run / test / count-loc (PowerShell)
docs/                   status, bring-up, decisions, access routes, unverified APIs, modernization notes, two HTML pages
```

## Quick start (PC with Python 3; no SDK needed for the checks)
```powershell
$env:PINS_DEMO_PASSWORD = '<choose a 10+ character password with letters and digits>'   # never stored
./scripts/setup.ps1            # data/pins-demo.db, 120 synthetic customers, 12 demo users (demo05 = administrator)
./scripts/run.ps1              # backend on http://127.0.0.1:8085 (loopback only)
./scripts/test.ps1 -Mutate     # contract check (+16 mutations) and the 78 backend tests
```
Building and running the client needs the original toolchain (S60 3rd Edition FP1 SDK + Carbide.c++ (Eclipse) + GCCE/RVCT + makesis): [docs/BRING-UP.md](docs/BRING-UP.md).

## Documents
[STATUS](docs/STATUS.md) - [BRING-UP](docs/BRING-UP.md) - [DECISIONS and sources](docs/DECISIONS.md) - [ACCESS_ROUTES](docs/ACCESS_ROUTES.md) - [Unverified APIs](docs/modernization/UNVERIFIED_APIS.md) - [Architecture](docs/modernization/CURRENT_STATE_ARCHITECTURE.md) - [Functional inventory](docs/modernization/FUNCTIONAL_INVENTORY.md) - [Dependencies](docs/modernization/DEPENDENCY_INVENTORY.md) - [Known limitations](docs/modernization/KNOWN_LIMITATIONS.md) - [Static validation](docs/modernization/STATIC_VALIDATION.md) - [API contract (generated)](docs/modernization/API_CONTRACT.md) - [CLIENT_SPEC](docs/CLIENT_SPEC.md) - [Project summary (HTML)](docs/project-summary.html) - [Token usage and time (HTML)](docs/token-usage-and-time.html)

## Size (`scripts/count-loc.ps1`; code lines = non-blank, non-comment-only)
Application + tests code lines **4068** = client 1621 + shared Python backend 1701 + tests 746. QA tooling 737; SQL 99; PowerShell 107; project files 127. The client written for this edition is 1621 lines, far below the ~10,000 default: the user asked for a feasible scope, so this is a compact, coherent client over the shared backend and nothing was padded.

## Licence
No `LICENSE` file is included, by the owner's choice (all rights reserved by default). All data is synthetic. No vendor SDK, runtime or binary is bundled.
