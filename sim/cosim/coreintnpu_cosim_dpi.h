// Copyright 2025 Google LLC
// Modifications Copyright 2026 CoreIntuition
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

// Defines the DPI-C interface for cosimulation.
//
// These C-style functions allow a SystemVerilog testbench to control an
// MPACT-based golden reference model, running it in lock-step with a
// design under test (DUT).
//
// Note: This interface is designed for a single simulator instance and is not
// thread-safe.

#ifndef SIM_COSIM_COREINTNPU_COSIM_DPI_H_
#define SIM_COSIM_COREINTNPU_COSIM_DPI_H_

#include <cstdint>

#include "sim/coreintnpu_architecture.h"
#include "external/svdpi_h_file/file/svdpi.h"

typedef struct {
  uint32_t itcm_start_address;  // Start address of the ITCM range.
  uint32_t itcm_length;         // Length of the ITCM range.
  uint32_t initial_misa_value;  // Initial value of the misa register.
  coreintnpu_architecture_t architecture;
} sim_config_t;

// Bit mask accepted by mpact_add_memory_region(). These values intentionally
// match the simulator's internal read/write/execute permission bits.
typedef enum {
  kMpactMemoryPermissionNone = 0,
  kMpactMemoryPermissionRead = 1,
  kMpactMemoryPermissionWrite = 2,
  kMpactMemoryPermissionExecute = 4,
} mpact_memory_permission_t;

#ifdef __cplusplus
extern "C" {
#endif

// Initialize the MPACT simulator. This function must be called before any
// other MPACT functions.
// Return 0 on success, non-zero on failure.
int mpact_init();

// Configure the MPACT simulator. This function should be called after
// mpact_init. If not called, the default configuration is used. When non-null,
// custom ITCM configuration replaces the default memory map.
// Return 0 on success, non-zero on failure.
int mpact_config(const sim_config_t* config);

// Remove every configured memory permission region. The simulator must
// already be configured. A subsequent mpact_reset() preserves the cleared
// map and any regions added after this call.
// Return 0 on success, non-zero on failure.
int mpact_clear_memory_regions();

// Add a memory permission region. `permissions` is an OR of
// mpact_memory_permission_t values. Regions are checked in insertion order,
// so a narrow deny region (permissions=0) can precede a broader allow region.
// The half-open range [start_address, start_address + length) must be nonempty
// and must not exceed the 32-bit address space.
// Return 0 on success, non-zero on failure.
int mpact_add_memory_region(uint32_t start_address, uint32_t length,
                            uint32_t permissions);

// Configure the MPACT simulator to allow LOAD/STORE access to a memory range.
// This compatibility API is equivalent to mpact_add_memory_region() with
// read and write permission.
// Return 0 on success, non-zero on failure.
int mpact_add_load_store_range(uint32_t start_address, uint32_t length);

// Loads an ELF file into the simulation memory.
// Return 0 on success, non-zero on failure.
int mpact_load_program(const char* elf_file);

// Reset the MPACT simulator's architectural state and memory while preserving
// its configured options and memory regions.
// Return 0 on success, non-zero on failure.
int mpact_reset();

// Step the MPACT simulator by executing a single provided instruction.
// The instruction is provided as a SystemVerilog datatype - svLogicVecVal*.
// Return 0 on success, non-zero on failure.
int mpact_step(const svLogicVecVal* instruction);

// Check if the MPACT simulator has reached a halted state. Some tests may
// require the simulator to be halted before checking the results.
// Currently unimplemented and always returns false.
bool mpact_is_halted();

// Return the value of the specified register. Register names are provided as
// null-terminated c-style strings.
// Returns 0 on success, non-zero on failure.
// The register value is returned in the uint32_t argument.
int mpact_get_register(const char* name, uint32_t* value);

// Set the value of the specified register. Register names are provided as
// null-terminated c-style strings.
// Returns 0 on success, non-zero on failure.
int mpact_set_register(const char* name, uint32_t value);

// Return the value of the specified vector register. Register names are
// provided as null-terminated c-style strings.
// Returns 0 on success, non-zero on failure.
// The register value is returned in the svLogicVecVal argument.
int mpact_get_vector_register(const char* name, svLogicVecVal* value);

// Return the configured architecture of the simulator.
// Returns 0 on success, non-zero on failure.
int mpact_get_architecture(coreintnpu_architecture_t* architecture);

// Finalize and clean up MPACT simulator resources.
// Return 0 on success, non-zero on failure.
int mpact_fini();

#ifdef __cplusplus
}  // extern "C"
#endif

#endif  // SIM_COSIM_COREINTNPU_COSIM_DPI_H_
