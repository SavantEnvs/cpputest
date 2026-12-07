// SimpleString public API: split, replace, subString(FromTill), count, contains(NoCase), printable,
// copyToBuffer, padStringsToSameLength, AtoI/AtoU, StrStr, StringFrom* helpers. An op byte picks
// the operation; operands come from the input.
#include "CppUTest/TestHarness.h"
#include "CppUTest/SimpleString.h"
#include <fuzzer/FuzzedDataProvider.h>
#include <stdint.h>
#include <stdlib.h>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* d, size_t n)
{
    FuzzedDataProvider fdp(d, n);
    std::string s1 = fdp.ConsumeRandomLengthString(512);
    std::string s2 = fdp.ConsumeRandomLengthString(64);
    std::string s3 = fdp.ConsumeRandomLengthString(64);
    SimpleString a(s1.c_str()), b(s2.c_str());
    for (int i = 0; i < 16 && fdp.remaining_bytes() > 0; i++) {
        switch (fdp.ConsumeIntegralInRange<int>(0, 19)) {
        case 0: { SimpleStringCollection col; if (!s2.empty()) a.split(b, col); for (size_t k = 0; k < col.size(); k++) (void)col[k].size(); break; }
        case 1: if (!s2.empty()) a.replace(s2.c_str(), s3.c_str()); break;
        case 2: a.replace(fdp.ConsumeIntegral<char>(), fdp.ConsumeIntegral<char>()); break;
        case 3: (void)a.subString(fdp.ConsumeIntegralInRange<size_t>(0, 1024), fdp.ConsumeIntegralInRange<size_t>(0, 1024)).size(); break;
        case 4: (void)a.subStringFromTill(fdp.ConsumeIntegral<char>(), fdp.ConsumeIntegral<char>()).size(); break;
        case 5: if (!s2.empty()) (void)a.count(b); break;
        case 6: (void)a.contains(b); (void)a.containsNoCase(b); (void)a.startsWith(b); (void)a.endsWith(b); break;
        case 7: (void)a.printable().size(); break;
        case 8: {
            size_t sz = fdp.ConsumeIntegralInRange<size_t>(1, 600);
            char* buf = (char*)malloc(sz);
            a.copyToBuffer(buf, sz);
            free(buf); break;
        }
        case 9: { SimpleString x = a, y = b; SimpleString::padStringsToSameLength(x, y, fdp.ConsumeIntegral<char>()); break; }
        case 10: (void)SimpleString::AtoI(a.asCharString()); (void)SimpleString::AtoU(a.asCharString()); break;
        case 11: (void)SimpleString::StrStr(a.asCharString(), b.asCharString()); break;
        case 12: (void)StringFromBinary((const unsigned char*)s1.data(), s1.size()).size();
                 (void)StringFromBinaryWithSize((const unsigned char*)s1.data(), s1.size()).size();
                 (void)StringFromBinaryOrNull((const unsigned char*)s1.data(), s1.size()).size(); break;
        case 13: (void)StringFromMaskedBits(fdp.ConsumeIntegral<unsigned long>(), fdp.ConsumeIntegral<unsigned long>(), fdp.ConsumeIntegralInRange<size_t>(1, sizeof(unsigned long))).size(); break;
        case 14: (void)StringFromOrdinalNumber(fdp.ConsumeIntegral<unsigned>()).size(); break;
        case 15: (void)a.lowerCase().equalsNoCase(b); break;
        case 16: (void)a.findFrom(fdp.ConsumeIntegralInRange<size_t>(0, 1024), fdp.ConsumeIntegral<char>()); break;
        case 17: a += b; break;
        case 18: (void)SimpleString(s2.c_str(), fdp.ConsumeIntegralInRange<size_t>(0, 64)).size(); break;
        case 19: (void)StringFrom(s1.c_str()).size(); (void)PrintableStringFromOrNull(s1.c_str()).size(); (void)HexStringFrom(fdp.ConsumeIntegral<long>()).size(); break;
        }
    }
    return 0;
}
