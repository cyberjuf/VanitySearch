# VanitySearch (Custom GPU Wildcard & Multi-Pattern Edition)

A high-performance Bitcoin vanity address generator optimized for NVIDIA CUDA GPUs, customized with native Bech32 (`bc1q...`) wildcard matching, prefix/suffix split patterns (`bc1qprefix*suffix`), concurrent multi-pattern search, dynamic pattern retirement, live probability & ETA tracking, and a native **wxWidgets** desktop GUI (`VanitySearchGUI`).

---

## Features & Custom Enhancements

- **GPU-Accelerated Wildcard Matching:** Search for arbitrary patterns inside native SegWit Bech32 addresses (e.g., `bc1q*puppy` or prefix+suffix wildcards like `bc1qpuppy*pup`).
- **Concurrent Multi-Pattern Engine:** Load lists of patterns from a file (`-i patterns.txt`) and evaluate them simultaneously on the GPU using fast local stack registers.
- **Dynamic Pattern Retirement:** Automatically drops patterns from active GPU constant memory once their target count is reached, printing real-time status updates.
- **Native `GetExpectedTime` ETA Engine:** Status line displays exact elapsed runtime (`[Elapsed: ...]`) and estimated time to find the next match (`[ETA: ...]`) across both CPU+GPU and pure GPU (`-t 0`) modes.
- **Constructor Vector Synchronization:** Populates `g_inputPrefixes = inputPrefixes;` unconditionally in `VanitySearch::VanitySearch`, guaranteeing pattern visibility for dynamic ETA calculation across both CLI arguments and `-i` files.
- **Internal `_difficulty` Fallback:** Queries `_difficulty` directly if custom pattern parsing yields zero, ensuring accurate ETA calculation across all search modes.
- **Shell-Escape Sanitization:** Automatically filters literal backslashes (ASCII 92) passed from shell escaping (e.g. `"bc1q\*hyperjuf"`) so probability and ETA calculate accurately without showing `ETA: N/A`.
- **Adaptive Address Target Count (`-stop` & `-n`):**
  - **Normal / Single-Pattern Mode:** Defaults to finding **1 address** and stopping when `-stop` is passed.
  - **Multi-Pattern File Mode (`-i`):** Automatically defaults to finding **4 addresses per pattern** before stopping.
  - **Custom Override (`-n <count>`):** Manually set any target address count for both single and multi-pattern searches.
- **Strict Bech32 Character Validation:** Automatically inspects and warns against invalid Bech32 characters (`1`, `b`, `i`, `o`) before passing patterns to the GPU kernel.
- **Pure GPU Execution (`-t 0`):** Free your CPU completely by running 100% of the key generation and hashing throughput on the GPU.
- **Native wxWidgets Desktop GUI (`VanitySearchGUI`):** Cross-platform GTK3 desktop interface with live KPI telemetry, pattern validation/difficulty preview, masked private keys, one-click clipboard copy, activity log, and built-in key utilities (`-kp`, `-cp`, `-ca`, `-rp`).
- **CMake & Makefile Support:** Build CLI (`VanitySearch`) and GUI (`VanitySearchGUI`) via either `CMakeLists.txt` or `Makefile`.

---

## System Requirements & Build Environment

Tested on Gentoo Linux with:
- **GPU:** NVIDIA GeForce GTX 1050 (Pascal, Compute Capability `6.1`)
- **Compilers:** GCC 15 (C++ / wxWidgets), GCC 13 (`/usr/x86_64-pc-linux-gnu/gcc-bin/13/g++`, CUDA host compiler)
- **CUDA Toolkit:** CUDA 12.6 installed in `$HOME/cuda-12.6` (note: CUDA 13 dropped `compute_61` Pascal support)
- **GUI Toolkit:** wxWidgets 3.2 (GTK3 Unicode, `wx-config`)
- **Build System:** CMake 3.18+ or GNU Make

---

## Compilation

### Option A: CMake (Recommended for CLI + GUI)

**With CUDA GPU support:**
```bash
cmake -S . -B build-gpu \
  -DVANITYSEARCH_ENABLE_GPU=ON \
  -DCMAKE_CUDA_ARCHITECTURES=61 \
  -DCMAKE_CUDA_COMPILER="$HOME/cuda-12.6/bin/nvcc" \
  -DCMAKE_CUDA_HOST_COMPILER=/usr/x86_64-pc-linux-gnu/gcc-bin/13/g++ \
  -DCUDAToolkit_ROOT="$HOME/cuda-12.6"
cmake --build build-gpu -j4
```

Both executables are written to `build-gpu/`:
- `./build-gpu/VanitySearch` (CLI)
- `./build-gpu/VanitySearchGUI` (wxWidgets GUI)

**CPU-only (no CUDA required):**
```bash
cmake -S . -B build
cmake --build build -j4
```

**Available CMake Options:**
| Option | Default | Description |
| :--- | :--- | :--- |
| `VANITYSEARCH_ENABLE_GPU` | `OFF` | Enable CUDA GPU acceleration (`GPU/GPUEngine.cu`, `-DWITHGPU`). |
| `VANITYSEARCH_BUILD_CLI` | `ON` | Build the `VanitySearch` command-line binary. |
| `VANITYSEARCH_BUILD_GUI` | `ON` | Build the `VanitySearchGUI` wxWidgets desktop app. |
| `CMAKE_CUDA_ARCHITECTURES` | `61` | Target GPU compute capability (e.g., `61` Pascal, `75` Turing, `86` Ampere, `89` Ada). |

### Option B: Makefile

Build both the CLI (`all`) and GUI (`gui`) with CUDA support:

```bash
# Clean object files when switching between CPU and GPU builds
rm -f obj/Vanity.o obj/main.o obj/GPU/GPUEngine.o obj/gui/*.o

# Build CLI and GUI with CUDA support
make gpu=1 CCAP=61 CUDA="$HOME/cuda-12.6" CXXCUDA=/usr/x86_64-pc-linux-gnu/gcc-bin/13/g++ all gui
```

For a CPU-only GUI build:
```bash
make gui
```

> **Architecture Flag:** If building for another NVIDIA architecture, adjust `CCAP` (e.g., `CCAP=75` for Turing, `CCAP=86` for Ampere, `CCAP=89` for Ada Lovelace).

---

## Desktop GUI Usage (`VanitySearchGUI`)

Launch the wxWidgets desktop interface:

```bash
./build-gpu/VanitySearchGUI
```

### Key Features
- **Live Telemetry Header:** Real-time cards for **Speed** (`Mkey/s` with GPU/CPU breakdown), **Total Scanned** (`2^X.XX` and key count), **Elapsed / ETA**, and **Found / Target** with a progress bar plus **Start Search**, **Stop**, and **Results** buttons.
- **Target Patterns Panel:**
  - Automatically loads `patterns.txt` from the working directory if present.
  - Real-time Bech32/Base58 validation flags forbidden characters (`1`, `b`, `i`, `o`) and previews difficulty & estimated time as you type.
  - Supports **Add**, **Remove**, **Clear**, **Import...**, and **Export...** `.txt` pattern lists.
- **Search & Compute Options:**
  - **Search & Patterns tab:** Address mode (`Compressed`, `Uncompressed`, `Both`), target count per pattern (`-n`), `-stop`, case-insensitive flag (`-c`), and output file (`-o`, defaults to `found.txt`).
  - **Compute & Advanced tab:** CUDA GPU toggle (`-gpu`), GPU IDs (`-gpuId`), grid size (`-g`), CPU threads (`-t`, `0 = Pure GPU`), max found (`-m`), SSE toggle, rekey interval (`-r`), custom/paranoiac seed (`-s` / `-ps`), and split-key public key (`-sp`).
- **Found Addresses & Activity Log:**
  - Private keys are **masked by default** for shoulder-surfing safety; toggle **Mask private keys** to reveal them.
  - One-click **Copy Address**, **Copy WIF**, and **Copy HEX** buttons; double-click any row to view full Electrum-ready details.
  - Timestamped **Activity Log** records GPU info, validation warnings, pattern retirements, and matches.
- **Built-in Tools Menu:**
  - **Key Pair Generator (`-kp`)**
  - **Key / Address Inspector (`-cp` / `-ca`)**
  - **Split-Key Reconstructor (`-rp`)**
  - **Bech32 Rules & Difficulty Estimator (`F1`)**

---

## Command-Line Usage

### Common Command Options

| Flag | Argument | Description |
| :--- | :--- | :--- |
| `-gpu` | *None* | Enables CUDA GPU kernel execution. |
| `-t` | `<threads>` | Number of CPU search threads (`-t 0` for 100% GPU search). |
| `-stop` | *None* | Stops execution once all search targets are fulfilled. |
| `-n` | `<count>` | Override target count per pattern (default: `1` for normal search, `4` for `-i`). |
| `-i` | `<file>` | Read search patterns from a text file (one pattern per line). |
| `-o` | `<file>` | Output file to securely save found public addresses and private keys. |
| `-case` | *None* | Enable case-sensitive matching (for legacy Base58 addresses). |

---

## Quick-Start Workflows

### 1. Normal Single Search (Stops After 1 Address)
In normal usage with `-stop`, VanitySearch stops as soon as **1 matching address** is found:

```bash
./VanitySearch -gpu -t 0 -stop -o found.txt "bc1q*hyperjuf"
```
*Live console output:*
```text
Target: 1 address(es) per pattern (1 active patterns)
Search: bc1q*hyperjuf [Compressed]
GPU: GPU #0 NVIDIA GeForce GTX 1050 (5x128 cores) Grid(40x128)
[49.14 Mkey/s][GPU 49.14 Mkey/s][Total 2^30.99][Elapsed: 43.5s][ETA: 12m01s][Found 0]
```

### 2. Prefix + Suffix Wildcard Search (e.g., `bc1qpuppy*pup`)
Lock both the start and end of the address around an arbitrary middle section:

```bash
./VanitySearch -gpu -t 0 -stop -o found.txt "bc1qpuppy*pup"
```
*Console output:*
```text
Search: bc1qpuppy*pup [Compressed]
[72.72 Mkey/s][GPU 72.72 Mkey/s][Total 2^30.58][Elapsed: 4.2s][ETA: 8m08s][Found 0]
```

---

### 3. Multi-Pattern File Search (Defaults to 4 Addresses Each)
Create `patterns.txt` with your desired search patterns:

```text
bc1q*puppy
bc1q*cat
bc1q*luna
```

Run the multi-pattern search. Without needing `-n`, it automatically defaults to finding **4 addresses per pattern**:

```bash
./VanitySearch -gpu -t 0 -stop -o found.txt -i patterns.txt
```
*Console output:*
```text
Target: 4 address(es) per pattern (3 active patterns)
[47.18 Mkey/s][GPU 47.18 Mkey/s][Total 2^27.80][Elapsed: 4.8s][ETA: 0.1s][Found 4/12]
```

---

### 4. Explicit Count Override (`-n <count>`)
If you want a custom number of addresses regardless of mode, use `-n`:

```bash
# Find exactly 10 addresses for a single pattern
./VanitySearch -gpu -t 0 -stop -n 10 -o found.txt "bc1q*puppy"

# Find only 2 addresses per pattern from a file
./VanitySearch -gpu -t 0 -stop -n 2 -o found.txt -i patterns.txt
```

---

## Real-Time Progress, Difficulty & ETA

### Status Bar Metrics

During execution, the status bar displays live timing and prediction diagnostics:
```text
[49.14 Mkey/s][GPU 49.14 Mkey/s][Total 2^30.99][Elapsed: 43.5s][ETA: 12m01s][Found 0]
```

- **`[... Mkey/s]` / `[GPU ... Mkey/s]`:** Millions of keys generated and evaluated per second by your GPU.
- **`[Total 2^X.XX]`:** Cumulative search space scanned so far ($2^{30.99} \approx 2.13\text{ billion keys}$).
- **`[Elapsed: ...]`:** Total run time since the search began (derived dynamically from keys scanned divided by hashing speed: $\frac{\text{keyCount}}{\text{keyRate}}$).
- **`[ETA: ...]`:** Estimated time remaining to find the next matching address, calculated dynamically based on active pattern length and current GPU speed.
- **`[Found X]`:** Total matching addresses identified and written to storage.

---

## Mathematical Model for Bech32 Wildcard ETA

In standard Base58 prefix searches, difficulty is calculated simply as $58^L$. For Bech32 wildcard searches (`bc1q*...`), the mathematics differs because the pattern can match across multiple positions:

1. **Bech32 Character Space:** Each character represents 5 bits of data ($2^5 = 32$ possibilities). A target word of fixed length $L$ has $32^L$ total permutations.
2. **Wildcard Offset Positions:** A native SegWit v0 P2WPKH address has 38 Bech32 data characters after `bc1q`.
   - Floating wildcard (`bc1q*puppy`): The word can start at any of $38 - L + 1$ positions.
   - 8-Character pattern (`bc1q*hyperjuf`): Fixed chars = 8. Sliding positions = $38 - 8 + 1 = 31$. Total possibilities = $32^8 \approx 1.099 \times 10^{12}$.
   - Prefix + Suffix wildcard (`bc1qpuppy*pup`): Total fixed characters = $5 + 3 = 8$. Permutations = $32^8 \approx 1.099 \times 10^{12}$.
3. **Effective Single-Pattern Difficulty ($D$):**
   $$D = \frac{32^{L_{\text{fixed}}}}{\text{Valid Placement Windows}}$$
4. **Composite Multi-Pattern Difficulty:**
   $$P(\text{match}) = \sum_{i=1}^{M} \frac{1}{D_i} \implies D_{\text{active}} = \frac{1}{P(\text{match})}$$
5. **Real-Time Estimated Time to Next Match ($\text{ETA}$):**
   $$\text{ETA} = \frac{D_{\text{active}}}{\text{GPU Hash Rate (keys/sec)}}$$

### Rough Bech32 Difficulty & Expected Time Table

| Pattern | Fixed Chars | Total Possibilities ($32^L$) | Difficulty ($D$) | Expected Time (GTX 1050 @ ~43–72 Mkey/s) |
| :--- | :--- | :--- | :--- | :--- |
| `bc1q*cat` | 3 | $32^3 \approx 32,768$ | $\approx 910$ | **< 0.01 seconds** |
| `bc1q*luna` | 4 | $32^4 \approx 1,048,576$ | $\approx 29,959$ | **< 0.01 seconds** |
| `bc1q*puppy` | 5 | $32^5 \approx 33,554,432$ | $\approx 986,895$ | **~0.02 seconds** |
| `bc1q*custom` | 6 | $32^6 \approx 1,073,741,824$ | $\approx 32,537,631$ | **~0.45 seconds** |
| `bc1q*hyperjuf` | 8 | $32^8 \approx 1,099,511,627,776$ | $\approx 35.4\text{ billion}$ | **~10 to 14 minutes** |
| `bc1qpuppy*pup` | 8 ($5+3$) | $32^8 \approx 1,099,511,627,776$ | $\approx 35.4\text{ billion}$ | **~8 to 12 minutes** |

---

## Troubleshooting & FAQ

### 1. Scope and Linker Resolutions During Build
- **`_difficulty` Member:** Upstream VanitySearch names its difficulty variable `_difficulty` (with a leading underscore).
- **Global Pattern Synchronization:** `g_inputPrefixes` is defined in `Vanity.cpp` and populated inside the constructor (`g_inputPrefixes = inputPrefixes;`).
- **Escaped Shell Backslashes:** Backslashes are sanitized via integer comparison (`c != 92`) to eliminate C++ character escape warnings and ensure valid ETA calculations.

### 2. Keys and Addresses Disappeared from Terminal Output
- **Cause:** When `-o found.txt` is passed, VanitySearch directs public addresses and private keys directly into the file for privacy and security.
- **Solution:** Inspect your results at any time using `cat found.txt` or `tail -f found.txt`.

### 3. Pattern Disappeared During Search
- **Cause:** Dynamic Pattern Retirement. When a pattern reaches its target quota (e.g., `4 / 4 found`), it is automatically dropped from active GPU memory.

### 4. Pattern Disappeared Before the Search Even Started
- **Cause:** Bech32 address format rules prohibit the characters **`1`**, **`b`**, **`i`**, and **`o`** (except the leading `bc1` prefix).
- **Console Message:** Look for `Warning: ignoring invalid Bech32 pattern "..." (1, b, i, o not allowed)`. Replace forbidden characters with valid Bech32 characters (e.g., use `0` instead of `o`).

### 5. CMake Picks CUDA 13 (`Unsupported gpu architecture 'compute_61'`)
- **Cause:** System CUDA 13 (`/opt/cuda/bin/nvcc`) dropped Pascal (`compute_61`) support, and CMake checks `CMAKE_CUDA_COMPILER` before `CUDAToolkit_ROOT`.
- **Solution:** Delete the cached build directory (`rm -rf build-gpu`) and pass `-DCMAKE_CUDA_COMPILER="$HOME/cuda-12.6/bin/nvcc"` alongside `-DCUDAToolkit_ROOT="$HOME/cuda-12.6"`. `CMakeLists.txt` also derives `CMAKE_CUDA_COMPILER` from `CUDAToolkit_ROOT` automatically on fresh configures.

### 6. Link Error: `undefined reference to __cxa_call_terminate@CXXABI_1.3.15`
- **Cause:** On systems with multiple GCC versions (e.g., GCC 13 for CUDA host compilation and GCC 15 for wxWidgets), CMake adds the older host compiler's `/usr/lib/gcc/.../13` path to the final link line, shadowing GCC 15's `libstdc++`.
- **Solution:** Already handled in `CMakeLists.txt` by filtering mismatched `/lib/gcc/` directories out of `CMAKE_CUDA_IMPLICIT_LINK_DIRECTORIES` so `nvcc` still compiles with GCC 13 while linking uses the C++ compiler's matching `libstdc++`.

---

## Key Format & Wallet Import

When a match is found, VanitySearch outputs:
1. **PubAddress:** The generated Bitcoin address.
2. **Priv (WIF):** The Private Key in Wallet Import Format with the SegWit prefix (`p2wpkh:`).
3. **Priv (HEX):** The raw 256-bit hexadecimal private key.

### Importing to Electrum
1. Open Electrum and go to **File** > **New/Restore**.
2. Select **Import Bitcoin addresses or private keys**.
3. Paste the WIF key with the `p2wpkh:` prefix:
   ```text
   p2wpkh:L5BmSLxSWgpdoqKtcCZBthAAo1yz98TKJciYbWJ6VKxXotpyEyN4
   ```
4. Electrum will track the matching `bc1q...` native SegWit address.

---

## Security Best Practices

- **Prevent Console Leaks:** Always provide `-o found.txt` so private keys are written directly to disk rather than remaining in your terminal scrollback or shell session logs.
- **Cold Storage:** Keep your `found.txt` on encrypted or offline storage.
- **Dry-Run Validation:** Always test deposit/withdrawal of a tiny amount before using any vanity address for significant funds.