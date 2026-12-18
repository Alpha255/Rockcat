#pragma once

#include "RHI/D3D/D3D12/D3D12Types.h"
#include "RHI/D3D/D3D12/D3D12Descriptor.h"
#include "Rendering/RHI/RHITexture.h"

class D3D12Texture : public D3DHwResource<ID3D12Resource>, public RHITexture
{
public:
	D3D12Texture(
		const class D3D12Device& Device,
		const RHITextureDesc& Desc,
		ID3D12Resource* ExternalResource = nullptr,
		D3D12_RESOURCE_STATES ExternalState = D3D12_RESOURCE_STATE_COMMON);

	~D3D12Texture();

	D3D12_CPU_DESCRIPTOR_HANDLE GetRTV() const { return RTV.Cpu; }
	D3D12_CPU_DESCRIPTOR_HANDLE GetDSV() const { return DSV.Cpu; }
	const D3D12DescriptorHandle& GetSRV() const { return SRV; }
	bool HasRTV() const { return RTV.Count > 0u; }
	bool HasDSV() const { return DSV.Count > 0u; }
	bool HasSRV() const { return SRV.Count > 0u; }

	D3D12_RESOURCE_STATES GetState() const { return State; }
	void SetState(D3D12_RESOURCE_STATES InState) { State = InState; }
protected:
private:
	const class D3D12Device& Device;
	D3D12DescriptorHandle RTV;
	D3D12DescriptorHandle DSV;
	D3D12DescriptorHandle SRV;
	D3D12_RESOURCE_STATES State = D3D12_RESOURCE_STATE_COMMON;
};

class D3D12Sampler : public RHISampler
{
public:
	D3D12Sampler(const class D3D12Device& Device, const RHISamplerDesc& Desc);
	~D3D12Sampler();

	const D3D12DescriptorHandle& GetDescriptor() const { return Descriptor; }
protected:
private:
	const class D3D12Device& Device;
	D3D12DescriptorHandle Descriptor;
};
