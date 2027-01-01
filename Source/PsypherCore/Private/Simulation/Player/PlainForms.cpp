#include "Simulation/Player/PlainForms.h"

#include <algorithm>
#include <span>
#include <utility>

namespace Psypher
{
	using namespace PlayerFlags;

	namespace
	{
		/** An animation by its request. */
		using FAnswer = std::pair<int32, int32>;

		constexpr FAnswer DressAnimations[] = {
			{10000, 0}, {10002, 13}, {10003, 12}, {10004, 14}, {10016, 18}, {10017, 20}, {10018, 21}, {10019, 25},
			{10020, 22}, {10070, 33}, {10071, 34}, {10072, 35}, {10073, 36}, {10074, 37}, {10075, 38}, {10076, 40},
			{10077, 41}, {10078, 42}, {10079, 39}, {10080, 43}, {10082, 44}, {20003, 2}, {20004, 3}, {20005, 5},
			{20015, 6}, {20016, 7}, {20018, 8}, {20019, 9}, {20051, 26}, {20052, 27}, {20053, 28}, {20054, 29},
			{20055, 30}, {20056, 31}, {20057, 60}, {20058, 80}, {20061, 60}, {20062, 62}, {20063, 66}, {20064, 70},
			{20065, 70}, {20066, 60}, {20067, 63}, {20068, 67}, {20069, 71}, {20070, 71}
		};
		constexpr FAnswer CorneliusAnimations[] = {
			{10000, 1}, {10002, 11}, {10003, 10}, {10004, 12}, {10005, 13}, {10070, 27}, {10071, 28}, {10072, 29},
			{10073, 30}, {10074, 31}, {10075, 32}, {10076, 33}, {10077, 34}, {10078, 35}, {10079, 25}, {10080, 26},
			{10082, 24}, {20003, 2}, {20004, 3}, {20005, 5}, {20015, 6}, {20016, 8}, {20018, 7}, {20019, 9},
			{20051, 17}, {20052, 18}, {20053, 19}, {20054, 20}, {20055, 21}, {20056, 22}, {20058, 37}, {20061, 38},
			{20062, 40}, {20063, 38}, {20064, 44}, {20065, 44}, {20066, 38}, {20067, 41}, {20068, 38}, {20069, 45},
			{20070, 45}
		};
		/** Velvet's where they are not those of her own form. */
		constexpr FAnswer VelvetAnimations[] = {
			{20051, 173}, {20052, 174}, {20053, 175}, {20057, 371}, {20058, 370}, {20061, 371}, {20062, 375},
			{20063, 379}, {20066, 371}, {20067, 373}, {20068, 377}, {20069, 371}, {20070, 371}
		};

		/** The animation a request is answered by, or none (-1). */
		int32 AnswerOf(std::span<const FAnswer> Answers, int32 Request)
		{
			const auto Found = std::ranges::lower_bound(Answers, Request, {}, &FAnswer::first);
			return Found != Answers.end() && Found->first == Request ? Found->second : -1;
		}

		namespace Animation
		{
			constexpr int32 SettingOff = 0xC, SettingOffTurned = 0xD, Walks = 0xE;
		}

		/** The dress's movement. */
		namespace Parameter
		{
			constexpr std::size_t Acceleration = 637, AccelerationLater = 638, TopSpeed = 639, Deceleration = 640, JumpCarry = 642,
				JumpLift = 643, AirJumpLift = 644, JumpRiseGravity = 645, JumpFallGravity = 646;
		}
	}

	FGwendolynInDress::FGwendolynInDress(const FSpriteAnimationSet& InBody, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom)
		: TPlainForm(PlayerCharacter::GwendolynInDress, InBody, InParameters, InRandom)
	{
	}

	int32 FGwendolynInDress::MapAnimation(int32 Request)
	{
		if (bFrogForm)
		{
			return FrogAnimation(Request);
		}
		constexpr int32 Stops = 10005;
		if (Request == Stops)
		{
			// Out of setting off or out of her walk, by the foot she is on.
			const int32 Playing = BodySprite.Animation;
			const int32 Foot = (Body.Motion.ContactFlags & Contact::CancelWindow) != 0 ? 1 : 0;
			if (Playing == Animation::Walks)
			{
				return 0x10 + Foot;
			}
			return Playing == Animation::SettingOff || Playing == Animation::SettingOffTurned ? 0xF + Foot : 0xF;
		}
		return AnswerOf(DressAnimations, Request);
	}

	FMoveSpeeds FGwendolynInDress::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::TopSpeed), Parameters.Float(Parameter::Acceleration), Parameters.Float(Parameter::Deceleration)};
	}

	float FGwendolynInDress::MoveAcceleration() const
	{
		// Another once her walk has gone on a while.
		constexpr float Later = 70.0f;
		const bool bLater = BodySprite.Animation == Animation::Walks && Later < BodySprite.Time;
		return Parameters.Float(bLater ? Parameter::AccelerationLater : Parameter::Acceleration);
	}

	float FGwendolynInDress::MoveTopSpeed() const { return Parameters.Float(Parameter::TopSpeed); }
	float FGwendolynInDress::JumpCarry() const { return Parameters.Float(Parameter::JumpCarry); }
	float FGwendolynInDress::JumpLift() const { return Parameters.Float(Grounded() ? Parameter::JumpLift : Parameter::AirJumpLift); }
	float FGwendolynInDress::JumpRiseGravity() const { return Parameters.Float(Parameter::JumpRiseGravity); }
	float FGwendolynInDress::JumpFallGravity() const { return Parameters.Float(Parameter::JumpFallGravity); }

	FCorneliusUnarmed::FCorneliusUnarmed(const FSpriteAnimationSet& InBody, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom)
		: TPlainForm(PlayerCharacter::CorneliusUnarmed, InBody, InParameters, InRandom)
	{
	}

	int32 FCorneliusUnarmed::MapAnimation(int32 Request)
	{
		return bFrogForm ? FrogAnimation(Request) : AnswerOf(CorneliusAnimations, Request);
	}

	FVelvetUnarmed::FVelvetUnarmed(const FSpriteAnimationSet& InBody, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom)
		: TPlainForm(PlayerCharacter::VelvetUnarmed, InBody, InParameters, InRandom)
	{
	}

	int32 FVelvetUnarmed::MapAnimation(int32 Request)
	{
		const int32 Answer = bFrogForm ? -1 : AnswerOf(VelvetAnimations, Request);
		return 0 <= Answer ? Answer : FVelvet::MapAnimation(Request);
	}
}
