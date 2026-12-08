#pragma once
#include "GameObject.h"
#include "GameObjectIDAllocator.h"
#include "glm/vec3.hpp"

namespace Scythe
{
    class Scene
    {
    public:
        Scene(const std::string& name);
        Scene(std::string&& name);
        
        GameObject* CreateGameObject(
            const std::string& name, 
            const Vec3& position, 
            const Vec3& rotation, 
            const Vec3& scale = Vec3(1.0f)
            );
        
        GameObject* CreateGameObject(const std::string& name = "", const Vec3& position = Vec3(0.0f));
        
        template <typename... Ts>
        GameObject* CreateGameObject(const std::string& name, std::unique_ptr<Ts>... components)
        {
            return AddGameObject(std::make_unique<GameObject>(NextID(), name, std::move(components)...));
        }
        
        /// Register an object that already carries an identity.
        GameObject* AdoptGameObject(std::unique_ptr<GameObject> obj);
        
        void SetIDAllocator(GameObjectIDAllocator* allocator) { m_IDAllocator = allocator; }
        
        GameObject* FindGameObject(GameObjectID id) const;
        
        void DestroyGameObject(GameObjectID id);
        void DestroyGameObject(const GameObject* target);
        
        int GetGameObjectCount() const { return static_cast<int>(m_GameObjects.size()); }
        
        void Update(float deltaTime);
    private:
        GameObjectID NextID()
        {
            assert(m_IDAllocator && "Scene has no allocator - register it via RuntimeManager::AddScene");
            return m_IDAllocator->Next();
        }
        GameObject* AddGameObject(std::unique_ptr<GameObject> obj);

        GameObjectIDAllocator* m_IDAllocator = nullptr;
        
        std::string m_Name;
        std::vector<std::unique_ptr<GameObject>> m_GameObjects;
    };
}
