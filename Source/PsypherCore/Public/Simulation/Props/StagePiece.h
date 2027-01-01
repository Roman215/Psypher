#pragma once

#include "Formats/ItemTree.h"
#include "Simulation/Objects/RefinedObject.h"

namespace Psypher
{
	/**
	 * A piece of the stage that breaks (character type 10), set down by the stage's own file in one of its layers: the fruit
	 * hanging in a forest, a wall that bars a way, a flow of lava. It stands as its file says, drawn among the scenery of
	 * its layer. Some give way only to blows of a kind, and by the next blow of any. Broken it stays as it fell, gives up
	 * its phozons or its fruit, and the round remembers it.
	 */
	class FStagePiece final : public FRefinedObject
	{
	public:
		static constexpr int32 Type = 10, Variants = 3;

		/** Of a stage's item, by its number; broken on an earlier visit, it lies broken from the first. */
		PSYPHERCORE_API FStagePiece(const FSpriteAnimationSet& Animations, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, const FStageCharacterFields& Fields, int32 ItemIndex, uint32 View,
			bool bBroken);

		/** The stage's item it is. */
		const int32 ItemIndex;
		/** It has none of its hit points left, or lay broken as the stage was entered. */
		bool Broken() const { return HitPoints == 0 || Action() == BrokenAction; }
		/** What is told of it as she stands by it, by the number of its message (none once it gives way). */
		std::optional<int32> Message() const;
		/** It has given way to a blow of the kind it asks for: every blow hurts it now. */
		bool GivesWay() const { return bGivesWay; }

		bool DrawnByStage() const override { return true; }
		/** Posed only while its layer shows; else it keeps the pose it was last drawn in. */
		void DrawPass() override;
		/** The middle of its picture. */
		std::array<float, 2> SoughtAt() const override { return Middle; }

	protected:
		bool CastsNoShadow() const override { return true; }
		bool TakesStageTint() const override { return false; }
		bool KeepsTurn() const override { return true; }
		bool IdleStep(uint32) override { return false; }
		int32 MapAnimation(int32 Request) override;
		void Request(uint16 Action) override { ObjectRequest(Action); }
		void EndAction(int32 Reason) override;
		void RunActions() override;
		void ClassSetUp() override;
		FStatusRules StatusRules() const override
		{
			FStatusRules Rules;
			Rules.bAlternateGrowth = bAlternateGrowth;
			return Rules;
		}
		/** Its phozons as its file says. */
		void AdjustStatus(FActorStatus& Status) override;
		float ClassDamage(float Value, const FHitRecord& Hit) override;
		void AfterHit(FHitRecord& Hit) override;
		void Felled() override;

	private:
		/** Lying broken. */
		static constexpr uint16 BrokenAction = 100;
		/** Whether it asks for blows of a kind, and whether a blow is of every kind it asks for, or of one. */
		bool AsksForBlows() const;
		bool TakesBlow(const FHitRecord& Hit, bool bOfEveryKind) const;
		void Step();

		const FStageCharacterFields Fields;
		const bool bBrokenBefore;
		bool bGivesWay = false;
		/** The animation it stands in now, and its hit points as its last blow left them. */
		int32 Look = -1, HitPointsKept = 0;
		std::array<float, 2> Middle{};
	};

	/**
	 * What makes a stage's poisoned pools and its poisoned air ail the player (character type 11): unseen and out of every
	 * body's way. Its battle not won yet, she is touched as she stands in such a pool, then again and again while she stays,
	 * and on a stage of bad air wherever she is, each touch a share of the way to being poisoned; an antidote's blessing, or
	 * a ward against every bad state, spares her.
	 */
	class FStageHazard final : public FRefinedObject
	{
	public:
		static constexpr int32 Type = 11;

		PSYPHERCORE_API FStageHazard(const FSpriteAnimationSet& Animations, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, bool bInPoisonedAir);

	protected:
		bool CastsNoShadow() const override { return true; }
		bool TakesStageTint() const override { return false; }
		int32 MapAnimation(int32) override { return -1; }
		bool MeetsMirrorFloors() const override { return false; }
		void Request(uint16 Action) override { ObjectRequest(Action); }
		void EndAction(int32) override {}
		void RunActions() override;

	private:
		void PoisonPlayer();
		/** Touches her with an attack; its frames are to pass before the next. */
		static void Touch(FRefinedPlayer& Player, int32 Attack, int32& Wait);

		const bool bPoisonedAir;
		int32 FloorWait = 0, AirWait = 0;
	};
}
