// PINS S60 - CApiClient implementation. NOT compiled. UNVERIFIED: RHTTP* signatures and header-field helpers written from memory
// of the S60 3rd Edition http client API (see docs/modernization/UNVERIFIED_APIS.md).
#include "ApiClient.h"
#include "Rules.h"
#include <http/rhttpheaders.h>
#include <http/mhttpdatasupplier.h>

_LIT8(KContentType, "application/json");
_LIT8(KTokenHeader, "X-Pins-Token");

// request body supplier: hands the whole body in one chunk
class CBodySupplier : public CBase, public MHTTPDataSupplier
    {
public:
    CBodySupplier(const TDesC8& aBody) : iBody(aBody) {}
    TBool GetNextDataPart(TPtrC8& aDataPart) { aDataPart.Set(iBody); return ETrue; }
    void ReleaseData() {}
    TInt OverallDataSize() { return iBody.Length(); }
    TInt Reset() { return KErrNone; }
private:
    TPtrC8 iBody;
    };

CApiClient* CApiClient::NewL()
    {
    CApiClient* self = new (ELeave) CApiClient;
    CleanupStack::PushL(self);
    self->ConstructL();
    CleanupStack::Pop(self);
    return self;
    }

CApiClient::CApiClient() : iTimeoutSeconds(15)
    {
    }

void CApiClient::ConstructL()
    {
    iSession.OpenL();
    iSessionOpen = ETrue;
    iBase = HBufC8::NewL(0);
    }

CApiClient::~CApiClient()
    {
    if (iSessionOpen)
        {
        iSession.Close();
        }
    delete iBase;
    delete iToken;
    delete iResponse;
    }

void CApiClient::SetServerL(const TDesC8& aBaseUrl, TInt aTimeoutSeconds)
    {
    if (aBaseUrl.Length() == 0)
        {
        Rules::FailL(_L("Server URL is required"));
        }
    HBufC8* b = aBaseUrl.AllocL();
    delete iBase;
    iBase = b;
    iTimeoutSeconds = aTimeoutSeconds < 5 ? 5 : aTimeoutSeconds;
    }

void CApiClient::SetErrorL(const TDesC8& aCode, const TDesC8& aMessage)
    {
    iErrorCode.Copy(aCode.Left(iErrorCode.MaxLength()));
    iError.Copy(aMessage.Left(iError.MaxLength()));
    }

void CApiClient::MHFRunL(RHTTPTransaction aTransaction, const THTTPEvent& aEvent)
    {
    switch (aEvent.iStatus)
        {
    case THTTPEvent::EGotResponseHeaders:
        iHttpStatus = aTransaction.Response().StatusCode();
        break;
    case THTTPEvent::EGotResponseBodyData:
        {
        MHTTPDataSupplier* body = aTransaction.Response().Body();
        TPtrC8 part;
        body->GetNextDataPart(part);
        TInt old = iResponse ? iResponse->Length() : 0;
        HBufC8* grown = iResponse ? iResponse->ReAllocL(old + part.Length()) : HBufC8::NewL(part.Length());
        iResponse = grown;
        iResponse->Des().Append(part);
        body->ReleaseData();
        }
        break;
    case THTTPEvent::EResponseComplete:
    case THTTPEvent::ESucceeded:
        if (aEvent.iStatus == THTTPEvent::ESucceeded)
            {
            aTransaction.Close();
            if (iWait.IsStarted()) iWait.AsyncStop();
            }
        break;
    case THTTPEvent::EFailed:
        iTransError = KErrNetwork;
        aTransaction.Close();
        if (iWait.IsStarted()) iWait.AsyncStop();
        break;
    default:
        if (aEvent.iStatus < 0)
            {
            iTransError = aEvent.iStatus;
            aTransaction.Close();
            if (iWait.IsStarted()) iWait.AsyncStop();
            }
        break;
        }
    }

TInt CApiClient::MHFRunError(TInt aError, RHTTPTransaction, const THTTPEvent&)
    {
    iTransError = aError;
    if (iWait.IsStarted())
        {
        iWait.AsyncStop();
        }
    return KErrNone;
    }

HBufC8* CApiClient::PostL(const TDesC8& aPath, const TDesC8& aBody, TBool aWithToken)
    {
    delete iResponse;
    iResponse = NULL;
    iHttpStatus = 0;
    iTransError = KErrNone;

    HBufC8* url = HBufC8::NewLC(iBase->Length() + aPath.Length());
    url->Des().Append(*iBase);
    url->Des().Append(aPath);
    TUriParser8 uri;
    User::LeaveIfError(uri.Parse(*url));

    RHTTPTransaction tr = iSession.OpenTransactionL(uri, *this, iSession.StringPool().StringF(HTTP::EPOST, RHTTPSession::GetTable()));
    CleanupClosePushL(tr);
    RHTTPHeaders hdr = tr.Request().GetHeaderCollection();
    RStringF ct = iSession.StringPool().OpenFStringL(KContentType);
    CleanupClosePushL(ct);
    hdr.SetFieldL(iSession.StringPool().StringF(HTTP::EContentType, RHTTPSession::GetTable()), THTTPHdrVal(ct));
    CleanupStack::PopAndDestroy(&ct);
    if (aWithToken && iToken)
        {
        RStringF name = iSession.StringPool().OpenFStringL(KTokenHeader);
        CleanupClosePushL(name);
        RStringF val = iSession.StringPool().OpenFStringL(*iToken);
        CleanupClosePushL(val);
        hdr.SetRawFieldL(name, *iToken, _L8(","));
        CleanupStack::PopAndDestroy(2, &name);
        }
    CBodySupplier* supplier = new (ELeave) CBodySupplier(aBody);
    CleanupStack::PushL(supplier);
    tr.Request().SetBody(*supplier);
    tr.SubmitL();
    iWait.Start();                       // blocks the caller (not the scheduler) until MHFRunL stops it
    CleanupStack::PopAndDestroy(supplier);
    CleanupStack::Pop(&tr);
    CleanupStack::PopAndDestroy(url);

    if (iTransError != KErrNone || iResponse == NULL)
        {
        SetErrorL(_L8("network"), _L8("Cannot reach the PINS server"));
        User::Leave(KErrNetwork);
        }
    HBufC8* reply = iResponse;
    iResponse = NULL;
    CleanupStack::PushL(reply);
    HBufC8* data = ExtractDataL(*reply, iHttpStatus);
    CleanupStack::PopAndDestroy(reply);
    return data;
    }

HBufC8* CApiClient::ExtractDataL(const TDesC8& aReply, TInt)
    {
    TJson root(aReply);
    if (!root.Member(_L8("ok")).Bool())
        {
        TBuf<160> msg;
        root.Member(_L8("message")).StrL(msg);
        TBuf<32> code;
        root.Member(_L8("code")).StrL(code);
        TBuf8<32> code8;
        code8.Copy(code);
        TBuf8<160> msg8;
        msg8.Copy(msg);
        SetErrorL(code8, msg8);
        User::Leave(KErrApi);
        }
    return root.Member(_L8("data")).Raw().AllocL();
    }

HBufC8* CApiClient::InvokeL(const TDesC8& aRoute, CJsonWriter* aArgs)
    {
    CleanupStack::PushL(aArgs);
    if (iToken == NULL)
        {
        SetErrorL(_L8("auth_required"), _L8("Not signed in"));
        User::Leave(KErrApi);
        }
    HBufC8* path = HBufC8::NewLC(aRoute.Length() + 5);
    path->Des().Append(_L8("/api/"));
    path->Des().Append(aRoute);
    HBufC8* data = PostL(*path, aArgs->Body(), ETrue);
    CleanupStack::PopAndDestroy(2, aArgs);
    return data;
    }

void CApiClient::LoginL(const TDesC& aUser, const TDesC& aPassword)
    {
    CJsonWriter* w = CJsonWriter::NewLC();
    w->AddStrL(_L8("username"), aUser);
    w->AddStrL(_L8("password"), aPassword);
    HBufC8* data = PostL(_L8("/api/login"), w->Body(), EFalse);
    CleanupStack::PopAndDestroy(w);
    CleanupStack::PushL(data);
    TJson d(*data);
    TPtrC8 tok = d.Member(_L8("token")).Raw();
    if (tok.Length() < 3)
        {
        SetErrorL(_L8("protocol"), _L8("The server did not return a session"));
        User::Leave(KErrApi);
        }
    HBufC8* t = tok.Mid(1, tok.Length() - 2).AllocL();      // strip the JSON quotes; the token is plain hex
    delete iToken;
    iToken = t;
    CleanupStack::PopAndDestroy(data);
    }

void CApiClient::LogoutL()
    {
    if (iToken == NULL)
        {
        return;
        }
    TRAPD(err, PostL(_L8("/api/logout"), _L8("{}"), ETrue));
    (void) err;                            // sign-out must always succeed locally
    delete iToken;
    iToken = NULL;
    }

HBufC8* CApiClient::WhoAmIL()
    {
    CJsonWriter* w = CJsonWriter::NewLC();
    CleanupStack::Pop(w);
    return InvokeL(_L8("auth/whoami"), w);
    }

HBufC8* CApiClient::SearchCustomersL(const TDesC& aText)
    {
    CJsonWriter* w = CJsonWriter::NewLC();
    w->AddStrL(_L8("text"), aText);
    CleanupStack::Pop(w);
    return InvokeL(_L8("customers/search"), w);
    }

HBufC8* CApiClient::GetCustomerL(TInt64 aCustomerId)
    {
    CJsonWriter* w = CJsonWriter::NewLC();
    w->AddNumL(_L8("customer_id"), aCustomerId);
    CleanupStack::Pop(w);
    return InvokeL(_L8("customers/get"), w);
    }

static TInt64 IdFromL(HBufC8* aData)
    {
    CleanupStack::PushL(aData);
    TInt64 v = TJson(*aData).Int(0);
    CleanupStack::PopAndDestroy(aData);
    return v;
    }

TInt64 CApiClient::CreateCustomerL(const TDesC& aName, const TDesC& aEmail, const TDesC& aPhone, const TDesC& aDob)
    {
    CJsonWriter* w = CJsonWriter::NewLC();
    w->AddStrL(_L8("name"), aName);
    w->AddStrL(_L8("email"), aEmail);
    w->AddStrL(_L8("phone"), aPhone);
    w->AddStrL(_L8("dob"), aDob);
    CleanupStack::Pop(w);
    return IdFromL(InvokeL(_L8("customers/create"), w));
    }

void CApiClient::UpdateCustomerL(TInt64 aCustomerId, const TDesC& aEmail, const TDesC& aPhone)
    {
    CJsonWriter* w = CJsonWriter::NewLC();
    w->AddNumL(_L8("customer_id"), aCustomerId);
    w->AddStrL(_L8("email"), aEmail);
    w->AddStrL(_L8("phone"), aPhone);
    CleanupStack::Pop(w);
    delete InvokeL(_L8("customers/update"), w);
    }

TInt64 CApiClient::AddPropertyL(TInt64 aCustomerId, const TDesC& aAddress, const TDesC& aCity, const TDesC& aRegion, TInt aYear,
                                const TDesC& aConstruction, const TDesC8& aReplacement, TBool aFlood)
    {
    CJsonWriter* w = CJsonWriter::NewLC();
    w->AddNumL(_L8("customer_id"), aCustomerId);
    w->AddStrL(_L8("address"), aAddress);
    w->AddStrL(_L8("city"), aCity);
    w->AddStrL(_L8("region"), aRegion);
    w->AddNumL(_L8("year_built"), aYear);
    w->AddStrL(_L8("construction"), aConstruction);
    w->AddRawStrL(_L8("replacement_value"), aReplacement);
    w->AddBoolL(_L8("flood_zone"), aFlood);
    CleanupStack::Pop(w);
    return IdFromL(InvokeL(_L8("customers/add_property"), w));
    }

HBufC8* CApiClient::SearchPoliciesL(const TDesC& aStatus, const TDesC& aText)
    {
    CJsonWriter* w = CJsonWriter::NewLC();
    if (aStatus.Length() == 0) w->AddNullL(_L8("status")); else w->AddStrL(_L8("status"), aStatus);
    if (aText.Length() == 0) w->AddNullL(_L8("text")); else w->AddStrL(_L8("text"), aText);
    CleanupStack::Pop(w);
    return InvokeL(_L8("policies/search"), w);
    }

HBufC8* CApiClient::GetPolicyL(TInt64 aPolicyId)
    {
    CJsonWriter* w = CJsonWriter::NewLC();
    w->AddNumL(_L8("policy_id"), aPolicyId);
    CleanupStack::Pop(w);
    return InvokeL(_L8("policies/get"), w);
    }

TInt64 CApiClient::QuoteL(TInt64 aPropertyId, const TDesC8& aSum, const TDesC8& aDeductible, const TDesC8& aEffective)
    {
    CJsonWriter* w = CJsonWriter::NewLC();
    w->AddNumL(_L8("property_id"), aPropertyId);
    w->AddRawStrL(_L8("sum_insured"), aSum);
    w->AddRawStrL(_L8("deductible"), aDeductible);
    w->AddRawStrL(_L8("effective"), aEffective);
    CleanupStack::Pop(w);
    return IdFromL(InvokeL(_L8("policies/quote"), w));
    }

void CApiClient::BindL(TInt64 aPolicyId)
    {
    CJsonWriter* w = CJsonWriter::NewLC();
    w->AddNumL(_L8("policy_id"), aPolicyId);
    CleanupStack::Pop(w);
    delete InvokeL(_L8("policies/bind"), w);
    }

void CApiClient::ActivateL(TInt64 aPolicyId)
    {
    CJsonWriter* w = CJsonWriter::NewLC();
    w->AddNumL(_L8("policy_id"), aPolicyId);
    CleanupStack::Pop(w);
    delete InvokeL(_L8("policies/activate"), w);
    }

HBufC8* CApiClient::SearchClaimsL(const TDesC& aStatus, TBool aFraudOnly)
    {
    CJsonWriter* w = CJsonWriter::NewLC();
    if (aStatus.Length() == 0) w->AddNullL(_L8("status")); else w->AddStrL(_L8("status"), aStatus);
    w->AddBoolL(_L8("fraud_only"), aFraudOnly);
    CleanupStack::Pop(w);
    return InvokeL(_L8("claims/search"), w);
    }

HBufC8* CApiClient::GetClaimL(TInt64 aClaimId)
    {
    CJsonWriter* w = CJsonWriter::NewLC();
    w->AddNumL(_L8("claim_id"), aClaimId);
    CleanupStack::Pop(w);
    return InvokeL(_L8("claims/get"), w);
    }

TInt64 CApiClient::FnolL(TInt64 aPolicyId, const TDesC8& aLossDate, const TDesC& aDescription)
    {
    CJsonWriter* w = CJsonWriter::NewLC();
    w->AddNumL(_L8("policy_id"), aPolicyId);
    w->AddRawStrL(_L8("loss_date"), aLossDate);
    w->AddStrL(_L8("description"), aDescription);
    CleanupStack::Pop(w);
    return IdFromL(InvokeL(_L8("claims/fnol"), w));
    }

void CApiClient::SetReserveL(TInt64 aClaimId, const TDesC8& aReserve)
    {
    CJsonWriter* w = CJsonWriter::NewLC();
    w->AddNumL(_L8("claim_id"), aClaimId);
    w->AddRawStrL(_L8("reserve"), aReserve);
    CleanupStack::Pop(w);
    delete InvokeL(_L8("claims/set_reserve"), w);
    }

TInt64 CApiClient::PayL(TInt64 aClaimId, const TDesC8& aAmount)
    {
    CJsonWriter* w = CJsonWriter::NewLC();
    w->AddNumL(_L8("claim_id"), aClaimId);
    w->AddRawStrL(_L8("amount"), aAmount);
    CleanupStack::Pop(w);
    return IdFromL(InvokeL(_L8("claims/pay"), w));
    }

void CApiClient::SettleL(TInt64 aClaimId)
    {
    CJsonWriter* w = CJsonWriter::NewLC();
    w->AddNumL(_L8("claim_id"), aClaimId);
    CleanupStack::Pop(w);
    delete InvokeL(_L8("claims/settle"), w);
    }

void CApiClient::DenyL(TInt64 aClaimId)
    {
    CJsonWriter* w = CJsonWriter::NewLC();
    w->AddNumL(_L8("claim_id"), aClaimId);
    CleanupStack::Pop(w);
    delete InvokeL(_L8("claims/deny"), w);
    }

void CApiClient::CloseClaimL(TInt64 aClaimId)
    {
    CJsonWriter* w = CJsonWriter::NewLC();
    w->AddNumL(_L8("claim_id"), aClaimId);
    CleanupStack::Pop(w);
    delete InvokeL(_L8("claims/close"), w);
    }

void CApiClient::FlagFraudL(TInt64 aClaimId, TBool aFlag)
    {
    CJsonWriter* w = CJsonWriter::NewLC();
    w->AddNumL(_L8("claim_id"), aClaimId);
    w->AddBoolL(_L8("flag"), aFlag);
    CleanupStack::Pop(w);
    delete InvokeL(_L8("claims/flag_fraud"), w);
    }
