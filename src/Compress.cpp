#include "pbg/Lzss.hpp"
#include <stdlib.h>

namespace th095
{

enum { COMPRESS_END_OF_INPUT = -1 };

/**
 * \brief Advance the write head forward by one bit.
 */
#define ENCODE_ADVANCE_WRITE_HEAD                                                                                      \
    outputBitfield >>= 1;                                                                                                  \
    if (outputBitfield == 0)                                                                                               \
    {                                                                                                                  \
        *writeCursor++ = currentByte;                                                                                        \
        checksum += currentByte;                                                                                           \
        currentByte = 0;                                                                                                   \
        outputBitfield = LZSS_FIRST_BIT_MASK;                                                                              \
    }

/**
 * \brief Pack and write a single bit to the output buffer.
 * \param bit Bit value to write (1 or 0)
 */
#define ENCODE_PACK_BIT(bit)                                                                                           \
    if (bit)                                                                                                           \
    {                                                                                                                  \
        currentByte |= outputBitfield;                                                                                         \
    }                                                                                                                  \
    ENCODE_ADVANCE_WRITE_HEAD;

/**
 * \brief Pack and write a sequence of bits to the output buffer.
 * \param bitCount Number of bits to write
 * \param writeOneIf A conditional expression evaluated for each bit that will evaluate to true if that bit should be 1
 */
#define ENCODE_PACK_BITS(bitCount, writeOneIf)                                                                         \
    bitfieldMask = 0x1 << (bitCount - 1);                                                                              \
    while (bitfieldMask != 0)                                                                                          \
    {                                                                                                                  \
        if (writeOneIf)                                                                                                \
            currentByte |= outputBitfield;                                                                                     \
        ENCODE_ADVANCE_WRITE_HEAD;                                                                                     \
        bitfieldMask >>= 1;                                                                                            \
    }

// FUNCTION: TH095 0x00455E10; TH08 Lzss::Encode is the semantic oracle.
// TH08 records the local order below through a patched var_order. With stock
// VC7.1 the names, declaration order and the nested bitfieldMask produce it.
#pragma var_order(currentByte, compressed, writeCursor, copyOffset, i, bytesToCopy, outputBitfield, inCursor, matchSize,       \
                  checksum, longestLength, nextByte, head, bitfieldMask)
u8 *__fastcall CompressData(u8 *in, i32 inSize, i32 *outSize)
{
    u8 *inCursor;
    u8 outputBitfield;
    u32 currentByte;
    // NOTE: For some reason, this value is discarded after encoding is complete instead of being returned
    u32 checksum;
    i32 copyOffset;
    i32 matchSize;
    u8 *writeCursor;
    u32 head;
    i32 i;
    i32 nextByte;
    u8 *compressed;
    i32 bytesToCopy;
    i32 longestLength;

    outputBitfield = LZSS_FIRST_BIT_MASK;
    currentByte = 0;
    checksum = 0;

    compressed = (u8 *)malloc(inSize * 2);
    if (compressed == NULL)
    {
        return NULL;
    }

    inCursor = in;
    writeCursor = compressed;
    *outSize = 0;
    Lzss::InitEncoderState();
    head = 1;

    for (i = 0; i < LZSS_LOOKAHEAD_MAX; i++)
    {
        // If past the end of the input data
        if (inCursor - in >= inSize)
        {
            // Signal value to mark end of input data
            nextByte = COMPRESS_END_OF_INPUT;
        }
        else
        {
            nextByte = *inCursor++;
        }

        // If past the end of the input data
        if (nextByte == COMPRESS_END_OF_INPUT)
        {
            break;
        }

        g_LzssDictionary[head + i] = nextByte;
    }

    longestLength = i;
    Lzss::InitTree(head);

    matchSize = 0;
    copyOffset = 0;

    // bitfieldMask is live only for the token-writing phase.  Keeping that
    // authored lifetime in one nested block places it after outer head at
    // EBP-0x38 without manufacturing storage.
    {
        u32 bitfieldMask;

        while (longestLength > 0)
    {
        // Ensure match length does not go past the end of the input data
        if (matchSize > longestLength)
        {
            matchSize = longestLength;
        }

        // If current match length does not at least break even, encode byte literal
        if (matchSize <= LZSS_BREAKEVEN - 1)
        {
            bytesToCopy = 1;

            ENCODE_PACK_BIT(1);
            ENCODE_PACK_BITS(8, (bitfieldMask & g_LzssDictionary[head]) != 0);
        }
        // Otherwise, encode length/offset pair
        else
        {
            ENCODE_PACK_BIT(0);
            ENCODE_PACK_BITS(LZSS_OFFSET_BITS, (bitfieldMask & copyOffset) != 0);
            ENCODE_PACK_BITS(LZSS_LENGTH_BITS, (bitfieldMask & (matchSize - LZSS_BREAKEVEN)) != 0);

            bytesToCopy = matchSize;
        }

        // Copy data to dictionary
        for (i = 0; i < bytesToCopy; i++)
        {
            Lzss::DeleteString(LZSS_DICTPOS_MOD(head, LZSS_LOOKAHEAD_MAX));

            // If past the end of the input data
            if (inCursor - in >= inSize)
            {
                // Signal value to mark end of input data
                nextByte = COMPRESS_END_OF_INPUT;
            }
            else
            {
                nextByte = *inCursor++;
            }

            // If past the end of the input data, decrement maximum match length
            if (nextByte == COMPRESS_END_OF_INPUT)
            {
                longestLength--;
            }
            // Else, copy previous byte in input data to the dictionary
            else
            {
                g_LzssDictionary[LZSS_DICTPOS_MOD(head, LZSS_LOOKAHEAD_MAX)] = nextByte;
            }

            head = LZSS_DICTPOS_MOD(head, 1);

            // If input data not fully encoded
            if (longestLength != 0)
            {
                matchSize = Lzss::AddString(head, &copyOffset);
            }
        }
    }

        ENCODE_PACK_BIT(0);
        ENCODE_PACK_BITS(LZSS_OFFSET_BITS, false);
    }

    *outSize = writeCursor - compressed;
    return compressed;

#undef ENCODE_ADVANCE_WRITE_HEAD
#undef ENCODE_PACK_BIT
#undef ENCODE_PACK_BITS
}


} // namespace th095

