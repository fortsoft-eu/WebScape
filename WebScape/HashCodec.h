/**
 * Modifications for WebScape.
 * Copyright (c) 2026 Petr Červinka - FortSoft <cervinka@fortsoft.eu>
 * Copyright (c) 2026 cssxn
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 **
 * Last modified for version 1.0.0.0
 */

#ifndef USERCHOICELATESTHASH_CODEC_H
#define USERCHOICELATESTHASH_CODEC_H

#include <windows.h>
#include <wincrypt.h>
#include <sddl.h>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <string>
#include <vector>
#include <iostream>

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "crypt32.lib")

namespace UserChoiceLatestHash {
    typedef unsigned char U8;
    typedef unsigned short U16;
    typedef unsigned int U32;
    typedef unsigned __int64 U64;

    extern const U64 kRepeatSentinel;
    extern const U64 kRepeatTokenA;
    extern const U64 kRepeatTokenB;
    extern const U64 kRepeatTokenC;
    extern const U64 kRepeatTokenD;
    extern const U64 kRepeatTokenE;
    extern const U32 kSeenModulo;
    extern const U32 kSeenQwordCount;

    struct WorkingSeeds {
        U32 a[4];
        U32 b[4];
    };

    enum RunMode {
        kModeHash,
        kModeVerify,
        kModeDebug,
        kModeDerive
    };

    struct DebugData {
        std::vector<U16> packed_words;
        U32 md5_words[4];
        U32 pair_a[2];
        U32 pair_b[2];

        DebugData();
    };

    struct Tables {
        std::vector<U8> byte_class_table;
        std::vector<U8> token_region;
        std::vector<U8> fallback_token_code_table;
        std::vector<U8> token_bit_width_table;
        std::vector<U8> short_rewind_table;
        std::vector<U8> long_rewind_table;
    };

    struct EncoderState {
        std::vector<U64> entries;
        U64 seen[161];
        U64 count;
        U64 last;
        U32 repeat;
        U32 total_units;

        EncoderState();
    };

    struct AssocContext {
        std::wstring assoc;
        std::wstring base_key;
        std::wstring choice_name;
        std::wstring progid;
        std::wstring registry_hash;
        std::wstring machine_id_raw;
        std::wstring machine_id_trimmed;
        std::wstring sid;
        std::wstring timestamp_hex;
        std::wstring canonical_primary;
        std::wstring canonical_alternate;
        std::wstring computed_primary;
        std::wstring computed_alternate;
        int mod_class;
        bool alternate_used;
    };

    U32 ReadLe32(const U8* bytes);
    bool ParseHexBytes(const wchar_t* text, std::vector<U8>* out);
    bool ParseHexSeed128(const wchar_t* text, U32 out[4]);
    void LoadProvidedSeeds(WorkingSeeds* out);
    std::wstring ToLowerWide(const std::wstring& value);
    const Tables& GetTables();

    bool ComputeHash(const std::wstring& canonical_input, const WorkingSeeds& seeds, bool lowercase_output,
        std::wstring* out_hash, DebugData* debug_data);

    void ApplyLicenseNameShaMix(const U32 base_a[4], const U32 base_b[4], const std::wstring& license_name,
        WorkingSeeds* out);
}

#endif
