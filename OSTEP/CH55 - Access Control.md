# Access Control

> Context: CH54 established **who** is asking. Securing a request then has two steps: (1) decide whether it fits the policy — **access control** — and (2) perform it or block it. Running example: a process owned by user X calls `open("/var/foo", read+write)` → trap → the OS decides. Crux: how does the OS decide whether a particular request, from a particular process, for a particular user, at a particular moment, should be granted — and what information encodes the policy?

## 1. Important Aspects of the Access Control Problem
| Term | Meaning |
|---|---|
| **Subject** | Who requests access (user / process) |
| **Object** | What is accessed (file, device) |
| **Access** | Mode of interaction (read, write, execute) |
| **Authorization** | Deciding whether a subject may perform an access on an object |
| **Reference monitor** | The code that makes every access decision — must be **correct** and **efficient** |
- **Complete mediation** (CH53) conflicts with efficiency → balance cost vs security.
- Cut overhead by giving subjects objects that **inherently belong to them**: own address space (hardware page-table bits enforce R/W/X — the OS doesn't check each access); virtualized devices (one grant, then direct use, e.g., a GPU). But the OS must still protect the virtualization mechanism itself — the problem moves down a level.
- Two general approaches; in both, the check happens **after the trap, before access**, and failure → the call returns early with an error.

![OSTEP_CH55_acl_vs_capability|750](Picture/OSTEP_CH55_acl_vs_capability.png)

## 2. Access Control Lists (ACLs) — the "bouncer with a guest list"
- **One ACL per object** (keeps lists short, checks fast — vs one giant global table).
- `open()`: find the process owner in the PCB → fetch the file's ACL (file **metadata**) → look up the user → is the requested mode allowed? (e.g., X may read but not write).
- ACLs encode slowly-changing policy → **persistent**, on disk; good placement = inside data already read during file access → the **inode**.
- Problem: list size — most files are used by an owner and a few friends, some (executables, fonts, configs) by everyone.

### UNIX nine bits
```
-rwxr-x---      owner | group | other   ×   r w x
```
- Three modes (read, write, execute) × three categories: **owner** (ID in the inode), one **group** (ID in the inode), **everyone else** (no storage needed) → **9 bits** in the inode. Checks are simple bit logic: no search, no extra disk reads.
- ❌ Can't express complex sharing (Windows has richer ACLs; POSIX mostly still uses the 9 bits).

| ACL pros | ACL cons |
|---|---|
| Easy to see **who** can access an object (read its ACL) | Hard to find **everything** a principal can access (check every ACL) |
| Easy to change access (edit one list) | Placement and long lists need care |
| Access info lives with the object (good for distributed systems, performance) | Distributed: identities must be consistent — the same username on two sites may not be the same principal |

> 💡 **Name spaces**: on one machine names are unique (`/etc/passwd` means one thing). Across machines: ignore it (separate spaces, like PIDs), a **central authority** approves names (roughly AFS), or **partition** the space so each participant names within its own part (the Web, IPv4). No universal answer.

## 3. Capabilities — the "keys or tickets"
- A process holds a set of **capabilities**; each grants specific access to an object (Dennis & van Horn; the **Hydra** OS used them as its core mechanism).
- Pure capability system: no ACLs at all — the capability set **is** the policy. (Linux and Windows don't work this way.)
- Problem: capabilities are just **bits**:
  - Anyone can fabricate bits → must be **unforgeable**.
  - Bits can be copied freely → access is hard to **revoke** (copies may be stored elsewhere); easy with ACLs (edit the list).
  - Processes could pass copies via IPC → the OS must mediate transfers.
- Fix: processes never hold raw capabilities; the OS keeps them in **protected kernel memory** (a per-process list off the PCB); to give one to another process, ask the OS (which applies policy).
- A user may have thousands → persist them safely and load as needed; deciding which capabilities a new process gets is nontrivial.
- Alternative: **cryptographic capabilities** (long, unguessable, user-held) → distributed systems (CH56–57).

| Capability pros | Capability cons |
|---|---|
| Easy to list everything a principal can access | Hard to find everyone who can access one object |
| Cheap checks (in memory, can point at the resource) | Managing short, manageable capability lists is less developed than UNIX ACLs |
| Easy to give a child a **subset** of privileges (X and Y, not Z) | Preventing **forgery** is challenging |

### Real systems: a hybrid (Linux)
- `open()` checks the **ACL once** → on success the OS attaches a capability-like structure (the fd's entry, with read/write rights) to the PCB.
- Later `read()`/`write()` only check that structure — no ACL lookup. `close()` removes it; reopening needs a new ACL check.
- Gets cheap capability-style checks + easy ACL-style policy management, and no capabilities for objects never used.

## 4. Mandatory and Discretionary Access Control
| | Who decides | Example |
|---|---|---|
| **DAC** (discretionary) | The **owner** decides who gets access | Normal user files |
| **MAC** (mandatory) | An **authority** sets rules owners **can't override** | Military: someone who may read Top Secret material can't pass it on, even in a derived report |
- Independent of ACLs vs capabilities. A MAC system may include DAC elements that **further restrict** access but never loosen mandated controls. The OS must enforce MAC (e.g., Loscocco's MAC-enabled Linux → **SELinux**); organizations serious about MAC also punish violations.

## 5. Practicalities of Access Control Mechanisms
- Most systems expose ACL-style controls with DAC.
- Nobody sets permissions on millions of files by hand → **defaults**: creation calls (e.g., `open()` mode bits) set initial permissions; **`umask()`** masks out bits for every file a process creates. Users rarely change defaults → **good defaults matter**.

> 💡 **The Android access control model**: each **app** runs under its own generated Linux UID → apps are isolated from each other and from the owner. Developers declare **permissions** the app needs; users see them at install time (grant, or don't install). **Permission labels** (set at design time, applied at install) resemble capabilities and are a form of MAC. Weakness: users grant permissions without understanding them.

### Roles: RBAC (Ferraiolo & Kuhn, 1992)
- Organizations assign privileges by **role** (doctors vs pharmacists); people are assigned to roles.
- Change a role's permissions → everyone in it updates (e.g., all programmers get a new library). Promotion = remove old roles, add new ones → supports **least privilege**.
- Unlike simple groups: a user may hold several disjoint roles but **activate one at a time** (a manager switching to the programmer role to test code can't read performance reviews in that role); switching may need re-authentication and drops the previous role's privileges.
- **Type enforcement**: finer rules attached to objects via a **security context** (a "Salesperson" may add purchase records but not restocking records).
- Minimal RBAC on UNIX/Linux: ACLs + groups.

### Privilege escalation
- **setuid** programs run with the **owner's** privileges (often root) for the duration of their execution. A carefully written one does a narrow set of operations — but many security holes came from badly written setuid programs.
- **`sudo`** (CH54): designated users run specific commands as another identity after re-authenticating (e.g., run `install` as `Programmer`); secure only if **who may run what as whom** is configured carefully.
- RBAC needs MAC: without it, a user acting as Programmer could change file permissions so non-programmers can run the install command.

> ⚠️ **Privilege escalation considered dangerous**: an attacker who compromises a low-privilege process first looks for a way up — the ultimate goal is the **superuser (root)**, who can read or alter anything, reconfigure the system, even replace the OS. Treat every path to root with great caution.

## 6. Summary
| | ACLs | Capabilities |
|---|---|---|
| Stored with | The **object** | The **subject** (process) |
| Who can access X? | Easy | Hard |
| What can P access? | Hard | Easy |
| Revocation | Easy | Hard |
| Where seen | User-visible (file permissions) | Often below the user's view (fds) |
- Access control can be discretionary, mandatory, or both; RBAC and type enforcement help express specific policies.
- A perfect mechanism only enforces the policy it is **given** — real failures usually come from **poorly designed policies**, not faulty mechanisms.
