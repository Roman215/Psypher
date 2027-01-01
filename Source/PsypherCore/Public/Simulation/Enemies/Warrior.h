#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** The warrior's actions above the common ones, by the game's own numbers. */
	namespace WarriorAction
	{
		constexpr uint16 GuardedMove = 100, TakeUp = 101, Slash = 102, SecondSlash = 103, Combination = 104;
		constexpr uint16 JumpSlash = 105, Throw = 106, Lob = 107, Rearm = 108;
	}

	/** The shots a warrior looses, by the game's own numbers. */
	namespace WarriorShot
	{
		/** Its thrown weapon, and the rubble its heavy blows raise along the ground. */
		constexpr int32 Weapon = 0x222, Rubble = 0x223;
	}

	class FRefinedShot;

	/**
	 * The warrior (type 61): by the gap to its target and the height between them it turns, walks, hops back, guards,
	 * moves on its guard, slashes, leaps, and throws its weapon or lobs it at its target. Barehanded, it fetches its
	 * weapon where it lies, or after long enough draws another; a draw picks among each place's choices.
	 */
	class FWarrior : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FWarrior(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_Warrior.mbs";
		static constexpr int32 Type = 61;

		PSYPHERCORE_API void Forget(const FRefinedObject& Gone) override;
		/** Whether it is without its weapon, and the frames it has counted so. */
		bool Barehanded() const { return bBarehanded; }
		uint32 FramesBarehanded() const { return BarehandFrames; }

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		void ClassAction(uint16 Action) override;
		/** Its counter: its finish, wound up from its other pose, a second's recovery. */
		bool CounterStep(uint32 Level) override;
		int32 CounterAttack() const override { return 0x709; }
		void AfterStep() override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		std::array<float, 4> Ranges() const override;
		float RunFrom() const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		FMoveSpeeds WalkSpeeds() const override;
		FMoveSpeeds RunSpeeds() const override;
		std::array<float, 2> HopSpeed() const override;
		std::array<float, 2> HopBackSpeed() const override;
		/** Its weapon loosed from a place along a way, while it still holds it; it is barehanded after. */
		FRefinedShot* ThrowWeapon(std::array<float, 2> Place, std::array<float, 2> Way);

	private:
		/** The choice by the measure while armed, or barehanded by its weapon; a draw; -1 for none. */
		int32 Choose(const FTargetMeasure& Of);
		int32 ChooseBarehanded();
		/** Its taking up of its weapon (101): to where the weapon lies, its stoop, then armed again. */
		bool TakeUp();
		/** Its combination (104): two slashes, then its finish. */
		bool Combination();
		/** Its finish at a level: the heavy blow from a wind-up pose (rubble raised as it lands), then its recovery for some
		 * frames. */
		bool Finish(uint32 Level, int32 WindUp, int32 RecoveryFrames);
		/** Its recovery at a level: its pose held some frames, then its rise played. */
		bool Recover(uint32 Level, int32 Frames);
		/** Its jumping slash (105): the leaping attack onto its point (rubble raised as it lands), then its recovery. */
		bool JumpSlash();
		/** Its throws (106, 107): its weapon up and ahead, or lobbed onto its point. */
		bool Throw(bool bLob);
		/** Its drawing of another weapon (108). */
		bool Rearm();
		/** Armed again (its weapon taken up or another drawn): the thrown one's task ended; under the fix its count
		 * starts afresh. */
		void Armed();

		/** Barehanded, the frames it has been so (never counted back), and the weapon it threw while it lies. */
		bool bBarehanded = false;
		uint32 BarehandFrames = 0;
		FRefinedShot* Weapon = nullptr;
	};

	/** The flown warrior's action above the common ones, by the game's own number. */
	namespace FlownWarriorAction
	{
		/** Its weapon thrown ahead and up. */
		constexpr uint16 Throw = 100;
	}

	/**
	 * The warrior on a stage flown through (type 104): kept where it stands as the stage scrolls, it throws its weapon
	 * ahead once it is in the view, and after only idles.
	 */
	class FFlownWarrior final : public FWarrior
	{
	public:
		PSYPHERCORE_API FFlownWarrior(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random);

		static constexpr int32 Type = 104;

	protected:
		bool ChooseAttacking() override;
		bool MayChooseAfter(uint16 Action) const override;
		void ClassAction(uint16 Action) override;
		void AfterStep() override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
	};
}
