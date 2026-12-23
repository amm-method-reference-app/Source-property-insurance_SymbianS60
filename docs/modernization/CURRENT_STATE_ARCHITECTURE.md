# Current-state architecture (Symbian S60 edition)

```
AVKON app (CPinsAppUi) --CApiClient/RHTTP, JSON POST--> PINS Python server :8085 --> SQLite file
```
The client holds no persistent state. The session token and permissions live only in the heap of the running application; the password is wiped after sign-in.

| Area | Responsibility |
| --- | --- |
| Rules | validators, whole-cent money, rating estimate, status machines |
| Json | `CJsonWriter` and `TJson` cursor reader |
| ApiClient | `CApiClient`: HTTP session, one function per backend operation |
| PinsApp | application, document, AppUi, menus, dialogs, workflows |
| PinsMobile.rss / .hrh | menu, query dialog, command ids |

Protocol, ports and dependencies: loopback HTTP on port 8085 (configurable `PINS_PORT`), JSON over POST, session token in `X-Pins-Token`; the backend uses Python 3 and SQLite only. No other network traffic.
