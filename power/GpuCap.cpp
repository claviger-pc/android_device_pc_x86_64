#include "GpuCap.h"

#include "Sysfs.h"

#include <android-base/file.h>
#include <android-base/parseint.h>
#include <android-base/strings.h>
#include <android/log.h>

#include <algorithm>
#include <cctype>
#include <vector>

namespace pc::power {
namespace {

constexpr char kDrm[] = "/sys/class/drm";
constexpr char kIntelVendor[] = "0x8086";

struct Control {
    std::string card;
    std::string driver;
    std::string maxPath;
    std::string minPath;
};

bool isCardName(const std::string& name) {
    if (!android::base::StartsWith(name, "card") || name.size() < 5) return false;
    return std::all_of(name.begin() + 4, name.end(), [](char c) { return isdigit(c); });
}

std::string driverOf(const std::string& card) {
    std::string target;
    if (!android::base::Readlink(card + "/device/driver", &target)) return "";
    return android::base::Basename(target);
}

Control controlOf(const std::string& card, const std::string& driver, const std::string& dir,
                  const char* maxName, const char* minName) {
    return {android::base::Basename(card), driver, dir + "/" + maxName, dir + "/" + minName};
}

// i915: gt/gtN/rps_max_freq_mhz, or the older gt_max_freq_mhz beside the card.
std::vector<Control> i915Controls(const std::string& card) {
    std::vector<Control> controls;
    for (const std::string& gt : listDir(card + "/gt")) {
        if (!android::base::StartsWith(gt, "gt")) continue;
        controls.push_back(controlOf(card, "i915", card + "/gt/" + gt, "rps_max_freq_mhz",
                                     "rps_min_freq_mhz"));
    }
    if (controls.empty()) {
        controls.push_back(controlOf(card, "i915", card, "gt_max_freq_mhz", "gt_min_freq_mhz"));
    }
    return controls;
}

// xe: the PCI device's tileN/gtN/freq0/max_freq.
std::vector<Control> xeControls(const std::string& card) {
    std::vector<Control> controls;
    const std::string device = card + "/device";
    for (const std::string& tile : listDir(device)) {
        if (!android::base::StartsWith(tile, "tile")) continue;
        for (const std::string& gt : listDir(device + "/" + tile)) {
            if (!android::base::StartsWith(gt, "gt")) continue;
            controls.push_back(controlOf(card, "xe", device + "/" + tile + "/" + gt + "/freq0",
                                         "max_freq", "min_freq"));
        }
    }
    return controls;
}

// Never card0 by assumption: the card is the one whose PCI vendor is Intel's.
std::vector<Control> findControls() {
    std::vector<Control> controls;
    for (const std::string& name : listDir(kDrm)) {
        if (!isCardName(name)) continue;
        const std::string card = std::string(kDrm) + "/" + name;
        if (readValue(card + "/device/vendor") != kIntelVendor) continue;
        const std::string driver = driverOf(card);
        std::vector<Control> found = driver == "i915"   ? i915Controls(card)
                                     : driver == "xe"   ? xeControls(card)
                                                        : std::vector<Control>();
        for (Control& control : found) {
            if (exists(control.maxPath)) controls.push_back(std::move(control));
        }
    }
    return controls;
}

bool readMhz(const std::string& path, int* mhz) {
    return android::base::ParseInt(readValue(path), mhz);
}

}  // namespace

std::string GpuCap::apply(int percent) {
    std::vector<std::string> states;
    for (const Control& control : findControls()) {
        int current = 0;
        if (!readMhz(control.maxPath, &current)) continue;
        // The first value seen is the one to give back; never a value this code wrote.
        const int original = originals_.emplace(control.maxPath, current).first->second;
        int min = 0;
        readMhz(control.minPath, &min);
        const int target = percent >= 100 ? original : std::max(min, original * percent / 100);
        if (current != target) writeValue(control.maxPath, std::to_string(target));
        states.push_back(control.card + ":" + control.driver + ":" + std::to_string(percent));
        const std::string line = control.card + " " + control.driver + " " + control.maxPath +
                                 " max " + std::to_string(target) + " MHz (" +
                                 std::to_string(percent) + "% of " + std::to_string(original) + ")";
        if (current != target) __android_log_print(ANDROID_LOG_INFO, kGpuCapTag, "%s", line.c_str());
    }
    return android::base::Join(states, ",");
}

void GpuCap::restore() {
    for (const auto& [path, original] : originals_) {
        if (!exists(path)) continue;
        writeValue(path, std::to_string(original));
        __android_log_print(ANDROID_LOG_INFO, kGpuCapTag, "%s max back to %d MHz", path.c_str(),
                            original);
    }
    originals_.clear();
}

}  // namespace pc::power
