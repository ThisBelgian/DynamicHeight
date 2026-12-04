#pragma once

// Dynamic Height
// --------------
// Standalone rebuild of the "Dynamic Height" feature from Uneducated Shooter
// (collision_height.cpp), without leaning, inertia or the camera changes.
//
// Vanilla Fallout 4 keeps the player's collision at standing height while
// crouched. This plugin:
//
//   * every frame (main thread) measures how tall the player really is, from the
//     third-person skeleton that the vanilla animations drive: the highest of the
//     HEAD and Pelvis bones, plus a small buffer, above the player's feet. That is
//     compared with the skeleton's standing bounding box (BBX) to get a ratio,
//     clamped to 0.6 - 1.4.
//
//   * every physics step (bhkCharacterController::IntegrateStepImpl, vfunc 0x3C)
//     eases the vertical scale of the player's collision shape toward that ratio
//     (at most 3x the step time per step, about 0.15 s from standing to crouched)
//     and shifts it down so the feet stay planted, then refreshes the shape's AABB.
//
// Differences from the original:
//   * the shape's own vanilla transform is captured first and used as the
//     baseline, instead of hard-coded values
//   * standing (measured height >= 0.85 of the bounding box) keeps the exact
//     vanilla collision, and it's never made taller than vanilla
//   * keeps a separate original function per controller vtable

namespace DynamicHeight
{
	// Main thread, once per frame (F4SE permanent task)
	void OnFrame();

	// Snap back to standing height (save loaded, 3D rebuilt, ...)
	void RequestReset();

	// Player pointer that is safe on OG, NG and AE
	RE::PlayerCharacter* GetPlayer();
}
