// Copyright 2023 Google LLC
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

#include "sim/renode/coreintnpu_renode.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

#include "sim/coreintnpu_top.h"
#include "sim/renode/coreintnpu_renode_register_info.h"
#include "sim/renode/renode_debug_interface.h"
#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "riscv/riscv_debug_info.h"
#include "mpact/sim/generic/core_debug_interface.h"
#include "mpact/sim/generic/data_buffer.h"
#include "mpact/sim/generic/instruction.h"

coreintnpu::sim::renode::RenodeDebugInterface* CreateCoreIntNPUSim(
    std::string name) {
  auto* top = new coreintnpu::sim::CoreIntNPURenode(name);
  return top;
}

coreintnpu::sim::renode::RenodeDebugInterface* CreateCoreIntNPUSim(
    std::string name, uint64_t memory_block_size_bytes,
    uint64_t memory_size_bytes, uint8_t** block_ptr_list) {
  auto* top = new coreintnpu::sim::CoreIntNPURenode(
      name, memory_block_size_bytes, memory_size_bytes, block_ptr_list);
  return top;
}

namespace coreintnpu::sim {

using HaltReasonValueType =
    mpact::sim::generic::CoreDebugInterface::HaltReasonValueType;
using RunStatus = mpact::sim::generic::CoreDebugInterface::RunStatus;
using Instruction = mpact::sim::generic::Instruction;
using RiscVDebugInfo = mpact::sim::riscv::RiscVDebugInfo;

CoreIntNPURenode::CoreIntNPURenode(std::string name) {
  coreintnpu_top_ = new CoreIntNPUTop(name);
}

CoreIntNPURenode::CoreIntNPURenode(std::string name,
                               uint64_t memory_block_size_bytes,
                               uint64_t memory_size_bytes,
                               uint8_t** block_ptr_list) {
  coreintnpu_top_ = new CoreIntNPUTop(name, memory_block_size_bytes,
                                  memory_size_bytes, block_ptr_list);
}

CoreIntNPURenode::~CoreIntNPURenode() { delete coreintnpu_top_; }

absl::Status CoreIntNPURenode::Halt() { return coreintnpu_top_->Halt(); }
absl::Status CoreIntNPURenode::Halt(HaltReason halt_reason) {
  return coreintnpu_top_->Halt(halt_reason);
}
absl::Status CoreIntNPURenode::Halt(HaltReasonValueType halt_reason) {
  return coreintnpu_top_->Halt(halt_reason);
}
absl::StatusOr<int> CoreIntNPURenode::Step(int num_steps) {
  return coreintnpu_top_->Step(num_steps);
}
absl::Status CoreIntNPURenode::Run() { return coreintnpu_top_->Run(); }
absl::Status CoreIntNPURenode::Wait() { return coreintnpu_top_->Wait(); }
absl::StatusOr<RunStatus> CoreIntNPURenode::GetRunStatus() {
  return coreintnpu_top_->GetRunStatus();
}
absl::StatusOr<HaltReasonValueType> CoreIntNPURenode::GetLastHaltReason() {
  return coreintnpu_top_->GetLastHaltReason();
}

absl::StatusOr<uint64_t> CoreIntNPURenode::ReadRegister(const std::string& name) {
  return coreintnpu_top_->ReadRegister(name);
}

absl::Status CoreIntNPURenode::WriteRegister(const std::string& name,
                                           uint64_t value) {
  return coreintnpu_top_->WriteRegister(name, value);
}

absl::StatusOr<size_t> CoreIntNPURenode::ReadMemory(uint64_t address, void* buf,
                                                  size_t length) {
  return coreintnpu_top_->ReadMemory(address, buf, length);
}

absl::StatusOr<size_t> CoreIntNPURenode::WriteMemory(uint64_t address,
                                                   const void* buf,
                                                   size_t length) {
  return coreintnpu_top_->WriteMemory(address, buf, length);
}

absl::StatusOr<mpact::sim::generic::DataBuffer*>
CoreIntNPURenode::GetRegisterDataBuffer(const std::string& name) {
  return coreintnpu_top_->GetRegisterDataBuffer(name);
}

bool CoreIntNPURenode::HasBreakpoint(uint64_t address) {
  return coreintnpu_top_->HasBreakpoint(address);
}

absl::Status CoreIntNPURenode::SetSwBreakpoint(uint64_t address) {
  return coreintnpu_top_->SetSwBreakpoint(address);
}

absl::Status CoreIntNPURenode::ClearSwBreakpoint(uint64_t address) {
  return coreintnpu_top_->ClearSwBreakpoint(address);
}

absl::Status CoreIntNPURenode::ClearAllSwBreakpoints() {
  return coreintnpu_top_->ClearAllSwBreakpoints();
}

absl::StatusOr<mpact::sim::generic::Instruction*>
CoreIntNPURenode::GetInstruction(uint64_t address) {
  return coreintnpu_top_->GetInstruction(address);
}

absl::StatusOr<std::string> CoreIntNPURenode::GetDisassembly(uint64_t address) {
  return coreintnpu_top_->GetDisassembly(address);
}

absl::Status CoreIntNPURenode::LoadImage(const std::string& image_path,
                                       uint64_t start_address) {
  return coreintnpu_top_->LoadImage(image_path, start_address);
}

absl::StatusOr<uint64_t> CoreIntNPURenode::ReadRegister(uint32_t reg_id) {
  auto ptr = RiscVDebugInfo::Instance()->debug_register_map().find(reg_id);
  if (ptr == RiscVDebugInfo::Instance()->debug_register_map().end()) {
    return absl::NotFoundError(
        absl::StrCat("Not found reg id: ", absl::Hex(reg_id)));
  }

  return ReadRegister(ptr->second);
}

absl::Status CoreIntNPURenode::WriteRegister(uint32_t reg_id, uint64_t value) {
  auto ptr = RiscVDebugInfo::Instance()->debug_register_map().find(reg_id);
  if (ptr == RiscVDebugInfo::Instance()->debug_register_map().end()) {
    return absl::NotFoundError(
        absl::StrCat("Not found reg id: ", absl::Hex(reg_id)));
  }

  return WriteRegister(ptr->second, value);
}

int32_t CoreIntNPURenode::GetRenodeRegisterInfoSize() const {
  return CoreIntNPURenodeRegisterInfo::GetRenodeRegisterInfo().size();
}

absl::Status CoreIntNPURenode::GetRenodeRegisterInfo(int32_t index,
                                                   int32_t max_len, char* name,
                                                   RenodeCpuRegister& info) {
  auto const& register_info =
      CoreIntNPURenodeRegisterInfo::GetRenodeRegisterInfo();
  if ((index < 0 || index >= register_info.size())) {
    return absl::OutOfRangeError(
        absl::StrCat("Register info index (", index, ") out of range"));
  }
  info = register_info[index];
  auto const& reg_map = RiscVDebugInfo::Instance()->debug_register_map();
  auto ptr = reg_map.find(info.index);
  if (ptr == reg_map.end()) {
    name[0] = '\0';
  } else {
    strncpy(name, ptr->second.c_str(), max_len);
  }

  return absl::OkStatus();
}

}  // namespace coreintnpu::sim
