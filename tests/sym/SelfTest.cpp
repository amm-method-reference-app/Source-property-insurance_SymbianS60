// PINS S60 self-test: rules and JSON only (an emulator console EXE using the E32Main/RTest style). NOT compiled, NOT run.
#include <e32test.h>
#include "Rules.h"
#include "Json.h"

LOCAL_D RTest test(_L("PINS S60 self-test"));
LOCAL_D TInt gChecks = 0;
LOCAL_D TInt gFailures = 0;

LOCAL_C void Check(const TDesC& aName, TBool aOk)
    {
    gChecks++;
    if (!aOk)
        {
        gFailures++;
        test.Printf(_L("FAIL %S\n"), &aName);
        }
    }

LOCAL_C TBool Leaves(TInt64 (*aFn)())
    {
    TRAPD(err, aFn());
    return err == KErrRule;
    }

LOCAL_C TInt64 BadMoney1() { return Rules::ParseMoneyL(_L("1.234"), _L("x")); }
LOCAL_C TInt64 BadMoney2() { return Rules::ParsePositiveL(_L("0.00"), _L("x")); }
LOCAL_C TInt64 BadDed() { return Rules::DeductibleCreditL(100, 100); }
LOCAL_C TInt64 BadCons() { return Rules::ConstructionFactorL(_L("straw")); }
LOCAL_C TInt64 BadFuture() { Rules::PastOrTodayL(_L("2999-01-01"), _L("d")); return 0; }

LOCAL_C void RunL()
    {
    Check(_L("money parse"), Rules::ParseMoneyL(_L("1,234.5"), _L("x")) == 123450);
    Check(_L("money no fraction"), Rules::ParseMoneyL(_L("10"), _L("x")) == 1000);
    Check(_L("money three decimals"), Leaves(BadMoney1));
    Check(_L("money zero positive"), Leaves(BadMoney2));
    TBuf8<24> dec;
    Rules::FormatDecimal(5, dec);
    Check(_L("decimal 0.05"), dec == _L8("0.05"));
    TBuf<24> disp;
    Rules::FormatDisplay(123456789, disp);
    Check(_L("display"), disp == _L("1,234,567.89"));
    Check(_L("leap day"), Rules::DateKey(_L("2024-02-29")) == 20240229);
    Check(_L("non-leap day"), Rules::DateKey(_L("2023-02-29")) == -1);
    Check(_L("date format"), Rules::DateKey(_L("2023/02/10")) == -1);
    Check(_L("future date"), Leaves(BadFuture));
    Check(_L("deductible >= sum"), Leaves(BadDed));
    Check(_L("unknown construction"), Leaves(BadCons));
    TEstimate e;
    Rules::EstimateL(25000000, 250000, _L("BRICK"), 1995, 2010, EFalse, KDefaultReferralThreshold, e);
    Check(_L("estimate basic"), e.iPremium == 83125);
    Rules::EstimateL(25000000, 250000, _L("BRICK"), 1995, 2010, ETrue, KDefaultReferralThreshold, e);
    Check(_L("estimate flood"), e.iPremium == 103906);
    Rules::EstimateL(50000000, 0, _L("STEEL"), 2005, 2010, EFalse, KDefaultReferralThreshold, e);
    Check(_L("referral"), e.iReferral);
    Check(_L("claim open->settled"), Rules::CanMove(_L("OPEN"), _L("SETTLED")));
    Check(_L("claim closed terminal"), !Rules::CanMove(_L("CLOSED"), _L("OPEN")));
    Check(_L("denied not payable"), !Rules::IsPayable(_L("DENIED")));
    Check(_L("bind only quote"), Rules::CanBind(_L("QUOTE")) && !Rules::CanBind(_L("ACTIVE")));

    TJson j(_L8("{\"ok\":true,\"data\":{\"n\":42,\"s\":\"hi\",\"a\":[1,2,3],\"neg\":-7}}"));
    TJson d = j.Member(_L8("data"));
    Check(_L("json ok"), j.Member(_L8("ok")).Bool());
    Check(_L("json int"), d.Member(_L8("n")).Int() == 42);
    Check(_L("json negative"), d.Member(_L8("neg")).Int() == -7);
    Check(_L("json array count"), d.Member(_L8("a")).Count() == 3);
    Check(_L("json array item"), d.Member(_L8("a")).At(2).Int() == 3);
    Check(_L("json missing"), d.Member(_L8("zzz")).IsNull());
    TBuf<8> s;
    d.Member(_L8("s")).StrL(s);
    Check(_L("json string"), s == _L("hi"));

    CJsonWriter* w = CJsonWriter::NewLC();
    w->AddStrL(_L8("a"), _L("x\"y"));
    w->AddNumL(_L8("n"), 3);
    w->AddBoolL(_L8("b"), ETrue);
    w->AddNullL(_L8("z"));
    Check(_L("json writer"), w->Body() == _L8("{\"a\":\"x\\\"y\",\"n\":3,\"b\":true,\"z\":null}"));
    CleanupStack::PopAndDestroy(w);

    test.Printf(_L("%d checks, %d failures\n"), gChecks, gFailures);
    }

GLDEF_C TInt E32Main()
    {
    __UHEAP_MARK;
    CTrapCleanup* cleanup = CTrapCleanup::New();
    test.Title();
    test.Start(_L("Rules and JSON"));
    TRAPD(err, RunL());
    test(err == KErrNone);
    test(gFailures == 0);
    test.End();
    test.Close();
    delete cleanup;
    __UHEAP_MARKEND;
    return KErrNone;
    }
