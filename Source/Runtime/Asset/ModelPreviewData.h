#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct ModelVertex
{
	float Position[3];
	float Normal[3];
	float UV[2];
	float VertexColor[4];
};

inline constexpr uint32_t ModelMaterialTextureSlotCount = 5u;

enum class EModelMaterialTextureSlot : uint32_t
{
	BaseColor = 0u,
	Normal,
	MetalRoughness,
	Emissive,
	AmbientOcclusion,
	Count
};

/// Matches the MaterialConstants cbuffer in SceneModel.frag. The scalar factors keep the material
/// representation independent from the textures, so the shader can keep working while texture assets
/// are still loading asynchronously.
struct ModelMaterialConstants
{
	/// x: roughness factor, y: metallic factor, z: normal strength, w: occlusion strength.
	float Params0[4] = {1.0f, 0.0f, 1.0f, 1.0f};
	/// xyz: emissive factor, w: alpha cutoff.
	float Params1[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	/// x: baked texture availability bits (normal, metal-roughness, emissive, ambient occlusion).
	uint32_t Flags[4] = {0u, 0u, 0u, 0u};
};

struct ModelMaterial
{
	float BaseColor[4] = {1.0f, 1.0f, 1.0f, 1.0f};
	ModelMaterialConstants Constants;
	int32_t TextureIndex = -1;
	std::string MaterialName;
};

struct ModelDraw
{
	uint32_t FirstIndex = 0u;
	uint32_t IndexCount = 0u;
	uint32_t MaterialIndex = 0u;
	int32_t NodeIndex = 0;
};

struct ModelNode
{
	int32_t Parent = -1;
	float Translation[3] = {0.0f, 0.0f, 0.0f};
	/// x, y, z, w
	float Rotation[4] = {0.0f, 0.0f, 0.0f, 1.0f};
	float Scale[3] = {1.0f, 1.0f, 1.0f};
};

enum class EModelAnimationPath : uint8_t
{
	Translation,
	Rotation,
	Scale
};

enum class EModelAnimationInterpolation : uint8_t
{
	Linear,
	Step
};

struct ModelAnimationChannel
{
	int32_t NodeIndex = -1;
	EModelAnimationPath Path = EModelAnimationPath::Translation;
	EModelAnimationInterpolation Interpolation = EModelAnimationInterpolation::Linear;
	std::vector<float> Times;
	/// Three floats per key for translation/scale, four (x, y, z, w) for rotation.
	std::vector<float> Values;
};

struct ModelAnimation
{
	std::string AnimationName;
	float Duration = 0.0f;
	std::vector<ModelAnimationChannel> Channels;
};
