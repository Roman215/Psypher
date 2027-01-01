#pragma once

#include "Simulation/Shots/GwendolynShots.h"

namespace Psypher
{
	/**
	 * Oswald's knife, thrown by his side attack: it slows as it strikes (a shake across and a stop) or after its frames,
	 * stops, and waits while he stays in the side attack; once he leaves it, or calls it back, it flies back to him and
	 * is gone. While he flies to it, it no longer strikes.
	 */
	class FOswaldKnife final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

		/** It waits only while its owner plays this action. */
		void Follow(uint16 Action) { FollowedAction = Action; }
		/** Called back: it flies back to its owner, striking on the way. */
		void LetOwnerGo() { bLetGo = true; }
		/** Its owner flies to it: it strikes no more. */
		void StopStriking() { bQuiet = true; }

	protected:
		bool FlightEnds(uint32 Level) override;

	private:
		uint16 FollowedAction = 0;
		bool bLetGo = false, bQuiet = false;
	};

	/**
	 * A pillar of Oswald's rising void (its front and back, and the berserk's): as it rises the camera shakes, and each
	 * frame it stands it draws the hostile bodies in a wide box about it toward itself.
	 */
	class FVoidPillar final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		bool FlightEnds(uint32 Level) override;
	};

	/** A blow of Dainsleif: it strikes across the whole view, at whose centre it stays. */
	class FDainsleifBlow final : public FViewFrost
	{
	public:
		using FViewFrost::FViewFrost;

	protected:
		void AfterStrike(FHitRecord& Hit) override;
	};
}
