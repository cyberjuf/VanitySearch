/*
 * This file is part of the VanitySearch distribution (https://github.com/JeanLucPons/VanitySearch).
 * Copyright (c) 2019 Jean Luc PONS.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, version 3.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
*/

// ---------------------------------------------------------------------------------
// Base58
// ---------------------------------------------------------------------------------

__device__ __constant__ const char pszBech32[33] = "qpzry9x8gf2tvdw0s3jn54khce6mua7l";

__device__ __forceinline__ uint32_t _Bech32PolymodStep(uint32_t pre) {
  uint8_t b = pre >> 25;
  return ((pre & 0x1FFFFFFu) << 5) ^
         (-((b >> 0) & 1u) & 0x3b6a57b2u) ^
         (-((b >> 1) & 1u) & 0x26508e6du) ^
         (-((b >> 2) & 1u) & 0x1ea119fau) ^
         (-((b >> 3) & 1u) & 0x3d4233ddu) ^
         (-((b >> 4) & 1u) & 0x2a1462b3u);
}

__device__ __constant__ char *pszBase58 = (char *)"123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz";

__device__ __constant__ int8_t b58digits_map[] = {
  -1,-1,-1,-1,-1,-1,-1,-1, -1,-1,-1,-1,-1,-1,-1,-1,
  -1,-1,-1,-1,-1,-1,-1,-1, -1,-1,-1,-1,-1,-1,-1,-1,
  -1,-1,-1,-1,-1,-1,-1,-1, -1,-1,-1,-1,-1,-1,-1,-1,
  -1, 0, 1, 2, 3, 4, 5, 6,  7, 8,-1,-1,-1,-1,-1,-1,
  -1, 9,10,11,12,13,14,15, 16,-1,17,18,19,20,21,-1,
  22,23,24,25,26,27,28,29, 30,31,32,-1,-1,-1,-1,-1,
  -1,33,34,35,36,37,38,39, 40,41,42,43,-1,44,45,46,
  47,48,49,50,51,52,53,54, 55,56,57,-1,-1,-1,-1,-1,
};

__device__ __noinline__ void _GetAddress(int type,uint32_t *hash,char *b58Add) {

  if (type == BECH32) {
    const uint8_t *bytes = (const uint8_t *)hash;
    uint8_t d[32];
    #pragma unroll
    for (int c = 0; c < 4; c++) {
      const uint8_t *b = bytes + c * 5;
      uint8_t *g = d + c * 8;
      g[0] = (b[0] >> 3) & 31;
      g[1] = ((b[0] & 7) << 2) | (b[1] >> 6);
      g[2] = (b[1] >> 1) & 31;
      g[3] = ((b[1] & 1) << 4) | (b[2] >> 4);
      g[4] = ((b[2] & 15) << 1) | (b[3] >> 7);
      g[5] = (b[3] >> 2) & 31;
      g[6] = ((b[3] & 3) << 3) | (b[4] >> 5);
      g[7] = b[4] & 31;
    }
    uint32_t chk = 1;
    const uint8_t hrpVer[6] = {3, 3, 0, 2, 3, 0};
    #pragma unroll
    for (int i = 0; i < 6; i++) chk = _Bech32PolymodStep(chk) ^ hrpVer[i];
    #pragma unroll
    for (int i = 0; i < 32; i++) chk = _Bech32PolymodStep(chk) ^ d[i];
    #pragma unroll
    for (int i = 0; i < 6; i++) chk = _Bech32PolymodStep(chk);
    chk ^= 1u;
    b58Add[0] = 'b'; b58Add[1] = 'c'; b58Add[2] = '1'; b58Add[3] = 'q';
    #pragma unroll
    for (int i = 0; i < 32; i++) b58Add[4 + i] = pszBech32[d[i]];
    #pragma unroll
    for (int i = 0; i < 6; i++) b58Add[36 + i] = pszBech32[(chk >> (5 * (5 - i))) & 31];
    b58Add[42] = '\0';
    return;
  }

  uint32_t addBytes[16];
  uint32_t s[16];
  unsigned char A[25];
  unsigned char *addPtr = A;
  int retPos = 0;
  unsigned char digits[128];

  switch (type) {

  case P2PKH:
    A[0] = 0x00;
    break;

  case P2SH:
    A[0] = 0x05;
    break;

  }
  memcpy(A + 1, (char *)hash, 20);

  // Compute checksum

  addBytes[0] = __byte_perm(hash[0], (uint32_t)A[0], 0x4012);
  addBytes[1] = __byte_perm(hash[0], hash[1], 0x3456);
  addBytes[2] = __byte_perm(hash[1], hash[2], 0x3456);
  addBytes[3] = __byte_perm(hash[2], hash[3], 0x3456);
  addBytes[4] = __byte_perm(hash[3], hash[4], 0x3456);
  addBytes[5] = __byte_perm(hash[4], 0x80, 0x3456);
  addBytes[6] = 0;
  addBytes[7] = 0;
  addBytes[8] = 0;
  addBytes[9] = 0;
  addBytes[10] = 0;
  addBytes[11] = 0;
  addBytes[12] = 0;
  addBytes[13] = 0;
  addBytes[14] = 0;
  addBytes[15] = 0xA8;

  SHA256Initialize(s);
  SHA256Transform(s, addBytes);

#pragma unroll 8
  for (int i = 0; i < 8; i++)
    addBytes[i] = s[i];

  addBytes[8] = 0x80000000;
  addBytes[9] = 0;
  addBytes[10] = 0;
  addBytes[11] = 0;
  addBytes[12] = 0;
  addBytes[13] = 0;
  addBytes[14] = 0;
  addBytes[15] = 0x100;

  SHA256Initialize(s);
  SHA256Transform(s, addBytes);

  A[21] = ((uint8_t *)s)[3];
  A[22] = ((uint8_t *)s)[2];
  A[23] = ((uint8_t *)s)[1];
  A[24] = ((uint8_t *)s)[0];

  // Base58

  // Skip leading zeroes
  while(addPtr[0] == 0) {
    b58Add[retPos++] = '1';
    addPtr++;
  }
  int length = 25-retPos;

  int digitslen = 1;
  digits[0] = 0;
  for (int i = 0; i < length; i++) {
    uint32_t carry = addPtr[i];
    for (int j = 0; j < digitslen; j++) {
      carry += (uint32_t)(digits[j]) << 8;
      digits[j] = (unsigned char)(carry % 58);
      carry /= 58;
    }
    while (carry > 0) {
      digits[digitslen++] = (unsigned char)(carry % 58);
      carry /= 58;
    }
  }

  // reverse
  for (int i = 0; i < digitslen; i++)
    b58Add[retPos++] = (pszBase58[digits[digitslen - 1 - i]]);

  b58Add[retPos] = 0;

}
