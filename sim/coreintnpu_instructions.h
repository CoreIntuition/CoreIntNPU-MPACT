/*
 * Copyright 2023 Google LLC
 * Modifications Copyright 2026 CoreIntuition
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef SIM_COREINTNPU_INSTRUCTIONS_H_
#define SIM_COREINTNPU_INSTRUCTIONS_H_

#include "mpact/sim/generic/instruction.h"

// We define this empty namespace and using it so that coreintnpu_encoder
// can successfully resolve definitions for generic RiscV semfuncs.
namespace mpact::sim::riscv {}
using namespace mpact::sim::riscv;  // NOLINT

namespace coreintnpu::sim {

void CoreIntNPUIllegalInstruction(mpact::sim::generic::Instruction* inst);

void CoreIntNPUNopInstruction(mpact::sim::generic::Instruction* inst);

void CoreIntNPUIMpause(const mpact::sim::generic::Instruction* inst);

void CoreIntNPULogInstruction(int log_mode,
                            mpact::sim::generic::Instruction* inst);

template <typename T>
void CoreIntNPUIStore(mpact::sim::generic::Instruction* inst);

}  // namespace coreintnpu::sim

#endif  // SIM_COREINTNPU_INSTRUCTIONS_H_
