#include "mpk/mpk_loader.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <numeric>
#include <sstream>
#include <stdexcept>

namespace mpk {

namespace {

inline constexpr uint32_t kTrailerOff = 0x1FFF0U;
inline constexpr uint32_t kTrailerSum16Off = 0x1FFFEU;

uint16_t read_u16_le(const uint8_t* p) noexcept {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8U);
}

uint16_t read_u16_be(const uint8_t* p) noexcept {
    return (static_cast<uint16_t>(p[0]) << 8U) | static_cast<uint16_t>(p[1]);
}

uint32_t read_u32_le(const uint8_t* p) noexcept {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8U) |
           (static_cast<uint32_t>(p[2]) << 16U) |
           (static_cast<uint32_t>(p[3]) << 24U);
}

bool is_valid_sram_sp(uint32_t val) noexcept {
    return val >= 0x2000'0100U && val <= 0x2001'0000U && (val & 3U) == 0U;
}

bool is_valid_thumb_flash_vec(uint32_t val, uint32_t min_addr, uint32_t max_addr) noexcept {
    const uint32_t addr = val & ~1U;
    return addr >= min_addr && addr < max_addr && (val & 1U) == 1U;
}

struct PeSection {
    uint32_t va = 0U;
    uint32_t span = 0U;
    uint32_t raw_ptr = 0U;
    uint32_t raw_size = 0U;
};

uint32_t rva_to_file_offset(const std::vector<PeSection>& sections, uint32_t rva, size_t file_size) {
    for (const auto& s : sections) {
        if (rva >= s.va && rva < s.va + s.span) {
            const uint32_t rel = rva - s.va;
            if (rel >= s.raw_size || static_cast<size_t>(s.raw_ptr) + rel >= file_size) {
                throw std::runtime_error("PE resource RVA points outside section data");
            }
            return s.raw_ptr + rel;
        }
    }
    throw std::runtime_error("PE resource RVA does not map to any section");
}

bool match_rsrc_rt_bin_name(const uint8_t* pe, size_t size, uint32_t rsrc_base, uint32_t name_or_id) {
    if ((name_or_id & 0x8000'0000U) == 0U) {
        return name_or_id == 256U;
    }
    const uint32_t off = rsrc_base + (name_or_id & 0x7FFF'FFFFU);
    if (static_cast<size_t>(off) + 2U > size) {
        return false;
    }
    const uint16_t chars = read_u16_le(pe + off);
    if (chars != 6U || static_cast<size_t>(off) + 2U + 12U > size) {
        return false;
    }
    static constexpr char kExpect[6] = {'R', 'T', '_', 'B', 'I', 'N'};
    for (size_t i = 0; i < 6U; ++i) {
        if (pe[off + 2U + i * 2U] != static_cast<uint8_t>(kExpect[i]) ||
            pe[off + 2U + i * 2U + 1U] != 0U) {
            return false;
        }
    }
    return true;
}

std::vector<uint8_t> extract_pe_rt_bin(const uint8_t* pe, size_t size, uint32_t target_id) {
    if (size < 0x100U || pe[0] != 'M' || pe[1] != 'Z') {
        throw std::runtime_error("Not a valid PE/MZ executable");
    }
    const uint32_t pe_off = read_u32_le(pe + 0x3CU);
    if (static_cast<size_t>(pe_off) + 24U > size ||
        pe[pe_off] != 'P' || pe[pe_off + 1] != 'E' || pe[pe_off + 2] != 0 || pe[pe_off + 3] != 0) {
        throw std::runtime_error("Invalid PE header signature");
    }
    const uint16_t num_sections = read_u16_le(pe + pe_off + 6U);
    const uint16_t opt_size = read_u16_le(pe + pe_off + 20U);
    const uint32_t opt_off = pe_off + 24U;
    if (opt_size < 2U || static_cast<size_t>(opt_off) + opt_size > size) {
        throw std::runtime_error("Truncated PE optional header");
    }
    const uint16_t magic = read_u16_le(pe + opt_off);
    uint32_t num_dirs_off = 0U;
    uint32_t data_dir_off = 0U;
    if (magic == 0x10BU) {
        num_dirs_off = opt_off + 92U;
        data_dir_off = opt_off + 96U;
    } else if (magic == 0x20BU) {
        num_dirs_off = opt_off + 108U;
        data_dir_off = opt_off + 112U;
    } else {
        throw std::runtime_error("Unsupported PE optional header magic");
    }

    const uint32_t rsrc_dir_end = data_dir_off + 3U * 8U;
    if (opt_size < (rsrc_dir_end - opt_off) || static_cast<size_t>(rsrc_dir_end) > size) {
        throw std::runtime_error("Truncated PE data directories");
    }
    if (read_u32_le(pe + num_dirs_off) <= 2U) {
        throw std::runtime_error("PE executable has no Resource DataDirectory");
    }
    const uint32_t rsrc_rva = read_u32_le(pe + data_dir_off + 16U);
    const uint32_t rsrc_sz = read_u32_le(pe + data_dir_off + 20U);
    if (rsrc_rva == 0U || rsrc_sz == 0U) {
        throw std::runtime_error("PE executable has empty .rsrc directory");
    }

    const uint32_t sec_table_off = opt_off + opt_size;
    std::vector<PeSection> sections;
    sections.reserve(num_sections);
    for (uint16_t i = 0; i < num_sections; ++i) {
        const uint32_t e = sec_table_off + static_cast<uint32_t>(i) * 40U;
        if (static_cast<size_t>(e) + 40U > size) {
            throw std::runtime_error("Truncated PE section table");
        }
        PeSection s;
        const uint32_t vsize = read_u32_le(pe + e + 8U);
        s.va = read_u32_le(pe + e + 12U);
        s.raw_size = read_u32_le(pe + e + 16U);
        s.raw_ptr = read_u32_le(pe + e + 20U);
        s.span = std::max(vsize, s.raw_size);
        sections.push_back(s);
    }

    const uint32_t rsrc_base = rva_to_file_offset(sections, rsrc_rva, size);
    auto read_dir_count = [&](uint32_t rel_off) -> uint32_t {
        const uint32_t off = rsrc_base + rel_off;
        if (static_cast<size_t>(off) + 16U > size) {
            throw std::runtime_error("PE resource directory header out of bounds");
        }
        return static_cast<uint32_t>(read_u16_le(pe + off + 12U)) +
               static_cast<uint32_t>(read_u16_le(pe + off + 14U));
    };

    const uint32_t root_count = read_dir_count(0U);
    for (uint32_t i = 0; i < root_count; ++i) {
        const uint32_t ent = rsrc_base + 16U + i * 8U;
        if (static_cast<size_t>(ent) + 8U > size) {
            throw std::runtime_error("Truncated root resource entry");
        }
        const uint32_t type_id = read_u32_le(pe + ent);
        const uint32_t sub1 = read_u32_le(pe + ent + 4U);
        if (!match_rsrc_rt_bin_name(pe, size, rsrc_base, type_id) || (sub1 & 0x8000'0000U) == 0U) {
            continue;
        }
        const uint32_t type_rel = sub1 & 0x7FFF'FFFFU;
        const uint32_t name_count = read_dir_count(type_rel);
        for (uint32_t j = 0; j < name_count; ++j) {
            const uint32_t nent = rsrc_base + type_rel + 16U + j * 8U;
            if (static_cast<size_t>(nent) + 8U > size) {
                throw std::runtime_error("Truncated name resource entry");
            }
            const uint32_t name_id = read_u32_le(pe + nent);
            const uint32_t sub2 = read_u32_le(pe + nent + 4U);
            if (name_id != target_id || (sub2 & 0x8000'0000U) == 0U) {
                continue;
            }
            const uint32_t lang_rel = sub2 & 0x7FFF'FFFFU;
            const uint32_t lang_count = read_dir_count(lang_rel);
            for (uint32_t k = 0; k < lang_count; ++k) {
                const uint32_t lent = rsrc_base + lang_rel + 16U + k * 8U;
                if (static_cast<size_t>(lent) + 8U > size) {
                    throw std::runtime_error("Truncated lang resource entry");
                }
                const uint32_t lang_id = read_u32_le(pe + lent);
                const uint32_t leaf_ptr = read_u32_le(pe + lent + 4U);
                if (lang_id != 0U || (leaf_ptr & 0x8000'0000U) != 0U) {
                    continue;
                }
                const uint32_t leaf_off = rsrc_base + leaf_ptr;
                if (static_cast<size_t>(leaf_off) + 16U > size) {
                    throw std::runtime_error("Resource leaf entry out of bounds");
                }
                const uint32_t data_rva = read_u32_le(pe + leaf_off);
                const uint32_t data_sz = read_u32_le(pe + leaf_off + 4U);
                const uint32_t file_off = rva_to_file_offset(sections, data_rva, size);
                if (static_cast<size_t>(file_off) + data_sz > size) {
                    throw std::runtime_error("Resource payload extends past end of PE file");
                }
                return std::vector<uint8_t>(pe + file_off, pe + file_off + data_sz);
            }
        }
    }

    std::ostringstream oss;
    oss << "RT_BIN resource " << target_id << "/0 not found inside PE executable";
    throw std::runtime_error(oss.str());
}

MpkFirmwareImage validate_raw_flash(std::vector<uint8_t> flash_bytes) {
    if (flash_bytes.size() != MPK_FLASH_SIZE) {
        std::ostringstream oss;
        oss << "Expected 0x" << std::hex << MPK_FLASH_SIZE << " flash bytes, got 0x"
            << flash_bytes.size();
        throw std::runtime_error(oss.str());
    }

    const uint8_t* p = flash_bytes.data();
    const uint16_t vid = read_u16_be(p + kTrailerOff);
    const uint16_t pid = read_u16_be(p + kTrailerOff + 2U);
    if (vid != MPK_AKAI_VID || pid != MPK_AD21_PID) {
        std::ostringstream oss;
        oss << "Unexpected AD21 trailer VID:PID 0x" << std::hex << vid << ":0x" << pid;
        throw std::runtime_error(oss.str());
    }

    const uint16_t stored_sum = read_u16_be(p + kTrailerSum16Off);
    const uint16_t computed_sum = compute_trailer_checksum(p, flash_bytes.size());
    if (stored_sum != computed_sum) {
        std::ostringstream oss;
        oss << "Trailer sum16 mismatch: stored=0x" << std::hex << stored_sum
            << " computed=0x" << computed_sum;
        throw std::runtime_error(oss.str());
    }

    const uint32_t bl_sp = read_u32_le(p + 0U);
    const uint32_t bl_rst = read_u32_le(p + 4U);
    if (!is_valid_sram_sp(bl_sp) ||
        !is_valid_thumb_flash_vec(bl_rst, MPK_FLASH_BASE, MPK_FLASH_BASE + 0x5000U)) {
        throw std::runtime_error("Invalid AD21 bootloader vector table");
    }

    const uint32_t staged_len = MPK_AT32_APP_BASE - MPK_FLASH_BASE;
    const uint32_t half = staged_len / 2U;
    if (std::memcmp(p, p + half, half) != 0) {
        throw std::runtime_error("AT32 bootloader and staged copy differ");
    }

    const uint32_t app_sp = read_u32_le(p + staged_len);
    const uint32_t app_rst = read_u32_le(p + staged_len + 4U);
    if (!is_valid_sram_sp(app_sp) ||
        !is_valid_thumb_flash_vec(app_rst, MPK_AT32_APP_BASE, 0x0801'CBFEU)) {
        throw std::runtime_error("Invalid AT32 application vector table at 0x0800A000");
    }

    MpkFirmwareImage img;
    img.app_base = MPK_AT32_APP_BASE;
    img.bootloader_sp = bl_sp;
    img.bootloader_reset = bl_rst;
    img.app_sp = app_sp;
    img.app_reset = app_rst;
    img.vid = vid;
    img.pid = pid;
    img.version_maj = p[kTrailerOff + 6U];
    img.version_min = p[kTrailerOff + 7U];
    img.trailer_sum16 = stored_sum;
    img.flash_bytes = std::move(flash_bytes);
    return img;
}

}  // namespace

uint16_t compute_trailer_checksum(const uint8_t* data, size_t size) {
    if (data == nullptr || size != MPK_FLASH_SIZE) {
        throw std::runtime_error("Expected 128 KiB image for sum16 checksum");
    }
    const uint32_t sum = std::accumulate(data, data + kTrailerSum16Off, 0U);
    return static_cast<uint16_t>(sum & 0xFFFFU);
}

MpkFirmwareImage load_mpk_firmware_bytes(
    const uint8_t* data,
    size_t size,
    uint32_t resource_id) {
    if (data == nullptr || size == 0U) {
        throw std::runtime_error("Empty firmware input buffer");
    }
    if (size >= 2U && data[0] == 'M' && data[1] == 'Z') {
        return validate_raw_flash(extract_pe_rt_bin(data, size, resource_id));
    }
    if (size == MPK_FLASH_SIZE) {
        return validate_raw_flash(std::vector<uint8_t>(data, data + size));
    }
    throw std::runtime_error("Input is neither a PE32 executable nor a 128 KiB flash image");
}

MpkFirmwareImage load_mpk_firmware_file(
    const std::string& path,
    uint32_t resource_id) {
    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    if (!ifs) {
        throw std::runtime_error("Cannot open firmware file: " + path);
    }
    const std::streamsize sz = ifs.tellg();
    if (sz <= 0) {
        throw std::runtime_error("Empty or unreadable firmware file: " + path);
    }
    std::vector<uint8_t> buf(static_cast<size_t>(sz));
    ifs.seekg(0, std::ios::beg);
    if (!ifs.read(reinterpret_cast<char*>(buf.data()), sz)) {
        throw std::runtime_error("Failed reading firmware file: " + path);
    }
    return load_mpk_firmware_bytes(buf.data(), buf.size(), resource_id);
}

std::string default_firmware_path() {
#ifdef MPK_REPO_ROOT
    return std::string(MPK_REPO_ROOT) +
           "/firmware/v00.23/mpk_mini_play_mk3_v00.23_at32.bin";
#else
    return {};
#endif
}

}  // namespace mpk
