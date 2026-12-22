#include "Decompress.hpp"
#include "pbg/Lzss.hpp"

#include <stdlib.h>

namespace th095
{

u8 g_LzssDictionary[LZSS_DICTSIZE];

// TH08's source records a patched var_order for this decoder. TH095 retains
// that live-local order, including the otherwise discarded input checksum.
// Stock VC7.1 reproduces it by using identifier buckets already proven by
// canonical units elsewhere in the target. All aliases below back real locals;
// there is no padding or inert storage.

#define DECODE_ADVANCE_READ_HEAD                                                                                       \
    inBitMask >>= 1;                                                                                                   \
    if (inBitMask == 0)                                                                                                \
    {                                                                                                                  \
        inBitMask = 0x80;                                                                                              \
    }

#define DECODE_WRITE_BYTE(data)                                                                                        \
    *outPosition++ = (u8)(data);                                                                                         \
    g_LzssDictionary[dictPosition] = (u8)(data);                                                                        \
    dictPosition = LZSS_DICTPOS_MOD(dictPosition, 1);

#define DECODE_HANDLE_FETCH                                                                                            \
    if (inBitMask == 0x80)                                                                                             \
    {                                                                                                                  \
        currentByte = *inCursor;                                                                                          \
        if (inCursor - in >= size)                                                                                     \
        {                                                                                                              \
            currentByte = 0;                                                                                              \
        }                                                                                                              \
        else                                                                                                           \
        {                                                                                                              \
            inCursor++;                                                                                                \
        }                                                                                                              \
        checksum += currentByte;                                                                                          \
    }

#define DECODE_UNPACK_BIT                                                                                              \
    DECODE_HANDLE_FETCH;                                                                                               \
    bits = currentByte & inBitMask;                                                                                     \
    DECODE_ADVANCE_READ_HEAD;

#define DECODE_UNPACK_BITS(bitCount)                                                                                   \
    outputBitMask = 0x1 << ((bitCount) - 1);                                                                              \
    bits = 0;                                                                                                        \
    while (outputBitMask != 0)                                                                                            \
    {                                                                                                                  \
        DECODE_HANDLE_FETCH;                                                                                           \
        if ((currentByte & inBitMask) != 0)                                                                               \
            bits |= outputBitMask;                                                                                      \
        outputBitMask >>= 1;                                                                                              \
        DECODE_ADVANCE_READ_HEAD;                                                                                      \
    }

// FUNCTION: TH095 0x00456220; TH08 Lzss::Decode is the source-shape oracle.
u8 *__fastcall DecompressData(u8 *in, i32 inSize, u8 *out, size_t outSize)
{
    // Declaration order matters inside one VC7.1 name bucket.
    u8 inBitMask;
    u8 *outPosition;
    u32 currentByte;
    i32 currentMatchLength;
    u8 *inCursor;
    u32 dictPosition;
    u32 outputBitMask;
    u32 dictValue;
    u32 checksum;
    i32 size;
    u32 bits;
    i32 copyOffset;
    i32 i;

    inBitMask = 0x80;
    currentByte = 0;
    checksum = 0;
    size = inSize;

    if (out == NULL)
    {
        out = (u8 *)malloc(outSize);
        if (out == NULL)
            return NULL;
    }

    inCursor = in;
    outPosition = out;
    dictPosition = 1;

    for (;;)
    {
        DECODE_UNPACK_BIT;
        if (bits != 0)
        {
            DECODE_UNPACK_BITS(8);
            DECODE_WRITE_BYTE(bits);
        }
        else
        {
            DECODE_UNPACK_BITS(LZSS_OFFSET_BITS);
            copyOffset = bits;
            if (copyOffset == 0)
                break;

            DECODE_UNPACK_BITS(LZSS_LENGTH_BITS);
            currentMatchLength = bits + (LZSS_BREAKEVEN - 1);
            for (i = 0; i <= currentMatchLength; i++)
            {
                dictValue = g_LzssDictionary[LZSS_DICTPOS_MOD(copyOffset, i)];
                DECODE_WRITE_BYTE(dictValue);
            }
        }
    }

    // The original consumes the remainder of the current input byte through
    // the same fetch/checksum path rather than merely shifting the bit mask.
    while (inBitMask != 0x80)
    {
        DECODE_UNPACK_BIT;
    }
    return out;
}

#undef DECODE_ADVANCE_READ_HEAD
#undef DECODE_WRITE_BYTE
#undef DECODE_HANDLE_FETCH
#undef DECODE_UNPACK_BIT
#undef DECODE_UNPACK_BITS

} // namespace th095
