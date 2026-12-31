#pragma once

#include "Core/Name.h"

enum class EImWidgetState : uint8_t
{
	Normal,
	Sunken
};

template<class T>
class ImWidget
{
public:
	virtual void Draw(struct ImDrawList&) = 0;

	inline T& SetLabel(Name&& InLabel) { Label = std::move(InLabel); return Cast<T>(*this); }

	inline T& SetName(Name&& InName) { Alias = std::move(InName); return Cast<T>(*this); }
	inline const Name& GetName() { return Alias; }

	inline T& SetVisible(bool InVisible) { Visible = InVisible; return Cast<T>(*this); }
	inline bool IsVisible() const { return Visible; }

	inline T& SetState(EImWidgetState InState) { State = InState; return Cast<T>(*this); }
	inline EImWidgetState GetState() const { return State; }
private:
	Name Alias;
	Name Label;

	bool Visible = true;
	EImWidgetState State = EImWidgetState::Normal;
};