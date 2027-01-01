#pragma once

#include "Simulation/Items/WorldItem.h"

namespace Psypher
{
	/**
	 * A mandragora (character type 18): an item with a life of its own, its variant the item it is (249, 245 to 248).
	 * The stage's lie in the ground, where one looks out as the player comes near; struck, or shaken by her landing, it
	 * springs out, leaves her something once, and walks, dances and turns about until it digs itself in again. Out of the
	 * ground a blow knocks it down as an item, to be taken. Mercedes's march has it fight for her. One let fall as an
	 * item lies as any other.
	 */
	class FMandragora final : public FWorldItem
	{
	public:
		static constexpr int32 Type = 18, Variants = 5;

		/** A variant's, in the ground as the stage's are, or lying as an item. */
		PSYPHERCORE_API FMandragora(const FSpriteAnimationSet& Animations, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant, bool bInGround = true);
		/** The variant a mandragora's item is. */
		PSYPHERCORE_API static int32 VariantOf(int32 Item);

		bool IsMandragora() const override { return true; }
		/** It is in the ground, looking out or not. */
		bool IsBuried() const;
		PSYPHERCORE_API bool MayBeTaken() const override;
		/** The player within its notice, its nearest to her: landing hard beside it shakes it out; coming near, she has it
		 * look out. */
		void PlayerNear(const FRefinedPlayer& Player);
		/** Its arrangement has it start asleep; otherwise one in ten does. */
		bool bStartsAsleep = false;
		void Forget(const FRefinedObject& Gone) override;
		/** In the ground, and going back into it, it lies behind the other bodies of its lane. */
		void DrawPass() override;
		std::vector<FLeftThing> LeftBehind() const override;

	protected:
		void ActionChanging(uint16 Next) override;
		void Rest() override;
		void RunActions() override;
		bool AdmitsStrike(FHitRecord& Hit) override;
		void AfterStrike(FHitRecord& Hit) override;
		bool CastsNoShadow() const override { return Action() == Life && Sequence.Steps()[1] == EStep::Buried; }

	private:
		/** The action it lives in, in the ground and out of it. */
		static constexpr uint16 Life = 0x7D;
		/** The steps of its life. */
		struct EStep
		{
			static constexpr uint16 Start = 0, Buried = 1, Springs = 2, DigsIn = 3, Asleep = 4, Wakes = 5, Stands = 6,
				Walks = 7, TurnsBack = 8, Returns = 9;
		};

		/** Its life, in the ground and out of it. */
		void Live();
		/** In the ground in a pose until it is dug up, looking out in another when she comes near. */
		void LieBuried(int32 Pose, int32 LooksOut, uint16 Out);
		void Stand(int32 Pose);
		void Walk(int32 Pose);
		void TurnBack(int32 Pose);
		/** What it leaves her as it first springs out, by what she lacks. */
		void LeaveGift();
		/** The march takes hold of it. */
		void Enlist(FRefinedObject& By);
		void ShakeCamera();
		bool Marches() const { return HasEffect(EffectKind::March); }

		/** Whose march it is. */
		FRefinedObject* Leader = nullptr;
		/** The frames left of standing or walking, and until it digs itself in again. */
		int32 StepFrames = -1, OutFrames = -1;
		/** The step of its life its hint was last hung or let go for. */
		uint16 HintStep = 0;
		/** It lives in the ground, its first rest not yet taken. */
		bool bInGround = true;
		bool bDugUp = false;
		/** The other mood of one kind (its item 248): it stands and walks another way, and strikes what it meets. */
		bool bRoused = false;
		/** It is asked to look out; the player is near it this frame, and was the last. */
		bool bLookOut = false, bPlayerNear = false, bPlayerWasNear = false;
		bool bGiftLeft = false;
	};
}
