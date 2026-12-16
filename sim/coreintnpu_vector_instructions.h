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

#ifndef SIM_COREINTNPU_VECTOR_INSTRUCTIONS_H_
#define SIM_COREINTNPU_VECTOR_INSTRUCTIONS_H_

#include "mpact/sim/generic/instruction.h"

namespace coreintnpu::sim {

using mpact::sim::generic::Instruction;

// Vector 2-arg .vv, .vx arithmetic operations.
template <typename T>
void CoreIntNPUVAdd(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVSub(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVRSub(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVEq(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVNe(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVLt(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVLe(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVGt(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVGe(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVAbsd(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVMax(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVMin(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVAdd3(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVAdds(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVAddsu(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVSubs(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVSubsu(bool scalar, bool strip_mine, Instruction* inst);

template <typename Td, typename Ts>
void CoreIntNPUVAddw(bool scalar, bool strip_mine, Instruction* inst);

template <typename Td, typename Ts>
void CoreIntNPUVSubw(bool scalar, bool strip_mine, Instruction* inst);

template <typename Td, typename Ts2>
void CoreIntNPUVAcc(bool scalar, bool strip_mine, Instruction* inst);

template <typename Td, typename Ts>
void CoreIntNPUVPadd(bool strip_mine, Instruction* inst);

template <typename Td, typename Ts>
void CoreIntNPUVPsub(bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVHadd(bool scalar, bool strip_mine, bool round, Instruction* inst);

template <typename T>
void CoreIntNPUVHsub(bool scalar, bool strip_mine, bool round, Instruction* inst);

template <typename T>
void CoreIntNPUVAnd(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVOr(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVXor(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVRev(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVRor(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVMvp(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVSll(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVSra(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVSrl(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVShift(bool round, bool scalar, bool strip_mine,
                    Instruction* inst);

template <typename T>
void CoreIntNPUVNot(bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVClb(bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVClz(bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVCpop(bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVMv(bool strip_mine, Instruction* inst);

template <typename Td, typename Ts>
void CoreIntNPUVSrans(bool round, bool scalar, bool strip_mine,
                    Instruction* inst);

template <typename T>
void CoreIntNPUVMul(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVMuls(bool scalar, bool strip_mine, Instruction* inst);

template <typename Td, typename Ts>
void CoreIntNPUVMulw(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVMulh(bool scalar, bool strip_mine, bool round, Instruction* inst);

template <typename T>
void CoreIntNPUVDmulh(bool scalar, bool strip_mine, bool round, bool round_neg,
                    Instruction* inst);

template <typename T>
void CoreIntNPUVMacc(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVMadd(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVSlidevn(int index, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVSlidehn(int index, Instruction* inst);

template <typename T>
void CoreIntNPUVSlidevp(int index, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVSlidehp(int index, Instruction* inst);

template <typename T>
void CoreIntNPUVSel(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVEvn(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVOdd(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVEvnodd(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVZip(bool scalar, bool strip_mine, Instruction* inst);
}  // namespace coreintnpu::sim

#endif  // SIM_COREINTNPU_VECTOR_INSTRUCTIONS_H_
