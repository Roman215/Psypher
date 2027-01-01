#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

#include <optional>

namespace Psypher
{
	class FKingOoze;

	/** The ooze's actions above the common ones, by the game's own numbers. */
	namespace OozeAction
	{
		/** Its lunge; its way into a King Ooze that calls it; its rush at its target. */
		constexpr uint16 Catch = 100, Absorbed = 101, Rush = 102;
	}

	/**
	 * The ooze (type 62): it creeps up on its target and lunges to catch it; a body caught it holds inside itself for a
	 * while, then spits out downed. Felled, it lets go of what it holds. Its second variant, a King Ooze's splashing,
	 * comes in thrown down; the king calls it back into itself or sends it rushing at its target. Its third a potion pours
	 * out, for whoever used it: no more than eight of those are about at a time.
	 */
	class FOoze : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FOoze(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_Ooze.mbs";
		static constexpr int32 Type = 62;
		/** The variant that comes in thrown down, splashing. */
		static constexpr int32 Splashed = 1;
		/** The variant a potion pours out, and the mark of one so poured. */
		static constexpr int32 Poured = 2;
		void MarkPoured() { bPoured = true; }

		/** What a king has called it for, until it goes: nothing; to come into it; to rush at its target. */
		enum class ECall : int32 { None, IntoKing, ToRush };
		ECall Call() const { return Called; }
		/** Called into a king, or sent rushing, unless it is called already. */
		void CallInto(FKingOoze& Into);
		void SendToRush();
		PSYPHERCORE_API void Forget(const FRefinedObject& Gone) override;

	protected:
		int32 MapAnimation(int32 Request) override;
		int32 FrontMark() const override { return 0; }
		bool ChooseWaiting() override;
		bool ChooseAttacking() override;
		bool ChooseHeldBack() override;
		bool IdleStep(uint32 Level) override;
		bool WalkStep(uint32 Level) override;
		void ClassAction(uint16 Action) override;
		void ClassBeforeStep() override;
		void AfterStep() override;
		void ClassSetUp() override;
		bool HoldStep(uint32 Level) override;
		void Felled() override;
		std::array<float, 4> Ranges() const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		FMoveSpeeds WalkSpeeds() const override;
		FMoveSpeeds RunSpeeds() const override;

	private:
		/** Its lunge at a level: across at its catching speed, its catching strike; then its recovery; true once
		 * played. */
		bool CatchStep(uint32 Level);
		/** Its way into its king: a run there, its lunge, then it is gone into it. */
		void AbsorbedSteps();
		/** Its rush at its target. */
		void RushSteps();

		ECall Called = ECall::None;
		/** The king it was called into (none once that is gone). */
		FKingOoze* King = nullptr;
		bool bPoured = false;
		/** Its number among the stage's poured, once it has come in. */
		std::optional<uint32> PouredNumber;
	};
}
