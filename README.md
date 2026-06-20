# CPU Microarchitecture Simulator

ARM-inspired out-of-order CPU simulator in C++ with:
- superscalar front-end
- branch prediction
- register renaming
- reorder buffer
- issue queue and heterogeneous execution units
- L1/L2/DRAM memory hierarchy
- benchmark automation and metric export

## Build

### Default

```bash
cmake -S . -B build
cmake --build build -j4
```

### If the Apple command-line toolchain is missing standard C++ headers

This workspace currently builds cleanly with Homebrew GCC:

```bash
cmake -S . -B build -DCMAKE_CXX_COMPILER=/opt/homebrew/bin/g++-15
cmake --build build -j4
```

## Run

```bash
./build/cpu_microarch --program programs/smoke.asm
```

Example with stats and trace output:

```bash
./build/cpu_microarch \
  --program benchmarks/matrix_mul/matrix_mul.asm \
  --mode ooo \
  --predictor gshare \
  --stats output/stats/matrix_mul_ooo.json \
  --trace output/traces/matrix_mul_ooo.trace
```

## Test

```bash
ctest --test-dir build --output-on-failure
```

The formal suite covers:
- parser and label resolution
- branch predictor state transitions
- cache warmup/hit behavior
- arithmetic execution in both modes
- branch loop correctness in both modes
- store/load round-trip correctness in both modes
- a bundled benchmark smoke check

## Assembly Format

Supported directives:
- `.name <name>`
- `.reg Rn <value>`
- `.mem <address> <value>`

Supported instructions:
- `NOP`
- `ADD rd, rs1, rs2`
- `ADDI rd, rs1, imm`
- `SUB rd, rs1, rs2`
- `MUL rd, rs1, rs2`
- `DIV rd, rs1, rs2`
- `LOAD rd, [rs1 + imm]`
- `STORE rs2, [rs1 + imm]`
- `BEQ rs1, rs2, label`
- `BNE rs1, rs2, label`
- `BLT rs1, rs2, label`
- `JMP label`
- `HALT`

## Benchmarks

Run all included benchmarks in both baseline and out-of-order modes:

```bash
python3 scripts/run_benchmarks.py --binary build/cpu_microarch
```

Compare results:

```bash
python3 scripts/compare_configs.py output/stats
```

Generate plots if `matplotlib` is available:

```bash
python3 scripts/plot_metrics.py output/stats output/plots
```
