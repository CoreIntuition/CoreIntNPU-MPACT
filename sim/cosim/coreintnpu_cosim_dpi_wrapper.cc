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

#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "sim/coreintnpu_architecture.h"
#include "sim/coreintnpu_simulator.h"
#include "sim/coreintnpu_v2_state.h"
#include "sim/cosim/coreintnpu_cosim_dpi.h"
#include "absl/log/check.h"
#include "absl/log/log.h"
#include "absl/status/status.h"
#include "absl/strings/str_format.h"
#include "absl/types/span.h"
#include "mpact/sim/generic/data_buffer.h"
#include "external/svdpi_h_file/file/svdpi.h"

using ::coreintnpu::sim::Architecture;
using ::coreintnpu::sim::CoreIntNPUSimulator;
using ::coreintnpu::sim::CoreIntNPUSimulatorOptions;
using ::coreintnpu::sim::CoreIntNPUV2State;
using ::coreintnpu::sim::MemoryPermission;

namespace {

static_assert(kMpactMemoryPermissionNone ==
              static_cast<uint32_t>(MemoryPermission::kNone));
static_assert(kMpactMemoryPermissionRead ==
              static_cast<uint32_t>(MemoryPermission::kRead));
static_assert(kMpactMemoryPermissionWrite ==
              static_cast<uint32_t>(MemoryPermission::kWrite));
static_assert(kMpactMemoryPermissionExecute ==
              static_cast<uint32_t>(MemoryPermission::kExecute));

// Returns true iff [start_address, start_address + length) is nonempty and fits
// within the 32-bit address space.
bool IsValidAddressRange32(uint32_t start_address, uint32_t length) {
  constexpr uint64_t kAddressSpaceSize32 = uint64_t{1} << 32;
  const uint64_t end_address = static_cast<uint64_t>(start_address) + length;
  return length != 0 && end_address <= kAddressSpaceSize32;
}

std::unique_ptr<CoreIntNPUSimulator> CreateConfiguredSimulator(
    const CoreIntNPUSimulatorOptions& options) {
  auto simulator = std::make_unique<CoreIntNPUSimulator>(options);
  CHECK_OK(simulator->WriteRegister("pc", options.itcm_start_address));
  return simulator;
}

class MpactHandle {
 public:
  MpactHandle() = default;

  bool Init(const sim_config_t* cosim_config) {
    if (is_initialized_) {
      LOG(ERROR) << "[DPI] Init: is_initialized_ is already true.";
      return false;
    }
    CoreIntNPUSimulatorOptions next_options = options_;
    if (cosim_config != nullptr) {
      if (!IsValidAddressRange32(cosim_config->itcm_start_address,
                                 cosim_config->itcm_length)) {
        LOG(ERROR) << absl::StreamFormat(
            "[DPI] Invalid ITCM region: start=0x%08x length=0x%x",
            cosim_config->itcm_start_address, cosim_config->itcm_length);
        return false;
      }
      // Read raw representation so invalid caller enum values from C/SV do not
      // trigger UBSan before validation.
      std::underlying_type_t<coreintnpu_architecture_t> raw_arch = 0;
      static_assert(sizeof(raw_arch) == sizeof(cosim_config->architecture));
      std::memcpy(&raw_arch, &cosim_config->architecture, sizeof(raw_arch));
      switch (raw_arch) {
        case kCoreIntNPUV2:
        case kCoreIntNPUM3:
        case kCoreIntNPUM4:
          break;
        default:
          LOG(ERROR) << "[DPI] Invalid architecture: " << raw_arch;
          return false;
      }
      next_options.architecture = static_cast<Architecture>(raw_arch);
      next_options.itcm_start_address = cosim_config->itcm_start_address;
      next_options.memory_regions.clear();
      next_options.memory_regions.push_back(
          {.start_address = cosim_config->itcm_start_address,
           .length = cosim_config->itcm_length,
           .permissions = MemoryPermission::kReadWriteExecute});
      next_options.initial_misa_value = cosim_config->initial_misa_value;
    }
    simulator_ = CreateConfiguredSimulator(next_options);
    options_ = std::move(next_options);
    is_initialized_ = true;
    return true;
  }

  absl::Status LoadProgram(const std::string& elf_file) {
    if (!is_initialized_) {
      return absl::FailedPreconditionError(
          "[DPI] LoadProgram: Simulator not initialized.");
    }
    return simulator_->LoadProgram(elf_file);
  }

  // Replaces `simulator_` with a fresh instance at
  // `options_.itcm_start_address` using `options_`, discarding loaded ELF/RAM
  // contents and architectural state.
  void Reset() {
    if (!is_initialized_) return;
    simulator_ = CreateConfiguredSimulator(options_);
  }

  // Clears all configured simulator memory regions and saved option ranges.
  void ClearMemoryRegions() {
    options_.memory_regions.clear();
    state()->ClearMemoryRegions();
    CHECK_OK(simulator_->top()->InvalidateDecodeCache());
  }

  // Validates [start_address, start_address + length) and permissions, then
  // registers the memory permission region in both `options_` and live state.
  bool AddMemoryRegion(uint32_t start_address, uint32_t length,
                       uint32_t permissions) {
    constexpr uint32_t kPermissionMask =
        static_cast<uint32_t>(MemoryPermission::kReadWriteExecute);
    if (!IsValidAddressRange32(start_address, length) ||
        (permissions & ~kPermissionMask) != 0) {
      LOG(ERROR) << absl::StreamFormat(
          "[DPI] Invalid memory region [0x%08x, +0x%x) or permissions 0x%x.",
          start_address, length, permissions);
      return false;
    }
    const auto memory_permissions = static_cast<MemoryPermission>(permissions);
    options_.memory_regions.push_back({.start_address = start_address,
                                       .length = length,
                                       .permissions = memory_permissions});
    state()->AddMemoryRegion(start_address, length, memory_permissions);
    CHECK_OK(simulator_->top()->InvalidateDecodeCache());
    return true;
  }

  CoreIntNPUV2State* state() const { return simulator_->state(); }
  CoreIntNPUSimulator* simulator() const { return simulator_.get(); }

  bool is_initialized() const { return is_initialized_; }

  coreintnpu_architecture_t architecture() const {
    switch (options_.architecture) {
      case Architecture::kM4:
        return kCoreIntNPUM4;
      case Architecture::kM3:
        return kCoreIntNPUM3;
      case Architecture::kV2:
        return kCoreIntNPUV2;
    }
  }

  uint32_t get_pc() {
    auto read_reg_status = simulator_->ReadRegister("pc");
    if (!read_reg_status.ok()) {
      LOG(ERROR) << "[DPI] get_pc: Failed to read PC: "
                 << read_reg_status.status().message();
      return 0;
    }
    return static_cast<uint32_t>(read_reg_status.value());
  }

 private:
  CoreIntNPUSimulatorOptions options_;
  std::unique_ptr<CoreIntNPUSimulator> simulator_;
  bool is_initialized_ = false;
};

MpactHandle* g_mpact_handle = nullptr;

// Validates that the global simulator handle exists and has been configured,
// returning nullptr and setting *error_code (-1 or -2) otherwise.
MpactHandle* RequireConfiguredHandle(const char* api_name, int* error_code) {
  if (g_mpact_handle == nullptr) {
    LOG(ERROR) << "[DPI] " << api_name << ": g_mpact_handle is null.";
    *error_code = -1;
    return nullptr;
  }
  if (!g_mpact_handle->is_initialized()) {
    LOG(WARNING) << "[DPI] " << api_name << ": mpact_config must be "
                 << "run before " << api_name << ".";
    *error_code = -2;
    return nullptr;
  }
  return g_mpact_handle;
}
}  // namespace

extern "C" {

int mpact_init() {
  if (g_mpact_handle != nullptr) {
    LOG(ERROR) << "[DPI] mpact_init: g_mpact_handle is not null. "
               << "mpact_fini() must be called first.";
    return -1;
  }
  g_mpact_handle = new MpactHandle();
  return 0;
}

int mpact_config(const sim_config_t* config) {
  if (g_mpact_handle == nullptr) {
    LOG(ERROR) << "[DPI] mpact_config: g_mpact_handle is null.";
    return -1;
  }
  if (g_mpact_handle->is_initialized()) {
    LOG(ERROR) << "[DPI] mpact_config: g_mpact_handle is already initialized.";
    return -1;
  }
  if (!g_mpact_handle->Init(config)) {
    return -1;
  }
  return 0;
}

int mpact_clear_memory_regions() {
  int error_code = 0;
  MpactHandle* handle =
      RequireConfiguredHandle("mpact_clear_memory_regions", &error_code);
  if (handle == nullptr) return error_code;
  handle->ClearMemoryRegions();
  return 0;
}

int mpact_add_memory_region(uint32_t start_address, uint32_t length,
                            uint32_t permissions) {
  int error_code = 0;
  MpactHandle* handle =
      RequireConfiguredHandle("mpact_add_memory_region", &error_code);
  if (handle == nullptr) return error_code;
  return handle->AddMemoryRegion(start_address, length, permissions) ? 0 : -3;
}

int mpact_add_load_store_range(uint32_t start_address, uint32_t length) {
  int error_code = 0;
  MpactHandle* handle =
      RequireConfiguredHandle("mpact_add_load_store_range", &error_code);
  if (handle == nullptr) return error_code;
  return handle->AddMemoryRegion(
             start_address, length,
             static_cast<uint32_t>(MemoryPermission::kReadWrite))
             ? 0
             : -3;
}

int mpact_load_program(const char* elf_file) {
  if (g_mpact_handle == nullptr) {
    LOG(ERROR) << "[DPI] mpact_load_program: g_mpact_handle is null.";
    return -1;
  }
  if (!g_mpact_handle->is_initialized()) {
    LOG(ERROR)
        << "[DPI] mpact_load_program: g_mpact_handle is not initialized.";
    return -1;
  }
  if (elf_file == nullptr) {
    LOG(ERROR) << "[DPI] mpact_init: received a null elf program.";
    return -1;
  }
  auto status = g_mpact_handle->LoadProgram(elf_file);
  if (!status.ok()) {
    LOG(ERROR) << "[DPI] Failed to load program " << elf_file << ": "
               << status.message();
    return -1;
  }
  return 0;
}

int mpact_reset() {
  if (g_mpact_handle == nullptr) {
    LOG(ERROR) << "[DPI] mpact_reset: g_mpact_handle is null.";
    return -1;
  }
  g_mpact_handle->Reset();
  return 0;
}

int mpact_step(const svLogicVecVal* instruction) {
  if (g_mpact_handle == nullptr) {
    LOG(ERROR) << "[DPI] mpact_step: g_mpact_handle is null.";
    return -1;
  }
  if (!g_mpact_handle->is_initialized()) {
    LOG(INFO) << "[DPI] mpact_step: Lazy initialization of g_mpact_handle. "
              << "Using default DTCM start address and length.";
    if (!g_mpact_handle->Init(nullptr)) {
      return -1;
    }
  }

  uint32_t inst_word = instruction->aval;
  if (!g_mpact_handle->simulator()
           ->WriteMemory(g_mpact_handle->get_pc(), &inst_word,
                         sizeof(inst_word))
           .ok()) {
    LOG(ERROR) << "[DPI] mpact_step: Failed to write instruction to memory.";
    return 1;
  }

  absl::StatusOr<int> step_res = g_mpact_handle->simulator()->Step(1);
  if (!step_res.ok()) {
    LOG(ERROR) << "[DPI] mpact_step: Failed to step the simulator.";
    return 2;
  }
  if (step_res.value() != 1) {
    LOG(ERROR) << "[DPI] mpact_step: Failed to step the simulator by 1 "
                  "instruction.";
    return 3;
  }
  return 0;
}

bool mpact_is_halted() {
  if (g_mpact_handle == nullptr) {
    LOG(ERROR) << "[DPI] mpact_is_halted: g_mpact_handle is null.";
    return false;
  }
  if (!g_mpact_handle->is_initialized()) {
    LOG(INFO) << "[DPI] mpact_is_halted: Lazy initialization of "
                 "g_mpact_handle.";
    g_mpact_handle->Init(nullptr);
  }
  LOG(ERROR) << "[DPI] mpact_is_halted: Unimplemented.";
  return false;
}

int mpact_get_vector_register(const char* name, svLogicVecVal* value) {
  if (value == nullptr) {
    LOG(ERROR) << "[DPI] mpact_get_vector_register: value is null.";
    return -1;
  }
  if (name == nullptr) {
    LOG(ERROR) << "[DPI] mpact_get_vector_register: name is null.";
    return -3;
  }
  if (g_mpact_handle == nullptr) {
    LOG(ERROR) << "[DPI] mpact_get_vector_register: g_mpact_handle is null.";
    return -2;
  }
  if (!g_mpact_handle->is_initialized()) {
    LOG(INFO) << "[DPI] mpact_get_vector_register: Lazy initialization of "
                 "g_mpact_handle.";
    if (!g_mpact_handle->Init(nullptr)) {
      return -1;
    }
  }

  absl::StatusOr<::mpact::sim::generic::DataBuffer*> vector_db =
      g_mpact_handle->simulator()->GetRegisterDataBuffer(name);
  if (!vector_db.ok()) {
    LOG(ERROR)
        << "[DPI] mpact_get_vector_register: Failed to get register data "
           "buffer: "
        << name;
    return -4;
  }

  absl::Span<uint32_t> vector_data = (*vector_db)->Get<uint32_t>();
  for (int i = 0; i < vector_data.size(); ++i) {
    value[i].aval = vector_data[i];
    value[i].bval = 0;
  }
  return 0;
}

int mpact_get_register(const char* name, uint32_t* value) {
  if (value == nullptr) {
    LOG(ERROR) << "[DPI] mpact_get_register: value is null.";
    return -1;
  }
  if (name == nullptr) {
    LOG(ERROR) << "[DPI] mpact_get_register: name is null.";
    return -3;
  }
  *value = 0;
  if (g_mpact_handle == nullptr) {
    LOG(ERROR) << "[DPI] mpact_get_register: g_mpact_handle is null.";
    return -2;
  }
  if (!g_mpact_handle->is_initialized()) {
    LOG(INFO) << "[DPI] mpact_get_register: Lazy initialization of "
                 "g_mpact_handle.";
    if (!g_mpact_handle->Init(nullptr)) {
      return -1;
    }
  }

  if (std::string(name) == "pc") {
    *value = g_mpact_handle->get_pc();
    return 0;
  }

  auto read_reg_status = g_mpact_handle->simulator()->ReadRegister(name);
  if (!read_reg_status.ok()) {
    LOG(ERROR) << "[DPI] mpact_get_register: Failed to read register: " << name;
    return -4;
  }
  // CoreIntNPU V2 is a 32bit system. RiscVTop::ReadRegister outputs 64bit values
  // for both 32bit and 64bit systems. We can safely cast the value to uint32_t.
  *value = static_cast<uint32_t>(*read_reg_status);
  return 0;
}

int mpact_set_register(const char* name, uint32_t value) {
  if (name == nullptr) {
    LOG(ERROR) << "[DPI] mpact_set_register: name is null.";
    return -3;
  }
  if (g_mpact_handle == nullptr) {
    LOG(ERROR) << "[DPI] mpact_set_register: g_mpact_handle is null.";
    return -2;
  }
  if (!g_mpact_handle->is_initialized()) {
    LOG(INFO) << "[DPI] mpact_set_register: Lazy initialization of "
                 "g_mpact_handle.";
    if (!g_mpact_handle->Init(nullptr)) {
      return -1;
    }
  }

  auto write_reg_status =
      g_mpact_handle->simulator()->WriteRegister(name, value);
  if (!write_reg_status.ok()) {
    LOG(ERROR) << "[DPI] mpact_set_register: Failed to write register: "
               << name;
    return -4;
  }
  return 0;
}

int mpact_get_architecture(coreintnpu_architecture_t* architecture) {
  if (g_mpact_handle == nullptr) {
    return -1;
  }
  if (architecture == nullptr) {
    return -1;
  }
  *architecture = g_mpact_handle->architecture();
  return 0;
}

int mpact_fini() {
  if (g_mpact_handle == nullptr) {
    LOG(ERROR) << "[DPI] mpact_fini: g_mpact_handle is null.";
    return -1;
  }
  delete g_mpact_handle;
  g_mpact_handle = nullptr;
  return 0;
}

}  // extern "C"
