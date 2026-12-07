#pragma once
#include "Subsystem.h"
#include <utility>
#include "Timers.h"

namespace Scythe 
{
#define GET_STATIC_CLASS_INFO_FROM_T T::StaticClassInfo()
    
    class SubsystemManager 
    {
    public:
        // Automatically instantiate every subsystem registered via
        // SCYTHE_SUBSYSTEM(...)
        void RegisterAllFromRegistry()
        {
            TimingGuard timer;
            timer.SetLabel("subsystem registration");
            timer.SetNow();
            Reflection::TypeRegistry::Get().ForEach([this](const Reflection::ClassInfo& info)
            {
                if (info.makeSubsystem)
                    Register(&info, info.makeSubsystem());
            });
            timer.PrintTime();
        }
        
        Subsystem* Register(const Reflection::ClassInfo* info, UniquePtr<Subsystem> subsystem)
        {
            if (auto it = m_Subsystems.find(info); it != m_Subsystems.end())
                return it->second.get();

            Subsystem* ptr = subsystem.get();
            m_InitOrder.push_back(ptr);
            m_Subsystems.emplace(info, std::move(subsystem));
            return ptr;
        }
        
        template<typename T, typename... Args>
            requires std::is_base_of_v<Subsystem, T> && std::constructible_from<T, Args...>
        T* Register(Args&&... args)
        {
            const Reflection::ClassInfo* info = &GET_STATIC_CLASS_INFO_FROM_T;

            if (const auto it = m_Subsystems.find(info); it != m_Subsystems.end())
            {
                return static_cast<T*>(it->second.get());
            }
            
            auto subsystem = std::make_unique<T>(std::forward<Args>(args)...);
            T* ptr = subsystem.get();
            
            m_Subsystems[info] = std::move(subsystem);
            m_InitOrder.push_back(ptr);
            
            return ptr;
        }
        
        template<typename T>
            requires std::is_base_of_v<Subsystem, T>
        T* Get() const 
        {
            const Reflection::ClassInfo* info = &GET_STATIC_CLASS_INFO_FROM_T;
            if (const auto it = m_Subsystems.find(info); it != m_Subsystems.end()) 
            {
                return static_cast<T*>(it->second.get());
            }
            return nullptr;
        }
        
        void InitializeAll() const
        {
            for (auto* sub : m_InitOrder)
            {
                SPDLOG_INFO("Initializing: {}", sub->GetName());
                if (!sub->Initialize())
                {
                    SPDLOG_ERROR("FATAL: Failed to initialize {}", sub->GetName());
                }
            }
        }
        
        void ShutdownAll() 
        {
            for (auto it = m_InitOrder.rbegin(); it != m_InitOrder.rend(); ++it) 
            {
                std::cout << "[Scythe] Shutting down: " << (*it)->GetName() << "\n";
                (*it)->Shutdown();
            }
            m_Subsystems.clear();
            m_InitOrder.clear();
        }
        
        void Update(float deltaTime) const
        {
            for (auto subsystem : m_InitOrder)
            {
                subsystem->Update(deltaTime);
            }
        }
    private:
        std::unordered_map<const Reflection::ClassInfo*, std::unique_ptr<Subsystem>> m_Subsystems;
        std::vector<Subsystem*> m_InitOrder;
    };
}