#include "Scene/Scene.h"
#include "Scene/SceneVisitor.h"
#include "Asset/AssetDatabase.h"
#include "Async/Task.h"
#include "Components/PrimitiveComponent.h"
#include "Misc/Paths.h"

void Scene::Tick(float ElapsedSeconds)
{
	if (!IsReady())
	{
		return;
	}

	for (auto& Entity : GetAllEntities())
	{
		if (!Entity.IsAlive() || !Entity.IsVisible())
		{ 
			continue;
		}

		for (auto Comp : Entity.GetAllComponents())
		{
			if (Comp && Comp->IsTickable())
			{
				Comp->Tick(ElapsedSeconds);
			}
		}
	}
}

void Scene::AddPrimitive(const PrimitiveComponent* PrimitiveComp)
{
	AddedPrimitives.push_back(PrimitiveComp);
}

void Scene::RemovePrimitive(const PrimitiveComponent* PrimitiveComp)
{
	assert(TFTask::IsGameThread());

	RemovedPrimitives.push_back(PrimitiveComp);
}
 
void Scene::OnPostLoad()
{
	AssimpLoadRequests.reset(new AssetLoadRequests());
	AssimpLoadRequests->reserve(AssimpScenes.size());

	for (const auto& ScenePath : AssimpScenes)
	{
		std::filesystem::path AiScenePath(ScenePath);
		if (!std::filesystem::exists(AiScenePath))
		{
			AiScenePath = Paths::GltfSampleModelPath() / ScenePath;
			if (!std::filesystem::exists(AiScenePath))
			{
				LOG_WARNING(LogDefault, "Assimp scene \"{}\" not exists", ScenePath);
				continue;
			}
		}

		AssimpLoadRequests->emplace_back(AssetLoadRequest{AiScenePath.string()});
	}

	for (auto& Request : *AssimpLoadRequests)
	{
		Request.OnLoaded = [LocalLoadRequests = AssimpLoadRequests.get(), this](Asset&) {
			for (const auto& LocalRequest : *LocalLoadRequests)
			{
				if (!LocalRequest.Target->IsReady())
				{
					return;
				}
			}

			for (const auto& LocalRequest : *LocalLoadRequests)
			{
				Integrate(*this, *Cast<AssimpScene>(LocalRequest.Target));
			}

			for (auto& Ent : GetAllEntities())
			{
				for (auto& PrimitiveComp : Ent.GetComponents<PrimitiveComponent>())
				{
					AddPrimitive(PrimitiveComp.get());
				}
			}

			SetStatus(EStatus::Ready);
		};
	}

	AssetDatabase::Get().RequestLoad(*AssimpLoadRequests);
}

Scene::~Scene()
{
	RemoveInvalidEntities();
	Save(true);
}
