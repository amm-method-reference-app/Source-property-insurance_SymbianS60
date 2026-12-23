// PINS S60 - application framework classes (AVKON). NOT compiled. UNVERIFIED: AVKON class names/signatures are from memory.
#ifndef PINS_APP_H
#define PINS_APP_H

#include <aknapp.h>
#include <akndoc.h>
#include <aknappui.h>
#include <eikmenup.h>
#include <badesca.h>
#include "ApiClient.h"

const TUid KUidPinsApp = { 0xE0A1B2C3 };      // development UID in the unprotected test range, from memory (UNVERIFIED)

#include "PinsApp.hrh"                          // command ids live in one place, shared with the resource file

class CPinsApplication : public CAknApplication
    {
private:
    CApaDocument* CreateDocumentL();
    TUid AppDllUid() const;
    };

class CPinsDocument : public CAknDocument
    {
public:
    CPinsDocument(CEikApplication& aApp) : CAknDocument(aApp) {}
private:
    CEikAppUi* CreateAppUiL();
    };

class CPinsAppUi : public CAknAppUi
    {
public:
    void ConstructL();
    ~CPinsAppUi();
    void HandleCommandL(TInt aCommand);
    void DynInitMenuPaneL(TInt aResourceId, CEikMenuPane* aMenuPane);
private:
    void DoCommandL(TInt aCommand);
    TBool AskL(const TDesC& aPrompt, TDes& aValue, TBool aSecret = EFalse);
    TBool PickRowL(const TDesC& aTitle, HBufC8* aRows, TInt64& aId, TBuf<64>* aStatus);
    void ShowL(const TDesC& aText);
    void ReportError(TInt aErr);
    void LoginL();
    void FindCustomerL();
    void NewCustomerL();
    void NewPropertyL();
    void FindPolicyL();
    void QuoteL();
    void PolicyStepL(TBool aBind);
    void FindClaimL();
    void FnolL();
    void ClaimActionL(TInt aCommand);

    CApiClient* iApi;
    TBool iBusy;                    // blocks re-entry while a request is in flight (duplicate-submission prevention)
    TBuf<24> iUser;
    TBuf<24> iRole;
    TBuf<256> iPerms;               // comma separated permission names from auth/whoami
    TInt64 iLastCustomer;
    TInt64 iLastPolicy;
    TInt64 iLastClaim;
    };

#endif
