// PINS S60 - the only class that talks to the PINS backend: RHTTPSession (http client API) driven through MHTTPTransactionCallback,
// made synchronous for callers with CActiveSchedulerWait. NOT compiled. Every operation is one function that fills a CJsonWriter and
// calls InvokeL() with a literal route; tools/qa/contract-check.py reads that shape. Protocol: docs/CLIENT_SPEC.md section 2.
#ifndef PINS_APICLIENT_H
#define PINS_APICLIENT_H

#include <e32base.h>
#include <http.h>
#include "Json.h"

const TInt KErrApi = -1002;                 // the server answered ok:false; LastError() holds code and message
const TInt KErrNetwork = -1003;

class CApiClient : public CBase, public MHTTPTransactionCallback
    {
public:
    static CApiClient* NewL();
    ~CApiClient();

    void SetServerL(const TDesC8& aBaseUrl, TInt aTimeoutSeconds);
    TBool IsSignedIn() const { return iToken != NULL; }
    const TDesC& LastError() const { return iError; }
    const TDesC8& LastErrorCode() const { return iErrorCode; }

    void LoginL(const TDesC& aUser, const TDesC& aPassword);
    void LogoutL();
    // replies: JSON text (ownership passes to the caller, on the cleanup stack when the L function returns)
    HBufC8* WhoAmIL();
    HBufC8* SearchCustomersL(const TDesC& aText);
    HBufC8* GetCustomerL(TInt64 aCustomerId);
    TInt64 CreateCustomerL(const TDesC& aName, const TDesC& aEmail, const TDesC& aPhone, const TDesC& aDob);
    void UpdateCustomerL(TInt64 aCustomerId, const TDesC& aEmail, const TDesC& aPhone);
    TInt64 AddPropertyL(TInt64 aCustomerId, const TDesC& aAddress, const TDesC& aCity, const TDesC& aRegion, TInt aYear,
                        const TDesC& aConstruction, const TDesC8& aReplacement, TBool aFlood);
    HBufC8* SearchPoliciesL(const TDesC& aStatus, const TDesC& aText);
    HBufC8* GetPolicyL(TInt64 aPolicyId);
    TInt64 QuoteL(TInt64 aPropertyId, const TDesC8& aSum, const TDesC8& aDeductible, const TDesC8& aEffective);
    void BindL(TInt64 aPolicyId);
    void ActivateL(TInt64 aPolicyId);
    HBufC8* SearchClaimsL(const TDesC& aStatus, TBool aFraudOnly);
    HBufC8* GetClaimL(TInt64 aClaimId);
    TInt64 FnolL(TInt64 aPolicyId, const TDesC8& aLossDate, const TDesC& aDescription);
    void SetReserveL(TInt64 aClaimId, const TDesC8& aReserve);
    TInt64 PayL(TInt64 aClaimId, const TDesC8& aAmount);
    void SettleL(TInt64 aClaimId);
    void DenyL(TInt64 aClaimId);
    void CloseClaimL(TInt64 aClaimId);
    void FlagFraudL(TInt64 aClaimId, TBool aFlag);

    // MHTTPTransactionCallback
    void MHFRunL(RHTTPTransaction aTransaction, const THTTPEvent& aEvent);
    TInt MHFRunError(TInt aError, RHTTPTransaction aTransaction, const THTTPEvent& aEvent);

private:
    CApiClient();
    void ConstructL();
    HBufC8* PostL(const TDesC8& aPath, const TDesC8& aBody, TBool aWithToken);
    HBufC8* InvokeL(const TDesC8& aRoute, CJsonWriter* aArgs);        // takes ownership of aArgs; returns the "data" JSON text
    HBufC8* ExtractDataL(const TDesC8& aReply, TInt aStatus);
    void SetErrorL(const TDesC8& aCode, const TDesC8& aMessage);

    RHTTPSession iSession;
    TBool iSessionOpen;
    HBufC8* iBase;
    HBufC8* iToken;
    HBufC8* iResponse;
    TInt iHttpStatus;
    TInt iTransError;
    TInt iTimeoutSeconds;
    TBuf<160> iError;
    TBuf8<32> iErrorCode;
    CActiveSchedulerWait iWait;
    };

#endif
