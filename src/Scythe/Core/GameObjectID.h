#pragma once
#include <cstdint>
#include <compare>

namespace Scythe
{
    class GameObjectID
    {
    public:
        static constexpr uint16_t LocalAuthority = 0;        // this process / future server
        static constexpr uint16_t MaxAuthority   = 0xFFFE;   // 0xFFFF reserved for Invalid
        static constexpr uint64_t MaxLocal       = 0x0000FFFFFFFFFFFFull;
        
        constexpr GameObjectID() = default;
        
        static constexpr GameObjectID FromParts(uint16_t authority, uint64_t local)
        {
            return GameObjectID((static_cast<uint64_t>(authority) << 48) | (local & MaxLocal));
        }
        static constexpr GameObjectID FromRaw(uint64_t raw) { return GameObjectID(raw); }
        static constexpr GameObjectID Invalid() { return GameObjectID(InvalidValue); }
        
        constexpr uint16_t Authority() const { return static_cast<uint16_t>(m_Value >> 48); }
        constexpr uint64_t Local()     const { return m_Value & MaxLocal; }
        constexpr uint64_t Raw()       const { return m_Value; }
        constexpr bool     IsValid()   const { return m_Value != InvalidValue; }
        
        constexpr bool operator==(const GameObjectID&) const = default;
        constexpr auto operator<=>(const GameObjectID&) const = default;
    private:
        static constexpr uint64_t InvalidValue = 0xFFFFFFFFFFFFFFFFull;
        explicit constexpr GameObjectID(uint64_t value) : m_Value(value) {}
        uint64_t m_Value = InvalidValue;
    };
}

template <>
struct std::hash<Scythe::GameObjectID>
{
    size_t operator()(const Scythe::GameObjectID& id) const noexcept
    {
        return std::hash<uint64_t>{}(id.Raw());
    }
};
