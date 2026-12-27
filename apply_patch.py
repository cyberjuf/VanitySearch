from pathlib import Path

def replace_once(path, old, new):
    p = Path(path)
    text = p.read_text()
    assert old in text, f"Pattern not found in {path}:\n{old[:120]}"
    p.write_text(text.replace(old, new, 1))
    print(f"Patched {path}")

# 1. GPU/GPUBase58.h
replace_once(
    "GPU/GPUBase58.h",
    '__device__ __constant__ char *pszBase58 = (char *)"123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz";',
    '''__device__ __constant__ const char pszBech32[33] = "qpzry9x8gf2tvdw0s3jn54khce6mua7l";

__device__ __forceinline__ uint32_t _Bech32PolymodStep(uint32_t pre) {
  uint8_t b = pre >> 25;
  return ((pre & 0x1FFFFFFu) << 5) ^
         (-((b >> 0) & 1u) & 0x3b6a57b2u) ^
         (-((b >> 1) & 1u) & 0x26508e6du) ^
         (-((b >> 2) & 1u) & 0x1ea119fau) ^
         (-((b >> 3) & 1u) & 0x3d4233ddu) ^
         (-((b >> 4) & 1u) & 0x2a1462b3u);
}

__device__ __constant__ char *pszBase58 = (char *)"123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz";'''
)

replace_once(
    "GPU/GPUBase58.h",
    "__device__ __noinline__ void _GetAddress(int type,uint32_t *hash,char *b58Add) {",
    '''__device__ __noinline__ void _GetAddress(int type,uint32_t *hash,char *b58Add) {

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
    b58Add[42] = '\\0';
    return;
  }'''
)

# 2. GPU/GPUCompute.h
replace_once(
    "GPU/GPUCompute.h",
    "#define CHECK_POINT(_h,incr,endo,mode)  CheckPoint(_h,incr,endo,mode,prefix,lookup32,maxFound,out,P2PKH)",
    "#define CHECK_POINT(_h,incr,endo,mode,type)  CheckPoint(_h,incr,endo,mode,prefix,lookup32,maxFound,out,type)"
)
replace_once(
    "GPU/GPUCompute.h",
    "uint32_t *lookup32, uint32_t maxFound, uint32_t *out) {",
    "uint32_t *lookup32, uint32_t maxFound, uint32_t *out, int type = P2PKH) {"
)
for fn_call in [
    "CHECK_POINT(h, incr, 0, true)",
    "CHECK_POINT(h, incr, 1, true)",
    "CHECK_POINT(h, incr, 2, true)",
    "CHECK_POINT(h, -incr, 0, true)",
    "CHECK_POINT(h, -incr, 1, true)",
    "CHECK_POINT(h, -incr, 2, true)",
    "CHECK_POINT(h, incr, 0, false)",
    "CHECK_POINT(h, incr, 1, false)",
    "CHECK_POINT(h, incr, 2, false)",
    "CHECK_POINT(h, -incr, 0, false)",
    "CHECK_POINT(h, -incr, 1, false)",
    "CHECK_POINT(h, -incr, 2, false)",
]:
    replace_once("GPU/GPUCompute.h", fn_call + ";", fn_call.replace(")", ", type);"))

replace_once(
    "GPU/GPUCompute.h",
    "uint32_t *lookup32, uint32_t maxFound, uint32_t *out) {",
    "uint32_t *lookup32, uint32_t maxFound, uint32_t *out, int type = P2PKH) {"
)
replace_once(
    "GPU/GPUCompute.h",
    """  case SEARCH_COMPRESSED:
    CheckHashComp(prefix, px, (uint8_t)(py[0] & 1), incr, lookup32, maxFound, out);
    break;
  case SEARCH_UNCOMPRESSED:
    CheckHashUncomp(prefix, px, py, incr, lookup32, maxFound, out);
    break;
  case SEARCH_BOTH:
    CheckHashComp(prefix, px, (uint8_t)(py[0] & 1), incr, lookup32, maxFound, out);
    CheckHashUncomp(prefix, px, py, incr, lookup32, maxFound, out);
    break;""",
    """  case SEARCH_COMPRESSED:
    CheckHashComp(prefix, px, (uint8_t)(py[0] & 1), incr, lookup32, maxFound, out, type);
    break;
  case SEARCH_UNCOMPRESSED:
    CheckHashUncomp(prefix, px, py, incr, lookup32, maxFound, out, type);
    break;
  case SEARCH_BOTH:
    CheckHashComp(prefix, px, (uint8_t)(py[0] & 1), incr, lookup32, maxFound, out, type);
    CheckHashUncomp(prefix, px, py, incr, lookup32, maxFound, out, type);
    break;"""
)
replace_once(
    "GPU/GPUCompute.h",
    "#define CHECK_PREFIX(incr) CheckHash(mode, sPrefix, px, py, j*GRP_SIZE + (incr), lookup32, maxFound, out)",
    "#define CHECK_PREFIX(incr) CheckHash(mode, sPrefix, px, py, j*GRP_SIZE + (incr), lookup32, maxFound, out, type)"
)
replace_once(
    "GPU/GPUCompute.h",
    "prefix_t *sPrefix, uint32_t *lookup32, uint32_t maxFound, uint32_t *out) {",
    "prefix_t *sPrefix, uint32_t *lookup32, uint32_t maxFound, uint32_t *out, int type = P2PKH) {"
)

# 3. GPU/GPUEngine.cu
replace_once(
    "GPU/GPUEngine.cu",
    "__global__ void comp_keys_p2sh_pattern(",
    """__global__ void comp_keys_bech32_pattern(uint32_t mode, prefix_t *pattern, uint64_t *keys, uint32_t maxFound, uint32_t *found) {

  int xPtr = (blockIdx.x*blockDim.x) * 8;
  int yPtr = xPtr + 4 * blockDim.x;
  ComputeKeys(mode, keys + xPtr, keys + yPtr, NULL, (uint32_t *)pattern, maxFound, found, BECH32);

}

__global__ void comp_keys_p2sh_pattern("""
)
replace_once(
    "GPU/GPUEngine.cu",
    """      if (searchType == BECH32) {
        // TODO
        printf("GPUEngine: (TODO) BECH32 not yet supported with wildard\\n");
        return false;
      }
      comp_keys_pattern << < nbThread / nbThreadPerGroup, nbThreadPerGroup >> >
        (searchMode, inputPrefix, inputKey, maxFound, outputPrefix);""",
    """      if (searchType == BECH32) {
        comp_keys_bech32_pattern << < nbThread / nbThreadPerGroup, nbThreadPerGroup >> >
          (searchMode, inputPrefix, inputKey, maxFound, outputPrefix);
      } else {
        comp_keys_pattern << < nbThread / nbThreadPerGroup, nbThreadPerGroup >> >
          (searchMode, inputPrefix, inputKey, maxFound, outputPrefix);
      }"""
)

# 4. Makefile
replace_once("Makefile", "CUDA       = /usr/local/cuda-8.0", "CUDA       ?= $(HOME)/cuda-12.6")
replace_once("Makefile", "CXXCUDA    = /usr/bin/g++-4.8", "CXXCUDA    ?= g++")
replace_once("Makefile", "$(NVCC) -G ", "$(NVCC) -allow-unsupported-compiler -G ")
replace_once("Makefile", "$(NVCC) -maxrregcount=0", "$(NVCC) -allow-unsupported-compiler -maxrregcount=0")
replace_once("Makefile", "-L$(CUDA)/lib64 -lcudart", "-L$(CUDA)/lib64 -Wl,-rpath,$(CUDA)/lib64 -lcudart")

# 5. Vanity.cpp
replace_once(
    "Vanity.cpp",
    "    // Wild card search\n    switch (inputPrefixes[0].data()[0]) {",
    "    // Wild card search\n    onlyFull = false;\n    switch (inputPrefixes[0].data()[0]) {"
)
replace_once(
    "Vanity.cpp",
    "      searchType = BECH32;\n      break;",
    "      searchType = BECH32;\n      std::transform(inputPrefixes[0].begin(), inputPrefixes[0].end(), inputPrefixes[0].begin(), ::tolower);\n      break;"
)

print("All patches applied successfully!")
