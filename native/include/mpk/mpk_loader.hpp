#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace mpk {

inline constexpr uint32_t MPK_FLASH_BASE = 0x0800'0000U;
inline constexpr uint32_t MPK_FLASH_SIZE = 0x20000U;  // 128 KiB
inline constexpr uint32_t MPK_AT32_APP_BASE = 0x0800'A000U;
inline constexpr uint16_t MPK_AKAI_VID = 0x09E8U;
inline constexpr uint16_t MPK_AD21_PID = 0x0050U;
inline constexpr uint32_t MPK_RESOURCE_AT32 = 132U;

struct MpkFirmwareImage {
    std::vector<uint8_t> flash_bytes;  // Exact 128 KiB (0x20000) raw flash image
    uint32_t app_base = MPK_AT32_APP_BASE;
    uint32_t bootloader_sp = 0U;
    uint32_t bootloader_reset = 0U;
    uint32_t app_sp = 0U;
    uint32_t app_reset = 0U;
    uint16_t vid = 0U;
    uint16_t pid = 0U;
    uint8_t version_maj = 0U;
    uint8_t version_min = 0U;
    uint16_t trailer_sum16 = 0U;
};

/// Compute Akai big-endian 16-bit byte sum over `[0x00000 .. 0x1FFFE)`.
uint16_t compute_trailer_checksum(const uint8_t* data, size_t size);

/// Load & validate AT32F415RBT7 firmware from a 128 KiB `.bin` image (or PE32 container).
/// Throws `std::runtime_error` if truncated, malformed, or checksum/VID/PID validation fails.
MpkFirmwareImage load_mpk_firmware_bytes(
    const uint8_t* data,
    size_t size,
    uint32_t resource_id = MPK_RESOURCE_AT32);

/// Load & validate firmware from disk.
MpkFirmwareImage load_mpk_firmware_file(
    const std::string& path,
    uint32_t resource_id = MPK_RESOURCE_AT32);

/// Default stock firmware binary path (empty string if `MPK_REPO_ROOT` was not defined at compile time).
std::string default_firmware_path();

}  // namespace mpk
