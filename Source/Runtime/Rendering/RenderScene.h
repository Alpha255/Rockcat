#pragma once

#include "Rendering/MeshDrawCommand.h"

class RenderScene
{
public:
	RenderScene(const class Scene& InScene);

	const class Scene& GetScene() const { return SceneRef; }
private:

	const class Scene& SceneRef;
};
