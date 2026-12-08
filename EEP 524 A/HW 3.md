# HW 3 - Occupancy、Warp Divergence、Tiled MMULT 任意大小、NCU Roofline

> 截止：11/6（五）11:59 PM。繳交：PDF、hw3.cu、check_Cuda_Status.h、17 個 .ncu-repz 的 zip。

## 選擇題 / 計算題

| 題 | 答案 | 重點 |
|---|---|---|
| 1 | **C. 512 threads/block** | SM 上限 1536 threads、4 blocks。128/256 → 被 4 blocks 卡在 512/1024；**512 × 3 = 1536** 剛好滿；1024 只能放 1 個 |
| 2 | **C. 2048** | ceil(2000/512) = 4 blocks → 4 × 512 = 2048 threads |
| 3 | **A. 1** | 只有 threads 1984–2015 這個 warp 跨過 i < 2000 邊界（16 做事、16 不做）；最後一個 warp（2016–2047）全部超出 → 不 diverge |
| 4 | **五個都可以** | 上限 64 blocks、2048 threads/SM |
| 5 | 見下表 | |

**Problem 4**
| | Blocks | Threads/block | Total | Occupancy |
|---|---|---|---|---|
| A. 8 × 128 | 8 | 128 | 1024 | 50% |
| B. 16 × 64 | 16 | 64 | 1024 | 50% |
| C. 32 × 32 | 32 | 32 | 1024 | 50% |
| D. 64 × 32 | 64 | 32 | 2048 | 100% |
| E. 32 × 64 | 32 | 64 | 2048 | 100% |

**Problem 5**（2048 threads、32 blocks、65,536 registers / SM）
| | 結果 | 原因 |
|---|---|---|
| A. 128 threads, 30 regs | **100%** | 16 blocks < 32；2048 × 30 = 61,440 ≤ 65,536 |
| B. 32 threads, 29 regs | **50%**（block 數限制） | 要 64 blocks 才滿，但上限 32 → 1024 threads |
| C. 256 threads, 34 regs | **87.5%**（register 限制） | 每 block 256 × 34 = 8,704 regs → 只放得下 7 blocks = 1792 threads |

## Analysis：N tile 的 divergence（100×100、16×16 tile）
- 7 × 7 blocks，每 block 8 warps，7 個 phase，**每個 warp 跨 2 列 tile**。

| 類型 | Divergent / 總 warp-phase | 說明 |
|---|---|---|
| Type 1（非最右欄的 42 blocks） | **0 / 2,352** | 最後一個 phase 只有前 4 列有效 = 剛好 2 個完整 warp → 不 diverge |
| Type 2（最右欄 7 blocks） | **350 / 392** | 只有 tx 0–3 能讀到 col 96–99：前 6 phase 每個 warp 都 diverge（7×8×6 = 336），最後 phase 只有前 2 warp 有效（+14） |
| **合計** | **350 / 2,744 = 12.76%** | |
- 和 M tile 的結果（Lecture 4）一樣是 12.76%，但 diverge 的位置不同。
- **Q1**：矩陣是 TILE_WIDTH 的倍數 → 完全不 diverge；否則只有邊緣 tile 會 diverge，矩陣越大比例越小。1000×1000 只有約 **1.6%**。
- **Q2**：每 phase 每個 thread 讀 2 個 float（8 B），做 TW 次 FMA（2·TW FLOPs）→ **AI ≈ TW/4**：TW=8 → 2、16 → 4、32 → 8（naive 是 0.25）。TW 最大 32（1024 threads/block）。

## Programming 1：Control Divergence
- `branchKernel`：if/else 兩條路（FMA loop vs sqrtf loop）。
- `nestedBranchKernel`：一個 warp 分成 8、4、4、16 lanes 四組。
- Mode 0 用 **warp index** 當分支條件 → 整個 warp 走同一條路；Mode 1 用 **thread index** → warp 內分岔。兩種 mode 每條路的 thread 總數相同。
- Grid：4,194,304 threads = 16,384 blocks × 256（約 102 waves），每條路 64 次迴圈。

| NCU 指標 | Single 無 div | Single div | Nested 無 div | Nested div |
|---|---|---|---|---|
| Duration (µs) | 343.97 | 606.14 (**+76%**) | 472.29 | 1380.45 (**+192%**) |
| Achieved occupancy | 78.21% | 94.64% | 74.33% | 96.63% |
| Active threads / warp | 32 | **16.32** | 32 | **9.64** |
| Divergent branch targets | 0 | 131,072 | 0 | 393,216 |
| Executed instructions | 63.1M | 123.7M (+96%) | 81.5M | 270.4M (+232%) |

**NCU 怎麼看出 divergence**
- **Occupancy 看不出來**：divergent 版的 achieved occupancy 反而比較高（warp 留在 SM 比較久，只是有用的工作變少）。
- **Warp State Statistics**：**average active threads per warp** 從 32 掉到 16.32 / 9.64，最明顯。
- **Source Counters**：divergent branch targets 從 0 變成 131,072 / 393,216。
- 時間和指令數都上升，因為 warp 要依序執行每一條路。

## Programming 2：MMULT 各版本
- CPU reference（i-k-j、double 累加）、v0 naive、**v1 tiled `template<int TW>`**。
- Tiled 支援**長方形矩陣**（J×K · K×L）與不是 TW 倍數的大小：
  - 共 ceil(K/TW) 個 phase；超出範圍的 input **載入 0**。
  - 兩個 `__syncthreads()` 都放在 if **外面**。
  - 只有 `Row < J && Col < L` 的 thread 寫 output。

**驗證**（max |Pcpu − Pgpu| / Pcpu，tolerance 1e-3）
| P 大小, K | CPU vs naive | CPU vs tiled | naive vs tiled |
|---|---|---|---|
| 100×100, 100 | 5.50e-07 | 5.50e-07 | 0 |
| 1000×1000, 1000 | 2.02e-06 | 2.02e-06 | 0 |
| 2000×3000, 2500 | 4.04e-06 | 4.04e-06 | 0 |
- ⚠️ 助教回饋：之後要用 lecture 的 **combined tolerance**：`|cpu − gpu| ≤ max(aTol, rTol × max(|cpu|, |gpu|))`（FP32：rTol = 1e-5、aTol = 1e-6）。HW3 這種只看相對誤差的寫法這次不扣分，HW4 起會扣。

**Occupancy 與 block size（T4）**
| Block | Threads / warps | Blocks/SM | Limiter | Theor. occ. | Theor. AI |
|---|---|---|---|---|---|
| 8×8 | 64 / 2 | 16 | block slots | 100% | 2 |
| 12×12 | 144 / 5 | 6 | warp slots | 93.75% | 3 |
| 16×16 | 256 / 8 | 4 | threads | 100% | 4 |
| 32×32 | 1024 / 32 | 1 | threads | 100% | 8 |
- naive 52 regs/thread、tiled 37–42 → register 不是限制（滿載上限 64）。

**主要結果**
| 大小 | 最快 | 時間 | GFLOP/s |
|---|---|---|---|
| 100×100 | tiled 16×16 | 6.98 µs | 287 |
| 1000×1000 | tiled 32×32 | 2.091 ms | 956 |
| 2000×3000, K=2500 | tiled 32×32 | **30.73 ms** | **976**（比最好的 naive 快 1.34×） |
- **100×100**：grid 不到一個 wave，每個 kernel 都 7–11 µs。8×8~16×16 的 achieved occupancy 只有 24–31%；tiled 32×32 雖然 99.5% 卻最慢（只有 16 個 block 分給 40 個 SM，padding 讓運算量變成約 2.1 倍）。
- **1000×1000**：L2 hit rate 78–98%，有幾個點的 DRAM AI 落在 ridge 右邊，但都沒接近 compute roof。
- **2000×3000**：tiled 32×32 只需約 3.1 GB DRAM 流量，naive 8×8 約 27 GB。
- **沒有任何 kernel 是 compute-bound**；NCU roofline 用實測 SM clock（1.09–1.48 GHz）→ ridge 約 16–24。

**`--fmad=false`**（2000×3000、tiled 32×32）
- FFMA → FMUL + FADD：時間 30.73 → 30.84 ms（**+0.3%**），GFLOP/s 976 → 973，指令數 **+33%**，AI 不變。

## 踩過的坑
- **LNK2005 main 重複定義**：VS 範本的 `kernel.cu` 沒移除 → 移除後 Rebuild。
- **NCU LaunchFailed**（mm2000_32 tiled）：instrumented pass 跑太久觸發 TDR → 加 `-f` 重跑，或用較少的 `--section`。
- 匯出 CSV：`ncu -i file.ncu-repz --page raw --csv > file.csv`（副檔名要寫對）。
- Roofline 截圖要加 baseline 才能比較；NCU 要用**系統管理員**身分執行。
