#include "GameApplication.h"
#include "resource.h"
#include "Engine.h"

GameApplication::GameApplication()
{
	IconID = IconMario;
}

LRESULT GameApplication::MsgProc(HWND hWnd, uint32_t msg, WPARAM wParam, LPARAM lParam)
{
	assert(Timer);

	HandleWindowMessage(msg, wParam, lParam);

	Engine::Instance().HandleInput(msg, wParam, lParam);

	return ::DefWindowProc(hWnd, msg, wParam, lParam);
}

void GameApplication::RenderToWindow()
{
	if (!bInited)
	{
		Engine::Instance().Init(hWnd, Width, Height);
		bInited = true;
	}

	Engine::Instance().Update(Timer->GetDeltaTime(), Timer->GetTotalTime());

	Engine::Instance().RenderScene();
}

void GameApplication::ResizeWindow(uint32_t width, uint32_t height)
{
	Engine::Instance().Resize(width, height);
}

void GameApplication::InitRenderer()
{
}
