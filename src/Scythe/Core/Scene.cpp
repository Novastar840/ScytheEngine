#include "Scene.h"

#include "Components/TransformComponent.h"

namespace Scythe
{
    Scene::Scene(const std::string& name)
        : m_Name(name)
    {
    }

    Scene::Scene(std::string&& name)
        : m_Name(std::move(name))
    {
    }

    GameObject* Scene::CreateGameObject(
        const std::string& name, 
        const Vec3& position, 
        const Vec3& rotation, 
        const Vec3& scale)
    {
        return AddGameObject(std::make_unique<GameObject>(
            NextID(), name, MakeComponent<TransformComponent>(position, rotation, scale)));
    }

    GameObject* Scene::CreateGameObject(const std::string& name, const Vec3& position)
    {
        return AddGameObject(std::make_unique<GameObject>(
            NextID(), name, MakeComponent<TransformComponent>(position)));
    }

    GameObject* Scene::AdoptGameObject(std::unique_ptr<GameObject> obj)
    {
        assert(obj->GetID().IsValid());
        assert(FindGameObject(obj->GetID()) == nullptr && "duplicate ID in scene");
        if (m_IDAllocator && obj->GetID().Authority() == m_IDAllocator->Authority())
            m_IDAllocator->ReserveAbove(obj->GetID().Local());
        return AddGameObject(std::move(obj));
    }

    GameObject* Scene::FindGameObject(GameObjectID id) const
    {
        if (!id.IsValid()) return nullptr;
        for (const auto& go : m_GameObjects)
            if (go->GetID() == id) return go.get();
        return nullptr;
    }

    void Scene::DestroyGameObject(GameObjectID id)
    {
        DestroyGameObject(FindGameObject(id));
    }

    void Scene::DestroyGameObject(const GameObject* target)
    {
        for (auto& gameObject : m_GameObjects)
        {
            if (gameObject.get() == target)
            {
                std::swap(gameObject, m_GameObjects.back());
                m_GameObjects.pop_back();
                return;
            }
        }
    }

    void Scene::Update(float deltaTime)
    {
        for (auto& gameObject : m_GameObjects)
        {
            gameObject->Update(deltaTime);
        }
    }

    GameObject* Scene::AddGameObject(std::unique_ptr<GameObject> obj)
    {
        m_GameObjects.push_back(std::move(obj));
        return m_GameObjects.back().get();
    }
}
