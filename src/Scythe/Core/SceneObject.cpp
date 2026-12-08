#include "SceneObject.h"

namespace Scythe
{
    SceneObject& SceneObject::operator=(SceneObject&& other) noexcept
    {
        if (this == &other)
            return *this;

        GameObject::operator=(std::move(other));
        m_TransformComponent = std::move(other.m_TransformComponent);
        return *this;
    }

    bool SceneObject::HasComponentTypeID(uint32_t typeID)
    {
        if (typeID == TransformComponent::StaticTypeID()) return true;
        return GameObject::HasComponentTypeID(typeID);
    }

    Component* SceneObject::GetComponentByID(uint32_t typeID)
    {
        if (typeID == TransformComponent::StaticTypeID()) 
            return &m_TransformComponent;
            
        return GameObject::GetComponentByID(typeID);
    }

    SceneObject::SceneObject(SceneObject&& other) noexcept
        : GameObject(std::move(other))
    {
        m_TransformComponent = std::move(other.m_TransformComponent);
    }
}
