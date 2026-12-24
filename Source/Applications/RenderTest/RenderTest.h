#pragma once

#include "Application/PlatformApplication.h"
#include "Editor/AssetThumbnailProvider.h"
#include "Misc/MessageHandler.h"

#include "RHI/Vulkan/VulkanImGuiRenderer.h"

#include <filesystem>
#include <unordered_map>

class RenderTest final : public PlatformApplication, public MessageHandler
{
public:
	RenderTest() = default;
	~RenderTest() override;

	void Initialize() override final;
	void Render() override final;
	void Finalize() override final;

	/// MessageHandler: relays the platform input to ImGui. Everything returns whether ImGui wants
	/// to capture the event, so the application can decide to act on it as well.
	bool OnKeyDown(const KeyEvent& Event, const KeyModifiers& Modifiers) override final;
	bool OnKeyUp(const KeyEvent& Event, const KeyModifiers& Modifiers) override final;
	bool OnKeyChar(const char Character) override final;

	bool OnMouseButtonDown(const EMouseButton Button, const Math::Vector2& CursorPos) override final;
	bool OnMouseButtonUp(const EMouseButton Button) override final;
	bool OnMouseMove(const Math::Vector2& CursorPos) override final;
	bool OnMouseWheel(const float WheelDelta, const Math::Vector2& CursorPos) override final;

protected:
private:
	/// Minimal renderable skeleton:
	///   acquire back buffer -> clear -> ui draw commands -> present
	/// Deliberately does not go through the Scene renderers.
	void DrawFrame();

	void InitializeImGui();
	bool CreateViewportToolIconAtlas();
	AssetThumbnail LoadAssetThumbnail(const std::filesystem::path& Path);

	/// Keeps the frame buffer at the client area of the window (both are device pixels for a per
	/// monitor DPI aware process) and the UI density in sync with the monitor: fonts and style are
	/// rebuilt whenever the scale moves, see ImGuiConfiguration::SetDisplayScale().
	void UpdateDisplay();

	class RHIDevice& GetRenderDevice() const;

	/// Owns the window and the Vulkan objects this test renders through. The window is created by
	/// Application::Initialize() and shared with the base class.
	std::shared_ptr<class Window> MainWindow;
	std::unique_ptr<class RHIDevice> RenderDevice;
	std::unique_ptr<class RHIViewportClient> ViewportClient;

	std::shared_ptr<class Scene> ScenePtr;
	std::shared_ptr<class SceneView> SceneViewPtr;
	std::shared_ptr<class RHISceneViewport> SceneViewport;
	RHITexturePtr ViewportToolIconAtlas;

	struct CachedAssetThumbnail
	{
		RHITexturePtr Texture;
		uint64_t TextureId = 0u;
		float AspectRatio = 1.0f;
		uint32_t Width = 0u;
		uint32_t Height = 0u;
	};
	std::unordered_map<std::filesystem::path, CachedAssetThumbnail> AssetThumbnails;
	uint64_t NextAssetThumbnailTextureId = 0x425448554D000000ull;

	/// UI density (device pixels per logical pixel) the ImGui atlas and style were last built for;
	/// UpdateDisplay() acts on the difference.
	float DisplayScale = 0.0f;

	/// Owns the ImGui context (its constructor creates it) and loads the fonts and the theme.
	std::unique_ptr<class ImGuiEditor> Editor;

	VulkanImGuiRenderer ImGuiRenderer;
};
