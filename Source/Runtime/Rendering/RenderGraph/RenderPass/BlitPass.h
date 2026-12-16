#pragma once

#include "Rendering/RenderGraph/RenderPass.h"

class BlitPass : public RenderPass
{
public:
	enum class EMode
	{
		CopyImage,
		FullscreenTriangle,
		FullscreenQuad,
		GpuGenFullscreenTriangle,
		GpuGenFullscreenQuad
	};

	enum class ESampler
	{
		Point,
		Linear
	};

	void SetMode(EMode Mode) { this->Mode = Mode; }

	void Compile() override final {}

	void Execute(const RenderScene&) override final {}
protected:
private:
	EMode Mode = EMode::FullscreenTriangle;
	ESampler Sampler = ESampler::Point;
};