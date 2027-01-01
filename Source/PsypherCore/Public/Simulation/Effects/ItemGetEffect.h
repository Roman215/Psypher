#pragma once

#include "Simulation/Effects/LightTrail.h"
#include "Simulation/Effects/StageEffects.h"

#include <memory>

namespace Psypher
{
	class FRefinedObjects;

	/**
	 * A taken item's icon: an effect of the round's on-memory sprite showing the item (its grade among its tracks) that
	 * hops up from where it was taken, slows, bobs a while, bursts into a sparkle and turns into a streak that is sent
	 * off upward, then homes on the player ever more sharply and bursts on her, moving with her a moment before it ends.
	 * A glow under it follows it until the streak sets off, which trails light. Money's goes to the stage's first effect manager, anything
	 * else's to the second.
	 */
	class FItemGetEffect final : public FStageEffect
	{
	public:
		FItemGetEffect(FStageEffects& Manager, int32 Kind, uint16 Serial, FRefinedObjects& Objects, int32 Item,
			int8 Grade);

		/** Held up by the player: it hangs over her, its window is shown, and it is gone where it is. */
		void HoldUp() { bHeldUp = true; }

		int32 Item() const { return Number; }
		/** What it is doing: floating (0), held up (1), rising (2), homing (3), bursting (4). */
		uint16 Phase() const { return Sequence.Steps()[1]; }

	protected:
		void ClassStep(uint16 Step) override;

	private:
		/** The icon hops, slows and bobs, then sparkles and lets its glow go. */
		void Float();
		/** Over the player, swaying, the stage's view left; then its window, until it has been read. */
		void Hang();
		/** Sent off upward as a streak, turned along its way. */
		void Rise();
		/** Steered toward the player, ever more sharply, until it reaches her. */
		void Home(std::array<float, 2> Target);
		/** It bursts on the player and moves with her a moment. */
		void Burst();
		/** The message that names it, at a level of its own; true once it has gone. */
		bool ShowWindow(uint32 Level);
		/** A text's page, at a level of its own; true once it has been put away, or the item has none. */
		bool ShowPage(uint32 Level);
		/** A sparkle where it is, and its glow let go. */
		void Sparkle();
		/** Its glow stands under it, in its view and layer, at half its scale. */
		void PlaceGlow();

		FRefinedObjects& Objects;
		const int32 Number;
		const int8 ItemGrade;
		/** The kinds whose icon is not shown as it flies (texts and recipes, 10-13). */
		const bool bUnshownInFlight;
		bool bHeldUp = false;
		std::weak_ptr<FStageEffect> Glow;
		/** The light it trails once it has set off. */
		FLedTrail Streaming{{255, 200, 55, 255}, 0.7f};
		bool bTrails = false;
	};

	/**
	 * A taken item's icon made at the place it was taken: money's in the stage's first effect manager, anything else's in
	 * the second. None without the round's on-memory sprite.
	 */
	PSYPHERCORE_API FItemGetEffect* MakeItemGetEffect(FRefinedObjects& Objects, bool bMoney, int32 Item, int8 Grade,
		std::array<float, 2> Place);
}
