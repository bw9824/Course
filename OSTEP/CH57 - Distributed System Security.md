# Distributed System Security

> Context: CH53–56 secured a single machine. An OS controls only **its own** machine, so distributed systems add two problems: (1) **remote partners** may not enforce our policies or may be impersonators, and (2) the **network** is controlled by no one we trust — adversaries can **forge, copy, replay, alter, destroy, or delay** messages. Main tool: **cryptography** — via vetted standard protocols (TLS, SSH), not home-made ones. Crux: how to secure a system spanning multiple machines, which tools help, and where must we be careful?

## 1. The Role of Authentication
- We usually can't verify that a remote partner follows our policies (disk encryption, key wiping, file permissions) → we must **trust** it, like a friend with a key to our home, backed by **detection and compensation** (notice misbehavior, adjust trust, act).
- **Authentication** makes sure bits really come from the claimed sender. Over a network it's based on what you know:
| Credential | Best fit |
|---|---|
| **Password** (salted hash on the checking side) | **Many clients → one server** (logging in to Amazon) |
| **Private key** (only the remote machine has it; check with its public key) | **One server → many clients** (a site proving itself to users) |
- Passwords must be **encrypted in transit** (shared symmetric key, or the partner's public key). Smart cards, biometrics are less common remotely.

> ⚠️ Secure networking doesn't protect against a **compromised partner**: an authenticated, encrypted attack is still an attack.

## 2. Public Key Authentication: Certificates
![OSTEP_CH57_certs_tls|800](Picture/OSTEP_CH57_certs_tls.png)
- A public key needn't be secret, but you must be sure **whose** it is.
- **Certificate**: owner's identity + public key + expiration date + other data, **signed** by a trusted third party:
  - Signer: hash the contents, encrypt the hash with the signer's **private** key → signature.
  - Verifier: recompute the hash, decrypt the signature with the signer's **public** key, compare.
- **Certificate Authorities (CAs)**: companies that verify identity before signing. Example: Frobazz Inc. buys a certificate from AcmeSign, which hashes Frobazz's name and public key and signs it; customers verify with AcmeSign's public key.
  - The CA isn't involved in verification; verify once, then store the key; no need to trust Frobazz until the certificate checks out.
- **Bootstrapping**: you need some trusted public key first → browsers ship with **several hundred** CA keys preinstalled.
- Anyone can create a certificate; trust depends on trusting the **issuer**. Standard: **X.509** (PGP is another tool). For a small fixed set of machines, distribute keys by hand and skip certificates.
- **Replay attacks** (resending an old valid encrypted message) are defeated by putting unique info in each message.
- Public key ops are expensive → use them only to **bootstrap**, then switch to **symmetric** keys (as TLS does).
- A certificate proves who **owns** a key, not that the sender **holds** the private key → a separate challenge is needed.

## 3. Password Authentication for Distributed Systems
- Send user ID + password **encrypted** (server's public key, or a TLS session key). Password rules from CH54 still apply.
- A successful check only authenticates **one message**; later messages must be tied to that identity → **SSL/TLS** sessions.

## 4. SSL/TLS
- A cryptographic layer between the application and an ordinary socket, on both ends.
- **SSL is insecure — don't use it.** Use **TLS 1.3** (current as of 2020); earlier TLS versions had flaws too. ("SSL" is still common shorthand.)
- Setup is complex (many ciphers, key exchanges, authentication methods supported — 50+ combinations).
| Step | What happens |
|---|---|
| 1 | Negotiate a **cipher suite**, e.g., RSA-2048 (asymmetric), Diffie-Hellman (key establishment), SHA-3 (integrity), AES-256 (bulk) |
| 2 | Server presents its **certificate** (client authentication optional) |
| 3 | **Diffie-Hellman** creates a **fresh symmetric key**, signed with the server's private key |
| 4 | Bulk data encrypted with that symmetric key |
- A **new symmetric key per connection**, even to the same partner. Asymmetric keys for authentication, symmetric keys for bulk data.
- Usually only the **server** is authenticated at the TLS level; the client logs in later with a password over the encrypted channel → servers with public content can serve anonymous clients safely.

### Diffie-Hellman key exchange
```
public:  large prime n, primitive root g
Alice:   secret x  →  sends X = g^x mod n
Bob:     secret y  →  sends Y = g^y mod n
Alice:   Y^x mod n = g^(xy) mod n  =  Bob: X^y mod n   ← shared secret
```
- An eavesdropper sees g, n, X, Y but must solve a **discrete logarithm** (infeasible for primes of ~600 digits).
- ❌ **No authentication** → a **man-in-the-middle** (Mallory) substitutes his own values and shares a key with each side. Fix: authenticate the exchange (signatures + certificates).

> 💡 When you hear of an SSL/TLS vulnerability, first ask: **protocol** flaw (affects every compliant implementation) or **implementation** flaw (e.g., **Heartbleed** — OpenSSL only)?

## 5. Other Authentication Approaches
| Approach | Idea | Caveat |
|---|---|---|
| **Web cookies** | After a password login, the server issues a cookie — a cryptographic capability only it can create; the browser returns it automatically | Convenience vs security: anyone using the same browser can use it; designers choose how often to re-authenticate |
| **Challenge/response** | Server sends a fresh random challenge; client returns a value computed from the challenge and a shared secret (often a hash) | Needs pre-arranged secrets (software or hardware token); recorded responses are useless, no encryption needed |
| **Authentication servers** | A third party both sides trust vouches for identity (**Kerberos**) | Certificates/CAs are the **offline** version; online servers can revoke access immediately |

## 6. Some Higher-Level Tools
### HTTPS
- HTTP (no security of its own) over TLS; TLS authenticates the server via its certificate and sets up a session key.
- Lesson: **reuse** a well-vetted transport security tool instead of building a new one.
- A valid certificate only shows a CA once vouched for a key — not that the site is good, the key is still secret, or the CA uncompromised.
- **Downgrade risk**: servers used to fall back to plain HTTP → **HSTS** (HTTP Strict Transport Security): insist on HTTPS, refuse clients that can't (used by Google; not yet universal as of 2020).
- HTTPS for non-web traffic works but is inefficient (ASCII, heavy headers) → raw TLS or SSH may be better.

### SSH (Secure Shell)
- Originally a secure remote shell; now general secure remote interaction: command lines, X Windows, **TCP port forwarding**.
- Features: user authentication, shared key establishment, integrity checks, negotiated ciphers. Servers authenticated by **public key**; clients often by password (also keys, Kerberos).
- Separate implementation from TLS → a flaw in one doesn't imply a flaw in the other.
- **First connection**: no trusted server key yet → MITM possible. SSH warns when a server's key changes — but users usually click "yes".

> 💡 Folk wisdom: users ignore security warnings → warnings give less protection than you'd hope.

## 7. Summary
| Need | Tool |
|---|---|
| Know a public key's owner | **X.509 certificates** signed by CAs |
| Secure a socket | **TLS** (asymmetric to authenticate + DH key exchange, symmetric for bulk data) |
| Authenticate humans | **Passwords** over an encrypted channel; cookies afterwards |
| Remote login / tunnels | **SSH** |
- Authenticate and encrypt every message; DH key exchange must be authenticated; don't build your own crypto. Even with strong tools, what remote sites do with your requests and data is beyond your OS's control.
