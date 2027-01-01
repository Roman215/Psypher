#include "Simulation/Enemies/Goblin.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Text/GameTables.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** GOBLIN.*: its moves' speeds and decelerations, its throws, its leap, its ranges. */
		namespace Parameter
		{
			constexpr std::size_t SlashRate = 0xDDB, SlashSpeed = 0xDDC, SlashDeceleration = 0xDDD;
			constexpr std::size_t SecondSlashRate = 0xDDE, SecondSlashSpeed = 0xDDF, SecondSlashDeceleration = 0xDE0;
			constexpr std::size_t FinishSpeed = 0xDE1, FinishDeceleration = 0xDE2, DashSlashSpeed = 0xDE3;
			constexpr std::size_t BackstepSpeedX = 0xDE4, BackstepSpeedY = 0xDE5;
			constexpr std::size_t CounterSpeed = 0xDDA;
			constexpr std::size_t DaggerCount = 0xDE6, DaggerInterval = 0xDE7;
			constexpr std::size_t AirDaggerPairs = 0xDE8, AirDaggerAngle = 0xDE9;
			constexpr std::size_t LeapSpeedX = 0xDEA, LeapSpeedY = 0xDEB, LeapRise = 0xDEC;
			constexpr std::size_t LeapDaggerPairs = 0xDED, LeapDaggerAngle = 0xDEE;
			constexpr std::size_t QuickMoveSpeed = 0xDEF, ImageEvery = 0xDF1, ImageFrames = 0xDF2, ImageFade = 0xDF3;
			constexpr std::size_t RangeNearest = 0xDF4, RangeShort = 0xDF5, RangeMiddle = 0xDF6, RangeLong = 0xDF7;
			constexpr std::size_t FarHeight = 0xDF8, LimitHeight = 0xDF9;
			constexpr std::size_t RedIdleFrames = 0xDFA, RedBackstepSpeedX = 0xDFB, RedBackstepSpeedY = 0xDFC;
			constexpr std::size_t RedDaggerCount = 0xDFD, RedLeapDaggerPairs = 0xDFE, RedAirDaggerPairs = 0xDFF;
		}

		/** Its attacks: the slashes, the combination's finish, the dash slash's strike and its follow-through. */
		constexpr int32 SlashAttack = 0x215, SecondSlashAttack = 0x216, FinishAttack = 0x217;
		constexpr int32 DashAttack = 0x218, DashFollowAttack = 0x219;
		/** Where its slashes reach: ahead of it, up to its height. */
		constexpr std::array<float, 4> SlashZone{30.0f, -130.0f, 150.0f, 0.0f};
		/** The potion the red one throws: the burst. */
		constexpr int32 BurstPotion = 0x189;
		/** The box of its hand its daggers leave from. */
		constexpr uint32 HandBox = 3;
		/** Its fidgets, idling: three poses by a draw. */
		constexpr int32 Fidgets[] = {2, 4, 5};
		constexpr int32 FidgetWeights[] = {0x4CCC, 0x4CCC, 0x4CCC};
		/** The dagger it drops as it is knocked down: its delay, and its turn across at most. */
		constexpr int32 DropDelay = 5;
		constexpr float DropSpread = 0.3f;

		/** The goblin's animations by request: the common poses its body plays (10000 and 10020 are its own rules). */
		constexpr std::pair<int32, int32> GoblinAnimations[] = {
			{10001, 0x28}, {10002, 0x0B}, {10003, 0x0A}, {10004, 0x0C}, {10005, 0x0D}, {10007, 0x13}, {10008, 0x12},
			{10009, 0x14}, {10010, 0x15}, {10012, 0x0F}, {10013, 0x0E}, {10014, 0x10}, {10015, 0x11}, {10016, 0x16},
			{10017, 0x17}, {10018, 0x18}, {10019, 0x07}, {10021, 0x29}, {10022, 0x2A}, {10023, 0x2B}, {10028, 0x2C},
			{10029, 0x2E}, {10030, 0x2D}, {10031, 0x38}, {10032, 0x39}, {10033, 0x3E}, {10034, 0x3F}, {10046, 0x4A},
			{10047, 0x4C}, {10048, 0x4D}, {10050, 0x26}, {10051, 0x27}, {10058, 0x2F}, {10059, 0x30}, {10060, 0x31},
			{10061, 0x26}, {10062, 0x09}, {10080, 0x37}, {20000, 0x33}, {20001, 0x34}, {20002, 0x1C}, {20003, 0x1D},
			{20004, 0x1E}, {20005, 0x1F}, {20006, 0x21}, {20007, 0x22}, {20008, 0x23}, {20009, 0x24},
		};
	}

	FGoblin::FGoblin(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FGoblin::MapAnimation(int32 Request)
	{
		switch (Request)
		{
		case 10000:
			// Its idle pose, one of two by the word its making drew.
			return static_cast<int32>(Seed & 1u) * 2 + 1;
		case 10020:
		{
			// Its landing: from its fall, or else its own.
			const int32 Now = BodySprite.Animation;
			return Now == 7 || Now == 8 ? 8 : 0x19;
		}
		default:
			break;
		}
		for (const auto& [Asked, Index] : GoblinAnimations)
		{
			if (Asked == Request)
			{
				return Index;
			}
		}
		return -1;
	}

	int32 FGoblin::ChoosePart(int32 StageLevel) const
	{
		return StageLevel < 3 ? 1 : 0;
	}

	std::array<float, 4> FGoblin::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	bool FGoblin::GuardsHeldBack() const
	{
		return Part != 1;
	}

	std::array<float, 2> FGoblin::HopBackSpeed() const
	{
		return {Parameters.Float(IsRed() ? Parameter::RedBackstepSpeedX : Parameter::BackstepSpeedX),
			-Parameters.Float(IsRed() ? Parameter::RedBackstepSpeedY : Parameter::BackstepSpeedY)};
	}

	int32 FGoblin::IdleChoiceFrames(uint16 Ended) const
	{
		return IsRed() ? static_cast<int32>(Parameters.Float(Parameter::RedIdleFrames))
			: FRefinedEnemy::IdleChoiceFrames(Ended);
	}

	bool FGoblin::MayChooseAfter(uint16 Number) const
	{
		// The red one strikes on out of its quick move and its slashes.
		return FRefinedEnemy::MayChooseAfter(Number) || (IsRed() && (Number & 0xFFFCu) == GoblinAction::QuickMove);
	}

	const std::array<float, 4>* FGoblin::Zone(int32 Index) const
	{
		return Index == 0 ? &SlashZone : nullptr;
	}

	bool FGoblin::IdleStep(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Its idle pose, until past half its frames and the pose has run through: then a fidget.
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(MapAnimation(10000));
			}
			if (static_cast<float>(IdleFrames) * 0.5f < static_cast<float>(Sequence.Ages()[Level])
				&& (AnimationEnded() || BodySprite.MainTrackTurnedBack()))
			{
				Sequence.SetStep(Level, 1);
			}
			return true;
		case 1:
			// A fidget, by a draw; the idle waits for it to end.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Combat::WeightedPick(Random, Fidgets, FidgetWeights, 0xE664));
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 0);
			}
			return false;
		default:
			return false;
		}
	}

	void FGoblin::ActionChanging(uint16 Next)
	{
		// Knocked down, it drops a dagger from the top of its body, up and a little ahead.
		if (Next != ObjectAction::Down)
		{
			return;
		}
		const std::array<float, 2> Place = BodyTopCentre();
		const float Across = Combat::RandomBetween(Random, 0.0f, DropSpread) * FacingX;
		LaunchShot(GoblinShot::DroppedDagger, Place, {Across, -1.0f}, DropDelay);
	}

	void FGoblin::DressShot(int32 Kind, FShotLook& Look)
	{
		// Its daggers fly in its own body; the dropped one has a look of its own, and is struck back as another.
		if (static_cast<uint32>(Kind - GoblinShot::Dagger) >= 6u)
		{
			return;
		}
		Look = FShotLook{};
		Look.Animations = &Animations;
		Look.Poses[3] = Kind == GoblinShot::DroppedDagger ? 0x5D : 0x5C;
		Look.Poses[7] = 0x5B;
		if (Kind == GoblinShot::DroppedDagger)
		{
			Look.ReflectKind = GoblinShot::StruckDagger;
		}
	}

	int32 FGoblin::Choose(const FTargetMeasure& Of)
	{
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		if (Of.bBehind)
		{
			return ObjectAction::Turn;
		}
		// Within its short to long ranges and low enough, outside its first part, sometimes a leap with daggers.
		if (Part != 1 && std::min(Short, Long) <= Of.Gap && Of.Gap <= std::max(Short, Long) && Of.Height < Far
			&& Random.Next() % 100u < 30u)
		{
			return GoblinAction::JumpDaggers;
		}
		if (Short <= Of.Gap)
		{
			if (Middle <= Of.Gap)
			{
				return ObjectAction::Walk;
			}
			// Its daggers, unless the target stands too high above it.
			return Far <= Of.Height && Limit <= Of.Height ? -1 : GoblinAction::ThrowDaggers;
		}
		if (Far <= Of.Height)
		{
			constexpr int32 Choices[] = {ObjectAction::Walk, EnemyAction::HopBack};
			constexpr int32 Weights[] = {0xCCCC, 0x3333};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
		}
		constexpr int32 Choices[] = {GoblinAction::Slash, GoblinAction::SecondSlash, ObjectAction::Walk};
		constexpr int32 Weights[] = {0x6666, 0x6666, 0x3333};
		return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
	}

	int32 FGoblin::ChooseRed(const FTargetMeasure& Of, uint16 Ended)
	{
		namespace Own = GoblinAction;
		constexpr int32 Walk = ObjectAction::Walk, Turn = ObjectAction::Turn, HopBack = EnemyAction::HopBack;
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		if (Ended == Own::QuickMove)
		{
			// Darted in, its target at its reach: it slashes on.
			if (TargetInZone(Engaged, 0))
			{
				constexpr int32 Choices[] = {Own::Combination, Own::Slash, Own::SecondSlash};
				constexpr int32 Weights[] = {0x6666, 0x4CCC, 0x4CCC};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
		}
		else if (Own::Slash <= Ended && Ended <= Own::Combination && !Of.bBehind)
		{
			// Having slashed, it hops back.
			return HopBack;
		}
		if (Of.bBehind)
		{
			if (Of.Gap < Short)
			{
				constexpr int32 Choices[] = {Turn, HopBack};
				constexpr int32 Weights[] = {0x4CCC, 0xB332};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			return Turn;
		}
		if (Short <= Of.Gap)
		{
			if (Middle <= Of.Gap)
			{
				if (Long <= Of.Gap)
				{
					constexpr int32 Choices[] = {Walk, Own::QuickMove};
					constexpr int32 Weights[] = {0x9999, 0x6666};
					return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
				}
				if (Of.Height < Far)
				{
					constexpr int32 Choices[] = {Own::JumpDaggers, Walk, Own::QuickMove};
					constexpr int32 Weights[] = {0x6666, 0x4CCC, 0x4CCC};
					return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
				}
				return -1;
			}
			if (Far <= Of.Height)
			{
				if (Of.Height < Limit)
				{
					constexpr int32 Choices[] = {Own::JumpDaggers, Own::AirDaggers, HopBack, Own::QuickMove, Walk};
					constexpr int32 Weights[] = {0x4CCC, 0x4CCC, 0x3333, 0x1999, 0x1999};
					return Combat::WeightedPick(Random, Choices, Weights, 0xFFFD);
				}
				return -1;
			}
			constexpr int32 Choices[] = {Own::ThrowDaggers, Own::DashSlash, HopBack, Own::QuickMove, Walk};
			constexpr int32 Weights[] = {0x6666, 0x4CCC, 0x4CCC, 0x3333, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0x14CCA);
		}
		if (Far <= Of.Height)
		{
			constexpr int32 Choices[] = {HopBack, Walk, Own::QuickMove};
			constexpr int32 Weights[] = {0x9999, 0x4CCC, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		constexpr int32 Choices[] = {Own::Combination, Own::Slash, Own::SecondSlash, Own::DashSlash, HopBack, Own::QuickMove};
		constexpr int32 Weights[] = {0x6666, 0x1999, 0x1999, 0x1999, 0x3333, 0x1999};
		return Combat::WeightedPick(Random, Choices, Weights, 0xFFFD);
	}

	int32 FGoblin::ChooseItem(const FTargetMeasure& Of)
	{
		// On the ground, the battle with an item to spare and its target ahead between its short and long ranges: the
		// burst, drawn from a list of one.
		if (!Grounded() || Objects == nullptr || !Objects->Battle().ItemSlotFree(Settings().Difficulty))
		{
			return -1;
		}
		const auto Bounds = Ranges();
		if (Of.bBehind || Of.Gap <= Bounds[1] || Bounds[3] <= Of.Gap)
		{
			return -1;
		}
		Random.Next();
		ItemToUse = BurstPotion;
		return EnemyAction::UseItem;
	}

	bool FGoblin::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		int32 Chosen = IsRed() && ItemWait == 0 ? ChooseItem(Measure) : -1;
		if (Chosen < 0)
		{
			Chosen = IsRed() ? ChooseRed(Measure, ChosenAfter) : Choose(Measure);
		}
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		switch (Chosen)
		{
		case -1:
			return false;
		case ObjectAction::Walk:
		{
			// Close, it walks out to between its middle and long ranges; beyond its long range, to between its short
			// and middle; beyond its middle, to within its short; between them, right up to the target.
			float Distance = 0.0f;
			if (Measure.Gap <= Short)
			{
				Distance = Combat::RandomBetween(Random, Middle, Long);
			}
			else if (Long <= Measure.Gap)
			{
				Distance = Combat::RandomBetween(Random, Short, Middle);
			}
			else if (Middle <= Measure.Gap)
			{
				Distance = Combat::RandomBetween(Random, 0.0f, Short);
			}
			return OrderWalk(Distance, *Target, false);
		}
		case GoblinAction::QuickMove:
			// It darts to its target's place, or short of it when already close.
			Point = Measure.Place;
			if (Measure.Gap <= Middle)
			{
				Point[0] = Measure.Place[0] + Middle * Measure.Side;
			}
			break;
		case EnemyAction::UseItem:
			Objects->Battle().TakeItemSlot(*this, EnemyAction::UseItem, Settings().Difficulty);
			break;
		case EnemyAction::HopBack:
			if (Measure.bBehind)
			{
				FacingX = -FacingX;
			}
			break;
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FGoblin::ClassAction(uint16 Number)
	{
		bool bDone = false;
		switch (Number)
		{
		case GoblinAction::QuickMove:
			bDone = QuickMove(Parameters.Float(Parameter::QuickMoveSpeed), 1, MapAnimation(10013), MapAnimation(10012),
				MapAnimation(10014), -1, Point, Parameters.Int(Parameter::ImageEvery),
				Parameters.Int(Parameter::ImageFrames), Parameters.Int(Parameter::ImageFade), false);
			break;
		case GoblinAction::Slash:
			bDone = SlashAction(SlashAttack, 1, Parameters.Float(Parameter::SlashRate), Parameters.Float(Parameter::SlashSpeed),
				Parameters.Float(Parameter::SlashDeceleration), 0x41, 0x42, 0x43);
			break;
		case GoblinAction::SecondSlash:
			bDone = SlashAction(SecondSlashAttack, 1, Parameters.Float(Parameter::SecondSlashRate),
				Parameters.Float(Parameter::SecondSlashSpeed), Parameters.Float(Parameter::SecondSlashDeceleration), 0x45,
				0x47, 0x48);
			break;
		case GoblinAction::Combination:
			// Its two slashes and its finish, one after another at level 2.
			switch (Sequence.Steps()[1])
			{
			case 0:
			case 1:
			{
				const bool bFirst = Sequence.Steps()[1] == 0;
				const bool bStruck = bFirst
					? SlashAction(SlashAttack, 2, Parameters.Float(Parameter::SlashRate), Parameters.Float(Parameter::SlashSpeed),
						Parameters.Float(Parameter::SlashDeceleration), 0x41, 0x42, -1)
					: SlashAction(SecondSlashAttack, 2, Parameters.Float(Parameter::SecondSlashRate),
						Parameters.Float(Parameter::SecondSlashSpeed), Parameters.Float(Parameter::SecondSlashDeceleration), 0x46,
						0x47, -1);
				if (bStruck)
				{
					Sequence.SetStep(1, static_cast<uint16>(Sequence.Steps()[1] + 1));
				}
				break;
			}
			case 2:
				bDone = SlashAction(FinishAttack, 2, 1.0f, Parameters.Float(Parameter::FinishSpeed),
					Parameters.Float(Parameter::FinishDeceleration), -1, 0x4C, 0x4D);
				break;
			default:
				break;
			}
			break;
		case GoblinAction::DashSlash:
			bDone = DashSlashAction();
			break;
		case GoblinAction::ThrowDaggers:
			bDone = AttackSequence(1.0f, 0.0f, 0.5f, 1, 0x4F, 0x50, 0x51, -1, -1, false);
			if (bDone)
			{
				EndAction(0);
			}
			if (ShotPointPosed())
			{
				ThrowDaggers();
			}
			return;
		case GoblinAction::AirDaggers:
			bDone = AttackSequence(1.0f, 0.0f, 0.5f, 1, 0x57, 0x58, 0x59, -1, -1, false);
			if (bDone)
			{
				EndAction(0);
			}
			if (ShotPointPosed())
			{
				FanDaggers(-1.0f);
			}
			return;
		case GoblinAction::JumpDaggers:
		{
			const std::array<float, 2> Leap{Parameters.Float(Parameter::LeapSpeedX) * FacingX,
				-Parameters.Float(Parameter::LeapSpeedY)};
			bDone = JumpAttack(Parameters.Float(Parameter::LeapRise), 1, MapAnimation(10016), MapAnimation(10017), 0x53,
				0x54, 0x55, MapAnimation(10018), MapAnimation(10020), Leap, false);
			if (bDone)
			{
				EndAction(0);
			}
			if (ShotPointPosed())
			{
				FanDaggers(1.0f);
			}
			return;
		}
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	bool FGoblin::SlashAction(int32 Attack, uint32 Level, float StartRate, float Speed, float Deceleration, int32 WindUp,
		int32 Active, int32 Recovery)
	{
		AttackId = Attack;
		return AttackSequence(StartRate, Speed, Deceleration, Level, WindUp, Active, Recovery, -1, -1, false);
	}

	bool FGoblin::DashSlashAction()
	{
		constexpr uint32 Level = 1;
		constexpr uint32 StrikeEvent = 1u << 5;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(Level + 1, 0x5F))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x60);
				VelocityX = Parameters.Float(Parameter::DashSlashSpeed) * FacingX;
			}
			Drag = 0.0f;
			AttackId = DashAttack;
			if (AnimationEnded() || (BodyEvents.Flags & StrikeEvent) != 0)
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			AttackId = DashFollowAttack;
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 3:
			return PlayToEnd(Level + 1, 0x61);
		default:
			return false;
		}
	}

	void FGoblin::ThrowDaggers()
	{
		const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0);
		if (!Hand)
		{
			return;
		}
		// A row of daggers its way, each an interval later.
		const int32 Interval = Parameters.Int(Parameter::DaggerInterval);
		const int32 Count = Parameters.Int(IsRed() ? Parameter::RedDaggerCount : Parameter::DaggerCount);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			LaunchShot(IsRed() ? GoblinShot::RedDagger : GoblinShot::Dagger, *Hand, {FacingX, 0.0f}, Index * Interval);
		}
	}

	void FGoblin::FanDaggers(float Vertical)
	{
		const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0);
		if (!Hand)
		{
			return;
		}
		// One along its way (ahead and up, or from a leap ahead and down), then pairs turned a further angle each side.
		const bool bLeap = 0.0f < Vertical;
		const std::array<float, 2> Way{FacingX, Vertical};
		const int32 Kind = IsRed() ? GoblinShot::RedAirDagger : GoblinShot::AirDagger;
		LaunchShot(Kind, *Hand, Way);
		const int32 Angle = Parameters.Int(bLeap ? Parameter::LeapDaggerAngle : Parameter::AirDaggerAngle);
		const int32 Pairs = Parameters.Int(bLeap
			? (IsRed() ? Parameter::RedLeapDaggerPairs : Parameter::LeapDaggerPairs)
			: (IsRed() ? Parameter::RedAirDaggerPairs : Parameter::AirDaggerPairs));
		const auto Quarter = GameQuarterSine();
		int32 Ahead = Angle, Back = -Angle;
		for (int32 Pair = 0; Pair < Pairs; ++Pair)
		{
			for (const int32 Degrees : {Ahead, Back})
			{
				std::array<float, 2> Turned = Way;
				Simulation::TurnPoint(Quarter, static_cast<float>(Degrees) * 0.017453292f, Turned[0], Turned[1]);
				LaunchShot(Kind, *Hand, Turned);
			}
			Ahead += Angle;
			Back -= Angle;
		}
	}

	bool FGoblin::CounterStep(uint32 Level)
	{
		AttackId = CounterAttack();
		return AttackSequence(1.0f, Parameters.Float(Parameter::CounterSpeed),
			Parameters.Float(Parameter::FinishDeceleration), Level, 0x4A, 0x4C, 0x4D, -1, -1, false);
	}
}
