#if 0
#include "Rendering/RenderGraph/RenderPass/BlitPass.h"
#include "Colorful/IRenderer/RenderGraph/RenderPass/BlitPass.h"
#include "Colorful/IRenderer/RenderGraph/RenderPass/ForwardShadingPass.h"
#include "Colorful/IRenderer/IRenderer.h"
#include "Asset/AssetDatabase.h"
#include "Scene/Scene.h"

NAMESPACE_START(RHI)

ImageSlice BlitPass::AllSlice;

BlitPass::BlitPass(const Scene* TargetScene, const Camera* ViewCamera)
	: IFrameGraphPass(TargetScene, ViewCamera)
{
	FullscreenTriangle = MeshInstance::FullscreenTriangle();
	FullscreenQuad = MeshInstance::FullscreenQuad();

	SetMode(Mode);

	if (auto Device = IRenderer::Get().Device())
	{
		SamplerDesc Desc;
		Desc.MinMagFilter = Desc.MipmapMode = EFilter::Linear;
		LinearSampler = Device->CreateSampler(Desc);

		Desc.MinMagFilter = Desc.MipmapMode = EFilter::Nearest;
		PointSampler = Device->CreateSampler(Desc);
	}
}

void BlitPass::SetMode(EMode Mode)
{
	assert(Mode != EMode::CopyImage);

	this->Mode = Mode;

	if (this->Mode == EMode::FullscreenTriangle)
	{
		Drawable.Mesh = FullscreenTriangle.get();
	}
	else if (this->Mode == EMode::FullscreenQuad)
	{
		Drawable.Mesh = FullscreenQuad.get();
	}

	FullscreenTriangle->GetMaterial()->SwitchPermutation(RHI::EShaderStage::Vertex, this->Mode);
}

void BlitPass::ApplyRenderSettings(const RenderSettings* Settings)
{
	if (Mode != EMode::CopyImage)
	{
		GraphicsPipelineDesc Desc;
		if (Mode == EMode::FullscreenQuad || Mode == EMode::FullscreenTriangle)
		{
			Desc.PrimitiveTopology = FullscreenTriangle->GetMesh()->PrimitiveTopology();
			Desc.InputLayout = FullscreenTriangle->GetMesh()->InputLayout();
		}
		else if (Mode == EMode::GpuGenFullscreenQuad || Mode == EMode::GpuGenFullscreenTriangle)
		{
			Desc.PrimitiveTopology = EPrimitiveTopology::TriangleStrip;
		}

		Desc.FrameBuffer = SwapchainFrameBuffer;
		Desc.Shaders = FullscreenTriangle->GetMaterial()->PipelineShaders();
		Desc.BlendState.RenderTargetBlends[0].Index = 0u;

		auto& Pipeline = GraphicsPipelines[Desc.Hash()];
		if (!Pipeline)
		{
			Pipeline = IRenderer::Get().Device()->GetOrCreateGraphicsPipeline(Desc);
		}

		GraphicsPipeline = Pipeline;
	}

	AllSlice.Width = Settings->Resolution.Width;
	AllSlice.Height = Settings->Resolution.Height;

	IFrameGraphPass::ApplyRenderSettings(Settings);

	BlitSrc = static_cast<ForwardShadingPass*>(BindPass)->GetColorAttachment();
}

void BlitPass::SetupMaterial(const MeshInstance*)
{
	if (Mode != EMode::CopyImage)
	{
		auto State = GraphicsPipeline->State();

		State->SetImage<EShaderStage::Fragment>(0u, BlitSrc);

		State->SetSampler<EShaderStage::Fragment>(1u, Sampler == ESampler::Linear ? LinearSampler : PointSampler);
	}
}

void BlitPass::Render(ICommandBuffer* Command)
{
	assert(Command && BlitSrc);

	SCOPED_STATS(BlitPass);

	SCOPED_RENDER_EVENT(Command, BlitPass, Color::Random());

	if (Mode == EMode::CopyImage)
	{
		Command->CopyImage(
			BlitSrc.get(),
			AllSlice, 
			SwapchainFrameBuffer->Description().ColorAttachments[0].get(), 
			AllSlice);
	}
	else if (Mode == EMode::FullscreenQuad || Mode == EMode::FullscreenTriangle)
	{
		Draw(Command, Drawable);
	}
	else
	{
		SetupMaterial(nullptr);

		auto State = GraphicsPipeline->State();

		State->SetViewport(Viewport);

		State->SetScissorRect(Scissor);

		Command->SetGraphicsPipeline(GraphicsPipeline.get());

		Command->Draw(Mode == EMode::GpuGenFullscreenQuad ? 4u : 3u);
	}
}

NAMESPACE_END(RHI)

#endif
