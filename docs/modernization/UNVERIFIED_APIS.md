# Unverified APIs and facts (Symbian S60 edition)

No SDK or compiler was available; nothing was compiled. Everything below was written **from memory** and is marked UNVERIFIED in the source.

| Item | Where | What was assumed |
| --- | --- | --- |
| `CAknApplication`, `CAknDocument`, `CAknAppUi`, `EikStart::RunApplication`, `BaseConstructL(EAknEnableSkin)` | `PinsApp.*` | names and signatures |
| `CAknTextQueryDialog`, `CAknListQueryDialog`, `CAknInformationNote` | `PinsApp.cpp` | construction, `PrepareLC`/`RunLD` order |
| `RHTTPSession`, `RHTTPTransaction`, `RHTTPHeaders::SetFieldL/SetRawFieldL`, `MHTTPDataSupplier`, `THTTPEvent` | `ApiClient.cpp` | method set and event handling |
| `CnvUtfConverter::ConvertFromUnicodeToUtf8L`, `ConvertToUnicodeFromUtf8L` | `Json.cpp` | return types |
| Resource structs (`MENU_BAR`, `AVKON_LIST_QUERY`, `DLG_LINE`, `AVKON_DATA_QUERY`) | `PinsMobile.rss` | field names |
| Writable static `gLastMessage` in an EXE | `Rules.cpp` | allowed in S60 3rd Edition EXEs |
| UID `0xE0A1B2C3`, `S60ProductID` `0x101F7961`, `.mmp` library list, capability `NetworkServices` | `group/`, `sis/` | values |
