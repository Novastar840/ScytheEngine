#pragma once
#include "Reflection/TypeHash.h"

namespace Scythe
{
    /// Intentionally has no definition. A component that forgets to specialize
    /// this fails to compile with "incomplete type".
    template <typename T>
    struct ComponentTypeID;
}