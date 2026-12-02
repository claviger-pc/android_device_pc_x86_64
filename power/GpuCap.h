// Caps the Intel GPU's top frequency while saving power. Ideas from the CapivaOS phase 1 policy
// package shared on Reddit.
#pragma once

#include <map>
#include <string>

namespace pc::power {

// Log tag, for `logcat -s PowerPcGpuCap`.
constexpr char kGpuCapTag[] = "PowerPcGpuCap";

class GpuCap {
  public:
    // Caps every Intel GPU's maximum frequency to percent of the value it had before (100 gives that
    // value back), never below its minimum. Returns what is in effect as "card0:i915:75" for each
    // GPU, comma separated; empty without an Intel GPU whose frequency can be set.
    std::string apply(int percent);

    // Gives every maximum back.
    void restore();

  private:
    std::map<std::string, int> originals_;  // maxPath -> value before the first cap
};

}  // namespace pc::power
