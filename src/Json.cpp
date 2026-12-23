// PINS S60 - JSON writer and cursor reader. NOT compiled.
#include "Json.h"
#include <utf.h>

// ---------------------------------------------------------------- writer
CJsonWriter* CJsonWriter::NewLC()
    {
    CJsonWriter* self = new (ELeave) CJsonWriter;
    CleanupStack::PushL(self);
    self->ConstructL();
    return self;
    }

void CJsonWriter::ConstructL()
    {
    iBuf = HBufC8::NewL(64);
    AppendL(_L8("{"));
    }

CJsonWriter::~CJsonWriter()
    {
    delete iBuf;
    }

void CJsonWriter::AppendL(const TDesC8& aText)
    {
    if (iBuf->Length() + aText.Length() > iBuf->Des().MaxLength())
        {
        iBuf = iBuf->ReAllocL((iBuf->Length() + aText.Length()) * 2);
        }
    iBuf->Des().Append(aText);
    }

void CJsonWriter::NameL(const TDesC8& aName)
    {
    if (iBuf->Length() > 1)
        {
        AppendL(_L8(","));
        }
    AppendL(_L8("\""));
    AppendL(aName);
    AppendL(_L8("\":"));
    }

void CJsonWriter::AddStrL(const TDesC8& aName, const TDesC& aValue)
    {
    NameL(aName);
    HBufC8* utf8 = CnvUtfConverter::ConvertFromUnicodeToUtf8L(aValue);   // UNVERIFIED signature (returns HBufC8*)
    CleanupStack::PushL(utf8);
    AppendL(_L8("\""));
    for (TInt i = 0; i < utf8->Length(); i++)
        {
        TUint8 c = (*utf8)[i];
        if (c == '"' || c == '\\')
            {
            AppendL(_L8("\\"));
            TBuf8<1> one;
            one.Append(c);
            AppendL(one);
            }
        else if (c < 32)
            {
            AppendL(_L8(" "));
            }
        else
            {
            TBuf8<1> one;
            one.Append(c);
            AppendL(one);
            }
        }
    AppendL(_L8("\""));
    CleanupStack::PopAndDestroy(utf8);
    }

void CJsonWriter::AddRawStrL(const TDesC8& aName, const TDesC8& aAsciiValue)
    {
    NameL(aName);
    AppendL(_L8("\""));
    AppendL(aAsciiValue);
    AppendL(_L8("\""));
    }

void CJsonWriter::AddNullL(const TDesC8& aName)
    {
    NameL(aName);
    AppendL(_L8("null"));
    }

void CJsonWriter::AddNumL(const TDesC8& aName, TInt64 aValue)
    {
    NameL(aName);
    TBuf8<24> n;
    n.AppendNum(aValue);
    AppendL(n);
    }

void CJsonWriter::AddBoolL(const TDesC8& aName, TBool aValue)
    {
    NameL(aName);
    AppendL(aValue ? _L8("true") : _L8("false"));
    }

TPtrC8 CJsonWriter::Body()
    {
    if (!iClosed)
        {
        iClosed = ETrue;
        TRAPD(err, AppendL(_L8("}")));      // capacity was grown already; a failure here would leave the body unterminated
        if (err != KErrNone)
            {
            iBuf->Des().SetLength(0);
            }
        }
    return iBuf->Des();
    }

// ---------------------------------------------------------------- reader
TJson::TJson(const TDesC8& aText) : iText(aText)
    {
    }

TInt TJson::SkipSpace(TInt aPos) const
    {
    while (aPos < iText.Length() && iText[aPos] <= ' ')
        {
        aPos++;
        }
    return aPos;
    }

TInt TJson::SkipValue(TInt aPos) const
    {
    aPos = SkipSpace(aPos);
    if (aPos >= iText.Length())
        {
        return aPos;
        }
    TUint8 c = iText[aPos];
    if (c == '"')
        {
        aPos++;
        while (aPos < iText.Length() && iText[aPos] != '"')
            {
            aPos += (iText[aPos] == '\\') ? 2 : 1;
            }
        return aPos + 1;
        }
    if (c == '{' || c == '[')
        {
        TInt depth = 0;
        while (aPos < iText.Length())
            {
            TUint8 d = iText[aPos];
            if (d == '"')
                {
                aPos = SkipValue(aPos);
                continue;
                }
            if (d == '{' || d == '[') depth++;
            if (d == '}' || d == ']') depth--;
            aPos++;
            if (depth == 0)
                {
                break;
                }
            }
        return aPos;
        }
    while (aPos < iText.Length() && iText[aPos] != ',' && iText[aPos] != '}' && iText[aPos] != ']')
        {
        aPos++;
        }
    return aPos;
    }

TBool TJson::IsNull() const
    {
    TInt p = SkipSpace(0);
    return iText.Length() == 0 || iText.Mid(p).Left(4) == _L8("null");
    }

TJson TJson::Member(const TDesC8& aKey) const
    {
    TInt p = SkipSpace(0);
    if (p >= iText.Length() || iText[p] != '{')
        {
        return TJson(KNullDesC8);
        }
    p++;
    while (p < iText.Length())
        {
        p = SkipSpace(p);
        if (iText[p] == '}')
            {
            break;
            }
        TInt keyStart = p + 1;
        TInt keyEnd = SkipValue(p) - 1;
        TPtrC8 key = iText.Mid(keyStart, keyEnd - keyStart);
        p = SkipSpace(keyEnd + 1);
        p = SkipSpace(p + 1);                       // past the colon
        TInt valEnd = SkipValue(p);
        if (key == aKey)
            {
            return TJson(iText.Mid(p, valEnd - p));
            }
        p = SkipSpace(valEnd);
        if (p < iText.Length() && iText[p] == ',')
            {
            p++;
            }
        }
    return TJson(KNullDesC8);
    }

TInt TJson::Count() const
    {
    TInt p = SkipSpace(0);
    if (p >= iText.Length() || iText[p] != '[')
        {
        return 0;
        }
    p = SkipSpace(p + 1);
    if (iText[p] == ']')
        {
        return 0;
        }
    TInt n = 0;
    while (p < iText.Length() && iText[p] != ']')
        {
        p = SkipSpace(SkipValue(p));
        n++;
        if (p < iText.Length() && iText[p] == ',')
            {
            p++;
            }
        }
    return n;
    }

TJson TJson::At(TInt aIndex) const
    {
    TInt p = SkipSpace(0);
    if (p >= iText.Length() || iText[p] != '[')
        {
        return TJson(KNullDesC8);
        }
    p = SkipSpace(p + 1);
    for (TInt i = 0; p < iText.Length() && iText[p] != ']'; i++)
        {
        TInt e = SkipValue(p);
        if (i == aIndex)
            {
            return TJson(iText.Mid(p, e - p));
            }
        p = SkipSpace(e);
        if (p < iText.Length() && iText[p] == ',')
            {
            p = SkipSpace(p + 1);
            }
        }
    return TJson(KNullDesC8);
    }

TInt64 TJson::Int(TInt64 aDefault) const
    {
    TInt p = SkipSpace(0);
    TBool neg = EFalse;
    if (p < iText.Length() && iText[p] == '-')
        {
        neg = ETrue;
        p++;
        }
    if (p >= iText.Length() || iText[p] < '0' || iText[p] > '9')
        {
        return aDefault;
        }
    TInt64 v = 0;
    while (p < iText.Length() && iText[p] >= '0' && iText[p] <= '9')
        {
        v = v * 10 + (iText[p] - '0');
        p++;
        }
    return neg ? -v : v;
    }

TBool TJson::Bool() const
    {
    return iText.Mid(SkipSpace(0)).Left(4) == _L8("true");
    }

void TJson::StrL(TDes& aOut) const
    {
    aOut.Zero();
    TInt p = SkipSpace(0);
    if (p >= iText.Length() || iText[p] != '"')
        {
        return;
        }
    TBuf8<512> raw;
    for (p++; p < iText.Length() && iText[p] != '"' && raw.Length() < raw.MaxLength(); p++)
        {
        if (iText[p] == '\\' && p + 1 < iText.Length())
            {
            p++;
            TUint8 e = iText[p];
            raw.Append(e == 'n' ? ' ' : e);
            }
        else
            {
            raw.Append(iText[p]);
            }
        }
    HBufC* wide = CnvUtfConverter::ConvertToUnicodeFromUtf8L(raw);      // UNVERIFIED: returns HBufC16*
    CleanupStack::PushL(wide);
    aOut.Copy(wide->Left(aOut.MaxLength()));
    CleanupStack::PopAndDestroy(wide);
    }
