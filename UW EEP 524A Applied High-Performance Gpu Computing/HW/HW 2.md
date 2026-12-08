> **Context.** HW2 (due Tue Oct 27, 2026, 5:59 PM) covers Week 2–3: shared memory, tiling, arithmetic intensity and the roofline, plus three tools: host timers (`profileapi.h`), the Nsight VSE debugger and the Nsight Compute CLI. The programming part is a 9 × 9 Gaussian blur on 8-bit grayscale images in three versions (global memory, static shared memory, dynamic shared memory for the filter).

---

## Problem 1
**Q:** A kernel is launched with 1000 thread blocks of 512 threads. How many versions of a `__shared__` variable are created over the kernel's lifetime? a. 1 b. 1,000 c. 512 d. 512,000

**Ans: b. 1,000** → shared memory has **one copy per block**, regardless of the number of threads per block.

## Problem 2
**Q:** For a tiled MMULT with a 32 × 32 tile, what is the reduction of memory bandwidth for inputs A and B vs the non-tiled kernel? a. 1/8 b. 1/16 c. 1/32 d. 1/64

**Ans: c. 1/32** → each element loaded from global memory is reused by **TILE_WIDTH = 32** threads of the block.

## Problem 3
**Q:** Tiled SGEMM, 32 × 32 tile, DRAM burst 128 B. How many bursts are delivered when a block loads one A tile? a. 16 b. 32 c. 64 d. 128

**Ans: b. 32** → tile = 32 × 32 × 4 B = 4096 B; 4096 / 128 = **32 bursts** (each aligned 32-float row = 128 B = one burst).

## Problem P1: Arithmetic Intensity of ML Operations
**Q:** For matrix transpose (N × N), 3-pass unfused SoftMax, and convolution (W × H image, K × K kernel, C channels, batch N), write the algorithm and give FLOPs, memory bytes and AI term by term. Transcendentals = 4 FLOPs, FMA = 2 FLOPs, only DRAM traffic counts.

**Ans:** FP32 (4 B), comparisons = 1 FLOP, large-N approximations.

| Algorithm | FLOPs | Mem bytes | AI (FLOP/B) |
|---|---|---|---|
| Transpose, N × N: `B[j][i] = A[i][j]` | 0 | read 4N² + write 4N² = 8N² | **0** |
| SoftMax, 3-pass, length N | 13N | 16N + 20 ≈ 16N | **≈ 0.81** |
| Convolution (N, C, H, W, K) | 2NHWC²K² | 4(2NHWC + K²C²) | **≈ K²C / 4** (NHW ≫ K²C) |

**SoftMax** (`m = max(x); s = Σ exp(x − m); y = exp(x − m) / s`):

| Pass | FLOPs | Read | Write |
|---|---|---|---|
| 1: max | N compares = N | 4N | 4 |
| 2: sum | N sub + 4N exp + N add = 6N | 4N + 4 | 4 |
| 3: normalize | N sub + 4N exp + N div = 6N | 4N + 8 | 4N |
| Total | **13N** | 12N + 12 | 4N + 8 |

**Convolution** (C_out = C, stride 1, same padding, no bias):
`y[n,co,h,w] = Σci Σkh Σkw x[n,ci,h+kh−p,w+kw−p] · w[co,ci,kh,kw]`, p = ⌊K/2⌋
- FLOPs = NHWC²K² mul + NHWC²K² add = 2NHWC²K²
- Bytes = read input 4NHWC + read weights 4K²C² + write output 4NHWC

## Problem P2: Roofline
**Q:** Look up peak FP32 and memory bandwidth for the Quadro RTX 6000 (TU102) and H100 SXM5, find the ridge points, draw the rooflines and place the P1 kernels (memory-bound / transitional / compute-bound).

**Ans:**

| Device | Peak FP32 | Peak BW | Ridge |
|---|---|---|---|
| Quadro RTX 6000 | 16.3 TFLOP/s | 672 GB/s | **24.3 FLOP/B** |
| H100 SXM5 | 67 TFLOP/s | 3.35 TB/s | **20 FLOP/B** |

Attainable = min(peak, BW × AI). Values used: N = 4096 for transpose/softmax; conv N = 1, H = W = 224, K = 3. Regime rule: memory-bound if AI < ridge/4, compute-bound if AI > 4 × ridge, transitional in between.

| Kernel | AI | RTX 6000 | H100 | Regime |
|---|---|---|---|---|
| Transpose | 0 | 0 | 0 | memory-bound |
| SoftMax | 0.81 | 0.55 TFLOP/s | 2.7 TFLOP/s | memory-bound |
| Conv, C = 1 | 2.2 | 1.5 TFLOP/s | 7.5 TFLOP/s | memory-bound |
| Conv, C = 10 | 22.5 | 15.1 TFLOP/s | 67 TFLOP/s | transitional (near ridge) |
| Conv, C = 64 | 143 | 16.3 TFLOP/s | 67 TFLOP/s | compute-bound |
- Changing C moves the same convolution from memory-bound to compute-bound.

## Programming: Gaussian Blur Kernels
- 8-bit images in, `unsigned char` on host and device; accumulate in **int** to avoid overflow.
- Each weighted pixel is rounded to int; normalize by the **sum of applied weights** (not the pixel count), so edges stay correctly weighted.
- 2-D launch, 16 × 16 blocks, bounds check, one output pixel per thread.
```cuda
__global__ void gaussBlurKernel_staticsmem(unsigned char* in, unsigned char* out,
                                           const float* filt, int w, int h) {
    __shared__ float s_filt[BLUR_FILTER_WIDTH * BLUR_FILTER_WIDTH];   // 81 floats
    int Col = blockIdx.x * blockDim.x + threadIdx.x;
    int Row = blockIdx.y * blockDim.y + threadIdx.y;
    int tid = threadIdx.y * blockDim.x + threadIdx.x;
    if (tid < BLUR_FILTER_WIDTH * BLUR_FILTER_WIDTH) s_filt[tid] = filt[tid];   // first 81 threads copy
    __syncthreads();                                   // outside the bounds check!
    if (Col < w && Row < h) {
        const int R = BLUR_FILTER_WIDTH / 2;           // radius 4
        int sum = 0;  float wsum = 0.0f;
        for (int fr = -R; fr <= R; fr++)
            for (int fc = -R; fc <= R; fc++) {
                int r = Row + fr, c = Col + fc;
                if (r >= 0 && r < h && c >= 0 && c < w) {
                    float wgt = s_filt[(fr + R) * BLUR_FILTER_WIDTH + (fc + R)];
                    sum += (int)roundf(wgt * in[r * w + c]);
                    wsum += wgt;
                }
            }
        out[Row * w + Col] = (unsigned char)fminf(255.0f, roundf((float)sum / wsum));
    }
}
```
| Version | Where the 81 coefficients live |
|---|---|
| `gaussBlurKernel_globalmem` | read from global memory every time |
| `gaussBlurKernel_staticsmem` | `__shared__ float s_filt[81]` (size known at compile time) |
| `gaussBlurKernel_dynsmem` | `extern __shared__ float s_filt[]`, size passed as the 3rd launch parameter |
- All three outputs are **byte-identical** for every image.

## Programming: Host Timing
- Timer 1 = cudaMalloc + H2D + kernel + D2H; Timer 2 = launch → `cudaDeviceSynchronize()`. Median of 3 runs, outside the debugger, ms.

| Image | Kernel | Debug T1 | Debug T2 | Release T1 | Release T2 |
|---|---|---|---|---|---|
| 1 (240²) | gmem | 2.085 | 1.470 | 1.085 | 0.471 |
| 2 (512²) | gmem | 3.427 | 2.690 | 1.539 | 0.644 |
| 3 (850²) | gmem | 6.365 | 5.421 | 1.745 | 0.659 |
| 4 (4023 × 3024) | gmem | 81.935 | 71.929 | 14.405 | 2.865 |
| 4 | smem static | 85.285 | 76.111 | 14.444 | 2.910 |
| 4 | smem dynamic | 87.540 | 77.612 | 13.763 | 2.833 |
- Release T2 is ~3× (image 1) to ~27× (image 4) faster than Debug. In Debug, T2 is 70–89% of T1.

**CPU vs GPU (Release, ms)**
| Image | CPU | gmem T1 | gmem T2 | Speedup vs T1 | Speedup vs T2 |
|---|---|---|---|---|---|
| 1 | 126.2 | 1.085 | 0.471 | 116× | 268× |
| 2 | 567.3 | 1.539 | 0.644 | 369× | 881× |
| 3 | 1,518.7 | 1.745 | 0.659 | 870× | 2,304× |
| 4 | 26,281.5 | 14.405 | 2.865 | 1,824× | 9,173× |

## Programming: Nsight VSE Debugger
- Two breakpoints on adjacent lines: F10 often stays on the same line but row/col change → many threads hit the same line before any one thread advances.
- Isolate a thread with `<<<1,1>>>` or `if (threadIdx.x == k) { /* breakpoint */ }`.

**Q:** How many warps are running? Explain with the T4 hardware.
**Ans:** Warp Info shows **1,280** = 40 SMs × 32 warps/SM (1,024 threads/SM). Image 1 needs 225 blocks × 8 warps = 1,800 warps → the GPU is full and the rest wait. With `<<<1,1>>>`: one warp, only lane 0 valid (active/valid mask `00000001`).

## Programming: Nsight Compute CLI
```
ncu -k gaussBlurKernel_globalmem --metrics smsp__cycles_elapsed.sum,smsp__cycles_elapsed.sum.per_second,
smsp__inst_executed.sum,dram__sectors_read.sum,dram__sectors_write.sum,dram__bytes.sum ./hw2_rel_global_img1.exe
```
- Time = `smsp__cycles_elapsed.sum / smsp__cycles_elapsed.sum.per_second`; instruction intensity = `smsp__inst_executed.sum / dram bytes` (bytes = sectors × 32).

| Image | Kernel | Time (s) | DRAM bytes | Inst/byte |
|---|---|---|---|---|
| 1 | gmem | 1.853e-5 | 212,032 | 10.03 |
| 2 | gmem | 7.072e-5 | 1,313,856 | 7.36 |
| 3 | gmem | 1.556e-4 | 3,110,176 | 8.72 |
| 4 | gmem | 2.420e-3 | 68,946,112 | 6.53 |
| 1 | static smem | 1.875e-5 | 220,224 | 9.64 |
| 2 | static smem | 7.075e-5 | 1,046,272 | 9.23 |
| 3 | static smem | 1.538e-4 | 3,073,504 | 8.81 |
| 4 | static smem | 2.388e-3 | 67,403,744 | 6.66 |

**Q (a):** Why does execution time differ between the shared and global versions?
**Ans:** It barely does (≤ 1.3%). Shared memory only holds the 81 coefficients (324 B), which the global version already gets from L1/L2; the extra copy + `__syncthreads()` offsets the benefit. Both versions still read every input pixel from global memory.

**Q (b):** Reason about differences between the versions from times and instruction intensities.
**Ans:** Instruction counts differ by < 0.2%. For image 2 the intensity rises 7.36 → 9.23 inst/B at the same time, mainly because the gmem run recorded 9,498 DRAM write sectors and the shared run 0 (output stores can stay in L2). Only the coefficients are cached; tiling the **input pixels** is what would cut redundant loads.

## Extra Credit: Theoretical AI
Per interior pixel: 81 multiplies + 81 weight-sum adds + 1 divide ≈ 163 FLOPs (pixel accumulation is integer).

| Kernel | Global bytes per pixel | AI |
|---|---|---|
| Global memory | 81 pixels + 81 × 4 coeffs + 1 write ≈ 406 | ≈ 0.40 FLOP/B |
| Shared memory | 81 + 324/256 coeffs + 1 write ≈ 83 | ≈ 1.96 FLOP/B |
- The model predicts ~4.9× higher AI for shared memory; the measured DRAM reduction is far smaller because the caches already hold the coefficients in the global version.

> 💡 Lesson: a shared-memory version only helps if it removes traffic the caches were not already removing. The real reuse here is in the overlapping input windows.
