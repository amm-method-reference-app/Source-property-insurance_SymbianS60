# Functional inventory (Symbian S60 edition)

| Workflow | Client entry | Backend operations | Client-side rules | State |
| --- | --- | --- | --- | --- |
| Sign in / out, role gating | `PinsApp.cpp` LoginL / menu Sign out | `/api/login`, `/api/logout`, `auth/whoami` | permission check hides actions | Source written, not run |
| Customer search and detail | `FindCustomerL` | `customers/search`, `customers/get` | none | Source written, not run |
| Create customer | `NewCustomerL` | `customers/create` | name <= 80, DOB real date not future | Source written, not run |
| Update customer / add property | `NewPropertyL` | `customers/update`, `customers/add_property` | year 1700..now, construction enum, amount parse | Source written, not run |
| Quote with premium estimate | `QuoteL` | `policies/quote` | sum, deductible, date, estimate (display only) | Source written, not run |
| Policy search, bind, activate | `FindPolicyL`, `PolicyStepL` | `policies/search`, `policies/get`, `policies/bind`, `policies/activate` | status machine | Source written, not run |
| FNOL | `FnolL` | `claims/fnol` | date not future, description <= 400 | Source written, not run |
| Claim work | `FindClaimL`, `ClaimActionL` | `claims/search`, `claims/get`, `claims/set_reserve`, `claims/pay`, `claims/settle`, `claims/deny`, `claims/close`, `claims/flag_fraud` | claim status machine, positive payment | Source written, not run |

Not implemented here: offline cache and outbox, reports, billing, administration, documents (the shared backend has them; this client does not call them). Contract proven against the live backend: [API_CONTRACT.md](API_CONTRACT.md).
