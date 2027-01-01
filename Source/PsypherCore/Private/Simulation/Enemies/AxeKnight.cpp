#include "Simulation/Enemies/AxeKnight.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		namespace Parameter
		{
			constexpr std::size_t IdleFrames = 0xA03;
			constexpr std::size_t SlashRate = 0xA04, ShortSwingRate = 0xA05, UpperRate = 0xA06, SwingRate = 0xA07;
			constexpr std::size_t ThrustRate = 0xA08, WaveCount = 0xA09, WaveDelay = 0xA0A, WaveSpacing = 0xA0B,
				WaveStep = 0xA0C;
			constexpr std::size_t SmashSpeed = 0xA0E, BashSpeed = 0xA0F;
			constexpr std::size_t PressSpeed = 0xA10, PressWait = 0xA11;
			constexpr std::size_t RollSwingFrames = 0xA12;
			constexpr std::size_t RangeNearest = 0xA13, RangeShort = 0xA14, RangeMiddle = 0xA15, RangeLong = 0xA16;
			constexpr std::size_t RollStaggerRate = 0xA19, RollDownRate = 0xA1A;
		}

		/** Its poses by the request each answers. */
		struct FPose
		{
			int32 Request, Animation;
		};
		constexpr FPose Poses[] = {
			{10000, 0}, {10001, 0x26}, {10002, 4}, {10003, 3}, {10004, 5}, {10005, 6}, {10006, 7}, {10007, 9},
			{10008, 8}, {10009, 10}, {10010, 0xB}, {10011, 0xC}, {10012, 0xE}, {10013, 0xD}, {10014, 0xF},
			{10015, 0x12}, {10016, 0x55}, {10017, 0x56}, {10018, 0x57}, {10019, 0x5A}, {10020, 0x58}, {10021, 0x27},
			{10022, 0x28}, {10024, 0x29}, {10025, 0x2A}, {10026, 0x2B}, {10028, 0x2F}, {10029, 0x31}, {10030, 0x30},
			{10031, 0x3E}, {10032, 0x3F}, {10033, 0x40}, {10034, 0x41}, {10047, 0x42}, {10048, 0x1D}, {10050, 0x32},
			{10051, 0x33}, {10058, 0x2C}, {10059, 0x2D}, {10060, 0x2E}, {10061, 0x32}, {10062, 2}, {10070, 0x3B},
			{10071, 0x3C}, {10072, 0x3D}, {10073, 0x38}, {10074, 0x39}, {10075, 0x3A}, {10080, 0x37}, {20000, 0x35},
			{20001, 0x36},
		};

		/** Its zones (boxes about its body, turned with it): its slash's reach ahead, its smash's further ahead, and
		 * the space above it. */
		constexpr std::array<float, 4> Zones[] = {
			{280.0f, -300.0f, 380.0f, 0.0f},
			{600.0f, -300.0f, 700.0f, 0.0f},
			{-300.0f, -200.0f, 400.0f, -100.0f},
		};

		/** Its attacks: its slash, short swing, upper swing, swing and bash; its thrust into the ground; its smash; its
		 * rolling swing's two; its press falling and landing. */
		constexpr int32 SlashAttack = 0xA, ShortSwingAttack = 0xC, UpperAttack = 0x10, SwingAttack = 0x11,
			BashAttack = 0xB, ThrustAttack = 0xF, SmashAttack = 0x15, RollAttack = 0xD, RollOnAttack = 0xE,
			PressFallAttack = 0x13, PressLandAttack = 0x14;
		/** The frames its smash winds up more (the game's own number: its charge parameter is read by nothing). */
		constexpr int32 SmashWindUp = 60;
		/** Its rolling swing stops of itself, its target out of reach, after this many frames. */
		constexpr uint32 RollSwingGiveUp = 120;
		/** The items it takes up. */
		constexpr int32 Mist = 0x179, Stones = 0x18C, Blessing = 0x185;
	}

	FAxeKnight::FAxeKnight(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		Body.Motion.ContactFlags |= Contact::MovesByPose;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FAxeKnight::MapAnimation(int32 Request)
	{
		for (const FPose& Pose : Poses)
		{
			if (Pose.Request == Request)
			{
				return Pose.Animation;
			}
		}
		return -1;
	}

	std::array<float, 4> FAxeKnight::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	const std::array<float, 4>* FAxeKnight::Zone(int32 Index) const
	{
		return 0 <= Index && Index < 3 ? &Zones[Index] : nullptr;
	}

	int32 FAxeKnight::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return static_cast<int32>(Parameters.Float(Parameter::IdleFrames));
	}

	bool FAxeKnight::MayChooseAfter(uint16 Number) const
	{
		return FRefinedEnemy::MayChooseAfter(Number) || Number == AxeKnightAction::Bash;
	}

	void FAxeKnight::DressShot(int32 Kind, FShotLook& Look)
	{
		// The common effects' looks, each of two by a draw.
		int32 First = 0;
		switch (Kind)
		{
		case AxeKnightShot::SmashShock:
			First = 0x2B;
			break;
		case AxeKnightShot::GroundWave:
			First = 0x37;
			break;
		default:
			return;
		}
		Look = FShotLook{};
		Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
		Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) + First;
	}

	int32 FAxeKnight::Choose(const FTargetMeasure& Of)
	{
		using namespace AxeKnightAction;
		const auto Bounds = Ranges();
		const float Nearest = Bounds[0], Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const auto Chance = [this](uint32 Percent)
		{
			return Random.Next() % 100u < Percent;
		};
		// Its zones first: high above it its rolling swing, further ahead its smash, at its reach its slash.
		if (TargetInZone(Target, 2) && Chance(10))
		{
			return AxeKnightAction::RollSwing;
		}
		if (TargetInZone(Target, 1) && Chance(50))
		{
			return Smash;
		}
		if (TargetInZone(Target, 0) && Chance(70))
		{
			return Slash;
		}
		if (Of.bBehind)
		{
			if (Nearest <= Of.Gap)
			{
				constexpr int32 Choices[] = {ObjectAction::Turn, GroundThrust, HipPress};
				constexpr int32 Weights[] = {0xB332, 0x3333, 0x1999};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			constexpr int32 Choices[] = {ObjectAction::Turn, ObjectAction::Walk, Swing, GroundThrust};
			constexpr int32 Weights[] = {0x9999, 0x3333, 0x1999, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		// Ahead, its item's wait out and its target within its long range: an item.
		if (ItemWait == 0 && Of.Gap < Long)
		{
			return EnemyAction::UseItem;
		}
		if (Of.Gap < Nearest)
		{
			constexpr int32 Choices[] = {Bash, ShortSwing, Upper, ObjectAction::Guard, ObjectAction::Walk};
			constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x1999, 0xCCC, 0xCCC};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFC);
		}
		if (Of.Gap < Short)
		{
			constexpr int32 Choices[] = {ShortSwing, Upper, ObjectAction::Walk, ObjectAction::Guard};
			constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x1999, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFD);
		}
		if (Middle <= Of.Gap)
		{
			return ObjectAction::Walk;
		}
		constexpr int32 Choices[] = {ObjectAction::Walk, HipPress};
		constexpr int32 Weights[] = {0xB332, 0x4CCC};
		return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
	}

	int32 FAxeKnight::ChooseItem(const FTargetMeasure& Of)
	{
		// Its target ahead within its long range: the mist, the stones or a blessing; else (or none) the blessing while it
		// is hale, below four fifths of its hit points one of five (the heal among them).
		const float Share = HitPointShare();
		int32 Item = 0;
		if (!Of.bBehind && Of.Gap < Ranges()[3])
		{
			constexpr int32 Choices[] = {Mist, Stones, Blessing};
			constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x3333};
			Item = Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		if (Item != 0)
		{
			return Item;
		}
		if (0.8f <= Share)
		{
			return Blessing;
		}
		constexpr int32 Choices[] = {0x21, 0x23, 0x25, 0xD8, 0x17E};
		constexpr int32 Weights[] = {0x3333, 0x3333, 0x3333, 0x3333, 0x3333};
		return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
	}

	bool FAxeKnight::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		const int32 Chosen = Choose(Measure);
		switch (Chosen)
		{
		case -1:
			return false;
		case EnemyAction::UseItem:
			ItemToUse = ChooseItem(Measure);
			break;
		case ObjectAction::Walk:
		{
			// In to its short range from its nearest, to its middle range from its short one, else right up.
			const auto Bounds = Ranges();
			const float Distance = Measure.Gap <= Bounds[0] ? Bounds[1] : (Measure.Gap <= Bounds[1] ? Bounds[2] : 0.0f);
			return OrderWalk(Distance, *Target, false);
		}
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FAxeKnight::ClassAction(uint16 Number)
	{
		using namespace AxeKnightAction;
		static constexpr uint32 Level = 1;
		bool bDone = false;
		const auto Strike = [this](int32 Attack, std::size_t Rate, int32 WindUp, int32 Active, int32 Recovery)
		{
			AttackId = Attack;
			return AttackSequence(Parameters.Float(Rate), 0.0f, 0.5f, Level, WindUp, Active, Recovery, -1, -1, false);
		};
		switch (Number)
		{
		case Slash:
			bDone = Strike(SlashAttack, Parameter::SlashRate, 0x43, 0x44, 0x45);
			break;
		case ShortSwing:
			bDone = Strike(ShortSwingAttack, Parameter::ShortSwingRate, 0x49, 0x4A, 0x4B);
			break;
		case Upper:
			bDone = Strike(UpperAttack, Parameter::UpperRate, 0x18, 0x19, 0x1A);
			break;
		case AxeKnightAction::Swing:
			bDone = Strike(SwingAttack, Parameter::SwingRate, 0x1B, 0x1C, 0x1D);
			break;
		case Bash:
			AttackId = BashAttack;
			bDone = AttackSequence(1.0f, Parameters.Float(Parameter::BashSpeed), 0.5f, Level, 0x46, 0x47, 0x48, -1, -1,
				false);
			break;
		case AxeKnightAction::GroundThrust:
			GroundThrustAction();
			return;
		case Smash:
			SmashAction();
			return;
		case HipPress:
		{
			// Down on the place of the target it is set on (its own, with none).
			const std::array<float, 2> Under = Engaged != nullptr ? Engaged->Body.Motion.Position : Body.Motion.Position;
			bDone = DropAttack(Parameters.Float(Parameter::PressSpeed), Level + 1, 0x22, 0x23, 0x24, 0x25, Under,
				PressFallAttack, PressLandAttack, static_cast<uint32>(Parameters.Int(Parameter::PressWait)), -1);
			break;
		}
		case AxeKnightAction::RollSwing:
		{
			// Hard to stagger or knock down meanwhile.
			StaggerRate = Parameters.Float(Parameter::RollStaggerRate);
			DownRate = Parameters.Float(Parameter::RollDownRate);
			const bool bTimeOut = static_cast<float>(Parameters.Int(Parameter::RollSwingFrames))
				< static_cast<float>(Sequence.Ages()[0]);
			bDone = RollSwingSteps(Level, bTimeOut);
			break;
		}
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	void FAxeKnight::GroundThrustAction()
	{
		constexpr uint32 Level = 1;
		AttackId = ThrustAttack;
		if (AttackSequence(Parameters.Float(Parameter::ThrustRate), 0.0f, 0.5f, Level, 0x13, 0x14, 0x15, -1, -1, false))
		{
			EndAction(0);
		}
		if (!ShotPointPosed())
		{
			return;
		}
		if (const std::optional<std::array<float, 2>> Head = BoxCorner(3, 0))
		{
			// A row of waves either way along the ground from its axe's head, each further and later.
			const float Spacing = Parameters.Float(Parameter::WaveSpacing), Step = Parameters.Float(Parameter::WaveStep);
			const int32 Count = Parameters.Int(Parameter::WaveCount), Delay = Parameters.Int(Parameter::WaveDelay);
			LaunchGroundRow(AxeKnightShot::GroundWave, *Head, Spacing, Step, 1.0f, 0.0f, Count, 0, Delay, 1);
			LaunchGroundRow(AxeKnightShot::GroundWave, *Head, -Spacing, Step, 1.0f, 0.0f, Count, 0, Delay, 1);
		}
	}

	void FAxeKnight::SmashAction()
	{
		constexpr uint32 Level = 1;
		AttackId = SmashAttack;
		if (AttackSequence(1.0f, Parameters.Float(Parameter::SmashSpeed), 0.5f, Level, 0x1F, 0x20, 0x21, SmashWindUp, -1,
				false))
		{
			EndAction(0);
		}
		if (!ShotPointPosed())
		{
			return;
		}
		if (const std::optional<std::array<float, 2>> Head = BoxCorner(3, 0))
		{
			// Its shock along the ground ahead, from no further than a step from its axe's head.
			constexpr float ShockStep = 60.0f;
			LaunchGroundShot(AxeKnightShot::SmashShock, *Head, {FacingX, 0.0f}, 0, 1.0f, (*Head)[1], ShockStep);
		}
	}

	bool FAxeKnight::RollSwingSteps(uint32 Level, bool bTimeOut)
	{
		const bool bAbove = TargetInZone(Engaged, 2);
		const auto Ahead = [this]
		{
			return Engaged == nullptr || LiesAhead(Engaged->Body.Motion.Position[0]);
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(Level + 1, 0x50))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
		{
			// Swung round: on at its strike while its target is ahead of it and not above; else, its time out (or 120
			// frames of the swing with its target out of reach), over as the pose comes round.
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x51);
			}
			AttackId = RollAttack;
			if (static_cast<float>(EventTime(9)) == BodySprite.Time && !bAbove && Ahead())
			{
				Sequence.SetStep(Level, 2);
				return false;
			}
			if (!bAbove && !bTimeOut)
			{
				bTimeOut = RollSwingGiveUp < Sequence.Ages()[Level];
			}
			const bool bRound = BodySprite.MainTrackTurnedBack();
			if (bTimeOut && bRound)
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		}
		case 2:
		{
			// Rolling on by its pose's motion while its target stays ahead.
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x52);
			}
			AttackId = RollOnAttack;
			if (!bAbove && !bTimeOut && !NotFacing(Engaged))
			{
				BodySprite.MainTrackTurnedBack();
			}
			else
			{
				if (!bAbove && !bTimeOut)
				{
					bTimeOut = RollSwingGiveUp < Sequence.Ages()[Level];
				}
				const bool bRound = BodySprite.MainTrackTurnedBack();
				if (bTimeOut && bRound)
				{
					Sequence.SetStep(Level, 3);
				}
			}
			SetVelocity({PoseMotion()[0], 0.0f});
			return false;
		}
		case 3:
			return PlayToEnd(Level + 1, 0x54);
		default:
			return false;
		}
	}
}
