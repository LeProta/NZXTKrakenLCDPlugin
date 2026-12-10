#pragma once
#include <cstdint>
#include <deque>
#include <functional>
#include <vector>

struct hid_device_;
typedef hid_device_ hid_device;

namespace fakeHid {
extern std::deque<std::vector<uint8_t>>                 inputQueue;  // reports waiting to be read
extern std::vector<std::vector<uint8_t>>                writes;      // commands sent (report ID stripped)
extern std::function<void(const std::vector<uint8_t>&)> onWrite;     // device reaction to a command
void reset();
hid_device* handle();
} // namespace fakeHid
