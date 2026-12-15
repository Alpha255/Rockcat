#pragma once

#include "Core/Math/Matrix.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

struct ModelVertex
{
	float Position[3];
	float Normal[3];
	float UV[2];
	float Color[4];
};

struct ModelMaterial
{
	float BaseColor[4] = {1.0f, 1.0f, 1.0f, 1.0f};
	int32_t TextureIndex = -1;
	std::string Name;
};

struct ModelTexture
{
	uint32_t Width = 0u;
	uint32_t Height = 0u;
	std::vector<uint8_t> Pixels;
	std::string Name;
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
	std::string Name;
	float Duration = 0.0f;
	std::vector<ModelAnimationChannel> Channels;
};

struct ModelData
{
	/// Vertices are already transformed into the preview's world space, with the bottom of the model
	/// at Y = 0 and its X/Z bounds centered around the origin.
	std::vector<ModelVertex> Vertices;
	std::vector<uint32_t> Indices;
	std::vector<ModelMaterial> Materials;
	std::vector<ModelTexture> Textures;
	std::vector<ModelDraw> Draws;
	std::vector<ModelNode> Nodes;
	std::vector<ModelAnimation> Animations;

	float Min[3] = {0.0f, 0.0f, 0.0f};
	float Max[3] = {0.0f, 0.0f, 0.0f};
	float PreviewOffset[3] = {0.0f, 0.0f, 0.0f};

	bool IsEmpty() const
	{
		return Vertices.empty() || Indices.empty() || Draws.empty();
	}
};

/// Loads any Assimp-supported scene, including glTF/GLB, into CPU buffers that can be uploaded by a
/// renderer. Base-color textures are decoded to RGBA8 so renderers do not need an image library.
class ModelLoader
{
public:
	static bool Load(const std::filesystem::path& Path, ModelData& OutData, std::string& OutError);

	/// Computes node world matrices for a pose. AnimationIndex < 0 or an empty animation list selects
	/// the base node transforms. Nodes are expected in parent-before-child order.
	static void EvaluatePose(
		const std::vector<ModelNode>& Nodes,
		const std::vector<ModelAnimation>& Animations,
		int32_t AnimationIndex,
		float TimeSeconds,
		std::vector<Math::Matrix>& OutNodeWorldMatrices);
};
