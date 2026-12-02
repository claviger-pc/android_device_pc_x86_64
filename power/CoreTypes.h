// Which kind of core a CPU frequency policy covers on a hybrid CPU (Intel's performance and
// efficient cores).
#pragma once

#include <string>

namespace pc::power {

// kMixed is also the answer on a CPU that is not hybrid, and for a policy that spans both kinds.
enum class CoreClass { kMixed, kPerformance, kEfficient };

// policy: a cpufreq policy directory. Reads its related_cpus and the kernel's core types, which are
// the perf PMUs cpu_core and cpu_atom (and cpu_lowpower), or else cpu_capacity when exactly two
// values exist. The kernel has no topology/core_type file.
CoreClass classifyPolicy(const std::string& policy);

}  // namespace pc::power
