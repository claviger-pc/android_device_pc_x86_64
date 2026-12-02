#include "CoreTypes.h"

#include "Sysfs.h"

#include <android-base/parseint.h>
#include <android-base/strings.h>

#include <cctype>
#include <set>
#include <vector>

namespace pc::power {
namespace {

constexpr char kCpus[] = "/sys/devices/system/cpu";
constexpr char kPerformancePmu[] = "/sys/devices/cpu_core/cpus";
constexpr char kEfficientPmus[][32] = {"/sys/devices/cpu_atom/cpus",
                                       "/sys/devices/cpu_lowpower/cpus"};

using CpuSet = std::set<int>;

// "0-3,8,10-11" or "0 1 2".
CpuSet parseCpuList(const std::string& text) {
    CpuSet cpus;
    for (const std::string& part : android::base::Tokenize(text, ", ")) {
        const size_t dash = part.find('-');
        int first = 0;
        int last = 0;
        if (!android::base::ParseInt(part.substr(0, dash), &first)) continue;
        const bool isRange = dash != std::string::npos;
        if (isRange && !android::base::ParseInt(part.substr(dash + 1), &last)) continue;
        if (!isRange) last = first;
        for (int cpu = first; cpu <= last; ++cpu) cpus.insert(cpu);
    }
    return cpus;
}

bool isSubset(const CpuSet& inner, const CpuSet& outer) {
    for (int cpu : inner) {
        if (!outer.count(cpu)) return false;
    }
    return !inner.empty();
}

// The CPUs of each kind, empty when the CPU is not hybrid.
struct CoreSets {
    CpuSet performance;
    CpuSet efficient;
};

CoreSets readFromPmus() {
    CoreSets sets;
    sets.performance = parseCpuList(readValue(kPerformancePmu));
    for (const char* path : kEfficientPmus) {
        const CpuSet cpus = parseCpuList(readValue(path));
        sets.efficient.insert(cpus.begin(), cpus.end());
    }
    return sets;
}

// Only when exactly two capacities exist: three or more are not P and E.
CoreSets readFromCapacity() {
    std::vector<std::pair<int, int>> capacities;
    std::set<int> values;
    for (const std::string& name : listDir(kCpus)) {
        if (!android::base::StartsWith(name, "cpu") || name.size() < 4 || !isdigit(name[3])) continue;
        int cpu = 0;
        int capacity = 0;
        if (!android::base::ParseInt(name.substr(3), &cpu) ||
            !android::base::ParseInt(readValue(std::string(kCpus) + "/" + name + "/cpu_capacity"),
                                     &capacity)) {
            continue;
        }
        capacities.emplace_back(cpu, capacity);
        values.insert(capacity);
    }
    CoreSets sets;
    if (values.size() != 2) return sets;
    for (const auto& [cpu, capacity] : capacities) {
        (capacity == *values.rbegin() ? sets.performance : sets.efficient).insert(cpu);
    }
    return sets;
}

CoreSets readCoreSets() {
    CoreSets sets = readFromPmus();
    if (!sets.performance.empty() && !sets.efficient.empty()) return sets;
    return readFromCapacity();
}

}  // namespace

CoreClass classifyPolicy(const std::string& policy) {
    const CpuSet related = parseCpuList(readValue(policy + "/related_cpus"));
    const CoreSets sets = readCoreSets();
    if (isSubset(related, sets.performance)) return CoreClass::kPerformance;
    if (isSubset(related, sets.efficient)) return CoreClass::kEfficient;
    return CoreClass::kMixed;
}

}  // namespace pc::power
