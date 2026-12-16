#pragma once

#include "Asset/JsonAsset.h"
#include "Scene/SceneGraph.h"
#include "Components/ComponentPool.h"
#include "Components/Camera.h"
#include "Core/Tickable.h"

enum class ESceneAnimationPath : uint8_t
{
	Translation,
	Rotation,
	Scale
};

enum class ESceneAnimationInterpolation : uint8_t
{
	Linear,
	Step
};

struct SceneAnimationChannel
{
	EntityID Target;
	ESceneAnimationPath Path = ESceneAnimationPath::Translation;
	ESceneAnimationInterpolation Interpolation = ESceneAnimationInterpolation::Linear;
	std::vector<float> Times;
	/// Three floats per key for translation/scale, four (x, y, z, w) for rotation.
	std::vector<float> Values;
};

struct SceneAnimationClip
{
	std::string Name;
	float Duration = 0.0f;
	std::vector<SceneAnimationChannel> Channels;
};

struct AssimpScene : public Asset, public SceneGraph
{
	using Asset::Asset;

	/// Animation clips imported from Assimp. Channels target the node entities created by
	/// AssimpSceneLoader.
	std::vector<SceneAnimationClip> Animations;
};

class Scene : public ITickable, public SceneGraph, public JsonAsset<Scene>
{
public:
	using BaseClass::BaseClass;

	~Scene();

	void Tick(float ElapsedSeconds) override final;

	void AddPrimitive(const class PrimitiveComponent* PrimitiveComp);
	void RemovePrimitive(const class PrimitiveComponent* PrimitiveComp);

	inline const std::vector<const class PrimitiveComponent*>& GetAddedPrimitives() const { return AddedPrimitives; }
	inline const std::vector<const class PrimitiveComponent*>& GetRemovedPrimitives() const { return RemovedPrimitives; }

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_BASE(BaseClass),
			CEREAL_BASE(SceneGraph),
			CEREAL_NVP(AssimpScenes),
			CEREAL_NVP(Cameras),
			CEREAL_NVP(Components)
		);
	}
protected:
	void OnPostLoad() override final;
private:
	std::vector<std::string> AssimpScenes;

	std::vector<std::shared_ptr<Camera>> Cameras;

	std::vector<const class PrimitiveComponent*> AddedPrimitives;
	std::vector<const class PrimitiveComponent*> RemovedPrimitives;

	std::unordered_map<size_t, std::vector<std::shared_ptr<ComponentBase>>> Components;

	std::shared_ptr<AssetLoadRequests> AssimpLoadRequests;
};
