// unzip.cpp : see unzip.h (the inflating is stb_image's, built in png.cpp)
#include "unzip.h"
#include "pak.h"
#include "../../third_party/stb/stb_image.h"
#include <cstdint>

namespace mc {

bool unzip(const std::string& z, std::vector<ZipItem>& out, std::string& err) {
    out.clear();
    auto u16 = [&](size_t p) { return p + 2 <= z.size() ? (uint32_t)(uint8_t)z[p] | (uint32_t)(uint8_t)z[p + 1] << 8 : 0u; };
    auto u32 = [&](size_t p) { return u16(p) | u16(p + 2) << 16; };
    size_t end = std::string::npos;   // the list's end: near the end of the file (a comment may follow it)
    if (z.size() >= 22) for (size_t p = z.size() - 22, stop = z.size() > 22 + 65535 ? z.size() - 22 - 65535 : 0;; p--) { if (u32(p) == 0x06054b50) { end = p; break; } if (p == stop) break; }
    if (end == std::string::npos) { err = "this is not a zip file (or it is cut short)"; return false; }
    const uint32_t count = u16(end + 10); size_t p = u32(end + 16);
    if (u32(end + 16) == 0xFFFFFFFFu) { err = "a zip of this kind (zip64) can't be read: unpack it with Windows"; return false; }
    for (uint32_t i = 0; i < count; i++) {
        if (p + 46 > z.size() || u32(p) != 0x02014b50) { err = "the zip's list of files is damaged"; return false; }
        const uint32_t flags = u16(p + 8), method = u16(p + 10), crc = u32(p + 16), packed = u32(p + 20), size = u32(p + 24), nl = u16(p + 28); const size_t at = u32(p + 42);
        if (p + 46 + nl > z.size()) { err = "the zip's list of files is damaged"; return false; }
        std::string name = z.substr(p + 46, nl); p += 46 + nl + u16(p + 30) + u16(p + 32);
        for (char& c : name) if (c == '\\') c = '/';
        if (name.empty() || name.back() == '/') continue;
        if (flags & 1) { err = name + " has a password"; return false; }
        if (at + 30 > z.size() || u32(at) != 0x04034b50) { err = name + " is damaged"; return false; }
        const size_t from = at + 30 + u16(at + 26) + u16(at + 28); if (from > z.size() || packed > z.size() - from || size > 1u << 30) { err = name + " is damaged"; return false; }
        ZipItem it; it.name = name;
        if (method == 0) it.data = z.substr(from, packed);
        else if (method == 8) { it.data.resize(size); if (size && stbi_zlib_decode_noheader_buffer(&it.data[0], (int)size, z.data() + from, (int)packed) != (int)size) { err = name + " could not be unpacked"; return false; } }
        else { err = name + " is packed in a way that can't be read: unpack the zip with Windows"; return false; }
        if (crc32Of(it.data) != crc) { err = name + " is damaged"; return false; }
        out.push_back(std::move(it));
    }
    return true;
}

}
