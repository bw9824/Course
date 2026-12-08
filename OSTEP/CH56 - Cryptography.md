# Protecting Information With Cryptography

> Context: Authentication and access control (CH54–55) only work on resources the OS **controls** — its own hardware, through its own interfaces. Data on other machines, on removed disks, or **in transit** is outside that control. Idea: prepare data in advance so that a party who gets it can't **understand** it (secrecy) and can't alter it in a controlled way (integrity). Crux: how can cryptography protect data the OS can't control — what are the tools, their proper use, and their limits? Cryptography is powerful but **expensive** and **easy to misuse**.

## 1. Cryptography Basics
- We are **users** of cryptography, not designers — rely on expert-built tools with well-defined interfaces.
```
C = E(P, K)        (Eq 56.1)   plaintext P + key K → ciphertext C
P = D(C, K)        (Eq 56.2)   decryption
```
| Term | Meaning |
|---|---|
| **Plaintext (P)** | Original data |
| **Ciphertext (C)** | Protected form |
| **Cipher / algorithm** | The transformation, combined with a **key (K)** |
- Example of a (very weak) cipher — Caesar shift: "Transfer $100 to my savings account" → "Sqzmredq #099 sn lx rzuhmfr zbbntms."
- Requirements: encryption is **deterministic** (same P, K → same C); recovering P from C **without K** must be computationally infeasible.
- **Ciphers are public; security depends entirely on the secrecy of the key.**

> ⚠️ **Developing your own ciphers: don't do it.** Even top experts produce flawed ciphers; amateur ciphers get broken as soon as they protect anything valuable.

![OSTEP_CH56_crypto|750](Picture/OSTEP_CH56_crypto.png)

## 2. Symmetric Cryptography
- The **same key** encrypts and decrypts. Recommended: **AES** (standard, heavily studied).
- **Integrity**: tampered ciphertext decrypts to garbage; add a **hash** of the plaintext to detect tampering reliably.
- **Authentication**: if only you and Remzi know K, a message that decrypts correctly came from Remzi.
- Problem: **key distribution** — giving one shared key to hundreds of millions of users (e.g., Microsoft's customers) is impractical and insecure.

## 3. Public Key Cryptography
- Two different keys (Eqs 56.3, 56.4): a **private key** (kept secret by its owner) and a **public key** (widely distributed).
| Goal | How |
|---|---|
| **Authentication / signing** | Encrypt with your **private** key → anyone decrypts with your public key and knows only you could have produced it (e.g., software updates) |
| **Secrecy** | Encrypt with the recipient's **public** key → only their private key decrypts |
| Both | Alice signs with **her private** key, then encrypts with **Bob's public** key; Bob decrypts with his private key, then verifies with Alice's public key (two key pairs) |
- ❌ **Hundreds of times slower** than symmetric → use selectively.
- ❌ **Key distribution** still hard: if Eve convinces Bob that her public key is Alice's, the scheme collapses (solutions: certificates, CH57).
- Everything depends on keeping the **private key** secret (history: Diffie, public key crypto).

## 4. Cryptographic Hashes
```
S = H(P)           (Eq 56.5)   no key
```
| Property | Meaning |
|---|---|
| **Collision resistant** | Infeasible to find two inputs with the same hash |
| **Avalanche** | Any change to the input changes the output unpredictably |
| **One-way** | Infeasible to infer properties of the input from the hash |
- Integrity check: hash the data, **encrypt only the hash**, send both; receiver decrypts the hash, rehashes the data, compares. (Unencrypted, an attacker could change the message and recompute the hash.)
- Ordinary hash functions have exploitable collisions → use a **cryptographic** hash.
- Uses: **salted password** storage (CH54), detecting file changes (**Tripwire**), **proof of work** (find an input with a particular hash → spam prevention, blockchains).
- Recommended: **SHA-3**. Standards age: **SHA-1 was broken in 2017**.

## 5. Cracking Cryptography
- Modern standard algorithms have **no known practical attacks** without the key → systems fail through **software flaws** or **key mismanagement**:
  - Secret keys shared inside software distributed to many people; keys sent in plaintext; keys chosen from a reduced space.
  - **Heartbleed**: an OpenSSL bug leaked keys from server memory (an estimated quarter to half of HTTPS sites affected).
- **Brute force**: AES keys are ≥ **128 bits** → ~**2^127** guesses on average. A flaw restricting choices to 32 options makes it trivial.

> 💡 **Selecting keys**: choose keys **randomly** (a deterministic method lets attackers recover all keys). Get randomness by **entropy gathering** (e.g., low-order bits of timings); on Linux read **`/dev/random`**. **Perfect forward secrecy**: compromising one key doesn't reveal others.

| Failure | What happened |
|---|---|
| **WEP** (802.11) | Flawed key generation/distribution → keys recovered in about a minute of eavesdropping → replaced by WPA, WPA2, WPA3 |
| Early **Netscape** | Keys seeded from predictable values (time of day, PID) → guessable in about 30 s |
| Embedded devices (2016) | ~**4.5 million** devices shared the **same private key** → crypto as "window dressing" |
- Public keys are long (2K–4K bits) because the pair must be mathematically related (not fully random); the size makes deriving the private key take "eventually" a very long time.
- Cracking usually means **learning the key**.

## 6. Cryptography and Operating Systems
- The OS can access everything on its machine — including any key stored there.
| | Consequence |
|---|---|
| You **don't trust** the OS | It can copy the key → crypto doesn't help |
| You **trust** the OS | No need to hide data from it |
- E.g., giving a cloud provider plaintext and asking it to encrypt it also gives it the key.
- Still useful: OS trusted **now** but maybe compromised later → encrypt, keep keys off the machine, decrypt rarely, discard plaintext and keys quickly. And:
  - **One-way** encryption (hashing) for passwords (a compromised OS can still capture passwords as they're typed).
  - **Data in transit** between machines (intermediate nodes lack the key).
  - **At-rest** encryption for hardware accessed outside the OS.
- **Security enclaves**: hardware that limits even the OS's access to protected information.

## 7. At-Rest Data Encryption
- Encrypt data on disk/flash; must decrypt before computing on it (or use **homomorphic encryption**).
- Granularity: records, blocks, files, whole file systems; done by apps, libraries, file systems, or device drivers.

### Full Disk Encryption (FDE)
- Encrypts (almost) the whole device, in hardware or software (Windows **BitLocker**, Apple **FileVault**). User supplies a passphrase/key at boot; data encrypted on write, decrypted on read; stays decrypted in memory until reboot. Overhead: a few percent for disk-heavy loads; hardware FDE runs at full drive speed.
| FDE protects against | FDE does NOT protect against |
|---|---|
| **Physical theft / resale** of the drive — another OS can't read the raw blocks without the key, even ignoring the old access control | Users with legitimate access but wrong permissions (they get the key too), app flaws (**buffer overflows**, **SQL injection**), **dishonest admins**, **OS flaws** |
- Other uses: **archives** (encrypt at creation; lose the key = lose the data), encrypt **before** uploading to cloud storage, app-level encryption (encrypted email).
- **Password vault (key ring)**: passwords per site stored encrypted; the vault key is not stored — derived from a passphrase, kept in RAM briefly. Usability vs security trade-off (same as single sign-on and unattended terminals).

## 8. Cryptographic Capabilities
- Make capabilities (CH55) **unforgeable** so users can hold them: a trusted entity creates an encrypted/signed structure listing allowed access; the resource controller checks it **without an ACL**.
| Version | How |
|---|---|
| Symmetric | Creator and checker share a key (same system, or fully trusted with controlled key distribution) |
| Public key | Creator signs with its **private** key; the resource manager verifies with the **public** key → creator and checker need not be co-located. Keys embedded in widely distributed software should be assumed **public** |
- Can carry expiration time, identity, permissions; can be bound to an IP address to limit copying. Must be long enough that guessing is infeasible (ratio of invalid to valid patterns ~10^15).

## 9. Summary
| Category | Keys | Use |
|---|---|---|
| **Symmetric** ciphers | One shared secret key | Bulk encryption (fast) |
| **Asymmetric** (public key) ciphers | Public/private pair | Authentication, key exchange, signatures |
| **Cryptographic hashes** | None, not reversible | Integrity, password storage |
- OS use cases: data sent to other machines, storage accessed without the OS.
- Ciphers are public; protection depends **entirely on key secrecy** → store keys in as **few places**, for as **short a time**, available to as **few parties** as possible.
