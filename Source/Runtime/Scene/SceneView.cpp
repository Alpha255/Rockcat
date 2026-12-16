#include "Scene/SceneView.h"
#include "Scene/Components/Camera.h"

void SceneView::SetCamera(Camera* InCamera)
{
	CameraPtr = InCamera;
}

const Math::Matrix& SceneView::GetWorldMartix() const
{
	assert(CameraPtr);
	return CameraPtr->GetWorldMatrix();
}

const Math::Matrix& SceneView::GetViewMatrix() const
{
	assert(CameraPtr);
	return CameraPtr->GetViewMatrix();
}

const Math::Matrix& SceneView::GetProjectionMatrix() const
{
	assert(CameraPtr);
	return CameraPtr->GetProjectionMatrix();
}

const Math::Vector3& SceneView::GetViewOriginPosition() const
{
	assert(CameraPtr);
	return CameraPtr->GetEyePosition();
}

Math::Frustum SceneView::GetFrustum() const
{
	return Math::Frustum();
}

void SceneView::SetDefaultScissorRect()
{
	if (ScissorRects.empty())
	{
		assert(!Viewports.empty());

		RHIScissorRect Scissor(static_cast<uint32_t>(Viewports[0].GetWidth()), static_cast<uint32_t>(Viewports[0].GetHeight()));
		SetScissorRect(Scissor);
	}
}

void SceneView::SetViewMode(EViewMode InViewMode)
{
	this->ViewMode = InViewMode;

	switch (InViewMode)
	{
	}
}

//Math::UInt2 SceneView::GetViewSize() const
//{
//	return Viewports.empty() ? Math::UInt2(0u, 0u) : Math::UInt2(static_cast<uint32_t>(Viewports[0].GetWidth()), static_cast<uint32_t>(Viewports[0].GetHeight()));
//}

void PlanarSceneView::SetViewport(const RHIViewport& Viewport)
{
	Viewports[0] = Viewport;
	SetDefaultScissorRect();
}

void PlanarSceneView::SetScissorRect(const RHIScissorRect& ScissorRect)
{
	ScissorRects[0] = ScissorRect;
}

void StereoSceneView::SetViewport(const RHIViewport& Viewport)
{
	Viewports[(size_t)EView::Left] = RHIViewport(
		Viewport.LeftTop.x, 
		Viewport.LeftTop.y, 
		Viewport.GetWidth() * 0.5f, 
		Viewport.GetHeight());

	Viewports[(size_t)EView::Right] = RHIViewport(
		Viewport.LeftTop.x + Viewport.GetWidth() * 0.5f,
		Viewport.LeftTop.y,
		Viewport.GetWidth() * 0.5f,
		Viewport.GetHeight());

	SetDefaultScissorRect();
}

void StereoSceneView::SetScissorRect(const RHIScissorRect& ScissorRect)
{
	ScissorRects[(size_t)EView::Left] = RHIScissorRect(
		ScissorRect.LeftTop.x,
		ScissorRect.LeftTop.y,
		static_cast<uint32_t>(ScissorRect.GetWidth() * 0.5f),
		ScissorRect.GetHeight());

	ScissorRects[(size_t)EView::Right] = RHIScissorRect(
		static_cast<int32_t>(ScissorRect.LeftTop.x + ScissorRect.GetWidth() * 0.5f),
		ScissorRect.LeftTop.y,
		static_cast<uint32_t>(ScissorRect.GetWidth() * 0.5f),
		ScissorRect.GetHeight());
}

void CubemapSceneView::SetViewport(const RHIViewport& Viewport)
{
	for (size_t Index = 0u; Index < Viewports.size(); ++Index)
	{
		Viewports[Index] = Viewport;
	}

	SetDefaultScissorRect();
}

void CubemapSceneView::SetScissorRect(const RHIScissorRect& ScissorRect)
{
	for (size_t Index = 0u; Index < ScissorRects.size(); ++Index)
	{
		ScissorRects[Index] = ScissorRect;
	}
}
