#include "Simulation/Enemies/Wagner.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/WagnerParameters.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = WagnerParameter;

	namespace
	{
		/** The round of the boss rush, and the stage manager's modes its row of tornadoes reads. */
		constexpr int32 BossRushRound = 10, BrokenModeAtHalf = 2, BrokenModes[] = {3, 4};
		/** In the boss rush its row of tornadoes comes past these frames since the last. */
		constexpr uint32 RushRowWait = 2399;
		/** How far its short step goes toward or back from where it stands. */
		constexpr float ShortStepReach = 300.0f;
	}

	FWagner::FWagner(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its flying height within a spread of none.
		Height = Parameters.Float(Parameter::FlyHeight) + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FWagner::MapAnimation(int32 Request)
	{
		// Most of its poses are aloft only; a few have one of each.
		const auto Aloft = [this](int32 Pose, int32 Grounded) { return bAloft ? Pose : Grounded; };
		switch (Request)
		{
		case 10000: return Aloft(1, 0x13);
		case 10001: return Aloft(0x1D, 0x1E);
		case 10002: return Aloft(4, -1);
		case 10003: return Aloft(3, -1);
		case 10004: return Aloft(5, -1);
		case 10005: return Aloft(6, -1);
		case 10007: return Aloft(8, -1);
		case 10008: return Aloft(7, -1);
		case 10009: return Aloft(9, -1);
		case 10010: return Aloft(10, -1);
		case 10028: return 0x23;
		case 10030: return Grounded() ? Aloft(0x1F, 0x21) : 0x1F;
		case 10058: return Aloft(0x24, 0x27);
		case 10059: return 0x2A;
		case 10060: return 0x2C;
		case 10062: return Aloft(2, 0x15);
		default: return -1;
		}
	}

	std::array<float, 4> FWagner::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	FMoveSpeeds FWagner::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::MoveSpeed), Parameters.Float(Parameter::MoveGain),
			Parameters.Float(Parameter::MoveSlowing)};
	}

	int32 FWagner::IdleChoiceFrames(uint16) const
	{
		return static_cast<int32>(Parameters.Float(Parameter::IdleFrames));
	}

	bool FWagner::MayChooseAfter(uint16 Ended) const
	{
		// Its take-off or landing and its short step end ready to choose again.
		return FRefinedEnemy::MayChooseAfter(Ended) || (Ended & 0xFFFEu) == WagnerAction::TakeOff;
	}

	void FWagner::ClassBeforeStep()
	{
		// The force zones leave it where it is; the frames since its row of tornadoes run on outside the row.
		ObjectFlags[1] |= Object1::Anchored;
		if (Action() != WagnerAction::TornadoRow && RowWait != -1)
		{
			++RowWait;
		}
	}

	void FWagner::ActionChanging(uint16 Next)
	{
		// Idling on the ground, it no longer flies.
		if (Next == ObjectAction::Idle && Grounded())
		{
			bAloft = false;
		}
	}

	void FWagner::DressShot(int32 Kind, FShotLook& Look)
	{
		using namespace WagnerShot;
		const auto Own = [this, &Look](int32 Flying)
		{
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = Flying;
		};
		switch (Kind)
		{
		case Flame:
			Own(0x66);
			return;
		case FireRain:
			// A drop falling slowly, burning out where it lands.
			Own(100);
			Look.Poses[7] = 0x65;
			Look.Gravity = 0.14f;
			return;
		case Tornado:
			Own(99);
			return;
		case Fireball:
			Own(0x5F);
			return;
		default:
			return;
		}
	}

	bool FWagner::RowDue() const
	{
		// Never on the easiest difficulty. In the boss rush once enough frames have passed since the last; under the
		// stage manager's modes 3 and 4 as its gauge has just broken, under mode 2 then too at half its hit points or
		// less; in the story's stages never.
		if (Settings().Difficulty == EDifficulty::Easy)
		{
			return false;
		}
		if (Settings().Round == BossRushRound)
		{
			return RushRowWait < static_cast<uint32>(RowWait);
		}
		const int32 Mode = Settings().StageMode;
		if (Mode == BrokenModes[0] || Mode == BrokenModes[1])
		{
			return bGaugeBroken;
		}
		return Mode == BrokenModeAtHalf && bGaugeBroken && HitPointShare() <= 0.5f;
	}

	int32 FWagner::RowSecondEvery() const
	{
		// On the harder difficulties every 480 frames, on Normal every 600, in the boss rush every 480 on either; else,
		// and outside the stage manager's mode 4, never.
		constexpr int32 RushEvery = 480, HardEvery = 480, NormalEvery = 600, MadeMode = 4;
		const EDifficulty Difficulty = Settings().Difficulty;
		if (Difficulty == EDifficulty::Easy)
		{
			return 0;
		}
		if (Settings().Round == BossRushRound)
		{
			return RushEvery;
		}
		if (Settings().StageMode != MadeMode)
		{
			return 0;
		}
		return Difficulty == EDifficulty::Normal ? NormalEvery : HardEvery;
	}

	bool FWagner::ChooseAttacking()
	{
		if (Engaged == nullptr || !Engaged->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Of = MeasureTarget(*Engaged);
		int32 Chosen = bAloft ? ChooseAloft(Of) : ChooseOnGround(Of);
		if (RowDue())
		{
			Chosen = WagnerAction::TornadoRow;
			RowWait = 0;
		}
		bGaugeBroken = false;
		const auto Bounds = Ranges();
		if (Chosen == -1)
		{
			return false;
		}
		if (Chosen == WagnerAction::ShortStep)
		{
			// Back from its target when that is behind it or near, else toward it.
			const float Way = Of.bBehind || Of.Gap <= Bounds[1] ? -FacingX : FacingX;
			Point = {Body.Motion.Position[0] + Way * ShortStepReach, Body.Motion.Position[1]};
		}
		else if (Chosen == ObjectAction::Walk)
		{
			// Aloft only: back to its long range from near, right up from between its short and middle ranges, else to
			// its short range.
			if (!bAloft)
			{
				return false;
			}
			float Distance = Bounds[3];
			if (Bounds[1] < Of.Gap)
			{
				Distance = Of.Gap < Bounds[2] ? 0.0f : Bounds[1];
			}
			return OrderWalk(Distance, *Engaged, false);
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	int32 FWagner::ChooseAloft(const FTargetMeasure& Of)
	{
		using namespace WagnerAction;
		const auto Bounds = Ranges();
		Combat::FWeightedChoices Choices;
		if (Of.bBehind)
		{
			if (Of.Gap < Bounds[1])
			{
				Choices.Add(ObjectAction::Turn, 0x9999);
				Choices.Add(DivingTackle, 0x4CCC);
			}
			else
			{
				Choices.Add(ObjectAction::Turn, 0x7FFF);
				Choices.Add(ObjectAction::Walk, 0x3333);
			}
			Choices.Add(CirclingTackle, 0x1999);
		}
		else if (Of.Gap < Bounds[1])
		{
			Choices.Add(Bite, 0x3333);
			Choices.Add(FireBreath, 0x6666);
			Choices.Add(ObjectAction::Walk, 0x3333);
			Choices.Add(DivingTackle, 0x4CCC);
			Choices.Add(Tornado, 0x3333);
			Choices.Add(TakeOff, 0x1999);
		}
		else if (Of.Gap < Bounds[2])
		{
			Choices.Add(FireBreath, 0x6666);
			Choices.Add(-1, 0x3333);
			Choices.Add(DivingTackle, 0x4CCC);
			Choices.Add(Tornado, 0x3333);
			Choices.Add(TakeOff, 0x1999);
		}
		else if (Of.Gap < Bounds[3])
		{
			Choices.Add(FireBreath, 0x6666);
			Choices.Add(-1, 0x3333);
			Choices.Add(Tornado, 0x4CCC);
			Choices.Add(DivingTackle, 0x3333);
			Choices.Add(CirclingTackle, 0x1999);
		}
		else
		{
			Choices.Add(ObjectAction::Walk, 0x9999);
			Choices.Add(-1, 0x4CCC);
			Choices.Add(CirclingTackle, 0x1999);
		}
		// Its landing, whatever the measure.
		Choices.Add(TakeOff, 0x4CCC);
		return Choices.Pick(Random);
	}

	int32 FWagner::ChooseOnGround(const FTargetMeasure& Of)
	{
		using namespace WagnerAction;
		const auto Bounds = Ranges();
		Combat::FWeightedChoices Choices;
		if (Of.bBehind)
		{
			if (Of.Gap < Bounds[1])
			{
				Choices.Add(ObjectAction::Turn, 0x7FFF);
				Choices.Add(ShortStep, 0x4CCC);
				Choices.Add(FireRain, 0x1999);
				Choices.Add(CirclingTackle, 0x1999);
			}
			else
			{
				Choices.Add(ObjectAction::Turn, 0x1999);
			}
		}
		else if (Of.Gap < Bounds[1])
		{
			Choices.Add(Combo, 0x6666);
			Choices.Add(Bite, 0x4CCC);
			Choices.Add(Upper, 0x4CCC);
			Choices.Add(Fireballs, 0x3333);
			Choices.Add(FireRain, 0x1999);
			Choices.Add(DivingTackle, 0x1999);
		}
		else if (Of.Gap < Bounds[2])
		{
			Choices.Add(ShortStep, 0x7FFF);
			Choices.Add(DivingTackle, 0x4CCC);
			Choices.Add(Fireballs, 0x4CCC);
			Choices.Add(TakeOff, 0x1999);
			Choices.Add(CirclingTackle, 0x1999);
		}
		else if (Of.Gap < Bounds[3])
		{
			Choices.Add(ShortStep, 0x3333);
			Choices.Add(DivingTackle, 0x7FFF);
			Choices.Add(TakeOff, 0x3333);
			Choices.Add(CirclingTackle, 0x1999);
		}
		else
		{
			Choices.Add(TakeOff, 0x7FFF);
			Choices.Add(-1, 0x6666);
			Choices.Add(CirclingTackle, 0x1999);
		}
		// Its take-off, whatever the measure.
		Choices.Add(TakeOff, 0x4CCC);
		return Choices.Pick(Random);
	}
}
