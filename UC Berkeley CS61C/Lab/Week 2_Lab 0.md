# Lab 0 — Intro, Setup
Due Thu 9/3/2026. Accounts, tools, SSH to the hive machines, Git workflow.
- Use the commands for **your OS only** (Ubuntu / macOS / Windows Git Bash); mixing them can break the install.
- Needs Java 16+ (Adoptium OpenJDK 17) for Venus and Logisim, Python 3.6+.

## Exercise 1 — Accessing Services
- Ed, Gradescope, PrairieLearn (homework), OH queue, Zoom (SSO `berkeley`), Gradar (link GitHub account; creates the lab repo).

## Exercise 2 — Installing Software
| OS | Key steps |
|---|---|
| Ubuntu | `sudo apt install curl git openjdk-17-jre openssh-client python3 python3-pip` |
| macOS | `xcode-select --install`; check `java -version` ≥ 16, `python3 --version` ≥ 3.6; Adoptium JDK 17 (aarch64 on Apple Silicon) |
| Windows | Git Bash (Windows console, not MinTTY) — use it instead of cmd / PowerShell |

## Exercise 3 — Hive Machines
- `hive1` … `hive15`: shared SSH servers with a shared file system (check Hivemind for load).
- First login: `ssh cs61c-???@hive2.cs.berkeley.edu` → `check-register`. Prompt should be red-yellow; else `/home/ff/cs61c/bin/fix-dotfiles`.
- `~/.ssh/config` shortcut so `ssh hive7` works; `ssh-copy-id hive3` for password-less login.
- ⚠️ CalVisitor Wi-Fi blocks SSH → use the campus VPN.

## Exercise 4 — GitHub SSH Keys
- Add the `.pub` key of **both** the laptop and the hive account to GitHub; test with `ssh -T git@github.com`.
- Private repos → always clone with the **SSH URL** (`git@github.com:…`), not HTTPS.

## Exercise 5 — Fun with Git
```bash
git config --global user.name  "..."
git config --global user.email "..."
git clone git@github.com:61c-student/fa26-lab-USERNAME.git labs
git remote add starter https://github.com/61c-teach/fa26-lab-starter.git
git pull starter main          # get new lab starter files later
```
**Q:** Fix FizzBuzz in `code.py` (edit only the `if`s), push → rejected → pull → merge conflict with "Oski's" commit.
**Ans:** Keep both changes: test **multiples of 15 first** ("fizzbuzz"), then 3, then 5. Remove every `<<<<<<<` / `=======` / `>>>>>>>` marker, `git add`, `git commit`, `git push`.
- If pull asks how to reconcile: `git config --global pull.rebase false` (merge).
- On the laptop: run `bash gen-debug.sh`, commit `debug.txt`. In `tools/`: `bash download_tools.sh`, check `java -jar logisim-evolution.jar` opens.

## Handy Reference
| Tool | Must-know |
|---|---|
| vim | `i` insert, `Esc`, `:w`, `:q`, `:wq`, `:q!`, `/text`, `:set nu` |
| tmux | `tmux new`, `Ctrl-b d` detach, `tmux attach -t 0` |
| scp | `scp -r folder hive3:~/` |
| system | `lscpu`, `lsmem`, `htop` |
