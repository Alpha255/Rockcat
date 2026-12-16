#pragma once

#include "Core/Definitions.h"
#include "Core/Math/Frustum.h"
#include "Core/Math/Rect.h"
#include "Rendering/RHI/RHIRenderStates.h"

using ViewRect = Math::Rect<uint32_t>;

struct ViewMatrices
{
	Math::Matrix Projection;
	Math::Matrix InvProjection;
	Math::Matrix View;
	Math::Matrix InvView;
	Math::Matrix ViewProjection;
	Math::Matrix InvViewProjection;

	Math::Vector3 ViewOrigin;
};

class SceneView
{
public:
	enum class EViewMode : uint8_t
	{
		Lit,
		UnLit,
		Wireframe,
		VisualizeDepth,
		VisualizeGBuffer,
		VisualizeShadowMap,
	};

	enum class EProjectionMode : uint8_t
	{
		Perspective,
		Orthographic
	};

	virtual ~SceneView() = default;
	
	virtual bool IsStereoView() const { return false; }
	virtual bool IsCubemapView() const { return false; }

	virtual void SetViewport(const RHIViewport& Viewport) = 0;
	virtual void SetScissorRect(const RHIScissorRect& ScissorRect) = 0;

	virtual void SetCamera(class Camera* InCamera);
	inline class Camera* GetCamera() { return CameraPtr; }
	
	inline bool IsInverseDepth() const { return InverseDepth; }
	inline void SetInverseDepth(bool InInverseDepth) { this->InverseDepth = InInverseDepth; }

	inline bool IsMirrored() const { return Mirrored; }
	inline void SetMirrored(bool InMirrored) { this->Mirrored = InMirrored; }

	inline const std::vector<RHIViewport>& GetViewports() const { return Viewports; }
	inline const std::vector<RHIScissorRect>& GetScissorRects() const { return ScissorRects; }

	inline EViewMode GetViewMode() const { return ViewMode; }
	void SetViewMode(EViewMode InViewMode);

	inline EProjectionMode GetProjectionMode() const { return ProjectionMode; }

	inline const ViewRect& GetViewRect() const { return ViewRect; }

	const Math::Matrix& GetWorldMartix() const;
	const Math::Matrix& GetViewMatrix() const;
	const Math::Matrix& GetProjectionMatrix() const;
	const Math::Vector3& GetViewOriginPosition() const;
	Math::Frustum GetFrustum() const;

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_NVP(InverseDepth),
			CEREAL_NVP(Mirrored),
			CEREAL_NVP(ViewMode),
			CEREAL_NVP(Viewports),
			CEREAL_NVP(ScissorRects)
		);
	}
protected:
	void SetDefaultScissorRect();

	bool InverseDepth = false;
	bool Mirrored = false;

	EViewMode ViewMode = EViewMode::Lit;
	EProjectionMode ProjectionMode = EProjectionMode::Perspective;

	ViewRect ViewRect;

	class Camera* CameraPtr = nullptr;

	std::vector<RHIViewport> Viewports;
	std::vector<RHIScissorRect> ScissorRects;
};

class PlanarSceneView : public SceneView
{
public:
	using SceneView::SceneView;

	PlanarSceneView()
	{
		Viewports.resize(1u);
		ScissorRects.resize(1u);
	}

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_BASE(SceneView)
		);
	}

	void SetViewport(const RHIViewport& Viewport) override final;
	void SetScissorRect(const RHIScissorRect& ScissorRect) override final;
};

class StereoSceneView : public SceneView
{
public:
	using SceneView::SceneView;

	enum class EView
	{
		Left,
		Right
	};

	StereoSceneView()
	{
		Viewports.resize(2u);
		ScissorRects.resize(2u);
	}

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_BASE(SceneView)
		);
	}

	void SetViewport(const RHIViewport& Viewport) override final;
	void SetScissorRect(const RHIScissorRect& ScissorRect) override final;

	bool IsStereoView() const override final { return true; }
};

class CubemapSceneView : public SceneView
{
public:
	using SceneView::SceneView;

	enum class EView
	{
		Up,
		Down,
		Left,
		Right,
		Front,
		Back
	};

	CubemapSceneView()
	{
		Viewports.resize(6u);
		ScissorRects.resize(6u);
	}

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_BASE(SceneView)
		);
	}

	bool IsCubemapView() const override final { return true; }

	void SetViewport(const RHIViewport& Viewport) override final;
	void SetScissorRect(const RHIScissorRect& ScissorRect) override final;
};
