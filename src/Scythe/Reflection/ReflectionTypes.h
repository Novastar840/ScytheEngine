#pragma once
#include <functional>
#include <memory>
#include <ranges>
#include <string>
#include <unordered_map>
#include <Core/GameObjectID.h>

namespace Scythe
{
    class Component;
    class Subsystem;
    class GameObject;
}

namespace Scythe::Reflection
{
    struct PropertyInfo
    {
        std::string name;
        std::string typeName;
        size_t offset;
        std::unordered_map<std::string, std::string> metadata;
    };

    struct FunctionInfo
    {
        std::string name;
        std::string returnType;
        std::vector<std::string> paramTypes;
        bool isStatic = false;
    };

    struct ClassInfo
    {
        std::string name;
        std::string namespaceQualifiedName;
        std::string baseClassName;
        std::vector<PropertyInfo> properties;
        std::vector<FunctionInfo> functions;
        std::unordered_map<std::string, std::string> classMetadata;
        
        std::function<std::unique_ptr<Component>()>   makeComponent;
        std::function<std::unique_ptr<Subsystem>()>   makeSubsystem;
        std::function<std::unique_ptr<GameObject>(GameObjectID)>  makeGameObject;
    };
    
    class TypeRegistry
    {
    public:
        static TypeRegistry& Get()
        {
            static TypeRegistry instance;
            return instance;
        }
        
        void Register(const ClassInfo* info)
        {
            m_Classes.push_back(info);
        }
        
        template <typename Fn>
            requires std::invocable<Fn, const ClassInfo&>
        void ForEach(Fn&& function)
        {
            for (auto& info : m_Classes)
                function(*info);
        }
        
        const ClassInfo* FindByName(const std::string& name) const
        {
            for (const ClassInfo* c : m_Classes)
            {
                if (c->name == name)
                {
                    return c;
                }
            }
            return nullptr;
        }

        const std::vector<const ClassInfo*>& GetAllClasses() const { return m_Classes; }
    private:
        std::vector<const ClassInfo*> m_Classes;
    };
}
