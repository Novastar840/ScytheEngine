#pragma once
#include <algorithm>
#include <assert.h>
#include <cstdint>
#include "GameObjectID.h"

namespace Scythe
{
    class GameObjectIDAllocator
    {
    public:
        explicit GameObjectIDAllocator(uint16_t authority = GameObjectID::LocalAuthority)
            : m_Authority(authority)
        {
            assert(authority <= GameObjectID::MaxAuthority);
        }
        
        GameObjectID Next()
        {
            assert(m_NextLocal <= GameObjectID::MaxLocal);
            return GameObjectID::FromParts(m_Authority, m_NextLocal++);
        }
        
        // Called when loading objects that already have IDs
        void ReserveAbove(uint64_t local) { m_NextLocal = std::max(m_NextLocal, local + 1); }

        uint16_t Authority() const { return m_Authority; }
    private:
        uint16_t m_Authority;
        uint64_t m_NextLocal = 1;
    };
}