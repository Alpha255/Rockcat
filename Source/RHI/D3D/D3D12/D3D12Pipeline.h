#pragma once

#include "Rendering/RHI/RHIPipeline.h"
#include "RHI/D3D/D3D12/D3D12Types.h"
#include "RHI/D3D/D3D12/D3D12Descriptor.h"

#include <array>

class D3D12FrameBuffer : public RHIFrameBuffer
{
public:
	D3D12FrameBuffer(const RHIFrameBufferDesc& Desc)
		: RHIFrameBuffer(Desc)
		, Description(Desc)
	{
	}

	inline const RHIFrameBufferDesc& GetDesc() const { return Description; }
protected:
private:
	RHIFrameBufferDesc Description;
};

class D3D12GraphicsPipelineState : public RHIPipelineState, public D3DHwResource<ID3D12PipelineState>
{
public:
	D3D12GraphicsPipelineState(const class D3D12Device& Device, const RHIGraphicsPipelineDesc& Desc);
	~D3D12GraphicsPipelineState();

	void Bind(ID3D12GraphicsCommandList* CommandList) const;
	void SetRootConstants(ID3D12GraphicsCommandList* CommandList, ERHIShaderStage Stage, const void* Data, size_t Size, size_t Offset) const;

	uint32_t GetVertexStride(uint32_t Slot) const;
	const std::array<uint32_t, ERHILimitations::MaxVertexStreams>& GetVertexStrides() const { return VertexStrides; }
protected:
private:
	enum class EDescriptorTable : uint8_t
	{
		CBV,
		SRV,
		UAV,
		Sampler
	};

	struct BindingEntry
	{
		EDescriptorTable Table = EDescriptorTable::CBV;
		uint32_t Binding = 0u;
		uint32_t TableIndex = 0u;
	};

	void CreateRootSignature(const RHIGraphicsPipelineDesc& Desc);
	void CreateDescriptors(const RHIGraphicsPipelineDesc& Desc);
	void CreatePipelineState(const RHIGraphicsPipelineDesc& Desc);
	void RegisterVariableBindings(const RHIGraphicsPipelineDesc& Desc);
	const BindingEntry* FindBinding(EDescriptorTable Table, uint32_t Binding) const;

	const class D3D12Device& Device;

	D3DHwResource<ID3D12RootSignature> RootSignature;

	D3D12DescriptorHandle DescriptorTable;
	D3D12DescriptorHandle SamplerTable;
	ID3D12DescriptorHeap* DescriptorHeap = nullptr;
	ID3D12DescriptorHeap* SamplerHeap = nullptr;

	D3D12_GPU_DESCRIPTOR_HANDLE CbvTable = {};
	D3D12_GPU_DESCRIPTOR_HANDLE SrvTable = {};
	D3D12_GPU_DESCRIPTOR_HANDLE UavTable = {};
	D3D12_GPU_DESCRIPTOR_HANDLE SamplerTableView = {};

	uint32_t RootParameterCbv = ~0u;
	uint32_t RootParameterSrv = ~0u;
	uint32_t RootParameterUav = ~0u;
	uint32_t RootParameterSampler = ~0u;
	uint32_t RootParameterConstants = ~0u;

	uint32_t CbvCount = 0u;
	uint32_t SrvCount = 0u;
	uint32_t UavCount = 0u;
	uint32_t SamplerCount = 0u;

	uint32_t SrvDescriptorSize = 0u;
	uint32_t SamplerDescriptorSize = 0u;
	uint32_t NumConstantDwords = 0u;

	std::vector<BindingEntry> Bindings;
	std::array<uint32_t, ERHILimitations::MaxVertexStreams> VertexStrides{};
};

class D3D12GraphicsPipeline : public RHIGraphicsPipeline
{
public:
	D3D12GraphicsPipeline(const class D3D12Device& Device, const RHIGraphicsPipelineDesc& Desc);

	const D3D12GraphicsPipelineState* GetState() const;
protected:
private:
};
