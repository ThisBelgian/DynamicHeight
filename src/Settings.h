#pragma once

namespace Settings
{
	// Defaults (same as Uneducated Shooter)
	constexpr bool  kDefaultEnabled = true;
	constexpr float kDefaultMinHeight = 20.0F;           // lowest the measured height may go (game units)
	constexpr float kDefaultHeightBuffer = 4.0F;         // headroom added above the highest of HEAD / Pelvis
	constexpr float kDefaultHeightDiffThreshold = 5.0F;  // ignore height changes smaller than this (stops jitter)
	constexpr float kDefaultStandingRatio = 0.85F;       // measured/standing ratio at or above this counts as standing

	inline bool  bEnabled = kDefaultEnabled;
	inline float fMinHeight = kDefaultMinHeight;
	inline float fHeightBuffer = kDefaultHeightBuffer;
	inline float fHeightDiffThreshold = kDefaultHeightDiffThreshold;
	inline float fStandingRatio = kDefaultStandingRatio;

	// Reads DynamicHeight.ini next to the DLL
	void Load();
}
