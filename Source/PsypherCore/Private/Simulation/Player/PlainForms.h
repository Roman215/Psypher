#pragma once

#include "Simulation/Player/Cornelius.h"
#include "Simulation/Player/Gwendolyn.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/Velvet.h"

namespace Psypher
{
	/** What the plain forms share: of her commands she reads only her walk, her crouch and her turn, as a frog too, and nothing
	 * charges. */
	template <typename TCharacter>
	class TPlainForm : public TCharacter
	{
	protected:
		TPlainForm(int32 Form, const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random)
			: TCharacter(Body, Parameters, Random)
		{
			this->Variant = Form;
		}

		int32 CharacterChargeLevel() const override { return -1; }
		bool RecognizeOwnCommand(int32 Slot) override
		{
			if (PlayerFlags::CommandSlot::Crouch <= Slot)
			{
				return false;
			}
			this->Commands[Slot].State &= ~PlayerFlags::Command::Triggered;
			return true;
		}
	};

	/** Gwendolyn in her dress, with poses and a pace of her own. */
	class FGwendolynInDress final : public TPlainForm<FGwendolyn>
	{
	public:
		FGwendolynInDress(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random);

	protected:
		int32 MapAnimation(int32 Request) override;
		int32 TimePassingPose(uint32 Count) const override { return (Count & 1) == 0 ? 0x38 : 0x3A; }
		int32 TimePassedPose(uint32 Count) const override { return TimePassingPose(Count) + 1; }
		/** No bird comes to her. */
		void TimePassing(ETimePassed, bool) override {}
		FMoveSpeeds WalkSpeeds() const override;
		float MoveAcceleration() const override;
		float MoveTopSpeed() const override;
		float JumpCarry() const override;
		float JumpLift() const override;
		float JumpRiseGravity() const override;
		float JumpFallGravity() const override;
	};

	/** Cornelius without his sword. */
	class FCorneliusUnarmed final : public TPlainForm<FCornelius>
	{
	public:
		FCorneliusUnarmed(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random);

	protected:
		int32 MapAnimation(int32 Request) override;
		bool MayPassTime() const override { return false; }
	};

	/** Velvet without her chain, in her own poses but for a few. */
	class FVelvetUnarmed final : public TPlainForm<FVelvet>
	{
	public:
		FVelvetUnarmed(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random);

	protected:
		int32 MapAnimation(int32 Request) override;
		bool MayPassTime() const override { return false; }
	};
}
