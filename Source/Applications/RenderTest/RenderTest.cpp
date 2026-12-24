#include "Applications/RenderTest/RenderTest.h"
//#include "Application/ApplicationManager.h"
#include "Scene/Scene.h"
#include "Scene/SceneView.h"
#include "Editor/ImGuiEditor.h"
#include "Editor/Icons/ViewportToolAtlas.h"
#include "Misc/Paths.h"
#include "Rendering/RHI/RHIDevice.h"
#include "Rendering/RHI/RHISwapchain.h"
#include "Rendering/RHI/RHICommandListContext.h"
#include "RHI/Vulkan/VulkanSwapchain.h"
#include "RHI/Vulkan/VulkanDevice.h"
#include "RHI/Vulkan/VulkanSceneViewport.h"
#include "Rendering/GraphicsSettings.h"
#include "Rendering/RHI/RHISceneViewport.h"
#include <imgui/imgui.h>
#include "Core/SpdLogging.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <vector>

//#include "Rendering/RenderGraph/RenderGraph.h"

//#include "Asset/GlobalShaders.h"
#include "Scene/Components/TransformComponent.h"

//#include "Asset/ShaderPermutation.h"
#include "Core/Name.h"
#include "Async/Task.h"
#include "Application/ApplicationSettings.h"
#include "stb/stb_image.h"

//class TestPemutation1 : public ShaderDefineInt32<0, 1, 2, 3>
//{
//};
//
//class TestPemutation2 : public ShaderDefineBool
//{
//};
//
//class Permutation : public ShaderVariants<TestPemutation1, TestPemutation2>
//{
//};

namespace
{
	stbi_uc* DownscaleThumbnailRGBA(const stbi_uc* Pixels, int Width, int Height, int MaxSize, int& OutWidth, int& OutHeight)
	{
		const int Decimation = std::max(1, (std::max(Width, Height) + MaxSize - 1) / MaxSize);
		OutWidth = std::max(1, Width / Decimation);
		OutHeight = std::max(1, Height / Decimation);
		const size_t OutputSize = static_cast<size_t>(OutWidth) * static_cast<size_t>(OutHeight) * 4u;
		stbi_uc* Result = static_cast<stbi_uc*>(std::malloc(OutputSize));
		if (!Result)
		{
			return nullptr;
		}

		for (int Y = 0; Y < OutHeight; ++Y)
		{
			const int SourceY0 = Y * Decimation;
			const int SourceY1 = std::min(Height, SourceY0 + Decimation);
			for (int X = 0; X < OutWidth; ++X)
			{
				const int SourceX0 = X * Decimation;
				const int SourceX1 = std::min(Width, SourceX0 + Decimation);
				uint32_t Sum[4]{};
				uint32_t Count = 0u;
				for (int SourceY = SourceY0; SourceY < SourceY1; ++SourceY)
				{
					const stbi_uc* Row = Pixels + (static_cast<size_t>(SourceY) * static_cast<size_t>(Width) + static_cast<size_t>(SourceX0)) * 4u;
					for (int SourceX = SourceX0; SourceX < SourceX1; ++SourceX, Row += 4)
					{
						Sum[0] += Row[0];
						Sum[1] += Row[1];
						Sum[2] += Row[2];
						Sum[3] += Row[3];
						++Count;
					}
				}

				stbi_uc* Target = Result + (static_cast<size_t>(Y) * static_cast<size_t>(OutWidth) + static_cast<size_t>(X)) * 4u;
				for (int Channel = 0; Channel < 4; ++Channel)
				{
					Target[Channel] = static_cast<stbi_uc>((Sum[Channel] + Count / 2u) / Count);
				}
			}
		}

		return Result;
	}

	/// Validation hook: a single-monitor dev machine cannot change the OS scaling between runs, so
	/// the density the whole pipeline (swapchain, font atlas, style) is driven with can be forced
	/// through the environment. Empty or out-of-range values keep the real monitor DPI.
	float QueryDisplayScale(float RealScale)
	{
		static const float Override = []
		{
			if (const char* Value = std::getenv("RENDERTEST_DPI_SCALE"))
			{
				const float Parsed = std::strtof(Value, nullptr);
				if (Parsed > 0.25f && Parsed <= 8.0f)
				{
					return Parsed;
				}
			}

			return 0.0f;
		}();

		return Override > 0.0f ? Override : RealScale;
	}

	/// EKeyboardKey -> ImGuiKey. EKeyboardKey spells the alphanumeric and function keys with their
	/// (uppercase) ASCII/ordinal code and ImGuiKey lays them out contiguously in the same order, so
	/// those ranges are derived arithmetically and only the named keys need an explicit mapping.
	ImGuiKey ToImGuiKey(EKeyboardKey Key)
	{
		switch (Key)
		{
		case EKeyboardKey::Tab:        return ImGuiKey_Tab;
		case EKeyboardKey::Left:       return ImGuiKey_LeftArrow;
		case EKeyboardKey::Right:      return ImGuiKey_RightArrow;
		case EKeyboardKey::Up:         return ImGuiKey_UpArrow;
		case EKeyboardKey::Down:       return ImGuiKey_DownArrow;
		case EKeyboardKey::PageUp:     return ImGuiKey_PageUp;
		case EKeyboardKey::PageDown:   return ImGuiKey_PageDown;
		case EKeyboardKey::Home:       return ImGuiKey_Home;
		case EKeyboardKey::End:        return ImGuiKey_End;
		case EKeyboardKey::Insert:     return ImGuiKey_Insert;
		case EKeyboardKey::Delete:     return ImGuiKey_Delete;
		case EKeyboardKey::Backspace:  return ImGuiKey_Backspace;
		case EKeyboardKey::Space:      return ImGuiKey_Space;
		case EKeyboardKey::Enter:      return ImGuiKey_Enter;
		case EKeyboardKey::Esc:        return ImGuiKey_Escape;
		case EKeyboardKey::LeftCtrl:   return ImGuiKey_LeftCtrl;
		case EKeyboardKey::LeftShift:  return ImGuiKey_LeftShift;
		case EKeyboardKey::LeftAlt:    return ImGuiKey_LeftAlt;
		case EKeyboardKey::RightCtrl:  return ImGuiKey_RightCtrl;
		case EKeyboardKey::RightShift: return ImGuiKey_RightShift;
		case EKeyboardKey::RightAlt:   return ImGuiKey_RightAlt;
		case EKeyboardKey::LeftMenu:   return ImGuiKey_Menu;
		case EKeyboardKey::RightMenu:  return ImGuiKey_Menu;
		case EKeyboardKey::CapsLock:   return ImGuiKey_CapsLock;
		default: break;
		}

		const auto Code = static_cast<uint8_t>(Key);

		if (Code >= static_cast<uint8_t>(EKeyboardKey::Num0) && Code <= static_cast<uint8_t>(EKeyboardKey::Num9))
		{
			return static_cast<ImGuiKey>(ImGuiKey_0 + (Code - static_cast<uint8_t>(EKeyboardKey::Num0)));
		}

		if (Code >= static_cast<uint8_t>(EKeyboardKey::A) && Code <= static_cast<uint8_t>(EKeyboardKey::Z))
		{
			return static_cast<ImGuiKey>(ImGuiKey_A + (Code - static_cast<uint8_t>(EKeyboardKey::A)));
		}

		if (Code >= static_cast<uint8_t>(EKeyboardKey::F1) && Code <= static_cast<uint8_t>(EKeyboardKey::F12))
		{
			return static_cast<ImGuiKey>(ImGuiKey_F1 + (Code - static_cast<uint8_t>(EKeyboardKey::F1)));
		}

		return ImGuiKey_None;
	}

	/// -1 for the buttons ImGui does not track.
	int ToImGuiMouseButton(EMouseButton Button)
	{
		switch (Button)
		{
		case EMouseButton::Left:   return 0;
		case EMouseButton::Right:  return 1;
		case EMouseButton::Middle: return 2;
		default:                   return -1;
		}
	}
}

RenderTest::~RenderTest() = default;

RHIDevice& RenderTest::GetRenderDevice() const
{
	assert(RenderDevice);
	return *RenderDevice;
}

void RenderTest::Initialize()
{
	Application::Initialize();

	MainWindow = GetMainWindow();
	if (!MainWindow)
	{
		LOG_ERROR(LogDefault, "RenderTest: failed to create the main window, rendering stays disabled.");
		return;
	}

	auto TaskA = std::make_shared<TFTask>("TaskA", []() {
		LOG_INFO(LogDefault, "TaskA");
	});

	auto TaskB = TFTask::Launch("TaskB", []() {
		LOG_INFO(LogDefault, "TaskB");
	}, {TaskA.get()});

	auto TaskC = std::make_shared<TFTask>("TaskC", []() {
		LOG_INFO(LogDefault, "TaskC");
	});

	auto TaskD = std::make_shared<TFTask>("TaskD", []() {
		LOG_INFO(LogDefault, "TaskD");
	}, ETFTaskThread::WorkerThread, ETFTaskPriority::High);

	TaskC->AddPrerequisite(*TaskB);
	TaskC->AddPrerequisite(*TaskD);
	TaskC->Trigger();
	TaskD->Trigger();

	//TaskA->Wait();
	//TaskB->Wait();
	//TaskC->Wait();
	//TaskD->Wait();

	auto GetState = [](std::shared_ptr<TFTask>& Task) {
		return Task->IsCompleted() ? "Completed" : "Uncompleted";
	};

	LOG_INFO(LogDefault, "TaskA is {}, TaskB is {}, TaskC is {}, TaskD is {}", GetState(TaskA), GetState(TaskB), GetState(TaskC), GetState(TaskD));

	TaskD->Wait();

	//ScenePtr = Scene::Load(Paths::ScenePath() / "RenderTest.json");

	//ScenePtr->AddEntity(EntityID::NullIndex, "entity0");
	//ScenePtr->AddEntity(EntityID::NullIndex, "entity1");

	//auto Entity0 = ScenePtr->GetEntity("entity0");
	//auto Entity1 = ScenePtr->GetEntity("entity1");

	//auto Trans0 = Entity0->AddComponent<TransformComponent>();
	//auto Trans1 = Entity1->AddComponent<TransformComponent>();

	//Trans0->SetTranslation(1, 1, 1);
	//Trans1->SetTranslation(2, 2, 2);

	//ScenePtr->Save(true);

	//ScenePtr->AddView<PlanarSceneView>();
	//View = std::make_shared<PlanarView>();
	//View->SetCamera(&ScenePtr->GetMainCamera());
	//View->SetViewport(RHIViewport(MainWindow->GetWidth(), MainWindow->GetHeight()));
	//View->SetScissorRect(RHIScissorRect(MainWindow->GetWidth(), MainWindow->GetHeight()));

	//RenderGraph = RenderGraph::Create(GetRenderSettings(), *View);

	RenderDevice = std::make_unique<VulkanDevice>();
	ViewportClient = std::make_unique<RHIViewportClient>(*RenderDevice, *MainWindow, GraphicsSettings{});
	SceneViewport = std::make_shared<VulkanSceneViewport>(*static_cast<VulkanDevice*>(RenderDevice.get()));

	InitializeImGui();
}

void RenderTest::InitializeImGui()
{
	if (!MainWindow || !ViewportClient || !ViewportClient->GetSwapchain())
	{
		LOG_ERROR(LogDefault, "RenderTest: no window or swapchain, the editor UI stays disabled.");
		return;
	}

	auto Swapchain = static_cast<const VulkanSwapchain*>(ViewportClient->GetSwapchain());

	const uint64_t ToolIconTexture = CreateViewportToolIconAtlas() ? ViewportToolIcons::AtlasTextureId : 0u;

	/// ImGuiEditor owns the context: its constructor creates it and loads the fonts and the theme
	/// out of Assets/Configs/EditorSettings.json. Creating a context here as well would just orphan
	/// it and leave the renderer sampling an empty atlas.
	Editor = std::make_unique<ImGuiEditor>(
		MainWindow->GetWidth(),
		MainWindow->GetHeight(),
		SceneViewport,
		ToolIconTexture,
		[this](const std::filesystem::path& Path)
		{
			return LoadAssetThumbnail(Path);
		});

	IMGUI_CHECKVERSION();

	ImGuiIO& IO = ImGui::GetIO();
	IO.DisplaySize = ImVec2(static_cast<float>(MainWindow->GetWidth()), static_cast<float>(MainWindow->GetHeight()));
	IO.DeltaTime = 1.0f / 60.0f;

	/// Right away rather than waiting for UpdateDisplay(): this is what rasterizes the glyphs at the
	/// density they will be drawn at, and the renderer below picks that atlas up for good.
	DisplayScale = QueryDisplayScale(MainWindow->GetDpiScale());
	Editor->SetDisplayScale(DisplayScale);
	IO.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);

	/// Nothing ever populated MessageHandlers before, so without this every input event was
	/// dispatched into the void and the UI could never be interacted with.
	AddMessageHandler(this);

	if (!ImGuiRenderer.Init(GetRenderDevice(), Swapchain->GetColorFormat()))
	{
		LOG_ERROR(LogDefault, "RenderTest: failed to initialize the Vulkan ImGui renderer, the UI stays disabled.");
	}
	else if (ViewportToolIconAtlas)
	{
		ImGuiRenderer.SetExternalTexture(ViewportToolIcons::AtlasTextureId, ViewportToolIconAtlas.get());
	}
}

bool RenderTest::CreateViewportToolIconAtlas()
{
	if (ViewportToolIconAtlas)
	{
		return true;
	}

	const std::filesystem::path Path = Paths::AssetPath() / ViewportToolIcons::AtlasRelativePath;
	int Width = 0;
	int Height = 0;
	int Channels = 0;
	stbi_uc* Pixels = stbi_load(Path.string().c_str(), &Width, &Height, &Channels, STBI_rgb_alpha);
	if (!Pixels)
	{
		LOG_WARNING(
			LogDefault,
			"RenderTest: failed to load viewport tool icon atlas \"{}\": {}",
			Path.string(),
			stbi_failure_reason());
		return false;
	}

	RHITextureDesc Desc = RHITextureDesc::Create2D(
		static_cast<uint32_t>(Width),
		static_cast<uint32_t>(Height),
		ERHIFormat::RGBA8_UNorm,
		ERHIBufferUsageFlags::ShaderResource);
	Desc.SetPermanentState(ERHIResourceState::ShaderResource)
		.SetBulkData(static_cast<size_t>(Width) * static_cast<size_t>(Height) * 4u, Pixels)
		.SetName("ViewportToolIconAtlas");

	ViewportToolIconAtlas = GetRenderDevice().CreateTexture(Desc);
	stbi_image_free(Pixels);
	if (!ViewportToolIconAtlas)
	{
		LOG_WARNING(LogDefault, "RenderTest: failed to create the viewport tool icon atlas texture.");
		return false;
	}

	GetRenderDevice().WaitIdle();
	return true;
}

AssetThumbnail RenderTest::LoadAssetThumbnail(const std::filesystem::path& Path)
{
	const auto Cached = AssetThumbnails.find(Path);
	if (Cached != AssetThumbnails.end())
	{
		if (!Cached->second.Texture)
		{
			return {};
		}
		return AssetThumbnail{ Cached->second.TextureId, Cached->second.AspectRatio, Cached->second.Width, Cached->second.Height };
	}

	if (!ImGuiRenderer.IsInitialized())
	{
		return {};
	}

	std::ifstream File(Path, std::ios::binary | std::ios::ate);
	const std::streamoff FileSize = File ? static_cast<std::streamoff>(File.tellg()) : std::streamoff(0);
	if (!File || FileSize <= 0 || FileSize > static_cast<std::streamoff>(std::numeric_limits<int>::max()))
	{
		AssetThumbnails.emplace(Path, CachedAssetThumbnail{});
		return {};
	}

	std::vector<stbi_uc> FileData(static_cast<size_t>(FileSize));
	File.seekg(0, std::ios::beg);
	if (!File.read(reinterpret_cast<char*>(FileData.data()), static_cast<std::streamsize>(FileData.size())))
	{
		AssetThumbnails.emplace(Path, CachedAssetThumbnail{});
		return {};
	}

	int Width = 0;
	int Height = 0;
	int Channels = 0;
	stbi_uc* Pixels = stbi_load_from_memory(
		FileData.data(),
		static_cast<int>(FileData.size()),
		&Width,
		&Height,
		&Channels,
		STBI_rgb_alpha);
	if (!Pixels || Width <= 0 || Height <= 0)
	{
		if (Pixels)
		{
			stbi_image_free(Pixels);
		}
		AssetThumbnails.emplace(Path, CachedAssetThumbnail{});
		return {};
	}

	int ThumbnailWidth = 0;
	int ThumbnailHeight = 0;
	stbi_uc* ReducedPixels = DownscaleThumbnailRGBA(Pixels, Width, Height, 256, ThumbnailWidth, ThumbnailHeight);
	stbi_image_free(Pixels);
	if (!ReducedPixels)
	{
		AssetThumbnails.emplace(Path, CachedAssetThumbnail{});
		return {};
	}

	RHITextureDesc Desc = RHITextureDesc::Create2D(
		static_cast<uint32_t>(ThumbnailWidth),
		static_cast<uint32_t>(ThumbnailHeight),
		ERHIFormat::RGBA8_UNorm,
		ERHIBufferUsageFlags::ShaderResource);
	Desc.SetPermanentState(ERHIResourceState::ShaderResource)
		.SetBulkData(static_cast<size_t>(ThumbnailWidth) * static_cast<size_t>(ThumbnailHeight) * 4u, ReducedPixels)
		.SetName("AssetThumbnail");

	RHITexturePtr Texture = GetRenderDevice().CreateTexture(Desc);
	std::free(ReducedPixels);
	if (!Texture)
	{
		AssetThumbnails.emplace(Path, CachedAssetThumbnail{});
		return {};
	}

	CachedAssetThumbnail& Thumbnail = AssetThumbnails[Path];
	Thumbnail.Texture = std::move(Texture);
	Thumbnail.TextureId = NextAssetThumbnailTextureId++;
	Thumbnail.AspectRatio = static_cast<float>(ThumbnailWidth) / static_cast<float>(ThumbnailHeight);
	Thumbnail.Width = static_cast<uint32_t>(Width);
	Thumbnail.Height = static_cast<uint32_t>(Height);
	ImGuiRenderer.SetExternalTexture(Thumbnail.TextureId, Thumbnail.Texture.get());
	return AssetThumbnail{ Thumbnail.TextureId, Thumbnail.AspectRatio, Thumbnail.Width, Thumbnail.Height };
}

void RenderTest::UpdateDisplay()
{
	if (!MainWindow || !ViewportClient)
	{
		return;
	}

	auto Swapchain = ViewportClient->GetSwapchain();
	if (!Swapchain)
	{
		return;
	}

	const float DpiScale = QueryDisplayScale(MainWindow->GetDpiScale());
	const uint32_t Width = MainWindow->GetWidth();
	const uint32_t Height = MainWindow->GetHeight();

	if (ImGui::GetCurrentContext() && Width != 0u && Height != 0u)
	{
		ImGuiIO& IO = ImGui::GetIO();
		/// Win32 hands the client area over in device pixels once the process is per monitor DPI
		/// aware, and the swap chain has to match that 1:1. The density only shows up in the font
		/// atlas and the style (see SetDisplayScale below), never as a factor on these sizes.
		IO.DisplaySize = ImVec2(static_cast<float>(Width), static_cast<float>(Height));
		IO.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);
	}

	/// The swap chain mirrors the client area in device pixels; a per monitor DPI aware window
	/// reports exactly those through WM_SIZE. Rebuilding it invalidates the images the UI renderer
	/// cached views for, so those have to go first - Vulkan insists a view dies before the image it
	/// came from.
	if (Width != 0u && Height != 0u)
	{
		if (Swapchain->GetWidth() != Width || Swapchain->GetHeight() != Height)
		{
			LOG_INFO(LogDefault, "DPI: rebuilding swapchain {}x{} -> {}x{} (window {}x{} logical, scale {:.2f})",
				Swapchain->GetWidth(), Swapchain->GetHeight(),
				Width, Height, Width, Height, DpiScale);

			ImGuiRenderer.InvalidateBackBufferCache();
			Swapchain->Resize(Width, Height);
		}
	}

	if (Editor && Editor->SetDisplayScale(DpiScale))
	{
		/// Only now does the atlas also exist at its new size on the GPU.
		LOG_INFO(LogDefault, "DPI: rebuilt font atlas and style for scale {:.2f}", DpiScale);
		if (ImGuiRenderer.IsInitialized())
		{
			ImGuiRenderer.RebuildFontAtlas(GetRenderDevice());
		}
	}
}

void RenderTest::DrawFrame()
{
	if (!MainWindow || !ViewportClient || !RenderDevice)
	{
		return;
	}

	UpdateDisplay();

	auto Swapchain = ViewportClient->GetSwapchain();
	if (!Swapchain)
	{
		return;
	}

	Swapchain->AdvanceFrame();

	auto CommandListContext = GetRenderDevice().GetImmediateCommandListContext(ERHIDeviceQueue::Graphics);
	auto CommandBuffer = CommandListContext->GetGraphicsCommandBuffer();

	CommandBuffer->ClearColorTexture(Swapchain->GetBackBuffer(), Math::Color(0.12f, 0.12f, 0.14f, 1.0f));

	if (Editor && ImGuiRenderer.IsInitialized())
	{
		ImGui::NewFrame();
		Editor->Draw();

		if (SceneViewport)
		{
			SceneViewport->Render(CommandBuffer);
			if (const RHITexture* ColorTexture = SceneViewport->GetColorTexture())
			{
				ImGuiRenderer.SetExternalTexture(SceneViewport->GetImGuiTextureId(), ColorTexture);
			}
		}

		/// ImGui::Render() only produces the draw data, this is what records it into the command
		/// buffer. It draws over the colour ClearColorTexture() just wrote and leaves the back
		/// buffer in the layout TransitionToPresent() expects.
		ImGui::Render();
		ImGuiRenderer.RenderDrawData(CommandBuffer, Swapchain->GetBackBuffer());

		/// Validation output at 1 Hz: the invariant to hold is swapchain == window * scale while
		/// the draw data keeps flowing; a zeroed or frozen draw data line means the UI is not
		/// submitting anything.
		static auto LastStatus = std::chrono::steady_clock::now();
		if (std::chrono::steady_clock::now() - LastStatus > std::chrono::seconds(1))
		{
			LastStatus += std::chrono::seconds(1);

			const ImDrawData* DrawData = ImGui::GetDrawData();
			LOG_INFO(LogDefault,
				"DPI: window {}x{} device px @ {:.2f}, swapchain {}x{}, ImGui display {}x{}, draw {} vtx / {} idx",
		MainWindow->GetWidth(), MainWindow->GetHeight(), DisplayScale,
				Swapchain->GetWidth(), Swapchain->GetHeight(),
				ImGui::GetIO().DisplaySize.x, ImGui::GetIO().DisplaySize.y,
				DrawData ? DrawData->TotalVtxCount : 0, DrawData ? DrawData->TotalIdxCount : 0);
		}
	}

	Swapchain->TransitionToPresent(CommandBuffer);

	CommandListContext->SubmitGraphicsCommandBuffer();

	Swapchain->Present();
}

void RenderTest::Render()
{
	DrawFrame();
}

bool RenderTest::OnKeyDown(const KeyEvent& Event, const KeyModifiers& /* Modifiers */)
{
	if (!ImGui::GetCurrentContext())
	{
		return false;
	}

	/// ImGui derives io.KeyCtrl/Shift/Alt from the individual modifier key events, so the
	/// KeyModifiers carried by the event do not need to be forwarded separately.
	const ImGuiKey Key = ToImGuiKey(Event.Key);
	if (Key != ImGuiKey_None)
	{
		ImGui::GetIO().AddKeyEvent(Key, true);
	}

	return ImGui::GetIO().WantCaptureKeyboard;
}

bool RenderTest::OnKeyUp(const KeyEvent& Event, const KeyModifiers& /* Modifiers */)
{
	if (!ImGui::GetCurrentContext())
	{
		return false;
	}

	const ImGuiKey Key = ToImGuiKey(Event.Key);
	if (Key != ImGuiKey_None)
	{
		ImGui::GetIO().AddKeyEvent(Key, false);
	}

	return ImGui::GetIO().WantCaptureKeyboard;
}

bool RenderTest::OnKeyChar(const char Character)
{
	if (!ImGui::GetCurrentContext())
	{
		return false;
	}

	ImGui::GetIO().AddInputCharacter(static_cast<unsigned int>(static_cast<unsigned char>(Character)));

	return ImGui::GetIO().WantCaptureKeyboard;
}

bool RenderTest::OnMouseButtonDown(const EMouseButton Button, const Math::Vector2& CursorPos)
{
	if (!ImGui::GetCurrentContext())
	{
		return false;
	}

	ImGuiIO& IO = ImGui::GetIO();
	IO.AddMousePosEvent(CursorPos.x, CursorPos.y);

	const int MouseButton = ToImGuiMouseButton(Button);
	if (MouseButton >= 0)
	{
		IO.AddMouseButtonEvent(MouseButton, true);
	}

	return IO.WantCaptureMouse;
}

bool RenderTest::OnMouseButtonUp(const EMouseButton Button)
{
	if (!ImGui::GetCurrentContext())
	{
		return false;
	}

	const int MouseButton = ToImGuiMouseButton(Button);
	if (MouseButton >= 0)
	{
		ImGui::GetIO().AddMouseButtonEvent(MouseButton, false);
	}

	return ImGui::GetIO().WantCaptureMouse;
}

bool RenderTest::OnMouseMove(const Math::Vector2& CursorPos)
{
	if (!ImGui::GetCurrentContext())
	{
		return false;
	}

	ImGui::GetIO().AddMousePosEvent(CursorPos.x, CursorPos.y);

	return ImGui::GetIO().WantCaptureMouse;
}

bool RenderTest::OnMouseWheel(const float WheelDelta, const Math::Vector2& /* CursorPos */)
{
	if (!ImGui::GetCurrentContext())
	{
		return false;
	}

	ImGuiIO& IO = ImGui::GetIO();

	/// WindowsApplication normalizes the raw delta so one notch of the wheel is 1.0f, which is what
	/// ImGui expects. Do not also enqueue a mouse-position event here: ImGui's input trickling treats
	/// a position change as the end of the current input batch, which can defer the following wheel
	/// event every frame while the cursor is over a scrollable list.
	IO.AddMouseWheelEvent(0.0f, WheelDelta);

	return IO.WantCaptureMouse;
}

void RenderTest::Finalize()
{
	RemoveMessageHandler(this);

	/// Has to happen while the device is still alive.
	ImGuiRenderer.Shutdown();
	ViewportToolIconAtlas.reset();
	AssetThumbnails.clear();

	Editor.reset();

	SceneViewport.reset();

	if (ImGui::GetCurrentContext())
	{
		ImGui::DestroyContext();
	}

	ViewportClient.reset();
	RenderDevice.reset();

	Application::Finalize();
}

REGISTER_APPLICATION(RenderTest);
