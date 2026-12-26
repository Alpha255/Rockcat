#pragma once

#include "Rendering/RHI/RHISceneViewport.h"
#include "Rendering/RHI/RHIBuffer.h"
#include "Rendering/RHI/RHITexture.h"
#include "RHI/Vulkan/VulkanLoader.h"
#include "Asset/ModelPreviewData.h"
#include "Asset/Asset.h"

#include "Core/Math/Matrix.h"

#include <array>
#include <chrono>
#include <filesystem>
#include <memory>
#include <vector>

class VulkanDevice;
class TextureAsset;
struct AssimpScene;

/// Offscreen Vulkan scene preview for the editor's Scene panel. It renders the selected model and a
/// procedural ground grid into an RHI texture which the ImGui renderer samples through an external
/// texture binding.
class VulkanSceneViewport final : public RHISceneViewport
{
public:
	explicit VulkanSceneViewport(VulkanDevice& Device);
	~VulkanSceneViewport() override;

	void SetViewportSize(uint32_t Width, uint32_t Height) override;
	void RequestModel(const std::filesystem::path& Path) override;
	void Render(RHICommandBuffer* CommandBuffer) override;

	void Orbit(float DeltaX, float DeltaY) override;
	void Zoom(float Delta) override;
	void GetViewOrientation(float& OutYaw, float& OutPitch) const override;

	bool HasRenderTarget() const override;
	uint64_t GetImGuiTextureId() const override { return ImGuiTextureId; }
	const RHITexture* GetColorTexture() const override;

private:
	struct PushConstants
	{
		float Col0[4];
		float Col1[4];
		float Col2[4];
		float Col3[4];
		float Model0[4];
		float Model1[4];
		float Model2[4];
		float Model3[4];
	};

	struct RenderTarget
	{
		RHITexturePtr ColorTexture;
		RHITexturePtr DepthTexture;
		vk::ImageView ColorView;
		vk::ImageView DepthView;
		vk::Framebuffer FrameBuffer;
		uint32_t Width = 0u;
		uint32_t Height = 0u;
	};

	struct MaterialTextureState
	{
		std::array<std::shared_ptr<TextureAsset>, ModelMaterialTextureSlotCount> Assets{};
		std::array<bool, ModelMaterialTextureSlotCount> Uploaded{};
		std::array<bool, ModelMaterialTextureSlotCount> Failed{};
	};

	bool CreateShaderModules();
	bool CreateShaderModule(const std::filesystem::path& Path, vk::ShaderModule& OutModule);
	bool CreateRenderPass();
	bool CreateDescriptorSetLayout();
	bool CreatePipelineLayout();
	bool CreatePipelines();
	bool CreatePipeline(vk::Pipeline& OutPipeline, vk::ShaderModule VertexShader, vk::ShaderModule FragmentShader, bool IsGrid, bool IsSky);
	bool CreateDefaultResources();
	bool CreateDefaultMaterialDescriptor();
	bool CreateMaterialConstantBuffer(const ModelMaterialConstants& Constants, RHIBufferPtr& OutBuffer);
	void WriteMaterialDescriptor(
		vk::DescriptorSet Set,
		const std::array<vk::ImageView, ModelMaterialTextureSlotCount>& Views,
		vk::Buffer ConstantsBuffer) const;
	bool CreateGridVertexBuffer();
	bool LoadScene(AssimpScene& Scene);
	void DestroyModel();
	void UpdateMaterialTextures();
	bool UploadTexture(const TextureAsset& Asset, RHITexturePtr& OutTexture, vk::ImageView& OutView);
	bool CreateModelDescriptorPool(uint32_t MaterialCount);
	bool CreateRenderTarget(uint32_t Width, uint32_t Height);
	void RetireCurrentTarget();
	void DestroyRenderTarget(RenderTarget& Target);
	vk::ImageView CreateTextureView(const RHITexture& Texture, vk::Format Format, vk::ImageAspectFlags Aspect) const;
	void RecordScene(vk::CommandBuffer Command, uint32_t Width, uint32_t Height);
	void UpdateCameraFromBounds(const float Min[3], const float Max[3]);

	static constexpr uint64_t ImGuiTextureId = 0x5343454E45ull;

	VulkanDevice& Device;
	bool Initialized = false;

	vk::Format ColorFormat = vk::Format::eR8G8B8A8Unorm;
	vk::Format DepthFormat = vk::Format::eD32Sfloat;

	vk::ShaderModule ModelVertexShader;
	vk::ShaderModule ModelFragmentShader;
	vk::ShaderModule GridVertexShader;
	vk::ShaderModule GridFragmentShader;
	vk::ShaderModule SkyVertexShader;
	vk::ShaderModule SkyFragmentShader;

	vk::DescriptorSetLayout MaterialSetLayout;
	vk::PipelineLayout PipelineLayout;
	vk::RenderPass RenderPassHandle;
	vk::Pipeline ModelPipeline;
	vk::Pipeline GridPipeline;
	vk::Pipeline SkyPipeline;

	RHISamplerPtr Sampler;
	RHITexturePtr DefaultTexture;
	vk::ImageView DefaultTextureView;
	RHIBufferPtr DefaultMaterialBuffer;

	vk::DescriptorPool DefaultMaterialPool;
	vk::DescriptorSet DefaultMaterialSet;
	vk::DescriptorPool ModelMaterialPool;
	std::vector<vk::DescriptorSet> MaterialSets;
	std::vector<ModelMaterial> Materials;
	std::vector<RHIBufferPtr> MaterialConstantBuffers;
	std::vector<ModelDraw> Draws;
	std::vector<ModelNode> Nodes;
	std::vector<ModelAnimation> Animations;
	std::vector<MaterialTextureState> MaterialTextureStates;
	std::vector<std::array<vk::ImageView, ModelMaterialTextureSlotCount>> MaterialTextureViews;
	std::vector<Math::Matrix> NodeWorldMatrices;
	std::vector<RHITexturePtr> ModelTextures;
	std::vector<vk::ImageView> ModelTextureViews;
	RHIBufferPtr VertexBuffer;
	RHIBufferPtr IndexBuffer;
	RHIBufferPtr GridVertexBuffer;

	RHITexturePtr ColorTexture;
	RHITexturePtr DepthTexture;
	vk::ImageView ColorView;
	vk::ImageView DepthView;
	vk::Framebuffer FrameBuffer;
	uint32_t TargetWidth = 0u;
	uint32_t TargetHeight = 0u;
	uint32_t RequestedWidth = 0u;
	uint32_t RequestedHeight = 0u;
	std::vector<RenderTarget> RetiredTargets;

	std::filesystem::path PendingModelPath;
	bool HasPendingModel = false;
	AssetLoadRequest ModelLoadRequest;
	std::filesystem::path ModelLoadPath;
	bool ModelLoadStarted = false;
	bool HasModel = false;

	float PreviewOffset[3] = {0.0f, 0.0f, 0.0f};
	float AnimationTime = 0.0f;
	float AnimationDuration = 0.0f;
	std::chrono::steady_clock::time_point LastAnimationTime;

	float Yaw = 45.0f;
	float Pitch = 25.0f;
	float Distance = 1.0f;
	float Radius = 1.0f;
	float TargetX = 0.0f;
	float TargetY = 0.0f;
	float TargetZ = 0.0f;
	float NearPlane = 0.01f;
	float FarPlane = 100.0f;
	float GridSpacing = 0.1f;
	float GridFade = 10.0f;
	float GridExtent = 20.0f;
};
