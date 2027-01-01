#include "Simulation/Enemies/Onyx.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/OnyxParameters.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Simulation/StageCameraShake.h"

#include <utility>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = OnyxParameter;

	namespace
	{
		/** A pick from one of his choice tables: a draw over the weights' total. */
		template <std::size_t Count>
		int32 Draw(Simulation::FMersenneTwister& Random, const int32 (&Choices)[Count], const int32 (&Weights)[Count])
		{
			uint32 Total = 0;
			for (const int32 Weight : Weights)
			{
				Total += static_cast<uint32>(Weight);
			}
			return Combat::WeightedPick(Random, Choices, Weights, Total);
		}

		/** His poses by the request each answers (those that hang on his fists aside). */
		constexpr std::pair<int32, int32> Poses[] = {
			{10000, 1}, {10001, 0x4B}, {10002, 0x6C}, {10003, 0x6A}, {10004, 0x6D}, {10005, 0x6E}, {10006, 0x6F},
			{10016, 0xD}, {10017, 0xE}, {10018, 0xF}, {10019, 0xF}, {10020, 0x10}, {10021, 0x4C}, {10028, 0x4E},
			{10029, 0x4F}, {10030, 0x50}, {10031, 0x54}, {10032, 0x55}, {10033, 0x56}, {10034, 0x57}, {10046, 0x5C},
			{10047, 0x5F}, {10048, 0x60}, {10050, 0x51}, {10051, 0x52}, {10061, 0x51}, {10062, 2}, {20006, 0xD},
			{20007, 0xE}, {20008, 0xF}, {20009, 0x10},
		};

		/** His fistless poses in place of those with his fists (his walk's steady loop is not among them: the game's
		 * table gives it itself). */
		constexpr std::pair<int32, int32> FistlessPoses[] = {
			{1, 0x32}, {2, 0x33}, {9, 0x40}, {0xA, 0x41}, {0xB, 0x42}, {0xD, 0x44}, {0xE, 0x45}, {0xF, 0x46},
			{0x10, 0x47}, {0x11, 0x48}, {0x12, 0x49}, {0x4B, 0x38}, {0x4C, 0x3C}, {0x4E, 0x3D}, {0x4F, 0x3E},
			{0x50, 0x3F}, {0x6A, 0x34}, {0x6C, 0x35}, {0x6E, 0x37}, {0x6F, 0x37},
		};

		/** His zones (boxes about his body, turned with him): his rush's reach, which ends it in a punch; his tackle's,
		 * which ends it in a leap. */
		constexpr std::array<float, 4> Zones[] = {
			{288.0f, -250.0f, 590.0f, 0.0f},
			{400.0f, -600.0f, 1000.0f, -200.0f},
		};
	}

	FOnyx::FOnyx(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		Body.Motion.ContactFlags |= Contact::MovesByPose;
		// His first rocket punch comes at half its wait.
		RocketWait = static_cast<int32>(Parameters.Float(Parameter::RocketWait) * 0.5f);
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	void FOnyx::Forget(const FRefinedObject& Gone)
	{
		FRefinedEnemy::Forget(Gone);
		for (FRefinedShot*& Fist : Fists)
		{
			if (Fist == &Gone)
			{
				Fist = nullptr;
			}
		}
	}

	int32 FOnyx::MapAnimation(int32 Request)
	{
		// Stunned, he staggers with his fists out; with them home, he plays his knockdown's last poses.
		switch (Request)
		{
		case 10058:
			return bFistsOut ? 0x39 : 0x4D;
		case 10059:
			return bFistsOut ? 0x3A : 0x4E;
		case 10060:
			return bFistsOut ? 0x3B : 0x4F;
		default:
			break;
		}
		for (const auto& [Asked, Pose] : Poses)
		{
			if (Asked == Request)
			{
				return Pose;
			}
		}
		return -1;
	}

	int32 FOnyx::RemapPose(int32 Index) const
	{
		if (!bFistsOut)
		{
			return Index;
		}
		for (const auto& [WithFists, Without] : FistlessPoses)
		{
			if (WithFists == Index)
			{
				return Without;
			}
		}
		return Index;
	}

	std::array<float, 4> FOnyx::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	int32 FOnyx::IdleChoiceFrames(uint16) const
	{
		return Parameters.Int(Parameter::IdleFrames);
	}

	const std::array<float, 4>* FOnyx::Zone(int32 Index) const
	{
		return 0 <= Index && Index < 2 ? &Zones[Index] : nullptr;
	}

	void FOnyx::ClassBeforeStep()
	{
		// The force zones leave him where he is; with his fists out, his body is drawn without them.
		ObjectFlags[1] |= Object1::Anchored;
		Hidden = bFistsOut ? 1u : 0u;
	}

	void FOnyx::AfterStep()
	{
		if (0 < RocketWait)
		{
			--RocketWait;
		}
		// He shakes the ground as he leaves it and as he lands.
		if (Objects == nullptr)
		{
			return;
		}
		const bool bGrounded = Grounded(), bWas = Body.Ground.PreviouslyGrounded;
		if (!bGrounded && bWas)
		{
			Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 0);
		}
		if (bGrounded && !bWas)
		{
			Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 1);
		}
	}

	void FOnyx::DressShot(int32 Kind, FShotLook& Look)
	{
		// Whatever he looses shakes the ground a little.
		if (Objects != nullptr)
		{
			Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 0);
		}
		const auto Own = [this, &Look](int32 Flight)
		{
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = Flight;
		};
		switch (Kind)
		{
		case OnyxShot::SmallSplash:
			Own(0x28);
			break;
		case OnyxShot::LargeSplash:
			Own(0x29);
			break;
		case OnyxShot::Bullet:
			Own(0x9E);
			break;
		case OnyxShot::Seed:
		case OnyxShot::Wall:
			Own(0x8A);
			Look.Poses[7] = 0x8B;
			Look.Gravity = Parameters.Float(Parameter::SeedGravity);
			break;
		case OnyxShot::FirstFist:
			Own(0x91);
			Look.Poses[2] = 0x9C;
			break;
		case OnyxShot::SecondFist:
			Own(0x92);
			Look.Poses[2] = 0x9C;
			break;
		default:
			break;
		}
	}

	bool FOnyx::DownPhases(uint32 Level)
	{
		return FloatingDown(Level, MapAnimation(10021), false);
	}

	bool FOnyx::ChooseAttacking()
	{
		if (Engaged == nullptr || !Engaged->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Engaged);
		int32 Chosen = bFistsOut ? ChooseWithoutFists(Measure) : ChooseWithFists(Measure);
		// His gauge broken, he throws up a prominence once his fists are home.
		if (bGaugeBroken && !bFistsOut)
		{
			Chosen = OnyxAction::Prominence;
			bGaugeBroken = false;
		}
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2];
		switch (Chosen)
		{
		case -1:
			return false;
		case ObjectAction::Walk:
		{
			// Beyond his short range and within his middle one he closes right in; beyond his middle range, to his
			// short; at his short range, to his middle.
			float Distance = Middle;
			if (Short < Measure.Gap)
			{
				Distance = Measure.Gap < Middle ? 0.0f : Short;
			}
			return OrderWalk(Distance, *Engaged, false);
		}
		default:
			Request(static_cast<uint16>(Chosen));
			return true;
		}
	}

	int32 FOnyx::ChooseWithFists(const FTargetMeasure& Of)
	{
		using namespace OnyxAction;
		constexpr int32 Walk = ObjectAction::Walk, Turn = ObjectAction::Turn, Guard = ObjectAction::Guard;
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		if (Of.bBehind)
		{
			if (Short <= Of.Gap)
			{
				return Draw(Random, {Turn, JumpPress}, {0xB332, 0x4CCC});
			}
			if (Far <= Of.Height)
			{
				return Draw(Random, {Turn, SmallSplash, LargeSplash, Prominence}, {0xB332, 0x3333, 0x1999, 0x1999});
			}
			return Draw(Random, {Turn, SwingBack, SmallSplash, LargeSplash, Prominence},
				{0x7FFF, 0x4CCC, 0x3333, 0x1999, 0x1999});
		}
		// His rocket punch whenever its wait is out.
		if (RocketWait == 0)
		{
			return RocketPunch;
		}
		if (Long <= Of.Gap)
		{
			return Draw(Random, {JumpPress, Walk}, {0x4CCC, 0xB332});
		}
		if (Middle <= Of.Gap)
		{
			return Draw(Random, {Tackle, JumpPress, Prominence, Walk}, {0x7FFF, 0x4CCC, 0x3333, 0x1999});
		}
		if (Short <= Of.Gap)
		{
			if (Far <= Of.Height)
			{
				return Draw(Random, {JumpPress, Prominence, Tackle, Walk}, {0x7FFF, 0x6666, 0x1999, 0x1999});
			}
			return Draw(Random, {MovingStraights, JumpPress, Prominence, Tackle, Walk},
				{0x6666, 0x4CCC, 0x3333, 0x1999, 0x1999});
		}
		if (Limit <= Of.Height)
		{
			return Draw(Random, {Tackle, JumpPress, Guard}, {0x6666, 0x6666, 0x3333});
		}
		if (Far <= Of.Height)
		{
			return Draw(Random, {Uppercut, Smash, Tackle, LargeSplash}, {0x7FFF, 0x6666, 0x3333, 0x1999});
		}
		return Draw(Random, {Straights, Uppercut, Tackle, Smash, Rush, MovingStraights, SmallSplash},
			{0x6666, 0x4CCC, 0x3333, 0x1999, 0x1999, 0x1999, 0x1999});
	}

	int32 FOnyx::ChooseWithoutFists(const FTargetMeasure& Of)
	{
		using namespace OnyxAction;
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2];
		const float Far = Parameters.Float(Parameter::FarHeight);
		Combat::FWeightedChoices Choices;
		// Both fists gone, he grows them back before all else.
		if (Fists[0] == nullptr && Fists[1] == nullptr)
		{
			Choices.Add(FistsBack, 0xFFFF);
		}
		Choices.Add(JumpPress, 0x4CCC);
		if (!Of.bBehind)
		{
			if (Of.Gap < Middle)
			{
				Choices.Add(EnemyAction::HopBack, 0x4CCC);
				if (Of.Height < Far)
				{
					Choices.Add(SwingBack, 0x4CCC);
				}
			}
		}
		else
		{
			Choices.Add(ObjectAction::Turn, 0x7FFF);
			if (Of.Gap < Short)
			{
				Choices.Add(EnemyAction::HopBack, 0x4CCC);
			}
		}
		return Choices.Pick(Random);
	}
}
