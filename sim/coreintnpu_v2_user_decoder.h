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

#ifndef SIM_COREINTNPU_V2_USER_DECODER_H_
#define SIM_COREINTNPU_V2_USER_DECODER_H_

#include <cstdint>
#include <memory>

#include "sim/coreintnpu_v2_decoder.h"
#include "sim/coreintnpu_v2_encoding.h"
#include "sim/coreintnpu_v2_enums.h"
#include "sim/coreintnpu_v2_state.h"
#include "absl/base/nullability.h"
#include "riscv/riscv_generic_decoder.h"
#include "mpact/sim/generic/arch_state.h"
#include "mpact/sim/generic/data_buffer.h"
#include "mpact/sim/generic/decoder_interface.h"
#include "mpact/sim/generic/instruction.h"
#include "mpact/sim/generic/program_error.h"
#include "mpact/sim/util/memory/memory_interface.h"

namespace coreintnpu::sim {

// This is the factory class needed by the generated decoder. It is responsible
// for creating the decoder for each slot instance. Since the riscv architecture
// only has a single slot, it's a pretty simple class.
class CoreIntNPUV2IsaFactory
    : public ::coreintnpu::sim::isa32_v2::CoreIntNPUV2InstructionSetFactory {
  using ArchState = ::mpact::sim::generic::ArchState;
  using CoreintnpuV2Slot = ::coreintnpu::sim::isa32_v2::CoreintnpuV2Slot;

 public:
  std::unique_ptr<CoreintnpuV2Slot> CreateCoreintnpuV2Slot(
      ArchState* state) override {
    return std::make_unique<CoreintnpuV2Slot>(state);
  }
};

class CoreIntNPUV2UserDecoder : public ::mpact::sim::generic::DecoderInterface {
 public:
  using CoreIntNPUV2Encoding = ::coreintnpu::sim::CoreIntNPUV2Encoding;
  using CoreIntNPUV2InstructionSet =
      ::coreintnpu::sim::isa32_v2::CoreIntNPUV2InstructionSet;
  using CoreIntNPUV2State = ::coreintnpu::sim::CoreIntNPUV2State;
  using DataBuffer = ::mpact::sim::generic::DataBuffer;
  using Instruction = ::mpact::sim::generic::Instruction;
  using MemoryInterface = ::mpact::sim::util::MemoryInterface;
  using OpcodeEnum = ::coreintnpu::sim::isa32_v2::OpcodeEnum;
  using ProgramError = ::mpact::sim::generic::ProgramError;
  using RiscVGenericDecoder =
      ::mpact::sim::riscv::RiscVGenericDecoder<CoreIntNPUV2State, OpcodeEnum,
                                               CoreIntNPUV2Encoding,
                                               CoreIntNPUV2InstructionSet>;

  CoreIntNPUV2UserDecoder(CoreIntNPUV2State* /*absl_nonnull*/ state,
                        MemoryInterface* /*absl_nonnull*/ memory);
  ~CoreIntNPUV2UserDecoder() override;

  // Decodes an instruction at the given address.
  Instruction* DecodeInstruction(uint64_t address) override;

  // Returns the number of opcodes supported by this decoder.
  int GetNumOpcodes() const override;

  // Returns the name of the opcode at the given index.
  const char* GetOpcodeName(int index) const override;

 private:
  CoreIntNPUV2State* state_;
  MemoryInterface* memory_;
  DataBuffer* inst_db_;
  std::unique_ptr<ProgramError> decode_error_;
  std::unique_ptr<CoreIntNPUV2Encoding> coreintnpu_v2_encoding_;
  std::unique_ptr<CoreIntNPUV2IsaFactory> coreintnpu_v2_isa_factory_;
  std::unique_ptr<CoreIntNPUV2InstructionSet> coreintnpu_v2_isa_;
  std::unique_ptr<RiscVGenericDecoder> decoder_;
};

}  // namespace coreintnpu::sim

#endif  // SIM_COREINTNPU_V2_USER_DECODER_H_
