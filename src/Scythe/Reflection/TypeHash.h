#pragma once
#include <cstdint>
#include <string_view>

namespace Scythe::Reflection
{
    /// FNV-1a (32-bit)
    inline constexpr uint32_t TypeHash(std::string_view text)
    {
        uint32_t hash = 2166136261u;
        for (const char c : text)
        {
            hash ^= static_cast<uint8_t>(c); // xor
            hash *= 16777619u;
        }
        return hash;
    }
    
    inline constexpr uint32_t InvalidTypeID = 0;
}
