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

#ifndef SIM_COREINTNPU_ARCHITECTURE_H_
#define SIM_COREINTNPU_ARCHITECTURE_H_

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
  kCoreIntNPUV2 = 0,
  kCoreIntNPUM3 = 1,
  kCoreIntNPUM4 = 2,
} coreintnpu_architecture_t;

#ifdef __cplusplus
}  // extern "C"

namespace coreintnpu::sim {
enum class Architecture {
  kV2 = kCoreIntNPUV2,
  kM3 = kCoreIntNPUM3,
  kM4 = kCoreIntNPUM4,
};
}  // namespace coreintnpu::sim
#endif

#endif  // SIM_COREINTNPU_ARCHITECTURE_H_
