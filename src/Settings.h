#pragma once

namespace Settings
{
	inline bool  bEnabled = true;
	inline float fMinHeight = 20.0F;            // lowest the measured height may go (game units)
	inline float fHeightBuffer = 4.0F;          // headroom added above the highest of HEAD / Pelvis
	inline float fHeightDiffThreshold = 5.0F;   // ignore height changes smaller than this (stops jitter)

	// Reads DynamicHeight.ini next to the DLL
	void Load();
}
