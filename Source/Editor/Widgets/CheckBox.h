#pragma once

#include "Widget.h"

class ImCheckBox : public ImWidget<ImCheckBox>
{
public:
	void Draw(struct ImDrawList& DrawList) override;

	inline bool IsChecked() const { return GetState() == EImWidgetState::Sunken; }
	inline ImCheckBox& SetChecked(bool InChecked)
	{
		return SetState(InChecked ? EImWidgetState::Sunken : EImWidgetState::Normal);
	}

	ImCheckBox& SetSize(uint32_t InSize);
private:
	uint32_t Size = 0;
};