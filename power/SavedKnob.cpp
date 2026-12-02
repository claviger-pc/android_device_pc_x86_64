#include "SavedKnob.h"

#include "Sysfs.h"

#include <android-base/logging.h>

namespace pc::power {

void SavedKnob::apply(bool saving) {
    if (applied_ == saving || !exists(path_)) return;
    // Read before the first write of ours: this is the value to give back.
    if (!original_) original_ = readValue(path_);
    const std::string target = saving ? "0" : *original_;
    // Nothing to undo when the value was never changed.
    if (!saving && !applied_) {
        applied_ = saving;
        return;
    }
    LOG(INFO) << name_ << " " << target;
    writeValue(path_, target);
    applied_ = saving;
}

}  // namespace pc::power
