#pragma once

#include "Simulation/Player/RefinedPlayer.h"

#include <memory>
#include <vector>

namespace Psypher
{
	class FStageEffect;

	/** Gwendolyn: her combos, her spear's thrust, charge, dive and glide, her strikes, spells and blessings. */
	class FGwendolyn : public FRefinedPlayer
	{
	public:
		FGwendolyn(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random)
			: FRefinedPlayer(PlayerCharacter::Gwendolyn, Body, Parameters, Random)
		{
		}

		/** Her own part first (her feathers), then the common logic, then the feathers her blessing drops. */
		void LogicPass() override;
		void Forget(const FRefinedObject& Gone) override;

	protected:
		bool RunCharacterAction(uint16 Action) override;
		bool RunCharacterSkill(int32 Skill, bool bEntered) override;
		int32 CharacterChargeLevel() const override;
		int32 FirstChargeTime() const override;
		int32 ChargeGlowAnimation(int32 Level) const override { return Level < 2 ? 0x105 : 0x106; }
		int32 FallAnimation() override;
		bool RecognizeOwnCommand(int32 Slot) override;
		int32 MapAnimation(int32 Request) override;
		int32 TimePassingPose(uint32 Count) const override;
		int32 TimePassedPose(uint32 Count) const override;
		void TimePassing(ETimePassed Part, bool bEntered) override;
		void Request(uint16 Action) override;
		/** How she dresses the shots she looses: her after-images in her own body, the glide dive's trail. */
		void DressShot(int32 Kind, FShotLook& Look) override;

	private:
		// Her combos.
		void GroundAttack();
		void AirAttack();

		// Her other attacks.
		/** The crouching thrust, charged to a level: a lunge up and on, out of play until its strike is posed, with its
		 * after-images. */
		void ChargedThrust();
		/** Her after-images loosed at the thrust's start, more for the higher levels, each later than the last. */
		void LooseAfterImages();
		/** Up and square: a rising slash that homes on an enemy above (on the easy difficulties). */
		void RisingSlash();
		/** A direction held with square: a charge at the nearest enemy ahead, which jolts the play as it strikes. */
		void RunningCharge();
		/** Down and square in the air: a dive straight down that homes on an enemy below. */
		void DiveAttack();
		/** Cross held after a double jump: she glides, slowly falling, turning and rising while up is held. */
		void Glide();
		/** Square in the glide: a dive at a slant that trails strikes along the ground where it lands. */
		void GlideDive();
		/** A direction pressed toward the striker while guarding just after a guarded strike: a counter (her skill). */
		void GuardCounter();
		/** How much her glide's speeds gain (1 plus the skill's share). */
		float GlideRate() const;

		// Her strikes (GwendolynSkills.cpp).
		/** Gwendolyn's strikes, each spending POW: a lunge that pauses the stage as it gathers, a hovering thrust, a
		 * plunge from on high, a rising crescent. */
		void Frange();
		void NeedleStrike();
		void TitanFall();
		void CrescentRising();
		void CrescentStep(uint16 Step);

		// Her spells and blessings (GwendolynSpells.cpp).
		/** Her spells and blessings, by the shots they loose: the high thrust that rises in its strike; the ice blitz's
		 * fan of homing ice; the ice wave's waves along the ground either way; the burst about her; the smash; the comet
		 * spears that fall from above; the frozen spear, larger the longer it is held; the frost over the view; the pain
		 * feather's leap and blessing; the ward against burn and freeze. */
		void HighThrust();
		void IceBlitz();
		void IceWave();
		void Burst();
		void Smash();
		void CometSpear();
		void FrozenSpear();
		void ViewFrost();
		void PainFeather();
		void Ward();
		/** Her finishing art: called, four films over the picture, then every foe about struck at once (FinishingArts.cpp). */
		void FinishingArt();
		void StrikeAllFoes();
		/** The needle strike's barrage (skill 8): its shots, two frames in four, swept in an arc ahead of her. */
		void NeedleBarrage();
		/**
		 * Her character's part of her logic pass, before the common one: the feathers she keeps (no more than 16, the
		 * oldest let go to end soon), the pain feather's lock counted down, and its leaps forgotten on the ground.
		 */
		void GwendolynLogicPass();
		/** After the common logic pass: under the pain feather's blessing a feather falls from her at its intervals. */
		void DropFeathers();
		/** The bird that comes to her hand as she passes the time: it comes, or flies off. */
		void RaiseBird(int32 Animation);
		/** A feather loosed behind and below her. */
		void LooseFeather();
		/** How she dresses the shots her spells loose; false for another kind. */
		bool DressSpellShot(int32 Kind, FShotLook& Look);

		/** Frames after the running charge's strike before its follow-up may be asked (-1 until it strikes). */
		int32 ChargeFollowUp = -1;
		/** The air combo's gravity has taken a rider's rise. */
		bool bAirRiderTaken = false;
		/** The needle strike's barrage shots loosed so far. */
		int32 NeedlesLoosed = 0;
		/** Her feathers about the stage, oldest first (none once one has gone); frames before the next falls. */
		std::vector<FRefinedShot*> Feathers;
		int32 FeatherWait = 0;
		std::weak_ptr<FStageEffect> Bird;
		/** The pain feather's leaps since she last stood on the ground, and the frames its weaker leap lasts. */
		int32 PainFeatherLeaps = 0;
		int32 PainFeatherLock = 0;
	};
}
