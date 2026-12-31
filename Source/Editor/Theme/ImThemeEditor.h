#pragma once

struct ImTheme;

/// Window that exposes every style and palette value stored in an ImTheme. The values are edited
/// in place on the theme asset; the caller is responsible for re-applying the theme afterwards.
class ImThemeEditor
{
public:
	/// Draws the editor window. Returns true if any value was changed this frame.
	bool Draw(ImTheme& Theme, bool* bOpen = nullptr);
};
