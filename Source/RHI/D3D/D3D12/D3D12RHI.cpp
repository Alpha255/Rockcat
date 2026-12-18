#include "RHI/D3D/D3D12/D3D12RHI.h"
#include "RHI/D3D/D3D12/D3D12Device.h"

DECLARE_D3D_HWOBJECT(D3D12Debug0, ID3D12Debug)
DECLARE_D3D_HWOBJECT(D3D12Debug3, ID3D12Debug3)

D3D12RHI::D3D12RHI()
{
	Initialize();
}

D3D12RHI::~D3D12RHI() = default;

RHIDevice& D3D12RHI::GetDevice()
{
	return *Device;
}

void D3D12RHI::Initialize()
{
	bool DebugLayerEnabled = false;
#if defined(_DEBUG)
	D3D12Debug0 DebugLayer0;
	if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(DebugLayer0.Reference()))))
	{
		DebugLayerEnabled = true;

		D3D12Debug3 DebugLayer3;
		if (SUCCEEDED(DebugLayer0->QueryInterface(DebugLayer3.Reference())))
		{
			DebugLayer3->SetEnableSynchronizedCommandQueueValidation(true);
		}

		DebugLayer0->EnableDebugLayer();
	}
#endif

	DxgiFactoryInstance = std::make_unique<DxgiFactory>(DebugLayerEnabled);
	Device = std::make_unique<D3D12Device>(*DxgiFactoryInstance);
}
