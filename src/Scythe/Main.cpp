#include <filesystem>

#include "Model.h"
#include "Core/Window.h"
#include "Core/SceneObject.h"

#include <glm/gtc/type_ptr.hpp>

#include "../../../../../../../vcpkg/installed/x64-windows/include/llvm/Transforms/Instrumentation/AddressSanitizerOptions.h"
#include "Components/CameraComponent.h"
#include "Components/MeshRendererComponent.h"
#include "Components/TransformComponent.h"
#include "Core/RendererAPI.h"
#include "Core/Scene.h"
#include "Core/Shader.h"
#include "Core/SubsystemManager.h"
#include "Core/Timers.h"
#include "Subsystems/RuntimeManager.h"

using namespace Scythe;

static void SetupCamera(GameObject& camera)
{
	constexpr float FovDegrees = 45.0f;
	constexpr float AspectRatio = 800.0f / 600.0f;
	constexpr float NearPlane = 0.1f;
	constexpr float FarPlane = 100.0f;
	
	CameraPerspectiveProperties camProps{
		.Fov = FovDegrees,
		.AspectRatio = AspectRatio,
		.NearPlane = NearPlane,
		.FarPlane = FarPlane
	};
	camera.AddComponent<CameraComponent>(camProps);
}

int main()
{
	try
	{
		TimingGuard* startupTimer = new TimingGuard("Startup time");
		startupTimer->SetNow();
		
		std::unique_ptr<SubsystemManager> subsystemManager = std::make_unique<SubsystemManager>();
		subsystemManager->RegisterAllFromRegistry();
		subsystemManager->InitializeAll();

		RendererAPI::SetAPI(RendererAPI::API::OpenGL);

		auto window = Window::Create("EngineApp", 800, 600);
		RendererAPI::Initialize();

		spdlog::info("Working dir: {} ", std::filesystem::current_path().string());

		RuntimeManager* runtimeManager = subsystemManager->Get<RuntimeManager>();
		Scene* testScene = runtimeManager->CreateScene("TestScene");
		//SceneObject camera("Camera", Vec3(0.0f, 1.f, 2.0f));
		GameObject* camera = testScene->CreateGameObject("Camera", Vec3(Vec3(0.0f, 1.f, 2.0f)));
		
		SetupCamera(*camera);
		CameraComponent* camComp = camera->GetComponent<CameraComponent>();

		auto shader = Shader::Create("assets/shaders/basic.vert", "assets/shaders/basic.frag");
		shader->Bind();

		// SceneObject bunny("StanfordBunny", Vec3(0), Vec3(0), Vec3(5));
		GameObject* bunny = testScene->CreateGameObject("StanfordBunny", Vec3(0), Vec3(0), Vec3(5));
		auto bunnyTransform = bunny->GetComponent<TransformComponent>();

		Model bunnyModel("assets/models/stanford-bunny.obj", "StanfordBunny");

		bunny->AddComponent<MeshRendererComponent>(std::move(bunnyModel));
		spdlog::info("Model loaded");
		
		Vec3 bunnyPosition = bunnyTransform->GetPosition();
		bunnyPosition.y += 0.5f;
		camera->GetComponent<TransformComponent>()->LookAtRotation(bunnyPosition);

		RendererAPI::Get()->SetClearColor(Vec4(0.2f, 0.2f, 0.3f, 1.0f));

		window->SetMainCamera(camera->GetComponent<CameraComponent>());

		float lastFrame = 0.0;
		float bunnyYaw = 0.0f;
		
		startupTimer->PrintTime(TimingGuarPrintFormat::seconds);
		delete startupTimer;
		
		while (!window->ShouldClose())
		{
			float currentFrame = window->GetTime();
			float deltaTime = currentFrame - lastFrame;
			lastFrame = currentFrame;

			subsystemManager->Update(deltaTime);

			RendererAPI::Get()->Clear();

			bunnyYaw += 60.0f * deltaTime;
			bunnyTransform->SetRotation(Vec3(0.0f, bunnyYaw, 0.0f));

			Mat4 viewMatrix = camComp->GetViewMatrix(*camera->GetComponent<TransformComponent>());
			Mat4 projMatrix = camComp->GetProjectionMatrix();

			shader->SetMat4("uView", glm::value_ptr(viewMatrix));
			shader->SetMat4("uProjection", glm::value_ptr(projMatrix));

			auto* renderer = bunny->GetComponent<MeshRendererComponent>();
			if (renderer) {
				renderer->Draw(shader);
			}

			window->SwapBuffers();
			window->PollEvents();
		}

		subsystemManager->ShutdownAll();
	}
	catch (const std::exception& e)
	{
		spdlog::critical("Engine Initialization Failed: {}", e.what());
		return -1;
	}

	return 0;
}
