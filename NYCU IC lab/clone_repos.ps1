# clone_repos.ps1
# 把歷屆 NYCU IClab 學生公開的 GitHub repo clone 下來（只抓最新一版，--depth 1）。
#
# 用法（在 PowerShell 中）：
#   cd "C:\Users\brian\OneDrive\Desktop\Github\Course\NYCU IC lab"
#   .\clone_repos.ps1              # 只抓推薦的 5 個（約 1.5 GB）
#   .\clone_repos.ps1 -All         # 全部 12 個（約 3 GB）
#   .\clone_repos.ps1 -Target "D:\iclab_repos"   # 改放到其他位置
#
# 注意：
#   1. 需要先安裝 Git（https://git-scm.com）。
#   2. 這個資料夾在 OneDrive 裡，幾 GB 的 repo 會全部上傳同步。
#      如果不想佔 OneDrive 空間，請用 -Target 指到 OneDrive 以外的位置。
#   3. 若出現「無法載入，因為這個系統上已停用指令碼執行」，先執行：
#      Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass

param(
    [switch]$All,
    [string]$Target = (Join-Path $PSScriptRoot "repos")
)

# 推薦先看的（對應 README.md 第 4 節標 ★ 的）
$recommended = @(
    "BoooC/NYCU_ICLAB_2024_FALL",              # 2024 Fall：每個 Lab 有 Tips 與效能數據
    "kevin861222/NYCU-ICLAB-2024-Spring",      # 2024 Spring：最完整的修課指南
    "therealczr15/NYCU_ICLAB_2024S",           # 2024 Spring：Code / Spec / Pattern 分開
    "HsuChiChen/nycu-iclab-2023-fall",         # 2023 Fall：每個 Lab 的規格與版本迭代紀錄
    "hankshyu/ICLab-2023"                      # 2023 Spring：課程介紹、考古題
)

# 其他
$others = @(
    "kevin861222/NYCU-ICLAB-2024-Autumn",      # 2024 Fall：Final Project ISP 思路
    "supojui/NYCU-ICLAB-2023-FALL",            # 2023 Fall：修課心得
    "NCTUTHEBEST/ICLAB_2023_FALL",             # 2023 Fall：各 Lab 難度評分
    "ericlee310quark/Spring_2023_NYCU_ICLAB",  # 2023 Spring：Practice + Exercise
    "SkylerYCW/NCTU_2022_Spring_ICLab",        # 2022 Spring
    "mirkat1206/2021_Spring_NCTU_ICLAB",       # 2021 Spring：搭配 Medium 筆記
    "kerryliukk/NTHU-ICLAB"                    # 清大 EE4292 ICLab（參考）
)

$repos = if ($All) { $recommended + $others } else { $recommended }

if (-not (Get-Command git -ErrorAction SilentlyContinue)) {
    Write-Error "找不到 git，請先安裝 Git for Windows：https://git-scm.com"
    exit 1
}

New-Item -ItemType Directory -Force -Path $Target | Out-Null
Write-Host "下載位置：$Target" -ForegroundColor Cyan

foreach ($r in $repos) {
    $name = $r -replace "/", "__"
    $dest = Join-Path $Target $name
    if (Test-Path $dest) {
        Write-Host "[略過] $r 已存在" -ForegroundColor Yellow
        continue
    }
    Write-Host "[下載] $r" -ForegroundColor Green
    git clone --depth 1 "https://github.com/$r.git" "$dest"
}

Write-Host "完成。" -ForegroundColor Cyan
