#pragma once

#include "Rendering/RHI/RHIBackend.h"
#include "RHI/D3D/D3D12/D3D12Types.h"

class D3D12RHI final : public RHIBackend
{
public:
	~D3D12RHI();

	ERHIDeviceType GetType() const override final { return ERHIDeviceType::D3D12; }

	RHIDevice& GetDevice() override final;
protected:
	void Initialize() override final;
private:
	std::unique_ptr<DxgiFactory> DxgiFactoryInstance;
	std::unique_ptr<class D3D12Device> Device;
	//std::unique_ptr<class D3D12Swapchain> Swapchain;
};
