# HW 4 - Divergence 計算、Coalescing、Memory Workload 分析、Corner Turning

> 截止：原本 11/13（五），延到 **11/15（日）11:59 PM**。最後一份 HW。
> 繳交：PDF、hw4.cu、check_Cuda_Status.h、3 個 .ncu-repz 的 zip。

## 選擇題

| 題 | 答案 | 重點 |
|---|---|---|
| 1 | **a. 32** | 1000×1000、32×32 tile、讀 M：1000 = 31×32 + 8，最後 phase 只有 tx 0–7 有效；每個 warp = 一列 tile → 非底部 block 的 32 個 warp 全部 diverge |
| 2 | **B. 38 × 8 × 50** | grid = ceil(800/16)=50 × ceil(600/16)=38，每個 16×16 block = 8 warps |
| 3 | **b. 0** | 800 整除 16；600 = 37×16 + 8 → 最後一排 ty 0–7 有效。一個 warp = 2 列 → warp 0–3 全有效、4–7 全無效，**沒有混合** |
| 4 | **a. 50 × 8** | n = 600 → 最右欄 tx 0–7 有效，每個 warp 每列一半有效 → 50 blocks × 8 warps |
| 5 | **c. 37 + 50 × 8** | 最右欄 50×8；m = 799 → 底排只有第 799 列無效 → warp 7（ty 14–15）diverge，38 個 block 扣掉角落已算的 = 37 |
| 6 | **d. 500** | 1000 = 62×16 + 8 → 63×63 grid。最右欄 62 blocks × 8 warps；角落 block 的 ty 8–15 超出 → 只有 warp 0–3 diverge → 62×8 + 4 = 500 |
| 7 | **b. 512** | 1536 threads、8 blocks 上限：512 × 3 = 1536；64/128 被 8 blocks 卡在 512/1024；1024 只能放 1 個 |
| 8 | **A.** `i=(blockIdx.x*blockDim.x)*2 + threadIdx;` | 原題漏寫 `.x`。每個 block 負責 2×blockDim.x 個元素，相鄰 thread 讀相鄰位置 → coalesced（B 是 stride 2） |
| 9 | **D.** | 第二個元素 = `i + blockDim.x`，仍是連續位址；邊界檢查也要用 `i + blockDim.x < n` |
| 10 | **D.** | Lecture 5 判斷式：index = (與 threadIdx.x 無關的項) + threadIdx.x 才算 coalesced。N、P 的 index 含 `Col` → coalesced；`M[Row*Width + k]` 沒有 threadIdx.x → 不算（L5 投影片：「A Accesses are Not Coalesced」） |

**Divergence 計算口訣**
- warp 是**先 x 後 y** 排的：16×16 block 的一個 warp = **2 列**、8×8 = 4 列、32×32 = 1 列。
- **欄方向（x）邊界**：同一列內有效 / 無效混在一起 → **會 diverge**。
- **列方向（y）邊界**：只有當邊界切在一個 warp 的中間才 diverge（例如 799 列切在 warp 7 的兩列之間）。
- 角落 block 要另外算，避免重複。

## Programming 1：Memory Access Patterns（256×256、TW = 8/16/32）
- naive v0 vs tiled v1；reports：`mm256_8`、`mm256_16`、`mm256_32`（每份含 naive、tiled、transpose、cornerTurn 4 個 kernel）。

| Kernel | Block | Duration (µs) | Requests | Sectors/req | L1 hit % | L2 read hit % | DRAM read (KB) |
|---|---|---|---|---|---|---|---|
| naive | 8×8 | 89.18 | 1,048,576 | 2.50 | 83.0 | 96.5 | 954 |
| naive | 16×16 | 61.57 | 1,048,576 | 2.00 | 91.3 | 93.5 | 986 |
| naive | 32×32 | 52.00 | 1,048,576 | 2.50 | 95.0 | 89.8 | 897 |
| tiled | 8×8 | 57.73 | 131,072 | 3.99 | 35.1 | 98.5 | 996 |
| tiled | 16×16 | 40.29 | 65,536 | 3.99 | 30.2 | 92.0 | 973 |
| tiled | 32×32 | 42.27 | 32,768 | 4.00 | 1.0 | 88.1 | 727 |

**Block size 與 coalescing**
- naive：M 每列一個 sector、N 每 8 欄一個 sector → 8×8 是 4+1、16×16 是 2+2、32×32 是 1+4 → 平均 **2.5 / 2.0 / 2.5**，和實測完全一樣。
- tiled：8×8 一個 warp 讀 4 段各 8 個 float、16×16 讀 2 段各 16 個、32×32 讀 1 段 32 個；每段都對齊 sector → 都是 **4 sectors/req**。
- Requests：naive 永遠 1,048,576（2 loads × 256 iterations × 2,048 warps）；tiled 少 TW 倍。

**每個 thread 的流量（÷ 65,536 threads）**
| Kernel | Block | Global 請求 | Shared 讀 | L1 sectors | L2 → L1 | DRAM |
|---|---|---|---|---|---|---|
| naive | 8×8 | 2048 B | 0 | 1280 | 212 | 14.6 |
| naive | 16×16 | 2048 | 0 | 1024 | 88 | 15.0 |
| naive | 32×32 | 2048 | 0 | 1280 | 64 | 13.7 |
| tiled | 8×8 | 256 | 2048 | 255 | 166 | 15.2 |
| tiled | 16×16 | 128 | 2048 | 128 | 89 | 14.9 |
| tiled | 32×32 | 64 | 2048 | 64 | 63 | 11.1 |
- 前兩欄是從程式推算，後三欄是 NCU 實測 ÷ 65,536（`l1tex__t_sectors_pipe_lsu_mem_global_op_ld.sum × 32`、`lts__t_sectors_srcunit_tex_op_read.sum × 32`、`dram__bytes_read.sum`）。
- naive 的 L1 hit 很高（block 內 warp 重複讀同一列 / 欄）；tiled 每個值每個 block 只讀一次 → L1 hit 低。
- L1 以下兩者流量差不多，因為 768 KiB 的資料整個放得進 4 MB L2。

**Discrepancies（L5 slide 28：Caches and stores beyond L1）**
- DRAM 讀 0.7–1.0 MB > 512 KiB input：NCU 預設 `--cache-control all` 每個 kernel 前清 cache；多出的部分可能是 DRAM 存取粒度。
- DRAM 寫只有 0–17 KB < 256 KiB output：L2 是 write-back，P 還沒被 evict。
- naive 16×16：L1 hit 把 67.1 MB 的 sector 流量降到 L2 → L1 約 5.8 MB。
- **Caches 不能取代 coalescing**：NCU 顯示 naive 16×16 每個 sector 只用到 18/32 bytes。
- 整體 L2 hit rate（`lts__t_sector_hit_rate`）含寫入，naive 8×8 出現 101.2% → 改用 read hit rate。

## Programming 2：Corner Turning（v1b）+ Transpose（Extra Credit）
- **transposeKernel**：32×32 tile、block 32×8、每個 thread 搬 4 個元素；`tile[32][33]` padding 避免 bank conflict；讀寫都 4 sectors/req、0 bank conflicts、3.1–4.2 µs。Mt 留在 GPU 上直接給 v1b 用。
- **v1b**：`ds_M[ty][tx] = Mt[(p*TW + ty)*W + by*TW + tx]` → 相鄰 thread 讀相鄰位址；tile 存成 `[k][row]`，計算時用 `ds_M[i][ty]`（transposed index）。只支援 W 是 TW 倍數。
- **計時**：QueryPerformanceCounter 包住 copy in → transpose → v1b → copy out，10 次平均（1 次 warm-up）。

**驗證**（combined tolerance：aTol = 1e-6、rTol = 1e-5）
- CPU vs v0 / v1 / v1b：max abs 7.63e-5、max rel 1.08e-6；v1 vs v1b：0 / 0；三種 block 都 **0 fails**。

| Block | v1 (µs) | v1b (µs) | Transpose (µs) | Sectors/req v1/v1b | Shared ld inst v1/v1b | Round trip (ms) |
|---|---|---|---|---|---|---|
| 8×8 | 57.73 | 67.94 | 4.22 | 3.99 / 3.98 | 655,360 / 1,048,576 | 0.682 |
| 16×16 | 40.29 | 50.34 | 3.30 | 3.99 / 3.99 | 655,360 / 1,048,576 | 0.638 |
| 32×32 | 42.27 | 52.22 | 3.14 | 4.00 / 4.00 | 655,360 / 1,048,576 | 0.640 |

**分析**
- v1 和 v1b 的 global load 都是 4 sectors/req：**v1 讀 row-major 的 M 本來就 coalesced**，corner turning 只有在 M 是 column-major 時才有用。
- v1b 慢 18–25%、shared load 指令多 60%、bank conflicts 都是 0。
  - v1 的 `ds_M[ty][i]` 連續 → 4 個 float 可以用一個 128-bit load：每 phase 1.25·TW 條 → 2048 × 256 × 1.25 = 655,360。
  - v1b 的 `ds_M[i][ty]` 間隔 TW → 每個元素一條 load：2·TW 條 → 2048 × 256 × 2 = 1,048,576。
  - 可以在 NCU 的 Source → SASS 搜尋 `LDS.128` / `LDS` 確認。
- Round trip 0.64–0.68 ms 幾乎都是 PCIe 傳輸；transpose 只多 3–4 µs。

## 踩過的坑
- NCU 存出來是 `.ncu-repz`，匯出 CSV 時 `-i` 的副檔名要一致。
- naive 是第一個跑的 kernel，時間含第一次載入 kernel 的開銷 → kernel 時間改用 NCU Duration。
- 用 NCU 跑時 hw4.csv 會記錄被 profiler 拉長的時間，不能拿來用。
- 驗證要用 **combined tolerance**（助教回饋），只用 relative 或 absolute 會在數值變大時太嚴或太鬆。
- 報告每句話要對照表格確認範圍和單位（例如 naive 的 DRAM 是 13.7–15.0 B，11.1 B 是 tiled 的）。
