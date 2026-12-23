# Bring-up guide (Symbian S60 edition)

Nothing here has been compiled or run on this edition's toolchain. **Send the first real compiler/linker/IDE error back** so fixes use real output.

## 1. Start the backend (verified)
```powershell
$env:PINS_DEMO_PASSWORD = '<choose a 10+ character password with letters and digits>'
./scripts/setup.ps1
./scripts/run.ps1
```
The server binds to the PC's loopback only. The S60 3rd Edition emulator ran on a Windows PC and could reach the host's loopback (from memory, unverified). A real phone needs a bridge you provide, firewalled to that device. Do not expose the server to a network.

## 2. Toolchain (original profile; none installed here)
| Need | Notes |
| --- | --- |
| S60 3rd Edition SDK FP1 for Symbian C++ | Nokia product; includes the WINSCW emulator and headers; end-of-life |
| Carbide.c++ (Eclipse) | replaced CodeWarrior in 2006 per the fetched page; Express edition was free |
| GCCE (or RVCT) for device builds | OS 9 changed ABI; exact compiler version unverified |
| Perl, `makesis`, `signsis` | packaging; signing rules (Symbian Signed) apply to restricted capabilities |

## 3. Build and first run
1. Install the SDK and Carbide.c++; import `group/bld.inf` as a Symbian OS C++ project (or `bldmake bldfiles` then `abld build winscw udeb`).
2. Build `PinsSelfTest` first (`abld test build`) and run it on the emulator; expect `27 checks, 0 failures`; never run.
3. Build and run `PinsMobile`; sign in as `demo05` with the password you set in `PINS_DEMO_PASSWORD`.

## 4. Likely failure points
* `PinsMobile.rss`: AVKON resource struct names and `AVKON_LIST_QUERY` layout.
* `ApiClient.cpp`: `RHTTPHeaders::SetRawFieldL`/`SetFieldL` forms, `MHTTPDataSupplier` method set, whole-body-in-one-chunk assumption, `CActiveSchedulerWait` re-entry from `MHFRunL`.
* `Json.cpp`: `CnvUtfConverter` return types.
* `PinsApp.cpp`: `CAknListQueryDialog` construction order, `QueryHeading()->SetTextL`.
* `.mmp`: library list; UID `0xE0A1B2C3` (development range assumed) and `.pkg` platform id.
