# Lab 16 – memcached: Add `mult` and `div` Commands (design notes)

> **Context.** OSTEP project `initial-memcached`, a warm-up in reading a **real, large C code base**: add two text-protocol commands to memcached 1.6.17 that work like `incr`/`decr`. Per the plan, only the question and the design are recorded here (it needs the memcached source tarball, which can't be downloaded in this environment).

---

## 1. The assignment (the "question")
```
set x 0 3600 2      mult x 2       div x 2
10                  20             10
STORED
```
| Command | Semantics |
|---|---|
| `mult <key> <value>` | Like `incr`: parse the stored string as an unsigned 64-bit integer, **multiply** by value, store it back as a string, reply with the new value |
| `div <key> <value>` | Same with C integer **division** (`11 / 2 = 5`) |
| Errors | Same replies as `incr`/`decr`: `NOT_FOUND`, `CLIENT_ERROR invalid numeric delta argument`, `CLIENT_ERROR cannot increment or decrement non-numeric value`. Plus division by zero must not crash the server |

---

## 2. Understanding the `incr` path first
1. `grep -n "incr" *.c`. In 1.6.x the text protocol lives in `proto_text.c`. The command dispatcher matches the first token and calls `process_arithmetic_command(c, tokens, ntokens, incr)`, with `true` for `incr` and `false` for `decr`.
2. That function validates the key, parses the delta with `safe_strtoull`, then calls `add_delta(...)` → `do_add_delta(..., const bool incr, const int64_t delta, char *buf, ...)` in `memcached.c`.
3. `do_add_delta` reads the item's value, parses it, and does `value += delta` (or a `decr` clamped at 0). It writes the number back, in place if the new length fits, otherwise into a new item.

---

## 3. Design: generalise the boolean into an operation
| Step | Change |
|---|---|
| 1 | Introduce `enum delta_op { OP_INCR, OP_DECR, OP_MULT, OP_DIV };` (a header shared by the protocol and core files) |
| 2 | Change `do_add_delta(…, const bool incr, …)` and `add_delta` to take `enum delta_op op`. Update the existing callers (`incr` → `OP_INCR`, `decr` → `OP_DECR`, also in the binary protocol and other callers grep finds) |
| 3 | In the arithmetic switch: |
```c
switch (op) {
case OP_INCR: value += delta; break;
case OP_DECR: value = (delta > value) ? 0 : value - delta; break;   // existing clamp
case OP_MULT: value *= delta; break;                                // wraps like incr's 64-bit overflow
case OP_DIV:  if (delta == 0) return DELTA_DIV_ZERO;   /* new enum value in delta_result_type */
              value /= delta; break;
}
```
| Step | Change |
|---|---|
| 4 | In the text-command dispatcher, add `mult` and `div` next to `incr`/`decr`, calling `process_arithmetic_command(c, tokens, ntokens, OP_MULT/OP_DIV)` |
| 5 | Division by zero: reply with a clear `CLIENT_ERROR division by zero` instead of crashing (SIGFPE) |
| 6 | Stats: optionally count `mult_hits`/`div_hits` like `incr_hits` (not required) |

---

## 4. Test plan (telnet or `nc`)
```
set x 0 0 2 / 10      → STORED
mult x 2              → 20
div x 3               → 6         (integer division)
div x 0               → CLIENT_ERROR ...   (server keeps running)
mult missing 2        → NOT_FOUND
set s 0 0 3 / abc ; mult s 2 → CLIENT_ERROR cannot increment or decrement non-numeric value
incr / decr           → unchanged behaviour (regression check)
```
