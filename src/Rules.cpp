// PINS S60 - rules implementation. See Rules.h. NOT compiled.
#include "Rules.h"
#include <e32math.h>

static TBuf<160> gLastMessage;      // writable static data: allowed in an S60 3rd Edition EXE (UNVERIFIED for this build)

void Rules::FailL(const TDesC& aMessage)
    {
    gLastMessage.Copy(aMessage.Left(gLastMessage.MaxLength()));
    User::Leave(KErrRule);
    }

const TDesC& Rules::LastMessage()
    {
    return gLastMessage;
    }

static TBool AllDigits(const TDesC& aText)
    {
    for (TInt i = 0; i < aText.Length(); i++)
        {
        if (aText[i] < '0' || aText[i] > '9')
            {
            return EFalse;
            }
        }
    return ETrue;
    }

static void FailLabelL(const TDesC& aLabel, const TDesC& aTail)
    {
    TBuf<160> m;
    m.Append(aLabel.Left(60));
    m.Append(aTail.Left(60));
    Rules::FailL(m);
    }

TInt64 Rules::ParseMoneyL(const TDesC& aText, const TDesC& aLabel)
    {
    TBuf<32> t;
    for (TInt i = 0; i < aText.Length() && t.Length() < t.MaxLength(); i++)
        {
        if (aText[i] != ',' && aText[i] != ' ')
            {
            t.Append(aText[i]);
            }
        }
    if (t.Length() == 0)
        {
        FailLabelL(aLabel, _L(" is required"));
        }
    TInt dot = t.Locate('.');
    TPtrC whole = dot < 0 ? TPtrC(t) : t.Left(dot);
    TPtrC frac = dot < 0 ? TPtrC() : TPtrC(t.Mid(dot + 1));
    if (whole.Length() < 1 || whole.Length() > 13 || frac.Length() > 2 || (dot >= 0 && frac.Length() == 0)
        || !AllDigits(whole) || !AllDigits(frac))
        {
        FailLabelL(aLabel, _L(" is not a valid amount"));
        }
    TInt64 cents = 0;
    for (TInt i = 0; i < whole.Length(); i++)
        {
        cents = cents * 10 + (whole[i] - '0');
        }
    cents *= 100;
    if (frac.Length() >= 1)
        {
        cents += (frac[0] - '0') * 10;
        }
    if (frac.Length() == 2)
        {
        cents += (frac[1] - '0');
        }
    return cents;
    }

TInt64 Rules::ParsePositiveL(const TDesC& aText, const TDesC& aLabel)
    {
    TInt64 c = ParseMoneyL(aText, aLabel);
    if (c <= 0)
        {
        FailLabelL(aLabel, _L(" must be greater than zero"));
        }
    return c;
    }

void Rules::FormatDecimal(TInt64 aCents, TDes8& aOut)
    {
    TInt64 c = aCents < 0 ? -aCents : aCents;
    TInt64 whole = c / 100;
    TInt rest = I64INT(c % 100);
    aOut.Zero();
    if (aCents < 0)
        {
        aOut.Append('-');
        }
    aOut.AppendNum(whole);
    aOut.Append('.');
    if (rest < 10)
        {
        aOut.Append('0');
        }
    aOut.AppendNum(rest);
    }

void Rules::FormatDisplay(TInt64 aCents, TDes& aOut)
    {
    TInt64 c = aCents < 0 ? -aCents : aCents;
    TBuf<24> whole;
    whole.AppendNum(c / 100);
    aOut.Zero();
    if (aCents < 0)
        {
        aOut.Append('-');
        }
    for (TInt i = 0; i < whole.Length(); i++)
        {
        if (i > 0 && (whole.Length() - i) % 3 == 0)
            {
            aOut.Append(',');
            }
        aOut.Append(whole[i]);
        }
    TInt rest = I64INT(c % 100);
    aOut.Append('.');
    if (rest < 10)
        {
        aOut.Append('0');
        }
    aOut.AppendNum(rest);
    }

void Rules::RequireTextL(const TDesC& aText, const TDesC& aLabel, TInt aMax)
    {
    TInt len = aText.Length();
    TInt start = 0;
    while (start < len && aText[start] == ' ')
        {
        start++;
        }
    if (start == len)
        {
        FailLabelL(aLabel, _L(" is required"));
        }
    if (len - start > aMax)
        {
        FailLabelL(aLabel, _L(" is too long"));
        }
    }

static TBool IsLeap(TInt y)
    {
    return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
    }

static TInt Num(const TDesC& aText, TInt aFrom, TInt aLen)
    {
    TPtrC part = aText.Mid(aFrom, aLen);
    if (!AllDigits(part))
        {
        return -1;
        }
    TInt v = 0;
    for (TInt i = 0; i < part.Length(); i++)
        {
        v = v * 10 + (part[i] - '0');
        }
    return v;
    }

TInt Rules::DateKey(const TDesC& aText)
    {
    if (aText.Length() != 10 || aText[4] != '-' || aText[7] != '-')
        {
        return -1;
        }
    TInt y = Num(aText, 0, 4);
    TInt m = Num(aText, 5, 2);
    TInt d = Num(aText, 8, 2);
    if (y < 1 || m < 1 || m > 12 || d < 1)
        {
        return -1;
        }
    static const TInt dim[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    TInt max = (m == 2 && IsLeap(y)) ? 29 : dim[m - 1];
    return d > max ? -1 : y * 10000 + m * 100 + d;
    }

TInt Rules::TodayKey()
    {
    TTime now;
    now.HomeTime();
    TDateTime dt = now.DateTime();
    return dt.Year() * 10000 + (dt.Month() + 1) * 100 + (dt.Day() + 1);    // Symbian months and days are zero-based
    }

TInt Rules::CurrentYear()
    {
    return TodayKey() / 10000;
    }

void Rules::PastOrTodayL(const TDesC& aText, const TDesC& aLabel)
    {
    TInt k = DateKey(aText);
    if (k < 0)
        {
        FailLabelL(aLabel, _L(" must be a date in yyyy-MM-dd form"));
        }
    if (k > TodayKey())
        {
        FailLabelL(aLabel, _L(" cannot be in the future"));
        }
    }

TInt Rules::YearBuiltL(const TDesC& aText)
    {
    TInt v = (aText.Length() >= 1 && aText.Length() <= 4) ? Num(aText, 0, aText.Length()) : -1;
    if (v < 1700 || v > CurrentYear())
        {
        FailL(_L("Year built must be between 1700 and the current year"));
        }
    return v;
    }

void Rules::ConstructionL(const TDesC& aText)
    {
    ConstructionFactorL(aText);
    }

TInt Rules::ConstructionFactorL(const TDesC& aConstruction)
    {
    if (aConstruction.CompareF(_L("WOOD")) == 0) return KFactorWood;
    if (aConstruction.CompareF(_L("BRICK")) == 0) return KFactorBrick;
    if (aConstruction.CompareF(_L("CONCRETE")) == 0) return KFactorConcrete;
    if (aConstruction.CompareF(_L("STEEL")) == 0) return KFactorSteel;
    FailL(_L("Unknown construction type"));
    return 0;
    }

TInt Rules::AgeFactorL(TInt aYearBuilt, TInt aNow)
    {
    TInt age = aNow - aYearBuilt;
    if (age < 0)
        {
        FailL(_L("Year built is in the future"));
        }
    if (age <= 10) return 90;
    if (age <= 40) return 100;
    if (age <= 70) return 115;
    return 135;
    }

TInt Rules::DeductibleCreditL(TInt64 aDeductible, TInt64 aSumInsured)
    {
    if (aDeductible < 0 || aDeductible >= aSumInsured)
        {
        FailL(_L("Deductible must be between 0 and the sum insured"));
        }
    TInt pct = I64INT(aDeductible * 100 / aSumInsured);
    if (pct >= 2) return 90;
    if (pct >= 1) return 95;
    return 100;
    }

void Rules::EstimateL(TInt64 aSum, TInt64 aDed, const TDesC& aConstruction, TInt aYear, TInt aNow,
                      TBool aFlood, TInt64 aThreshold, TEstimate& aOut)
    {
    if (aSum <= 0)
        {
        FailL(_L("Sum insured must be greater than zero"));
        }
    TInt64 p = aSum * KBaseRateBp / 10000;
    p = p * ConstructionFactorL(aConstruction) / 100;
    p = p * AgeFactorL(aYear, aNow) / 100;
    p = p * DeductibleCreditL(aDed, aSum) / 100;
    if (aFlood)
        {
        p = p * 125 / 100;
        }
    aOut.iPremium = p;
    aOut.iReferral = EFalse;
    aOut.iReason.Zero();
    if (aSum >= aThreshold)
        {
        aOut.iReferral = ETrue;
        aOut.iReason.Copy(_L("Sum insured at or above referral threshold"));
        }
    else if (aFlood && AgeFactorL(aYear, aNow) >= 135)
        {
        aOut.iReferral = ETrue;
        aOut.iReason.Copy(_L("Old building in flood zone"));
        }
    }

void Rules::CheckSumInsuredL(TInt64 aSum, TInt64 aReplacement)
    {
    if (aSum > aReplacement * 120 / 100)
        {
        FailL(_L("Sum insured exceeds 120% of replacement value"));
        }
    }

TBool Rules::IsWorkable(const TDesC& s)
    {
    return s == _L("OPEN") || s == _L("INVESTIGATE");
    }

TBool Rules::IsPayable(const TDesC& s)
    {
    return s == _L("OPEN") || s == _L("INVESTIGATE") || s == _L("SETTLED");
    }

TBool Rules::CanMove(const TDesC& aFrom, const TDesC& aTo)
    {
    if (aFrom == _L("OPEN")) return aTo == _L("INVESTIGATE") || aTo == _L("SETTLED") || aTo == _L("DENIED");
    if (aFrom == _L("INVESTIGATE")) return aTo == _L("SETTLED") || aTo == _L("DENIED");
    if (aFrom == _L("SETTLED") || aFrom == _L("DENIED")) return aTo == _L("CLOSED");
    return EFalse;
    }

TBool Rules::CanBind(const TDesC& s)
    {
    return s == _L("QUOTE");
    }

TBool Rules::CanActivate(const TDesC& s)
    {
    return s == _L("BOUND");
    }
