#pragma once

#include "Rendering/RenderScene.h"

class RenderPass
{
public:
	RenderPass(DAGNodeID ID, const char* Name, class RenderGraph& Graph);

	const char* GetName() const { return PassName.data(); }
	void SetName(const char* Name) { PassName = Name; }

	DAGNodeID GetNodeID() const { return NodeID; }

	RDGResource& AddInput(RDGResource::EType Type, const char* Name) { return AddResource(Type, Name, RDGResource::EVisibility::Input); }
	RDGResource& AddOutput(RDGResource::EType Type, const char* Name) { return AddResource(Type, Name, RDGResource::EVisibility::Output); }
	RDGResource& AddInputOutput(RDGResource::EType Type, const char* Name) { return AddResource(Type, Name, RDGResource::EVisibility::Input | RDGResource::EVisibility::Output); }
	RDGResource& AddInternal(RDGResource::EType Type, const char* Name) { return AddResource(Type, Name, RDGResource::EVisibility::Internal); }

	virtual void Compile() = 0;
	virtual void Execute(const RenderScene&) = 0;
	virtual void OnGUI() {};
protected:
	class ResourceManager& GetResourceManager();

	inline class RenderGraph& GetGraph() { return Graph; }
	const RenderSettings& GetRenderSettings() const;

	RDGResource& AddResource(RDGResource::EType Type, const char* Name, RDGResource::EVisibility Visibility);

	void AddField(RDGResourceID ID, RDGResource::EVisibility Visibility);

	void AddResource(RDGResource& Resource, RDGResource::EVisibility Visibility)
	{
		Resource.SetVisibility(Visibility);
		AddField(Resource.GetID(), Visibility);
	}

	std::vector<const RDGResource*> GetOutputs() const { return GetResources(RDGResource::EVisibility::Output); }
	std::vector<const RDGResource*> GetInputs() const { return GetResources(RDGResource::EVisibility::Input); }
	std::vector<const RDGResource*> GetInputOutputs() const { return GetResources(RDGResource::EVisibility::Input | RDGResource::EVisibility::Output); }
	std::vector<const RDGResource*> GetInternals() const { return GetResources(RDGResource::EVisibility::Internal); }
private:
	std::vector<const RDGResource*> GetResources(RDGResource::EVisibility Visibility) const;

	DAGNodeID NodeID;
	std::string_view PassName;
	std::vector<RenderPassField> Fields;
	class RenderGraph& Graph;
};

struct RDGResourceDesc
{
	enum class EVisibility
	{
		None = 0x0,
		Input = 0x1,
		Output = 0x2,
		Internal = 0x4,
		External = 0x8
	};

	enum class EType
	{
		Buffer,
		Texture,
	};

	EVisibility Visibility = EVisibility::None;
	EType Type = EType::Buffer;

	std::string_view Name;
};

enum class ERDGPassFlags : uint16_t
{
	None,
	Raster = 1 << 0,
	AsyncCompute = 1 << 2,
	NoAsyncExecute = 1 << 3
};
ENUM_FLAG_OPERATORS(ERDGPassFlags);

struct RDGEvent
{
	FName Name;
	Math::Color Color;

	RDGEvent(FName&& InName, const Math::Color& InColor = Math::Color::Random())
		: Name(std::move(InName))
		, Color(InColor)
	{
	}

	inline void SetName(FName&& InName) { Name = std::move(InName); }
	inline void SetColor(const Math::Color& InColor) { Color = InColor; }
};

class RDGRenderPass
{
public:
	struct RDGTextureState
	{
	};

	struct RDGBufferState
	{
	};

	RDGRenderPass(RDGEvent&& Event, ERDGPassFlags Flags)
		: Event(std::move(Event))
		, Flags(Flags)
	{
	}

	inline RDGEvent& GetEvent() { return Event; }
	inline ERDGPassFlags GetFlags() const { return Flags; }
	inline bool IsAsyncCompute() const { return EnumHasAnyFlags(Flags, ERDGPassFlags::AsyncCompute); }
	inline bool IsCulled() const { return Culled; }

	inline const std::vector<RDGTextureState>& GetTextureStates() const { return TextureStates; }
	inline const std::vector<RDGBufferState>& GetBufferStates() const { return BufferStates; }
protected:

	virtual void Execute() {}

	bool AllowAsyncExecute = true;
	bool Culled = false;

	RDGEvent Event;
	ERDGPassFlags Flags = ERDGPassFlags::None;

	std::vector<RDGTextureState> TextureStates;
	std::vector<RDGBufferState> BufferStates;
};

template<class LAMBDA>
class RDGLambdaRenderPass : public RDGRenderPass
{
public:
	RDGLambdaRenderPass(RDGEvent&& Event, ERDGPassFlags Flags, LAMBDA&& Lambda)
		: RDGRenderPass(std::forward<RDGEvent>(Event), Flags)
		, Lambda(std::move(Lambda))
	{
	}
protected:
	inline void Execute() override
	{
		Lambda();
	}
private:
	LAMBDA Lambda;
};
