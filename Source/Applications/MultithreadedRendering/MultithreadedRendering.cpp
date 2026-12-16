#include "MultithreadedRendering.h"
#include "Colorful/Public/ImGUI.h"

static std::mutex s_Mutex;

void MultithreadedRendering::RenderThreadFunc(Scene::eDrawType drawType)
{
	assert(drawType < Scene::eTypeCount);

	SceneInstance.DrawByPart(Camera, WindowSize.first, WindowSize.second, drawType, Context[drawType]);

	Context[drawType].FinishCommandList(true, CommandList[drawType]);
}

void MultithreadedRendering::PrepareScene()
{
	SceneInstance.Initialize();

	AutoFocus(SceneInstance.SquidRoom, 0.3f);

	TaskScheduler::Instance().Initialize(Scene::eTypeCount);

	for (uint32_t i = 0U; i < Scene::eTypeCount; ++i)
	{
		Context[i].CreateAsDeferredContext();
	}
}

void MultithreadedRendering::RenderScene()
{
	if (RenderingMode == eSingelThread)
	{
		SceneInstance.Draw(Camera, WindowSize.first, WindowSize.second);
	}
	else if (RenderingMode == eMultiThreadByScene)
	{
	for (uint32_t i = 0U; i < Scene::eTypeCount; ++i)
		{
			TaskScheduler::Instance().AddTask([=] {
		RenderThreadFunc((Scene::eDrawType)i);
			});
		}

		TaskScheduler::Instance().WaitUntilDone();

	for (uint32_t i = 0U; i < Scene::eTypeCount; ++i)
		{
			REngine::Instance().ExecuteCommandList(true, CommandList[i]);
			CommandList[i].Release();
		}

		REngine::Instance().ResetDefaultRenderSurfaces(Color::DarkBlue, nullptr, false);
	}

	ImGui::Text("FPS: %.2f", FPS);
	ImGui::Combo("RenderingMode", &RenderingMode, "SingleThread\0Multithread");
}
