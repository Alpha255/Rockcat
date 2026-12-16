#pragma once

#include "Core/Singleton.h"
#include "Rendering/RHI/RHIBuffer.h"

class RHIUploadManager : public LazySingleton<RHIUploadManager>
{
	/// LazySingleton<T>::Create() news up T, which needs access to the protected constructor.
	friend class LazySingleton<RHIUploadManager>;

public:
	~RHIUploadManager();

	inline size_t GetAllocatedMemorySize() const { return AllocatedMemorySize.load(); }
	inline size_t GetUsedMemorySize() const { return UsedMemorySize.load(); }

	void QueueUploadBuffer(const RHIBuffer* Buffer, const void* Data, size_t Size, size_t SrcOffset = 0u);
	void QueueUploadTexture(const RHITexture* Texture, const void* Data, size_t Size, size_t SrcOffset = 0u);
	void QueueUploadTexture(const RHITexture* Texture, uint32_t ArrayLayer, uint32_t MipLevel, const void* Data, size_t Size, size_t SrcOffset = 0u);

	void FlushPendingFreeStagingBuffers();
protected:
	RHIUploadManager(RHIDevice& Device)
		: Device(Device)
	{
	}
private:
	struct StagingBufferBlock;

	struct StagingBuffer
	{
		RHIBuffer* Buffer = nullptr;
		RHICommandBuffer* CommandBuffer = nullptr;
		StagingBufferBlock* Owner = nullptr;
		size_t Size = 0u;
		size_t Offset = 0u;
		uint64_t Version = 0u;
	};

	struct StagingBufferBlock
	{
		RHIBufferPtr Buffer;
		size_t Offset = 0u;
		uint32_t NumAlloc = 0u;
	};

	static StagingBufferBlock& GetThreadLocalStagingBlock();
	static void ReleaseThreadLocalResources();

	virtual size_t GetDefaultBlockSize() const { return 64u * Kilobyte; }
	virtual size_t GetDefaultAlignment() const { return 256u; }

	inline void OnStagingBufferAllocated(size_t UsedSize)
	{
		AllocatedMemorySize.fetch_add(GetDefaultBlockSize(), std::memory_order_relaxed);
		UsedMemorySize.fetch_add(UsedSize, std::memory_order_relaxed);
	}

	inline void OnStagingBufferFreed(size_t FreedSize)
	{
		UsedMemorySize.fetch_sub(FreedSize, std::memory_order_relaxed);
	}

	RHICommandBuffer* GetUploadCommandBuffer();
	StagingBuffer AcquireStagingBuffer(RHICommandBuffer* CommandBuffer, size_t Size, size_t Alignment);
	void QueueReleaseStagingBuffer(StagingBuffer& Buffer);
	void QueueSubmitUploadCommandBuffer(RHICommandBuffer* UploadCommandBuffer);

	RHIDevice& Device;

	std::mutex StagingBlockListLock;
	std::mutex PendingFreeLock;
	std::list<StagingBufferBlock> StagingBlockList;
	std::list<StagingBuffer> PendingFreeStagingBufferList;

	std::atomic<size_t> AllocatedMemorySize = 0u;
	std::atomic<size_t> UsedMemorySize = 0u;
};
