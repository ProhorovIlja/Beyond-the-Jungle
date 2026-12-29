// Read-only structural and EDC scan of a local raw Mode 2/2352 CD image.
// Does not decode media, extract files, or generate game executable code.
#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

namespace fs = std::filesystem;
constexpr std::size_t sector_size = 2352;
using Sector = std::array<std::uint8_t, sector_size>;

constexpr auto edc_table() {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t i = 0; i < table.size(); ++i) {
        auto value = i;
        for (int bit = 0; bit < 8; ++bit)
            value = (value >> 1) ^ ((value & 1u) ? 0xD8018001u : 0u);
        table[i] = value;
    }
    return table;
}
constexpr auto table = edc_table();

std::uint32_t edc(const std::uint8_t* data, std::size_t length) {
    std::uint32_t result = 0;
    for (std::size_t i = 0; i < length; ++i)
        result = (result >> 8) ^ table[(result ^ data[i]) & 0xffu];
    return result;
}

std::uint32_t little_u32(const std::uint8_t* p) {
    return std::uint32_t(p[0]) | (std::uint32_t(p[1]) << 8)
        | (std::uint32_t(p[2]) << 16) | (std::uint32_t(p[3]) << 24);
}

struct Fragment {
    fs::path name;
    std::uintmax_t bytes;
    fs::file_time_type modified;
};

class Stream {
    std::vector<Fragment> files_;
    std::size_t active_ = 0;
    std::ifstream input_;
    std::uintmax_t remaining_ = 0;
    void open_next() {
        input_.close();
        input_.clear();
        if (active_ >= files_.size())
            throw std::runtime_error("Unexpected end of image");
        auto& next = files_[active_++];
        input_.open(next.name, std::ios::binary);
        if (!input_) throw std::runtime_error("Cannot open fragment");
        remaining_ = next.bytes;
    }
public:
    std::uintmax_t size = 0;
    explicit Stream(const std::vector<fs::path>& names) {
        for (const auto& name : names) {
            if (!fs::is_regular_file(name))
                throw std::runtime_error("Inputs must be regular files");
            for (const auto& existing : files_) {
                if (fs::equivalent(existing.name, name))
                    throw std::runtime_error("Duplicate image fragment");
            }
            const auto bytes = fs::file_size(name);
            if (!bytes || bytes > std::numeric_limits<std::uintmax_t>::max() - size)
                throw std::runtime_error("Empty fragment or image size overflow");
            files_.push_back({name, bytes, fs::last_write_time(name)});
            size += bytes;
        }
        if (!size || size % sector_size)
            throw std::runtime_error("Image does not contain whole raw sectors");
    }
    void read_sector(Sector& out) {
        std::size_t offset = 0;
        while (offset != out.size()) {
            if (!remaining_) open_next();
            const auto count = static_cast<std::size_t>(
                std::min<std::uintmax_t>(remaining_, out.size() - offset));
            input_.read(reinterpret_cast<char*>(out.data()+offset),
                        static_cast<std::streamsize>(count));
            if (input_.gcount() != static_cast<std::streamsize>(count))
                throw std::runtime_error("Fragment truncated during scan");
            remaining_ -= count;
            offset += count;
        }
    }
    void verify_unchanged() const {
        for (const auto& file : files_) {
            if (fs::file_size(file.name) != file.bytes ||
                    fs::last_write_time(file.name) != file.modified)
                throw std::runtime_error("Fragment changed during scan");
        }
    }
};

struct Totals {
    std::uintmax_t form1 = 0, form2 = 0, checked = 0;
    std::uintmax_t form2_edc_absent = 0, edc_mismatch = 0;
    std::uintmax_t bad_sync = 0, bad_mode = 0, bad_subheader = 0;
    std::uintmax_t first_bad = std::numeric_limits<std::uintmax_t>::max();
};

void inspect(const Sector& sector, Totals& t, std::uintmax_t index) {
    const auto flag = [&] { t.first_bad = std::min(t.first_bad, index); };
    if (sector[0] != 0 || sector[11] != 0 ||
            !std::all_of(sector.begin()+1, sector.begin()+11,
                         [](auto byte) { return byte == 0xff; })) {
        ++t.bad_sync; flag(); return;
    }
    if (sector[15] != 2) {
        ++t.bad_mode; flag(); return;
    }
    if (!std::equal(sector.begin()+16, sector.begin()+20, sector.begin()+20)) {
        ++t.bad_subheader; flag(); return;
    }
    const bool form2 = (sector[18] & 0x20u) != 0;
    const std::size_t end = form2 ? 2348 : 2072;
    if (form2) ++t.form2; else ++t.form1;
    const auto stored = little_u32(sector.data()+end);
    const auto computed = edc(sector.data()+16, end-16);
    if (stored == computed) {
        ++t.checked;
    } else if (form2 && stored == 0) {
        // Form 2 can omit EDC. A zero field cannot certify payload integrity.
        ++t.form2_edc_absent;
    } else {
        ++t.edc_mismatch; flag();
    }
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: raw_sector_scan <image-or-part1> [part2 ...]\n";
        return 2;
    }
    try {
        std::vector<fs::path> paths;
        for (int i = 1; i < argc; ++i) paths.emplace_back(argv[i]);
        Stream stream(paths);
        Totals totals;
        Sector sector{};
        const auto count = stream.size / sector_size;
        for (std::uintmax_t i = 0; i < count; ++i) {
            stream.read_sector(sector);
            inspect(sector, totals, i);
        }
        stream.verify_unchanged();
        const bool bad = totals.first_bad != std::numeric_limits<std::uintmax_t>::max();
        std::cout << "{\n"
            << "  \"sectors\": " << count << ",\n"
            << "  \"form1\": " << totals.form1 << ",\n"
            << "  \"form2\": " << totals.form2 << ",\n"
            << "  \"edc_verified\": " << totals.checked << ",\n"
            << "  \"form2_edc_absent\": " << totals.form2_edc_absent << ",\n"
            << "  \"edc_mismatch\": " << totals.edc_mismatch << ",\n"
            << "  \"bad_sync\": " << totals.bad_sync << ",\n"
            << "  \"bad_mode\": " << totals.bad_mode << ",\n"
            << "  \"bad_subheader\": " << totals.bad_subheader << ",\n"
            << "  \"first_bad_sector\": ";
        if (bad) std::cout << totals.first_bad; else std::cout << "null";
        std::cout << ",\n  \"status\": \"" << (bad ? "failed" :
            totals.form2_edc_absent ? "partial_edc_coverage" : "verified") << "\"\n}\n";
        return bad ? 1 : 0;
    } catch (const std::exception& e) {
        std::cerr << "Scan failed: " << e.what() << '\n';
        return 2;
    }
}
