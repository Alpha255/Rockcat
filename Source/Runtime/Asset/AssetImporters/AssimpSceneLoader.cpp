#include "Asset/AssetImporters/AssimpSceneLoader.h"
#include "Scene/Scene.h"
#include "Asset/AssetDatabase.h"
#include "Core/SpdLogging.h"
#include "Misc/Paths.h"
#include "Profile/CpuTimer.h"

#include "Asset/Mesh.h"
#include "Scene/Components/TransformComponent.h"
#include "Scene/Components/StaticMeshComponent.h"
#include "Rendering/Material.h"
#include "Asset/TextureAsset.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <limits>
#include <map>
#include <stack>
#include <string>
#include <unordered_map>
#include <vector>

#pragma warning(push)
#pragma warning(disable:4819)
#include <assimp/version.h>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/GltfMaterial.h>
#include <assimp/postprocess.h>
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

}

MaterialProperty::ETextureType GetTextureType(aiTextureType Type)
{
	switch (Type)
	{
	case aiTextureType_DIFFUSE:
		return MaterialProperty::ETextureType::Diffuse;
	case aiTextureType_SPECULAR:
		return MaterialProperty::ETextureType::Specular;
	case aiTextureType_AMBIENT:
		return MaterialProperty::ETextureType::Ambient;
	case aiTextureType_EMISSIVE:
		return MaterialProperty::ETextureType::Emissive;
	case aiTextureType_HEIGHT:
		return MaterialProperty::ETextureType::Height;
	case aiTextureType_NORMALS:
		return MaterialProperty::ETextureType::Normal;
	case aiTextureType_SHININESS:
		return MaterialProperty::ETextureType::Shininess;
	case aiTextureType_OPACITY:
		return MaterialProperty::ETextureType::Opacity;
	case aiTextureType_DISPLACEMENT:
		return MaterialProperty::ETextureType::Displacement;
	case aiTextureType_LIGHTMAP:
		return MaterialProperty::ETextureType::Lightmap;
	case aiTextureType_REFLECTION:
		return MaterialProperty::ETextureType::Reflection;
	case aiTextureType_BASE_COLOR:
		return MaterialProperty::ETextureType::BaseColor;
	case aiTextureType_EMISSION_COLOR:
		return MaterialProperty::ETextureType::EmissionColor;
	case aiTextureType_METALNESS:
		return MaterialProperty::ETextureType::Metalness;
	case aiTextureType_DIFFUSE_ROUGHNESS:
		return MaterialProperty::ETextureType::DiffuseRoughness;
	case aiTextureType_AMBIENT_OCCLUSION:
		return MaterialProperty::ETextureType::AmbientOcclusion;
	default:
		return MaterialProperty::ETextureType::Num;
	}
}

AssimpSceneLoader::AssimpSceneLoader()
	: AssetLoader({
		".3ds",
		".blend",
		".dae",
		".fbx",
		".gltf",
		".glb",
		".obj",
		".ply",
		".stl",
		".x"
	})
{
	LOG_INFO(LogAsset, "Create assimp scene loader, use assimp @{}.{}.{}", aiGetVersionMajor(), aiGetVersionMinor(), aiGetVersionPatch());
}

std::shared_ptr<Asset> AssimpSceneLoader::CreateAsset(const std::filesystem::path& AssetPath)
{
	return std::make_shared<AssimpScene>(AssetPath);
}

bool AssimpSceneLoader::Load(Asset& Target)
{
#if _DEBUG
	CpuTimer Timer;
#endif

	auto& Model = Cast<AssimpScene>(Target);

	const uint32_t ProcessFlags = static_cast<uint32_t>(
		aiProcessPreset_TargetRealtime_MaxQuality |
		/// glTF stores UVs with a top-left origin while Assimp's importer flips V once. Flip V again so
		/// UVs match the top-left origin of the decoded textures. The scene viewport camera is
		/// right-handed, so the geometry itself must not be converted to a left-handed coordinate system.
		aiProcess_FlipUVs |
		aiProcess_GenBoundingBoxes |
		aiProcess_TransformUVCoords |
		aiProcess_RemoveComponent);

	/// MaxQuality includes triangulation, smooth normals, vertex merging, material cleanup and
	/// primitive sorting, which the SceneView renderer expects from the imported scene.
	Assimp::Importer AssimpImporter;

	int32_t RemoveFlags = aiComponent::aiComponent_CAMERAS | aiComponent::aiComponent_LIGHTS;
	AssimpImporter.SetPropertyInteger(AI_CONFIG_PP_RVC_FLAGS, RemoveFlags);

	if (auto AiScene = AssimpImporter.ReadFile(PathToUtf8(Model.GetPath()), ProcessFlags))
	{
		if (AiScene->HasMeshes() && AiScene->mRootNode)
		{
			if (ProcessNode(AiScene, AiScene->mRootNode, EntityID(), Model))
			{
				ProcessAnimations(AiScene, Model);

#if _DEBUG
				LOG_DEBUG(LogAsset, "Load assimp scene \"{}\" takes {:.2f} ms", Model.GetName(), Timer.GetElapsedMilliseconds());
#endif
				return true;
			}

			return false;
		}
		else
		{
			LOG_WARNING(LogAsset, "Assimp scene: \"{}\" has no meshes");
			return true;
		}
	}

	LOG_ERROR(LogAsset, "Failed to load assimp scene: {}: \"{}\"", Model.GetName(), AssimpImporter.GetErrorString());
	return false;
}

void AssimpSceneLoader::ProcessTransform(const aiNode* AiNode, TransformComponent& TransformComp)
{
	aiVector3D Translation;
	aiVector3D Scalling;
	aiQuaternion Rotation;
	AiNode->mTransformation.Decompose(Scalling, Rotation, Translation);

	TransformComp.SetTranslation(Translation.x, Translation.y, Translation.z)
		.SetScale(Scalling.x, Scalling.y, Scalling.z)
		.SetRotation(Rotation.x, Rotation.y, Rotation.z, Rotation.w);
}

bool AssimpSceneLoader::ProcessNode(const aiScene* AiScene, const aiNode* AiNode, EntityID Parent, AssimpScene& Model)
{
	if (!AiNode)
	{
		return false;
	}

	static auto SetNodeName = [](Entity& Node) {
		if (Node.GetName().Get().empty())
		{
			Node.SetName(string::format("node{}", Node.GetID().GetIndex()));
		}
	};

	auto& ParentNode = Model.AddEntity(Parent, AiNode->mName.C_Str());
	const EntityID ParentNodeID = ParentNode.GetID();

	if (AiNode == AiScene->mRootNode)
	{
		Model.SetRoot(ParentNodeID);
	}

	auto NodeTransform = ParentNode.AddComponent<TransformComponent>();
	ProcessTransform(AiNode, *NodeTransform);

	for (uint32_t Index = 0u; Index < AiNode->mNumMeshes; ++Index)
	{
		const auto MeshIndex = AiNode->mMeshes[Index];
		const auto AiMesh = AiScene->mMeshes[MeshIndex];

		if (AiMesh->HasBones())
		{
			LOG_ERROR(LogAsset, "Not supported skeletal mesh yet!");
			continue;
		}

		auto& ChildNode = Model.AddChild(ParentNodeID, AiMesh->mName.C_Str());
		SetNodeName(ChildNode);

		ChildNode.AddComponent<TransformComponent>();
		auto StaticMeshComp = ChildNode.AddComponent<StaticMeshComponent>();

		ProcessMesh(AiScene, MeshIndex, *StaticMeshComp);
		ProcessMaterial(AiScene, Model, AiMesh->mMaterialIndex, *StaticMeshComp);
	}

	if (AiNode->mNumChildren == 0u)
	{
		return true;
	}

	for (uint32_t NodeIndex = 0u; NodeIndex < AiNode->mNumChildren; ++NodeIndex)
	{
		if (!ProcessNode(AiScene, AiNode->mChildren[NodeIndex], ParentNodeID, Model))
		{
			return false;
		}
	}

	return true;
}

void AssimpSceneLoader::ProcessAnimations(const aiScene* AiScene, AssimpScene& Model)
{
	if (!AiScene->HasAnimations())
	{
		return;
	}

	std::unordered_map<std::string, EntityID> NodeEntities;
	for (Entity& Entity : Model.GetAllEntities())
	{
		/// Node entities carry the node transform, while mesh entities are the renderable children
		/// created for each mesh of a node.
		if (Entity.GetComponent<TransformComponent>() && !Entity.GetComponent<StaticMeshComponent>())
		{
			NodeEntities.emplace(std::string(Entity.GetName().Get()), Entity.GetID());
		}
	}

	for (uint32_t AnimationIndex = 0u; AnimationIndex < AiScene->mNumAnimations; ++AnimationIndex)
	{
		const aiAnimation* AiAnimation = AiScene->mAnimations[AnimationIndex];
		if (!AiAnimation)
		{
			continue;
		}

		SceneAnimationClip Clip;
		Clip.Name = AiAnimation->mName.C_Str();
		const double TicksPerSecond = AiAnimation->mTicksPerSecond > 0.0 ? AiAnimation->mTicksPerSecond : 1.0;
		auto ToSeconds = [TicksPerSecond](double Ticks)
		{
			return static_cast<float>(Ticks / TicksPerSecond);
		};

		auto AddChannel = [&](EntityID Target, ESceneAnimationPath Path, const auto* Keys, uint32_t KeyCount, const auto& AppendValue)
		{
			if (KeyCount == 0u)
			{
				return;
			}

			SceneAnimationChannel Channel;
			Channel.Target = Target;
			Channel.Path = Path;
			Channel.Interpolation = Keys[0].mInterpolation == aiAnimInterpolation_Step
				? ESceneAnimationInterpolation::Step
				: ESceneAnimationInterpolation::Linear;
			Channel.Times.reserve(KeyCount);
			Channel.Values.reserve(KeyCount * (Path == ESceneAnimationPath::Rotation ? 4u : 3u));

			for (uint32_t KeyIndex = 0u; KeyIndex < KeyCount; ++KeyIndex)
			{
				Channel.Times.push_back(ToSeconds(Keys[KeyIndex].mTime));
				AppendValue(Keys[KeyIndex], Channel.Values);
			}

			Clip.Duration = std::max(Clip.Duration, Channel.Times.back());
			Clip.Channels.push_back(std::move(Channel));
		};

		for (uint32_t ChannelIndex = 0u; ChannelIndex < AiAnimation->mNumChannels; ++ChannelIndex)
		{
			const aiNodeAnim* NodeAnim = AiAnimation->mChannels[ChannelIndex];
			if (!NodeAnim)
			{
				continue;
			}

			const auto NodeIt = NodeEntities.find(NodeAnim->mNodeName.C_Str());
			if (NodeIt == NodeEntities.end())
			{
				continue;
			}

			const EntityID Target = NodeIt->second;

			AddChannel(
				Target,
				ESceneAnimationPath::Translation,
				NodeAnim->mPositionKeys,
				NodeAnim->mNumPositionKeys,
				[](const aiVectorKey& Key, std::vector<float>& Values)
				{
					Values.push_back(Key.mValue.x);
					Values.push_back(Key.mValue.y);
					Values.push_back(Key.mValue.z);
				});

			AddChannel(
				Target,
				ESceneAnimationPath::Rotation,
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
				Target,
				ESceneAnimationPath::Scale,
				NodeAnim->mScalingKeys,
				NodeAnim->mNumScalingKeys,
				[](const aiVectorKey& Key, std::vector<float>& Values)
				{
					Values.push_back(Key.mValue.x);
					Values.push_back(Key.mValue.y);
					Values.push_back(Key.mValue.z);
				});
		}

		if (!Clip.Channels.empty())
		{
			Model.Animations.push_back(std::move(Clip));
		}
	}
}

void AssimpSceneLoader::ProcessMaterial(const aiScene* AiScene, const AssimpScene& Model, uint32_t MaterialIndex, StaticMeshComponent& StaticMeshComp)
{
	if (!AiScene->HasMaterials())
	{
		return;
	}

	if (auto AiMaterial = AiScene->mMaterials[MaterialIndex])
	{
		aiString Name;
		AiMaterial->Get(AI_MATKEY_NAME, Name);

		auto Path = (Paths::MaterialPath() / std::string(Model.GetStem()) / Name.C_Str()).replace_extension(".json");
		const bool FileExists = std::filesystem::exists(Path);
		auto Property = MaterialProperty::Load(Path);
		StaticMeshComp.SetMaterialProperty(Property);

		if (FileExists)
		{
			ProcessTextures(AiMaterial, *Property, Model.GetPath().parent_path());
			return;
		}

		aiString AlphaMode;
		if (AiMaterial->Get(AI_MATKEY_GLTF_ALPHAMODE, AlphaMode) == AI_SUCCESS)
		{
			if (AlphaMode == aiString("OPAQUE"))
			{
				Property->BlendMode = EBlendMode::Opaque;
			}
			else if (AlphaMode == aiString("MASK"))
			{
				Property->BlendMode = EBlendMode::Masked;
			}
			else if (AlphaMode == aiString("BLEND"))
			{
				Property->BlendMode = EBlendMode::Translucent;
			}
		}

		aiShadingMode ShadingMode = aiShadingMode_Unlit;
		AiMaterial->Get(AI_MATKEY_SHADING_MODEL, ShadingMode);

		Property->Name.assign(Name.C_Str());

#define GET_COLOR_FACTOR(Key, Target) { aiColor4D Factor(1.0f, 1.0f, 1.0f, 1.0f); AiMaterial->Get(Key, Factor); Target = Math::Color(Factor.r, Factor.g, Factor.b, Factor.a); }
#define GET_FACTOR(Key, Target) { ai_real Factor = 1.0f; AiMaterial->Get(Key, Factor); Target = Factor; }

		GET_COLOR_FACTOR(AI_MATKEY_BASE_COLOR, Property->Factors.BaseColor);
		GET_COLOR_FACTOR(AI_MATKEY_COLOR_DIFFUSE, Property->Factors.DiffuseColor);
		GET_COLOR_FACTOR(AI_MATKEY_COLOR_SPECULAR, Property->Factors.SpecularColor);
		GET_COLOR_FACTOR(AI_MATKEY_COLOR_EMISSIVE, Property->Factors.EmissiveColor);
		GET_COLOR_FACTOR(AI_MATKEY_COLOR_TRANSPARENT, Property->Factors.TransparentColor);
		GET_COLOR_FACTOR(AI_MATKEY_COLOR_REFLECTIVE, Property->Factors.ReflectiveColor);

		GET_FACTOR(AI_MATKEY_METALLIC_FACTOR, Property->Factors.Metalness);
		GET_FACTOR(AI_MATKEY_ROUGHNESS_FACTOR, Property->Factors.Roughness);
		GET_FACTOR(AI_MATKEY_GLOSSINESS_FACTOR, Property->Factors.Glossiness);
		GET_FACTOR(AI_MATKEY_SPECULAR_FACTOR, Property->Factors.Specular);
		GET_FACTOR(AI_MATKEY_OPACITY, Property->Factors.Opacity);
		GET_FACTOR(AI_MATKEY_SHININESS, Property->Factors.Shininess);

		ai_real AlphaCutoff = 0.0f;
		if (AiMaterial->Get(AI_MATKEY_GLTF_ALPHACUTOFF, AlphaCutoff) == AI_SUCCESS)
		{
			Property->AlphaCutoff = static_cast<float>(AlphaCutoff);
		}
		int32_t TwoSided = 0;
		if (AiMaterial->Get(AI_MATKEY_TWOSIDED, TwoSided) == AI_SUCCESS)
		{
			Property->DoubleSided = TwoSided != 0;
		}
#undef GET_COLOR_FACTOR
#undef GET_FACTOR

		switch (ShadingMode)
		{
		case aiShadingMode_Flat:
		case aiShadingMode_Gouraud:
		case aiShadingMode_Phong:
		case aiShadingMode_Blinn:
			Property->ShadingMode = EShadingMode::BlinnPhong;
			break;
		case aiShadingMode_Toon:
			Property->ShadingMode = EShadingMode::Toon;
			break;
		case aiShadingMode_OrenNayar:
		case aiShadingMode_Minnaert:
		case aiShadingMode_CookTorrance:
		case aiShadingMode_Fresnel:
		case aiShadingMode_PBR_BRDF:
			Property->ShadingMode = EShadingMode::StandardPBR;
			break;
		case aiShadingMode_NoShading:
			Property->ShadingMode = EShadingMode::Unlit;
			break;
		}

		ProcessTextures(AiMaterial, *Property, Model.GetPath().parent_path());

		Property->Save(true, Path);
	}
}

void AssimpSceneLoader::ProcessMesh(const aiScene* AiScene, uint32_t MeshIndex, StaticMeshComponent& StaticMeshComp)
{
	const auto AiMesh = AiScene->mMeshes[MeshIndex];

	if (!AiMesh)
	{
		LOG_ERROR(LogAsset, "Detected invalid mesh!");
		return;
	}
	if (!AiMesh->HasPositions())
	{
		LOG_ERROR(LogAsset, "The mesh \"{}\" has no vertices data!", AiMesh->mName.C_Str());
		return;
	}
	if (!AiMesh->HasNormals())
	{
		LOG_WARNING(LogAsset, "The mesh \"{}\" has no normals!", AiMesh->mName.C_Str());
		return;
	}
	if (!AiMesh->HasFaces())
	{
		LOG_ERROR(LogAsset, "The mesh \"{}\" has no indices data!", AiMesh->mName.C_Str());
		return;
	}
	if (AiMesh->mPrimitiveTypes != aiPrimitiveType_TRIANGLE)
	{
		LOG_ERROR(LogAsset, "The mesh \"{}\" has unsupported primitive type!", AiMesh->mName.C_Str());
		return;
	}

	auto Center = (AiMesh->mAABB.mMax + AiMesh->mAABB.mMin) * 0.5f;
	auto Extents = (AiMesh->mAABB.mMax - AiMesh->mAABB.mMin) * 0.5f;
	auto Radius = std::max<ai_real>(std::max<ai_real>(Extents.x, Extents.y), Extents.z);

	BoxSphereBounds Bounds(Math::Vector3(Center.x, Center.y, Center.z), Math::Vector3(Extents.x, Extents.y, Extents.z), Radius);
	StaticMeshComp.SetBounds(Bounds);

	auto Name = AiMesh->mName.Empty() ? string::format("mesh{}", MeshIndex) : string(AiMesh->mName.C_Str());
	StaticMeshComp.SetName(std::move(Name));

	MeshData Data(
		AiMesh->mNumVertices,
		AiMesh->mNumFaces * 3u,
		AiMesh->mNumFaces,
		AiMesh->HasNormals(),
		AiMesh->HasTangentsAndBitangents(),
		AiMesh->HasTextureCoords(0u),
		AiMesh->HasTextureCoords(1u),
		AiMesh->HasVertexColors(0u),
		ERHIPrimitiveTopology::TriangleList);

	for (uint32_t FaceIndex = 0u; FaceIndex < AiMesh->mNumFaces; ++FaceIndex)
	{
		const auto& Face = AiMesh->mFaces[FaceIndex];
		assert(Face.mNumIndices == 3u);
		Data.SetFace(FaceIndex, Face.mIndices[0], Face.mIndices[1], Face.mIndices[2]);
	}

	for (uint32_t VertexIndex = 0u; VertexIndex < AiMesh->mNumVertices; ++VertexIndex)
	{
		const auto& Position = AiMesh->mVertices[VertexIndex];
		Data.SetPosition(VertexIndex, Math::Vector3(Position.x, Position.y, Position.z));

		if (AiMesh->HasNormals())
		{
			const auto& Normal = AiMesh->mNormals[VertexIndex];
			Data.SetNormal(VertexIndex, Math::Vector3(Normal.x, Normal.y, Normal.z));
		}
		if (AiMesh->HasTangentsAndBitangents())
		{
			const auto& Tangent = AiMesh->mTangents[VertexIndex];
			Data.SetTangent(VertexIndex, Math::Vector3(Tangent.x, Tangent.y, Tangent.z));

			const auto& Bitangent = AiMesh->mBitangents[VertexIndex];
			Data.SetBitangent(VertexIndex, Math::Vector3(Bitangent.x, Bitangent.y, Bitangent.z));
		}

		if (AiMesh->HasTextureCoords(0u))
		{
			const auto& UV = AiMesh->mTextureCoords[0u][VertexIndex];
			Data.SetUV0(VertexIndex, Math::Vector3(UV.x, UV.y, UV.z));
		}
		if (AiMesh->HasTextureCoords(1))
		{
			const auto& UV = AiMesh->mTextureCoords[1u][VertexIndex];
			Data.SetUV1(VertexIndex, Math::Vector3(UV.x, UV.y, UV.z));
		}

		if (AiMesh->HasVertexColors(0u))
		{
			const auto& Color = AiMesh->mColors[0u][VertexIndex];
			Data.SetColor(VertexIndex, Math::Color(Color.r, Color.g, Color.b, Color.a));
		}
	}

	if (AiMesh->HasBones())
	{
		assert(false);
	}
	else
	{
		auto Mesh = std::make_shared<StaticMesh>(Data);
		StaticMeshComp.SetMesh(Mesh);
	}
}

void AssimpSceneLoader::ProcessTextures(const aiMaterial* AiMaterial, MaterialProperty& Material, const std::filesystem::path& RootPath)
{
	std::unordered_map<std::filesystem::path, std::shared_ptr<TextureAsset>> Textures;

	for (uint32_t Index = aiTextureType_DIFFUSE; Index < aiTextureType_TRANSMISSION; ++Index)
	{
		auto AiType = static_cast<aiTextureType>(Index);
		if (AiMaterial->GetTextureCount(AiType) == 0u || AiType == aiTextureType_UNKNOWN)
		{
			continue;
		}

		aiString URL;
		if (AI_SUCCESS != AiMaterial->GetTexture(AiType, 0u, &URL))  /// TODO: How to do if the material has more than one textures for some texture type ???
		{
			continue;
		}

		std::filesystem::path Path = RootPath / URL.C_Str();
		if (!std::filesystem::exists(Path))
		{
			continue;
		}
		
		auto Type = GetTextureType(AiType);
		if (Type != MaterialProperty::ETextureType::Num)
		{
			auto It = Textures.find(Path);
			if (It == Textures.end())
			{
				auto Texture = std::make_shared<TextureAsset>(Path);
				AssetLoadRequest Request{ PathToUtf8(Path) };
				Request.Async = true;
				AssetDatabase::Get().RequestLoad(Request);
				if (auto LoadedTexture = std::dynamic_pointer_cast<TextureAsset>(Request.Target))
				{
					Texture = std::move(LoadedTexture);
				}

				Material.Textures[Type] = Texture;
				Textures.emplace(Path, std::move(Texture)).first;
			}
			else
			{
				Material.Textures[Type] = It->second;
			}
		}
	}
}
