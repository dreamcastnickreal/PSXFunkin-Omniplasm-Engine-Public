/*
  lz4dec: minimal LZ4 raw-block (v1 frame format, block level) decompressor
  for PSXFunkin.
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.

  Purpose: inflate ZIM5 TIM payloads on the gameplay texture path. LZ4 is
  byte-oriented (literal runs plus offset matches), so a 20KB TIM decodes
  in a few milliseconds on the R3000 instead of the tens of milliseconds
  a bit-by-bit Huffman inflate costs; the animation wall-clock then has no
  stall to visibly skip over. Encoders (LZ4HC on PC) all decode through
  this same routine.

  Design notes (PSX constraints):
  - Byte-oriented only: literals and matches copy four bytes at a time when
    safe (matches need offset >= 4 to avoid intra-chunk overlap); small
    remainders copy byte-by-byte. No unaligned word loads (the R3000
    address-errors on unaligned accesses), no wildcopy, no data cache
    assumptions.
  - O(1) state: the output buffer doubles as the match dictionary, so no
    window allocation and no tables. All arithmetic is 32-bit.
  - One-shot API into a caller-provided buffer. Every input read and every
    output byte is bounds-checked, offsets must be nonzero and already
    decoded, and length-extension overflow is rejected. Any overrun or
    format violation returns -1 so the caller can ErrorLock cleanly.
  - Strict ending: the stream must consume exactly the input bytes and fill
    exactly the output buffer. A final literals-only sequence with no
    trailing offset is the only clean ending.
*/

#ifndef PSXF_GUARD_LZ4DEC_H
#define PSXF_GUARD_LZ4DEC_H

#include "psx.h"

/* Decode an LZ4 block src[0..src_len) into dst[0..dst_cap).
 * Returns the bytes written on success (always exactly dst_cap), or -1 on
 * any overrun, offset violation, or format violation. */
static int LZ4Dec_Decode(const u8 *src, u32 src_len, u8 *dst, u32 dst_cap)
{
	u32 ip = 0;
	u32 op = 0;

	if (src == NULL || dst == NULL)
		return -1;

	for (;;)
	{
		u32 token, litlen, matlen, offset, b;

		/* Token byte */
		if (ip >= src_len)
			return -1;
		token = src[ip++];

		/* Literal run */
		litlen = token >> 4;
		if (litlen == 15)
		{
			do
			{
				if (ip >= src_len)
					return -1;
				b = src[ip++];
				litlen += b;
				if (litlen < b)
					return -1; /* extension overflow */
			} while (b == 255);
		}
		if (ip + litlen > src_len || op + litlen > dst_cap)
			return -1;

		/* Copy literals (4-at-a-time when possible) */
		while (litlen >= 4)
		{
			dst[op]     = src[ip];
			dst[op + 1] = src[ip + 1];
			dst[op + 2] = src[ip + 2];
			dst[op + 3] = src[ip + 3];
			op += 4;
			ip += 4;
			litlen -= 4;
		}
		while (litlen-- > 0)
			dst[op++] = src[ip++];

		/* A block ends with literals only: output full and input spent */
		if (op == dst_cap)
			return (ip == src_len) ? (int)op : -1;

		/* Match offset (little-endian, nonzero, already decoded) */
		if (ip + 2 > src_len)
			return -1;
		offset = (u32)src[ip] | ((u32)src[ip + 1] << 8);
		ip += 2;
		if (offset == 0 || offset > op)
			return -1;

		/* Match length (4 implicit plus extension) */
		matlen = (token & 15) + 4;
		if ((token & 15) == 15)
		{
			do
			{
				if (ip >= src_len)
					return -1;
				b = src[ip++];
				matlen += b;
				if (matlen < b)
					return -1; /* extension overflow */
			} while (b == 255);
		}
		if (op + matlen > dst_cap)
			return -1;

		/* Match copy: 4-at-a-time when offset >= 4 (no intra-chunk
		 * overlap), byte-by-byte for tiny offsets. Correct for overlapping
		 * matches either way. */
		if (offset >= 4)
		{
			while (matlen >= 4)
			{
				dst[op]     = dst[op - offset];
				dst[op + 1] = dst[op - offset + 1];
				dst[op + 2] = dst[op - offset + 2];
				dst[op + 3] = dst[op - offset + 3];
				op += 4;
				matlen -= 4;
			}
		}
		while (matlen-- > 0)
		{
			dst[op] = dst[op - offset];
			op++;
		}

		/* A block may also end with a match that fills the output exactly.
		 * Accept it only when all input is consumed as well. */
		if (op == dst_cap)
			return (ip == src_len) ? (int)op : -1;
	}
}

#endif
