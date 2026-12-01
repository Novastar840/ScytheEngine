#pragma once
#include "Reflection/ReflectionTypes.h"


namespace Scythe
{
    class Subsystem
    {
    public:
        virtual ~Subsystem() = default;

        virtual bool Initialize() { return true; }
        virtual void Shutdown() {}
        virtual void Update(float deltaTime) {}

        virtual const char* GetName() const = 0;
    };
    
    template <typename T>
    class SubsystemImpl : public Subsystem
    {
    public:
        const char* GetName() const override { return StaticClassInfo().name.c_str(); }
    private:
        static const Reflection::ClassInfo& StaticClassInfo()
        {
            return T::StaticClassInfo();
        }
    };
}
