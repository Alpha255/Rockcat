#pragma once

#include "Core/Definitions.h"
#include "Core/Name.h"

class ImGuiWidget
{
public:
	ImGuiWidget(Name&& InName, const ImGuiWidget* Parent = nullptr)
		: WidgetName(std::move(InName))
		, Parent(Parent)
	{
	}

	virtual ~ImGuiWidget() = default;

	const Name& GetName() const { return WidgetName; }
	void SetName(Name&& InName) { WidgetName = std::move(InName); }

	virtual void Draw() = 0;
private:
	const ImGuiWidget* Parent;
	Name WidgetName;
};
