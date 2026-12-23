// PINS S60 - AVKON application: menu-driven, query dialogs and list dialogs (the S60 3rd Edition idiom for a small data client).
// NOT compiled. UNVERIFIED: every AVKON/EIKON call below was written from memory.
#include <eikapp.h>
#include <eikenv.h>
#include <aknquerydialog.h>
#include <aknlistquerydialog.h>
#include <aknnotewrappers.h>
#include <avkon.hrh>
#include <eikstart.h>
#include "PinsApp.h"
#include "Rules.h"

_LIT8(KDefaultServer, "http://127.0.0.1:8085");

// ---------------------------------------------------------------- framework
TUid CPinsApplication::AppDllUid() const { return KUidPinsApp; }
CApaDocument* CPinsApplication::CreateDocumentL() { return new (ELeave) CPinsDocument(*this); }
CEikAppUi* CPinsDocument::CreateAppUiL() { return new (ELeave) CPinsAppUi; }

LOCAL_C CApaApplication* NewApplication() { return new CPinsApplication; }

GLDEF_C TInt E32Main()
    {
    return EikStart::RunApplication(NewApplication);
    }

void CPinsAppUi::ConstructL()
    {
    BaseConstructL(EAknEnableSkin);
    iApi = CApiClient::NewL();
    iApi->SetServerL(KDefaultServer, 15);
    }

CPinsAppUi::~CPinsAppUi()
    {
    if (iApi)
        {
        TRAP_IGNORE(iApi->LogoutL());
        }
    delete iApi;
    }

// ---------------------------------------------------------------- helpers
void CPinsAppUi::ShowL(const TDesC& aText)
    {
    CAknInformationNote* note = new (ELeave) CAknInformationNote;
    note->ExecuteLD(aText);
    }

void CPinsAppUi::ReportError(TInt aErr)
    {
    TBuf<160> m;
    if (aErr == KErrRule)
        {
        m.Copy(Rules::LastMessage());
        }
    else if (aErr == KErrApi)
        {
        m.Copy(iApi->LastError());
        }
    else if (aErr == KErrNetwork)
        {
        m.Copy(_L("Cannot reach the PINS server. Check Server settings."));
        }
    else
        {
        m.Format(_L("Unexpected error %d"), aErr);
        }
    TRAP_IGNORE(ShowL(m));
    if (aErr == KErrApi && iApi->LastErrorCode() == _L8("auth_required"))
        {
        iUser.Zero();
        }
    }

TBool CPinsAppUi::AskL(const TDesC& aPrompt, TDes& aValue, TBool aSecret)
    {
    CAknTextQueryDialog* dlg = CAknTextQueryDialog::NewL(aValue, aSecret ? CAknQueryDialog::ENoTone : CAknQueryDialog::ENoTone);
    dlg->SetPromptL(aPrompt);
    return dlg->ExecuteLD(R_PINS_TEXT_QUERY);
    }

static TBool HasPermission(const TDesC& aPerms, const TDesC& aName)
    {
    TBuf<64> wrapped;
    wrapped.Append(','); wrapped.Append(aName); wrapped.Append(',');
    TBuf<272> hay;
    hay.Append(','); hay.Append(aPerms); hay.Append(',');
    return hay.Find(wrapped) != KErrNotFound;
    }

// Lets the user choose one row of a JSON array. aStatus (optional) receives the row's "status".
TBool CPinsAppUi::PickRowL(const TDesC& aTitle, HBufC8* aRows, TInt64& aId, TBuf<64>* aStatus)
    {
    CleanupStack::PushL(aRows);
    TJson rows(*aRows);
    TInt n = rows.Count();
    if (n == 0)
        {
        ShowL(_L("No matching records"));
        CleanupStack::PopAndDestroy(aRows);
        return EFalse;
        }
    CDesCArrayFlat* items = new (ELeave) CDesCArrayFlat(8);
    CleanupStack::PushL(items);
    for (TInt i = 0; i < n && i < 50; i++)
        {
        TJson r = rows.At(i);
        TBuf<96> line;
        TBuf<40> a, b;
        r.Member(_L8("customer_ref")).StrL(a);
        if (a.Length() == 0) r.Member(_L8("policy_no")).StrL(a);
        if (a.Length() == 0) r.Member(_L8("claim_no")).StrL(a);
        r.Member(_L8("full_name")).StrL(b);
        if (b.Length() == 0) r.Member(_L8("status")).StrL(b);
        line.Format(_L("%S  %S"), &a, &b);
        items->AppendL(line);
        }
    TInt index = 0;
    CAknListQueryDialog* dlg = new (ELeave) CAknListQueryDialog(&index);
    dlg->PrepareLC(R_PINS_LIST_QUERY);
    dlg->SetItemTextArray(items);
    dlg->SetOwnershipType(ELbmDoesNotOwnItemArray);
    dlg->QueryHeading()->SetTextL(aTitle);
    TBool ok = dlg->RunLD();
    if (ok)
        {
        TJson r = rows.At(index);
        TJson id = r.Member(_L8("customer_id"));
        if (id.IsNull()) id = r.Member(_L8("policy_id"));
        if (id.IsNull()) id = r.Member(_L8("claim_id"));
        aId = id.Int();
        if (aStatus)
            {
            r.Member(_L8("status")).StrL(*aStatus);
            }
        }
    CleanupStack::PopAndDestroy(2, aRows);     // items, then rows (rows was pushed first)
    return ok;
    }

// ---------------------------------------------------------------- menu and dispatch
void CPinsAppUi::DynInitMenuPaneL(TInt, CEikMenuPane* aMenuPane)
    {
    TBool signedIn = iApi->IsSignedIn();
    aMenuPane->SetItemDimmed(EPinsCmdLogin, signedIn);
    aMenuPane->SetItemDimmed(EPinsCmdLogout, !signedIn);
    aMenuPane->SetItemDimmed(EPinsCmdNewCustomer, !signedIn || !HasPermission(iPerms, _L("CUSTOMER_WRITE")));
    aMenuPane->SetItemDimmed(EPinsCmdNewProperty, !signedIn || !HasPermission(iPerms, _L("CUSTOMER_WRITE")));
    aMenuPane->SetItemDimmed(EPinsCmdQuote, !signedIn || !HasPermission(iPerms, _L("POLICY_QUOTE")));
    aMenuPane->SetItemDimmed(EPinsCmdBind, !signedIn || !HasPermission(iPerms, _L("POLICY_BIND")));
    aMenuPane->SetItemDimmed(EPinsCmdActivate, !signedIn || !HasPermission(iPerms, _L("POLICY_BIND")));
    aMenuPane->SetItemDimmed(EPinsCmdFindClaim, !signedIn || !HasPermission(iPerms, _L("CLAIM_WRITE")));
    aMenuPane->SetItemDimmed(EPinsCmdFnol, !signedIn || !HasPermission(iPerms, _L("CLAIM_WRITE")));
    aMenuPane->SetItemDimmed(EPinsCmdPay, !signedIn || !HasPermission(iPerms, _L("CLAIM_PAY")));
    }

void CPinsAppUi::HandleCommandL(TInt aCommand)
    {
    if (aCommand == EEikCmdExit || aCommand == EAknSoftkeyExit)
        {
        Exit();
        return;
        }
    if (iBusy)
        {
        return;                                 // ignore a second command while one is running
        }
    iBusy = ETrue;
    TRAPD(err, DoCommandL(aCommand));
    iBusy = EFalse;
    if (err != KErrNone && err != KErrCancel)
        {
        ReportError(err);
        }
    }

void CPinsAppUi::DoCommandL(TInt aCommand)
    {
    switch (aCommand)
        {
    case EPinsCmdLogin: LoginL(); break;
    case EPinsCmdLogout: iApi->LogoutL(); iUser.Zero(); iPerms.Zero(); ShowL(_L("Signed out")); break;
    case EPinsCmdFindCustomer: FindCustomerL(); break;
    case EPinsCmdNewCustomer: NewCustomerL(); break;
    case EPinsCmdNewProperty: NewPropertyL(); break;
    case EPinsCmdFindPolicy: FindPolicyL(); break;
    case EPinsCmdQuote: QuoteL(); break;
    case EPinsCmdBind: PolicyStepL(ETrue); break;
    case EPinsCmdActivate: PolicyStepL(EFalse); break;
    case EPinsCmdFindClaim: FindClaimL(); break;
    case EPinsCmdFnol: FnolL(); break;
    case EPinsCmdReserve: case EPinsCmdPay: case EPinsCmdSettle: case EPinsCmdDeny: case EPinsCmdCloseClaim: case EPinsCmdFraud:
        ClaimActionL(aCommand);
        break;
    default: break;
        }
    }

// ---------------------------------------------------------------- workflows
void CPinsAppUi::LoginL()
    {
    TBuf<24> user;
    TBuf<40> pass;
    if (!AskL(_L("User name"), user) || !AskL(_L("Password"), pass, ETrue))
        {
        return;
        }
    iApi->LoginL(user, pass);
    pass.FillZ();
    pass.Zero();
    HBufC8* who = iApi->WhoAmIL();
    CleanupStack::PushL(who);
    TJson j(*who);
    j.Member(_L8("username")).StrL(iUser);
    j.Member(_L8("role")).StrL(iRole);
    TJson perms = j.Member(_L8("permissions"));
    iPerms.Zero();
    for (TInt i = 0; i < perms.Count(); i++)
        {
        TBuf<40> p;
        perms.At(i).StrL(p);
        if (iPerms.Length() + p.Length() + 1 < iPerms.MaxLength())
            {
            if (iPerms.Length() > 0) iPerms.Append(',');
            iPerms.Append(p);
            }
        }
    CleanupStack::PopAndDestroy(who);
    TBuf<80> msg;
    msg.Format(_L("Signed in: %S (%S)"), &iUser, &iRole);
    ShowL(msg);
    }

void CPinsAppUi::FindCustomerL()
    {
    TBuf<40> text;
    if (!AskL(_L("Customer name or ref (blank = all)"), text))
        {
        return;
        }
    TInt64 id;
    if (PickRowL(_L("Customers"), iApi->SearchCustomersL(text), id, NULL))
        {
        iLastCustomer = id;
        HBufC8* d = iApi->GetCustomerL(id);
        CleanupStack::PushL(d);
        TJson j(*d);
        TBuf<200> msg;
        TBuf<80> name;
        j.Member(_L8("full_name")).StrL(name);
        msg.Format(_L("%S: %d properties, %d policies"), &name, j.Member(_L8("properties")).Count(), j.Member(_L8("policies")).Count());
        CleanupStack::PopAndDestroy(d);
        ShowL(msg);
        }
    }

void CPinsAppUi::NewCustomerL()
    {
    TBuf<80> name, email;
    TBuf<20> phone;
    TBuf<10> dob;
    if (!AskL(_L("Full name"), name) || !AskL(_L("Email (optional)"), email) || !AskL(_L("Phone (optional)"), phone)
        || !AskL(_L("Date of birth yyyy-MM-dd"), dob))
        {
        return;
        }
    Rules::RequireTextL(name, _L("Name"), 80);
    Rules::PastOrTodayL(dob, _L("Date of birth"));
    TInt64 id = iApi->CreateCustomerL(name, email, phone, dob);
    iLastCustomer = id;
    TBuf<48> msg;
    msg.Format(_L("Customer %d created"), I64INT(id));
    ShowL(msg);
    }

void CPinsAppUi::NewPropertyL()
    {
    if (iLastCustomer == 0)
        {
        ShowL(_L("Find or create a customer first"));
        return;
        }
    TBuf<120> address;
    TBuf<60> city;
    TBuf<4> region;
    TBuf<4> year;
    TBuf<10> cons;
    TBuf<16> value;
    if (!AskL(_L("Address"), address) || !AskL(_L("City"), city) || !AskL(_L("Region (max 4)"), region) || !AskL(_L("Year built"), year)
        || !AskL(_L("WOOD/BRICK/CONCRETE/STEEL"), cons) || !AskL(_L("Replacement value"), value))
        {
        return;
        }
    Rules::RequireTextL(address, _L("Address"), 120);
    Rules::RequireTextL(city, _L("City"), 60);
    Rules::RequireTextL(region, _L("Region"), 4);
    TInt y = Rules::YearBuiltL(year);
    Rules::ConstructionL(cons);
    TInt64 cents = Rules::ParsePositiveL(value, _L("Replacement value"));
    TBuf8<24> dec;
    Rules::FormatDecimal(cents, dec);
    TInt64 id = iApi->AddPropertyL(iLastCustomer, address, city, region, y, cons, dec, EFalse);
    TBuf<48> msg;
    msg.Format(_L("Property %d added"), I64INT(id));
    ShowL(msg);
    }

void CPinsAppUi::FindPolicyL()
    {
    TBuf<40> text;
    if (!AskL(_L("Status filter (blank = all)"), text))
        {
        return;
        }
    TBuf<40> none;
    TInt64 id;
    if (PickRowL(_L("Policies"), iApi->SearchPoliciesL(text, none), id, NULL))
        {
        iLastPolicy = id;
        }
    }

void CPinsAppUi::QuoteL()
    {
    TBuf<12> prop;
    TBuf<16> sum, ded;
    TBuf<10> eff;
    if (!AskL(_L("Property id"), prop) || !AskL(_L("Sum insured"), sum) || !AskL(_L("Deductible"), ded) || !AskL(_L("Effective yyyy-MM-dd"), eff))
        {
        return;
        }
    TInt64 pid = 0;
    for (TInt i = 0; i < prop.Length(); i++) pid = pid * 10 + (prop[i] - '0');
    TInt64 s = Rules::ParsePositiveL(sum, _L("Sum insured"));
    TInt64 d = Rules::ParseMoneyL(ded, _L("Deductible"));
    if (Rules::DateKey(eff) < 0) Rules::FailL(_L("Effective date must be yyyy-MM-dd"));
    TEstimate est;
    Rules::EstimateL(s, d, _L("BRICK"), 1990, Rules::CurrentYear(), EFalse, KDefaultReferralThreshold, est);
    TBuf8<24> s8, d8;
    Rules::FormatDecimal(s, s8);
    Rules::FormatDecimal(d, d8);
    TBuf8<10> e8;
    e8.Copy(eff);
    TInt64 id = iApi->QuoteL(pid, s8, d8, e8);
    iLastPolicy = id;
    TBuf<96> msg;
    msg.Format(_L("Quote policy %d created (server premium is authoritative)"), I64INT(id));
    ShowL(msg);
    }

void CPinsAppUi::PolicyStepL(TBool aBind)
    {
    TBuf<40> none;
    TBuf<64> status;
    TInt64 id;
    if (!PickRowL(_L("Choose policy"), iApi->SearchPoliciesL(none, none), id, &status))
        {
        return;
        }
    if (aBind && !Rules::CanBind(status)) Rules::FailL(_L("Only a QUOTE can be bound"));
    if (!aBind && !Rules::CanActivate(status)) Rules::FailL(_L("Only a BOUND policy can be activated"));
    if (aBind) iApi->BindL(id); else iApi->ActivateL(id);
    ShowL(aBind ? _L("Policy bound") : _L("Policy activated"));
    }

void CPinsAppUi::FindClaimL()
    {
    TBuf<20> none;
    TInt64 id;
    if (PickRowL(_L("Claims"), iApi->SearchClaimsL(none, EFalse), id, NULL))
        {
        iLastClaim = id;
        }
    }

void CPinsAppUi::FnolL()
    {
    TBuf<12> pol;
    TBuf<10> date;
    TBuf<120> text;
    if (!AskL(_L("Policy id"), pol) || !AskL(_L("Loss date yyyy-MM-dd"), date) || !AskL(_L("What happened"), text))
        {
        return;
        }
    TInt64 pid = 0;
    for (TInt i = 0; i < pol.Length(); i++) pid = pid * 10 + (pol[i] - '0');
    Rules::PastOrTodayL(date, _L("Loss date"));
    Rules::RequireTextL(text, _L("Description"), 400);
    TBuf8<10> d8;
    d8.Copy(date);
    TInt64 id = iApi->FnolL(pid, d8, text);
    iLastClaim = id;
    TBuf<48> msg;
    msg.Format(_L("Claim %d lodged"), I64INT(id));
    ShowL(msg);
    }

void CPinsAppUi::ClaimActionL(TInt aCommand)
    {
    TBuf<20> none;
    TBuf<64> status;
    TInt64 id;
    if (!PickRowL(_L("Choose claim"), iApi->SearchClaimsL(none, EFalse), id, &status))
        {
        return;
        }
    TBuf<20> amount;
    TBuf8<24> dec;
    switch (aCommand)
        {
    case EPinsCmdReserve:
        if (!Rules::IsWorkable(status)) Rules::FailL(_L("Reserve only while OPEN or INVESTIGATE"));
        if (!AskL(_L("Reserve amount"), amount)) return;
        Rules::FormatDecimal(Rules::ParseMoneyL(amount, _L("Reserve")), dec);
        iApi->SetReserveL(id, dec);
        break;
    case EPinsCmdPay:
        if (!Rules::IsPayable(status)) Rules::FailL(_L("Claim status does not allow payment"));
        if (!AskL(_L("Payment amount"), amount)) return;
        Rules::FormatDecimal(Rules::ParsePositiveL(amount, _L("Payment")), dec);
        iApi->PayL(id, dec);
        break;
    case EPinsCmdSettle:
        if (!Rules::CanMove(status, _L("SETTLED"))) Rules::FailL(_L("Cannot settle from this status"));
        iApi->SettleL(id);
        break;
    case EPinsCmdDeny:
        if (!Rules::CanMove(status, _L("DENIED"))) Rules::FailL(_L("Cannot deny from this status"));
        iApi->DenyL(id);
        break;
    case EPinsCmdCloseClaim:
        if (!Rules::CanMove(status, _L("CLOSED"))) Rules::FailL(_L("Cannot close from this status"));
        iApi->CloseClaimL(id);
        break;
    default:
        iApi->FlagFraudL(id, ETrue);
        break;
        }
    ShowL(_L("Claim updated"));
    }
