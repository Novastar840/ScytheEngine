#pragma once
#include "Core/Component.h"
#include <memory>

#include "TransformComponent.h"

#include "MeshRendererComponent.generated.h"

namespace Scythe
{
    class Model;
    class Shader;

    SCYTHE_CLASS()
    class MeshRendererComponent : public ComponentImpl<MeshRendererComponent>
    {
        GENERATED_BODY()
    public:
        MeshRendererComponent() = default;

        explicit MeshRendererComponent(std::shared_ptr<Model> model);

        explicit MeshRendererComponent(Model&& model);

        void Draw(const std::shared_ptr<Shader>& shader) const;
    
    protected:
        void OnAttach(GameObject* owner) override;
    private:
        std::shared_ptr<Model> m_Model;
        TransformComponent* m_TransformComponent = nullptr;
    };
}
