// Test doubles for the hidapi and libusb calls made by NZXTKrakenDevice.cpp.
// Nothing here reaches a real device: the HID "device" is an in-memory report queue.
#include "fake_hidapi_libusb.h"
#include <hidapi/hidapi.h>
#include <libusb-1.0/libusb.h>
#include <algorithm>
#include <cstring>

namespace fakeHid {
std::deque<std::vector<uint8_t>>               inputQueue;
std::vector<std::vector<uint8_t>>              writes;
std::function<void(const std::vector<uint8_t>&)> onWrite;
void reset() { inputQueue.clear(); writes.clear(); onWrite = nullptr; }
} // namespace fakeHid

static hid_device* const kFakeHandle = reinterpret_cast<hid_device*>(0x1);

extern "C" {

int HID_API_EXPORT_CALL hid_init(void) { return 0; }
int HID_API_EXPORT_CALL hid_exit(void) { return 0; }
struct hid_device_info HID_API_EXPORT* HID_API_CALL hid_enumerate(unsigned short, unsigned short) { return nullptr; }
void HID_API_EXPORT_CALL hid_free_enumeration(struct hid_device_info*) {}
HID_API_EXPORT hid_device* HID_API_CALL hid_open(unsigned short, unsigned short, const wchar_t*) { return nullptr; }
int HID_API_EXPORT_CALL hid_set_nonblocking(hid_device*, int) { return 0; }
void HID_API_EXPORT_CALL hid_close(hid_device*) {}
HID_API_EXPORT const wchar_t* HID_API_CALL hid_error(hid_device*) { return L"fake"; }

int HID_API_EXPORT_CALL hid_write(hid_device*, const unsigned char* data, size_t length)
{
    // data[0] is the report ID (0x00); the command starts at data[1].
    std::vector<uint8_t> cmd(data + 1, data + length);
    fakeHid::writes.push_back(cmd);
    if (fakeHid::onWrite) fakeHid::onWrite(cmd);
    return int(length);
}

int HID_API_EXPORT_CALL hid_read_timeout(hid_device*, unsigned char* data, size_t length, int)
{
    if (fakeHid::inputQueue.empty()) return 0;
    const std::vector<uint8_t> r = fakeHid::inputQueue.front();
    fakeHid::inputQueue.pop_front();
    const size_t n = std::min(length, r.size());
    std::memcpy(data, r.data(), n);
    return int(n);
}

int LIBUSB_CALL libusb_init(libusb_context** ctx) { if (ctx) *ctx = nullptr; return 0; }
void LIBUSB_CALL libusb_exit(libusb_context*) {}
libusb_device_handle* LIBUSB_CALL libusb_open_device_with_vid_pid(libusb_context*, uint16_t, uint16_t) { return nullptr; }
int LIBUSB_CALL libusb_kernel_driver_active(libusb_device_handle*, int) { return 0; }
int LIBUSB_CALL libusb_detach_kernel_driver(libusb_device_handle*, int) { return 0; }
int LIBUSB_CALL libusb_claim_interface(libusb_device_handle*, int) { return LIBUSB_ERROR_NOT_SUPPORTED; }
int LIBUSB_CALL libusb_release_interface(libusb_device_handle*, int) { return 0; }
void LIBUSB_CALL libusb_close(libusb_device_handle*) {}
int LIBUSB_CALL libusb_clear_halt(libusb_device_handle*, unsigned char) { return 0; }
const char* LIBUSB_CALL libusb_error_name(int) { return "fake"; }
int LIBUSB_CALL libusb_bulk_transfer(libusb_device_handle*, unsigned char, unsigned char*, int, int*, unsigned int)
{ return LIBUSB_ERROR_NO_DEVICE; }

} // extern "C"

hid_device* fakeHid::handle() { return kFakeHandle; }
