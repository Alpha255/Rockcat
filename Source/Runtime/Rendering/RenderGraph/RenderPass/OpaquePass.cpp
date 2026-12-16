#if 0
#include "Rendering/RenderGraph/RenderPass/OpaquePass.h"
#include "Rendering/RenderGraph/RenderGraph.h"
#include "Colorful/IRenderer/RenderGraph/RenderPass/ForwardShadingPass.h"
#include "Colorful/IRenderer/IRenderer.h"
#include "Scene/Scene.h"

NAMESPACE_START(RHI)

#if true
/// #Temp
struct Transform
{
	Matrix Projection;
	Matrix Model;
	Matrix View;
	Vector3 CameraPos;
};

struct Lighting
{
	Transform Trans;
	Vector4 LightPos;
};

struct ModelPos
{
	Vector3 Position;
};

struct MaterialParams
{
	float Roughness;
	float Metallic;
};

static ModelPos PushConstants_0;
static MaterialParams PushConstants_1;
#endif

ForwardShadingPass::ForwardShadingPass(const Scene* TargetScene, const Camera* ViewCamera)
	: OpaquePass(TargetScene, ViewCamera)
{
	SamplerDesc desc;
	desc.MinMagFilter = EFilter::Linear;
	desc.MipmapMode = EFilter::Linear;

	auto RHIDevice = IRenderer::Get().Device();

	LinearSampler = RHIDevice->GetOrCreateSampler(desc);

	Transform = RHIDevice->CreateUniformBuffer(sizeof(Transform));

	Lighting = RHIDevice->CreateUniformBuffer(sizeof(Lighting));

	///Camera->setLookAt(Vec3(0.0f, 0.4f, 0.4f), Vec3());
}

void ForwardShadingPass::SetupMaterial(const MeshInstance* Mesh)
{
	assert(Mesh && Mesh->GetMesh() && Mesh->GetMaterial());

	if (LastMaterial != Mesh->GetMaterial())
	{
		LastMaterial = Mesh->GetMaterial();

		GraphicsPipelineDesc.PrimitiveTopology = Mesh->GetMesh()->PrimitiveTopology();
		GraphicsPipelineDesc.InputLayout = Mesh->GetMesh()->InputLayout();
		GraphicsPipelineDesc.FrameBuffer = FrameBuffer.get();
		GraphicsPipelineDesc.Shaders = LastMaterial->PipelineShaders();
		GraphicsPipelineDesc.BlendState.RenderTargetBlends[0].Index = 0u;

		auto RHIdevice = IRenderer::Get().Device();

		GraphicsPipeline = RHIdevice->GetOrCreateGraphicsPipeline(GraphicsPipelineDesc);

		/// #TODO Temp
		auto State = GraphicsPipeline->State();

		State->SetUniformBuffer<EShaderStage::Vertex>(0u, Transform);

		State->SetUniformBuffer<EShaderStage::Fragment>(1u, Lighting);

		State->SetImage<EShaderStage::Fragment>(2u, LastMaterial->Image(Material::EImageType::AlbedoOrDiffuse));

		State->SetSampler<EShaderStage::Fragment>(3u, LinearSampler);
	}
}

void ForwardShadingPass::UpdateUniformBuffers(ICommandBuffer* Command)
{
	Transform TempTransform;
	TempTransform.Projection = Camera->ProjectionMatrix();
	TempTransform.View = Camera->ViewMatrix();
	TempTransform.Model = Camera->WorldMatrix();

	Command->CopyBuffer(Transform.get(), &TempTransform, sizeof(Transform));

	Command->PushConstants(EShaderStage::Vertex, nullptr, &PushConstants_0, sizeof(ModelPos));

	Command->PushConstants(EShaderStage::Fragment, nullptr, &PushConstants_1, sizeof(MaterialParams));
}

void ForwardShadingPass::ApplyRenderSettings(const RenderSettings* Settings)
{
	assert(Settings);

	EnableFrustumCulling = Settings->FrustumCulling;
	ShadowTechnique = Settings->ShadowTechnique;

	auto RHIDevice = IRenderer::Get().Device();

	if (!FrameBuffer)
	{
		auto TempFrameBufferDesc = FrameBufferDesc()
			.AddColorAttachment(RHIDevice->CreateRenderTarget(
				Settings->Resolution.Width,
				Settings->Resolution.Height,
				EFormat::RGBA16_Float,
				ESampleCount::Sample_1_Bit,
				"Forward HDRColorTarget",
				true))
			.SetDepthStencilAttachment(RHIDevice->CreateDepthStencil(
				Settings->Resolution.Width,
				Settings->Resolution.Height,
				EFormat::D24_UNorm_S8_UInt,
				"Forward DepthStencil"));

		FrameBuffer = RHIDevice->GetOrCreateFrameBuffer(TempFrameBufferDesc);
	}

	IFrameGraphPass::ApplyRenderSettings(Settings);
}

bool ForwardShadingPass::BatchDrawable(const SceneNode* Object)
{
	if (Object)
	{
		if (Object->Type() == SceneNode::EType::Model)
		{
			auto Model = static_cast<const ModelInstance*>(Object);
			assert(Model);

			if (!Model->Visible())
			{
				return false;
			}

			auto TempModel = Model->GetModel();
			if (!TempModel)
			{
				return false;
			}

			if (EnableFrustumCulling)
			{
				if (!Frustum.IntersectsWith(TempModel->BoundingBox()))
				{
					return false;
				}
			}

			for (auto& Mesh : TempModel->Meshes())
			{
				if (!Mesh.Visible() || !Mesh.GetMaterial())
				{
					continue;
				}

				auto TempMesh = Mesh.GetMesh();
				if (!TempMesh)
				{
					continue;
				}

				if (EnableFrustumCulling)
				{
					if (!Frustum.IntersectsWith(TempMesh->BoundingBox()))
					{
						continue;
					}
				}

				auto Find = std::find_if(Drawables.begin(), Drawables.end(), [&, Mesh](const Drawable& DstDrawable) {
					return DstDrawable.Mesh == &Mesh;
				});
				if (Find == Drawables.end())
				{
					Drawables.emplace_back(std::move(
						Drawable
						{
							&Mesh,
							std::vector<const SceneNode*>{Object}
						}));
				}
				else
				{
					Find->Instances.push_back(Object);
				}
			}

			return true;
		}
	}

	return true;
}

void ForwardShadingPass::Render(ICommandBuffer* Command)
{
	assert(Command);

	SCOPED_STATS(ForwardOpaquePass);

	SCOPED_RENDER_EVENT(Command, ForwardOpaquePass, Color::Random());

	Command->ClearColorImage(FrameBuffer->Description().ColorAttachments[0].get(), Color::DarkBlue);

	Command->ClearDepthStencilImage(FrameBuffer->Description().DepthStencilAttachment.get());

	Scene->Traverse(std::bind(&ForwardShadingPass::BatchDrawable, this, std::placeholders::_1));

	for (auto& Drawable : Drawables)
	{
		Draw(Command, Drawable);
	}

	Drawables.clear(); /// #TODO
}

NAMESPACE_END(RHI)


//class OpaquePassMeshDrawCommandBuilder : public GeometryPassMeshDrawCommandBuilder<GenericVS, DefaultLit>
//{
//public:
//	using GeometryPassMeshDrawCommandBuilder::GeometryPassMeshDrawCommandBuilder;
//
//	MeshDrawCommand Build(const StaticMesh& Mesh, const Scene&) override final
//	{
//		return MeshDrawCommand(Mesh);
//	}
//};

OpaquePass::OpaquePass(DAGNodeID ID, RenderGraph& Graph)
	: GeometryPass(ID, "OpaquePass", Graph)
{
}
#endif
