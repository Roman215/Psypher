#pragma once

#include "Simulation/Shots/RefinedShot.h"

#include <memory>

namespace Psypher
{
	class FStageEffect;

	/**
	 * A dwarf's bomb (0x49; 0x4C on the player's side): it bounces where it falls, a spark on its fuse, and once the fuse
	 * burns out it bursts (low over the floor a blast on the ground, higher one in the air). It strikes nothing itself and
	 * is hostile to every side; a strike knocks it away, and one of the player's side turns a dwarf's bomb hers. On a
	 * stage flown through it keeps its thrower's side and is gone once below the view.
	 */
	class FDwarfBomb final : public FRefinedShot
	{
	public:
		/** Made with its fuse at 180, out of play its first 30 frames, its blasts its look's; it sides with no one. */
		FDwarfBomb(int32 Kind, FRefinedObject& Owner, const FShotLook& Look, std::array<float, 2> Place,
			std::array<float, 2> Direction, int32 Delay);

		/** Its fuse's frames, as its thrower sets them. */
		void SetFuse(int32 Frames) { Fuse = Frames; }

	protected:
		void ClassStep() override;
		bool FlightEnds(uint32 Level) override;
		/** Struck, it takes no hit: it is knocked away (and a dwarf's bomb struck by the player's side becomes hers). */
		bool AdmitsStrike(FHitRecord& Hit) override;

	private:
		/** A frame of its fuse as it flies or lies: burnt out, it bursts. */
		void BurnFuse();
		/** The spark it carries: the last one let go. */
		void Carry(FStageEffect* Effect);

		int32 Fuse = 180;
		/** Frames it stays out of play as it sets off (thirty of the game's, three of which its making takes). */
		int32 Unready = 27;
		/** Its blasts: on the ground, in the air. */
		std::array<int32, 2> Blasts{-1, -1};
		std::weak_ptr<FStageEffect> Spark;
	};

	/**
	 * A dwarf's mine (0x9F): it lies where it was laid and blinks as its frames run out; it bursts (0xA0) when it strikes
	 * a body or its frames run out, and a strike knocks it away as a bomb.
	 */
	class FDwarfMine final : public FRefinedShot
	{
	public:
		using FRefinedShot::FRefinedShot;

	protected:
		void ClassStep() override;
		void AfterStrike(FHitRecord& Hit) override;
		bool AdmitsStrike(FHitRecord& Hit) override;
		void VanishStep() override;
		void DressShot(int32 Kind, FShotLook& Look) override;
	};
}
