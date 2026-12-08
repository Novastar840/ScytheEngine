#include "GameObject.h"

namespace Scythe
{
    GameObject::GameObject(ID id, const std::string& name)
        : m_ID(id), m_Name(name)
    {
        assert(m_ID.IsValid() && "GameObject requires a valid identity");
    }
    
    GameObject::GameObject(GameObject&& other) noexcept
        : m_ID(std::exchange(other.m_ID, INVALID_ID)),
        m_Name(std::move(other.m_Name)),
        m_Components(std::move(other.m_Components))
    {
        for (auto& comp : m_Components) 
        {
            comp->m_Owner = this;
        }
    }
    
    void GameObject::AttachRaw(std::unique_ptr<Component> component)
    {
        Component* rawPtr = component.get();
        m_Components.push_back(std::move(component));
        rawPtr->m_Owner = this;
        rawPtr->OnAttach(this);
    }

    void GameObject::DetachAllComponents() const
    {
        for (auto& comp : m_Components)
        {
            comp->OnDetach();
        }
    }

    GameObject& GameObject::operator=(GameObject&& other) noexcept
    {
        if (this == &other)
            return *this;
        
        m_ID = std::exchange(other.m_ID, INVALID_ID);
        m_Name = std::move(other.m_Name);
        m_Components = std::move(other.m_Components);

        for (auto& comp : m_Components)
        {
            comp->m_Owner = this;
        }

        return *this;
    }

    bool GameObject::HasComponentTypeID(uint32_t typeID)
    {
        for (const auto& comp : m_Components) 
        {
            if (comp->GetTypeID() == typeID) return true;
        }
        return false;
    }

    Component* GameObject::GetComponentByID(uint32_t typeID)
    {
        for (const auto& comp : m_Components)
        {
            if (comp->GetTypeID() == typeID) return comp.get();
        }
        return nullptr;
    }
}
