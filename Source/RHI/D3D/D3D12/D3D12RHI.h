#pragma once

#include "Rendering/RHI/RHIDevice.h"
#include "RHI/D3D/D3D12/D3D12Types.h"

class D3D12RHI final
{
public:
	D3D12RHI();
	~D3D12RHI();

	ERHIDeviceType GetType() const { return ERHIDeviceType::D3D12; }

	RHIDevice& GetDevice();
protected:
	void Initialize();
private:
	std::unique_ptr<DxgiFactory> DxgiFactoryInstance;
	std::unique_ptr<class D3D12Device> Device;
	//std::unique_ptr<class D3D12Swapchain> Swapchain;
};
