// Copyright 2026 Google LLC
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

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "sim/coreintnpu_architecture.h"
#include "sim/cosim/coreintnpu_cosim_dpi.h"
#include "sim/test/align_test_generated.h"
#include "sim/test/frm_test_generated.h"
#include "googlemock/include/gmock/gmock.h"
#include "googletest/include/gtest/gtest.h"
#include "absl/base/nullability.h"
#include "absl/container/flat_hash_map.h"
#include "absl/status/status.h"
#include "absl/status/status_matchers.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_format.h"
#include "external/svdpi_h_file/file/svdpi.h"

namespace {

constexpr uint32_t kUnwrittenSentinel = 0xdead'beefu;

// Reads the architectural cosim register `name` via the C DPI API.
absl::StatusOr<uint32_t> ReadCosimRegister(const char* /*absl_nonnull*/ name) {
  uint32_t actual = kUnwrittenSentinel;
  if (mpact_get_register(name, &actual) != 0) {
    return absl::InternalError(
        absl::StrCat("mpact_get_register failed for ", name));
  }
  return actual;
}

constexpr uint32_t kLoadImmediateToX5 = 0b11011110101011011011'00101'0110111;
constexpr uint32_t kFmvX5ToF5 = 0b1111000'00000'00101'000'00101'1010011;
constexpr uint32_t kVsetivli_e32_m1 = 0b11'0011010000'01111'111'00110'1010111;
constexpr uint32_t kVmvX5ToV1 = 0b010111'1'00000'00101'100'00001'1010111;
constexpr uint32_t kAddImmediateToX5_2047 =
    0b011111111111'00101'000'00101'0010011;
constexpr uint32_t kAddImmediateToX5_1776 =
    0b011011110000'00101'000'00101'0010011;
constexpr uint32_t kExpectedX5Value = 0xdeadbeef;
constexpr uint32_t kNopInstruction = 0x00000013;  // x0 = x0 + 0 (nop)
constexpr uint32_t kMpause = 0b000'0100'00000'00000'000'00000'111'0011;
constexpr uint32_t kStoreX1ToX2 = 0b0000000'00001'00010'010'00000'0100011;
constexpr uint32_t kStoreX2ToX1 = 0b0000000'00010'00001'010'00000'0100011;
constexpr uint32_t kLoadX3FromX1 = 0b000000000000'00001'010'00011'0000011;
constexpr uint32_t kInstructionBytes = 4;
constexpr uint32_t kDefaultItcmLength = 0x1000;
constexpr uint32_t kTrapHandlerAddress = 0x800;
constexpr uint32_t kMcauseInstructionAccessFault = 1u;
constexpr uint32_t kMcauseLoadAccessFault = 5u;
constexpr uint32_t kMcauseStoreAccessFault = 7u;
constexpr uint32_t kInvalidPermission = 8u;

class CosimFixture : public ::testing::Test {
 public:
  CosimFixture() { mpact_init(); }
  ~CosimFixture() override { mpact_fini(); }

  int add_test_values_to_x5() {
    int status = 0;
    status = mpact_step_wrapper(kLoadImmediateToX5);
    if (status != 0) {
      return status;
    }
    status = mpact_step_wrapper(kAddImmediateToX5_2047);
    if (status != 0) {
      return status;
    }
    status = mpact_step_wrapper(kAddImmediateToX5_1776);
    return status;
  }

  int mpact_step_wrapper(uint32_t instruction) {
    int status = 0;
    svLogicVecVal instruction_struct;
    instruction_struct.aval = instruction;
    instruction_struct.bval = 0;
    status = mpact_step(&instruction_struct);
    return status;
  }
};

TEST_F(CosimFixture, GetPc) {
  uint32_t pc_value = 1;
  EXPECT_EQ(mpact_get_register("pc", &pc_value), 0);
  EXPECT_EQ(pc_value, 0);
}

TEST_F(CosimFixture, GetPcAfterStep) {
  uint32_t pc_value = 1;
  EXPECT_EQ(mpact_step_wrapper(kNopInstruction), 0);
  EXPECT_EQ(mpact_get_register("pc", &pc_value), 0);
  EXPECT_EQ(pc_value, 4);
}

TEST_F(CosimFixture, GetPcAfterReset) {
  uint32_t pc_value = 1;
  EXPECT_EQ(mpact_step_wrapper(kNopInstruction), 0);
  EXPECT_EQ(mpact_get_register("pc", &pc_value), 0);
  EXPECT_NE(pc_value, 0);
  EXPECT_EQ(mpact_reset(), 0);
  EXPECT_EQ(mpact_get_register("pc", &pc_value), 0);
  EXPECT_EQ(pc_value, 0);
}

TEST_F(CosimFixture, GetGpr) {
  uint32_t gpr_value = 1;
  EXPECT_EQ(mpact_get_register("x5", &gpr_value), 0);
  EXPECT_EQ(gpr_value, 0);
  EXPECT_EQ(add_test_values_to_x5(), 0);
  EXPECT_EQ(mpact_get_register("x5", &gpr_value), 0);
  EXPECT_EQ(gpr_value, kExpectedX5Value);
}

TEST_F(CosimFixture, GetMcycleCsr) {
  uint32_t mcycle_value = 12345;
  EXPECT_EQ(mpact_get_register("mcycle", &mcycle_value), 0);
  EXPECT_EQ(mcycle_value, 0);
  EXPECT_EQ(mpact_step_wrapper(kNopInstruction), 0);
  EXPECT_EQ(mpact_get_register("mcycle", &mcycle_value), 0);
  EXPECT_EQ(mcycle_value, 1);
}

TEST_F(CosimFixture, GetFpr) {
  uint32_t gpr_value = 1;
  uint32_t fpr_value = 1;
  EXPECT_EQ(mpact_get_register("x5", &gpr_value), 0);
  EXPECT_EQ(gpr_value, 0);
  EXPECT_EQ(mpact_get_register("f5", &fpr_value), 0);
  EXPECT_EQ(fpr_value, 0);
  EXPECT_EQ(add_test_values_to_x5(), 0);
  EXPECT_EQ(mpact_step_wrapper(kFmvX5ToF5), 0);
  EXPECT_EQ(mpact_get_register("f5", &fpr_value), 0);
  EXPECT_EQ(fpr_value, kExpectedX5Value);
}

TEST_F(CosimFixture, GetVectorRegister) {
  uint32_t x5_val = 0;
  EXPECT_EQ(add_test_values_to_x5(), 0);
  EXPECT_EQ(mpact_get_register("x5", &x5_val), 0);
  EXPECT_EQ(x5_val, kExpectedX5Value);
  // Configure the vector unit for 4 x 32 bit elements.
  EXPECT_EQ(mpact_step_wrapper(kVsetivli_e32_m1), 0);
  // Move the value in x5 into v1.
  EXPECT_EQ(mpact_step_wrapper(kVmvX5ToV1), 0);

  svLogicVecVal result[32];
  EXPECT_EQ(mpact_get_vector_register("v1", result), 0);

  std::vector<uint32_t> expected_avals(4, kExpectedX5Value);
  std::vector<uint32_t> result_avals;
  for (int i = 0; i < 4; ++i) {
    result_avals.push_back(result[i].aval);
    // Verilator doesn't support 4 state logic values. bval != 0 represent
    // states `x` and `z` we only expect `0` and `1` states.
    EXPECT_EQ(result[i].bval, 0);
  }
  EXPECT_EQ(result_avals, expected_avals);
}

TEST_F(CosimFixture, GetVectorRegisterErrors_NullValue) {
  EXPECT_NE(mpact_get_vector_register("v1", nullptr), 0);
}

TEST_F(CosimFixture, GetVectorRegisterErrors_NullRegName) {
  svLogicVecVal result[32];
  EXPECT_NE(mpact_get_vector_register(nullptr, result), 0);
}

TEST_F(CosimFixture, GetVectorRegisterErrors_HandleNotInitialized) {
  mpact_fini();  // Reset the handle to test the uninitialized case.
  svLogicVecVal result[32];
  EXPECT_NE(mpact_get_vector_register("v1", result), 0);
}

TEST_F(CosimFixture, GetPcWithCustomConfig) {
  uint32_t test_itcm_start_address = 0x4000;
  sim_config_t config_data = {
      .itcm_start_address = test_itcm_start_address,
      .itcm_length = 0x100000,
      .initial_misa_value = 0x0,
      .architecture = kCoreIntNPUV2,
  };
  EXPECT_EQ(mpact_config(&config_data), 0);
  uint32_t pc_value = 1;
  EXPECT_EQ(mpact_get_register("pc", &pc_value), 0);
  EXPECT_EQ(pc_value, test_itcm_start_address);

  // This should work if the memory region was correctly updated.
  // If not, WriteMemory at test_itcm_start_address might work
  // (FlatDemandMemory), but Step(1) will trigger a fetch that fails permission
  // check and traps.
  EXPECT_EQ(mpact_step_wrapper(kNopInstruction), 0);
  EXPECT_EQ(mpact_get_register("pc", &pc_value), 0);
  EXPECT_EQ(pc_value, test_itcm_start_address + 4);
}

TEST_F(CosimFixture, GetPcWithM3Config) {
  uint32_t test_itcm_start_address = 0x4000;
  sim_config_t config_data = {
      .itcm_start_address = test_itcm_start_address,
      .itcm_length = 0x100000,
      .initial_misa_value = 0x0,
      .architecture = kCoreIntNPUM3,
  };
  EXPECT_EQ(mpact_config(&config_data), 0);
  coreintnpu_architecture_t arch = kCoreIntNPUV2;
  EXPECT_EQ(mpact_get_architecture(&arch), 0);
  EXPECT_EQ(arch, kCoreIntNPUM3);

  uint32_t pc_value = 1;
  EXPECT_EQ(mpact_get_register("pc", &pc_value), 0);
  EXPECT_EQ(pc_value, test_itcm_start_address);

  EXPECT_EQ(mpact_step_wrapper(kNopInstruction), 0);
  EXPECT_EQ(mpact_get_register("pc", &pc_value), 0);
  EXPECT_EQ(pc_value, test_itcm_start_address + 4);
}

// Explicit configuration replaces the default memory map. Additional
// load/store ranges must be installed with mpact_add_load_store_range().
TEST_F(CosimFixture, CustomConfigDoesNotRetainDefaultDtcm) {
  constexpr uint32_t kTestItcmStartAddress = 0x4000;
  constexpr uint32_t kDefaultDtcmAddress = 0x10000;
  constexpr uint32_t kDefaultDtcmLength = 0x8000;
  constexpr uint32_t kTestPayload = 0x0123'4567u;
  sim_config_t config_data = {
      .itcm_start_address = kTestItcmStartAddress,
      .itcm_length = kDefaultItcmLength,
      .initial_misa_value = 0x4020'1120u,
      .architecture = kCoreIntNPUV2,
  };
  ASSERT_EQ(mpact_config(&config_data), 0);
  ASSERT_EQ(mpact_set_register("mtvec", kTrapHandlerAddress), 0);

  // Storing to the old default DTCM must trap because only custom ITCM was
  // configured.
  ASSERT_EQ(mpact_set_register("x1", kTestPayload), 0);
  ASSERT_EQ(mpact_set_register("x2", kDefaultDtcmAddress), 0);
  ASSERT_EQ(mpact_step_wrapper(kStoreX1ToX2), 0);
  EXPECT_THAT(ReadCosimRegister("pc"),
              ::absl_testing::IsOkAndHolds(kTrapHandlerAddress));
  EXPECT_THAT(ReadCosimRegister("mcause"),
              ::absl_testing::IsOkAndHolds(kMcauseStoreAccessFault));

  // Registering DTCM explicitly allows the store to retire normally.
  ASSERT_EQ(mpact_add_load_store_range(kDefaultDtcmAddress, kDefaultDtcmLength),
            0);
  ASSERT_EQ(mpact_set_register("pc", kTestItcmStartAddress), 0);
  ASSERT_EQ(mpact_set_register("x2", kDefaultDtcmAddress), 0);
  ASSERT_EQ(mpact_step_wrapper(kStoreX1ToX2), 0);
  EXPECT_THAT(
      ReadCosimRegister("pc"),
      ::absl_testing::IsOkAndHolds(kTestItcmStartAddress + kInstructionBytes));
}

// Without calling mpact_config(), the simulator should use the default
// DTCM configuration.
TEST_F(CosimFixture, TestDtcmWriteWithLazyInitialization) {
  uint32_t pc_value = 0;
  ASSERT_EQ(mpact_set_register("x1", 0x01234567), 0);
  ASSERT_EQ(mpact_set_register("x2", 0x10000), 0);
  ASSERT_EQ(mpact_step_wrapper(kStoreX1ToX2), 0);
  ASSERT_EQ(mpact_get_register("pc", &pc_value), 0);

  // The program counter will only go to the next instruction if the store
  // instruction didn't trigger a trap.
  EXPECT_EQ(pc_value, 4);
}

TEST_F(CosimFixture, DefaultArchitectureIsV2) {
  coreintnpu_architecture_t arch = kCoreIntNPUM3;  // Seed wrong value.

  ASSERT_EQ(mpact_get_architecture(&arch), 0);

  EXPECT_EQ(arch, kCoreIntNPUV2);
}

struct ArchitectureConfigCase {
  const char* name;
  coreintnpu_architecture_t architecture;
  coreintnpu_architecture_t sentinel_architecture;
};

class CosimArchitectureConfigTest
    : public CosimFixture,
      public ::testing::WithParamInterface<ArchitectureConfigCase> {};

// Verifies that each supported architecture (V2/M3/M4) can be configured,
// queried via DPI, and stepped cleanly.
TEST_P(CosimArchitectureConfigTest, ConfiguresAndStepsExpectedArchitecture) {
  const ArchitectureConfigCase& test_case = GetParam();
  sim_config_t config_data = {
      .itcm_start_address = 0x0,
      .itcm_length = 0x10000,
      .initial_misa_value = 0,
      .architecture = test_case.architecture,
  };
  coreintnpu_architecture_t arch = test_case.sentinel_architecture;

  ASSERT_EQ(mpact_config(&config_data), 0);
  ASSERT_EQ(mpact_get_architecture(&arch), 0);
  ASSERT_EQ(mpact_step_wrapper(kNopInstruction), 0);

  EXPECT_EQ(arch, test_case.architecture);
  EXPECT_THAT(ReadCosimRegister("pc"),
              ::absl_testing::IsOkAndHolds(kInstructionBytes));
}

INSTANTIATE_TEST_SUITE_P(
    AllArchitectures, CosimArchitectureConfigTest,
    ::testing::Values(
        ArchitectureConfigCase{
            .name = "V2",
            .architecture = kCoreIntNPUV2,
            .sentinel_architecture = kCoreIntNPUM3,
        },
        ArchitectureConfigCase{
            .name = "M3",
            .architecture = kCoreIntNPUM3,
            .sentinel_architecture = kCoreIntNPUV2,
        },
        ArchitectureConfigCase{
            .name = "M4",
            .architecture = kCoreIntNPUM4,
            .sentinel_architecture = kCoreIntNPUV2,
        }),
    [](const ::testing::TestParamInfo<ArchitectureConfigCase>& info) {
      return std::string(info.param.name);
    });

TEST_F(CosimFixture, LoadProgramTest) {
  // Use the same ELF as the simulator tests.
  std::string elf_path =
      "sim/test/testfiles/"
      "coreintnpu_v2_rvv_add_intrinsic.elf";

  // Initialize with architecture V2.
  sim_config_t config_data = {
      .itcm_start_address = 0x0,
      .itcm_length = 0x1000000,
      .initial_misa_value = 0x40201120,
      .architecture = kCoreIntNPUV2,
  };
  ASSERT_EQ(mpact_config(&config_data), 0);

  ASSERT_EQ(mpact_load_program(elf_path.c_str()), 0);

  uint32_t pc_value = 1;
  EXPECT_EQ(mpact_get_register("pc", &pc_value), 0);
  // The entry point for this ELF is 0x0.
  EXPECT_EQ(pc_value, 0);
}

// Test that the cosim wrapper can run the align_test elf program. This program
// makes use of external memory.
TEST_F(CosimFixture, AlignTest) {
  using InstructionData = coreintnpu::sim::test_data::align_test::InstructionData;
  std::vector<InstructionData> instructions =
      coreintnpu::sim::test_data::align_test::GetInstructions();
  absl::flat_hash_map<uint32_t, uint32_t> instruction_map;
  for (const InstructionData& instruction : instructions) {
    instruction_map[instruction.address] = instruction.instruction;
  }
  constexpr uint32_t kEntryPoint = 0x254;
  constexpr uint32_t kExitAddress = 0x1dc;
  constexpr uint32_t kTrapHandlerAddress = 0x350;
  constexpr uint32_t kExtMemStartAddress = 0x2000'0000;
  constexpr uint32_t kProgramExtMemPointerAddress = 0x0001'0000;
  constexpr int kMaxIterations = 10'000'000;

  sim_config_t config_data = {
      .itcm_start_address = 0x0,
      .itcm_length = 0x2000,
      .initial_misa_value = 0x40201120,
  };
  config_data.architecture = kCoreIntNPUV2;
  ASSERT_EQ(mpact_config(&config_data), 0);
  ASSERT_EQ(mpact_add_load_store_range(0x10000, 0x8000), 0);
  ASSERT_EQ(mpact_add_load_store_range(kExtMemStartAddress, 0x0040'0000), 0);

  // Set the variables in the elf .data section.
  ASSERT_EQ(mpact_set_register("pc", 0x800), 0);
  ASSERT_EQ(mpact_set_register("x1", kExtMemStartAddress), 0);
  ASSERT_EQ(mpact_set_register("x2", kProgramExtMemPointerAddress), 0);
  ASSERT_EQ(mpact_step_wrapper(kStoreX1ToX2), 0);
  ASSERT_EQ(mpact_set_register("x1", 0x0001'0020), 0);
  ASSERT_EQ(mpact_set_register("x2", 0x0001'0004), 0);
  ASSERT_EQ(mpact_step_wrapper(kStoreX1ToX2), 0);

  ASSERT_EQ(mpact_set_register("pc", kEntryPoint), 0);
  uint32_t instruction_data = 0;
  uint32_t pc_value = 0;
  uint32_t pc_after_step = 0;
  for (int i = 0; i < kMaxIterations; i++) {
    ASSERT_EQ(mpact_get_register("pc", &pc_value), 0);
    instruction_data = instruction_map[pc_value];
    ASSERT_EQ(mpact_step_wrapper(instruction_data), 0);
    ASSERT_EQ(mpact_get_register("pc", &pc_after_step), 0);
    ASSERT_NE(pc_after_step, kTrapHandlerAddress)
        << "an unexpected trap happened.";
    if (pc_value == kExitAddress || instruction_data == kMpause) {
      return;
    }
  }
  FAIL() << "Test did not exit. final pc: "
         << absl::StrFormat("0x%08x", pc_value);
}

// Test that the cosim wrapper can run the frm_test elf program. This program
// does a LOAD from the ITCM range.
TEST_F(CosimFixture, FrmTest) {
  using InstructionData = coreintnpu::sim::test_data::frm_test::InstructionData;
  std::vector<InstructionData> instructions =
      coreintnpu::sim::test_data::frm_test::GetInstructions();
  absl::flat_hash_map<uint32_t, uint32_t> instruction_map;
  for (const InstructionData& instruction : instructions) {
    instruction_map[instruction.address] = instruction.instruction;
  }
  constexpr uint32_t kEntryPoint = 0;
  constexpr uint32_t kLoopAddress = 0x000000f0;
  constexpr uint32_t kTrapHandlerAddress = 0x000000f4;
  constexpr int kMaxIterations = 10'000'000;

  sim_config_t config_data = {
      .itcm_start_address = 0x0,
      .itcm_length = 0x2000,
      .initial_misa_value = 0x40201120,
  };
  config_data.architecture = kCoreIntNPUV2;
  ASSERT_EQ(mpact_config(&config_data), 0);
  ASSERT_EQ(mpact_add_load_store_range(0x10000, 0x8000), 0);

  ASSERT_EQ(mpact_set_register("pc", kEntryPoint), 0);
  uint32_t instruction_data = 0;
  uint32_t pc_value = 0;
  uint32_t pc_after_step = 0;
  for (int i = 0; i < kMaxIterations; i++) {
    ASSERT_EQ(mpact_get_register("pc", &pc_value), 0);
    instruction_data = instruction_map[pc_value];
    ASSERT_EQ(mpact_step_wrapper(instruction_data), 0);
    ASSERT_EQ(mpact_get_register("pc", &pc_after_step), 0);
    ASSERT_NE(pc_after_step, kTrapHandlerAddress)
        << "an unexpected trap happened.";
    if (pc_value == kLoopAddress || instruction_data == kMpause) {
      return;
    }
  }
  FAIL() << "Test did not exit. final pc: "
         << absl::StrFormat("0x%08x", pc_value);
}

TEST_F(CosimFixture, ResetPreservesCustomConfigAndResetsRegisters) {
  constexpr uint32_t kCustomItcmStart = 0x4000;
  constexpr uint32_t kCustomMisa = 0x4020'1121u;
  constexpr uint32_t kDirtyGprPayload = 0xabcd'ef01u;
  sim_config_t config_data = {
      .itcm_start_address = kCustomItcmStart,
      .itcm_length = kDefaultItcmLength,
      .initial_misa_value = kCustomMisa,
      .architecture = kCoreIntNPUM4,
  };
  ASSERT_EQ(mpact_config(&config_data), 0);
  ASSERT_EQ(mpact_set_register("x5", kDirtyGprPayload), 0);
  ASSERT_EQ(mpact_step_wrapper(kNopInstruction), 0);

  ASSERT_EQ(mpact_reset(), 0);

  coreintnpu_architecture_t architecture = kCoreIntNPUV2;
  ASSERT_EQ(mpact_get_architecture(&architecture), 0);
  EXPECT_EQ(architecture, kCoreIntNPUM4);
  EXPECT_THAT(ReadCosimRegister("misa"),
              ::absl_testing::IsOkAndHolds(kCustomMisa));
  EXPECT_THAT(ReadCosimRegister("pc"),
              ::absl_testing::IsOkAndHolds(kCustomItcmStart));
  EXPECT_THAT(ReadCosimRegister("x5"), ::absl_testing::IsOkAndHolds(0u));
}

TEST_F(CosimFixture, ResetClearsMappedRamToZero) {
  constexpr uint32_t kCustomItcmStart = 0x4000;
  constexpr uint32_t kLoadStoreBase = 0x20000;
  constexpr uint32_t kLoadStoreSize = 0x100;
  constexpr uint32_t kTestWordPayload = 0x1234'5678u;
  sim_config_t config_data = {
      .itcm_start_address = kCustomItcmStart,
      .itcm_length = kDefaultItcmLength,
      .initial_misa_value = 0x4020'1121u,
      .architecture = kCoreIntNPUM4,
  };
  ASSERT_EQ(mpact_config(&config_data), 0);
  ASSERT_EQ(mpact_add_load_store_range(kLoadStoreBase, kLoadStoreSize), 0);
  ASSERT_EQ(mpact_set_register("x1", kLoadStoreBase), 0);
  ASSERT_EQ(mpact_set_register("x2", kTestWordPayload), 0);
  ASSERT_EQ(mpact_step_wrapper(kStoreX2ToX1), 0);

  ASSERT_EQ(mpact_reset(), 0);
  ASSERT_EQ(mpact_set_register("x1", kLoadStoreBase), 0);
  ASSERT_EQ(mpact_step_wrapper(kLoadX3FromX1), 0);

  EXPECT_THAT(ReadCosimRegister("x3"), ::absl_testing::IsOkAndHolds(0u));
  EXPECT_THAT(
      ReadCosimRegister("pc"),
      ::absl_testing::IsOkAndHolds(kCustomItcmStart + kInstructionBytes));
}

TEST_F(CosimFixture, ResetPreservesCustomLoadStoreRangeWriteAndRead) {
  constexpr uint32_t kCustomItcmStart = 0x4000;
  constexpr uint32_t kLoadStoreBase = 0x20000;
  constexpr uint32_t kLoadStoreSize = 0x100;
  constexpr uint32_t kTestWordPayload = 0x1234'5678u;
  sim_config_t config_data = {
      .itcm_start_address = kCustomItcmStart,
      .itcm_length = kDefaultItcmLength,
      .initial_misa_value = 0x4020'1121u,
      .architecture = kCoreIntNPUM4,
  };
  ASSERT_EQ(mpact_config(&config_data), 0);
  ASSERT_EQ(mpact_add_load_store_range(kLoadStoreBase, kLoadStoreSize), 0);

  ASSERT_EQ(mpact_reset(), 0);
  ASSERT_EQ(mpact_set_register("x1", kLoadStoreBase), 0);
  ASSERT_EQ(mpact_set_register("x2", kTestWordPayload), 0);
  ASSERT_EQ(mpact_step_wrapper(kStoreX2ToX1), 0);
  ASSERT_EQ(mpact_step_wrapper(kLoadX3FromX1), 0);

  EXPECT_THAT(ReadCosimRegister("x3"),
              ::absl_testing::IsOkAndHolds(kTestWordPayload));
  EXPECT_THAT(
      ReadCosimRegister("pc"),
      ::absl_testing::IsOkAndHolds(kCustomItcmStart + 2 * kInstructionBytes));
}

TEST_F(CosimFixture, ResetPreservesClearedMemoryRegions) {
  sim_config_t config_data = {
      .itcm_start_address = 0x4000,
      .itcm_length = kDefaultItcmLength,
      .initial_misa_value = 0x4020'1121u,
      .architecture = kCoreIntNPUM4,
  };
  ASSERT_EQ(mpact_config(&config_data), 0);
  ASSERT_EQ(mpact_clear_memory_regions(), 0);

  ASSERT_EQ(mpact_reset(), 0);
  ASSERT_EQ(mpact_set_register("mtvec", kTrapHandlerAddress), 0);
  ASSERT_EQ(mpact_step_wrapper(kNopInstruction), 0);

  EXPECT_THAT(ReadCosimRegister("pc"),
              ::absl_testing::IsOkAndHolds(kTrapHandlerAddress));
  EXPECT_THAT(ReadCosimRegister("mcause"),
              ::absl_testing::IsOkAndHolds(kMcauseInstructionAccessFault));
}

TEST_F(CosimFixture, ResetHandlesUninitializedAndNullState) {
  ASSERT_EQ(mpact_fini(), 0);
  EXPECT_NE(mpact_reset(), 0);

  ASSERT_EQ(mpact_init(), 0);
  EXPECT_EQ(mpact_reset(), 0);

  // Reset before configuration must leave the handle configurable.
  constexpr uint32_t kCustomItcmStart = 0x2000;
  sim_config_t config_data = {
      .itcm_start_address = kCustomItcmStart,
      .itcm_length = kDefaultItcmLength,
      .initial_misa_value = 0,
      .architecture = kCoreIntNPUM3,
  };
  ASSERT_EQ(mpact_config(&config_data), 0);
  EXPECT_THAT(ReadCosimRegister("pc"),
              ::absl_testing::IsOkAndHolds(kCustomItcmStart));
}

constexpr uint32_t kPermissionReadExecute =
    kMpactMemoryPermissionRead | kMpactMemoryPermissionExecute;
constexpr uint32_t kPermissionReadWrite =
    kMpactMemoryPermissionRead | kMpactMemoryPermissionWrite;
constexpr uint32_t kPermissionReadWriteExecute =
    kPermissionReadWrite | kMpactMemoryPermissionExecute;

TEST_F(CosimFixture,
       ClearMemoryRegionsInvalidatesDecodeCacheAndRemovesExecutePermission) {
  sim_config_t config_data = {
      .itcm_start_address = 0,
      .itcm_length = kDefaultItcmLength,
      .initial_misa_value = 0,
      .architecture = kCoreIntNPUM4,
  };
  ASSERT_EQ(mpact_config(&config_data), 0);
  // Warm the decode cache at PC=0 before clearing permissions.
  ASSERT_EQ(mpact_step_wrapper(kNopInstruction), 0);
  ASSERT_THAT(ReadCosimRegister("pc"),
              ::absl_testing::IsOkAndHolds(kInstructionBytes));

  ASSERT_EQ(mpact_clear_memory_regions(), 0);
  ASSERT_EQ(mpact_set_register("mtvec", kTrapHandlerAddress), 0);
  ASSERT_EQ(mpact_set_register("pc", 0), 0);
  ASSERT_EQ(mpact_step_wrapper(kNopInstruction), 0);

  EXPECT_THAT(ReadCosimRegister("pc"),
              ::absl_testing::IsOkAndHolds(kTrapHandlerAddress));
  EXPECT_THAT(ReadCosimRegister("mcause"),
              ::absl_testing::IsOkAndHolds(kMcauseInstructionAccessFault));
}

TEST_F(CosimFixture, ReadExecuteRegionAllowsFetchAndLoadAndRejectsStore) {
  constexpr uint32_t kRxDataAddress = 0x100;
  constexpr uint32_t kTestWordPayload = 0x1234'5678u;
  sim_config_t config_data = {
      .itcm_start_address = 0,
      .itcm_length = kDefaultItcmLength,
      .initial_misa_value = 0,
      .architecture = kCoreIntNPUM4,
  };
  ASSERT_EQ(mpact_config(&config_data), 0);
  ASSERT_EQ(mpact_clear_memory_regions(), 0);
  ASSERT_EQ(
      mpact_add_memory_region(0, kDefaultItcmLength, kPermissionReadExecute),
      0);
  ASSERT_EQ(mpact_set_register("mtvec", kTrapHandlerAddress), 0);
  ASSERT_EQ(mpact_set_register("x1", kRxDataAddress), 0);
  ASSERT_EQ(mpact_set_register("x2", kTestWordPayload), 0);

  // When fetching and loading from RX, PC advances to the next instruction.
  ASSERT_EQ(mpact_step_wrapper(kLoadX3FromX1), 0);
  EXPECT_THAT(ReadCosimRegister("pc"),
              ::absl_testing::IsOkAndHolds(kInstructionBytes));

  // When storing to RX at the next PC slot, the simulator traps.
  ASSERT_EQ(mpact_step_wrapper(kStoreX2ToX1), 0);
  EXPECT_THAT(ReadCosimRegister("pc"),
              ::absl_testing::IsOkAndHolds(kTrapHandlerAddress));
  EXPECT_THAT(ReadCosimRegister("mcause"),
              ::absl_testing::IsOkAndHolds(kMcauseStoreAccessFault));
}

TEST_F(CosimFixture, ReadWriteRegionAllowsStoreAndLoadAndRejectsFetch) {
  constexpr uint32_t kRwRegionStart = 0x1000;
  constexpr uint32_t kTestWordPayload = 0x1234'5678u;
  sim_config_t config_data = {
      .itcm_start_address = 0,
      .itcm_length = kDefaultItcmLength,
      .initial_misa_value = 0,
      .architecture = kCoreIntNPUM4,
  };
  ASSERT_EQ(mpact_config(&config_data), 0);
  ASSERT_EQ(mpact_clear_memory_regions(), 0);
  ASSERT_EQ(
      mpact_add_memory_region(0, kDefaultItcmLength, kPermissionReadExecute),
      0);
  ASSERT_EQ(mpact_add_memory_region(kRwRegionStart, kDefaultItcmLength,
                                    kPermissionReadWrite),
            0);
  ASSERT_EQ(mpact_set_register("mtvec", kTrapHandlerAddress), 0);
  ASSERT_EQ(mpact_set_register("x1", kRwRegionStart), 0);
  ASSERT_EQ(mpact_set_register("x2", kTestWordPayload), 0);

  // When storing and loading within RW, the written payload is read back.
  ASSERT_EQ(mpact_step_wrapper(kStoreX2ToX1), 0);
  ASSERT_EQ(mpact_step_wrapper(kLoadX3FromX1), 0);
  EXPECT_THAT(ReadCosimRegister("x3"),
              ::absl_testing::IsOkAndHolds(kTestWordPayload));

  // When fetching an instruction from RW, instruction access faults.
  ASSERT_EQ(mpact_set_register("pc", kRwRegionStart), 0);
  ASSERT_EQ(mpact_step_wrapper(kNopInstruction), 0);
  EXPECT_THAT(ReadCosimRegister("pc"),
              ::absl_testing::IsOkAndHolds(kTrapHandlerAddress));
  EXPECT_THAT(ReadCosimRegister("mcause"),
              ::absl_testing::IsOkAndHolds(kMcauseInstructionAccessFault));
}

TEST_F(CosimFixture, ReadOnlyRegionAllowsLoadAndRejectsStoreAndFetch) {
  constexpr uint32_t kReadOnlyRegionStart = 0x3000;
  constexpr uint32_t kTestWordPayload = 0x1234'5678u;
  sim_config_t config_data = {
      .itcm_start_address = 0,
      .itcm_length = kDefaultItcmLength,
      .initial_misa_value = 0,
      .architecture = kCoreIntNPUM4,
  };
  ASSERT_EQ(mpact_config(&config_data), 0);
  ASSERT_EQ(mpact_clear_memory_regions(), 0);
  ASSERT_EQ(
      mpact_add_memory_region(0, kDefaultItcmLength, kPermissionReadExecute),
      0);
  ASSERT_EQ(mpact_add_memory_region(kReadOnlyRegionStart, kDefaultItcmLength,
                                    kMpactMemoryPermissionRead),
            0);
  ASSERT_EQ(mpact_set_register("mtvec", kTrapHandlerAddress), 0);
  ASSERT_EQ(mpact_set_register("x1", kReadOnlyRegionStart), 0);
  ASSERT_EQ(mpact_set_register("x2", kTestWordPayload), 0);

  // When loading from a read-only region, PC advances normally.
  ASSERT_EQ(mpact_step_wrapper(kLoadX3FromX1), 0);
  EXPECT_THAT(ReadCosimRegister("pc"),
              ::absl_testing::IsOkAndHolds(kInstructionBytes));

  // When storing to a read-only region, store access faults.
  ASSERT_EQ(mpact_step_wrapper(kStoreX2ToX1), 0);
  EXPECT_THAT(ReadCosimRegister("mcause"),
              ::absl_testing::IsOkAndHolds(kMcauseStoreAccessFault));

  // When fetching from a read-only region, instruction access faults.
  ASSERT_EQ(mpact_set_register("pc", kReadOnlyRegionStart), 0);
  ASSERT_EQ(mpact_step_wrapper(kNopInstruction), 0);
  EXPECT_THAT(ReadCosimRegister("mcause"),
              ::absl_testing::IsOkAndHolds(kMcauseInstructionAccessFault));
}

TEST_F(CosimFixture, DenyRegionPrecedesBroaderRwxRegionInInsertionOrder) {
  constexpr uint32_t kDenyAndRwxRegionStart = 0x2000;
  constexpr uint32_t kDenyPrefixLength = 0x100;
  constexpr uint32_t kAllowedRwxAddress =
      kDenyAndRwxRegionStart + kDenyPrefixLength;
  constexpr uint32_t kRwxDataOffset = 0x100;
  constexpr uint32_t kTestWordPayload = 0x1234'5678u;
  sim_config_t config_data = {
      .itcm_start_address = 0,
      .itcm_length = kDefaultItcmLength,
      .initial_misa_value = 0,
      .architecture = kCoreIntNPUM4,
  };
  ASSERT_EQ(mpact_config(&config_data), 0);
  ASSERT_EQ(mpact_clear_memory_regions(), 0);
  ASSERT_EQ(
      mpact_add_memory_region(0, kDefaultItcmLength, kPermissionReadExecute),
      0);
  ASSERT_EQ(mpact_add_memory_region(kDenyAndRwxRegionStart, kDenyPrefixLength,
                                    kMpactMemoryPermissionNone),
            0);
  ASSERT_EQ(mpact_add_memory_region(kDenyAndRwxRegionStart, kDefaultItcmLength,
                                    kPermissionReadWriteExecute),
            0);
  ASSERT_EQ(mpact_set_register("mtvec", kTrapHandlerAddress), 0);

  // Uses distinct RX PC slots because each mpact_step overwrites the decoded
  // word in memory without invalidating the decode cache.
  ASSERT_EQ(mpact_set_register("pc", 0), 0);
  ASSERT_EQ(mpact_set_register("x1", kDenyAndRwxRegionStart), 0);
  ASSERT_EQ(mpact_step_wrapper(kLoadX3FromX1), 0);
  EXPECT_THAT(ReadCosimRegister("mcause"),
              ::absl_testing::IsOkAndHolds(kMcauseLoadAccessFault));

  ASSERT_EQ(mpact_set_register("pc", kInstructionBytes), 0);
  ASSERT_EQ(mpact_set_register("x2", kTestWordPayload), 0);
  ASSERT_EQ(mpact_step_wrapper(kStoreX2ToX1), 0);
  EXPECT_THAT(ReadCosimRegister("mcause"),
              ::absl_testing::IsOkAndHolds(kMcauseStoreAccessFault));

  ASSERT_EQ(mpact_set_register("pc", kDenyAndRwxRegionStart), 0);
  ASSERT_EQ(mpact_step_wrapper(kNopInstruction), 0);
  EXPECT_THAT(ReadCosimRegister("mcause"),
              ::absl_testing::IsOkAndHolds(kMcauseInstructionAccessFault));

  // Trailing RWX range after the denied prefix permits fetch, store, and load.
  ASSERT_EQ(mpact_set_register("pc", kAllowedRwxAddress), 0);
  ASSERT_EQ(mpact_set_register("x1", kAllowedRwxAddress + kRwxDataOffset), 0);
  ASSERT_EQ(mpact_set_register("x2", kTestWordPayload), 0);
  ASSERT_EQ(mpact_step_wrapper(kStoreX2ToX1), 0);
  ASSERT_EQ(mpact_step_wrapper(kLoadX3FromX1), 0);
  EXPECT_THAT(ReadCosimRegister("x3"),
              ::absl_testing::IsOkAndHolds(kTestWordPayload));
  EXPECT_THAT(
      ReadCosimRegister("pc"),
      ::absl_testing::IsOkAndHolds(kAllowedRwxAddress + 2 * kInstructionBytes));
}

TEST_F(CosimFixture, ResetPreservesDenyBeforeAllowMemoryRegions) {
  constexpr uint32_t kDenyAndRwxRegionStart = 0x2000;
  constexpr uint32_t kDenyPrefixLength = 0x100;
  constexpr uint32_t kAllowedRwxAddress =
      kDenyAndRwxRegionStart + kDenyPrefixLength;
  constexpr uint32_t kRwxDataOffset = 0x100;
  constexpr uint32_t kTestWordPayload = 0x1234'5678u;
  sim_config_t config_data = {
      .itcm_start_address = 0,
      .itcm_length = kDefaultItcmLength,
      .initial_misa_value = 0,
      .architecture = kCoreIntNPUM4,
  };
  ASSERT_EQ(mpact_config(&config_data), 0);
  ASSERT_EQ(mpact_clear_memory_regions(), 0);
  ASSERT_EQ(
      mpact_add_memory_region(0, kDefaultItcmLength, kPermissionReadExecute),
      0);
  ASSERT_EQ(mpact_add_memory_region(kDenyAndRwxRegionStart, kDenyPrefixLength,
                                    kMpactMemoryPermissionNone),
            0);
  ASSERT_EQ(mpact_add_memory_region(kDenyAndRwxRegionStart, kDefaultItcmLength,
                                    kPermissionReadWriteExecute),
            0);

  ASSERT_EQ(mpact_reset(), 0);
  ASSERT_EQ(mpact_set_register("mtvec", kTrapHandlerAddress), 0);

  ASSERT_EQ(mpact_set_register("pc", 0), 0);
  ASSERT_EQ(mpact_set_register("x1", kDenyAndRwxRegionStart), 0);
  ASSERT_EQ(mpact_step_wrapper(kLoadX3FromX1), 0);
  EXPECT_THAT(ReadCosimRegister("mcause"),
              ::absl_testing::IsOkAndHolds(kMcauseLoadAccessFault));

  ASSERT_EQ(mpact_set_register("pc", kInstructionBytes), 0);
  ASSERT_EQ(mpact_set_register("x2", kTestWordPayload), 0);
  ASSERT_EQ(mpact_step_wrapper(kStoreX2ToX1), 0);
  EXPECT_THAT(ReadCosimRegister("mcause"),
              ::absl_testing::IsOkAndHolds(kMcauseStoreAccessFault));

  ASSERT_EQ(mpact_set_register("pc", kDenyAndRwxRegionStart), 0);
  ASSERT_EQ(mpact_step_wrapper(kNopInstruction), 0);
  EXPECT_THAT(ReadCosimRegister("mcause"),
              ::absl_testing::IsOkAndHolds(kMcauseInstructionAccessFault));

  ASSERT_EQ(mpact_set_register("pc", kAllowedRwxAddress), 0);
  ASSERT_EQ(mpact_set_register("x1", kAllowedRwxAddress + kRwxDataOffset), 0);
  ASSERT_EQ(mpact_set_register("x2", kTestWordPayload), 0);
  ASSERT_EQ(mpact_step_wrapper(kStoreX2ToX1), 0);
  ASSERT_EQ(mpact_step_wrapper(kLoadX3FromX1), 0);
  EXPECT_THAT(ReadCosimRegister("x3"),
              ::absl_testing::IsOkAndHolds(kTestWordPayload));
  EXPECT_THAT(
      ReadCosimRegister("pc"),
      ::absl_testing::IsOkAndHolds(kAllowedRwxAddress + 2 * kInstructionBytes));
}

TEST_F(CosimFixture, RejectMemoryRegionCallsWithoutHandle) {
  constexpr uint32_t kTestRegionBase = 0x1000;
  ASSERT_EQ(mpact_fini(), 0);

  EXPECT_NE(mpact_clear_memory_regions(), 0);
  EXPECT_NE(mpact_add_memory_region(kTestRegionBase, kInstructionBytes,
                                    kMpactMemoryPermissionRead),
            0);
  EXPECT_NE(mpact_add_load_store_range(kTestRegionBase, kInstructionBytes), 0);
}

TEST_F(CosimFixture, RejectMemoryRegionCallsBeforeConfig) {
  constexpr uint32_t kTestRegionBase = 0x1000;

  EXPECT_NE(mpact_clear_memory_regions(), 0);
  EXPECT_NE(mpact_add_memory_region(kTestRegionBase, kInstructionBytes,
                                    kMpactMemoryPermissionRead),
            0);
  EXPECT_NE(mpact_add_load_store_range(kTestRegionBase, kInstructionBytes), 0);
}

struct InvalidConfigCase {
  const char* name;
  uint32_t itcm_start_address;
  uint32_t itcm_length;
  uint32_t raw_architecture;
};

sim_config_t MakeSimConfigWithRawArch(uint32_t itcm_start_address,
                                      uint32_t itcm_length,
                                      uint32_t raw_architecture) {
  sim_config_t config = {
      .itcm_start_address = itcm_start_address,
      .itcm_length = itcm_length,
      .initial_misa_value = 0,
      .architecture = kCoreIntNPUM4,
  };
  static_assert(sizeof(raw_architecture) == sizeof(config.architecture));
  std::memcpy(&config.architecture, &raw_architecture,
              sizeof(raw_architecture));
  return config;
}

class CosimInvalidConfigRollbackTest
    : public CosimFixture,
      public ::testing::WithParamInterface<InvalidConfigCase> {};

// Invalid configs must fail without initializing the handle, leaving it ready
// to accept a subsequent valid configuration at the top of the 32-bit space.
TEST_P(CosimInvalidConfigRollbackTest,
       RejectsInvalidConfigAndAllowsSubsequentValidConfig) {
  constexpr uint32_t kTopAlignedWordAddress = 0xffff'fffcu;
  const InvalidConfigCase& test_case = GetParam();
  sim_config_t invalid_config = MakeSimConfigWithRawArch(
      test_case.itcm_start_address, test_case.itcm_length,
      test_case.raw_architecture);
  sim_config_t valid_top_itcm = {
      .itcm_start_address = kTopAlignedWordAddress,
      .itcm_length = kInstructionBytes,
      .initial_misa_value = 0x4020'1120u,
      .architecture = kCoreIntNPUM3,
  };

  EXPECT_NE(mpact_config(&invalid_config), 0);
  ASSERT_EQ(mpact_config(&valid_top_itcm), 0);
  EXPECT_THAT(ReadCosimRegister("pc"),
              ::absl_testing::IsOkAndHolds(kTopAlignedWordAddress));
}

INSTANTIATE_TEST_SUITE_P(
    InvalidConfigs, CosimInvalidConfigRollbackTest,
    ::testing::Values(
        InvalidConfigCase{
            .name = "ZeroLengthItcm",
            .itcm_start_address = 0x1000,
            .itcm_length = 0,
            .raw_architecture = static_cast<uint32_t>(kCoreIntNPUM4),
        },
        InvalidConfigCase{
            .name = "OverflowItcm",
            .itcm_start_address = 0xffff'fffcu,
            .itcm_length = 8,
            .raw_architecture = static_cast<uint32_t>(kCoreIntNPUM4),
        },
        InvalidConfigCase{
            .name = "OneByteOverflowItcm",
            .itcm_start_address = 0xffff'fffcu,
            .itcm_length = kInstructionBytes + 1,
            .raw_architecture = static_cast<uint32_t>(kCoreIntNPUM4),
        },
        InvalidConfigCase{
            .name = "InvalidArchitecture",
            .itcm_start_address = 0,
            .itcm_length = kDefaultItcmLength,
            .raw_architecture = 99u,
        }),
    [](const ::testing::TestParamInfo<InvalidConfigCase>& info) {
      return std::string(info.param.name);
    });

TEST_F(CosimFixture, AddMemoryRegionRejectsUnsupportedPermissionBits) {
  constexpr uint32_t kTestRegionBase = 0x1000;
  sim_config_t config_data = {
      .itcm_start_address = 0,
      .itcm_length = kDefaultItcmLength,
      .initial_misa_value = 0,
      .architecture = kCoreIntNPUM4,
  };
  ASSERT_EQ(mpact_config(&config_data), 0);

  EXPECT_NE(mpact_add_memory_region(kTestRegionBase, kInstructionBytes,
                                    kInvalidPermission),
            0);
  EXPECT_NE(
      mpact_add_memory_region(kTestRegionBase, kInstructionBytes,
                              kMpactMemoryPermissionRead | kInvalidPermission),
      0);
}

struct InvalidRangeCase {
  const char* name;
  uint32_t start_address;
  uint32_t length;
};

class CosimInvalidMemoryRangeTest
    : public CosimFixture,
      public ::testing::WithParamInterface<InvalidRangeCase> {};

TEST_P(CosimInvalidMemoryRangeTest, RejectsZeroAndOverflowRanges) {
  const InvalidRangeCase& test_case = GetParam();
  sim_config_t config_data = {
      .itcm_start_address = 0,
      .itcm_length = kDefaultItcmLength,
      .initial_misa_value = 0,
      .architecture = kCoreIntNPUM4,
  };
  ASSERT_EQ(mpact_config(&config_data), 0);

  EXPECT_NE(mpact_add_memory_region(test_case.start_address, test_case.length,
                                    kMpactMemoryPermissionRead),
            0);
  EXPECT_NE(
      mpact_add_load_store_range(test_case.start_address, test_case.length), 0);
}

INSTANTIATE_TEST_SUITE_P(
    InvalidRanges, CosimInvalidMemoryRangeTest,
    ::testing::Values(
        InvalidRangeCase{
            .name = "ZeroLength",
            .start_address = 0x1000,
            .length = 0,
        },
        InvalidRangeCase{
            .name = "TopWordOverflow",
            .start_address = 0xffff'fffcu,
            .length = 8,
        },
        InvalidRangeCase{
            .name = "TopWordOneByteOverflow",
            .start_address = 0xffff'fffcu,
            .length = kInstructionBytes + 1,
        },
        InvalidRangeCase{
            .name = "MaxByteTwoByteOverflow",
            .start_address = 0xffff'ffffu,
            .length = 2,
        }),
    [](const ::testing::TestParamInfo<InvalidRangeCase>& info) {
      return std::string(info.param.name);
    });

TEST_F(CosimFixture, MemoryRegionApisAcceptTop32BitBoundaryRanges) {
  constexpr uint32_t kMaxByteAddress = 0xffff'ffffu;
  constexpr uint32_t kTopAlignedWordAddress = 0xffff'fffcu;
  constexpr uint32_t kPreviousWordAddress = 0xffff'fff8u;
  sim_config_t config_data = {
      .itcm_start_address = 0,
      .itcm_length = kDefaultItcmLength,
      .initial_misa_value = 0,
      .architecture = kCoreIntNPUM4,
  };
  ASSERT_EQ(mpact_config(&config_data), 0);

  EXPECT_EQ(mpact_add_memory_region(kMaxByteAddress, /*length=*/1,
                                    kMpactMemoryPermissionRead),
            0);
  EXPECT_EQ(mpact_add_memory_region(kTopAlignedWordAddress, kInstructionBytes,
                                    kMpactMemoryPermissionRead),
            0);
  EXPECT_EQ(mpact_add_load_store_range(kPreviousWordAddress, kInstructionBytes),
            0);
}
}  // namespace
