# NAND FTL Simulator

[![CI](https://github.com/Lazzar19/nand-ftl/actions/workflows/ci.yml/badge.svg)](https://github.com/Lazzar19/nand-ftl/actions/workflows/ci.yml)

A user-space C++17 simulator of NAND flash and the flash translation layer (FTL) that exposes it as a logical block device. It compares block-placement and wear-leveling policies on identical workloads by reporting accepted writes, write amplification factor (WAF), erase-count spread, block retirement, and simulated time.

*Status: in progress — core NAND/FTL model, four policies, CLI table, tests, and CI are implemented.*

## Quick start

Requires CMake 3.20+ and a C++17 compiler. Configuring without `-DCMAKE_BUILD_TYPE` defaults to `Debug`, which enables `-Wall -Wextra -Wpedantic -Werror` along with AddressSanitizer and UndefinedBehaviorSanitizer. `Release` keeps `-Werror` without sanitizers.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
./build/ftl-tests
./build/ftl-sim
```

`ftl-tests` prints `all checks passed` and exits `0`. `ftl-sim` prints the comparison table and exits `0`.

## Sample output & takeaways

Running `./build/ftl-sim` with default settings (`64` blocks × `32` pages/block, `--op 0.25`, `20000` writes for `random`/`hotcold`, `1` pass for `sequential`, `--seed 1`, `--endurance 10000`) produces:

```text
policy    workload   accepted  rejected  programs  erases  waf    min  max  dead  time
none  sequential  1536  0  1536  0  1.000  0  0  0  30720
none  random  20000  0  39481  1171  1.974  15  21  0  1023820
none  hotcold  20000  0  29175  849  1.459  9  22  0  753300
dynamic  sequential  1536  0  1536  0  1.000  0  0  0  30720
dynamic  random  20000  0  39481  1171  1.974  15  21  0  1023820
dynamic  hotcold  20000  0  29116  847  1.456  7  20  0  751720
static  sequential  1536  0  1536  0  1.000  0  0  0  30720
static  random  20000  0  39481  1171  1.974  15  21  0  1023820
static  hotcold  20000  0  29116  847  1.456  7  20  0  751720
hotcold  sequential  1536  0  1536  0  1.000  0  0  0  30720
hotcold  random  20000  0  40473  1202  2.024  14  23  0  1049860
hotcold  hotcold  20000  0  21701  616  1.085  1  32  0  557220
```

Key takeaways from the default run:

- **Sequential fill** has `waf` `1.000` and `0` erases across all policies.
- **Hot/cold separation** cuts `waf` on the `hotcold` workload from `1.456` (`dynamic`) down to `1.085`, at the cost of a wider erase-count spread (`1..32` vs. `7..20`) and slightly worse `waf` on uniform `random` (`2.024` vs. `1.974`).
- **Static wear leveling** matches `dynamic` here because the erase-count range stays below the migration threshold (`20`).
- **Lower over-provisioning** hurts random writes sharply: running `./build/ftl-sim --op 0.125 --workload random --writes 20000` raises `dynamic` `waf` from `1.974` to `3.449` (`hotcold`: `3.640`).

## CLI flags

The CLI simulates a fixed `64`-block device with `32` pages per block (`2048` physical pages).

Defaults: `--policy all --workload all --writes 20000 --passes 1 --seed 1 --op 0.25 --endurance 10000`.

```text
ftl-sim [--policy none|dynamic|static|hotcold|all]
        [--workload sequential|random|hotcold|all]
        [--writes N]
        [--passes N]
        [--seed S]
        [--op 0.25|0.125]
        [--endurance N]
```

- `--op 0.25` exposes `1536` logical pages (1/4 over-provisioning); `--op 0.125` exposes `1792` (1/8 over-provisioning).
- `--writes` and `--seed` apply to `random` and `hotcold`; `--passes` applies only to `sequential`. Irrelevant flags for the selected workload are ignored.
- Integer arguments must be in `0..1000000000`, and `--endurance` must be at least `1`. Passing `--writes 0` or `--passes 0` succeeds and outputs an all-zero row (`waf` `0.000`).
- An unknown flag, missing value, unknown `--policy`/`--workload`/`--op` value, non-numeric or out-of-range integer, or `--endurance 0` prints a one-line message to `stderr` and exits with status `2`. There is no `--help` / `-h` flag.

Examples:

```bash
./build/ftl-sim --policy hotcold --workload hotcold
./build/ftl-sim --policy none --workload sequential --passes 2
./build/ftl-sim --op 0.125 --workload random --writes 20000
```

## Reading a row

Data rows separate values with two spaces (`"  "`):

- `accepted`, `rejected`: host write counts.
- `programs`: NAND page programs, including valid-page copies during garbage collection and static wear-leveling migrations.
- `erases`: NAND block erases.
- `waf`: write amplification (`programs / accepted`, formatted to 3 decimal places; `0.000` when `accepted == 0`).
- `min`, `max`: lowest and highest block erase counts across the entire device, including blocks with `0` erases and retired blocks.
- `dead`: blocks whose erase count reached `endurance` during an erase and were retired instead of returning to the free pool.
- `time`: simulated time units (`1` per read, `20` per program, `200` per erase). Because `ftl-sim` only issues writes, CLI runs have `0` reads and `time = programs * 20 + erases * 200`.

`RunStats` also records `reads` and `migrations`, which are exposed through the C++ library API and verified by tests, though omitted from the CLI table.

## Model & policies

### Core rules & invariants

- **Sequential in-block programming:** pages inside a block are programmed strictly in order (`0..pages_per_block - 1`), once per erase cycle, with no holes.
- **Out-of-place updates:** overwriting an LBA programs a new physical page, invalidates the previous one, and updates the LBA-to-physical map.
- **Greedy garbage collection:** GC selects the closed, non-retired block with the most invalid pages, copies its remaining valid pages, and erases it. Erasing a block that still contains a valid page is forbidden.
- **GC reserve:** one free block (`kGcReserveBlocks = 1`) is reserved for collection and cannot be opened directly for host writes.
- **Retirement:** when a block's erase count reaches `endurance`, it is retired and never returns to the free pool.

### Policies

A *frontier* is an active open block currently being written sequentially.

| Policy | Free-block choice | Extra behavior |
|---|---|---|
| `none` | Lowest block index | None |
| `dynamic` | Lowest erase count, then lowest index | None |
| `static` | Same as `dynamic` | Before a host write, if `max_erase - min_erase >= 20`, migrates valid pages from the closed, non-retired block with the lowest erase count (below `max_erase`) into the cold frontier and erases it |
| `hotcold` | Same as `dynamic`, across separate cold and hot frontiers | A host write routes an LBA to the hot frontier starting from its 4th accepted write (`heat + 1 >= 4`); GC copies do not increment heat, so an LBA with 3 writes stays cold if moved by GC |

### Workloads

| Workload | Pattern |
|---|---|
| `sequential` | Writes every logical address `0..logical - 1`, once per `--passes` |
| `random` | `--writes` uniform random LBAs from `std::mt19937(seed)` |
| `hotcold` | `--writes` LBAs from `std::mt19937(seed)`: 9/10 probability into the hot region (`[0, logical / 10)`: `153` LBAs at `--op 0.25`, `179` at `--op 0.125`), 1/10 into the rest |

## Architecture

The core simulator builds as a static library (`ftl`) linked by both the CLI (`ftl-sim`) and the test suite (`ftl-tests`):

```text
include/ftl/
  types.hpp       # PageState, EraseResult, Phys
  geometry.hpp    # Device geometry and over-provisioning validation
  nand.hpp        # Low-level NAND block/page state machine and counters
  ftl.hpp         # FTL mapping, GC, policies, and RunStats
  workload.hpp    # Workload generators and default constants
  report.hpp      # Table header and row formatting
src/
  nand.cpp        # NAND operations, invariants, and time accounting
  ftl.cpp         # Placement policies, greedy GC, and static migration
  workload.cpp    # sequential, random_writes, hot_cold
  report.cpp      # Report formatting
  main.cpp        # CLI argument parser and runner (ftl-sim)
tests/
  test_nand.cpp   # NAND rules, free pool, retirement, counters
  test_ftl.cpp    # Mapping, GC victim selection, short-life rejection
  test_policies.cpp # Policy invariants and comparison inequalities
```

## Known limitations

- **Low `--endurance` on the CLI's default `64×32` geometry:** block retirement and write rejection without data loss are verified on an `8×4` geometry in `tests/test_ftl.cpp`, but very low `--endurance` values (such as `3..10`) on the CLI's `64×32` geometry can currently hang on `random`/`hotcold` workloads or abort under `--policy hotcold --workload hotcold` during GC slot checks.
- **Model scope:** simulation only (no hardware or kernel block device I/O), pages store only their LBA (no user payload), single-threaded, no ECC/OOB/bad-block tables, no power-loss recovery, and no read workloads in the CLI.

## CI

GitHub Actions (`.github/workflows/ci.yml`) runs on every push and pull request on `ubuntu-latest`: configures a `Debug` build (with `-Werror`, ASan, and UBSan), builds the project, runs `ctest`, verifies that `./build/ftl-sim` prints the exact header and 12 data rows, and checks that an invalid flag exits with status `2` and a single line on `stderr`.