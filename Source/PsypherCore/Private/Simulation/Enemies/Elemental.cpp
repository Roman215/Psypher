#include "Simulation/Enemies/Elemental.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Objects/ObjectFlags.h"

#include <cmath>
#include <utility>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		namespace Parameter
		{
			/** Its walk and run: speed, acceleration and deceleration each; the distance from which it runs. */
			constexpr std::size_t WalkSpeed = 0xCC1, RunSpeed = 0xCC4, RunFrom = 0xCC7;
			/** Its appearance from the body that summoned it: its first speed's least and most, its slowing, its wait. */
			constexpr std::size_t AppearLeast = 0xCC8, AppearMost = 0xCC9, AppearSlowing = 0xCCA, AppearWait = 0xCCB;
		}

		/** The summoners it appears from: the bugbear and the frost giant. */
		constexpr int32 BugbearType = 50, FrostGiantType = 53;

		/** Each variant's element: fire (0) or ice (1). */
		constexpr int32 Elements[] = {0, 0, 1, 1, 0, 1};
		/** The touch each element strikes with. */
		constexpr int32 FireTouch = 0x9C, IceTouch = 0x9D;
	}

	FElemental::FElemental(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
		// Variants 4 and 5 are twice the size.
		if ((Variant & ~1) == 4)
		{
			DrawScale = {2.0f, 2.0f};
		}
	}

	int32 FElemental::Element() const
	{
		return 0 <= Variant && Variant < 6 ? Elements[Variant] : 0;
	}

	bool FElemental::ReadiedStep(uint32 Level)
	{
		if (MakerType != BugbearType && MakerType != FrostGiantType)
		{
			return true;
		}
		const float Slowing = Parameters.Float(Parameter::AppearSlowing);
		const auto Still = [this]
		{
			return std::sqrt(VelocityX * VelocityX + Body.Ground.VerticalVelocity * Body.Ground.VerticalVelocity) < 1.0f;
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Sent out its maker's way at a speed drawn, slowing until nearly still.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(10014);
				const float Speed = Combat::RandomBetween(Random, Parameters.Float(Parameter::AppearLeast),
					Parameters.Float(Parameter::AppearMost));
				SetVelocity({Speed * FacingX, Speed * FacingHeight});
			}
			EaseSpeeds(Slowing);
			if (Still())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(10015);
			}
			VelocityX = Ease(VelocityX, Slowing);
			if (Still())
			{
				SetVelocity({0.0f, 0.0f});
				FacingHeight = 0.0f;
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			// A while in play before it readies.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(10000);
			}
			ObjectFlags[0] &= ~Object::Sixteen;
			return static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::AppearWait))) < Sequence.Ages()[Level];
		default:
			return false;
		}
	}

	int32 FElemental::MapAnimation(int32 Request)
	{
		// The ice element's animation, and the fire element's.
		std::pair<int32, int32> Poses;
		switch (Request)
		{
		case 10000: case 10004: case 10009: case 10050:
			Poses = {17, 3};
			break;
		case 10002: case 10007: case 10012:
			Poses = {19, 5};
			break;
		case 10003: case 10008: case 10013:
			Poses = {18, 4};
			break;
		case 10014:
			Poses = {20, 6};
			break;
		case 10015:
			Poses = {21, 7};
			break;
		case 10030:
			Poses = {16, 2};
			break;
		case 10062:
			Poses = {22, 8};
			break;
		case 10063:
			Poses = {15, 1};
			break;
		default:
			return -1;
		}
		return Element() == 1 ? Poses.first : Poses.second;
	}

	float FElemental::RunFrom() const
	{
		return Parameters.Float(Parameter::RunFrom);
	}

	FMoveSpeeds FElemental::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::WalkSpeed), Parameters.Float(Parameter::WalkSpeed + 1),
			Parameters.Float(Parameter::WalkSpeed + 2)};
	}

	FMoveSpeeds FElemental::RunSpeeds() const
	{
		return {Parameters.Float(Parameter::RunSpeed), Parameters.Float(Parameter::RunSpeed + 1),
			Parameters.Float(Parameter::RunSpeed + 2)};
	}

	bool FElemental::ChooseAttacking()
	{
		// It drifts right onto its target; variants 1 and 3 keep their place.
		if (Target == nullptr || !Target->CanBeTargeted() || (Variant | 2) == 3)
		{
			return false;
		}
		return OrderWalk(0.0f, *Target, true);
	}

	void FElemental::ClassBeforeStep()
	{
		ObjectFlags[0] |= Object::NoPush;
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
		// Idle or drifting (or always, for a class that says so), it strikes whatever of the other side it touches.
		const uint16 Number = Action();
		if ((static_cast<uint16>(Number - ObjectAction::Idle) < 2 || TouchesAlways()) && HitPoints != 0)
		{
			AttackId = Element() == 1 ? IceTouch : FireTouch;
		}
	}

	void FElemental::WhileDying()
	{
		// It hangs where it was spent as it fades.
		Gravity = 0.0f;
		ObjectFlags[0] |= Object::Floating;
		ObjectFlags[2] |= 1u << 12;
	}

	void FElemental::AfterStrike(FHitRecord&)
	{
		// Its touch spends it.
		TakeFinalBlow();
		AttackId = -1;
	}
}
