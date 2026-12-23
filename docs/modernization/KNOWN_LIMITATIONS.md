# Known limitations (Symbian S60 edition)

* **Never compiled or run.** Every client file, project file and build script is unverified; first real build errors are expected (all AVKON/EIKON calls, RHTTP header helpers, CnvUtfConverter signatures, resource struct names, UID, .pkg platform id, .mmp libraries).
* Online only: no offline cache, no outbox, no conflict handling.
* Premium estimate on the client is display only and uses a fixed construction/year for the quote screen estimate; the server premium is authoritative.
* The backend is a demo: loopback only, session token in a header, no TLS, demo-grade password policy. Do not expose it to a network.
* Money is whole cents (64-bit integers) on the wire to the client; the client never uses floating point for money.
* Single-threaded: each command blocks on the HTTP call via `CActiveSchedulerWait`; a long network stall freezes the UI until the timeout (the timeout is stored but not yet applied to the session; unverified).
* Quote form estimates with a fixed BRICK/1990 profile (display only).
* Leave-safety (`L`, `LC` suffixes, cleanup stack) was reviewed by reading plus a heuristic note in the checker only; no emulator heap check (`__UHEAP_MARK`) was run.
* Era statement is approximate: it comes from a secondary source (Wikipedia) fetched without a search tool.
* Direct writers to the SQLite file bypass application checks.
