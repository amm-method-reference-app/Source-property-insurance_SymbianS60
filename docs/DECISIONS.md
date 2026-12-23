# Decisions and sources (Symbian S60 edition)

Web **search was unavailable** in the build session (the search tool returned an API error). Facts below come from pages fetched directly (Wikipedia, 2026-12-21): a secondary source only, nothing was checked against vendor documentation.

## Era and version facts used
| Fact | Source |
| --- | --- |
| S60 3rd Edition (Symbian OS 9.x) shipped on devices such as the Nokia N73 in 2006; S60 5th Edition (Symbian^1) on the Nokia 5800, 2008-10-02 | en.wikipedia.org/wiki/Symbian |
| Symbian C++ idioms: descriptors, active objects, cleanup stack; OS 9 introduced a new ABI | same |
| Carbide.c++ replaced CodeWarrior in 2006; Carbide.vs for Visual Studio 2003/2005 | same |
| Packages are `.sis`/`.sisx` built with `makesis`/`signsis` from a `.pkg`; OS 9.x needs Symbian Signed for some capabilities | same |
| Base services include DBMS; SQLite supported from 3rd Edition | same (not used: this client has no local store) |
| S60 3rd Edition **FP1 = Symbian OS 9.2**, HTTP client API names, AVKON APIs, UID ranges | **Not confirmed by any fetched page** (from memory) |

## Choices
| Choice | Reason |
| --- | --- |
| Symbian C++ on S60 3rd Edition FP1 | Fits the table row (Symbian) and the 2006-2008 device era; Qt arrived only in 2010 |
| EXE-based AVKON app (`EikStart::RunApplication`), menu plus query dialogs | Smallest honest UI for an S60 3rd Edition data client |
| `RHTTPSession` over `CActiveSchedulerWait` | Period-typical way to make the async HTTP API synchronous inside one command handler |
| Hand-written JSON over 8-bit descriptors | No JSON library; cursor reader avoids a heap tree |
| `TInt64` cents for money | Same rule as the backend |
| No local store | Keeps scope to a compact online client |

## Deviations
* The request row gives an era of 2006-2009 (S60 3rd Ed 2006; requested table row says 2000-2010); the repository implements only the span stated in the title.
* No SDK, IDE or compiler was available: **no claim that the project compiles or runs.**
* No offline cache or outbox (the BlackBerry and Windows Mobile editions have one); scope kept to a compact online client as the user left scope to feasibility.
* Backend reused unchanged from the other PINS editions (same Python + SQLite service; a server layer sits behind the thin client, as in those editions).
