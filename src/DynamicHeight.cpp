#include "DynamicHeight.h"
#include "Settings.h"

namespace DynamicHeight
{
	namespace
	{
		// Values recovered from Uneducated Shooter
		constexpr float kMinRatio = 0.6F;
		constexpr float kMaxRatio = 1.0F;            // never taller than vanilla
		constexpr float kSpeedPerSecond = 3.0F;        // max ratio change per second of physics time
		constexpr float kMaxStepTime = 0.1F;           // cap on a single physics step
		constexpr float kTranslationPerScale = 1.0F;   // Havok units of downward shift per unit of scale lost
		constexpr std::size_t kIntegrateStepImpl = 0x3C;

		// ---------- shared between main thread and physics step ----------
		std::atomic<float> g_targetRatio{ 1.0F };
		std::atomic<void*> g_playerController{ nullptr };
		std::atomic<bool>  g_snap{ true };

		// ---------- main thread only ----------
		bool                        g_heightInit = false;
		float                       g_storedHeight = 0.0F;
		RE::NiAVObject*             g_last3D = nullptr;
		RE::bhkCharacterController* g_lastController = nullptr;

		// Cached skeleton lookups. Held by reference so a
		// rebuilt skeleton can never reuse the old address and be mistaken for the
		// cached one. Allocated once and never destroyed, so nothing touches game
		// objects while the game is shutting down.
		struct SkeletonCache
		{
			RE::NiPointer<RE::NiAVObject> root;
			RE::NiPointer<RE::NiAVObject> head;
			RE::NiPointer<RE::NiAVObject> pelvis;
			RE::NiPointer<RE::BSBound>    bbx;

			void Clear()
			{
				root.reset();
				head.reset();
				pelvis.reset();
				bbx.reset();
			}
		};
		SkeletonCache& g_cache = *new SkeletonCache();

		// ---------- physics step only (player controller) ----------
		float              g_applied = 1.0F;
		RE::hknpShape*     g_shape = nullptr;   // shape the baseline belongs to
		float              g_baseTransZ = 0.0F;
		float              g_baseScaleZ = 1.0F;

		// ---------- hook table: one entry per controller vtable we patched ----------
		using IntegrateStep_t = bool (*)(RE::bhkCharacterController*, void*);

		struct HookEntry
		{
			std::atomic<std::uintptr_t> vtbl{ 0 };
			std::atomic<std::uintptr_t> original{ 0 };
		};
		std::array<HookEntry, 8> g_hooks;

		IntegrateStep_t FindOriginal(std::uintptr_t a_vtbl)
		{
			for (auto& e : g_hooks) {
				if (e.vtbl.load(std::memory_order_acquire) == a_vtbl) {
					return reinterpret_cast<IntegrateStep_t>(e.original.load(std::memory_order_relaxed));
				}
			}
			return nullptr;
		}

		// hknpCompoundShape::instances is private in CommonLibF4; its element
		// buffer pointer and count sit at the start of the member (0x60 / 0x68).
		RE::hknpShapeInstance* FirstInstance(RE::hknpShape* a_shape)
		{
			auto base = reinterpret_cast<std::byte*>(a_shape);
			auto data = *reinterpret_cast<RE::hknpShapeInstance**>(base + 0x60);
			auto size = *reinterpret_cast<std::int32_t*>(base + 0x68);
			return (data && size > 0) ? data : nullptr;
		}

		bool IsDynamicCompound(RE::hknpShape* a_shape)
		{
			static const std::uintptr_t vtbl = REL::Relocation<std::uintptr_t>{ RE::VTABLE::hknpDynamicCompoundShape[0] }.address();
			return a_shape && *reinterpret_cast<std::uintptr_t*>(a_shape) == vtbl;
		}

		// Runs inside the player's physics step, before the game moves the character
		void ApplyShape(RE::bhkCharacterController* a_controller)
		{
			const bool  snap = g_snap.load(std::memory_order_relaxed) && g_snap.exchange(false);
			const float target0 = g_targetRatio.load(std::memory_order_relaxed);

			// Standing and already at vanilla height: nothing to do
			if (!snap && target0 == 1.0F && g_applied == 1.0F) {
				return;
			}

			auto shape = a_controller->shapes[1].get();
			if (!IsDynamicCompound(shape)) {
				return;
			}
			auto inst = FirstInstance(shape);
			if (!inst) {
				return;
			}

			float& transZ = inst->m_transform.m_translation[2];
			float& scaleZ = inst->m_scale[2];

			// New shape: remember its vanilla transform as the baseline
			if (shape != g_shape) {
				g_shape = shape;
				g_baseTransZ = transZ;
				g_baseScaleZ = scaleZ;
				g_applied = 1.0F;
				REX::INFO("Player collision shape {:X}: vanilla translation.z {:.4f}, scale.z {:.4f}",
					reinterpret_cast<std::uintptr_t>(shape), transZ, scaleZ);
			}

			if (snap) {
				g_applied = 1.0F;
			}

			const float target = std::clamp(target0, kMinRatio, kMaxRatio);
			const float dt = std::clamp(*reinterpret_cast<const float*>(&a_controller->stepInfo.m_deltaTime), 0.0F, kMaxStepTime);
			const float maxStep = dt * kSpeedPerSecond;
			g_applied = std::clamp(g_applied + std::clamp(target - g_applied, -maxStep, maxStep), kMinRatio, kMaxRatio);

			const float newScale = g_baseScaleZ * g_applied;
			const float newTrans = g_baseTransZ + (newScale - g_baseScaleZ) * kTranslationPerScale;

			if (scaleZ != newScale || transZ != newTrans) {
				scaleZ = newScale;
				transZ = newTrans;
				static_cast<RE::hknpCompoundShape*>(shape)->UpdateAabb();
			}
		}

		bool IntegrateStepHook(RE::bhkCharacterController* a_controller, void* a_deferred)
		{
			const auto vtbl = *reinterpret_cast<std::uintptr_t*>(a_controller);
			const auto original = FindOriginal(vtbl);

			if (a_controller && a_controller == g_playerController.load(std::memory_order_acquire)) {
				ApplyShape(a_controller);
			}

			return original ? original(a_controller, a_deferred) : false;
		}

		// Patch the vtable of whatever controller class the player uses (once per class)
		void EnsureHooked(RE::bhkCharacterController* a_controller)
		{
			const auto vtbl = *reinterpret_cast<std::uintptr_t*>(a_controller);
			if (FindOriginal(vtbl)) {
				return;
			}
			const auto slot = vtbl + sizeof(void*) * kIntegrateStepImpl;
			const auto current = *reinterpret_cast<std::uintptr_t*>(slot);
			if (current == reinterpret_cast<std::uintptr_t>(&IntegrateStepHook)) {
				return;
			}
			for (auto& e : g_hooks) {
				if (e.vtbl.load(std::memory_order_relaxed) == 0) {
					e.original.store(current, std::memory_order_relaxed);
					e.vtbl.store(vtbl, std::memory_order_release);  // entry is ready before the patch goes live
					REL::Relocation<std::uintptr_t> rel{ vtbl };
					rel.write_vfunc(kIntegrateStepImpl, &IntegrateStepHook);
					REX::INFO("Hooked IntegrateStepImpl on controller vtable {:X}", vtbl);
					return;
				}
			}
			REX::ERROR("Hook table full, controller vtable {:X} not hooked", vtbl);
		}

		void Reset()
		{
			g_targetRatio.store(1.0F, std::memory_order_relaxed);
			g_heightInit = false;
			g_snap.store(true, std::memory_order_relaxed);
			if (g_cache.root) {
				g_cache.Clear();
			}
		}
	}

	void RequestReset()
	{
		Reset();
		g_last3D = nullptr;
	}

	RE::PlayerCharacter* GetPlayer()
	{
		// OG 1.10.163: use the player address hard-coded by F4SE 0.6.23 itself
		// (g_player, 0x05AA4388) rather than an Address Library ID we can't verify
		static const bool isOG = REX::FModule::IsRuntimeOG();
		if (isOG) {
			static REL::Relocation<RE::PlayerCharacter**> player{ REL::Offset(0x5AA4388) };
			return *player;
		}
		return RE::PlayerCharacter::GetSingleton();
	}

	// Sneaking, read from the actor's movement flags (ActorState::moveMode at
	// Actor+0x130, sneaking = 0x200, next to swimming = 0x400). Same layout on
	// OG, NG and AE, so it needs no game address.
	//
	// NG/AE: the game's own IsSneaking() decides (proven), and the flag is
	// cross-checked and logged on every change so the OG path can be confirmed.
	// OG:    the flag decides, since IsSneaking has no verified OG address.
	bool IsPlayerSneaking(RE::PlayerCharacter* a_player)
	{
		static const bool isOG = REX::FModule::IsRuntimeOG();
		const bool        flag = (static_cast<RE::ActorState*>(a_player)->moveMode & 0x200) != 0;
		if (isOG) {
			return flag;
		}

		const bool game = a_player->IsSneaking();

		// Diagnostic: find which ActorState bits track sneaking. On every change
		// of the game's IsSneaking, record the two ActorState flag words
		// (Actor+0x130 and +0x134) and narrow down the bits that are always set
		// while sneaking and always clear while standing.
		static int           lastGame = -1;
		static std::uint32_t sneakAnd[2] = { 0xFFFFFFFF, 0xFFFFFFFF };  // bits set in every sneaking sample
		static std::uint32_t standOr[2] = { 0, 0 };                     // bits set in any standing sample
		static int           samples = 0;
		if (lastGame != static_cast<int>(game)) {
			lastGame = static_cast<int>(game);
			const auto words = reinterpret_cast<const std::uint32_t*>(reinterpret_cast<const std::byte*>(static_cast<RE::ActorState*>(a_player)) + 0x8);
			for (int i = 0; i < 2; ++i) {
				if (game) {
					sneakAnd[i] &= words[i];
				} else {
					standOr[i] |= words[i];
				}
			}
			++samples;
			REX::INFO("Sneak check: IsSneaking={} words +130={:08X} +134={:08X} | sneak-only bits so far: +130={:08X} +134={:08X} ({} samples)",
				game, words[0], words[1], sneakAnd[0] & ~standOr[0], sneakAnd[1] & ~standOr[1], samples);
		}
		(void)flag;
		return game;
	}

	void OnFrame()
	{
		auto player = GetPlayer();
		if (!player) {
			return;
		}

		// Snap back when the player's 3D is rebuilt (load, race menu, power armor...)
		auto current3D = player->Get3D();
		if (current3D != g_last3D) {
			g_last3D = current3D;
			Reset();
		}
		if (!current3D || (player->moreFlags & 0x20) != 0) {
			Reset();
			return;
		}

		// Find the controller and hook its class once
		auto process = player->currentProcess;
		auto middle = process ? process->middleHigh : nullptr;
		auto controller = middle ? middle->charController.get() : nullptr;
		if (controller != g_lastController) {
			g_lastController = controller;
			g_playerController.store(controller, std::memory_order_release);
			if (controller) {
				EnsureHooked(controller);
			}
		}

		if (!controller || !Settings::bEnabled || !IsPlayerSneaking(player)) {
			g_targetRatio.store(1.0F, std::memory_order_relaxed);
			g_heightInit = false;
			return;
		}

		// Look up the bones only when the skeleton changes, not every frame
		auto third = player->Get3D(false);
		if (third != g_cache.root.get()) {
			static const RE::BSFixedString headName{ "HEAD" };
			static const RE::BSFixedString pelvisName{ "Pelvis" };
			static const RE::BSFixedString bbxName{ "BBX" };

			g_cache.root.reset(third);
			g_cache.head.reset(third ? third->GetObjectByName(headName) : nullptr);
			g_cache.pelvis.reset(third ? third->GetObjectByName(pelvisName) : nullptr);
			g_cache.bbx.reset(third ? third->GetExtraData<RE::BSBound>(bbxName) : nullptr);
		}
		if (!g_cache.head || !g_cache.pelvis || !g_cache.bbx) {
			g_targetRatio.store(1.0F, std::memory_order_relaxed);
			return;
		}

		// How tall the player is right now, according to the animation
		const float top = std::max(g_cache.head->world.translate.z, g_cache.pelvis->world.translate.z);
		const float measured = std::max(Settings::fMinHeight, top + Settings::fHeightBuffer - player->data.location.z);
		const float standing = g_cache.bbx->extents.z * 2.0F;
		if (!std::isfinite(measured) || !std::isfinite(standing) || standing <= 1e-4F) {
			g_targetRatio.store(1.0F, std::memory_order_relaxed);
			return;
		}

		if (!g_heightInit || std::abs(measured - g_storedHeight) > Settings::fHeightDiffThreshold) {
			g_storedHeight = measured;
			g_heightInit = true;
		}

		const float ratio = g_storedHeight / standing;

		// Hold standing height during loading screens (only checked while crouched)
		static const RE::BSFixedString loadingMenu{ "LoadingMenu" };
		if (auto ui = RE::UI::GetSingleton(); ui && ui->GetMenuOpen(loadingMenu)) {
			g_targetRatio.store(1.0F, std::memory_order_relaxed);
			return;
		}


		g_targetRatio.store(std::clamp(ratio, kMinRatio, kMaxRatio), std::memory_order_relaxed);
	}
}
