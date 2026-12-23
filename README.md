# NAND FTL simulator

`ftl-sim` prints a table of placement policies and workloads. Each row shows
how many host writes were accepted, how many NAND programs those writes
caused, and how unevenly the blocks were erased.

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
./build/ftl-sim
```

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

`--passes` affects only `sequential`. An unknown flag or a non-numeric
argument exits with status 2.

## Reading a row

`waf` is write amplification: `programs / accepted`, printed with three
digits after the decimal point. `min` and `max` are the lowest and highest
block erase counts. `dead` is the number of blocks that reached endurance
and left the free pool.

The rules for the simulator are in `PLAN.md`.
