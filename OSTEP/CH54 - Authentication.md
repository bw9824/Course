# Authentication

> Context: Access decisions (CH53, CH55) depend on **who is asking**. Crux: how do we securely identify processes, make sure new processes get the right identity, and prevent malicious changes to identity? For human users: authenticate by **what you know**, **what you have**, or **what you are**.

## 1. Terms
| Term | Meaning |
|---|---|
| **Principal** | Security-meaningful entity that can request resources: a user, a group, a complex software system |
| **Agent** | The **process** making a request on behalf of a principal |
| **Object** | The requested resource (file, IPC channel, ...) |
| **Credential** | OS-kept data recording an access decision for reuse (e.g., page tables — no check per memory access) |
- Identity types: **user**, **group of users**, or the **program** being run (Android grants privileges per app).
- Misidentifying a process can cause real harm. OSes usually trust an authentication for the **whole lifetime** of a process → get it right the first time.

## 2. Attaching Identities to Processes
- **A child inherits its parent's identity**: on `fork()` the OS copies the identity from the parent's PCB to the child's.
- One identity for everything can't express different privileges → **multi-user** systems assign identities per human user; each user's shell / window manager carries that identity and passes it to children.
- **Login bootstrap**: the OS authenticates the user, then (since it can edit its own data structures) sets the owner of that user's first process.

## 3. How to Authenticate Users?
| Category | Examples | Historical example |
|---|---|---|
| **What you know** | Passwords, PINs | Roman military watchwords |
| **What you have** | ID cards, hardware tokens | A letter of recommendation (Celer) |
| **What you are** | Biometrics | The Gileadites' "shibboleth" pronunciation test |
- The OS must (1) reject unauthorized people and (2) determine **which** authorized user is present.

## 4. Authentication by What You Know: Passwords
- Since **CTSS** (MIT, early 1960s). Security depends on: others not **knowing** it, not **guessing** it, and the user remembering it without writing it down.
- Leaks: the user reveals it, or the **system's stored copy** leaks (first known leak: 1962).

![OSTEP_CH54_salted_password|800](Picture/OSTEP_CH54_salted_password.png)

### Store hashes, not passwords
- Store a **cryptographic hash** of the password; at login, hash the attempt and compare. The system never needs the plaintext.
- A stolen hash doesn't help directly: hashing the hash doesn't match. Use a well-studied hash (**SHA-3**, the current US standard).

### Guessing
| Password | Guesses needed |
|---|---|
| 1 bit | 50/50 on the first try, certain on the second |
| 8 bits | 256 possibilities → ~**128** guesses on average |
- Longer passwords with more character variety resist guessing.
- **Dictionary attacks**: try likely passwords first (names, words, "123456") → cracked about **90%** of a typical site's passwords in one study.
- Online defenses: lock the account after too many failures, or better, **slow down** checks after a few wrong guesses. No system should allow ~15,000 guesses without a correct one.

### Salting (Morris & Thompson, 1979)
```
on set:   salt = random 32- or 64-bit value
          store (salt, H(salt || password))
on login: compute H(salt || typed) and compare
```
- Precomputed dictionary tables become infeasible: every salt value needs its own table (a 32-bit salt → **2^32** versions of each dictionary word); the attacker must hash each guess with each account's salt.

> 💡 **Avoid storing secrets**: store them only if needed, hashed if possible, in as few places as possible — don't forget logs, backups, editor temp files. Never embed secrets in executables.

> 💡 **Password vaults**: an encrypted file of passwords unlocked by one master password. Cloud vaults that receive plaintext passwords are riskier. Vaults don't fix weak passwords.

### Linux login procedure
1. A privileged login process prompts for the **username** (echoed) and the **password** (not echoed).
2. Look up the username in the password file — absent → reject; otherwise get UID, GID, shell, home directory, and the **salted hash**.
3. Hash salt + typed password and compare.
4. Match → `fork()`, set the child's user and group IDs, change to the home directory, `exec()` the shell.
- Linux doesn't say whether the **username or the password** was wrong → attackers can't learn valid usernames.

## 5. Authentication by What You Have
| Mechanism | Notes |
|---|---|
| Special readers (ATM cards) | Hardware checks possession directly |
| **USB hardware tokens** ("dongles") | The OS detects the device directly |
| **Display tokens** | Show a code the user types; codes must **change frequently** (every few seconds or per attempt), otherwise copying the value turns "have" into "know" |
| **SMS codes** | Academically weak (lost phones, misdirected texts), practically reasonable; NIST's 2016 draft deprecated SMS 2FA in some cases → what works today may not work tomorrow |
- Weakness: lost, stolen, or forgotten device → combine with a password (**multi-factor**: e.g., ATM card + PIN).

## 6. Authentication by What You Are: Biometrics
- Fingerprints, faces, eyes, typing patterns. Matching is **approximate** (lighting, pose, hair...) → extract features and compare with a tolerance.
| Error | Meaning |
|---|---|
| **False negative** | A legitimate user is rejected |
| **False positive** | An impostor is accepted |
- Tuning trades one against the other; **crossover error rate** (where they're equal) is a common accuracy measure.
- Threshold depends on the application: a **phone** favors fewer false negatives (don't lock out the owner); a **bank vault** favors fewer false positives.
- Needs special hardware; **remote** biometric data can be fabricated → scan on hardware attached to the verifying machine. (Gummy fingers fooled commercial fingerprint readers.)
- No mechanism is perfect → pick mechanisms suited to the environment and **combine** them.

## 7. Authenticating Non-Humans
- Web servers, smart light bulbs: no logged-in human → create **system users** (e.g., `webserver`, `lightbulb`) and run processes under them. Others must not be able to create processes with that identity.
| Way to start such a process | |
|---|---|
| Password for the non-human account | Admin logs in as it |
| A privileged user creates processes for another user | |
| A process changes its own owner after starting | |
| Temporary identity change (remember the original) | e.g., setuid (CH55) |
- **`sudo`**: trusted admins start processes as another identity using **their own** credentials: `sudo -u webserver apache2`; children inherit `webserver`.

> 💡 **Other possibilities**: **location** (the DMV clerk is trusted because of where they stand — hard to get in computers) and **behavior** (typing rhythm, command timing — often used to confirm membership in a class of well-behaved users).

### Groups
- **Groups** (e.g., admins allowed to start the web server) are principals too. Membership can be stored per process or looked up from the user identity (more flexible). Linux and Windows support groups — a second route to access, with benefits and dangers.

## 8. Summary
- Policies need each process's identity. The chain starts with a boot-time login process; after login, processes **inherit** identities; secure mechanisms change identities when needed.
- Authenticate by **know / have / are**; **multi-factor** authentication requires evidence from more than one category.
