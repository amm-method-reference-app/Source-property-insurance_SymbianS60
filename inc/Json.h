// PINS S60 - hand-written JSON writer and reader over 8-bit descriptors (no JSON library existed for S60 3rd Edition). NOT compiled.
#ifndef PINS_JSON_H
#define PINS_JSON_H

#include <e32base.h>
#include <e32std.h>

/** Builds one flat JSON object body. Arg names are the literal wire names; see docs/CLIENT_SPEC.md. */
class CJsonWriter : public CBase
    {
public:
    static CJsonWriter* NewLC();
    ~CJsonWriter();
    void AddStrL(const TDesC8& aName, const TDesC& aValue);        // UTF-16 text -> escaped UTF-8 string
    void AddNullL(const TDesC8& aName);
    void AddNumL(const TDesC8& aName, TInt64 aValue);
    void AddBoolL(const TDesC8& aName, TBool aValue);
    void AddRawStrL(const TDesC8& aName, const TDesC8& aAsciiValue);  // already ASCII-safe, e.g. a decimal amount
    TPtrC8 Body();                                                  // closes the object on first call
private:
    void ConstructL();
    void NameL(const TDesC8& aName);
    void AppendL(const TDesC8& aText);
    HBufC8* iBuf;
    TBool iClosed;
    };

/** Read-only cursor over a parsed JSON text. Navigates by key and index without building a tree. */
class TJson
    {
public:
    TJson(const TDesC8& aText);                // the text must outlive this object
    TBool IsNull() const;
    TJson Member(const TDesC8& aKey) const;    // empty (null) value when absent
    TJson At(TInt aIndex) const;
    TInt Count() const;
    TInt64 Int(TInt64 aDefault = 0) const;
    TBool Bool() const;
    void StrL(TDes& aOut) const;               // UTF-8 string value decoded into aOut (truncated to its capacity)
    TPtrC8 Raw() const { return iText; }
private:
    TInt SkipValue(TInt aPos) const;
    TInt SkipSpace(TInt aPos) const;
    TPtrC8 iText;
    };

#endif
