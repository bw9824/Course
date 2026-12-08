# HW 2 - 2D Gaussian Blur、Roofline、NCU CLI

> 截止：10/27（二）5:59 PM

## 選擇題

| 題 | 答案 | 重點 |
|---|---|---|
| 1 | **b. 1,000** | shared memory 是**每個 block 一份**，1000 個 block 就有 1000 份，跟每個 block 有幾個 thread 無關 |
| 2 | **c. 1/32** | 32×32 tile，每個從 global 讀進來的元素被 block 內 32 個 thread 重複使用 → A、B 的 global 讀取量降為 1/32 |
| 3 | **b. 32** | 一個 tile = 32×32×4 B = 4096 B；一個對齊的 32-float row = 128 B = 1 個 burst → 4096 / 128 = 32 個 burst |

## Performance Theory

**P1：各演算法的 AI（FP32；exp = 4 FLOPs、FMA = 2 FLOPs、比較 = 1 FLOP）**

| 演算法 | FLOPs | Bytes | AI |
|---|---|---|---|
| Transpose N×N | 0 | 讀 4N² + 寫 4N² = 8N² | **0** |
| Softmax 3-pass（不融合） | 13N | 16N + 20 ≈ 16N | **≈ 0.81** |
| Convolution（N,C,H,W,K×K，C_out = C） | 2NHWC²K² | 4(2NHWC + K²C²) | **≈ K²C / 4**（NHW ≫ K²C） |

- Softmax 三個 pass：① max（N 次比較）② Σexp(x−m)（6N）③ exp(x−m)/s（6N）。每個 pass 都要重讀 x → AI 很低。
- Conv：每個 output 做 C·K² 次 MAC；input、output 各讀寫一次，weights 讀一次。

**P2：Roofline**

| 裝置 | Peak FP32 | Peak BW | Ridge |
|---|---|---|---|
| Quadro RTX 6000 | 16.3 TFLOP/s | 672 GB/s | **24.3 FLOP/B** |
| H100 SXM5 | 67 TFLOP/s | 3.35 TB/s | **20 FLOP/B** |

```
attainable = min(peak FP32, BW × AI)
```
| Kernel | AI | RTX 6000 | H100 | 類型 |
|---|---|---|---|---|
| Transpose | 0 | 0 | 0 | memory-bound |
| Softmax | 0.81 | 0.55 TFLOP/s | 2.7 TFLOP/s | memory-bound |
| Conv C=1 | 2.2 | 1.5 | 7.5 | memory-bound |
| Conv C=10 | 22.5 | 15.1 | 67 | 接近 ridge |
| Conv C=64 | 143 | 16.3 | 67 | **compute-bound** |
- 判斷標準（自己定義）：AI < ridge/4 → memory-bound；ridge/4 ~ 4×ridge → transitional；> 4×ridge → compute-bound。
- 參數：transpose、softmax 用 N = 4096；conv 用 N = 1、H = W = 224、K = 3。

## Programming Exercises

**三個版本的 blur kernel**
1. **gmem**：filter 係數放 global memory。
2. **smem static**：kernel 內 `__shared__ float s_filter[81];`
3. **smem dynamic**：`extern __shared__ float s_filter[];` + launch 第 3 個參數給大小。
- 三個版本輸出的圖**逐 byte 相同**（9×9 filter、81 個係數）。

**計時**
- **Timer 1**（QPC）：cudaMalloc + H2D + kernel + D2H。
- **Timer 2**：kernel launch 到 `cudaDeviceSynchronize` 結束。
- **Timer 3**：CPU 循序 blur（不含讀圖、配置、檔案 I/O）。
- 每組跑 3 次取中位數，不能在 debugger 裡跑。

| 圖 | Kernel | Debug T1 | Debug T2 | Release T1 | Release T2 (ms) |
|---|---|---|---|---|---|
| 1 (240²) | gmem | 2.085 | 1.470 | 1.085 | 0.471 |
| 4 (最大) | gmem | 81.935 | 71.929 | 14.405 | 2.865 |
- Release T2 比 Debug 快約 **3×（圖 1）到 27×（圖 4）**。
- Debug 時 T2 佔 T1 的 70%–89%，圖越大比例越高。

**Nsight VSE Debugger**
- Warp Info 顯示 **1280** = 40 SMs × 32 warps/SM（T4 每個 SM 最多 1024 threads）→ GPU 同時只能放 1280 個 warp。圖 1 需要 225 blocks × 8 warps = 1800 個 warp，多的要等。
- `<<<1,1>>>`：只分配一個 warp，只有 lane 0 有效 → Active / Valid mask = `00000001`。

**NCU CLI**
```
Time = smsp__cycles_elapsed.sum / smsp__cycles_elapsed.sum.per_second
Inst/byte = smsp__inst_executed.sum / dram__bytes.sum      (DRAM bytes = sectors × 32 B)
```
- (a) gmem 和 static smem 時間只差 ≈ **1.3%**：shared 版只存 81 個係數（324 B），gmem 版的係數本來就會被 L1/L2 cache 住；多出來的 copy + `__syncthreads()` 抵銷好處。input pixel 兩版都還是從 global 讀。
- (b) 指令數差 < 0.2%。圖 2 的 inst/byte 從 7.36 → 9.23，但時間幾乎沒變 → 主要是 DRAM write 的差別（gmem 9,498 sectors vs static 0，output 可能還留在 L2）。真正能減少重複讀取的是 **input tiling**，不是只 cache 係數。

## Extra Credit
| Kernel | FLOPs | Global bytes | AI |
|---|---|---|---|
| gmem | ≈ 163（81×2 + 1 除法） | 81 pixels + 81×4 係數 + 1 寫 ≈ 406 | **≈ 0.40** |
| smem | ≈ 163 | 81 + 324/256 + 1 ≈ 83 | **≈ 1.96** |
- 模型預測 smem 的 AI 高 4.9×，但實測 DRAM 差距小很多 → gmem 版的係數早就被 cache 住。

**CPU vs GPU 加速**
| 圖 | CPU (ms) | gmem T1 | gmem T2 | Speedup T3/T1 | Speedup T3/T2 |
|---|---|---|---|---|---|
| 1 | 126.2 | 1.085 | 0.471 | 116× | 268× |
| 4 | 26,281.5 | 14.405 | 2.865 | 1,824× | 9,173× |
- 圖越大，GPU 的優勢越明顯（固定成本被攤平）。

## 學到的事
- 只把**小的、本來就會被 cache 的資料**搬進 shared memory，效益很小；要 tiling **被大量重複讀取的資料**（input pixels）才有感。
- 一定要用 **Release** 量時間；Debug 慢好幾倍。
- Timer 1 含 cudaMalloc 和 PCIe 傳輸，小圖時傳輸占大部分。
