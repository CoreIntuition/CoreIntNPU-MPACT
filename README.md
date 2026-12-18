# CoreInt NPU MPACT Instruction Simulator

This project provides the functional instruction-set simulator for **CoreInt NPU**
based on [MPACT-Sim](https://github.com/google/mpact-sim) and
[MPACT-RiscV](https://github.com/google/mpact-riscv), supporting RISC-V RV32IMFV
plus CoreInt NPU vector and matrix (Zvt / M4) extensions.

## Project Structure

```
sim/           CoreInt NPU ISA definitions, decoders, and simulator implementation
  hw_sim/      ABI-isolated shared simulator library (libcoreintnpu_simulator_mpact.so)
  cosim/       DPI co-simulation wrapper
  proto/       Trace dump protobuf definitions
  renode/      Renode integration interface
  test/        Instruction and simulator unit tests
cmake/         CMake codegen helpers and ABI verification scripts
```

## Build & Verify (CMake + Ninja)

Prerequisites: `cmake >= 3.26`, `ninja`, `clang` / `clang++` (or `gcc`/`g++`), `python3`, Java Runtime (`java` for ANTLR4 codegen).

```bash
cmake --preset dev
cmake --build --preset dev -j "$(nproc)"
ctest --preset dev --output-on-failure
```

The build produces `build/dev/libcoreintnpu_simulator_mpact.so` exporting
`coreintnpu_simulator_mpact_create`, verified by `ctest` (`verify_mpact_so`).

## License & Attribution

CoreInt NPU MPACT Simulator is maintained by CoreIntuition and licensed under the
[Apache License, Version 2.0](LICENSE). It is derived from Google's
[Coral NPU MPACT Simulator](https://github.com/google-coral/coralnpu-mpact) <!-- coreintnpu-rebrand: keep-upstream -->
(Apache License, Version 2.0); see [NOTICE](NOTICE) for full upstream copyright
attributions.
