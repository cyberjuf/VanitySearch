from pathlib import Path

def replace_once(path, old, new):
    p = Path(path)
    text = p.read_text()
    assert old in text, f"Pattern not found in {path}:\n{old[:120]}"
    p.write_text(text.replace(old, new, 1))
    print(f"Patched {path}")

# 1. GPU/GPUWildcard.h: Add multi-pattern constant memory & matcher
p_wc = Path("GPU/GPUWildcard.h")
wc_text = p_wc.read_text()
if "MAX_MULTI_PATTERNS" not in wc_text:
    wc_text += """

// Multi-pattern wildcard support (up to 64 patterns)
#define MAX_MULTI_PATTERNS 64
#define MAX_MULTI_PAT_LEN  48

struct MultiPatternTable {
  char patterns[MAX_MULTI_PATTERNS][MAX_MULTI_PAT_LEN];
  int  count;
};

__device__ __constant__ MultiPatternTable d_multiPatterns;

__device__ __noinline__ bool _MatchMulti(const char *str) {
  for (int i = 0; i < d_multiPatterns.count; i++) {
    if (_Match(str, d_multiPatterns.patterns[i])) return true;
  }
  return false;
}
"""
    p_wc.write_text(wc_text)
    print("Patched GPU/GPUWildcard.h")

# 2. GPU/GPUEngine.cu: Upload multi-pattern table & use _MatchMulti when count > 0
replace_once(
    "GPU/GPUEngine.cu",
    "__global__ void comp_keys_bech32_pattern(",
    """extern "C" void GPUEngine_SetMultiPatterns(const char (*pats)[48], int count) {
  MultiPatternTable tbl;
  tbl.count = (count > MAX_MULTI_PATTERNS) ? MAX_MULTI_PATTERNS : count;
  for (int i = 0; i < tbl.count; i++) {
    strncpy(tbl.patterns[i], pats[i], MAX_MULTI_PAT_LEN - 1);
    tbl.patterns[i][MAX_MULTI_PAT_LEN - 1] = '\\0';
  }
  cudaMemcpyToSymbol(d_multiPatterns, &tbl, sizeof(MultiPatternTable));
}

__global__ void comp_keys_bech32_pattern("""
)

# 3. GPU/GPUCompute.h: Check d_multiPatterns.count in CheckPoint when pattern != NULL
replace_once(
    "GPU/GPUCompute.h",
    "if (_Match(add, (char *)lookup32)) {",
    "if ((d_multiPatterns.count > 0) ? _MatchMulti(add) : _Match(add, (char *)lookup32)) {"
)

# 4. Vanity.cpp: Lowercase all bc1q* patterns and upload them to GPU
replace_once(
    "Vanity.cpp",
    "      searchType = BECH32;\n      std::transform(inputPrefixes[0].begin(), inputPrefixes[0].end(), inputPrefixes[0].begin(), ::tolower);\n      break;",
    """      searchType = BECH32;
      {
        char multiPats[64][48];
        int mCount = 0;
        for (size_t i = 0; i < inputPrefixes.size() && mCount < 64; i++) {
          std::transform(inputPrefixes[i].begin(), inputPrefixes[i].end(), inputPrefixes[i].begin(), ::tolower);
          strncpy(multiPats[mCount], inputPrefixes[i].c_str(), 47);
          multiPats[mCount][47] = '\\0';
          mCount++;
        }
        extern void GPUEngine_SetMultiPatterns(const char (*pats)[48], int count);
        GPUEngine_SetMultiPatterns(multiPats, mCount);
      }
      break;"""
)

print("Multi-pattern patch applied!")
