#pragma once

#include "Core/Subsystem.h"
#include "Core/Scene.h"
#include "Reflection/ReflectionMacros.h"

#include "RuntimeManager.generated.h"

namespace Scythe
{
    SCYTHE_CLASS()
    class RuntimeManager : public SubsystemImpl<RuntimeManager>
    {
        GENERATED_BODY()
    public:
        bool Initialize() override;
        
        void AddScene(std::unique_ptr<Scene> scene);
        void RemoveScene(const Scene* target);
        Scene* CreateScene(const std::string& name);
        
    private:
        std::vector<UniquePtr<Scene>> m_Scenes;
    };
}
