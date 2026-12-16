#include "RHI/Vulkan/VulkanSwapChain.h"
#include "RHI/Vulkan/VulkanBarrier.h"
#include "RHI/Vulkan/VulkanCommandBuffer.h"
#include "RHI/Vulkan/VulkanDevice.h"
#include "RHI/Vulkan/VulkanLayerExtensions.h"
#include "RHI/Vulkan/VulkanQueue.h"
#include "RHI/Vulkan/VulkanTexture.h"
#include "Application/Application.h"

VulkanSurface::VulkanSurface(const VulkanDevice& Device, const void* WindowHandle)
	: VkDeviceResource(Device)
{
	assert(WindowHandle);

#if defined(PLATFORM_WINDOWS)
	vk::Win32SurfaceCreateInfoKHR CreateInfo;
	CreateInfo.setHinstance(reinterpret_cast<::HINSTANCE>(Application::Get().GetHandle()))
		.setHwnd(reinterpret_cast<::HWND>(const_cast<void*>(WindowHandle)));

	VERIFY_VK(GetNativeInstance().createWin32SurfaceKHR(&CreateInfo, VK_ALLOCATION_CALLBACKS, &Native));
#else
	assert(0);
#endif
}

VulkanSurface::~VulkanSurface()
{
	GetNativeInstance().destroy(Native);
	Native = nullptr;
}

VulkanSwapchain::VulkanSwapchain(const VulkanDevice& Device, const RHISwapchainDesc& Desc)
	: VkHwResource(Device)
	, RHISwapchain(Desc)
	, ColorFormat(Desc.HDR ? vk::Format::eA2R10G10B10UnormPack32 : vk::Format::eR8G8B8A8Unorm)
	//, PresentComplete(std::move(std::make_unique<VulkanSemaphore>(Device)))
{
	Create(true);
}

void VulkanSwapchain::Create(bool RecreateSurface)
{	
	if (RecreateSurface)
	{
		Surface = std::make_unique<VulkanSurface>(GetDevice(), WindowHandle);
	}

	/// VK_PRESENT_MODE_IMMEDIATE_KHR: Images submitted by your application are transferred to the screen right away, which may result in tearing

	/// VK_PRESENT_MODE_FIFO_KHR: The swap chain is a queue where the display takes an image from the front of the queue when the display is 
	/// refreshed and the program inserts rendered images at the back of the queue.If the queue is full then the program has to wait.
	/// This is most similar to vertical sync as found in modern games.The moment that the display is refreshed is known as ��vertical blank��

	/// VK_PRESENT_MODE_FIFO_RELAXED_KHR: This mode only differs from the previous one if the application is late and the queue was empty at the last
	/// vertical blank.Instead of waiting for the next vertical blank, the image is transferred right away when it finally arrives.This may result in visible tearing

	/// VK_PRESENT_MODE_MAILBOX_KHR: This is another variation of the second mode. Instead of blocking the application when the queue is full, the
	/// images that are already queued are simply replaced with the newer ones. This mode can be used to implement triple buffering, which allows you 
	/// to avoid tearing with significantly less latency issues than standard vertical sync that uses double buffering
	
	auto PresentModes = GetNativePhysicalDevice().getSurfacePresentModesKHR(Surface->GetNative());
	vk::PresentModeKHR PresentMode = VSync ? vk::PresentModeKHR::eFifo : vk::PresentModeKHR::eMailbox;
	VERIFY(std::find(PresentModes.cbegin(), PresentModes.cend(), PresentMode) != PresentModes.end());

	auto QueueFamilyProperties = GetNativePhysicalDevice().getQueueFamilyProperties();
	std::vector<VkBool32> SurfaceSupportKHRs(QueueFamilyProperties.size());
	for (uint32_t QueueFamilyPropertyIndex = 0u; QueueFamilyPropertyIndex < QueueFamilyProperties.size(); ++QueueFamilyPropertyIndex)
	{
		VERIFY_VK(GetNativePhysicalDevice().getSurfaceSupportKHR(QueueFamilyPropertyIndex, Surface->GetNative(), &SurfaceSupportKHRs[QueueFamilyPropertyIndex]));
	}

	uint32_t GraphicQueue = ~0u;
	uint32_t PresentQueue = ~0u;
	for (uint32_t QueueFamilyPropertyIndex = 0u; QueueFamilyPropertyIndex < QueueFamilyProperties.size(); ++QueueFamilyPropertyIndex)
	{
		if ((QueueFamilyProperties[QueueFamilyPropertyIndex].queueFlags & vk::QueueFlagBits::eGraphics))
		{
			GraphicQueue = GraphicQueue == ~0u ? QueueFamilyPropertyIndex : GraphicQueue;

			if (SurfaceSupportKHRs[QueueFamilyPropertyIndex] == VK_TRUE)
			{
				GraphicQueue = QueueFamilyPropertyIndex;
				PresentQueue = QueueFamilyPropertyIndex;
				break;
			}
		}
	}
	if (PresentQueue == ~0u)
	{
		for (uint32_t QueueFamilyPropertyIndex = 0u; QueueFamilyPropertyIndex < QueueFamilyProperties.size(); ++QueueFamilyPropertyIndex)
		{
			if (SurfaceSupportKHRs[QueueFamilyPropertyIndex] == VK_TRUE)
			{
				PresentQueue = QueueFamilyPropertyIndex;
				break;
			}
		}
	}

	assert(GraphicQueue != ~0u && PresentQueue !=~0u && GraphicQueue == PresentQueue);

	auto SurfaceCapabilities = GetNativePhysicalDevice().getSurfaceCapabilitiesKHR(Surface->GetNative());

	/// currentExtent is authoritative whenever it is defined (always the case on Win32): the window
	/// system sizes the surface itself and the spec demands imageExtent to match it. Silently
	/// clamping a different request here would both create a swapchain of another size than asked
	/// for and overwrite Width/Height with that size, sending callers that compare against
	/// their request into resizing every single frame.
	vk::Extent2D Extent;
	if (SurfaceCapabilities.currentExtent.width != UINT32_MAX)
	{
		Extent = SurfaceCapabilities.currentExtent;
	}
	else
	{
		Extent = vk::Extent2D
		{
			std::max<uint32_t>(std::min<uint32_t>(Width, SurfaceCapabilities.maxImageExtent.width), SurfaceCapabilities.minImageExtent.width),
			std::max<uint32_t>(std::min<uint32_t>(Height, SurfaceCapabilities.maxImageExtent.height), SurfaceCapabilities.minImageExtent.height),
		};
	}

	Width = Extent.width;
	Height = Extent.height;

	vk::ImageUsageFlags UsageFlags(vk::ImageUsageFlagBits::eColorAttachment);
	if (SurfaceCapabilities.supportedUsageFlags & vk::ImageUsageFlagBits::eTransferSrc)
	{
		UsageFlags |= vk::ImageUsageFlagBits::eTransferSrc;
	}
	if (SurfaceCapabilities.supportedUsageFlags & vk::ImageUsageFlagBits::eTransferDst)
	{
		/// use a value like VK_IMAGE_USAGE_TRANSFER_DST_BIT instead and use a memory operation to transfer the rendered image to a swap chain image
		UsageFlags |= vk::ImageUsageFlagBits::eTransferDst;
	}

	auto CompositeAlphaFlagBits = vk::CompositeAlphaFlagBitsKHR::eOpaque;
	vk::CompositeAlphaFlagBitsKHR CompositeAlphaFlagBitsArray[]
	{
		vk::CompositeAlphaFlagBitsKHR::eOpaque,
		vk::CompositeAlphaFlagBitsKHR::ePreMultiplied,
		vk::CompositeAlphaFlagBitsKHR::ePostMultiplied,
		vk::CompositeAlphaFlagBitsKHR::eInherit
	};
	for (auto& CompositeAlphaFlagBit : CompositeAlphaFlagBitsArray)
	{
		if (SurfaceCapabilities.supportedCompositeAlpha & CompositeAlphaFlagBit)
		{
			CompositeAlphaFlagBits = CompositeAlphaFlagBit;
			break;
		}
	}

	auto SurfaceTransformFlagBits = vk::SurfaceTransformFlagBitsKHR::eIdentity;
	if (SurfaceCapabilities.supportedTransforms & vk::SurfaceTransformFlagBitsKHR::eIdentity)
	{
		SurfaceTransformFlagBits = vk::SurfaceTransformFlagBitsKHR::eIdentity;
	}
	else
	{
		SurfaceTransformFlagBits = SurfaceCapabilities.currentTransform;
	}

	auto SurfaceFormats = GetNativePhysicalDevice().getSurfaceFormatsKHR(Surface->GetNative());

	vk::ColorSpaceKHR ColorSpace = static_cast<vk::ColorSpaceKHR>(VkColorSpaceKHR::VK_COLOR_SPACE_MAX_ENUM_KHR);
	for (auto const& SurfaceFormat : SurfaceFormats)
	{
		if (SurfaceFormat.format == this->ColorFormat)
		{
			ColorSpace = SurfaceFormat.colorSpace;
			break;
		}
	}
	if (ColorSpace == static_cast<vk::ColorSpaceKHR>(VkColorSpaceKHR::VK_COLOR_SPACE_MAX_ENUM_KHR))
	{
		vk::Format SurfaceColorFormat = vk::Format::eUndefined;
		switch (this->ColorFormat)
		{
		case vk::Format::eR8G8B8A8Unorm:
		case vk::Format::eR8G8B8A8Srgb:
		case vk::Format::eB8G8R8A8Unorm:
		case vk::Format::eB8G8R8A8Srgb:
			SurfaceColorFormat = this->ColorFormat;
		}

		if (SurfaceColorFormat != vk::Format::eUndefined)
		{
			for (auto const& SurfaceFormat : SurfaceFormats)
			{
				if (SurfaceFormat.format == SurfaceColorFormat)
				{
					ColorSpace = SurfaceFormat.colorSpace;
					this->ColorFormat = SurfaceColorFormat;
					break;
				}
			}
		}

		assert(ColorSpace != static_cast<vk::ColorSpaceKHR>(VkColorSpaceKHR::VK_COLOR_SPACE_MAX_ENUM_KHR));
	}

	/// Specify how to handle swap chain images that will be used across multiple queue families, 
	/// That will be the case in application if the graphics queue family is different from the presentation queue

	/// VK_SHARING_MODE_EXCLUSIVE: An image is owned by one queue family at a time and ownership must be explicitly transfered before using 
	/// it in another queue family.This option offers the best performance

	/// VK_SHARING_MODE_CONCURRENT: Images can be used across multiple queue families without explicit ownership transfers,
	/// concurrent mode requires you to specify at least two distinct queue families
	vk::SwapchainKHR OldSwapchain = Native;

	vk::SwapchainCreateInfoKHR CreateInfo;
	CreateInfo.setOldSwapchain(Native)
		.setSurface(Surface->GetNative())
		.setMinImageCount(PresentMode == vk::PresentModeKHR::eMailbox ? std::min<uint32_t>(SurfaceCapabilities.minImageCount + 1u, SurfaceCapabilities.maxImageCount) : SurfaceCapabilities.minImageCount)
		.setImageFormat(this->ColorFormat)
		.setImageColorSpace(ColorSpace)
		.setImageExtent(Extent)
		.setImageArrayLayers(1u)                           /// This is always 1 unless you are developing a stereoscopic 3D application
		.setImageUsage(UsageFlags)
		.setImageSharingMode(vk::SharingMode::eExclusive)
		.setPreTransform(SurfaceTransformFlagBits)
		.setCompositeAlpha(CompositeAlphaFlagBits)         /// The compositeAlpha field specifies if the alpha channel should be used for blending with other windows in the window system
		.setPresentMode(PresentMode)
		.setClipped(true);                                 /// clipped specifies whether the Vulkan implementation is allowed to discard rendering operations that affect regions of the surface that are not visible.

	/// If the clipped member is set to VK_TRUE then that means that we don't care about the color of pixels that are
	/// obscured, for example because another window is in front of them.Unless you really need to be able to read these 
	/// pixels back and get predictable results, you will get the best performance by enabling clipping
	
	/****************************************************************************************************************************************************************
		VK_FULL_SCREEN_EXCLUSIVE_DEFAULT_EXT indicates the implementation should determine the appropriate full-screen method by whatever means it deems appropriate.

		VK_FULL_SCREEN_EXCLUSIVE_ALLOWED_EXT indicates the implementation may use full-screen exclusive mechanisms when available. 
		Such mechanisms may result in better performance and/or the availability of different presentation capabilities, but may require a more disruptive transition during swapchain initialization, first presentation and/or destruction.

		VK_FULL_SCREEN_EXCLUSIVE_DISALLOWED_EXT indicates the implementation should avoid using full-screen mechanisms which rely on disruptive transitions.

		VK_FULL_SCREEN_EXCLUSIVE_APPLICATION_CONTROLLED_EXT indicates the application will manage full-screen exclusive mode by using the vkAcquireFullScreenExclusiveModeEXT and vkReleaseFullScreenExclusiveModeEXT commands.
		VK_FULL_SCREEN_EXCLUSIVE_DEFAULT_EXT indicates the implementation should determine the appropriate full-screen method by whatever means it deems appropriate.

		VK_FULL_SCREEN_EXCLUSIVE_ALLOWED_EXT indicates the implementation may use full-screen exclusive mechanisms when available. 
		Such mechanisms may result in better performance and/or the availability of different presentation capabilities, 
		but may require a more disruptive transition during swapchain initialization, first presentation and/or destruction.

		VK_FULL_SCREEN_EXCLUSIVE_DISALLOWED_EXT indicates the implementation should avoid using full-screen mechanisms which rely on disruptive transitions.

		VK_FULL_SCREEN_EXCLUSIVE_APPLICATION_CONTROLLED_EXT indicates the application will manage full-screen exclusive mode by using the vkAcquireFullScreenExclusiveModeEXT and vkReleaseFullScreenExclusiveModeEXT commands.
	*******************************************************************************************************************************************************************/
	if (GetDevice().GetExtensionSettings().FullscreenExclusive)
	{
		vk::SurfaceFullScreenExclusiveInfoEXT FullscreenExclusiveInfo;
		FullscreenExclusiveInfo.setFullScreenExclusive(Fullscreen ? vk::FullScreenExclusiveEXT::eAllowed : vk::FullScreenExclusiveEXT::eDisallowed);

		SetPNext(CreateInfo, FullscreenExclusiveInfo);
	}

	VERIFY_VK(GetNativeDevice().createSwapchainKHR(&CreateInfo, VK_ALLOCATION_CALLBACKS, &Native));

	if (OldSwapchain)
	{
		GetNativeDevice().destroy(OldSwapchain, VK_ALLOCATION_CALLBACKS);
		OldSwapchain = nullptr;
	}

	auto Images = GetNativeDevice().getSwapchainImagesKHR(Native);

	BackBuffers.resize(Images.size());
	for (uint32_t Index = 0u; Index < Images.size(); ++Index)
	{
		RHITextureDesc Desc;
		Desc.SetWidth(Width)
			.SetHeight(Height)
			.SetDepth(1u)
			.SetNumArrayLayer(1u)
			.SetNumMipLevel(1u)
			.SetDimension(ERHITextureDimension::T_2D)
			.SetFormat(RHI::VkFormatToRHIFormat(static_cast<uint32_t>(this->ColorFormat)))
			.SetSampleCount(ERHISampleCount::Sample_1_Bit)
			.SetUsages(ERHIBufferUsageFlags::None)
			.SetName(string::format("SwapchainImage-{}", Index));
		BackBuffers[Index] = std::make_shared<VulkanTexture>(GetDevice(), Desc, Images[Index]);
	}

	SetNumBackBuffer(CreateInfo.minImageCount);
}

void VulkanSwapchain::Recreate()
{
	vk::SurfaceCapabilitiesKHR SurfaceCapabilities;
	if (vk::Result::eErrorSurfaceLostKHR == GetNativePhysicalDevice().getSurfaceCapabilitiesKHR(Surface->GetNative(), &SurfaceCapabilities))
	{
		if (Native)
		{
			GetNativeDevice().destroy(Native, VK_ALLOCATION_CALLBACKS);
			Native = nullptr;

			Create(true);
		}
	}
	else
	{
		Create(false);
	}
}

void VulkanSwapchain::Resize(uint32_t InWidth, uint32_t InHeight)
{
	if ((InWidth == 0u || InHeight == 0u) || (this->Width == InWidth && this->Height == InHeight))
	{
		return;
	}

	this->Width = InWidth;
	this->Height = InHeight;

	/// Recording the new size is not enough on its own: the only other caller of Create() is
	/// AdvanceFrame(), and only once acquireNextImageKHR() complains the chain is out of date,
	/// which drivers are free to never do for a window that merely changed density. Building it
	/// right here is also what hands back images of the new extent in the same frame.
	GetDevice().WaitIdle();
	Create(false);
}

void VulkanSwapchain::AdvanceFrame()
{
	assert(Native);

	auto Result = GetNativeDevice().acquireNextImageKHR(
		Native,
		std::numeric_limits<uint64_t>::max(),  /// Wait infinite ???
		//PresentComplete->Get(),            /// Signal present complete semaphore
		nullptr,
		nullptr,                               /// No fence to signal???
		&BackBufferIndex);

	/// VK_SUBOPTIMAL_KHR: A swapchain no longer matches the surface properties exactly, but can still be used to present to the surface successfully.
	// assert(CurImageIndex < BackBuffers.size());

	if (!(Result == vk::Result::eSuccess || Result == vk::Result::eSuboptimalKHR))
	{
		if (Result == vk::Result::eErrorOutOfDateKHR || Result == vk::Result::eErrorSurfaceLostKHR)
		{
			GetDevice().WaitIdle();
			Recreate();
		}
		else
		{
			assert(false);
		}
	}

#if false
	Device->Queue(EQueueType::Graphics)->AddWaitSemaphore(PresentComplete->get());
#endif
}

void VulkanSwapchain::TransitionToPresent(RHICommandBuffer* CommandBuffer)
{
	assert(Native && CommandBuffer);

	auto BackBuffer = static_cast<const VulkanTexture*>(GetBackBuffer());
	assert(BackBuffer && BackBuffer->GetNative());

	const vk::ImageSubresourceRange SubresourceRange(
		vk::ImageAspectFlagBits::eColor,
		0u,
		VK_REMAINING_MIP_LEVELS,
		0u,
		VK_REMAINING_ARRAY_LAYERS);

	VulkanPipelineBarrier Barrier(GetDevice());
	Barrier.AddImageLayoutTransition(
		ERHIDeviceQueue::Graphics,
		ERHIDeviceQueue::Graphics,
		BackBuffer->GetNative(),
		vk::ImageLayout::eColorAttachmentOptimal,
		vk::ImageLayout::ePresentSrcKHR,
		SubresourceRange);
	Barrier.Submit(static_cast<VulkanCommandBuffer*>(CommandBuffer));
}

void VulkanSwapchain::Present()
{
	assert(Native);

#if false
	Device->Queue(EQueueType::Graphics)->AddSignalSemaphore(PresentComplete->get());
#endif

	const vk::SwapchainKHR Swapchains[]
	{
		Native
	};

	/// Swapchain creation asserts the graphics queue is also the present queue.
	const vk::Queue& PresentQueue = GetDevice().GetQueue(ERHIDeviceQueue::Graphics).GetNative();

	/// Skeleton synchronization: wait for the frame to land before presenting. Proper implementations
	/// signal a semaphore from the submit and wait on it here.
	PresentQueue.waitIdle();

	std::vector<vk::Semaphore> WaitSemaphores;

	/// Before an application can present an image, the image's layout must be transitioned to the VK_IMAGE_LAYOUT_PRESENT_SRC_KHR layout, 
	/// or for a shared presentable image the VK_IMAGE_LAYOUT_SHARED_PRESENT_KHR layout.
	vk::PresentInfoKHR PresentInfo;
	PresentInfo.setWaitSemaphores(WaitSemaphores)
		.setSwapchains(Swapchains)
		.setPImageIndices(&BackBufferIndex);

	auto Result = PresentQueue.presentKHR(&PresentInfo);
	if (!(Result == vk::Result::eSuccess || Result == vk::Result::eSuboptimalKHR))
	{
		if (Result == vk::Result::eErrorOutOfDateKHR || Result == vk::Result::eErrorSurfaceLostKHR)
		{
			GetDevice().WaitIdle();
			Recreate();
		}
		else
		{
			assert(false);
		}
	}

	/// Do NOT call AdvanceFrame() here: the next frame acquires its own image at the start of the
	/// frame (see RHISwapchain::AdvanceFrame). Acquiring twice per frame would leak a presented
	/// image every frame and eventually starve the swapchain.
}

VulkanSwapchain::~VulkanSwapchain()
{
	/// Nothing may still be referencing the presentable images or the swapchain itself.
	GetDevice().WaitIdle();

	/// Presentable images are owned by the swapchain and are destroyed by vkDestroySwapchainKHR.
	/// Detach the handles first, otherwise ~VulkanTexture (VkHwResource<vk::Image>) calls
	/// vkDestroyImage on them, which is undefined behaviour.
	for (auto& BackBuffer : BackBuffers)
	{
		static_cast<VulkanTexture*>(BackBuffer.get())->GetNative() = nullptr;
	}
	BackBuffers.clear();

	/// The swapchain must be destroyed before the surface it was created from.
	VkHwResource::Destroy();

	Surface.reset();
}
