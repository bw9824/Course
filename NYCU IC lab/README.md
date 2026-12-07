# 交大 IClab（積體電路設計實驗）自學整理

> 整理日期：2026-12-06
> 資料來源：歷屆修課學生公開在 GitHub、HackMD、Medium 的心得與程式（2021 Spring ～ 2025 Fall）
> 用途：準備 UW EE 525（Digital VLSI: Gates to Systems），以及數位 IC / RTL 設計面試

---

## 這門課是什麼

| 項目 | 內容 |
|---|---|
| 課名 | 積體電路設計實驗 Integrated Circuit Design Laboratory（俗稱 IClab） |
| 開課 | 陽明交大 電子研究所，永久課號 EEIE30041（舊 IEE5712） |
| 授課 | 李鎮宜教授（少數學期為張錫嘉教授）；實際上課多由助教講解 |
| 製程 / 工具 | UMC 0.18 µm（U18）、VCS、Verdi/nWave、Design Compiler、PrimeTime、SuperLint/nLint、Memory Compiler、JasperGold、Innovus |
| 規模 | 12～13 個每週 Lab + 期中 / 期末 Project + 上機考（OT）+ 期中 / 期末筆試 + Bonus |
| 名聲 | 交大「王牌課」，以作業量極大、PPA 排名競爭著稱 |

### 評分機制（各屆大致相同）

- 每週三公布 Lab，**隔週一中午前**通過所有測資算 **1de**；週三中午前算 **2de**，分數打 **7 折**；學期末還有 3de（通過約給 40 分）。
- Lab 分數 = **功能正確 70 分** + **效能排名 30 分**（第一名 30、最後一名 0，線性遞減）。
- 效能公式每個 Lab 不同，常見：`Area`、`Area × Latency`、`Area × Latency × CycleTime`、`Area² × Latency × CT`。
- 前兩個 Lab 有助教給的 PATTERN，之後通常要自己寫 testbench（PATTERN）。
- 配分範例（2024 Fall）：Lab01–12 各 5%、Bonus 3%、OT 5%、MP 10%、FP 10%、期中 / 期末筆試各 8%。

### 每個 Lab 的標準資料夾（設計流程）

```
00_TESTBED   TESTBED.v、PATTERN.v、測資（input/output txt）
01_RTL       RTL 模擬（VCS）＋ Verdi 看波形
02_SYN       邏輯合成（Design Compiler, syn.tcl），產生 netlist 與 SDF；08_check 檢查 latch
03_GATE      Gate-level simulation（帶 SDF 延遲）
04_MEM       Memory Compiler 產生的 SRAM（.v/.db/.lib/.lef，含 WC/BC/TC）
05_APR       Innovus 自動佈局繞線（floorplan → powerplan → place → CTS → route）
06_POST      Post-layout simulation
09_SUBMIT    打包繳交
```

這個流程跟 UW EE 525 的 Hammer flow（`make syn` → `make par` → `make drc/lvs` → `sim-par`）是同一件事，只是工具不同（DC vs. Genus）。

---

## 本資料夾的檔案

| 檔案 | 內容 |
|---|---|
| [01_課程架構與歷年題目.md](01_課程架構與歷年題目.md) | 每週授課主題，以及 2021S～2025F 七屆的 Lab 題目對照表 |
| [02_各Lab重點筆記.md](02_各Lab重點筆記.md) | 以 Lab 主題分類：學什麼、歷年題目、前人的解題思路與優化技巧 |
| [03_設計技巧與除錯.md](03_設計技巧與除錯.md) | RTL / 合成 / Gate-sim / SRAM / APR / CDC / Low-power 的通用技巧，以及 03 gate-sim 出錯的排查 |
| [04_資源索引.md](04_資源索引.md) | 歷屆 GitHub repo、HackMD、Medium 筆記連結，以及每個 repo 適合看什麼 |
| [05_在家自學路線.md](05_在家自學路線.md) | 沒有學校 EDA 授權時，用開源工具練這些 Lab 的方法，以及跟 UW EE 525 的對應 |
| `clone_repos.ps1` | 一鍵把推薦的 repo clone 到 `repos\` 子資料夾（PowerShell） |

### 關於講義與題目 PDF

歷屆學生的 repo 裡大多附了講義和 Lab spec 的 PDF，但**多數有密碼保護**（老師不希望外流）。這份整理沒有複製任何 PDF，只摘要學生公開的心得與技巧並附上連結。執行 `clone_repos.ps1` 可以拿到各 repo 原始內容。

---

## 建議閱讀順序

1. 先看 `01`，了解一學期的主題順序。
2. 挑一屆當主線（推薦 **2024 Fall / BoooC**：每個 Lab 都有詳細 README、Tips 與效能數據）。
3. 每做一個 Lab 前看 `02` 對應段落，做完再看 `03` 的通用技巧。
4. 用 `05` 的開源工具流程實際寫 RTL + PATTERN。
