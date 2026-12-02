// A sysfs switch the HAL turns off to save power and gives back as it found it.
#pragma once

#include <optional>
#include <string>
#include <utility>

namespace pc::power {

class SavedKnob {
  public:
    SavedKnob(std::string name, std::string path) : name_(std::move(name)), path_(std::move(path)) {}

    // saving: writes 0. Otherwise writes the value found the first time, so a switch that was off
    // stays off. Does nothing when the file is missing, and when the state did not change.
    void apply(bool saving);

  private:
    std::string name_;
    std::string path_;
    std::optional<std::string> original_;
    std::optional<bool> applied_;
};

}  // namespace pc::power
