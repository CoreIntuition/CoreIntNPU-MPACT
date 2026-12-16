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

#include <assert.h>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <limits>
#include <type_traits>
#include <utility>
#include <vector>

#include "sim/test/coreintnpu_vector_instructions_test_base.h"
#include "googletest/include/gtest/gtest.h"
#include "absl/functional/bind_front.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "absl/types/span.h"
#include "mpact/sim/generic/instruction.h"

// This file contains the tests for testing coreintnpu vector binary instructions.

namespace {

using mpact::sim::generic::Instruction;

// Semantic functions.
using coreintnpu::sim::CoreIntNPUVAbsd;
using coreintnpu::sim::CoreIntNPUVAcc;
using coreintnpu::sim::CoreIntNPUVAdd;
using coreintnpu::sim::CoreIntNPUVAdd3;
using coreintnpu::sim::CoreIntNPUVAdds;
using coreintnpu::sim::CoreIntNPUVAddsu;
using coreintnpu::sim::CoreIntNPUVAddw;
using coreintnpu::sim::CoreIntNPUVAnd;
using coreintnpu::sim::CoreIntNPUVClb;
using coreintnpu::sim::CoreIntNPUVClz;
using coreintnpu::sim::CoreIntNPUVCpop;
using coreintnpu::sim::CoreIntNPUVDmulh;
using coreintnpu::sim::CoreIntNPUVEq;
using coreintnpu::sim::CoreIntNPUVEvn;
using coreintnpu::sim::CoreIntNPUVEvnodd;
using coreintnpu::sim::CoreIntNPUVGe;
using coreintnpu::sim::CoreIntNPUVGt;
using coreintnpu::sim::CoreIntNPUVHadd;
using coreintnpu::sim::CoreIntNPUVHsub;
using coreintnpu::sim::CoreIntNPUVLe;
using coreintnpu::sim::CoreIntNPUVLt;
using coreintnpu::sim::CoreIntNPUVMacc;
using coreintnpu::sim::CoreIntNPUVMadd;
using coreintnpu::sim::CoreIntNPUVMax;
using coreintnpu::sim::CoreIntNPUVMin;
using coreintnpu::sim::CoreIntNPUVMul;
using coreintnpu::sim::CoreIntNPUVMulh;
using coreintnpu::sim::CoreIntNPUVMuls;
using coreintnpu::sim::CoreIntNPUVMulw;
using coreintnpu::sim::CoreIntNPUVMv;
using coreintnpu::sim::CoreIntNPUVMvp;
using coreintnpu::sim::CoreIntNPUVNe;
using coreintnpu::sim::CoreIntNPUVNot;
using coreintnpu::sim::CoreIntNPUVOdd;
using coreintnpu::sim::CoreIntNPUVOr;
using coreintnpu::sim::CoreIntNPUVPadd;
using coreintnpu::sim::CoreIntNPUVPsub;
using coreintnpu::sim::CoreIntNPUVRev;
using coreintnpu::sim::CoreIntNPUVRor;
using coreintnpu::sim::CoreIntNPUVRSub;
using coreintnpu::sim::CoreIntNPUVSel;
using coreintnpu::sim::CoreIntNPUVShift;
using coreintnpu::sim::CoreIntNPUVSlidehn;
using coreintnpu::sim::CoreIntNPUVSlidehp;
using coreintnpu::sim::CoreIntNPUVSlidevn;
using coreintnpu::sim::CoreIntNPUVSlidevp;
using coreintnpu::sim::CoreIntNPUVSll;
using coreintnpu::sim::CoreIntNPUVSra;
using coreintnpu::sim::CoreIntNPUVSrans;
using coreintnpu::sim::CoreIntNPUVSrl;
using coreintnpu::sim::CoreIntNPUVSub;
using coreintnpu::sim::CoreIntNPUVSubs;
using coreintnpu::sim::CoreIntNPUVSubsu;
using coreintnpu::sim::CoreIntNPUVSubw;
using coreintnpu::sim::CoreIntNPUVXor;
using coreintnpu::sim::CoreIntNPUVZip;

constexpr bool kIsScalar = true;
constexpr bool kNonScalar = false;
constexpr bool kIsStripmine = true;
constexpr bool kNonStripmine = false;
constexpr bool kUnsigned = false;
constexpr bool kHalftypeOp = true;
constexpr bool kNonHalftypeOp = false;
constexpr bool kVmvpOp = true;
constexpr bool kNonVmvpOp = false;
constexpr bool kIsRounding = true;
constexpr bool kNonRounding = false;
constexpr bool kHorizontal = true;
constexpr bool kVertical = false;
constexpr bool kNonWidenDst = false;
constexpr bool kWidenDst = true;

class CoreIntNPUVectorInstructionsTest
    : public coreintnpu::sim::test::CoreIntNPUVectorInstructionsTestBase {
 public:
  template <template <typename, typename, typename> class F, typename TD,
            typename TS1, typename TS2>
  void CoreIntNPUVectorBinaryOpHelper(absl::string_view name) {
    const auto name_with_type =
        absl::StrCat(name, CoreIntNPUTestTypeSuffix<TD>());

    // Test [VV, VX].{M} variants
    for (auto scalar : {kNonScalar, kIsScalar}) {
      for (auto stripmine : {kNonStripmine, kIsStripmine}) {
        auto op_name = absl::StrCat(name_with_type, "V", scalar ? "X" : "V",
                                    stripmine ? "M" : "");
        BinaryOpTestHelper<TD, TS1, TS2>(
            absl::bind_front(F<TD, TS1, TS2>::CoreIntNPUOp, scalar, stripmine),
            op_name, scalar, stripmine, F<TD, TS1, TS2>::Op);
      }
    }
  }

  template <template <typename, typename, typename> class F, typename TD,
            typename TS1, typename TS2, typename TNext1, typename... TNext>
  void CoreIntNPUVectorBinaryOpHelper(absl::string_view name) {
    CoreIntNPUVectorBinaryOpHelper<F, TD, TS1, TS2>(name);
    CoreIntNPUVectorBinaryOpHelper<F, TNext1, TNext...>(name);
  }

  template <template <typename, typename, typename> class F,
            bool is_signed = true>
  void CoreIntNPUVectorBinaryOpHelper(absl::string_view name) {
    if (is_signed) {
      CoreIntNPUVectorBinaryOpHelper<F, int8_t, int8_t, int8_t, int16_t, int16_t,
                                   int16_t, int32_t, int32_t, int32_t>(name);
    } else {
      CoreIntNPUVectorBinaryOpHelper<F, uint8_t, uint8_t, uint8_t, uint16_t,
                                   uint16_t, uint16_t, uint32_t, uint32_t,
                                   uint32_t>(name);
    }
  }

  template <template <typename, typename, typename> class F, typename TD,
            typename TS1, typename TS2>
  void CoreIntNPUHalftypeVectorBinaryOpHelper(absl::string_view name) {
    const auto name_with_type =
        absl::StrCat(name, CoreIntNPUTestTypeSuffix<TD>());

    // Vector OP single vector.
    BinaryOpTestHelper<TD, TS1, TS2>(
        absl::bind_front(F<TD, TS1, TS2>::CoreIntNPUOp, kNonStripmine),
        absl::StrCat(name_with_type, "V"), kNonScalar, kNonStripmine,
        F<TD, TS1, TS2>::Op, kHalftypeOp);

    // Vector OP single vector stripmined.
    BinaryOpTestHelper<TD, TS1, TS2>(
        absl::bind_front(F<TD, TS1, TS2>::CoreIntNPUOp, kIsStripmine),
        absl::StrCat(name_with_type, "VM"), kNonScalar, kIsStripmine,
        F<TD, TS1, TS2>::Op, kHalftypeOp);
  }

  template <template <typename, typename, typename> class F, typename TD,
            typename TS1, typename TS2, typename TNext1, typename... TNext>
  void CoreIntNPUHalftypeVectorBinaryOpHelper(absl::string_view name) {
    CoreIntNPUHalftypeVectorBinaryOpHelper<F, TD, TS1, TS2>(name);
    CoreIntNPUHalftypeVectorBinaryOpHelper<F, TNext1, TNext...>(name);
  }

  template <template <typename, typename, typename> class F, typename T>
  void CoreIntNPUVectorShiftBinaryOpHelper(absl::string_view name) {
    const auto name_with_type = absl::StrCat(name, CoreIntNPUTestTypeSuffix<T>());

    // Test {R}.[VV, VX].{M} variants.
    for (auto rounding : {kNonRounding, kIsRounding}) {
      for (auto scalar : {kNonScalar, kIsScalar}) {
        for (auto stripmine : {kNonStripmine, kIsStripmine}) {
          auto op_name = absl::StrCat(name_with_type, rounding ? "R" : "", "V",
                                      scalar ? "X" : "V", stripmine ? "M" : "");
          BinaryOpTestHelper<T, T, T>(
              absl::bind_front(F<T, T, T>::CoreIntNPUOp, rounding, scalar,
                               stripmine),
              op_name, scalar, stripmine,
              absl::bind_front(F<T, T, T>::Op, rounding));
        }
      }
    }
  }

  template <template <typename, typename, typename> class F, typename T,
            typename TNext1, typename... TNext>
  void CoreIntNPUVectorShiftBinaryOpHelper(absl::string_view name) {
    CoreIntNPUVectorShiftBinaryOpHelper<F, T>(name);
    CoreIntNPUVectorShiftBinaryOpHelper<F, TNext1, TNext...>(name);
  }

  template <template <typename, typename> class F, typename TD, typename TS>
  void CoreIntNPUVectorUnaryOpHelper(absl::string_view name) {
    const auto name_with_type =
        absl::StrCat(name, CoreIntNPUTestTypeSuffix<TD>());

    // Vector OP single vector.
    UnaryOpTestHelper<TD, TS>(
        absl::bind_front(F<TD, TS>::CoreIntNPUOp, kNonStripmine),
        absl::StrCat(name_with_type, "V"), kNonStripmine, F<TD, TS>::Op);

    // Vector OP single vector stripmined.
    UnaryOpTestHelper<TD, TS>(
        absl::bind_front(F<TD, TS>::CoreIntNPUOp, kIsStripmine),
        absl::StrCat(name_with_type, "VM"), kIsStripmine, F<TD, TS>::Op);
  }

  template <template <typename, typename> class F, typename TD, typename TS,
            typename TNext1, typename... TNext>
  void CoreIntNPUVectorUnaryOpHelper(absl::string_view name) {
    CoreIntNPUVectorUnaryOpHelper<F, TD, TS>(name);
    CoreIntNPUVectorUnaryOpHelper<F, TNext1, TNext...>(name);
  }

  template <template <typename> class F, typename T>
  void CoreIntNPUSlideOpHelper(absl::string_view name, bool horizontal,
                             bool strip_mine) {
    const auto name_with_type = absl::StrCat(name, CoreIntNPUTestTypeSuffix<T>());

    for (int i = 1; i < 5; ++i) {
      BinaryOpTestHelper<T, T, T>(
          absl::bind_front(F<T>::CoreIntNPUOp, i, strip_mine),
          absl::StrCat(name_with_type, i, "V", strip_mine ? "M" : ""),
          kNonScalar, strip_mine, F<T>::Op,
          absl::bind_front(F<T>::kArgsGetter, horizontal, i), kNonHalftypeOp,
          kNonVmvpOp, kNonWidenDst);
    }
  }

  template <template <typename> class F, typename T, typename TNext1,
            typename... TNext>
  void CoreIntNPUSlideOpHelper(absl::string_view name, bool horizontal,
                             bool strip_mine) {
    CoreIntNPUSlideOpHelper<F, T>(name, horizontal, strip_mine);
    CoreIntNPUSlideOpHelper<F, TNext1, TNext...>(name, horizontal, strip_mine);
  }

  template <template <typename> class F, typename T>
  void CoreIntNPUShuffleOpHelper(absl::string_view name, bool widen_dst) {
    const auto name_with_type = absl::StrCat(name, CoreIntNPUTestTypeSuffix<T>());

    // Test [VV, VX].{M} variants.
    for (auto scalar : {kNonScalar, kIsScalar}) {
      for (auto stripmine : {kNonStripmine, kIsStripmine}) {
        auto op_name = absl::StrCat(name_with_type, "V", scalar ? "X" : "V",
                                    stripmine ? "M" : "");
        BinaryOpTestHelper<T, T, T>(
            absl::bind_front(F<T>::CoreIntNPUOp, scalar, stripmine), op_name,
            scalar, stripmine, F<T>::Op, F<T>::kArgsGetter, kNonHalftypeOp,
            kNonVmvpOp, widen_dst);
      }
    }
  }

  template <template <typename> class F, typename T, typename TNext1,
            typename... TNext>
  void CoreIntNPUShuffleOpHelper(absl::string_view name, bool widen_dst = false) {
    CoreIntNPUShuffleOpHelper<F, T>(name, widen_dst);
    CoreIntNPUShuffleOpHelper<F, TNext1, TNext...>(name, widen_dst);
  }
};

// Vector add.
template <typename Vd, typename Vs1, typename Vs2>
struct VAddOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    int64_t vs1_ext = static_cast<int64_t>(vs1);
    int64_t vs2_ext = static_cast<int64_t>(vs2);
    return static_cast<Vd>(vs1_ext + vs2_ext);
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVAdd<Vd>(scalar, strip_mine, inst);
  }
};
TEST_F(CoreIntNPUVectorInstructionsTest, VAdd) {
  CoreIntNPUVectorBinaryOpHelper<VAddOp>("VAdd");
}

// Vector subtract.
template <typename Vd, typename Vs1, typename Vs2>
struct VSubOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    int64_t vs1_ext = static_cast<int64_t>(vs1);
    int64_t vs2_ext = static_cast<int64_t>(vs2);
    return static_cast<Vd>(vs1_ext - vs2_ext);
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVSub<Vd>(scalar, strip_mine, inst);
  }
};
TEST_F(CoreIntNPUVectorInstructionsTest, VSub) {
  CoreIntNPUVectorBinaryOpHelper<VSubOp>("VSub");
}

// Vector reverse subtract.
template <typename Vd, typename Vs1, typename Vs2>
struct VRSubOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    int64_t vs1_ext = static_cast<int64_t>(vs1);
    int64_t vs2_ext = static_cast<int64_t>(vs2);
    return static_cast<Vd>(vs2_ext - vs1_ext);
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVRSub<Vd>(scalar, strip_mine, inst);
  }
};
TEST_F(CoreIntNPUVectorInstructionsTest, VRsub) {
  CoreIntNPUVectorBinaryOpHelper<VRSubOp>("VRsub");
}

// Vector equal.
template <typename Vd, typename Vs1, typename Vs2>
struct VEqOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) { return vs1 == vs2; }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVEq<Vd>(scalar, strip_mine, inst);
  }
};
TEST_F(CoreIntNPUVectorInstructionsTest, VEq) {
  CoreIntNPUVectorBinaryOpHelper<VEqOp>("VEq");
}

// Vector not equal.
template <typename Vd, typename Vs1, typename Vs2>
struct VNeOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) { return vs1 != vs2; }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVNe<Vd>(scalar, strip_mine, inst);
  }
};
TEST_F(CoreIntNPUVectorInstructionsTest, VNe) {
  CoreIntNPUVectorBinaryOpHelper<VNeOp>("VNe");
}

// Vector less than.
template <typename Vd, typename Vs1, typename Vs2>
struct VLtOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) { return vs1 < vs2; }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVLt<Vd>(scalar, strip_mine, inst);
  }
};
TEST_F(CoreIntNPUVectorInstructionsTest, VLt) {
  CoreIntNPUVectorBinaryOpHelper<VLtOp>("VLt");
}

// Vector less than unsigned.
TEST_F(CoreIntNPUVectorInstructionsTest, VLtu) {
  CoreIntNPUVectorBinaryOpHelper<VLtOp, kUnsigned>("VLtu");
}

// Vector less than or equal.
template <typename Vd, typename Vs1, typename Vs2>
struct VLeOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) { return vs1 <= vs2; }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVLe<Vd>(scalar, strip_mine, inst);
  }
};
TEST_F(CoreIntNPUVectorInstructionsTest, VLe) {
  CoreIntNPUVectorBinaryOpHelper<VLeOp>("VLe");
}

// Vector less than or equal unsigned.
TEST_F(CoreIntNPUVectorInstructionsTest, VLeu) {
  CoreIntNPUVectorBinaryOpHelper<VLeOp, kUnsigned>("VLeu");
}

// Vector greater than.
template <typename Vd, typename Vs1, typename Vs2>
struct VGtOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) { return vs1 > vs2; }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVGt<Vd>(scalar, strip_mine, inst);
  }
};
TEST_F(CoreIntNPUVectorInstructionsTest, VGt) {
  CoreIntNPUVectorBinaryOpHelper<VGtOp>("VGt");
}

// Vector greater than unsigned.
TEST_F(CoreIntNPUVectorInstructionsTest, VGtu) {
  CoreIntNPUVectorBinaryOpHelper<VGtOp, kUnsigned>("VGtu");
}

// Vector greater than or equal.
template <typename Vd, typename Vs1, typename Vs2>
struct VGeOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) { return vs1 >= vs2; }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVGe<Vd>(scalar, strip_mine, inst);
  }
};
TEST_F(CoreIntNPUVectorInstructionsTest, VGe) {
  CoreIntNPUVectorBinaryOpHelper<VGeOp>("VGe");
}

// Vector greater than or equal unsigned.
TEST_F(CoreIntNPUVectorInstructionsTest, VGeu) {
  CoreIntNPUVectorBinaryOpHelper<VGeOp, kUnsigned>("VGeu");
}

// Vector absolute difference.
template <typename Vd, typename Vs1, typename Vs2>
struct VAbsdOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    int64_t vs1_ext = static_cast<int64_t>(vs1);
    int64_t vs2_ext = static_cast<int64_t>(vs2);
    auto result = vs1_ext > vs2_ext ? vs1_ext - vs2_ext : vs2_ext - vs1_ext;
    return static_cast<Vd>(result);
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVAbsd<Vs1>(scalar, strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VAbsd) {
  CoreIntNPUVectorBinaryOpHelper<VAbsdOp, uint8_t, int8_t, int8_t, uint16_t,
                               int16_t, int16_t, uint32_t, int32_t, int32_t>(
      "VAbsd");
}

TEST_F(CoreIntNPUVectorInstructionsTest, VAbsdu) {
  CoreIntNPUVectorBinaryOpHelper<VAbsdOp, kUnsigned>("VAbsdu");
}

// Vector max.
template <typename Vd, typename Vs1, typename Vs2>
struct VMaxOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) { return std::max(vs1, vs2); }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVMax<Vd>(scalar, strip_mine, inst);
  }
};
TEST_F(CoreIntNPUVectorInstructionsTest, VMax) {
  CoreIntNPUVectorBinaryOpHelper<VMaxOp>("VMax");
}

// Vector max unsigned.
TEST_F(CoreIntNPUVectorInstructionsTest, VMaxu) {
  CoreIntNPUVectorBinaryOpHelper<VMaxOp, kUnsigned>("VMaxu");
}

// Vector min.
template <typename Vd, typename Vs1, typename Vs2>
struct VMinOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) { return std::min(vs1, vs2); }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVMin<Vd>(scalar, strip_mine, inst);
  }
};
TEST_F(CoreIntNPUVectorInstructionsTest, VMin) {
  CoreIntNPUVectorBinaryOpHelper<VMinOp>("VMin");
}

// Vector min unsigned.
TEST_F(CoreIntNPUVectorInstructionsTest, VMinu) {
  CoreIntNPUVectorBinaryOpHelper<VMinOp, kUnsigned>("VMinu");
}

// Vector add3.
template <typename Vd, typename Vs1, typename Vs2>
struct VAdd3Op {
  static Vd Op(Vd vd, Vs1 vs1, Vs2 vs2) {
    int64_t vs1_ext = static_cast<int64_t>(vs1);
    int64_t vs2_ext = static_cast<int64_t>(vs2);
    int64_t vd_ext = static_cast<int64_t>(vd);
    return static_cast<Vd>(vd_ext + vs1_ext + vs2_ext);
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVAdd3<Vd>(scalar, strip_mine, inst);
  }
};
TEST_F(CoreIntNPUVectorInstructionsTest, VAdd3) {
  CoreIntNPUVectorBinaryOpHelper<VAdd3Op>("VAdd3");
}

// Vector saturated add.
template <typename Vd, typename Vs1, typename Vs2>
struct VAddsOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    // typenames Vs1 and Vs2 can be up to int32_t. Promoting to int64_t to
    // prevent overflow.
    int64_t sum = static_cast<int64_t>(vs1) + static_cast<int64_t>(vs2);
    return std::min<int64_t>(
        std::max<int64_t>(std::numeric_limits<Vd>::min(), sum),
        std::numeric_limits<Vd>::max());
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVAdds<Vd>(scalar, strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VAdds) {
  CoreIntNPUVectorBinaryOpHelper<VAddsOp>("VAdds");
}

// Vector saturated unsigned add.
template <typename Vd, typename Vs1, typename Vs2>
struct VAddsuOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    uint64_t sum = static_cast<uint64_t>(vs1) + static_cast<uint64_t>(vs2);
    return std::min<uint64_t>(std::numeric_limits<Vd>::max(), sum);
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVAddsu<Vd>(scalar, strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VAddsu) {
  CoreIntNPUVectorBinaryOpHelper<VAddsuOp, kUnsigned>("VAddsu");
}

// Vector saturated sub.
template <typename Vd, typename Vs1, typename Vs2>
struct VSubsOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    // typenames Vs1 and Vs2 can be up to int32_t. Promoting to int64_t to
    // prevent overflow.
    int64_t sub = static_cast<int64_t>(vs1) - static_cast<int64_t>(vs2);
    return std::min<int64_t>(
        std::max<int64_t>(std::numeric_limits<Vd>::min(), sub),
        std::numeric_limits<Vd>::max());
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVSubs<Vd>(scalar, strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VSubs) {
  CoreIntNPUVectorBinaryOpHelper<VSubsOp>("VSubs");
}

// Vector saturated unsigned sub.
template <typename Vd, typename Vs1, typename Vs2>
struct VSubsuOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) { return vs1 < vs2 ? 0 : vs1 - vs2; }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVSubsu<Vd>(scalar, strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VSubsu) {
  CoreIntNPUVectorBinaryOpHelper<VSubsuOp, kUnsigned>("VSubsu");
}

// Vector addition with widening.
template <typename Vd, typename Vs1, typename Vs2>
struct VAddwOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    return static_cast<Vd>(vs1) + static_cast<Vd>(vs2);
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVAddw<Vd, Vs1>(scalar, strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VAddw) {
  CoreIntNPUVectorBinaryOpHelper<VAddwOp, int16_t, int8_t, int8_t, int32_t,
                               int16_t, int16_t>("VAddwOp");
}

TEST_F(CoreIntNPUVectorInstructionsTest, VAddwu) {
  CoreIntNPUVectorBinaryOpHelper<VAddwOp, uint16_t, uint8_t, uint8_t, uint32_t,
                               uint16_t, uint16_t>("VAddwuOp");
}

// Vector subtraction with widening.
template <typename Vd, typename Vs1, typename Vs2>
struct VSubwOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    return static_cast<Vd>(vs1) - static_cast<Vd>(vs2);
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVSubw<Vd, Vs1>(scalar, strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VSubw) {
  CoreIntNPUVectorBinaryOpHelper<VSubwOp, int16_t, int8_t, int8_t, int32_t,
                               int16_t, int16_t>("VSubwOp");
}

TEST_F(CoreIntNPUVectorInstructionsTest, VSubwu) {
  CoreIntNPUVectorBinaryOpHelper<VSubwOp, uint16_t, uint8_t, uint8_t, uint32_t,
                               uint16_t, uint16_t>("VSubwuOp");
}

// Vector accumulate with widening.
template <typename Vd, typename Vs1, typename Vs2>
struct VAccOp {
  static Vd Op(Vd vs1, Vs2 vs2) {
    int64_t vs1_ext = static_cast<int64_t>(vs1);
    int64_t vs2_ext = static_cast<int64_t>(vs2);
    return static_cast<Vd>(vs1_ext + vs2_ext);
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVAcc<Vd, Vs2>(scalar, strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VAcc) {
  CoreIntNPUVectorBinaryOpHelper<VAccOp, int16_t, int16_t, int8_t, int32_t,
                               int32_t, int16_t>("VAccOp");
}

TEST_F(CoreIntNPUVectorInstructionsTest, VAccu) {
  CoreIntNPUVectorBinaryOpHelper<VAccOp, uint16_t, uint16_t, uint8_t, uint32_t,
                               uint32_t, uint16_t>("VAccuOp");
}

// Selects pairs from register
template <typename T>
static std::pair<T, T> PairwiseOpArgsGetter(
    int num_ops, int op_num, int dest_reg_sub_index, int element_index,
    int vd_size, bool widen_dst, int src1_widen_factor, int vs1_size,
    const std::vector<T>& vs1_value, int vs2_size, bool s2_scalar,
    const std::vector<T>& vs2_value, T rs2_value, bool halftype_op,
    bool vmvp_op) {
  int start_index = (op_num * vs1_size) + (2 * element_index);
  if (dest_reg_sub_index == 0) {
    return {vs1_value[start_index], vs1_value[start_index + 1]};
  }

  return {vs2_value[start_index], vs2_value[start_index + 1]};
}

// Vector packed add
template <typename Vd, typename Vs1, typename Vs2>
struct VPaddOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    return static_cast<Vd>(vs1) + static_cast<Vd>(vs2);
  }
  static void CoreIntNPUOp(bool strip_mine, Instruction* inst) {
    CoreIntNPUVPadd<Vd, Vs2>(strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VPadd) {
  CoreIntNPUHalftypeVectorBinaryOpHelper<VPaddOp, int16_t, int8_t, int8_t,
                                       int32_t, int16_t, int16_t>("VPaddOp");
}

TEST_F(CoreIntNPUVectorInstructionsTest, VPaddu) {
  CoreIntNPUHalftypeVectorBinaryOpHelper<VPaddOp, uint16_t, uint8_t, uint8_t,
                                       uint32_t, uint16_t, uint16_t>("VPaddOp");
}

// Vector packed sub
template <typename Vd, typename Vs1, typename Vs2>
struct VPsubOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    return static_cast<Vd>(vs1) - static_cast<Vd>(vs2);
  }
  static void CoreIntNPUOp(bool strip_mine, Instruction* inst) {
    CoreIntNPUVPsub<Vd, Vs2>(strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VPsub) {
  CoreIntNPUHalftypeVectorBinaryOpHelper<VPsubOp, int16_t, int8_t, int8_t,
                                       int32_t, int16_t, int16_t>("VPsubOp");
}

TEST_F(CoreIntNPUVectorInstructionsTest, VPsubu) {
  CoreIntNPUHalftypeVectorBinaryOpHelper<VPsubOp, uint16_t, uint8_t, uint8_t,
                                       uint32_t, uint16_t, uint16_t>("VPsubOp");
}

// Vector halving addition.
template <typename Vd, typename Vs1, typename Vs2>
struct VHaddOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    if (std::is_signed_v<Vd>) {
      return static_cast<Vd>(
          (static_cast<int64_t>(vs1) + static_cast<int64_t>(vs2)) >> 1);
    }

    return static_cast<Vd>(
        (static_cast<uint64_t>(vs1) + static_cast<uint64_t>(vs2)) >> 1);
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVHadd<Vd>(scalar, strip_mine, false /* round */, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VHadd) {
  CoreIntNPUVectorBinaryOpHelper<VHaddOp>("VHadd");
}

TEST_F(CoreIntNPUVectorInstructionsTest, VHaddu) {
  CoreIntNPUVectorBinaryOpHelper<VHaddOp, kUnsigned>("VHaddu");
}

// Vector halving addition with rounding.
template <typename Vd, typename Vs1, typename Vs2>
struct VHaddrOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    if (std::is_signed_v<Vd>) {
      return static_cast<Vd>(
          (static_cast<int64_t>(vs1) + static_cast<int64_t>(vs2) + 1) >> 1);
    }

    return static_cast<Vd>(
        (static_cast<uint64_t>(vs1) + static_cast<uint64_t>(vs2) + 1) >> 1);
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVHadd<Vd>(scalar, strip_mine, true /* round */, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VHaddr) {
  CoreIntNPUVectorBinaryOpHelper<VHaddrOp>("VHaddr");
}

TEST_F(CoreIntNPUVectorInstructionsTest, VHaddur) {
  CoreIntNPUVectorBinaryOpHelper<VHaddrOp, kUnsigned>("VHaddur");
}

// Vector halving subtraction.
template <typename Vd, typename Vs1, typename Vs2>
struct VHsubOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    if (std::is_signed_v<Vd>) {
      return static_cast<Vd>(
          (static_cast<int64_t>(vs1) - static_cast<int64_t>(vs2)) >> 1);
    }

    return static_cast<Vd>(
        (static_cast<uint64_t>(vs1) - static_cast<uint64_t>(vs2)) >> 1);
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVHsub<Vd>(scalar, strip_mine, false /* round */, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VHsub) {
  CoreIntNPUVectorBinaryOpHelper<VHsubOp>("VHsub");
}

TEST_F(CoreIntNPUVectorInstructionsTest, VHsubu) {
  CoreIntNPUVectorBinaryOpHelper<VHsubOp, kUnsigned>("VHsubu");
}

// Vector halving subtraction with rounding.
template <typename Vd, typename Vs1, typename Vs2>
struct VHsubrOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    if (std::is_signed_v<Vd>) {
      return static_cast<Vd>(
          (static_cast<int64_t>(vs1) - static_cast<int64_t>(vs2) + 1) >> 1);
    }

    return static_cast<Vd>(
        (static_cast<uint64_t>(vs1) - static_cast<uint64_t>(vs2) + 1) >> 1);
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVHsub<Vd>(scalar, strip_mine, true /* round */, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VHsubr) {
  CoreIntNPUVectorBinaryOpHelper<VHsubrOp>("VHsubr");
}

TEST_F(CoreIntNPUVectorInstructionsTest, VHsubur) {
  CoreIntNPUVectorBinaryOpHelper<VHsubrOp, kUnsigned>("VHsubur");
}

// Vector bitwise and.
template <typename Vd, typename Vs1, typename Vs2>
struct VAndOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) { return vs1 & vs2; }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVAnd<Vd>(scalar, strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VAnd) {
  CoreIntNPUVectorBinaryOpHelper<VAndOp, kUnsigned>("VAnd");
}

// Vector bitwise or.
template <typename Vd, typename Vs1, typename Vs2>
struct VOrOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) { return vs1 | vs2; }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVOr<Vd>(scalar, strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VOr) {
  CoreIntNPUVectorBinaryOpHelper<VOrOp, kUnsigned>("VOr");
}

// Vector bitwise xor.
template <typename Vd, typename Vs1, typename Vs2>
struct VXorOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) { return vs1 ^ vs2; }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVXor<Vd>(scalar, strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VXor) {
  CoreIntNPUVectorBinaryOpHelper<VXorOp, kUnsigned>("VXor");
}

// Vector logical shift left.
template <typename Vd, typename Vs1, typename Vs2>
struct VSllOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) { return vs1 << (vs2 & (sizeof(Vd) * 8 - 1)); }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVSll<Vd>(scalar, strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VSll) {
  CoreIntNPUVectorBinaryOpHelper<VSllOp, kUnsigned>("VSll");
}

// Vector logical shift right.
template <typename Vd, typename Vs1, typename Vs2>
struct VSrlOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) { return vs1 >> (vs2 & (sizeof(Vd) * 8 - 1)); }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVSrl<Vd>(scalar, strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VSrl) {
  CoreIntNPUVectorBinaryOpHelper<VSrlOp, kUnsigned>("VSrl");
}

// Vector arithmetic shift right.
template <typename Vd, typename Vs1, typename Vs2>
struct VSraOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) { return vs1 >> (vs2 & (sizeof(Vd) * 8 - 1)); }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVSra<Vd>(scalar, strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VSra) {
  CoreIntNPUVectorBinaryOpHelper<VSraOp>("VSra");
}

// Vector reverse using bit ladder.
template <typename Vd, typename Vs1, typename Vs2>
struct VRevOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    Vs1 r = vs1;
    Vs2 count = vs2 & 0b11111;
    if (count & 1) r = ((r & 0x55555555) << 1) | ((r & 0xAAAAAAAA) >> 1);
    if (count & 2) r = ((r & 0x33333333) << 2) | ((r & 0xCCCCCCCC) >> 2);
    if (count & 4) r = ((r & 0x0F0F0F0F) << 4) | ((r & 0xF0F0F0F0) >> 4);
    if (sizeof(Vs1) == 1) return r;
    if (count & 8) r = ((r & 0x00FF00FF) << 8) | ((r & 0xFF00FF00) >> 8);
    if (sizeof(Vs1) == 2) return r;
    if (count & 16) r = ((r & 0x0000FFFF) << 16) | ((r & 0xFFFF0000) >> 16);
    return r;
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVRev<Vd>(scalar, strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VRev) {
  CoreIntNPUVectorBinaryOpHelper<VRevOp, uint8_t, uint8_t, uint8_t, uint16_t,
                               uint16_t, uint16_t, uint32_t, uint32_t,
                               uint32_t>("VRevOp");
}

// Cyclic rotation right using a bit ladder.
template <typename Vd, typename Vs1, typename Vs2>
struct VRorOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    Vs1 r = vs1;
    Vd count = vs2 & static_cast<Vd>(sizeof(Vd) * 8 - 1);
    for (auto shift : {1, 2, 4, 8, 16}) {
      if (count & shift) r = (r >> shift) | (r << (sizeof(Vd) * 8 - shift));
    }
    return r;
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVRor<Vd>(scalar, strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VRor) {
  CoreIntNPUVectorBinaryOpHelper<VRorOp, uint8_t, uint8_t, uint8_t, uint16_t,
                               uint16_t, uint16_t, uint32_t, uint32_t,
                               uint32_t>("VRorOp");
}

// Vector move pair.
template <typename T>
struct VMvpOp {
  static T Op(T vs1, T vs2) { return vs1; }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVMvp<T>(scalar, strip_mine, inst);
  }
};
TEST_F(CoreIntNPUVectorInstructionsTest, VMvp) {
  BinaryOpTestHelper<uint32_t, uint32_t, uint32_t>(
      absl::bind_front(VMvpOp<uint32_t>::CoreIntNPUOp, kNonScalar, kNonStripmine),
      "VMvpVV", kNonScalar, kNonStripmine, VMvpOp<uint32_t>::Op, kNonHalftypeOp,
      kVmvpOp);

  BinaryOpTestHelper<uint32_t, uint32_t, uint32_t>(
      absl::bind_front(VMvpOp<uint32_t>::CoreIntNPUOp, kNonScalar, kIsStripmine),
      "VMvpVVM", kNonScalar, kIsStripmine, VMvpOp<uint32_t>::Op, kNonHalftypeOp,
      kVmvpOp);

  BinaryOpTestHelper<uint32_t, uint32_t, uint32_t>(
      absl::bind_front(VMvpOp<uint32_t>::CoreIntNPUOp, kIsScalar, kNonStripmine),
      "VMvpWVX", kIsScalar, kNonStripmine, VMvpOp<uint32_t>::Op, kNonHalftypeOp,
      kVmvpOp);

  BinaryOpTestHelper<uint32_t, uint32_t, uint32_t>(
      absl::bind_front(VMvpOp<uint32_t>::CoreIntNPUOp, kIsScalar, kIsStripmine),
      "VMvpWVXM", kIsScalar, kIsStripmine, VMvpOp<uint32_t>::Op, kNonHalftypeOp,
      kVmvpOp);

  BinaryOpTestHelper<uint16_t, uint16_t, uint16_t>(
      absl::bind_front(VMvpOp<uint16_t>::CoreIntNPUOp, kIsScalar, kNonStripmine),
      "VMvpHVX", kIsScalar, kNonStripmine, VMvpOp<uint16_t>::Op, kNonHalftypeOp,
      kVmvpOp);

  BinaryOpTestHelper<uint16_t, uint16_t, uint16_t>(
      absl::bind_front(VMvpOp<uint16_t>::CoreIntNPUOp, kIsScalar, kIsStripmine),
      "VMvpHVXM", kIsScalar, kIsStripmine, VMvpOp<uint16_t>::Op, kNonHalftypeOp,
      kVmvpOp);

  BinaryOpTestHelper<uint8_t, uint8_t, uint8_t>(
      absl::bind_front(VMvpOp<uint8_t>::CoreIntNPUOp, kIsScalar, kNonStripmine),
      "VMvpBVX", kIsScalar, kNonStripmine, VMvpOp<uint8_t>::Op, kNonHalftypeOp,
      kVmvpOp);

  BinaryOpTestHelper<uint8_t, uint8_t, uint8_t>(
      absl::bind_front(VMvpOp<uint8_t>::CoreIntNPUOp, kIsScalar, kIsStripmine),
      "VMvpBVXM", kIsScalar, kIsStripmine, VMvpOp<uint8_t>::Op, kNonHalftypeOp,
      kVmvpOp);
}

// Left/right shift with saturating shift amount and result.
template <typename Vd, typename Vs1, typename Vs2>
struct VShiftOp {
  static Vd Op(bool round, Vs1 vs1, Vs2 vs2) {
    if (std::is_signed_v<Vd> == true) {
      constexpr int kMaxShiftBit = sizeof(Vd) * 8;
      int shamt = 0;
      if (sizeof(Vd) == 1) shamt = static_cast<int8_t>(vs2);
      if (sizeof(Vd) == 2) shamt = static_cast<int16_t>(vs2);
      if (sizeof(Vd) == 4) shamt = static_cast<int32_t>(vs2);
      int64_t shift = vs1;
      if (!vs1) {
        return 0;
      } else if (vs1 < 0 && shamt >= kMaxShiftBit) {
        shift = -1 + round;
      } else if (vs1 > 0 && shamt >= kMaxShiftBit) {
        shift = 0;
      } else if (shamt > 0) {
        shift =
            (static_cast<int64_t>(vs1) + (round ? (1ll << (shamt - 1)) : 0)) >>
            shamt;
      } else {  // shamt < 0
        uint32_t ushamt = static_cast<uint32_t>(
            -shamt <= kMaxShiftBit ? -shamt : kMaxShiftBit);
        shift = static_cast<int64_t>(static_cast<uint64_t>(vs1) << ushamt);
      }
      int64_t neg_max = (-1ull) << (kMaxShiftBit - 1);
      int64_t pos_max = (1ll << (kMaxShiftBit - 1)) - 1;
      bool neg_sat = vs1 < 0 && (shamt <= -kMaxShiftBit || shift < neg_max);
      bool pos_sat = vs1 > 0 && (shamt <= -kMaxShiftBit || shift > pos_max);
      if (neg_sat) return neg_max;
      if (pos_sat) return pos_max;
      return shift;
    }

    constexpr int kMaxShiftBit = sizeof(Vd) * 8;
    int shamt = 0;
    if (sizeof(Vd) == 1) shamt = static_cast<int8_t>(vs2);
    if (sizeof(Vd) == 2) shamt = static_cast<int16_t>(vs2);
    if (sizeof(Vd) == 4) shamt = static_cast<int32_t>(vs2);
    uint64_t shift = vs1;
    if (!vs1) {
      return 0;
    } else if (shamt > kMaxShiftBit) {
      shift = 0;
    } else if (shamt > 0) {
      shift =
          (static_cast<uint64_t>(vs1) + (round ? (1ull << (shamt - 1)) : 0)) >>
          shamt;
    } else {
      using UT = std::make_unsigned_t<Vd>;
      UT ushamt =
          static_cast<UT>(-shamt <= kMaxShiftBit ? -shamt : kMaxShiftBit);
      shift = static_cast<uint64_t>(vs1) << (ushamt);
    }
    uint64_t pos_max = (1ull << kMaxShiftBit) - 1;
    bool pos_sat =
        vs1 && (shamt < -kMaxShiftBit || shift >= (1ull << kMaxShiftBit));
    if (pos_sat) return pos_max;
    return shift;
  }

  static void CoreIntNPUOp(bool round, bool scalar, bool strip_mine,
                         Instruction* inst) {
    CoreIntNPUVShift<Vd>(round, scalar, strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VShift) {
  CoreIntNPUVectorShiftBinaryOpHelper<VShiftOp, int8_t, int16_t, int32_t, uint8_t,
                                    uint16_t, uint32_t>("VShift");
}

// Vector bitwise not.
template <typename Vd, typename Vs>
struct VNotOp {
  static Vd Op(Vs vs) { return ~vs; }
  static void CoreIntNPUOp(bool strip_mine, Instruction* inst) {
    CoreIntNPUVNot<Vs>(strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VNot) {
  CoreIntNPUVectorUnaryOpHelper<VNotOp, int32_t, int32_t>("VNot");
}

// Count the leading bits.
template <typename Vd, typename Vs>
struct VClbOp {
  static Vd Op(Vs vs) {
    constexpr int n = sizeof(Vs) * 8;
    if (vs & (1u << (n - 1))) {
      vs = ~vs;
    }
    for (int count = 0; count < n; count++) {
      if ((vs << count) >> (n - 1)) {
        return count;
      }
    }
    return n;
  }
  static void CoreIntNPUOp(bool strip_mine, Instruction* inst) {
    CoreIntNPUVClb<Vs>(strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VClb) {
  CoreIntNPUVectorUnaryOpHelper<VClbOp, uint8_t, uint8_t, uint16_t, uint16_t,
                              uint32_t, uint32_t>("VClb");
}

// Count the leading zeros.
template <typename Vd, typename Vs>
struct VClzOp {
  static Vd Op(Vs vs) {
    constexpr int n = sizeof(Vs) * 8;
    for (int count = 0; count < n; count++) {
      if ((vs << count) >> (n - 1)) {
        return count;
      }
    }
    return n;
  }
  static void CoreIntNPUOp(bool strip_mine, Instruction* inst) {
    CoreIntNPUVClz<Vs>(strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VClz) {
  CoreIntNPUVectorUnaryOpHelper<VClzOp, uint8_t, uint8_t, uint16_t, uint16_t,
                              uint32_t, uint32_t>("VClz");
}

// Count the set bits.
template <typename Vd, typename Vs>
struct VCpopOp {
  static Vd Op(Vs vs) { return absl::popcount(vs); }
  static void CoreIntNPUOp(bool strip_mine, Instruction* inst) {
    CoreIntNPUVCpop<Vs>(strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VCpop) {
  CoreIntNPUVectorUnaryOpHelper<VCpopOp, uint8_t, uint8_t, uint16_t, uint16_t,
                              uint32_t, uint32_t>("VCpop");
}

// Count the set bits.
template <typename Vd, typename Vs>
struct VMvOp {
  static Vd Op(Vs vs) { return vs; }
  static void CoreIntNPUOp(bool strip_mine, Instruction* inst) {
    CoreIntNPUVMv<Vs>(strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VMv) {
  CoreIntNPUVectorUnaryOpHelper<VMvOp, int32_t, int32_t>("VMv");
}

// Arithmetic right shift without rounding and signed/unsigned saturation.
// Narrowing x2 or x4.
template <typename Vd, typename Vs1, typename Vs2>
struct VSransOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    static_assert(2 * sizeof(Vd) == sizeof(Vs1) ||
                  4 * sizeof(Vd) == sizeof(Vs1));
    constexpr int src_bits = sizeof(Vs1) * 8;
    vs2 &= (src_bits - 1);

    int64_t res = (static_cast<int64_t>(vs1)) >> vs2;

    bool neg_sat = res < std::numeric_limits<Vd>::min();
    bool pos_sat = res > std::numeric_limits<Vd>::max();
    bool zero = !vs1;
    if (neg_sat) return std::numeric_limits<Vd>::min();
    if (pos_sat) return std::numeric_limits<Vd>::max();
    if (zero) return 0;
    return res;
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVSrans<Vd, Vs1>(kNonRounding, scalar, strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VSrans) {
  CoreIntNPUVectorBinaryOpHelper<VSransOp, int8_t, int16_t, int8_t, int16_t,
                               int32_t, int16_t, uint8_t, uint16_t, uint8_t,
                               uint16_t, uint32_t, uint16_t>("VSrans");
}

// Arithmetic right shift with rounding and signed/unsigned saturation.
// Narrowing x2 or x4.
template <typename Vd, typename Vs1, typename Vs2>
struct VSransrOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    static_assert(2 * sizeof(Vd) == sizeof(Vs1) ||
                  4 * sizeof(Vd) == sizeof(Vs1));
    constexpr int src_bits = sizeof(Vs1) * 8;
    vs2 &= (src_bits - 1);

    int64_t res =
        (static_cast<int64_t>(vs1) + (vs2 ? (1ll << (vs2 - 1)) : 0)) >> vs2;

    bool neg_sat = res < std::numeric_limits<Vd>::min();
    bool pos_sat = res > std::numeric_limits<Vd>::max();
    bool zero = !vs1;
    if (neg_sat) return std::numeric_limits<Vd>::min();
    if (pos_sat) return std::numeric_limits<Vd>::max();
    if (zero) return 0;
    return res;
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVSrans<Vd, Vs1>(kIsRounding, scalar, strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VSransr) {
  CoreIntNPUVectorBinaryOpHelper<VSransrOp, int8_t, int16_t, int8_t, int16_t,
                               int32_t, int16_t, uint8_t, uint16_t, uint8_t,
                               uint16_t, uint32_t, uint16_t>("VSransr");
}

TEST_F(CoreIntNPUVectorInstructionsTest, VSraqs) {
  CoreIntNPUVectorBinaryOpHelper<VSransOp, int8_t, int32_t, int8_t, uint8_t,
                               uint32_t, uint8_t>("VSraqs");
}

TEST_F(CoreIntNPUVectorInstructionsTest, VSraqsr) {
  CoreIntNPUVectorBinaryOpHelper<VSransrOp, int8_t, int32_t, int8_t, uint8_t,
                               uint32_t, uint8_t>("VSraqsr");
}

// Vector elements multiplication.
template <typename Vd, typename Vs1, typename Vs2>
struct VMulOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    if (std::is_signed_v<Vd>) {
      return static_cast<Vd>(static_cast<int64_t>(vs1) *
                             static_cast<int64_t>(vs2));
    }

    return static_cast<Vd>(static_cast<uint64_t>(vs1) *
                           static_cast<uint64_t>(vs2));
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVMul<Vd>(scalar, strip_mine, inst);
  }
};
TEST_F(CoreIntNPUVectorInstructionsTest, VMul) {
  CoreIntNPUVectorBinaryOpHelper<VMulOp>("VMul");
}

// Vector elements multiplication with saturation.
template <typename Vd, typename Vs1, typename Vs2>
struct VMulsOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    if (std::is_signed_v<Vd>) {
      int64_t m = static_cast<int64_t>(vs1) * static_cast<int64_t>(vs2);
      m = std::max(
          static_cast<int64_t>(std::numeric_limits<Vd>::min()),
          std::min(static_cast<int64_t>(std::numeric_limits<Vd>::max()), m));
      return m;
    }

    uint64_t m = static_cast<uint64_t>(vs1) * static_cast<uint64_t>(vs2);
    m = std::min(static_cast<uint64_t>(std::numeric_limits<Vd>::max()), m);
    return m;
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVMuls<Vd>(scalar, strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VMuls) {
  CoreIntNPUVectorBinaryOpHelper<VMulsOp>("VMuls");
}

TEST_F(CoreIntNPUVectorInstructionsTest, VMulsu) {
  CoreIntNPUVectorBinaryOpHelper<VMulsOp, kUnsigned>("VMulsu");
}

// Vector elements multiplication with widening.
template <typename Vd, typename Vs1, typename Vs2>
struct VMulwOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    return static_cast<Vd>(vs1) * static_cast<Vd>(vs2);
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVMulw<Vd, Vs1>(scalar, strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VMulw) {
  CoreIntNPUVectorBinaryOpHelper<VMulwOp, int16_t, int8_t, int8_t, int32_t,
                               int16_t, int16_t>("VMulwOp");
}

TEST_F(CoreIntNPUVectorInstructionsTest, VMulwu) {
  CoreIntNPUVectorBinaryOpHelper<VMulwOp, uint16_t, uint8_t, uint8_t, uint32_t,
                               uint16_t, uint16_t>("VMulwuOp");
}

// Vector elements multiplication with widening. Returns high half.
template <typename Vd, typename Vs1, typename Vs2>
struct VMulhOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    constexpr int n = sizeof(Vd) * 8;
    if (std::is_signed_v<Vs1>) {
      int64_t result = static_cast<int64_t>(vs1) * static_cast<int64_t>(vs2);
      return static_cast<uint64_t>(result) >> n;
    }

    uint64_t result = static_cast<uint64_t>(vs1) * static_cast<uint64_t>(vs2);
    return result >> n;
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVMulh<Vd>(scalar, strip_mine, false /* round */, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VMulh) {
  CoreIntNPUVectorBinaryOpHelper<VMulhOp>("VMulh");
}

TEST_F(CoreIntNPUVectorInstructionsTest, VMulhu) {
  CoreIntNPUVectorBinaryOpHelper<VMulhOp, kUnsigned>("VMulhu");
}

// Vector elements multiplication with rounding and widening. Returns high
// half.
template <typename Vd, typename Vs1, typename Vs2>
struct VMulhrOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    constexpr int n = sizeof(Vd) * 8;
    if (std::is_signed_v<Vs1>) {
      int64_t result = static_cast<int64_t>(vs1) * static_cast<int64_t>(vs2);
      result += 1ll << (n - 1);
      return static_cast<uint64_t>(result) >> n;
    }

    uint64_t result = static_cast<uint64_t>(vs1) * static_cast<uint64_t>(vs2);
    result += 1ull << (n - 1);
    return result >> n;
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVMulh<Vd>(scalar, strip_mine, true /* round */, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VMulhr) {
  CoreIntNPUVectorBinaryOpHelper<VMulhrOp>("VMulhr");
}

TEST_F(CoreIntNPUVectorInstructionsTest, VMulhur) {
  CoreIntNPUVectorBinaryOpHelper<VMulhrOp, kUnsigned>("VMulhur");
}

// Saturating signed doubling multiply returning high half with optional
// rounding.
template <typename T>
T CoreIntNPUVDmulhHelper(bool round, bool round_neg, T vs1, T vs2) {
  constexpr int n = sizeof(T) * 8;
  int64_t result = static_cast<int64_t>(vs1) * static_cast<int64_t>(vs2);
  if (round) {
    int64_t rnd = 0x40000000ll >> (32 - n);
    if (result < 0 && round_neg) {
      rnd = (-0x40000000ll) >> (32 - n);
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

template <typename Vd, typename Vs1, typename Vs2>
struct VDmulhOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    return CoreIntNPUVDmulhHelper<Vd>(kNonRounding, false /* round_neg*/, vs1,
                                    vs2);
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVDmulh<Vd>(scalar, strip_mine, kNonRounding, false /* round_neg*/,
                       inst);
  }
};

template <typename Vd, typename Vs1, typename Vs2>
struct VDmulhrOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    return CoreIntNPUVDmulhHelper<Vd>(kIsRounding, false /* round_neg*/, vs1,
                                    vs2);
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVDmulh<Vd>(scalar, strip_mine, kIsRounding, false /* round_neg*/,
                       inst);
  }
};

template <typename Vd, typename Vs1, typename Vs2>
struct VDmulhrnOp {
  static Vd Op(Vs1 vs1, Vs2 vs2) {
    return CoreIntNPUVDmulhHelper<Vd>(kIsRounding, true /* round_neg*/, vs1, vs2);
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVDmulh<Vd>(scalar, strip_mine, kIsRounding, true /* round_neg*/,
                       inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VDmulh) {
  CoreIntNPUVectorBinaryOpHelper<VDmulhOp>("VDmulh");
}

TEST_F(CoreIntNPUVectorInstructionsTest, VDmulhr) {
  CoreIntNPUVectorBinaryOpHelper<VDmulhrOp>("VDmulhr");
}

TEST_F(CoreIntNPUVectorInstructionsTest, VDmulhrn) {
  CoreIntNPUVectorBinaryOpHelper<VDmulhrnOp>("VDmulhrn");
}

// Multiply accumulate.
template <typename Vd, typename Vs1, typename Vs2>
struct VMaccOp {
  static Vd Op(Vd vd, Vs1 vs1, Vs2 vs2) {
    return static_cast<int64_t>(vd) +
           static_cast<int64_t>(vs1) * static_cast<int64_t>(vs2);
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVMacc<Vd>(scalar, strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VMacc) {
  CoreIntNPUVectorBinaryOpHelper<VMaccOp>("VMacc");
}

// Multiply add.
template <typename Vd, typename Vs1, typename Vs2>
struct VMaddOp {
  static Vd Op(Vd vd, Vs1 vs1, Vs2 vs2) {
    return static_cast<int64_t>(vs1) +
           static_cast<int64_t>(vd) * static_cast<int64_t>(vs2);
  }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVMadd<Vd>(scalar, strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VMadd) {
  CoreIntNPUVectorBinaryOpHelper<VMaddOp>("VMadd");
}

// Slide next register by index.
template <typename T>
static std::pair<T, T> SlidenArgsGetter(
    bool horizontal, int index, int num_ops, int op_num, int dest_reg_sub_index,
    int element_index, int vd_size, bool widen_dst, int src1_widen_factor,
    int vs1_size, const std::vector<T>& vs1_value, int vs2_size, bool s2_scalar,
    const std::vector<T>& vs2_value, T rs2_value, bool halftype_op,
    bool vmvp_op) {
  assert(!s2_scalar && !halftype_op && !vmvp_op && dest_reg_sub_index == 0);

  using Interleave = struct {
    int register_num;
    int source_arg;
  };
  const Interleave interleave_start[2][4] = {{{0, 0}, {1, 0}, {2, 0}, {3, 0}},
                                             {{0, 0}, {1, 0}, {2, 0}, {3, 0}}};
  const Interleave interleave_end[2][4] = {{{0, 1}, {1, 1}, {2, 1}, {3, 1}},
                                           {{1, 0}, {2, 0}, {3, 0}, {0, 1}}};

  T arg1;
  if (element_index + index < vd_size) {
    auto src_element_index =
        interleave_start[horizontal][op_num].register_num * vd_size +
        element_index + index;
    arg1 = interleave_start[horizontal][op_num].source_arg
               ? vs2_value[src_element_index]
               : vs1_value[src_element_index];
  } else {
    auto src_element_index =
        interleave_end[horizontal][op_num].register_num * vd_size +
        element_index + index - vd_size;

    arg1 = interleave_end[horizontal][op_num].source_arg
               ? vs2_value[src_element_index]
               : vs1_value[src_element_index];
  }

  return {arg1, 0};
}

// Slide next register horizontally by index.
template <typename T>
struct VSlidehnOp {
  static constexpr auto kArgsGetter = SlidenArgsGetter<T>;
  static T Op(T vs1, T vs2) { return vs1; }
  static void CoreIntNPUOp(int index, bool strip_mine, Instruction* inst) {
    CoreIntNPUVSlidehn<T>(index, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VSlidehn) {
  CoreIntNPUSlideOpHelper<VSlidehnOp, int8_t, int16_t, int32_t>(
      "VSlidehnOp", kHorizontal, true /* strip_mine */);
}

template <typename T>
struct VSlidevnOp {
  static constexpr auto kArgsGetter = SlidenArgsGetter<T>;
  static T Op(T vs1, T vs2) { return vs1; }
  static void CoreIntNPUOp(int index, bool strip_mine, Instruction* inst) {
    CoreIntNPUVSlidevn<T>(index, strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VSliden) {
  CoreIntNPUSlideOpHelper<VSlidevnOp, int8_t, int16_t, int32_t>(
      "VSlidenOp", kVertical, false /* strip_mine */);
}

TEST_F(CoreIntNPUVectorInstructionsTest, VSlidevn) {
  CoreIntNPUSlideOpHelper<VSlidevnOp, int8_t, int16_t, int32_t>(
      "VSlidevnOp", kVertical, true /* strip_mine */);
}

// Slide previous register by index.
template <typename T>
static std::pair<T, T> SlidepArgsGetter(
    bool horizontal, int index, int num_ops, int op_num, int dest_reg_sub_index,
    int element_index, int vd_size, bool widen_dst, int src1_widen_factor,
    int vs1_size, absl::Span<const T> vs1_value, int vs2_size, bool s2_scalar,
    absl::Span<const T> vs2_value, T rs2_value, bool halftype_op,
    bool vmvp_op) {
  assert(!s2_scalar && !halftype_op && !vmvp_op && dest_reg_sub_index == 0);

  using Interleave = struct {
    int register_num;
    int source_arg;
  };
  const Interleave interleave_start[2][4] = {{{0, 0}, {1, 0}, {2, 0}, {3, 0}},
                                             {{3, 0}, {0, 1}, {1, 1}, {2, 1}}};
  const Interleave interleave_end[2][4] = {{{0, 1}, {1, 1}, {2, 1}, {3, 1}},
                                           {{0, 1}, {1, 1}, {2, 1}, {3, 1}}};

  T arg1;
  if (element_index < index) {
    auto src_element_index =
        interleave_start[horizontal][op_num].register_num * vd_size +
        element_index - index + vd_size;
    arg1 = interleave_start[horizontal][op_num].source_arg
               ? vs2_value[src_element_index]
               : vs1_value[src_element_index];
  } else {
    auto src_element_index =
        interleave_end[horizontal][op_num].register_num * vd_size +
        element_index - index;

    arg1 = interleave_end[horizontal][op_num].source_arg
               ? vs2_value[src_element_index]
               : vs1_value[src_element_index];
  }

  return {arg1, 0};
}

// Slide previous register horizontally by index.
template <typename T>
struct VSlidehpOp {
  static constexpr auto kArgsGetter = SlidepArgsGetter<T>;
  static T Op(T vs1, T vs2) { return vs1; }
  static void CoreIntNPUOp(int index, bool strip_mine, Instruction* inst) {
    CoreIntNPUVSlidehp<T>(index, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VSlidehp) {
  CoreIntNPUSlideOpHelper<VSlidehpOp, int8_t, int16_t, int32_t>(
      "VSlidehpOp", kHorizontal, true /* strip_mine */);
}

template <typename T>
struct VSlidevpOp {
  static constexpr auto kArgsGetter = SlidepArgsGetter<T>;
  static T Op(T vs1, T vs2) { return vs1; }
  static void CoreIntNPUOp(int index, bool strip_mine, Instruction* inst) {
    CoreIntNPUVSlidevp<T>(index, strip_mine, inst);
  }
};

TEST_F(CoreIntNPUVectorInstructionsTest, VSlidep) {
  CoreIntNPUSlideOpHelper<VSlidevpOp, int8_t, int16_t, int32_t>(
      "VSlidepOp", kVertical, false /* strip_mine */);
}

TEST_F(CoreIntNPUVectorInstructionsTest, VSlidevp) {
  CoreIntNPUSlideOpHelper<VSlidevpOp, int8_t, int16_t, int32_t>(
      "VSlidevpOp", kVertical, true /* strip_mine */);
}

// Select lanes from two operands with vector selection boolean.
template <typename Vd, typename Vs1, typename Vs2>
struct VSelOp {
  static Vd Op(Vd vd, Vs1 vs1, Vs2 vs2) { return vs1 & 1 ? vd : vs2; }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVSel<Vd>(scalar, strip_mine, inst);
  }
};
TEST_F(CoreIntNPUVectorInstructionsTest, VSel) {
  CoreIntNPUVectorBinaryOpHelper<VSelOp>("VSel");
}

// Select even/odd elements of concatenated registers.
template <typename T>
static std::pair<T, T> EvnOddOpArgsGetter(
    int num_ops, int op_num, int dest_reg_sub_index, int element_index,
    int vd_size, bool widen_dst, int src1_widen_factor, int vs1_size,
    const std::vector<T>& vs1_value, int vs2_size, bool s2_scalar,
    const std::vector<T>& vs2_value, T rs2_value, bool halftype_op,
    bool vmvp_op) {
  const int combined_element_index = (op_num * vs1_size + element_index) * 2;
  const int elts_per_src = num_ops * vs1_size;
  T even, odd;

  if (combined_element_index < elts_per_src) {
    even = vs1_value[combined_element_index];
    odd = vs1_value[combined_element_index + 1];
  } else {
    even = s2_scalar ? rs2_value
                     : vs2_value[combined_element_index - elts_per_src];
    odd = s2_scalar ? rs2_value
                    : vs2_value[combined_element_index - elts_per_src + 1];
  }

  return {dest_reg_sub_index == 0 ? even : odd, odd};
}

template <typename T>
struct VEvnOp {
  static constexpr auto kArgsGetter = EvnOddOpArgsGetter<T>;
  static T Op(T vs1, T vs2) { return vs1; }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVEvn<T>(scalar, strip_mine, inst);
  }
};
TEST_F(CoreIntNPUVectorInstructionsTest, VEvn) {
  CoreIntNPUShuffleOpHelper<VEvnOp, int8_t, int16_t, int32_t>("VEvn");
}

template <typename T>
struct VOddOp {
  static constexpr auto kArgsGetter = EvnOddOpArgsGetter<T>;
  static T Op(T vs1, T vs2) { return vs2; }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVOdd<T>(scalar, strip_mine, inst);
  }
};
TEST_F(CoreIntNPUVectorInstructionsTest, VOdd) {
  CoreIntNPUShuffleOpHelper<VOddOp, int8_t, int16_t, int32_t>("VOdd");
}

template <typename T>
struct VEvnoddOp {
  static constexpr auto kArgsGetter = EvnOddOpArgsGetter<T>;
  static T Op(T vs1, T vs2) { return vs1; }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVEvnodd<T>(scalar, strip_mine, inst);
  }
};
TEST_F(CoreIntNPUVectorInstructionsTest, VEvnodd) {
  CoreIntNPUShuffleOpHelper<VEvnoddOp, int8_t, int16_t, int32_t>("VEvnodd",
                                                               kWidenDst);
}

// Select even/odd elements of concatenated registers.
template <typename T>
static std::pair<T, T> ZipOpArgsGetter(
    int num_ops, int op_num, int dest_reg_sub_index, int element_index,
    int vd_size, bool widen_dst, int src1_widen_factor, int vs1_size,
    const std::vector<T>& vs1_value, int vs2_size, bool s2_scalar,
    const std::vector<T>& vs2_value, T rs2_value, bool halftype_op,
    bool vmvp_op) {
  auto src_index = (op_num * vs1_size + element_index +
                    dest_reg_sub_index * vs1_size * num_ops) /
                   2;

  T arg1;
  if (element_index & 1) {
    arg1 = s2_scalar ? rs2_value : vs2_value[src_index];
  } else {
    arg1 = vs1_value[src_index];
  }
  return {arg1, 0};
}

template <typename T>
struct VZipOp {
  static constexpr auto kArgsGetter = ZipOpArgsGetter<T>;
  static T Op(T vs1, T vs2) { return vs1; }
  static void CoreIntNPUOp(bool scalar, bool strip_mine, Instruction* inst) {
    CoreIntNPUVZip<T>(scalar, strip_mine, inst);
  }
};
TEST_F(CoreIntNPUVectorInstructionsTest, VZip) {
  CoreIntNPUShuffleOpHelper<VZipOp, int8_t, int16_t, int32_t>("VZip", kWidenDst);
}

}  // namespace
