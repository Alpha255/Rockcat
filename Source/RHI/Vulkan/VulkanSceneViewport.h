#pragma once

#include "Rendering/RHI/RHISceneViewport.h"
#include "Rendering/RHI/RHIBuffer.h"
#include "Rendering/RHI/RHITexture.h"
#include "RHI/Vulkan/VulkanLoader.h"
#include "Asset/ModelLoader.h"
#include "Asset/Asset.h"

#include "Core/Math/Matrix.h"

#include <chrono>
#include <filesystem>
#include <memory>
#include <vector>

class VulkanDevice;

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

	bool CreateShaderModules();
	bool CreateShaderModule(const std::filesystem::path& Path, vk::ShaderModule& OutModule);
	bool CreateRenderPass();
	bool CreateDescriptorSetLayout();
	bool CreatePipelineLayout();
	bool CreatePipelines();
	bool CreatePipeline(vk::Pipeline& OutPipeline, vk::ShaderModule VertexShader, vk::ShaderModule FragmentShader, bool IsGrid);
	bool CreateDefaultResources();
	bool CreateDefaultMaterialDescriptor();
	void WriteMaterialDescriptor(vk::DescriptorSet Set, vk::ImageView View) const;
	bool CreateGridVertexBuffer();
	bool LoadModel(const std::filesystem::path& Path);
	bool LoadModelData(const ModelData& Data);
	void DestroyModel();
	bool CreateModelDescriptorPool(uint32_t MaterialCount);
	bool CreateRenderTarget(uint32_t Width, uint32_t Height);
	void RetireCurrentTarget();
	void DestroyRenderTarget(RenderTarget& Target);
	vk::ImageView CreateTextureView(const RHITexture& Texture, vk::Format Format, vk::ImageAspectFlags Aspect) const;
	void RecordScene(vk::CommandBuffer Command, uint32_t Width, uint32_t Height);
	void UpdateCameraFromBounds(const ModelData& Data);

	static constexpr uint64_t ImGuiTextureId = 0x5343454E45ull;

	VulkanDevice& m_Device;
	bool m_Initialized = false;

	vk::Format m_ColorFormat = vk::Format::eR8G8B8A8Unorm;
	vk::Format m_DepthFormat = vk::Format::eD32Sfloat;

	vk::ShaderModule m_ModelVertexShader;
	vk::ShaderModule m_ModelFragmentShader;
	vk::ShaderModule m_GridVertexShader;
	vk::ShaderModule m_GridFragmentShader;

	vk::DescriptorSetLayout m_MaterialSetLayout;
	vk::PipelineLayout m_PipelineLayout;
	vk::RenderPass m_RenderPass;
	vk::Pipeline m_ModelPipeline;
	vk::Pipeline m_GridPipeline;

	RHISamplerPtr m_Sampler;
	RHITexturePtr m_WhiteTexture;
	vk::ImageView m_WhiteTextureView;

	vk::DescriptorPool m_DefaultMaterialPool;
	vk::DescriptorSet m_DefaultMaterialSet;
	vk::DescriptorPool m_ModelMaterialPool;
	std::vector<vk::DescriptorSet> m_MaterialSets;
	std::vector<ModelMaterial> m_Materials;
	std::vector<ModelDraw> m_Draws;
	std::vector<ModelNode> m_Nodes;
	std::vector<ModelAnimation> m_Animations;
	std::vector<Math::Matrix> m_NodeWorldMatrices;
	std::vector<RHITexturePtr> m_ModelTextures;
	std::vector<vk::ImageView> m_ModelTextureViews;
	RHIBufferPtr m_VertexBuffer;
	RHIBufferPtr m_IndexBuffer;
	RHIBufferPtr m_GridVertexBuffer;

	RHITexturePtr m_ColorTexture;
	RHITexturePtr m_DepthTexture;
	vk::ImageView m_ColorView;
	vk::ImageView m_DepthView;
	vk::Framebuffer m_FrameBuffer;
	uint32_t m_TargetWidth = 0u;
	uint32_t m_TargetHeight = 0u;
	uint32_t m_RequestedWidth = 0u;
	uint32_t m_RequestedHeight = 0u;
	std::vector<RenderTarget> m_RetiredTargets;

	std::filesystem::path m_PendingModelPath;
	bool m_HasPendingModel = false;
	AssetLoadRequest m_ModelLoadRequest;
	std::filesystem::path m_ModelLoadPath;
	bool m_ModelLoadStarted = false;
	bool m_HasModel = false;

	float m_PreviewOffset[3] = {0.0f, 0.0f, 0.0f};
	float m_AnimationTime = 0.0f;
	float m_AnimationDuration = 0.0f;
	std::chrono::steady_clock::time_point m_LastAnimationTime;

	float m_Yaw = 45.0f;
	float m_Pitch = 25.0f;
	float m_Distance = 1.0f;
	float m_Radius = 1.0f;
	float m_TargetX = 0.0f;
	float m_TargetY = 0.0f;
	float m_TargetZ = 0.0f;
	float m_NearPlane = 0.01f;
	float m_FarPlane = 100.0f;
	float m_GridSpacing = 0.1f;
	float m_GridFade = 10.0f;
	float m_GridExtent = 20.0f;
};
