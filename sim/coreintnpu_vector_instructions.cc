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

#include "sim/coreintnpu_vector_instructions.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <limits>
#include <type_traits>

#include "sim/coreintnpu_state.h"
#include "absl/functional/bind_front.h"
#include "absl/log/check.h"
#include "absl/numeric/bits.h"
#include "absl/types/span.h"
#include "riscv/riscv_register.h"
#include "mpact/sim/generic/data_buffer.h"
#include "mpact/sim/generic/instruction.h"
#include "mpact/sim/generic/type_helpers.h"

namespace coreintnpu::sim {

using ::mpact::sim::generic::operator*;
using mpact::sim::generic::DataBuffer;
using mpact::sim::generic::GetInstructionSource;
using mpact::sim::riscv::RV32VectorDestinationOperand;

template <typename Vd, typename Vs1, typename Vs2>
Vd BinaryOpInvoke(std::function<Vd(Vs1, Vs2)> op, Vd vd, Vs1 vs1, Vs2 vs2) {
  return op(vs1, vs2);
}
template <typename Vd, typename Vs1, typename Vs2>
Vd BinaryOpInvoke(std::function<Vd(Vd, Vs1, Vs2)> op, Vd vd, Vs1 vs1, Vs2 vs2) {
  return op(vd, vs1, vs2);
}

template <typename Vd, typename Vs1, typename Vs2>
Vs1 CommonBinaryOpGetArg1(const Instruction* inst, bool scalar, int num_ops,
                          int op_index, int dst_element_index,
                          int dst_reg_index) {
  auto state = static_cast<CoreIntNPUState*>(inst->state());
  const int vector_size_in_bytes = state->vector_length() / 8;
  auto elts_per_register = vector_size_in_bytes / sizeof(Vs1);
  auto src_element_index = op_index * elts_per_register +
                           dst_element_index * sizeof(Vd) / sizeof(Vs1);
  if (sizeof(Vd) == sizeof(Vs1) && sizeof(Vs1) == 2 * sizeof(Vs2)) {
    // special case for VAcc instructions, which uses double the amount
    // of registers for Vs1, because it's 2x the size of Vs2.
    src_element_index += num_ops * elts_per_register * dst_reg_index;
  } else {
    src_element_index += dst_reg_index;
  }
  return GetInstructionSource<Vs1>(inst, 0, src_element_index);
}

template <typename Vd, typename Vs1, typename Vs2>
Vs2 CommonBinaryOpGetArg2(const Instruction* inst, bool scalar, int num_ops,
                          int op_index, int dst_element_index,
                          int dst_reg_index) {
  auto state = static_cast<CoreIntNPUState*>(inst->state());
  const int vector_size_in_bytes = state->vector_length() / 8;
  auto elts_per_register = vector_size_in_bytes / sizeof(Vs2);
  auto src_element_index = op_index * elts_per_register +
                           dst_element_index * sizeof(Vd) / sizeof(Vs2) +
                           dst_reg_index;
  return GetInstructionSource<Vs2>(inst, 1, scalar ? 0 : src_element_index);
}

template <typename T, typename Vd, typename Vs1, typename Vs2>
using SourceArgGetter =
    std::function<T(const Instruction* inst, bool scalar, int num_ops,
                    int op_index, int dst_element_index, int dst_reg_index)>;

template <bool halftype = false, bool widen_dst = false, typename Vd,
          typename Vs1, typename Vs2, typename... VDArgs>
void CoreIntNPUBinaryVectorOp(const Instruction* inst, bool scalar,
                            bool strip_mine,
                            std::function<Vd(VDArgs..., Vs1, Vs2)> op,
                            SourceArgGetter<Vs1, Vd, Vs1, Vs2> arg1_getter =
                                CommonBinaryOpGetArg1<Vd, Vs1, Vs2>,
                            SourceArgGetter<Vs2, Vd, Vs1, Vs2> arg2_getter =
                                CommonBinaryOpGetArg2<Vd, Vs1, Vs2>) {
  auto state = static_cast<CoreIntNPUState*>(inst->state());
  const int vector_size_in_bytes = state->vector_length() / 8;
  auto elts_per_dest_register = vector_size_in_bytes / sizeof(Vd);

  // For coreintnpu, stripmining issues 4 contiguous vector ops.
  auto num_ops = strip_mine ? 4 : 1;
  constexpr bool is_widen_op =
      (sizeof(Vd) > sizeof(Vs2) && !halftype) || widen_dst;
  // Widening requires 2 destination regs per op.
  constexpr size_t dest_regs_per_op = is_widen_op ? 2 : 1;
  // Special case for VADD3 op which is adding dest value to vs1 + vs2.
  constexpr bool is_reading_dest = sizeof...(VDArgs) == 1;
  auto vd = static_cast<RV32VectorDestinationOperand*>(inst->Destination(0));

  for (int op_index = 0; op_index < num_ops; ++op_index) {
    DataBuffer* dest_db[dest_regs_per_op];
    absl::Span<Vd> dest_span[dest_regs_per_op];

    for (int i = 0; i < dest_regs_per_op; ++i) {
      dest_db[i] = is_reading_dest
                       ? vd->CopyDataBuffer(op_index + i * num_ops)
                       : vd->AllocateDataBuffer(op_index + i * num_ops);
      dest_span[i] = dest_db[i]->template Get<Vd>();
    }

    for (int dst_element_index = 0; dst_element_index < elts_per_dest_register;
         ++dst_element_index) {
      for (int dst_reg_index = 0; dst_reg_index < dest_regs_per_op;
           ++dst_reg_index) {
        auto arg1 = arg1_getter(inst, scalar, num_ops, op_index,
                                dst_element_index, dst_reg_index);
        auto arg2 = arg2_getter(inst, scalar, num_ops, op_index,
                                dst_element_index, dst_reg_index);
        dest_span[dst_reg_index][dst_element_index] = BinaryOpInvoke(
            op, dest_span[dst_reg_index][dst_element_index], arg1, arg2);
      }
    }

    for (int i = 0; i < dest_regs_per_op; ++i) {
      dest_db[i]->Submit();
    }
  }
}

template <typename Vd, typename Vs>
void CoreIntNPUUnaryVectorOp(const Instruction* inst, bool strip_mine,
                           std::function<Vd(Vs)> op,
                           SourceArgGetter<Vs, Vd, Vs, Vs> arg_getter =
                               CommonBinaryOpGetArg1<Vd, Vs, Vs>) {
  auto state = static_cast<CoreIntNPUState*>(inst->state());
  const int vector_size_in_bytes = state->vector_length() / 8;
  auto elts_per_dest_register = vector_size_in_bytes / sizeof(Vd);

  // For coreintnpu, stripmining issues 4 contiguous vector ops.
  auto num_ops = strip_mine ? 4 : 1;
  auto vd = static_cast<RV32VectorDestinationOperand*>(inst->Destination(0));

  for (int op_index = 0; op_index < num_ops; ++op_index) {
    DataBuffer* dest_db = vd->AllocateDataBuffer(op_index);
    absl::Span<Vd> dest_span = dest_db->template Get<Vd>();

    for (int dst_element_index = 0; dst_element_index < elts_per_dest_register;
         ++dst_element_index) {
      auto arg = arg_getter(inst, false /* scalar */, num_ops, op_index,
                            dst_element_index, 0 /* dst_reg_index */);
      dest_span[dst_element_index] = op(arg);
    }

    dest_db->Submit();
  }
}

template <typename T>
void CoreIntNPUVAdd(bool scalar, bool strip_mine, Instruction* inst) {
  // Return vs1 + vs2.
  CoreIntNPUBinaryVectorOp(inst, scalar, strip_mine,
                         std::function<T(T, T)>([](T vs1, T vs2) -> T {
                           using UT = std::make_unsigned_t<T>;
                           // Cast to unsigned type before the operation to
                           // avoid undefined overflow behavior in intx_t.
                           UT uvs1 = static_cast<UT>(vs1);
                           UT uvs2 = static_cast<UT>(vs2);
                           return static_cast<T>(uvs1 + uvs2);
                         }));
}
template void CoreIntNPUVAdd<int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVAdd<int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVAdd<int32_t>(bool, bool, Instruction*);

template <typename T>
void CoreIntNPUVSub(bool scalar, bool strip_mine, Instruction* inst) {
  // Return vs1 - vs2.
  CoreIntNPUBinaryVectorOp(inst, scalar, strip_mine,
                         std::function<T(T, T)>([](T vs1, T vs2) -> T {
                           using UT = std::make_unsigned_t<T>;
                           // Cast to unsigned type before the operation to
                           // avoid undefined overflow behavior in intx_t.
                           UT uvs1 = static_cast<UT>(vs1);
                           UT uvs2 = static_cast<UT>(vs2);
                           return static_cast<T>(uvs1 - uvs2);
                         }));
}
template void CoreIntNPUVSub<int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVSub<int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVSub<int32_t>(bool, bool, Instruction*);

template <typename T>
void CoreIntNPUVRSub(bool scalar, bool strip_mine, Instruction* inst) {
  // Return vs2 - vs1.
  CoreIntNPUBinaryVectorOp(inst, scalar, strip_mine,
                         std::function<T(T, T)>([](T vs1, T vs2) -> T {
                           using UT = std::make_unsigned_t<T>;
                           // Cast to unsigned type before the operation to
                           // avoid undefined overflow behavior in intx_t.
                           UT uvs1 = static_cast<UT>(vs1);
                           UT uvs2 = static_cast<UT>(vs2);
                           return static_cast<T>(uvs2 - uvs1);
                         }));
}
template void CoreIntNPUVRSub<int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVRSub<int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVRSub<int32_t>(bool, bool, Instruction*);

template <typename T>
void CoreIntNPUVEq(bool scalar, bool strip_mine, Instruction* inst) {
  // Return 1 if vs1 and vs2 are equal, else returns 0.
  CoreIntNPUBinaryVectorOp(
      inst, scalar, strip_mine,
      std::function<T(T, T)>([](T vs1, T vs2) -> T { return vs1 == vs2; }));
}
template void CoreIntNPUVEq<int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVEq<int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVEq<int32_t>(bool, bool, Instruction*);

template <typename T>
void CoreIntNPUVNe(bool scalar, bool strip_mine, Instruction* inst) {
  // Return 1 if vs1 and vs2 are not equal, else return 0.
  CoreIntNPUBinaryVectorOp(
      inst, scalar, strip_mine,
      std::function<T(T, T)>([](T vs1, T vs2) -> T { return vs1 != vs2; }));
}
template void CoreIntNPUVNe<int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVNe<int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVNe<int32_t>(bool, bool, Instruction*);

template <typename T>
void CoreIntNPUVLt(bool scalar, bool strip_mine, Instruction* inst) {
  // Returns 1 if vs1 < vs2, else return 0.
  CoreIntNPUBinaryVectorOp(
      inst, scalar, strip_mine,
      std::function<T(T, T)>([](T vs1, T vs2) -> T { return vs1 < vs2; }));
}
template void CoreIntNPUVLt<int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVLt<int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVLt<int32_t>(bool, bool, Instruction*);
template void CoreIntNPUVLt<uint8_t>(bool, bool, Instruction*);
template void CoreIntNPUVLt<uint16_t>(bool, bool, Instruction*);
template void CoreIntNPUVLt<uint32_t>(bool, bool, Instruction*);

template <typename T>
void CoreIntNPUVLe(bool scalar, bool strip_mine, Instruction* inst) {
  // Returns 1 if vs1 <= vs2, else return 0.
  CoreIntNPUBinaryVectorOp(
      inst, scalar, strip_mine,
      std::function<T(T, T)>([](T vs1, T vs2) -> T { return vs1 <= vs2; }));
}
template void CoreIntNPUVLe<int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVLe<int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVLe<int32_t>(bool, bool, Instruction*);
template void CoreIntNPUVLe<uint8_t>(bool, bool, Instruction*);
template void CoreIntNPUVLe<uint16_t>(bool, bool, Instruction*);
template void CoreIntNPUVLe<uint32_t>(bool, bool, Instruction*);

template <typename T>
void CoreIntNPUVGt(bool scalar, bool strip_mine, Instruction* inst) {
  // Returns 1 if vs1 > vs2, else return 0.
  CoreIntNPUBinaryVectorOp(
      inst, scalar, strip_mine,
      std::function<T(T, T)>([](T vs1, T vs2) -> T { return vs1 > vs2; }));
}
template void CoreIntNPUVGt<int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVGt<int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVGt<int32_t>(bool, bool, Instruction*);
template void CoreIntNPUVGt<uint8_t>(bool, bool, Instruction*);
template void CoreIntNPUVGt<uint16_t>(bool, bool, Instruction*);
template void CoreIntNPUVGt<uint32_t>(bool, bool, Instruction*);

template <typename T>
void CoreIntNPUVGe(bool scalar, bool strip_mine, Instruction* inst) {
  // Returns 1 if vs1 >= vs2, else return 0.
  CoreIntNPUBinaryVectorOp(
      inst, scalar, strip_mine,
      std::function<T(T, T)>([](T vs1, T vs2) -> T { return vs1 >= vs2; }));
}
template void CoreIntNPUVGe<int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVGe<int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVGe<int32_t>(bool, bool, Instruction*);
template void CoreIntNPUVGe<uint8_t>(bool, bool, Instruction*);
template void CoreIntNPUVGe<uint16_t>(bool, bool, Instruction*);
template void CoreIntNPUVGe<uint32_t>(bool, bool, Instruction*);

template <typename T>
void CoreIntNPUVAbsd(bool scalar, bool strip_mine, Instruction* inst) {
  // Returns the absolute difference between vs1 and vs2.
  // Note: for signed(INTx_MAX - INTx_MIN) the result will be UINTx_MAX.
  CoreIntNPUBinaryVectorOp<false /* halftype */, false /* widen_dst */,
                         std::make_unsigned_t<T>, T, T>(
      inst, scalar, strip_mine,
      std::function<std::make_unsigned_t<T>(T, T)>(
          [](T vs1, T vs2) -> std::make_unsigned_t<T> {
            using UT = std::make_unsigned_t<T>;
            // Cast to unsigned type before the operation to avoid undefined
            // overflow behavior in intx_t.
            UT uvs1 = static_cast<UT>(vs1);
            UT uvs2 = static_cast<UT>(vs2);
            return vs1 > vs2 ? uvs1 - uvs2 : uvs2 - uvs1;
          }));
}
template void CoreIntNPUVAbsd<int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVAbsd<int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVAbsd<int32_t>(bool, bool, Instruction*);
template void CoreIntNPUVAbsd<uint8_t>(bool, bool, Instruction*);
template void CoreIntNPUVAbsd<uint16_t>(bool, bool, Instruction*);
template void CoreIntNPUVAbsd<uint32_t>(bool, bool, Instruction*);

template <typename T>
void CoreIntNPUVMax(bool scalar, bool strip_mine, Instruction* inst) {
  // Return the max of vs1 and vs2.
  CoreIntNPUBinaryVectorOp(inst, scalar, strip_mine,
                         std::function<T(T, T)>([](T vs1, T vs2) -> T {
                           return std::max(vs1, vs2);
                         }));
}
template void CoreIntNPUVMax<int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVMax<int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVMax<int32_t>(bool, bool, Instruction*);
template void CoreIntNPUVMax<uint8_t>(bool, bool, Instruction*);
template void CoreIntNPUVMax<uint16_t>(bool, bool, Instruction*);
template void CoreIntNPUVMax<uint32_t>(bool, bool, Instruction*);

template <typename T>
void CoreIntNPUVMin(bool scalar, bool strip_mine, Instruction* inst) {
  // Return the min of vs1 and vs2.
  CoreIntNPUBinaryVectorOp(inst, scalar, strip_mine,
                         std::function<T(T, T)>([](T vs1, T vs2) -> T {
                           return std::min(vs1, vs2);
                         }));
}
template void CoreIntNPUVMin<int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVMin<int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVMin<int32_t>(bool, bool, Instruction*);
template void CoreIntNPUVMin<uint8_t>(bool, bool, Instruction*);
template void CoreIntNPUVMin<uint16_t>(bool, bool, Instruction*);
template void CoreIntNPUVMin<uint32_t>(bool, bool, Instruction*);

template <typename T>
void CoreIntNPUVAdd3(bool scalar, bool strip_mine, Instruction* inst) {
  // Return the summation of vd, vs1, and vs2.
  CoreIntNPUBinaryVectorOp<false /* halftype */, false /* widen_dst */, T, T, T,
                         T>(
      inst, scalar, strip_mine,
      std::function<T(T, T, T)>([](T vd, T vs1, T vs2) -> T {
        using UT = std::make_unsigned_t<T>;
        UT uvs1 = static_cast<UT>(vs1);
        UT uvs2 = static_cast<UT>(vs2);
        UT uvd = static_cast<UT>(vd);
        return static_cast<T>(uvd + uvs1 + uvs2);
      }));
}
template void CoreIntNPUVAdd3<int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVAdd3<int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVAdd3<int32_t>(bool, bool, Instruction*);

// Helper function for Vadds (saturated signed addition).
// Uses unsigned arithmetic for the addition to avoid signed overflow, which,
// when compiled with --config=asan, will trigger an exception.
template <typename T>
inline T VAddsHelper(T vs1, T vs2) {
  using UT = std::make_unsigned_t<T>;
  UT uvs1 = static_cast<UT>(vs1);
  UT uvs2 = static_cast<UT>(vs2);
  UT usum = uvs1 + uvs2;
  T sum = static_cast<T>(usum);
  if (((vs1 ^ vs2) >= 0) && ((sum ^ vs1) < 0)) {
    return vs1 > 0 ? std::numeric_limits<T>::max()
                   : std::numeric_limits<T>::min();
  }
  return sum;
}

template <typename T>
void CoreIntNPUVAdds(bool scalar, bool strip_mine, Instruction* inst) {
  // Return saturated sum of vs1 and vs2.
  CoreIntNPUBinaryVectorOp(inst, scalar, strip_mine,
                         std::function<T(T, T)>(VAddsHelper<T>));
}
template void CoreIntNPUVAdds<int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVAdds<int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVAdds<int32_t>(bool, bool, Instruction*);

// Helper function for Vaddsu (saturated unsigned addition).
template <typename T>
inline T VAddsuHelper(T vs1, T vs2) {
  T sum = vs1 + vs2;
  if (sum < vs1) {
    sum = std::numeric_limits<T>::max();
  }
  return sum;
}

template <typename T>
void CoreIntNPUVAddsu(bool scalar, bool strip_mine, Instruction* inst) {
  // Return saturated sum of unsigned vs1 and vs2.
  CoreIntNPUBinaryVectorOp(inst, scalar, strip_mine,
                         std::function<T(T, T)>(VAddsuHelper<T>));
}
template void CoreIntNPUVAddsu<uint8_t>(bool, bool, Instruction*);
template void CoreIntNPUVAddsu<uint16_t>(bool, bool, Instruction*);
template void CoreIntNPUVAddsu<uint32_t>(bool, bool, Instruction*);

// Helper function for Vsubs (saturated signed subtraction).
template <typename T>
inline T VSubsHelper(T vs1, T vs2) {
  using UT = std::make_unsigned_t<T>;
  UT uvs1 = static_cast<UT>(vs1);
  UT uvs2 = static_cast<UT>(vs2);
  UT usub = uvs1 - uvs2;
  T sub = static_cast<T>(usub);
  if (((vs1 ^ vs2) < 0) && ((sub ^ vs2) >= 0)) {
    return vs2 < 0 ? std::numeric_limits<T>::max()
                   : std::numeric_limits<T>::min();
  }
  return sub;
}

template <typename T>
void CoreIntNPUVSubs(bool scalar, bool strip_mine, Instruction* inst) {
  // Return saturated sub of vs1 and vs2.
  CoreIntNPUBinaryVectorOp(inst, scalar, strip_mine,
                         std::function<T(T, T)>(VSubsHelper<T>));
}
template void CoreIntNPUVSubs<int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVSubs<int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVSubs<int32_t>(bool, bool, Instruction*);

template <typename T>
void CoreIntNPUVSubsu(bool scalar, bool strip_mine, Instruction* inst) {
  // Return saturated sub of unsigned vs1 and vs2.
  CoreIntNPUBinaryVectorOp(inst, scalar, strip_mine,
                         std::function<T(T, T)>([](T vs1, T vs2) -> T {
                           return vs1 < vs2 ? 0 : vs1 - vs2;
                         }));
}
template void CoreIntNPUVSubsu<uint8_t>(bool, bool, Instruction*);
template void CoreIntNPUVSubsu<uint16_t>(bool, bool, Instruction*);
template void CoreIntNPUVSubsu<uint32_t>(bool, bool, Instruction*);

template <typename Td, typename Ts>
void CoreIntNPUVAddw(bool scalar, bool strip_mine, Instruction* inst) {
  // Adds operands with widening.
  CoreIntNPUBinaryVectorOp(inst, scalar, strip_mine,
                         std::function<Td(Ts, Ts)>([](Ts vs1, Ts vs2) -> Td {
                           return static_cast<Td>(vs1) + static_cast<Td>(vs2);
                         }));
}
template void CoreIntNPUVAddw<int16_t, int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVAddw<int32_t, int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVAddw<uint16_t, uint8_t>(bool, bool, Instruction*);
template void CoreIntNPUVAddw<uint32_t, uint16_t>(bool, bool, Instruction*);

template <typename Td, typename Ts>
void CoreIntNPUVSubw(bool scalar, bool strip_mine, Instruction* inst) {
  // Subtracts operands with widening.
  CoreIntNPUBinaryVectorOp(inst, scalar, strip_mine,
                         std::function<Td(Ts, Ts)>([](Ts vs1, Ts vs2) -> Td {
                           return static_cast<Td>(vs1) - static_cast<Td>(vs2);
                         }));
}
template void CoreIntNPUVSubw<int16_t, int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVSubw<int32_t, int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVSubw<uint16_t, uint8_t>(bool, bool, Instruction*);
template void CoreIntNPUVSubw<uint32_t, uint16_t>(bool, bool, Instruction*);

template <typename Td, typename Ts2>
void CoreIntNPUVAcc(bool scalar, bool strip_mine, Instruction* inst) {
  // Accumulates operands with widening.
  CoreIntNPUBinaryVectorOp(
      inst, scalar, strip_mine,
      std::function<Td(Td, Ts2)>([](Td vs1, Ts2 vs2) -> Td {
        using UTd = std::make_unsigned_t<Td>;
        return static_cast<Td>(static_cast<UTd>(vs1) + static_cast<UTd>(vs2));
      }));
}
template void CoreIntNPUVAcc<int16_t, int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVAcc<int32_t, int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVAcc<uint16_t, uint8_t>(bool, bool, Instruction*);
template void CoreIntNPUVAcc<uint32_t, uint16_t>(bool, bool, Instruction*);

template <typename Vd, typename Vs1, typename Vs2>
Vs1 PackedBinaryOpGetArg1(const Instruction* inst, bool scalar, int num_ops,
                          int op_index, int dst_element_index,
                          int dst_reg_index) {
  auto state = static_cast<CoreIntNPUState*>(inst->state());
  const int vector_size_in_bytes = state->vector_length() / 8;
  auto elts_per_register = vector_size_in_bytes / sizeof(Vs1);
  auto src_element_index = op_index * elts_per_register +
                           dst_element_index * sizeof(Vd) / sizeof(Vs1);
  return GetInstructionSource<Vs1>(inst, 0, src_element_index);
}

template <typename Vd, typename Vs1, typename Vs2>
Vs2 PackedBinaryOpGetArg2(const Instruction* inst, bool scalar, int num_ops,
                          int op_index, int dst_element_index,
                          int dst_reg_index) {
  auto state = static_cast<CoreIntNPUState*>(inst->state());
  const int vector_size_in_bytes = state->vector_length() / 8;
  auto elts_per_register = vector_size_in_bytes / sizeof(Vs2);
  auto src_element_index = op_index * elts_per_register +
                           dst_element_index * sizeof(Vd) / sizeof(Vs2) + 1;
  return GetInstructionSource<Vs2>(inst, 0, src_element_index);
}

template <typename Td, typename Ts>
void CoreIntNPUVPadd(bool strip_mine, Instruction* inst) {
  // Adds lane pairs.
  CoreIntNPUBinaryVectorOp<true /* halftype */, false /* widen_dst */, Td, Ts,
                         Ts>(
      inst, false /* scalar */, strip_mine,
      std::function<Td(Ts, Ts)>([](Ts vs1, Ts vs2) -> Td {
        return static_cast<Td>(vs1) + static_cast<Td>(vs2);
      }),
      SourceArgGetter<Ts, Td, Ts, Ts>(PackedBinaryOpGetArg1<Td, Ts, Ts>),
      SourceArgGetter<Ts, Td, Ts, Ts>(PackedBinaryOpGetArg2<Td, Ts, Ts>));
}
template void CoreIntNPUVPadd<int16_t, int8_t>(bool, Instruction*);
template void CoreIntNPUVPadd<int32_t, int16_t>(bool, Instruction*);
template void CoreIntNPUVPadd<uint16_t, uint8_t>(bool, Instruction*);
template void CoreIntNPUVPadd<uint32_t, uint16_t>(bool, Instruction*);

template <typename Td, typename Ts>
void CoreIntNPUVPsub(bool strip_mine, Instruction* inst) {
  // Subtracts lane pairs.
  CoreIntNPUBinaryVectorOp<true /* halftype */, false /* widen_dst */, Td, Ts,
                         Ts>(
      inst, false /* scalar */, strip_mine,
      std::function<Td(Ts, Ts)>([](Ts vs1, Ts vs2) -> Td {
        return static_cast<Td>(vs1) - static_cast<Td>(vs2);
      }),
      SourceArgGetter<Ts, Td, Ts, Ts>(PackedBinaryOpGetArg1<Td, Ts, Ts>),
      SourceArgGetter<Ts, Td, Ts, Ts>(PackedBinaryOpGetArg2<Td, Ts, Ts>));
}
template void CoreIntNPUVPsub<int16_t, int8_t>(bool, Instruction*);
template void CoreIntNPUVPsub<int32_t, int16_t>(bool, Instruction*);
template void CoreIntNPUVPsub<uint16_t, uint8_t>(bool, Instruction*);
template void CoreIntNPUVPsub<uint32_t, uint16_t>(bool, Instruction*);

// Halving addition with optional rounding bit.
template <typename T>
T CoreIntNPUVHaddHelper(bool round, T vs1, T vs2) {
  using WT = typename mpact::sim::generic::WideType<T>::type;
  return static_cast<T>(
      (static_cast<WT>(vs1) + static_cast<WT>(vs2) + (round ? 1 : 0)) >> 1);
}

template <typename T>
void CoreIntNPUVHadd(bool scalar, bool strip_mine, bool round,
                   Instruction* inst) {
  CoreIntNPUBinaryVectorOp(
      inst, scalar, strip_mine,
      std::function<T(T, T)>(absl::bind_front(&CoreIntNPUVHaddHelper<T>, round)));
}
template void CoreIntNPUVHadd<int8_t>(bool, bool, bool, Instruction*);
template void CoreIntNPUVHadd<int16_t>(bool, bool, bool, Instruction*);
template void CoreIntNPUVHadd<int32_t>(bool, bool, bool, Instruction*);
template void CoreIntNPUVHadd<uint8_t>(bool, bool, bool, Instruction*);
template void CoreIntNPUVHadd<uint16_t>(bool, bool, bool, Instruction*);
template void CoreIntNPUVHadd<uint32_t>(bool, bool, bool, Instruction*);

// Halving subtraction with optional rounding bit.
template <typename T>
T CoreIntNPUVHsubHelper(bool round, T vs1, T vs2) {
  using WT = typename mpact::sim::generic::WideType<T>::type;
  return static_cast<T>(
      (static_cast<WT>(vs1) - static_cast<WT>(vs2) + (round ? 1 : 0)) >> 1);
}

template <typename T>
void CoreIntNPUVHsub(bool scalar, bool strip_mine, bool round,
                   Instruction* inst) {
  CoreIntNPUBinaryVectorOp(
      inst, scalar, strip_mine,
      std::function<T(T, T)>(absl::bind_front(&CoreIntNPUVHsubHelper<T>, round)));
}
template void CoreIntNPUVHsub<int8_t>(bool, bool, bool, Instruction*);
template void CoreIntNPUVHsub<int16_t>(bool, bool, bool, Instruction*);
template void CoreIntNPUVHsub<int32_t>(bool, bool, bool, Instruction*);
template void CoreIntNPUVHsub<uint8_t>(bool, bool, bool, Instruction*);
template void CoreIntNPUVHsub<uint16_t>(bool, bool, bool, Instruction*);
template void CoreIntNPUVHsub<uint32_t>(bool, bool, bool, Instruction*);

// Bitwise and.
template <typename T>
void CoreIntNPUVAnd(bool scalar, bool strip_mine, Instruction* inst) {
  CoreIntNPUBinaryVectorOp(
      inst, scalar, strip_mine,
      std::function<T(T, T)>([](T vs1, T vs2) -> T { return vs1 & vs2; }));
}
template void CoreIntNPUVAnd<uint8_t>(bool, bool, Instruction*);
template void CoreIntNPUVAnd<uint16_t>(bool, bool, Instruction*);
template void CoreIntNPUVAnd<uint32_t>(bool, bool, Instruction*);

// Bitwise or.
template <typename T>
void CoreIntNPUVOr(bool scalar, bool strip_mine, Instruction* inst) {
  CoreIntNPUBinaryVectorOp(
      inst, scalar, strip_mine,
      std::function<T(T, T)>([](T vs1, T vs2) -> T { return vs1 | vs2; }));
}
template void CoreIntNPUVOr<uint8_t>(bool, bool, Instruction*);
template void CoreIntNPUVOr<uint16_t>(bool, bool, Instruction*);
template void CoreIntNPUVOr<uint32_t>(bool, bool, Instruction*);

// Bitwise xor.
template <typename T>
void CoreIntNPUVXor(bool scalar, bool strip_mine, Instruction* inst) {
  CoreIntNPUBinaryVectorOp(
      inst, scalar, strip_mine,
      std::function<T(T, T)>([](T vs1, T vs2) -> T { return vs1 ^ vs2; }));
}
template void CoreIntNPUVXor<uint8_t>(bool, bool, Instruction*);
template void CoreIntNPUVXor<uint16_t>(bool, bool, Instruction*);
template void CoreIntNPUVXor<uint32_t>(bool, bool, Instruction*);

// Generalized reverse using bit ladder.
template <typename T>
void CoreIntNPUVRev(bool scalar, bool strip_mine, Instruction* inst) {
  CoreIntNPUBinaryVectorOp(
      inst, scalar, strip_mine, std::function<T(T, T)>([](T vs1, T vs2) -> T {
        T r = vs1;
        T count = vs2 & 0b11111;
        if (count & 1) r = ((r & 0x55555555) << 1) | ((r & 0xAAAAAAAA) >> 1);
        if (count & 2) r = ((r & 0x33333333) << 2) | ((r & 0xCCCCCCCC) >> 2);
        if (count & 4) r = ((r & 0x0F0F0F0F) << 4) | ((r & 0xF0F0F0F0) >> 4);
        if (sizeof(T) == 1) return r;
        if (count & 8) r = ((r & 0x00FF00FF) << 8) | ((r & 0xFF00FF00) >> 8);
        if (sizeof(T) == 2) return r;
        if (count & 16) r = ((r & 0x0000FFFF) << 16) | ((r & 0xFFFF0000) >> 16);
        return r;
      }));
}
template void CoreIntNPUVRev<uint8_t>(bool, bool, Instruction*);
template void CoreIntNPUVRev<uint16_t>(bool, bool, Instruction*);
template void CoreIntNPUVRev<uint32_t>(bool, bool, Instruction*);

// Cyclic rotation right using a bit ladder.
template <typename T>
void CoreIntNPUVRor(bool scalar, bool strip_mine, Instruction* inst) {
  CoreIntNPUBinaryVectorOp(
      inst, scalar, strip_mine, std::function<T(T, T)>([](T vs1, T vs2) -> T {
        T r = vs1;
        T count = vs2 & static_cast<T>(sizeof(T) * 8 - 1);
        for (auto shift : {1, 2, 4, 8, 16}) {
          if (count & shift) r = (r >> shift) | (r << (sizeof(T) * 8 - shift));
        }
        return r;
      }));
}
template void CoreIntNPUVRor<uint8_t>(bool, bool, Instruction*);
template void CoreIntNPUVRor<uint16_t>(bool, bool, Instruction*);
template void CoreIntNPUVRor<uint32_t>(bool, bool, Instruction*);

// Returns Arg1 as either vs1 or vs2 based on dst_reg_index.
template <typename Vd, typename Vs1, typename Vs2>
Vs1 VMvpOpGetArg1(const Instruction* inst, bool scalar, int num_ops,
                  int op_index, int dst_element_index, int dst_reg_index) {
  return dst_reg_index == 0
             ? CommonBinaryOpGetArg1<Vd, Vs1, Vs2>(
                   inst, scalar, num_ops, op_index, dst_element_index, 0)
             : CommonBinaryOpGetArg2<Vd, Vs1, Vs2>(
                   inst, scalar, num_ops, op_index, dst_element_index, 0);
}

// Copies a pair of registers.
template <typename T>
void CoreIntNPUVMvp(bool scalar, bool strip_mine, Instruction* inst) {
  CoreIntNPUBinaryVectorOp<false /* halftype */, true /* widen_dst */, T, T, T>(
      inst, scalar, strip_mine,
      std::function<T(T, T)>([](T vs1, T vs2) -> T { return vs1; }),
      SourceArgGetter<T, T, T, T>(VMvpOpGetArg1<T, T, T>),
      // Arg2 isn't used. We provide a custom getter here because the default
      // getter expects extra source registers for widening ops.
      SourceArgGetter<T, T, T, T>(VMvpOpGetArg1<T, T, T>));
}
template void CoreIntNPUVMvp<uint8_t>(bool, bool, Instruction*);
template void CoreIntNPUVMvp<uint16_t>(bool, bool, Instruction*);
template void CoreIntNPUVMvp<uint32_t>(bool, bool, Instruction*);

// Logical shift left.
template <typename T>
void CoreIntNPUVSll(bool scalar, bool strip_mine, Instruction* inst) {
  CoreIntNPUBinaryVectorOp(inst, scalar, strip_mine,
                         std::function<T(T, T)>([](T vs1, T vs2) -> T {
                           size_t shift = vs2 & (sizeof(T) * 8 - 1);
                           return vs1 << shift;
                         }));
}
template void CoreIntNPUVSll<uint8_t>(bool, bool, Instruction*);
template void CoreIntNPUVSll<uint16_t>(bool, bool, Instruction*);
template void CoreIntNPUVSll<uint32_t>(bool, bool, Instruction*);

// Arithmetic shift right.
template <typename T>
void CoreIntNPUVSra(bool scalar, bool strip_mine, Instruction* inst) {
  CoreIntNPUBinaryVectorOp(inst, scalar, strip_mine,
                         std::function<T(T, T)>([](T vs1, T vs2) -> T {
                           size_t shift = vs2 & (sizeof(T) * 8 - 1);
                           return vs1 >> shift;
                         }));
}
template void CoreIntNPUVSra<int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVSra<int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVSra<int32_t>(bool, bool, Instruction*);

// Logical shift right.
template <typename T>
void CoreIntNPUVSrl(bool scalar, bool strip_mine, Instruction* inst) {
  CoreIntNPUBinaryVectorOp(inst, scalar, strip_mine,
                         std::function<T(T, T)>([](T vs1, T vs2) -> T {
                           size_t shift = vs2 & (sizeof(T) * 8 - 1);
                           return vs1 >> shift;
                         }));
}
template void CoreIntNPUVSrl<uint8_t>(bool, bool, Instruction*);
template void CoreIntNPUVSrl<uint16_t>(bool, bool, Instruction*);
template void CoreIntNPUVSrl<uint32_t>(bool, bool, Instruction*);

// Logical and arithmetic left/right shift with saturating shift amount and
// result.
template <typename T>
T CoreIntNPUVShiftHelper(bool round, T vs1, T vs2) {
  using WT = typename mpact::sim::generic::WideType<T>::type;
  if (std::is_signed_v<T> == true) {
    constexpr int kMaxShiftBit = sizeof(T) * 8;
    int shamt = vs2;
    WT shift = vs1;
    if (!vs1) {
      return 0;
    } else if (vs1 < 0 && shamt >= kMaxShiftBit) {
      shift = -1 + round;
    } else if (vs1 > 0 && shamt >= kMaxShiftBit) {
      shift = 0;
    } else if (shamt > 0) {
      shift = (static_cast<WT>(vs1) +
               (round ? static_cast<WT>(1ll << (shamt - 1)) : 0)) >>
              shamt;
    } else {  // shamt < 0
      using UT = std::make_unsigned_t<T>;
      UT ushamt =
          static_cast<UT>(-shamt <= kMaxShiftBit ? -shamt : kMaxShiftBit);
      CHECK_LE(ushamt, kMaxShiftBit);
      CHECK_GE(ushamt, 0);
      // Use unsigned WideType to prevent undefined negative shift.
      using UWT = typename mpact::sim::generic::WideType<UT>::type;
      shift = static_cast<WT>(static_cast<UWT>(vs1) << ushamt);
    }
    T neg_max = std::numeric_limits<T>::min();
    T pos_max = std::numeric_limits<T>::max();
    bool neg_sat = vs1 < 0 && (shamt <= -kMaxShiftBit || shift < neg_max);
    bool pos_sat = vs1 > 0 && (shamt <= -kMaxShiftBit || shift > pos_max);
    if (neg_sat) return neg_max;
    if (pos_sat) return pos_max;
    return shift;
  }
  // unsigned.
  constexpr int kMaxShiftBit = sizeof(T) * 8;
  // Shift can be positive/negative.
  int shamt = static_cast<std::make_signed_t<T>>(vs2);
  WT shift = vs1;
  if (!vs1) {
    return 0;
  } else if (shamt > kMaxShiftBit) {
    shift = 0;
  } else if (shamt > 0) {
    shift = (static_cast<WT>(vs1) +
             (round ? static_cast<WT>(1ull << (shamt - 1)) : 0)) >>
            shamt;
  } else {
    using UT = std::make_unsigned_t<T>;
    UT ushamt = static_cast<UT>(-shamt <= kMaxShiftBit ? -shamt : kMaxShiftBit);
    shift = static_cast<WT>(vs1) << (ushamt);
  }
  T pos_max = std::numeric_limits<T>::max();
  bool pos_sat = vs1 && (shamt < -kMaxShiftBit || shift > pos_max);
  if (pos_sat) return pos_max;
  return shift;
}

template <typename T>
void CoreIntNPUVShift(bool round, bool scalar, bool strip_mine,
                    Instruction* inst) {
  CoreIntNPUBinaryVectorOp(inst, scalar, strip_mine,
                         std::function<T(T, T)>(absl::bind_front(
                             &CoreIntNPUVShiftHelper<T>, round)));
}
template void CoreIntNPUVShift<int8_t>(bool, bool, bool, Instruction*);
template void CoreIntNPUVShift<int16_t>(bool, bool, bool, Instruction*);
template void CoreIntNPUVShift<int32_t>(bool, bool, bool, Instruction*);
template void CoreIntNPUVShift<uint8_t>(bool, bool, bool, Instruction*);
template void CoreIntNPUVShift<uint16_t>(bool, bool, bool, Instruction*);
template void CoreIntNPUVShift<uint32_t>(bool, bool, bool, Instruction*);

// Bitwise not.
template <typename T>
void CoreIntNPUVNot(bool strip_mine, Instruction* inst) {
  CoreIntNPUUnaryVectorOp(inst, strip_mine,
                        std::function<T(T)>([](T vs) -> T { return ~vs; }));
}
template void CoreIntNPUVNot<int32_t>(bool, Instruction*);

// Count the leading bits.
template <typename T>
void CoreIntNPUVClb(bool strip_mine, Instruction* inst) {
  CoreIntNPUUnaryVectorOp(inst, strip_mine, std::function<T(T)>([](T vs) -> T {
                          return (vs & (1u << (sizeof(T) * 8 - 1)))
                                     ? absl::countl_one(vs)
                                     : absl::countl_zero(vs);
                        }));
}
template void CoreIntNPUVClb<uint8_t>(bool, Instruction*);
template void CoreIntNPUVClb<uint16_t>(bool, Instruction*);
template void CoreIntNPUVClb<uint32_t>(bool, Instruction*);

// Count the leading zeros.
template <typename T>
void CoreIntNPUVClz(bool strip_mine, Instruction* inst) {
  CoreIntNPUUnaryVectorOp(inst, strip_mine, std::function<T(T)>([](T vs) -> T {
                          return absl::countl_zero(vs);
                        }));
}
template void CoreIntNPUVClz<uint8_t>(bool, Instruction*);
template void CoreIntNPUVClz<uint16_t>(bool, Instruction*);
template void CoreIntNPUVClz<uint32_t>(bool, Instruction*);

// Count the set bits.
template <typename T>
void CoreIntNPUVCpop(bool strip_mine, Instruction* inst) {
  CoreIntNPUUnaryVectorOp(inst, strip_mine, std::function<T(T)>([](T vs) -> T {
                          return absl::popcount(vs);
                        }));
}
template void CoreIntNPUVCpop<uint8_t>(bool, Instruction*);
template void CoreIntNPUVCpop<uint16_t>(bool, Instruction*);
template void CoreIntNPUVCpop<uint32_t>(bool, Instruction*);

// Move a register.
template <typename T>
void CoreIntNPUVMv(bool strip_mine, Instruction* inst) {
  CoreIntNPUUnaryVectorOp(inst, strip_mine,
                        std::function<T(T)>([](T vs) -> T { return vs; }));
}
template void CoreIntNPUVMv<int32_t>(bool, Instruction*);

// Alternates Vs1 register used for odd/even destination indices.
template <typename Vd, typename Vs1, typename Vs2>
Vs1 VSransOpGetArg1(const Instruction* inst, bool scalar, int num_ops,
                    int op_index, int dst_element_index, int dst_reg_index) {
  static_assert(2 * sizeof(Vd) == sizeof(Vs1) || 4 * sizeof(Vd) == sizeof(Vs1));
  auto state = static_cast<CoreIntNPUState*>(inst->state());
  const int vector_size_in_bytes = state->vector_length() / 8;
  auto elts_per_register = vector_size_in_bytes / sizeof(Vs1);
  auto src_element_index = op_index * elts_per_register +
                           dst_element_index * sizeof(Vd) / sizeof(Vs1);

  if (sizeof(Vs1) / sizeof(Vd) == 2) {
    src_element_index +=
        dst_element_index & 1 ? num_ops * elts_per_register : 0;
  } else {  // sizeof(Vs1) / sizeof(Vd) == 4
    const int interleave[4] = {0, 2, 1, 3};
    src_element_index +=
        interleave[dst_element_index & 3] * num_ops * elts_per_register;
  }

  return GetInstructionSource<Vs1>(inst, 0, src_element_index);
}

// Arithmetic right shift with rounding and signed/unsigned saturation.
// Narrowing x2 or x4.
template <typename Td, typename Ts>
Td CoreIntNPUVSransHelper(bool round, Ts vs1, Td vs2) {
  static_assert(2 * sizeof(Td) == sizeof(Ts) || 4 * sizeof(Td) == sizeof(Ts));
  constexpr int src_bits = sizeof(Ts) * 8;
  vs2 &= (src_bits - 1);
  using WTs = typename mpact::sim::generic::WideType<Ts>::type;
  WTs res = (static_cast<WTs>(vs1) +
             (vs2 && round ? static_cast<WTs>(1ll << (vs2 - 1)) : 0)) >>
            vs2;

  bool neg_sat = res < std::numeric_limits<Td>::min();
  bool pos_sat = res > std::numeric_limits<Td>::max();
  bool zero = !vs1;
  if (neg_sat) return std::numeric_limits<Td>::min();
  if (pos_sat) return std::numeric_limits<Td>::max();
  if (zero) return 0;
  return res;
}

template <typename Td, typename Ts>
void CoreIntNPUVSrans(bool round, bool scalar, bool strip_mine,
                    Instruction* inst) {
  CoreIntNPUBinaryVectorOp(
      inst, scalar, strip_mine,
      std::function<Td(Ts, Td)>(
          absl::bind_front(&CoreIntNPUVSransHelper<Td, Ts>, round)),
      SourceArgGetter<Ts, Td, Ts, Td>(VSransOpGetArg1<Td, Ts, Td>));
}
template void CoreIntNPUVSrans<int8_t, int16_t>(bool, bool, bool, Instruction*);
template void CoreIntNPUVSrans<int16_t, int32_t>(bool, bool, bool, Instruction*);
template void CoreIntNPUVSrans<uint8_t, uint16_t>(bool, bool, bool, Instruction*);
template void CoreIntNPUVSrans<uint16_t, uint32_t>(bool, bool, bool,
                                                 Instruction*);
template void CoreIntNPUVSrans<int8_t, int32_t>(bool, bool, bool, Instruction*);
template void CoreIntNPUVSrans<uint8_t, uint32_t>(bool, bool, bool, Instruction*);

// Multiplication of vector elements.
template <typename T>
void CoreIntNPUVMul(bool scalar, bool strip_mine, Instruction* inst) {
  CoreIntNPUBinaryVectorOp(
      inst, scalar, strip_mine, std::function<T(T, T)>([](T vs1, T vs2) -> T {
        using WT = typename mpact::sim::generic::WideType<T>::type;

        return static_cast<T>(static_cast<WT>(vs1) * static_cast<WT>(vs2));
      }));
}
template void CoreIntNPUVMul<int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVMul<int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVMul<int32_t>(bool, bool, Instruction*);

// Multiplication of vector elements with saturation.
template <typename T>
void CoreIntNPUVMuls(bool scalar, bool strip_mine, Instruction* inst) {
  CoreIntNPUBinaryVectorOp(
      inst, scalar, strip_mine, std::function<T(T, T)>([](T vs1, T vs2) -> T {
        using WT = typename mpact::sim::generic::WideType<T>::type;
        WT result = static_cast<WT>(vs1) * static_cast<WT>(vs2);
        if (std::is_signed_v<T>) {
          result = std::max(
              static_cast<WT>(std::numeric_limits<T>::min()),
              std::min(static_cast<WT>(std::numeric_limits<T>::max()), result));
          return result;
        }

        result =
            std::min(static_cast<WT>(std::numeric_limits<T>::max()), result);
        return result;
      }));
}
template void CoreIntNPUVMuls<int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVMuls<int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVMuls<int32_t>(bool, bool, Instruction*);
template void CoreIntNPUVMuls<uint8_t>(bool, bool, Instruction*);
template void CoreIntNPUVMuls<uint16_t>(bool, bool, Instruction*);
template void CoreIntNPUVMuls<uint32_t>(bool, bool, Instruction*);

// Multiplication of vector elements with widening.
template <typename Td, typename Ts>
void CoreIntNPUVMulw(bool scalar, bool strip_mine, Instruction* inst) {
  CoreIntNPUBinaryVectorOp(inst, scalar, strip_mine,
                         std::function<Td(Ts, Ts)>([](Ts vs1, Ts vs2) -> Td {
                           return static_cast<Td>(vs1) * static_cast<Td>(vs2);
                         }));
}
template void CoreIntNPUVMulw<int16_t, int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVMulw<int32_t, int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVMulw<uint16_t, uint8_t>(bool, bool, Instruction*);
template void CoreIntNPUVMulw<uint32_t, uint16_t>(bool, bool, Instruction*);

// Multiplication of vector elements with widening and optional rounding.
// Returns high half.
template <typename T>
T CoreIntNPUVMulhHelper(bool round, T vs1, T vs2) {
  using WT = typename mpact::sim::generic::WideType<T>::type;
  constexpr int n = sizeof(T) * 8;

  WT result = static_cast<WT>(vs1) * static_cast<WT>(vs2);
  result += round ? static_cast<WT>(1ll << (n - 1)) : 0;
  return result >> n;
}

template <typename T>
void CoreIntNPUVMulh(bool scalar, bool strip_mine, bool round,
                   Instruction* inst) {
  CoreIntNPUBinaryVectorOp(
      inst, scalar, strip_mine,
      std::function<T(T, T)>(absl::bind_front(&CoreIntNPUVMulhHelper<T>, round)));
}
template void CoreIntNPUVMulh<int8_t>(bool, bool, bool, Instruction*);
template void CoreIntNPUVMulh<int16_t>(bool, bool, bool, Instruction*);
template void CoreIntNPUVMulh<int32_t>(bool, bool, bool, Instruction*);
template void CoreIntNPUVMulh<uint8_t>(bool, bool, bool, Instruction*);
template void CoreIntNPUVMulh<uint16_t>(bool, bool, bool, Instruction*);
template void CoreIntNPUVMulh<uint32_t>(bool, bool, bool, Instruction*);

// Saturating signed doubling multiply returning high half with optional
// rounding.
template <typename T>
T CoreIntNPUVDmulhHelper(bool round, bool round_neg, T vs1, T vs2) {
  constexpr int n = sizeof(T) * 8;
  using WT = typename mpact::sim::generic::WideType<T>::type;
  WT result = static_cast<WT>(vs1) * static_cast<WT>(vs2);
  if (round) {
    WT rnd = static_cast<WT>(0x40000000ll >> (32 - n));
    if (result < 0 && round_neg) {
      rnd = static_cast<WT>((-0x40000000ll) >> (32 - n));
    }
    result += rnd;
  }
  result >>= (n - 1);
  if (vs1 == std::numeric_limits<T>::min() &&
      vs2 == std::numeric_limits<T>::min()) {
    result = std::numeric_limits<T>::max();
  }
  return result;
}
template <typename T>
void CoreIntNPUVDmulh(bool scalar, bool strip_mine, bool round, bool round_neg,
                    Instruction* inst) {
  CoreIntNPUBinaryVectorOp(inst, scalar, strip_mine,
                         std::function<T(T, T)>(absl::bind_front(
                             &CoreIntNPUVDmulhHelper<T>, round, round_neg)));
}
template void CoreIntNPUVDmulh<int8_t>(bool, bool, bool, bool, Instruction*);
template void CoreIntNPUVDmulh<int16_t>(bool, bool, bool, bool, Instruction*);
template void CoreIntNPUVDmulh<int32_t>(bool, bool, bool, bool, Instruction*);

// Multiply accumulate.
template <typename T>
void CoreIntNPUVMacc(bool scalar, bool strip_mine, Instruction* inst) {
  CoreIntNPUBinaryVectorOp<false /* halftype */, false /* widen_dst */, T, T, T,
                         T>(
      inst, scalar, strip_mine,
      std::function<T(T, T, T)>([](T vd, T vs1, T vs2) -> T {
        using WT = typename mpact::sim::generic::WideType<T>::type;
        return static_cast<WT>(vd) +
               static_cast<WT>(vs1) * static_cast<WT>(vs2);
      }));
}
template void CoreIntNPUVMacc<int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVMacc<int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVMacc<int32_t>(bool, bool, Instruction*);

// Multiply add.
template <typename T>
void CoreIntNPUVMadd(bool scalar, bool strip_mine, Instruction* inst) {
  CoreIntNPUBinaryVectorOp<false /* halftype */, false /* widen_dst */, T, T, T,
                         T>(
      inst, scalar, strip_mine,
      std::function<T(T, T, T)>([](T vd, T vs1, T vs2) -> T {
        using WT = typename mpact::sim::generic::WideType<T>::type;
        return static_cast<WT>(vs1) +
               static_cast<WT>(vd) * static_cast<WT>(vs2);
      }));
}
template void CoreIntNPUVMadd<int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVMadd<int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVMadd<int32_t>(bool, bool, Instruction*);

// Computes slide index for next register and takes result from either vs1 or
// vs2.
template <typename T>
T VSlidenOpGetArg1(bool horizontal, int index, const Instruction* inst,
                   bool scalar, int num_ops, int op_index,
                   int dst_element_index, int dst_reg_index) {
  auto state = static_cast<CoreIntNPUState*>(inst->state());
  const int vector_size_in_bytes = state->vector_length() / 8;
  auto elts_per_register = vector_size_in_bytes / sizeof(T);

  using Interleave = struct {
    int register_num;
    int source_arg;
  };
  const Interleave interleave_start[2][4] = {{{0, 0}, {1, 0}, {2, 0}, {3, 0}},
                                             {{0, 0}, {1, 0}, {2, 0}, {3, 0}}};
  const Interleave interleave_end[2][4] = {{{0, 1}, {1, 1}, {2, 1}, {3, 1}},
                                           {{1, 0}, {2, 0}, {3, 0}, {0, 1}}};
  // Get the elements from the right up to `index`.
  // For the horizontal mode, it treats the stripmine `vm` register based on
  // `vs1` as a contiguous block, and only the first `index` elements from `vs2`
  // will be used.
  //
  // For the vertical mode, each stripmine vector register `op_index` is mapped
  // separatedly. it mimics the imaging tiling process shift of
  //   |--------|--------|
  //   | 4xVLEN | 4xVLEN |
  //   |  (vs1) |  (vs2) |
  //   |--------|--------|
  // The vertical mode can also support the non-stripmine version to handle
  // the last columns of the image.
  if (dst_element_index + index < elts_per_register) {
    auto src_element_index =
        interleave_start[horizontal][op_index].register_num *
            elts_per_register +
        dst_element_index + index;
    return GetInstructionSource<T>(
        inst, interleave_start[horizontal][op_index].source_arg,
        src_element_index);
  }

  auto src_element_index =
      interleave_end[horizontal][op_index].register_num * elts_per_register +
      dst_element_index + index - elts_per_register;
  return GetInstructionSource<T>(
      inst, interleave_end[horizontal][op_index].source_arg, src_element_index);
}

// Slide next register vertically by index.
template <typename T>
void CoreIntNPUVSlidevn(int index, bool strip_mine, Instruction* inst) {
  CoreIntNPUBinaryVectorOp(
      inst, false /* scalar */, strip_mine,
      std::function<T(T, T)>([](T vs1, T vs2) -> T { return vs1; }),
      SourceArgGetter<T, T, T, T>(absl::bind_front(
          VSlidenOpGetArg1<T>, false /* horizontal */, index)));
}
template void CoreIntNPUVSlidevn<int8_t>(int, bool, Instruction*);
template void CoreIntNPUVSlidevn<int16_t>(int, bool, Instruction*);
template void CoreIntNPUVSlidevn<int32_t>(int, bool, Instruction*);

// Slide next register horizontally by index.
template <typename T>
void CoreIntNPUVSlidehn(int index, Instruction* inst) {
  CoreIntNPUBinaryVectorOp(
      inst, false /* scalar */, true /* strip_mine */,
      std::function<T(T, T)>([](T vs1, T vs2) -> T { return vs1; }),
      SourceArgGetter<T, T, T, T>(
          absl::bind_front(VSlidenOpGetArg1<T>, true /* horizontal */, index)));
}
template void CoreIntNPUVSlidehn<int8_t>(int, Instruction*);
template void CoreIntNPUVSlidehn<int16_t>(int, Instruction*);
template void CoreIntNPUVSlidehn<int32_t>(int, Instruction*);

// Computes slide index for previous register and takes result from either vs1
// or vs2.
template <typename T>
T VSlidepOpGetArg1(bool horizontal, int index, const Instruction* inst,
                   bool scalar, int num_ops, int op_index,
                   int dst_element_index, int dst_reg_index) {
  auto state = static_cast<CoreIntNPUState*>(inst->state());
  const int vector_size_in_bytes = state->vector_length() / 8;
  auto elts_per_register = vector_size_in_bytes / sizeof(T);

  using Interleave = struct {
    int register_num;
    int source_arg;
  };
  const Interleave interleave_start[2][4] = {{{0, 0}, {1, 0}, {2, 0}, {3, 0}},
                                             {{3, 0}, {0, 1}, {1, 1}, {2, 1}}};
  const Interleave interleave_end[2][4] = {{{0, 1}, {1, 1}, {2, 1}, {3, 1}},
                                           {{0, 1}, {1, 1}, {2, 1}, {3, 1}}};
  // Get the elements from the left up to `index`.
  // For the horizontal mode, it treats the stripmine `vm` register based on
  // `vs2` as a contiguous block, and only the LAST `index` elements from
  // stripmine vm register based on `vs1` will be used AT THE BEGINNING.
  //
  // For the vertical mode, each stripmine vector register `op_index` is mapped
  // separatedly. it mimics the imaging tiling process shift of
  //   |--------|--------|
  //   | 4xVLEN | 4xVLEN |
  //   |  (vs1) |  (vs2) |
  //   |--------|--------|
  // The vertical mode can also support the non-stripmine version to handle
  // the last columns of the image.
  if (dst_element_index < index) {
    auto src_element_index =
        interleave_start[horizontal][op_index].register_num *
            elts_per_register +
        dst_element_index - index + elts_per_register;
    return GetInstructionSource<T>(
        inst, interleave_start[horizontal][op_index].source_arg,
        src_element_index);
  }

  auto src_element_index =
      interleave_end[horizontal][op_index].register_num * elts_per_register +
      dst_element_index - index;
  return GetInstructionSource<T>(
      inst, interleave_end[horizontal][op_index].source_arg, src_element_index);
}

// Slide previous register vertically by index.
template <typename T>
void CoreIntNPUVSlidevp(int index, bool strip_mine, Instruction* inst) {
  CoreIntNPUBinaryVectorOp(
      inst, false /* scalar */, strip_mine,
      std::function<T(T, T)>([](T vs1, T vs2) -> T { return vs1; }),
      SourceArgGetter<T, T, T, T>(absl::bind_front(
          VSlidepOpGetArg1<T>, false /* horizontal */, index)));
}
template void CoreIntNPUVSlidevp<int8_t>(int, bool, Instruction*);
template void CoreIntNPUVSlidevp<int16_t>(int, bool, Instruction*);
template void CoreIntNPUVSlidevp<int32_t>(int, bool, Instruction*);

// Slide previous register horizontally by index.
template <typename T>
void CoreIntNPUVSlidehp(int index, Instruction* inst) {
  CoreIntNPUBinaryVectorOp(
      inst, false /* scalar */, true /* strip_mine */,
      std::function<T(T, T)>([](T vs1, T vs2) -> T { return vs1; }),
      SourceArgGetter<T, T, T, T>(
          absl::bind_front(VSlidepOpGetArg1<T>, true /* horizontal */, index)));
}
template void CoreIntNPUVSlidehp<int8_t>(int, Instruction*);
template void CoreIntNPUVSlidehp<int16_t>(int, Instruction*);
template void CoreIntNPUVSlidehp<int32_t>(int, Instruction*);

template <typename T>
void CoreIntNPUVSel(bool scalar, bool strip_mine, Instruction* inst);

template <typename T>
void CoreIntNPUVSel(bool scalar, bool strip_mine, Instruction* inst) {
  // Select lanes from two operands with vector selection boolean.
  CoreIntNPUBinaryVectorOp<false /* halftype */, false /* widen_dst */, T, T, T,
                         T>(
      inst, scalar, strip_mine,
      std::function<T(T, T, T)>(
          [](T vd, T vs1, T vs2) -> T { return vs1 & 1 ? vd : vs2; }));
}
template void CoreIntNPUVSel<int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVSel<int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVSel<int32_t>(bool, bool, Instruction*);

// Returns even elements of concatenated registers.
template <typename T>
T VEvnOpGetArg1(const Instruction* inst, bool scalar, int num_ops, int op_index,
                int dst_element_index, int dst_reg_index) {
  auto state = static_cast<CoreIntNPUState*>(inst->state());
  const int vector_size_in_bytes = state->vector_length() / 8;
  const int elts_per_register = vector_size_in_bytes / sizeof(T);

  auto src_element_index =
      op_index * elts_per_register * 2 + dst_element_index * 2;
  const int elts_per_src = elts_per_register * num_ops;

  if (src_element_index < elts_per_src) {
    return GetInstructionSource<T>(inst, 0, src_element_index);
  }

  return GetInstructionSource<T>(inst, 1,
                                 scalar ? 0 : src_element_index - elts_per_src);
}

template <typename T>
void CoreIntNPUVEvn(bool scalar, bool strip_mine, Instruction* inst) {
  CoreIntNPUBinaryVectorOp<false /* halftype */, false /* widen_dst */, T, T, T>(
      inst, scalar, strip_mine,
      std::function<T(T, T)>([](T vs1, T vs2) -> T { return vs1; }),
      SourceArgGetter<T, T, T, T>(VEvnOpGetArg1<T>),
      SourceArgGetter<T, T, T, T>(VEvnOpGetArg1<T>));
}
template void CoreIntNPUVEvn<int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVEvn<int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVEvn<int32_t>(bool, bool, Instruction*);

// Returns odd elements of concatenated registers.
template <typename T>
T VOddOpGetArg1(const Instruction* inst, bool scalar, int num_ops, int op_index,
                int dst_element_index, int dst_reg_index) {
  auto state = static_cast<CoreIntNPUState*>(inst->state());
  const int vector_size_in_bytes = state->vector_length() / 8;
  const int elts_per_register = vector_size_in_bytes / sizeof(T);

  auto src_element_index =
      op_index * elts_per_register * 2 + dst_element_index * 2 + 1;
  const int elts_per_src = elts_per_register * num_ops;

  if (src_element_index < elts_per_src) {
    return GetInstructionSource<T>(inst, 0, src_element_index);
  }

  return GetInstructionSource<T>(inst, 1,
                                 scalar ? 0 : src_element_index - elts_per_src);
}

template <typename T>
void CoreIntNPUVOdd(bool scalar, bool strip_mine, Instruction* inst) {
  CoreIntNPUBinaryVectorOp<false /* halftype */, false /* widen_dst */, T, T, T>(
      inst, scalar, strip_mine,
      std::function<T(T, T)>([](T vs1, T vs2) -> T { return vs1; }),
      SourceArgGetter<T, T, T, T>(VOddOpGetArg1<T>),
      SourceArgGetter<T, T, T, T>(VOddOpGetArg1<T>));
}
template void CoreIntNPUVOdd<int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVOdd<int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVOdd<int32_t>(bool, bool, Instruction*);

// Returns evn/odd elements of concatenated registers based on dst_reg_index.
template <typename T>
T VEvnoddOpGetArg1(const Instruction* inst, bool scalar, int num_ops,
                   int op_index, int dst_element_index, int dst_reg_index) {
  return dst_reg_index == 0
             ? VEvnOpGetArg1<T>(inst, scalar, num_ops, op_index,
                                dst_element_index, dst_reg_index)
             : VOddOpGetArg1<T>(inst, scalar, num_ops, op_index,
                                dst_element_index, dst_reg_index);
}

template <typename T>
void CoreIntNPUVEvnodd(bool scalar, bool strip_mine, Instruction* inst) {
  CoreIntNPUBinaryVectorOp<false /* halftype */, true /* widen_dst */, T, T, T>(
      inst, scalar, strip_mine,
      std::function<T(T, T)>([](T vs1, T vs2) -> T { return vs1; }),
      SourceArgGetter<T, T, T, T>(VEvnoddOpGetArg1<T>),
      SourceArgGetter<T, T, T, T>(VEvnoddOpGetArg1<T>));
}
template void CoreIntNPUVEvnodd<int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVEvnodd<int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVEvnodd<int32_t>(bool, bool, Instruction*);

// Interleave even/odd lanes of two operands.
// Returns even elements of concatenated registers.
template <typename T>
T VZipOpGetArg1(const Instruction* inst, bool scalar, int num_ops, int op_index,
                int dst_element_index, int dst_reg_index) {
  auto state = static_cast<CoreIntNPUState*>(inst->state());
  const int vector_size_in_bytes = state->vector_length() / 8;
  const int elts_per_register = vector_size_in_bytes / sizeof(T);
  const int half_elts_per_register = elts_per_register / 2;

  // Only takes the even elements. For the stripmine version, the offset are
  // counted as half of the register size.
  auto src_element_index = op_index * half_elts_per_register +
                           dst_element_index / 2 +
                           dst_reg_index * half_elts_per_register * num_ops;

  if (dst_element_index & 1) {
    return GetInstructionSource<T>(inst, 1, scalar ? 0 : src_element_index);
  }

  return GetInstructionSource<T>(inst, 0, src_element_index);
}

template <typename T>
void CoreIntNPUVZip(bool scalar, bool strip_mine, Instruction* inst) {
  CoreIntNPUBinaryVectorOp<false /* halftype */, true /* widen_dst */, T, T, T>(
      inst, scalar, strip_mine,
      std::function<T(T, T)>([](T vs1, T vs2) -> T { return vs1; }),
      SourceArgGetter<T, T, T, T>(VZipOpGetArg1<T>),
      SourceArgGetter<T, T, T, T>(VZipOpGetArg1<T>));
}
template void CoreIntNPUVZip<int8_t>(bool, bool, Instruction*);
template void CoreIntNPUVZip<int16_t>(bool, bool, Instruction*);
template void CoreIntNPUVZip<int32_t>(bool, bool, Instruction*);
}  // namespace coreintnpu::sim
