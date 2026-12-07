# 02 各 Lab 重點筆記

每個主題分成三塊：**學什麼**、**歷年題目**、**前人的解題思路與技巧**。
技巧主要整理自 2024 Fall（BoooC，總排名 2/138）、2024 Spring（therealczr15、kevin861222）、2023 Fall（HsuChiChen）等人的 README，原始連結見 `04_資源索引.md`。

> 提醒：這些技巧是為了「在這門課的效能公式下拿高排名」，有些（例如拔 reset、靠測資砍 bit 數）不適合真的要下線的晶片。

---

## Lab01 組合電路（Cell-Based Design + Verilog Combinational）

**學什麼**
- 整個運算要在**一個 cycle 內**完成，cycle time 固定，效能只看 **Area**。
- critical path 太長時，DC 會換成速度快但面積大的 cell，所以「縮短 critical path」本身就是在省面積。

**歷年題目**：Supper MOSFET Calculator（算 6 組 MOS 的電流 / 轉導、排序、加權平均）、Code Calculator、Chinese Course、Snack Shopping Calculator、DRC Check 加速器（2025F）。

**技巧**
- 能查表就查表，例如 `mod 10` 直接用 LUT。
- 減法改成加補數常數，例如 5-bit 下 `-9` 改成 `+23`。
- 小規模排序（4～6 個數）可以不用 merge sort，直接把所有大小關係窮舉成比較式。
- `case(1'b1) // synopsys parallel_case`：等同 if-else 鏈，但告訴 DC 分支互斥，可以平行實現；前提是條件真的不會同時成立。
- 共用運算單元：把「選輸入」寫在加法器前面，而不是寫好幾個 `+` 指望 DC 幫你共用。
- 2025F 的 DRC Check：一個 cycle 內把 layout 轉成 grid，用差分 pass 加 popcount tree 做歸約。

---

## Lab02 循序電路（FSM + Sequential）

**學什麼**：FSM 設計、latency 與面積的取捨；效能通常是 `Area × Latency`。

**歷年題目**：String Match Engine、Digit Matching Machine、12-Queen、Calculation on the Coordinates（梯形渲染 / 圓與直線關係 / 多邊形面積）、Enigma Machine、Three-Inning Baseball Game、ISP（2025F）。

**技巧**
- 狀態轉換邏輯越簡單越好，能合併的狀態就合併。
- sequential block 把 `else x <= x;` 補滿，**多數情況**面積會比較小。
- 2025F ISP：重點是資料怎麼 streaming 出去、buffer 盡量縮小，乘法改成 shift-and-add。
- 2023F 座標題：1 cycle 輸出，減少除法器和乘法器數量（4→2、12→10）是主要優化方向。

---

## Lab03 Testbench 與 PATTERN（Verification & Simulation）

**學什麼**
- 自己寫 PATTERN：產生測資、送輸入、等 `out_valid`、比對答案、檢查各條 SPEC。
- 常搭配匯流排協定：AXI-Lite、SPI（AXI-SPI DataBridge），2025F 是 DRAM controller + AXI4。
- 這關通常 **PATTERN 本身就占大部分分數**（例：2023F testbench 60%、design 40%），助教會拿各種錯誤 design 來測你的 PATTERN 抓不抓得到。

**歷年題目**：Sudoku、Escape、Subway Surfers、AXI-SPI DataBridge（2023F、2024S）、Tetris（2024F）。

**PATTERN 標準結構**（各屆共通）
1. `reset_task`：拉 reset，檢查 reset 後所有輸出為 0。
2. `input_task`：在 negedge 送資料，送完把輸入設成 `'bx`（抓「沒看 in_valid 就讀輸入」的 bug）。
3. `wait_out_valid_task`：計算 latency，超過上限就 FAIL。
4. `check_ans_task`：`out_valid` 為高時逐筆比對 golden。
5. 常駐檢查：`in_valid` 與 `out_valid` 不能重疊；`out_valid` 為低時輸出必須為 0。
6. 全部通過呼叫 `YOU_PASS_task`。

**技巧**
- 規定一次只能顯示一個 SPEC FAIL 時，偵測到錯誤後不要再多跑幾個 cycle，否則可能連帶觸發其他 FAIL。
- 用 Python 產生 golden 存成 txt，PATTERN 用 `$fopen` / `$fscanf` 讀，最省時間。
- 2025F DRAM + AXI4 那關 1de 通過率只有約 27%，關鍵是面積和合成時間要壓得下來。

---

## Lab04 進階循序電路（STA + Pipeline + DesignWare IP）

**學什麼**：用 DesignWare 浮點 IP（`DW_fp_add`、`mult`、`div`、`exp`、`recip`、`cmp`）組 AI 運算；pipeline 切法；STA 基本觀念。

**歷年題目**：ANN、CNN（2022S、2024S、2024F）、Simple RNN、Siamese Neural Network（2023F）。

**技巧**
- 整學期最難 trade-off 的一關：硬體開多少、pipeline 切幾級，要先決定優化方向。多數情況**壓 latency 效益最大**。
- `fp_div` 面積和延遲最大，能用倒數（`recip`）乘法取代就取代；`div` 和 `exp` 一定要共用。
- 共用過度會讓 latency 變長，也要權衡。
- MAC 運算切 pipeline 能縮 critical path，但級數越多 latency 越長。
- latency 壓得很低時，資料排程會很不規則，可以用一個大 counter 針對每個 cycle 安排輸入。
- 「shift register + systolic array」是 CNN 題穩定的架構。
- 用別人的 PATTERN 也要自己逐條核對 SPEC（例如 `out_valid` 為 0 時輸出必須為 0），否則可能 2de。

---

## Lab05 Memory（Memory Compiler + SRAM + Lint）

**學什麼**：用 Memory Compiler 產生 SRAM macro、規劃 SRAM 讀寫時序、SuperLint / nLint 檢查 coding style。

**歷年題目**：Matrix Computation、Template Matching with Image Processing（2022S、2024F）、Matrix Multiplication to find Trace、Matrix Convolution + Max Pooling + Transposed Convolution（2023F、2024S）。

**為什麼重要**：**後面的 APR Lab 通常拿 Lab05 的電路來做**，這關寫得好，APR 那關也會好。

**技巧**
- 動手前先定好架構與 SRAM 規格（寬度、深度、顆數），之後想改幾乎要整個重寫。
- **SRAM 輸出一定要先接一級 register**，輸入最好也接，否則 APR 時容易出問題。
- 一次讀寬一點（例如 32-bit 而不是 8-bit）可以大幅減少 latency，但控制會變複雜。2024F 的人重寫成一次讀 32-bit 後，CT 從 9.1ns 降到 3.8ns，排名從 23 變 1。
- 用 Excel 先排好每個 cycle 的 SRAM 讀寫 schedule 再寫 RTL。
- 同樣容量，一顆大 SRAM 的面積比拆成多顆小的還小（例：一顆 192×32 小於三顆 64×32）。
- 能合併的運算就合併到最後一步（例如 flip / negative 併進最後的 convolution），省下大量 cycle。

---

## Lab06 Synthesis Methodology + Soft IP

**學什麼**：Design Compiler 合成流程與約束；寫可參數化的 soft IP（`parameter` + `generate`）。

**歷年題目**：CheckSum、RSA、Elliptic Curve Group Operation、Huffman Code Operation（2023F、2024S）、Matrix Determinant Calculator + Hamming Soft IP（2024F）。

**技巧**
- 寫 IP 時先固定 bit 數寫一版，跑通後再改成 parameter + generate。
- 先分析公式算出需要的 bit 數。
- 大乘法器可以拿來算小 bit 數的乘法，盡量共用；把共用的乘加器寫成 sub-module，確保 DC 真的有共用。
- 共用過度時輸入端的大 MUX 反而讓面積變大；有時多開幾個 bit 或加點看似無用的邏輯，面積反而變小（合成器的優化結果不一定直覺，要實測）。

---

## Online Test（上機考，限時約 3 小時）

**歷年題目**：CORDIC、三角形面積與角度、Train Departure、Infix→Prefix 轉換與求值（2024S，1de 通過率僅 2.36%）、Ramen。

**技巧**：只能用 Vim 或 Gedit。難度介於 Practice 和 Exercise 之間，關鍵是冷靜、先把功能做對。

---

## Midterm Project（DRAM + AXI4）

**學什麼**：用 AXI4 和 DRAM 溝通、處理長且不固定的 DRAM latency、自己設計 cache / buffer。

**歷年題目**：Time of Flight、GLCM、Maze Router Accelerator（2023F、2024S）、ISP（Auto Focus / Auto Exposure / 平均最大最小值，2024F）。

**技巧**
- DRAM latency 很長，所以要**盡量壓低 cycle time**，pipeline 能切就切，甚至 MUX 前後都切（大 MUX 的延遲可能比減法器還大）。
- 除法改成多個 cycle 連續減法，CT 更低、面積更小。
- 2024F ISP：Auto Focus 中間 6×6 資料用 shift register 存取；可以同時算兩種 mode 的結果存起來，遇到重複圖片直接輸出；辨識「整張圖必為全 0」直接輸出 0。
- 2024F 第二名的 ISP 做到 CT 2.4ns、latency 40303 cycles。

---

## Lab07 CDC（Cross Clock Domain + STA）

**學什麼**：多 clock domain 之間的同步：雙 flip-flop synchronizer、非同步 FIFO（gray code pointer）、Handshake synchronizer；用 JasperGold 驗 CDC。

**歷年題目**：CDC（2022S、2023S）、PRNG（2023F）、Matrix Multiplication with CDC（2024S）、Convolution with CDC（2024F）。

**技巧**
- 先完全搞懂助教提供的 FIFO 與 Handshake_syn 架構再動手。
- 資料進到 clk1 domain 時就可以開始往 clk2 傳，不必等全部收完；clk2 算完也立刻回傳，減少 latency。
- synchronizer 不要寫成大 FSM，每個訊號獨立控制比較簡單。
- JasperGold 跑很久不收斂，通常代表 synchronizer 寫法讓它在某段區間一直窮舉。

---

## Lab08 Low Power Design（Clock Gating）

**學什麼**：手動 clock gating、data gating；用 JasperGold 驗證有 / 無 clock gating 兩版電路等價（Sequential Equivalence Checking）。

**歷年題目**：Siamese Neural Network（2023S、2023F、2024S）、Self-Attention（2024F）。

**技巧**
- 先寫好、優化好「無 clock gating」版本，再改「有 clock gating」版本，因為 JasperGold 會驗兩版等價，先做 gating 再優化就得兩邊一起改。
- 一個 gated clock 只能驅動一組 register，要用 `generate` 產生多個 gated clock。
- 功耗降不到規定比例，通常是組合邏輯功耗太大，要再加 **data gating**（不運算時把運算單元的輸入拉成 0）。
- Self-Attention 有 ReLU，產生很多 0，可以做 zero gating：一邊是 0 時把另一邊也拉 0。
- clock gating 的條件要跟對應 always block 的 if-else 完全一致，否則 JasperGold 會跑不完。

---

## Lab09 SystemVerilog（Design）

**學什麼**：`always_comb` / `always_ff`、`typedef`、`struct`、`enum`、`interface`；跟 DRAM（AXI-like）互動。

**歷年題目**：Happy Farm、Pokemon、Online Shopping Platform、Tea House（2023F、2024S）、Stock Trading Program（2024F）。

**技巧**
- 寫 DRAM 時要等上一次的 write response 回來，才能發下一次讀取，否則讀寫位置會錯。
- DRAM latency 不固定，要用多組 latency 組合測試。
- 公式裡的除法如果只是拿來比大小，可以把比較的常數乘回去，省掉除法器。
- PATTERN 這關就先寫好（下一關要用），而且要包含 preliminary SPEC 檢查，例如 reset 後輸出不能是 unknown。

---

## Lab10 SystemVerilog（Verification）

**學什麼**：Checker、covergroup / coverpoint、assertion（SVA）、constrained random；目標是用最少的模擬時間達到所有 coverage 條件。

**技巧**
- 先算出達成所有 coverage 條件最少需要多少 cycle。
- 分析助教的 design 哪些 mode 最快，優先用那些 mode 衝 coverage。
- DRAM 初始資料也可以刻意設計，讓 coverage 收斂更快。
- 這關的 PATTERN 可以拿回去驗 Lab09 的 design。

---

## Formal Verification（Bonus 或獨立 Lab）

**學什麼**：用 Cadence JasperGold 寫 SVA property，證明 design 符合規格；部分學期用 ABVIP（Assertion-Based Verification IP）驗匯流排協定。

---

## APR I：From RTL to GDSII（Innovus）

**學什麼**：完整的 Innovus 流程：import design → floorplan（core utilization、SRAM 擺放）→ powerplan（power ring、stripe）→ placement → CTS → routing → ECO → filler → DRC / LVS → post-route setup / hold 分析。

**歷年題目**：通常拿 **Lab05 的電路**加上 IO PAD 做 APR（2023F、2024S、2024F），也出過 Systolic Array Matrix Multiplication。

**技巧**
- IO PAD 會吃掉大量時間：2024F 的實測是 input pad→core 約 0.9ns、core→output pad 約 1.9ns，加上 CTS 和 clk-to-q，CT 下限約 7.5ns。**合成時壓到 4ns 在 APR 會被拉回 7.5ns 以上**，所以要提早考慮。
- SRAM 盡量靠邊，chip 寬度對齊 SRAM 長度可以省面積。
- core / IO power pad 不要放太多，會把 chip 撐大。
- NanoRoute 的 iteration 調到 100 以上。
- 遇到 timing violation：先 ECO 三次；還不行就回 floorplan 重擺 SRAM / 改 utilization，或調整 PAD 位置，最後才放寬 cycle time。
- 加完 filler 後要重跑 DRC、LVS、post-route setup / hold。
- 04_MEM 要放齊**所有** memory 檔案（`.v / .db / .lib / .lef`，含 WC、BC、TC），少放一個就 2de。
- floorplan 之後的步驟可以寫成腳本，第二次之後快很多。

---

## APR II：IR-Drop Analysis（Things to do after layout）

**學什麼**：Power rail analysis、IR drop、電源網路設計。

**技巧**：power ring 多放幾圈、power stripe 放密一點、power pad 多放一點、chip 盡量做成正方形。這關通常沒有效能排名，照流程做、截圖記得包含自己的帳號即可。

---

## Final Project

**學什麼**：把整學期的東西串起來：RTL → 合成 → APR → post-sim，通常要用 DRAM + SRAM。

**歷年題目**：Customized ISA Processor（2023S）、Single-core CPU（2023F、2024S）、ISP + APR（2024F，延續 MP 多一個 mode）。

**技巧**
- CPU 題修過計算機組織會很有幫助（pipeline、hazard、cache）。
- CT 壓到 3ns 以下時，reg→output 路徑會因為 clock tree delay 變得很緊。可行解法：輸出端用較慢的 clock（做 CDC）、設定 multicycle path、讓 CTS 長 unbalanced tree、用 `update_io_latency` 讓 STA 考慮 IO 與 clock tree 的關係、手動調 clock tree buffer。
- CPU 的指定 register 不要和其他等價訊號對接，否則合成時會被優化掉變成 Z（syn.tcl 要有 don't touch）。
