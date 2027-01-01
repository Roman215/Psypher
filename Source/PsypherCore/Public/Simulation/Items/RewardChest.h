#pragma once

#include "Simulation/Objects/RefinedObject.h"

namespace Psypher
{
	/**
	 * A chest of the stage (character type 7): the stage clear's graded chest (0), the small chest an enemy's drops come
	 * in (1, which strikes itself open as soon as it lands and fades once it has scattered them), the arrangements' (2),
	 * the locked chest (3, out of play: only a key opens it) and the penitent (4, a spirit that gives what it holds as it
	 * fades away). Struck while it stands idle it opens and scatters what it holds; one whose treasure the save has found
	 * stands open from the start. The first four look like the stage's on-memory sprite, the penitent like its own.
	 */
	class FRewardChest final : public FRefinedObject
	{
	public:
		static constexpr int32 Type = 7;
		/** The variant an enemy's drops come in, the locked chest's and the penitent's. */
		static constexpr int32 DropBag = 1, Locked = 3, Penitent = 4;

		PSYPHERCORE_API FRewardChest(const FSpriteAnimationSet& Animations, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant);

		/** It enters the stage at a place, sent off at a speed (its entrance runs as its first logic pass). */
		PSYPHERCORE_API void Enter(std::array<float, 2> Place, std::array<float, 2> Speed);
		/** Its treasure was found before: it stands open from its entrance and holds nothing. */
		void StandOpen() { bOpenedAtStart = true; }
		bool StoodOpen() const { return bOpenedAtStart; }
		/** The grade (0-5) of the battle the stage clear's chest is for, which it looks like. */
		void SetGrade(int32 Grade) { ChestGrade = Grade; }
		int32 Grade() const { return ChestGrade; }
		/** A key held up to the locked chest: spared no longer, it takes the blow that opens it. */
		PSYPHERCORE_API void Unlock();
		/** The arrangement the treasure it holds came from (a felled body's, for the drops' chest): told once it gives it. */
		void SetTreasureSource(IArrangementLink* Source) { TreasureSource = Source; }

		/** Not yet opened, it leaves what it holds, spread out. */
		std::vector<FLeftThing> LeftBehind() const override;

		/** It has scattered what it held. */
		bool Released() const { return bReleased; }
		/** It takes no strike; struck while it stands idle, it strikes itself open. */
		bool AdmitsStrike(FHitRecord&) override;

	protected:
		int32 MapAnimation(int32 Request) override;
		void Request(uint16 Action) override { ObjectRequest(Action); }
		void EndAction(int32 Reason) override;
		void RunActions() override;
		void ReleasePreparedDrops() override;
		FStatusRules StatusRules() const override
		{
			FStatusRules Rules;
			Rules.bAlternateGrowth = bAlternateGrowth;
			return Rules;
		}

	private:
		void Step();
		/** Idle: its closed pose; the drops' chest, once on the ground, strikes itself open. */
		void IdleAction();
		/** Opened (its death): the opening pose, then what it holds scattered, and the drops' chest fades away. */
		void OpeningAction();
		/** The penitent's: its parting pose with its glow, then what it holds scattered as it fades away. */
		void PenitentOpeningAction();
		/** Standing open from the start: its opening pose at its end. */
		void OpenAction();
		/** Fades over its last frames, then its task ends; false while it fades. */
		bool FadeAway(uint32 Age);

		/** The stage clear's grade (0-5), or -1 for the plain chest. */
		int32 ChestGrade = -1;
		IArrangementLink* TreasureSource = nullptr;
		bool bOpenedAtStart = false;
		bool bReleased = false;
	};
}
