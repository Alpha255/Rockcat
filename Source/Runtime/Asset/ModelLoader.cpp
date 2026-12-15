#include "Asset/ModelLoader.h"
#include "Core/SpdLogging.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <limits>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#pragma warning(push)
#pragma warning(disable:4819)
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <assimp/GltfMaterial.h>
#pragma warning(pop)

#pragma warning(push)
#pragma warning(disable:4244)
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
#pragma warning(pop)

namespace
{
	std::string PathToUtf8(const std::filesystem::path& Path)
	{
#if defined(__cpp_char8_t)
		const std::u8string Utf8 = Path.u8string();
		return std::string(reinterpret_cast<const char*>(Utf8.data()), Utf8.size());
#else
		return Path.u8string();
#endif
	}

	bool DecodeImage(const uint8_t* Data, size_t Size, ModelTexture& OutTexture, std::string& OutError)
	{
		if (!Data || Size == 0u || Size > static_cast<size_t>(std::numeric_limits<int>::max()))
		{
			OutError = "empty or oversized image";
			return false;
		}

		int32_t Width = 0;
		int32_t Height = 0;
		int32_t Channels = 0;
		stbi_uc* Pixels = stbi_load_from_memory(
			Data,
			static_cast<int>(Size),
			&Width,
			&Height,
			&Channels,
			STBI_rgb_alpha);

		if (!Pixels || Width <= 0 || Height <= 0)
		{
			OutError = stbi_failure_reason() ? stbi_failure_reason() : "unknown image error";
			if (Pixels)
			{
				stbi_image_free(Pixels);
			}
			return false;
		}

		OutTexture.Width = static_cast<uint32_t>(Width);
		OutTexture.Height = static_cast<uint32_t>(Height);
		OutTexture.Pixels.assign(
			Pixels,
			Pixels + static_cast<size_t>(Width) * static_cast<size_t>(Height) * 4u);
		stbi_image_free(Pixels);
		return true;
	}

	bool ReadFile(const std::filesystem::path& Path, std::vector<uint8_t>& OutBytes)
	{
		std::ifstream File(Path, std::ios::binary | std::ios::ate);
		if (!File.is_open())
		{
			return false;
		}

		const std::streamoff Size = File.tellg();
		if (Size <= 0)
		{
			return false;
		}

		OutBytes.resize(static_cast<size_t>(Size));
		File.seekg(0, std::ios::beg);
		File.read(reinterpret_cast<char*>(OutBytes.data()), Size);
		return File.good();
	}

	std::string GetMaterialName(const aiMaterial* Material)
	{
		aiString Name;
		if (Material && Material->Get(AI_MATKEY_NAME, Name) == AI_SUCCESS)
		{
			return std::string(Name.C_Str());
		}
		return {};
	}

	bool GetMaterialColor(const aiMaterial* Material, const char* Key, unsigned int Type, unsigned int Index, aiColor4D& OutColor)
	{
		if (!Material)
		{
			return false;
		}

		aiColor4D Color;
		if (aiGetMaterialColor(Material, Key, Type, Index, &Color) != AI_SUCCESS)
		{
			return false;
		}

		OutColor = Color;
		return true;
	}

	void TransformPoint(const Math::Matrix& Matrix, const float In[3], float Out[3])
	{
		Out[0] = In[0] * Matrix._11 + In[1] * Matrix._21 + In[2] * Matrix._31 + Matrix._41;
		Out[1] = In[0] * Matrix._12 + In[1] * Matrix._22 + In[2] * Matrix._32 + Matrix._42;
		Out[2] = In[0] * Matrix._13 + In[1] * Matrix._23 + In[2] * Matrix._33 + Matrix._43;
	}

	void CopyChannelValue(const ModelAnimationChannel& Channel, size_t KeyIndex, float OutValue[4])
	{
		const size_t Components = Channel.Path == EModelAnimationPath::Rotation ? 4u : 3u;
		for (size_t Component = 0u; Component < Components; ++Component)
		{
			OutValue[Component] = Channel.Values[KeyIndex * Components + Component];
		}
	}

	void EvaluateChannel(const ModelAnimationChannel& Channel, float TimeSeconds, float OutValue[4])
	{
		const size_t KeyCount = Channel.Times.size();
		if (KeyCount == 0u || Channel.Values.empty())
		{
			return;
		}

		if (TimeSeconds <= Channel.Times.front())
		{
			CopyChannelValue(Channel, 0u, OutValue);
			return;
		}
		if (TimeSeconds >= Channel.Times.back())
		{
			CopyChannelValue(Channel, KeyCount - 1u, OutValue);
			return;
		}

		auto NextIt = std::upper_bound(Channel.Times.begin(), Channel.Times.end(), TimeSeconds);
		const size_t NextIndex = static_cast<size_t>(std::distance(Channel.Times.begin(), NextIt));
		const size_t PrevIndex = NextIndex - 1u;

		if (Channel.Interpolation == EModelAnimationInterpolation::Step)
		{
			CopyChannelValue(Channel, PrevIndex, OutValue);
			return;
		}

		const float StartTime = Channel.Times[PrevIndex];
		const float EndTime = Channel.Times[NextIndex];
		const float Alpha = EndTime > StartTime ? (TimeSeconds - StartTime) / (EndTime - StartTime) : 0.0f;

		if (Channel.Path == EModelAnimationPath::Rotation)
		{
			const float* PrevValue = &Channel.Values[PrevIndex * 4u];
			const float* NextValue = &Channel.Values[NextIndex * 4u];
			const DirectX::XMVECTOR PrevQuat = DirectX::XMVectorSet(PrevValue[0], PrevValue[1], PrevValue[2], PrevValue[3]);
			const DirectX::XMVECTOR NextQuat = DirectX::XMVectorSet(NextValue[0], NextValue[1], NextValue[2], NextValue[3]);
			DirectX::XMVECTOR Result = DirectX::XMQuaternionSlerp(PrevQuat, NextQuat, Alpha);
			Result = DirectX::XMQuaternionNormalize(Result);
			DirectX::XMFLOAT4 Stored;
			DirectX::XMStoreFloat4(&Stored, Result);
			OutValue[0] = Stored.x;
			OutValue[1] = Stored.y;
			OutValue[2] = Stored.z;
			OutValue[3] = Stored.w;
		}
		else
		{
			const float* PrevValue = &Channel.Values[PrevIndex * 3u];
			const float* NextValue = &Channel.Values[NextIndex * 3u];
			for (size_t Component = 0u; Component < 3u; ++Component)
			{
				OutValue[Component] = PrevValue[Component] + (NextValue[Component] - PrevValue[Component]) * Alpha;
			}
		}
	}
}

void ModelLoader::EvaluatePose(
	const std::vector<ModelNode>& Nodes,
	const std::vector<ModelAnimation>& Animations,
	int32_t AnimationIndex,
	float TimeSeconds,
	std::vector<Math::Matrix>& OutNodeWorldMatrices)
{
	const size_t NodeCount = Nodes.size();
	OutNodeWorldMatrices.resize(NodeCount);

	if (NodeCount == 0u)
	{
		return;
	}

	std::vector<DirectX::XMFLOAT3> Translations(NodeCount);
	std::vector<DirectX::XMFLOAT4> Rotations(NodeCount);
	std::vector<DirectX::XMFLOAT3> Scales(NodeCount);

	for (size_t Index = 0u; Index < NodeCount; ++Index)
	{
		const ModelNode& Node = Nodes[Index];
		Translations[Index] = DirectX::XMFLOAT3(Node.Translation[0], Node.Translation[1], Node.Translation[2]);
		Rotations[Index] = DirectX::XMFLOAT4(Node.Rotation[0], Node.Rotation[1], Node.Rotation[2], Node.Rotation[3]);
		Scales[Index] = DirectX::XMFLOAT3(Node.Scale[0], Node.Scale[1], Node.Scale[2]);
	}

	if (AnimationIndex >= 0 && static_cast<size_t>(AnimationIndex) < Animations.size())
	{
		const ModelAnimation& Animation = Animations[static_cast<size_t>(AnimationIndex)];
		for (const ModelAnimationChannel& Channel : Animation.Channels)
		{
			if (Channel.NodeIndex < 0 || static_cast<size_t>(Channel.NodeIndex) >= NodeCount)
			{
				continue;
			}

			float Value[4]{};
			EvaluateChannel(Channel, TimeSeconds, Value);
			const size_t Index = static_cast<size_t>(Channel.NodeIndex);
			switch (Channel.Path)
			{
			case EModelAnimationPath::Translation:
				Translations[Index] = DirectX::XMFLOAT3(Value[0], Value[1], Value[2]);
				break;
			case EModelAnimationPath::Rotation:
				Rotations[Index] = DirectX::XMFLOAT4(Value[0], Value[1], Value[2], Value[3]);
				break;
			case EModelAnimationPath::Scale:
				Scales[Index] = DirectX::XMFLOAT3(Value[0], Value[1], Value[2]);
				break;
			}
		}
	}

	std::vector<DirectX::XMMATRIX> WorldMatrices(NodeCount);

	for (size_t Index = 0u; Index < NodeCount; ++Index)
	{
		const DirectX::XMVECTOR Scale = DirectX::XMLoadFloat3(&Scales[Index]);
		const DirectX::XMVECTOR Rotation = DirectX::XMQuaternionNormalize(DirectX::XMLoadFloat4(&Rotations[Index]));
		const DirectX::XMVECTOR Translation = DirectX::XMLoadFloat3(&Translations[Index]);

		const DirectX::XMMATRIX Local = DirectX::XMMatrixMultiply(
			DirectX::XMMatrixMultiply(
				DirectX::XMMatrixScalingFromVector(Scale),
				DirectX::XMMatrixRotationQuaternion(Rotation)),
			DirectX::XMMatrixTranslationFromVector(Translation));

		const int32_t ParentIndex = Nodes[Index].Parent;
		const DirectX::XMMATRIX ParentWorld = (ParentIndex >= 0 && static_cast<size_t>(ParentIndex) < Index)
			? WorldMatrices[static_cast<size_t>(ParentIndex)]
			: DirectX::XMMatrixIdentity();

		WorldMatrices[Index] = DirectX::XMMatrixMultiply(Local, ParentWorld);
		MATRIX_STORE(&OutNodeWorldMatrices[Index], WorldMatrices[Index]);
	}
}

bool ModelLoader::Load(const std::filesystem::path& Path, ModelData& OutData, std::string& OutError)
{
	OutData = ModelData{};
	OutError.clear();

	if (!std::filesystem::exists(Path))
	{
		OutError = "model file does not exist";
		return false;
	}

	const uint32_t ProcessFlags = static_cast<uint32_t>(
		aiProcess_Triangulate |
		aiProcess_GenSmoothNormals |
		aiProcess_JoinIdenticalVertices |
		aiProcess_RemoveRedundantMaterials |
		aiProcess_SortByPType);

	Assimp::Importer Importer;
	const aiScene* AiScene = Importer.ReadFile(PathToUtf8(Path), ProcessFlags);
	if (!AiScene || !AiScene->mRootNode)
	{
		const char* Error = Importer.GetErrorString();
		OutError = Error ? Error : "assimp failed to read the file";
		return false;
	}

	if (!AiScene->HasMeshes() || AiScene->mNumMeshes == 0u)
	{
		OutError = "scene has no meshes";
		return false;
	}

	std::map<std::string, int32_t> TextureCache;
	auto LoadTexture = [&](const aiString& TexturePath) -> int32_t
	{
		const std::string TextureName(TexturePath.C_Str());
		if (TextureName.empty())
		{
			return -1;
		}

		const aiTexture* EmbeddedTexture = AiScene->GetEmbeddedTexture(TexturePath.C_Str());
		std::string CacheKey = EmbeddedTexture ? std::string("memory:") + TextureName : TextureName;
		auto Cached = TextureCache.find(CacheKey);
		if (Cached != TextureCache.end())
		{
			return Cached->second;
		}

		ModelTexture Texture;
		Texture.Name = TextureName;
		bool Loaded = false;

		if (EmbeddedTexture)
		{
			if (EmbeddedTexture->mHeight == 0u)
			{
				Loaded = DecodeImage(
					reinterpret_cast<const uint8_t*>(EmbeddedTexture->pcData),
					static_cast<size_t>(EmbeddedTexture->mWidth),
					Texture,
					OutError);
			}
			else
			{
				const size_t PixelCount =
					static_cast<size_t>(EmbeddedTexture->mWidth) * static_cast<size_t>(EmbeddedTexture->mHeight);
				Texture.Width = EmbeddedTexture->mWidth;
				Texture.Height = EmbeddedTexture->mHeight;
				Texture.Pixels.resize(PixelCount * 4u);
				for (size_t Index = 0u; Index < PixelCount; ++Index)
				{
					const aiTexel& Texel = EmbeddedTexture->pcData[Index];
					Texture.Pixels[Index * 4u + 0u] = Texel.r;
					Texture.Pixels[Index * 4u + 1u] = Texel.g;
					Texture.Pixels[Index * 4u + 2u] = Texel.b;
					Texture.Pixels[Index * 4u + 3u] = Texel.a;
				}
				Loaded = true;
			}
		}
		else
		{
			std::filesystem::path TextureFilePath(TexturePath.C_Str());
			if (TextureFilePath.is_relative())
			{
				TextureFilePath = Path.parent_path() / TextureFilePath;
			}

			std::vector<uint8_t> FileBytes;
			if (ReadFile(TextureFilePath, FileBytes))
			{
				Loaded = DecodeImage(FileBytes.data(), FileBytes.size(), Texture, OutError);
			}
			else
			{
				OutError = "texture file not found: " + PathToUtf8(TextureFilePath);
			}
		}

		if (!Loaded)
		{
			LOG_WARNING(LogDefault, "ModelLoader: failed to load texture \"{}\": {}", TextureName, OutError);
			return -1;
		}

		const int32_t TextureIndex = static_cast<int32_t>(OutData.Textures.size());
		OutData.Textures.push_back(std::move(Texture));
		TextureCache.emplace(std::move(CacheKey), TextureIndex);
		return TextureIndex;
	};

	for (uint32_t MaterialIndex = 0u; MaterialIndex < AiScene->mNumMaterials; ++MaterialIndex)
	{
		const aiMaterial* AiMaterial = AiScene->mMaterials[MaterialIndex];
		ModelMaterial Material;
		Material.Name = GetMaterialName(AiMaterial);

		aiColor4D BaseColor(1.0f, 1.0f, 1.0f, 1.0f);
		if (!GetMaterialColor(AiMaterial, AI_MATKEY_BASE_COLOR, BaseColor) &&
			!GetMaterialColor(AiMaterial, AI_MATKEY_COLOR_DIFFUSE, BaseColor))
		{
			BaseColor = aiColor4D(1.0f, 1.0f, 1.0f, 1.0f);
		}

		Material.BaseColor[0] = BaseColor.r;
		Material.BaseColor[1] = BaseColor.g;
		Material.BaseColor[2] = BaseColor.b;
		Material.BaseColor[3] = BaseColor.a;

		aiString TexturePath;
		bool HasTexture = AiMaterial &&
			AiMaterial->GetTexture(aiTextureType_BASE_COLOR, 0u, &TexturePath) == AI_SUCCESS;
		if (!HasTexture && AiMaterial)
		{
			HasTexture = AiMaterial->GetTexture(aiTextureType_DIFFUSE, 0u, &TexturePath) == AI_SUCCESS;
		}

		if (HasTexture)
		{
			Material.TextureIndex = LoadTexture(TexturePath);
		}

		OutData.Materials.push_back(std::move(Material));
	}

	if (OutData.Materials.empty())
	{
		OutData.Materials.emplace_back();
	}

	struct MeshRange
	{
		uint32_t FirstIndex = 0u;
		uint32_t IndexCount = 0u;
		uint32_t MaterialIndex = 0u;
		float Min[3] = {0.0f, 0.0f, 0.0f};
		float Max[3] = {0.0f, 0.0f, 0.0f};
	};

	std::vector<MeshRange> MeshRanges(AiScene->mNumMeshes);

	for (uint32_t MeshIndex = 0u; MeshIndex < AiScene->mNumMeshes; ++MeshIndex)
	{
		const aiMesh* AiMesh = AiScene->mMeshes[MeshIndex];
		MeshRange& Range = MeshRanges[MeshIndex];
		if (!AiMesh || AiMesh->mNumVertices == 0u || !AiMesh->HasPositions())
		{
			continue;
		}

		Range.MaterialIndex = std::min<uint32_t>(
			AiMesh->mMaterialIndex,
			static_cast<uint32_t>(OutData.Materials.size()) - 1u);
		const ModelMaterial& Material = OutData.Materials[Range.MaterialIndex];

		const uint32_t BaseVertex = static_cast<uint32_t>(OutData.Vertices.size());
		OutData.Vertices.reserve(OutData.Vertices.size() + AiMesh->mNumVertices);

		Range.Min[0] = Range.Min[1] = Range.Min[2] = std::numeric_limits<float>::max();
		Range.Max[0] = Range.Max[1] = Range.Max[2] = std::numeric_limits<float>::lowest();

		for (uint32_t VertexIndex = 0u; VertexIndex < AiMesh->mNumVertices; ++VertexIndex)
		{
			ModelVertex Vertex{};
			const aiVector3D& Position = AiMesh->mVertices[VertexIndex];
			Vertex.Position[0] = Position.x;
			Vertex.Position[1] = Position.y;
			Vertex.Position[2] = Position.z;

			if (AiMesh->HasNormals())
			{
				const aiVector3D& Normal = AiMesh->mNormals[VertexIndex];
				Vertex.Normal[0] = Normal.x;
				Vertex.Normal[1] = Normal.y;
				Vertex.Normal[2] = Normal.z;
			}
			else
			{
				Vertex.Normal[1] = 1.0f;
			}

			if (AiMesh->HasTextureCoords(0u))
			{
				const aiVector3D& UV = AiMesh->mTextureCoords[0u][VertexIndex];
				Vertex.UV[0] = UV.x;
				Vertex.UV[1] = UV.y;
			}

			Vertex.Color[0] = Material.BaseColor[0];
			Vertex.Color[1] = Material.BaseColor[1];
			Vertex.Color[2] = Material.BaseColor[2];
			Vertex.Color[3] = Material.BaseColor[3];

			for (int32_t Axis = 0; Axis < 3; ++Axis)
			{
				Range.Min[Axis] = std::min(Range.Min[Axis], Vertex.Position[Axis]);
				Range.Max[Axis] = std::max(Range.Max[Axis], Vertex.Position[Axis]);
			}

			OutData.Vertices.push_back(Vertex);
		}

		Range.FirstIndex = static_cast<uint32_t>(OutData.Indices.size());
		for (uint32_t FaceIndex = 0u; FaceIndex < AiMesh->mNumFaces; ++FaceIndex)
		{
			const aiFace& Face = AiMesh->mFaces[FaceIndex];
			if (Face.mNumIndices != 3u)
			{
				continue;
			}

			const uint32_t I0 = Face.mIndices[0];
			const uint32_t I1 = Face.mIndices[1];
			const uint32_t I2 = Face.mIndices[2];
			if (I0 >= AiMesh->mNumVertices || I1 >= AiMesh->mNumVertices || I2 >= AiMesh->mNumVertices)
			{
				continue;
			}

			OutData.Indices.push_back(BaseVertex + I0);
			OutData.Indices.push_back(BaseVertex + I1);
			OutData.Indices.push_back(BaseVertex + I2);
		}

		Range.IndexCount = static_cast<uint32_t>(OutData.Indices.size()) - Range.FirstIndex;
		if (Range.IndexCount == 0u)
		{
			OutData.Vertices.resize(BaseVertex);
		}
	}

	std::unordered_map<std::string, int32_t> NodeNameToIndex;
	struct DrawLocalBounds
	{
		int32_t NodeIndex = -1;
		float Min[3] = {0.0f, 0.0f, 0.0f};
		float Max[3] = {0.0f, 0.0f, 0.0f};
	};
	std::vector<DrawLocalBounds> DrawBounds;

	std::function<void(const aiNode*, int32_t)> AddNode = [&](const aiNode* AiNode, int32_t ParentIndex)
	{
		if (!AiNode)
		{
			return;
		}

		const int32_t NodeIndex = static_cast<int32_t>(OutData.Nodes.size());
		ModelNode Node;
		Node.Parent = ParentIndex;

		aiVector3D Scale;
		aiQuaternion Rotation;
		aiVector3D Translation;
		AiNode->mTransformation.Decompose(Scale, Rotation, Translation);
		Node.Translation[0] = Translation.x;
		Node.Translation[1] = Translation.y;
		Node.Translation[2] = Translation.z;
		Node.Rotation[0] = Rotation.x;
		Node.Rotation[1] = Rotation.y;
		Node.Rotation[2] = Rotation.z;
		Node.Rotation[3] = Rotation.w;
		Node.Scale[0] = Scale.x;
		Node.Scale[1] = Scale.y;
		Node.Scale[2] = Scale.z;

		OutData.Nodes.push_back(Node);
		NodeNameToIndex.emplace(AiNode->mName.C_Str(), NodeIndex);

		for (uint32_t MeshIndex = 0u; MeshIndex < AiNode->mNumMeshes; ++MeshIndex)
		{
			const uint32_t SceneMeshIndex = AiNode->mMeshes[MeshIndex];
			if (SceneMeshIndex >= MeshRanges.size())
			{
				continue;
			}

			const MeshRange& Range = MeshRanges[SceneMeshIndex];
			if (Range.IndexCount == 0u)
			{
				continue;
			}

			ModelDraw Draw;
			Draw.FirstIndex = Range.FirstIndex;
			Draw.IndexCount = Range.IndexCount;
			Draw.MaterialIndex = Range.MaterialIndex;
			Draw.NodeIndex = NodeIndex;
			OutData.Draws.push_back(Draw);

			DrawLocalBounds Bounds;
			Bounds.NodeIndex = NodeIndex;
			for (int32_t Axis = 0; Axis < 3; ++Axis)
			{
				Bounds.Min[Axis] = Range.Min[Axis];
				Bounds.Max[Axis] = Range.Max[Axis];
			}
			DrawBounds.push_back(Bounds);
		}

		for (uint32_t ChildIndex = 0u; ChildIndex < AiNode->mNumChildren; ++ChildIndex)
		{
			AddNode(AiNode->mChildren[ChildIndex], NodeIndex);
		}
	};

	AddNode(AiScene->mRootNode, -1);

	for (uint32_t AnimationIndex = 0u; AnimationIndex < AiScene->mNumAnimations; ++AnimationIndex)
	{
		const aiAnimation* AiAnimation = AiScene->mAnimations[AnimationIndex];
		if (!AiAnimation)
		{
			continue;
		}

		ModelAnimation Animation;
		Animation.Name = AiAnimation->mName.C_Str();
		const double TicksPerSecond = AiAnimation->mTicksPerSecond > 0.0 ? AiAnimation->mTicksPerSecond : 1.0;
		auto ToSeconds = [TicksPerSecond](double Ticks)
		{
			return static_cast<float>(Ticks / TicksPerSecond);
		};

		auto AddChannel = [&](int32_t NodeIndex, EModelAnimationPath Path, const auto* Keys, uint32_t KeyCount, const auto& AppendValue)
		{
			if (KeyCount == 0u)
			{
				return;
			}

			ModelAnimationChannel Channel;
			Channel.NodeIndex = NodeIndex;
			Channel.Path = Path;
			Channel.Interpolation = Keys[0].mInterpolation == aiAnimInterpolation_Step
				? EModelAnimationInterpolation::Step
				: EModelAnimationInterpolation::Linear;
			Channel.Times.reserve(KeyCount);
			Channel.Values.reserve(KeyCount * (Path == EModelAnimationPath::Rotation ? 4u : 3u));

			for (uint32_t KeyIndex = 0u; KeyIndex < KeyCount; ++KeyIndex)
			{
				Channel.Times.push_back(ToSeconds(Keys[KeyIndex].mTime));
				AppendValue(Keys[KeyIndex], Channel.Values);
			}

			Animation.Duration = std::max(Animation.Duration, Channel.Times.back());
			Animation.Channels.push_back(std::move(Channel));
		};

		for (uint32_t ChannelIndex = 0u; ChannelIndex < AiAnimation->mNumChannels; ++ChannelIndex)
		{
			const aiNodeAnim* NodeAnim = AiAnimation->mChannels[ChannelIndex];
			if (!NodeAnim)
			{
				continue;
			}

			const auto NodeIt = NodeNameToIndex.find(NodeAnim->mNodeName.C_Str());
			if (NodeIt == NodeNameToIndex.end())
			{
				continue;
			}

			const int32_t NodeIndex = NodeIt->second;

			AddChannel(
				NodeIndex,
				EModelAnimationPath::Translation,
				NodeAnim->mPositionKeys,
				NodeAnim->mNumPositionKeys,
				[](const aiVectorKey& Key, std::vector<float>& Values)
				{
					Values.push_back(Key.mValue.x);
					Values.push_back(Key.mValue.y);
					Values.push_back(Key.mValue.z);
				});

			AddChannel(
				NodeIndex,
				EModelAnimationPath::Rotation,
				NodeAnim->mRotationKeys,
				NodeAnim->mNumRotationKeys,
				[](const aiQuatKey& Key, std::vector<float>& Values)
				{
					Values.push_back(Key.mValue.x);
					Values.push_back(Key.mValue.y);
					Values.push_back(Key.mValue.z);
					Values.push_back(Key.mValue.w);
				});

			AddChannel(
				NodeIndex,
				EModelAnimationPath::Scale,
				NodeAnim->mScalingKeys,
				NodeAnim->mNumScalingKeys,
				[](const aiVectorKey& Key, std::vector<float>& Values)
				{
					Values.push_back(Key.mValue.x);
					Values.push_back(Key.mValue.y);
					Values.push_back(Key.mValue.z);
				});
		}

		if (!Animation.Channels.empty())
		{
			OutData.Animations.push_back(std::move(Animation));
		}
	}

	if (OutData.Draws.empty() || OutData.Draws.size() != DrawBounds.size())
	{
		OutError = "scene contains no triangle primitives";
		return false;
	}

	float Min[3] = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
	float Max[3] = {std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
	std::vector<Math::Matrix> NodeWorldMatrices;

	auto AccumulatePose = [&](int32_t AnimationIndex, float TimeSeconds)
	{
		EvaluatePose(OutData.Nodes, OutData.Animations, AnimationIndex, TimeSeconds, NodeWorldMatrices);
		for (size_t DrawIndex = 0u; DrawIndex < OutData.Draws.size(); ++DrawIndex)
		{
			const ModelDraw& Draw = OutData.Draws[DrawIndex];
			const DrawLocalBounds& Bounds = DrawBounds[DrawIndex];
			if (Draw.NodeIndex < 0 || static_cast<size_t>(Draw.NodeIndex) >= NodeWorldMatrices.size())
			{
				continue;
			}

			const Math::Matrix& World = NodeWorldMatrices[static_cast<size_t>(Draw.NodeIndex)];
			for (int32_t Corner = 0; Corner < 8; ++Corner)
			{
				const float Local[3]
				{
					(Corner & 1) ? Bounds.Max[0] : Bounds.Min[0],
					(Corner & 2) ? Bounds.Max[1] : Bounds.Min[1],
					(Corner & 4) ? Bounds.Max[2] : Bounds.Min[2]
				};
				float Transformed[3];
				TransformPoint(World, Local, Transformed);
				for (int32_t Axis = 0; Axis < 3; ++Axis)
				{
					Min[Axis] = std::min(Min[Axis], Transformed[Axis]);
					Max[Axis] = std::max(Max[Axis], Transformed[Axis]);
				}
			}
		}
	};

	AccumulatePose(-1, 0.0f);
	for (int32_t AnimationIndex = 0; AnimationIndex < static_cast<int32_t>(OutData.Animations.size()); ++AnimationIndex)
	{
		const float Duration = OutData.Animations[static_cast<size_t>(AnimationIndex)].Duration;
		if (Duration > 0.0f)
		{
			constexpr int32_t SampleCount = 24;
			for (int32_t SampleIndex = 0; SampleIndex <= SampleCount; ++SampleIndex)
			{
				AccumulatePose(AnimationIndex, Duration * static_cast<float>(SampleIndex) / static_cast<float>(SampleCount));
			}
		}
		else
		{
			AccumulatePose(AnimationIndex, 0.0f);
		}
	}

	const float CenterX = (Min[0] + Max[0]) * 0.5f;
	const float CenterZ = (Min[2] + Max[2]) * 0.5f;
	const float GroundY = Min[1];
	OutData.PreviewOffset[0] = -CenterX;
	OutData.PreviewOffset[1] = -GroundY;
	OutData.PreviewOffset[2] = -CenterZ;

	OutData.Min[0] = Min[0] - CenterX;
	OutData.Max[0] = Max[0] - CenterX;
	OutData.Min[1] = Min[1] - GroundY;
	OutData.Max[1] = Max[1] - GroundY;
	OutData.Min[2] = Min[2] - CenterZ;
	OutData.Max[2] = Max[2] - CenterZ;

	LOG_INFO(LogDefault,
		"ModelLoader: loaded \"{}\" ({} vertices, {} indices, {} draws, {} materials, {} textures, {} nodes, {} animations, bounds [{:.3f},{:.3f},{:.3f}]..[{:.3f},{:.3f},{:.3f}])",
		PathToUtf8(Path),
		OutData.Vertices.size(),
		OutData.Indices.size(),
		OutData.Draws.size(),
		OutData.Materials.size(),
		OutData.Textures.size(),
		OutData.Nodes.size(),
		OutData.Animations.size(),
		OutData.Min[0], OutData.Min[1], OutData.Min[2],
		OutData.Max[0], OutData.Max[1], OutData.Max[2]);

	return true;
}
