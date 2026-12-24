# NAND FTL simulator

This is a user-space model of NAND flash and the flash translation layer that
turns it into a block device. The host writes a logical address. The FTL
chooses a physical page, and a later overwrite leaves the old page invalid
until garbage collection erases its block.

The program never talks to a real chip. It prints a table so the same
workload can be compared across placement policies: how many host writes
were accepted, how many NAND programs those writes caused, and how unevenly
the blocks were erased.

## What the model includes

- Pages are programmed in order inside a block. A page is programmed once
  between erases.
- An overwrite invalidates the previous page. The map points at the live one.
- Garbage collection copies pages that are still valid, then erases the
  victim block.
- One free block is reserved for collection. The host cannot take the last
  free block.
- A block retires when its erase count reaches endurance. Later writes can
  be rejected without losing data that was already accepted.

Policies:

| Policy | Free block | Extra work |
|---|---|---|
| `none` | lowest block index | none |
| `dynamic` | lowest erase count, then lowest index | none |
| `static` | same as `dynamic` | moves a cold block when the erase-count range is at least 20 |
| `hotcold` | same as `dynamic`, on a cold frontier and a hot frontier | an address moves to the hot frontier from its fourth accepted write |

Workloads:

| Workload | What it writes |
|---|---|
| `sequential` | every logical address, once per pass |
| `random` | `--writes` addresses drawn with the run seed |
| `hotcold` | about 90% of writes into the first tenth of the address space |

## Build

Needs CMake 3.20 or newer and a C++17 compiler. The Debug build turns on
warnings as errors and AddressSanitizer plus UndefinedBehaviorSanitizer.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
./build/ftl-tests
./build/ftl-sim
```

`ftl-tests` prints `all checks passed` and returns 0. `ftl-sim` prints the
table and returns 0.

## Flags

Defaults: `--policy all --workload all --writes 20000 --passes 1 --seed 1 --op 0.25 --endurance 10000`.

```
ftl-sim [--policy none|dynamic|static|hotcold|all]
        [--workload sequential|random|hotcold|all]
        [--writes N]
        [--passes N]
        [--seed S]
        [--op 0.25|0.125]
        [--endurance N]
```

`--writes` and `--seed` apply to `random` and `hotcold`. `--passes` applies
only to `sequential`. `--op 0.25` keeps 1536 logical pages. `--op 0.125`
keeps 1792. An unknown flag, a missing value, or a non-numeric argument
prints one line on stderr and exits with status 2.

Examples:

```
./build/ftl-sim --policy hotcold --workload hotcold
./build/ftl-sim --policy none --workload sequential --passes 2
./build/ftl-sim --op 0.125 --workload random --writes 20000
```

## Reading a row

```
policy    workload   accepted  rejected  programs  erases  waf    min  max  dead  time
none      sequential 1536      0         1536      0       1.000  0    0    0     30720
```

- `accepted` and `rejected` count host writes.
- `programs` counts NAND page programs, including copies made by collection.
- `erases` counts block erases.
- `waf` is write amplification: `programs / accepted`, with three digits
  after the decimal point.
- `min` and `max` are the lowest and highest erase counts, including blocks
  that were never erased.
- `dead` is the number of blocks that reached endurance and left the free
  pool.
- `time` adds 1 for a read, 20 for a program, and 200 for an erase.

On the default table, one sequential fill has `waf` 1.000 and no erases.
A hot/cold run with `hotcold` has lower amplification than `dynamic` and
`none`. On that same default run, `static` matches `dynamic`, because the
erase-count range stays below 20 and no cold block is moved.

## CI

GitHub Actions configures a Debug build, runs `ctest`, checks that the
default table has the locked header and 12 rows, and checks that a bad flag
exits with status 2.
