// PINS S60 (Symbian OS 9.2 / S60 3rd Edition FP1) - money, validation, rating estimate and status machines.
// Constants mirror backend/pins/rules.py (checked by tools/qa/contract-check.py). The server stays authoritative.
// Written from memory of Symbian C++ idioms (leaves, descriptors, T/C/R classes); NOT compiled (no S60 SDK on the authoring machine).
#ifndef PINS_RULES_H
#define PINS_RULES_H

#include <e32base.h>
#include <e32std.h>

const TInt KErrRule = -1001;               // a business-rule leave; the text is in Rules::LastMessage()
const TInt KBaseRateBp = 35;
const TInt KFactorWood = 130;
const TInt KFactorBrick = 100;
const TInt KFactorConcrete = 90;
const TInt KFactorSteel = 85;
const TInt64 KDefaultReferralThreshold = 50000000;

class TEstimate
    {
public:
    TInt64 iPremium;
    TBool iReferral;
    TBuf<64> iReason;
    };

class Rules
    {
public:
    // ---- error reporting: stores a message and leaves with KErrRule
    static void FailL(const TDesC& aMessage);
    static const TDesC& LastMessage();

    // ---- money (whole cents, TInt64; never floating point)
    static TInt64 ParseMoneyL(const TDesC& aText, const TDesC& aLabel);
    static TInt64 ParsePositiveL(const TDesC& aText, const TDesC& aLabel);
    static void FormatDecimal(TInt64 aCents, TDes8& aOut);      // "1234.50"
    static void FormatDisplay(TInt64 aCents, TDes& aOut);       // "1,234.50"

    // ---- text and dates
    static void RequireTextL(const TDesC& aText, const TDesC& aLabel, TInt aMax);
    static TInt DateKey(const TDesC& aText);                    // yyyymmdd, or -1 when not a real yyyy-MM-dd date
    static TInt TodayKey();
    static TInt CurrentYear();
    static void PastOrTodayL(const TDesC& aText, const TDesC& aLabel);
    static TInt YearBuiltL(const TDesC& aText);
    static void ConstructionL(const TDesC& aText);

    // ---- rating (display only)
    static TInt ConstructionFactorL(const TDesC& aConstruction);
    static TInt AgeFactorL(TInt aYearBuilt, TInt aNow);
    static TInt DeductibleCreditL(TInt64 aDeductible, TInt64 aSumInsured);
    static void EstimateL(TInt64 aSum, TInt64 aDed, const TDesC& aConstruction, TInt aYear, TInt aNow,
                          TBool aFlood, TInt64 aThreshold, TEstimate& aOut);
    static void CheckSumInsuredL(TInt64 aSum, TInt64 aReplacement);

    // ---- status machines
    static TBool IsWorkable(const TDesC& aStatus);
    static TBool IsPayable(const TDesC& aStatus);
    static TBool CanMove(const TDesC& aFrom, const TDesC& aTo);
    static TBool CanBind(const TDesC& aPolicyStatus);
    static TBool CanActivate(const TDesC& aPolicyStatus);
    };

#endif
