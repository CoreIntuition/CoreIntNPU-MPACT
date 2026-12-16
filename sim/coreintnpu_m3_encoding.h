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

#ifndef SIM_COREINTNPU_M3_ENCODING_H_
#define SIM_COREINTNPU_M3_ENCODING_H_

#include <cstdint>

#include "sim/coreintnpu_m3_bin_decoder.h"
#include "sim/coreintnpu_m3_decoder.h"
#include "sim/coreintnpu_m3_enums.h"
#include "sim/coreintnpu_v2_encoding_template.h"
#include "sim/coreintnpu_v2_state.h"

namespace coreintnpu::sim {

class CoreIntNPUM3Encoding
    : public CoreIntNPUV2EncodingTemplate<
          ::coreintnpu::sim::isa32_m3::CoreIntNPUM3EncodingBase,
          ::coreintnpu::sim::isa32_m3::OpcodeEnum,
          ::coreintnpu::sim::isa32_m3::SlotEnum,
          ::coreintnpu::sim::isa32_m3::SourceOpEnum,
          ::coreintnpu::sim::isa32_m3::DestOpEnum,
          ::coreintnpu::sim::encoding_m3::Extractors> {
 public:
  using Base = CoreIntNPUV2EncodingTemplate<
      ::coreintnpu::sim::isa32_m3::CoreIntNPUM3EncodingBase,
      ::coreintnpu::sim::isa32_m3::OpcodeEnum,
      ::coreintnpu::sim::isa32_m3::SlotEnum,
      ::coreintnpu::sim::isa32_m3::SourceOpEnum,
      ::coreintnpu::sim::isa32_m3::DestOpEnum,
      ::coreintnpu::sim::encoding_m3::Extractors>;

  explicit CoreIntNPUM3Encoding(CoreIntNPUV2State* state) : Base(state) {}

  // Parses an instruction and determines the opcode.
  void ParseInstruction(uint32_t inst_word);
};

}  // namespace coreintnpu::sim

#endif  // SIM_COREINTNPU_M3_ENCODING_H_
