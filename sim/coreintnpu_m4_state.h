// Copyright 2026 Google LLC
// Modifications Copyright 2026 CoreIntuition
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     https://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#ifndef SIM_COREINTNPU_M4_STATE_H_
#define SIM_COREINTNPU_M4_STATE_H_

#include <memory>
#include <string>

#include "sim/coreintnpu_v2_state.h"  // IWYU pragma: export
#include "sim/coreintnpu_xstatus.h"
#include "riscv/riscv_state.h"
#include "mpact/sim/util/memory/memory_interface.h"

namespace coreintnpu::sim {

class CoreIntNPUM4State : public CoreIntNPUV2State {
 public:
  CoreIntNPUM4State(
      std::string id, ::mpact::sim::riscv::RiscVXlen xlen,
      ::mpact::sim::util::MemoryInterface* memory,
      ::mpact::sim::util::AtomicMemoryOpInterface* atomic_memory = nullptr);
  ~CoreIntNPUM4State() override;

  CoreIntNPUMStatus* mstatus() const {
    return static_cast<CoreIntNPUMStatus*>(mstatus_);
  }
};

std::unique_ptr<CoreIntNPUM4State> CreateCoreIntNPUM4State(
    std::string id, ::mpact::sim::riscv::RiscVXlen xlen,
    ::mpact::sim::util::MemoryInterface* memory,
    ::mpact::sim::util::AtomicMemoryOpInterface* atomic_memory = nullptr,
    const CoreIntNPUV2StateConfig* config = nullptr);

}  // namespace coreintnpu::sim

#endif  // SIM_COREINTNPU_M4_STATE_H_
