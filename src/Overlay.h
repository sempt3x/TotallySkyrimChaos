#pragma once

namespace Chaos::Overlay
{
	// Hooks IDXGISwapChain::Present of the game's swap chain and draws the HUD with Dear ImGui.
	// Call once after the game data is loaded (the renderer exists by then).
	bool Install();
}
