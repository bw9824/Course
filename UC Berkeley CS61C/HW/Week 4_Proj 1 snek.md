# Project 1 — snek (C)
Due Sun 9/20/2026, on the hive, solo or pair. Edit only `game.c`, `snake.c`, `custom_tests.c`. Notes: [Week 2](../Week%202.md), [Week 3](../Week%203.md) · Lab: [Lab 1](../Lab/Week%203_Lab%201.md), [Lab 2](../Lab/Week%204_Lab%202.md).
- ⚠️ The **provenance log** (`.provenance/`, `.provenance-manifest`) must be in the repo — missing it costs −100.

## 1. Game Rules
- Board = rows of characters, walls `#` around, rows can have **different lengths**.
- Every step each live snake moves 1 cell in its head's direction. Head into a wall or any snake → dies, head becomes `x`. Head into fruit `*` → grows by 1 and a new fruit appears.
- Snakes are numbered by **tail position** (top-to-bottom, then left-to-right); numbers never change.

| Char | Meaning |
|---|---|
| `#` | wall |
| ` ` | empty |
| `*` | fruit |
| `w a s d` | **tail** (up / left / down / right) |
| `^ < v >` | **body** |
| `W A S D` | **head** |
| `x` | dead head |
```
####################
#                  #
# d>D    *         #      tail at (2,2), head at (2,4), fruit at (2,9)
#                  #
...
```

## 2. Data Structures (`game.h`, don't modify)
```c
typedef struct {
    unsigned int tail_row, tail_col;
    unsigned int head_row, head_col;
    bool live;
} snake_t;

typedef struct {
    unsigned int num_rows;
    char **board;          // each row: heap string ending in '\n' + '\0'
    unsigned int num_snakes;
    snake_t *snakes;
} game_t;
```

## 3. Tasks
| # | Function | What it does / key point |
|---|---|---|
| 1 | `create_default_game()` | hard-code the 18 × 20 default board; everything on the **heap** |
| 2 | `free_game(game)` | free every row, then `board`, then `snakes`, then the struct (`make valgrind-test-free-game`) |
| 3 | `print_board(game, fp)` | `fprintf` each row |
| 4.1 | `is_tail`, `is_head`, `is_snake`, `body_to_tail`, `head_to_body`, `get_next_row`, `get_next_col` | char classification + direction (`get_next_row`: `v s S` → +1, `^ w W` → −1) — write your own tests in `custom_tests.c` (graded against buggy versions!) |
| 4.2 | `next_square(game, snum)` | the char the head will move into; **no side effects** |
| 4.3 | `update_head(game, snum)` | old head → body char, new head char in the next cell, update `head_row/col` |
| 4.4 | `update_tail(game, snum)` | blank the old tail, next body cell → tail char, update `tail_row/col` |
| 4.5 | `update_game(game, add_food)` | for each live snake: wall/snake → die (`x`); fruit → `update_head` only (grow) + `add_food`; else head + tail |
| 5.1 | `read_line(fp)` | read **one whole line** of unknown length with `fgets` + `realloc`; `NULL` on EOF/error |
| 5.2 | `load_board(fp)` | build `game_t` row by row; `num_snakes = 0`, `snakes = NULL` |
| 6.1 | `find_head(game, snum)` | walk from the tail following each body char's direction until a head char |
| 6.2 | `initialize_snakes(game)` | scan for tails, allocate `snakes`, fill tail + `find_head`, `live = true` |
| 7 | `main` in `snake.c` | parse `-i FILE` / `--stdin`, `-o FILE`; load → initialize → one `update_game` → save → free; missing input file → return −1 |

## 4. Key Implementation Points
- **`read_line` must work on `stdin`**: no `fseek`/rewind/reopen. Grow the buffer: `fgets` a chunk; if the chunk didn't end in `'\n'`, `realloc` bigger and `fgets` the rest. Don't over-allocate (memory is checked).
```c
char *read_line(FILE *fp) {
    size_t cap = 16, len = 0;
    char *buf = malloc(cap);
    if (!buf) return NULL;
    while (fgets(buf + len, cap - len, fp)) {
        len += strlen(buf + len);
        if (len > 0 && buf[len - 1] == '\n') return realloc(buf, len + 1);  // shrink to fit
        cap *= 2;
        char *tmp = realloc(buf, cap);
        if (!tmp) { free(buf); return NULL; }
        buf = tmp;
    }
    if (len == 0) { free(buf); return NULL; }   // EOF before any data
    return buf;
}
```
- Every board row must stay a valid C string ending in `'\n'`.
- Growing = move the head but **not** the tail.

## 5. Testing
| Command | Tests |
|---|---|
| `make unit-tests && ./unit-tests` | tasks 1–6 |
| `make custom-tests && ./custom-tests` | your helper tests |
| `make run-integration-tests` | task 7 end-to-end (01-simple … 21-bigL) |
| `./snake -i tests/X-in.snk -o tests/X-out.snk` + `diff` with `X-ref.snk` | one case |
| `cgdb --args ./snake -i …` then `p print_board(game, stdout)` | debug |
| `valgrind ./snake -i …` | leaks / invalid access |
| `make interactive-snake && ./interactive-snake -d 0.5` | play with `wasd` |
