#include "Simulation/Enemies/Berserker.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/Dwarf.h"
#include "Simulation/Enemies/Valkyrie.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Text/GameTables.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		namespace Parameter
		{
			constexpr std::size_t IdleFrames = 0xFC1, JumpAcross = 0xFC2, JumpUp = 0xFC3, HopBackAcross = 0xFC4,
				HopBackUp = 0xFC5;
			constexpr std::size_t SlashRate = 0xFC6, SlashSpeed = 0xFC7, LeapSlashPace = 0xFC8;
			constexpr std::size_t TackleRate = 0xFC9, TackleSpeed = 0xFCA, TackleSlowing = 0xFCB;
			constexpr std::size_t SlideRate = 0xFCC, SlideFrames = 0xFCD, SlideSpeed = 0xFCE, SlideSlowing = 0xFCF;
			constexpr std::size_t BashWindUp = 0xFD0, BashSpeed = 0xFD1, BashSlowing = 0xFD2;
			constexpr std::size_t ThrowRate = 0xFD3, ThrowAngle = 0xFD4, ThrowPairs = 0xFD5, AxeBounces = 0xFD7;
			constexpr std::size_t AirThrowWindUp = 0xFD8, AirThrowAngle = 0xFD9, AirThrowPairs = 0xFDA;
			constexpr std::size_t LeapingThrowAcross = 0xFDB, LeapingThrowUp = 0xFDC, LeapingThrowRise = 0xFDD,
				LeapingThrowAngle = 0xFDE, LeapingThrowPairs = 0xFDF;
			constexpr std::size_t StraightCharge = 0xFE0, StraightCooldown = 0xFE1;
			constexpr std::size_t ArchCharge = 0xFE4, ArchCooldown = 0xFE5, ArchGravity = 0xFE6, ArchFrames = 0xFE7;
			constexpr std::size_t RangeNearest = 0xFE8, RangeShort = 0xFE9, RangeMiddle = 0xFEA, RangeLong = 0xFEB,
				FarHeight = 0xFEC, LimitHeight = 0xFED;
			constexpr std::size_t DrumWindUp = 0xFEE, DrumFrames = 0xFEF, DrumInterval = 0xFF0;
		}

		/** Its poses by the request each answers. */
		struct FPose
		{
			int32 Request, Animation;
		};
		constexpr FPose Poses[] = {
			{10000, 1}, {10001, 0x3A}, {10002, 4}, {10003, 3}, {10004, 5}, {10005, 6}, {10006, 7}, {10007, 9},
			{10008, 8}, {10009, 0xA}, {10010, 0xB}, {10011, 0xC}, {10016, 0x3C}, {10017, 0x3D}, {10018, 0x3E},
			{10019, 0x3E}, {10020, 0x3F}, {10021, 0x4C}, {10022, 0x4D}, {10023, 0x4E}, {10028, 0x55}, {10029, 0x57},
			{10030, 0x65}, {10031, 0xD}, {10032, 0xE}, {10033, 0x10}, {10034, 0x16}, {10035, 0x11}, {10036, 0x12},
			{10037, 0x13}, {10038, 0x14}, {10039, 0x15}, {10046, 0x18}, {10047, 0x19}, {10048, 0x1A}, {10050, 0x59},
			{10058, 0x48}, {10059, 0x49}, {10060, 0x4A}, {10061, 0x59}, {10062, 2}, {10073, 0x5E}, {10074, 0x5F},
			{10075, 0x60}, {10080, 0x61}, {10082, 0x5D}, {20000, 0x5A}, {20001, 0x5B}, {20006, 0x43}, {20007, 0x44},
			{20008, 0x45}, {20009, 0x46},
		};

		/** Its attacks: its slash, its leaping slash's landing, its tackle and the charge's, its slide, its shield bash. */
		constexpr int32 SlashAttack = 0x3E, LeapSlashAttack = 0x3F, TackleAttack = 0x41, ChargeAttack = 0x6C,
			SlideAttack = 0x42, ShieldBashAttack = 0x43;

		/** The scripted modes it draws among: none, its drum list, the list that takes up an item. */
		constexpr uint16 DrumList = 140, ItemList = 146;
	}

	FBerserker::FBerserker(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		Body.Motion.ContactFlags |= Contact::MovesByPose;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FBerserker::MapAnimation(int32 Request)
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

	std::array<float, 4> FBerserker::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	std::array<float, 2> FBerserker::HopBackSpeed() const
	{
		return {Parameters.Float(Parameter::HopBackAcross), -Parameters.Float(Parameter::HopBackUp)};
	}

	int32 FBerserker::IdleChoiceFrames(uint16) const
	{
		return static_cast<int32>(Parameters.Float(Parameter::IdleFrames));
	}

	bool FBerserker::MayChooseAfter(uint16 Number) const
	{
		// Also after its guarded move, its slide and its shield bash.
		const uint32 Own = static_cast<uint32>(Number - BerserkerAction::GuardedMove);
		return FRefinedEnemy::MayChooseAfter(Number) || (Own < 6 && ((0x31u >> Own) & 1u) != 0);
	}

	void FBerserker::ClassBeforeStep()
	{
		if (0 < DrumWait)
		{
			--DrumWait;
		}
	}

	int32 FBerserker::Choose(const FTargetMeasure& Of)
	{
		using namespace BerserkerAction;
		constexpr int32 Walk = ObjectAction::Walk, Jump = ObjectAction::Jump, Guard = ObjectAction::Guard,
			Turn = ObjectAction::Turn, HopBack = EnemyAction::HopBack;
		const auto Bounds = Ranges();
		const float Nearest = Bounds[0], Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		const float Gap = Of.Gap;
		if (Of.bBehind)
		{
			// Its target behind it: a turn, or (close) its throw leaping back.
			if (Short <= Gap)
			{
				constexpr int32 Choices[] = {Turn, Walk};
				constexpr int32 Weights[] = {0x9999, 0x6666};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
			}
			constexpr int32 Choices[] = {Turn, LeapingThrow};
			constexpr int32 Weights[] = {0xB332, 0x4CCC};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		const bool bFar = Far <= Of.Height, bLimit = Limit <= Of.Height;
		if (Nearest <= Gap && Short <= Gap && Middle <= Gap)
		{
			// Beyond its middle range: up to it, or (in reach below the far height) a leap, tackle or throw.
			if (Long <= Gap || bFar)
			{
				constexpr int32 Choices[] = {Walk, Jump};
				constexpr int32 Weights[] = {0x9999, 0x6666};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
			}
			constexpr int32 Choices[] = {Tackle, LeapSlash, AirThrow, StraightThrow};
			constexpr int32 Weights[] = {0x3FFF, 0x3FFF, 0x3FFF, 0x3FFF};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFC);
		}
		if (Nearest <= Gap && Short <= Gap)
		{
			// Within its middle range: its throws, or closing in on its guard when its target stands high above.
			if (bFar)
			{
				if (bLimit)
				{
					constexpr int32 Choices[] = {Walk, GuardedMove, Guard};
					constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x3333};
					return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
				}
				constexpr int32 Choices[] = {AirThrow, ArchedThrow, Guard};
				constexpr int32 Weights[] = {0xB332, 0x3333, 0x1999};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			constexpr int32 Choices[] = {Throw, StraightThrow, ArchedThrow, Guard};
			constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x1999, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFD);
		}
		if (Nearest <= Gap)
		{
			// Within its short range.
			if (bFar)
			{
				if (bLimit)
				{
					constexpr int32 Choices[] = {Walk, HopBack, GuardedMove, Guard};
					constexpr int32 Weights[] = {0x4CCC, 0x4CCC, 0x4CCC, 0x1999};
					return Combat::WeightedPick(Random, Choices, Weights, 0xFFFD);
				}
				constexpr int32 Choices[] = {AirThrow, ArchedThrow, HopBack, Guard};
				constexpr int32 Weights[] = {0x7FFF, 0x3333, 0x3333, 0x1999};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			constexpr int32 Choices[] = {Throw, StraightThrow, LeapingThrow, Slide, Jump, Guard};
			constexpr int32 Weights[] = {0x4CCC, 0x1999, 0x3333, 0x3333, 0x1999, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFD);
		}
		// Within its nearest range: its blows, or away.
		if (bFar)
		{
			if (bLimit)
			{
				constexpr int32 Choices[] = {Walk, HopBack, GuardedMove, Guard};
				constexpr int32 Weights[] = {0x4CCC, 0x4CCC, 0x4CCC, 0x1999};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFD);
			}
			constexpr int32 Choices[] = {AirThrow, HopBack, GuardedMove, Guard};
			constexpr int32 Weights[] = {0x7FFF, 0x3333, 0x3333, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		constexpr int32 Choices[] = {Slash, ShieldBash, Slide, HopBack};
		constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x1999, 0x1999};
		return Combat::WeightedPick(Random, Choices, Weights, 0xFFFD);
	}

	int32 FBerserker::ChooseAboard(const FTargetMeasure& Of)
	{
		using namespace BerserkerAction;
		const auto Bounds = Ranges();
		if (Of.bBehind)
		{
			return Of.Gap < Bounds[1] ? ObjectAction::Turn : ObjectAction::Walk;
		}
		if (Bounds[0] <= Of.Gap)
		{
			if (Bounds[2] <= Of.Gap)
			{
				constexpr int32 Choices[] = {ObjectAction::Walk, ObjectAction::Jump};
				constexpr int32 Weights[] = {0x9999, 0x6666};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
			}
			constexpr int32 Choices[] = {Tackle, LeapSlash, GuardedMove};
			constexpr int32 Weights[] = {0x4CCC, 0x4CCC, 0x4CCC};
			return Combat::WeightedPick(Random, Choices, Weights, 0xE664);
		}
		if (Parameters.Float(Parameter::FarHeight) <= Of.Height)
		{
			if (Parameters.Float(Parameter::LimitHeight) <= Of.Height)
			{
				return -1;
			}
			constexpr int32 Choices[] = {AirThrow, ObjectAction::Guard};
			constexpr int32 Weights[] = {0x9999, 0x6666};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
		}
		constexpr int32 Choices[] = {Slash, ShieldBash, Slide, ObjectAction::Guard};
		constexpr int32 Weights[] = {0x4CCC, 0x4CCC, 0x4CCC, 0x4CCC};
		return Combat::WeightedPick(Random, Choices, Weights, 0x13330);
	}

	void FBerserker::RollInSteps()
	{
		// It runs on through the stage's pause.
		ObjectFlags[1] |= 1u << 6;
		const uint16 Step = Sequence.Steps()[1];
		if (Step < 3)
		{
			constexpr int32 Drums = 0x50;
			if (PlayToEnd(2, Drums + Step))
			{
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
			return;
		}
		constexpr float Ahead = 500.0f, Below = 300.0f, Fall = 4.2f, SwingPull = 0.7f;
		const auto& Place = Body.Motion.Position;
		const float X = FacingX * Ahead + Place[0];
		const std::array<float, 2> Goal{X, FloorHeightAt({X, Place[1] + Below})};
		if (RollSwing(SwingPull, 2, 0x3C, 0x3D, 0x3E, 0x3F, LeapSpeedInFrames(Fall, Place, Goal, 40), -1, -1, -1, false))
		{
			EndAction(0);
			return;
		}
		Gravity = Fall;
		if (Grounded() && !Body.Ground.PreviouslyGrounded)
		{
			constexpr int32 Dust = 4;
			RaiseFloorEffect(Dust, 0.0f, 2.0f);
			if (Objects != nullptr)
			{
				Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 1);
			}
		}
		if (0x1E < Sequence.Ages()[1])
		{
			ObjectFlags[0] |= Object::PassesMovingFloors;
			if (Grounded())
			{
				Drag = 1.0f;
			}
		}
	}

	bool FBerserker::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		// Called aboard the battleship, it chooses by that.
		constexpr int32 Battleship = 47;
		const int32 Chosen = MakerType == Battleship ? ChooseAboard(Measure) : Choose(Measure);
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		// The range it keeps from its target: its middle from within its short, its short from within its middle, its
		// middle from within its long, else its long.
		const float Kept = Measure.Gap <= Short ? Middle
			: (Measure.Gap <= Middle ? Short : (Measure.Gap <= Long ? Middle : Long));
		switch (Chosen)
		{
		case -1:
			return false;
		case ObjectAction::Walk:
			return OrderWalk(Kept, *Target, false);
		case ObjectAction::Jump:
			return OrderJump({Parameters.Float(Parameter::JumpAcross) * FacingX, -Parameters.Float(Parameter::JumpUp)});
		case BerserkerAction::GuardedMove:
			// It faces its target and moves on its guard to the range it keeps.
			FacingX = Measure.Side;
			Point = {Measure.Place[0] - Kept * Measure.Side, Measure.Place[1]};
			break;
		case BerserkerAction::LeapSlash:
			Point = Measure.Ground;
			break;
		case BerserkerAction::Tackle:
		{
			// Through its target to its long range (from its short range on, its middle beyond the gap).
			Point = Body.Motion.Position;
			const float Reach = Short <= Measure.Gap ? Middle + Measure.Gap : Long;
			Point[0] = Body.Motion.Position[0] + Reach * Measure.Side;
			break;
		}
		case BerserkerAction::ArchedThrow:
			Point = Measure.Place;
			break;
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FBerserker::ClassAction(uint16 Number)
	{
		using namespace BerserkerAction;
		constexpr uint32 Level = 1;
		bool bDone = false;
		switch (Number)
		{
		case GuardedMove:
			// It moves on its guard, then holds it.
			if (GuardedMoveTo({1.0f, 1.0f, 1.0f}, Level, Point))
			{
				Request(ObjectAction::Guard);
			}
			return;
		case Slash:
			AttackId = SlashAttack;
			bDone = AttackSequence(Parameters.Float(Parameter::SlashRate), Parameters.Float(Parameter::SlashSpeed), 0.5f,
				Level, 0x18, 0x19, 0x1A, -1, -1, false);
			break;
		case LeapSlash:
		{
			constexpr float Pull = 0.7f;
			const std::array<float, 2> Speed = LeapSpeedTo(Parameters.Float(Parameter::LeapSlashPace), Pull,
				Body.Motion.Position, Point);
			if (LeapAttack(Pull, Level, 0x32, 0x33, 0x34, 0x35, -1, Speed, -1, LeapSlashAttack, -1))
			{
				EndAction(0);
			}
			ShotAtBox(BerserkerShot::SlashWave, {FacingX, 0.0f});
			return;
		}
		case Tackle:
			AttackId = TackleAttack;
			bDone = TackleSteps(Level);
			break;
		case Slide:
			AttackId = SlideAttack;
			bDone = AttackSequence(Parameters.Float(Parameter::SlideRate), Parameters.Float(Parameter::SlideSpeed),
				Parameters.Float(Parameter::SlideSlowing), Level, 0x2E, 0x2F, 0x30, -1,
				static_cast<int32>(Parameters.Float(Parameter::SlideFrames)), false);
			break;
		case ShieldBash:
			AttackId = ShieldBashAttack;
			bDone = AttackSequence(1.0f, Parameters.Float(Parameter::BashSpeed), Parameters.Float(Parameter::BashSlowing),
				Level, 0x2A, 0x2B, 0x2C, static_cast<int32>(Parameters.Float(Parameter::BashWindUp)), -1, false);
			break;
		case Throw:
			if (AttackSequence(Parameters.Float(Parameter::ThrowRate), 0.0f, 0.5f, Level, 0x1C, 0x1D, 0x1E, -1, -1, false))
			{
				EndAction(0);
			}
			FanAtBox(BerserkerShot::Axe, {FacingX, -1.0f}, Parameters.Float(Parameter::ThrowAngle),
				static_cast<int32>(Parameters.Float(Parameter::ThrowPairs)));
			return;
		case AirThrow:
			if (AttackSequence(1.0f, 0.0f, 0.5f, Level, 0x20, 0x21, 0x22,
					static_cast<int32>(Parameters.Float(Parameter::AirThrowWindUp)), -1, false))
			{
				EndAction(0);
			}
			FanAtBox(BerserkerShot::AirAxe, {FacingX, -2.0f}, Parameters.Float(Parameter::AirThrowAngle),
				static_cast<int32>(Parameters.Float(Parameter::AirThrowPairs)));
			return;
		case StraightThrow:
			if (SecondSequence(1.0f, 1.0f, 0.0f, 0.5f, Level, 0x1C, 0x1D, 0x1E,
					static_cast<int32>(Parameters.Float(Parameter::StraightCharge)),
					static_cast<int32>(Parameters.Float(Parameter::StraightCooldown))))
			{
				EndAction(0);
			}
			ShotAtBox(BerserkerShot::StraightAxe, {FacingX, 0.0f});
			return;
		case ArchedThrow:
			if (SecondSequence(1.0f, 1.0f, 0.0f, 0.5f, Level, 0x20, 0x21, 0x22,
					static_cast<int32>(Parameters.Float(Parameter::ArchCharge)),
					static_cast<int32>(Parameters.Float(Parameter::ArchCooldown))))
			{
				EndAction(0);
			}
			if (ShotPointPosed())
			{
				if (const std::optional<std::array<float, 2>> Start = BoxCorner(3, 0))
				{
					// Arched to land on its point in its frames, as fast as that takes.
					const std::array<float, 2> Speed = LeapSpeedInFrames(Parameters.Float(Parameter::ArchGravity), *Start,
						Point, static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::ArchFrames))));
					if (FRefinedShot* Axe = LaunchShot(BerserkerShot::ArchedAxe, *Start, Speed))
					{
						Axe->SetStartSpeed(std::sqrt(Speed[0] * Speed[0] + Speed[1] * Speed[1]));
					}
				}
			}
			return;
		case LeapingThrow:
			ObjectFlags[0] |= Object::NoPush;
			if (JumpAttack(Parameters.Float(Parameter::LeapingThrowRise), Level, 0x24, 0x25, -1, 0x26, -1, 0x27, 0x28,
					{-(Parameters.Float(Parameter::LeapingThrowAcross) * FacingX), -Parameters.Float(Parameter::LeapingThrowUp)},
					true))
			{
				EndAction(0);
			}
			FanAtBox(BerserkerShot::Axe, {FacingX, 1.0f}, Parameters.Float(Parameter::LeapingThrowAngle),
				static_cast<int32>(Parameters.Float(Parameter::LeapingThrowPairs)));
			return;
		case RollIn:
			RollInSteps();
			return;
		case Drumming:
			if (AttackSequence(1.0f, 0.0f, 1.0f, Level, 0x50, 0x51, 0x52,
					static_cast<int32>(Parameters.Float(Parameter::DrumWindUp)),
					static_cast<int32>(Parameters.Float(Parameter::DrumFrames)), false))
			{
				DrumWait = static_cast<int32>(Parameters.Float(Parameter::DrumInterval));
				EndAction(0);
			}
			if (ShotPointPosed() && Objects != nullptr)
			{
				if (const std::optional<std::array<float, 2>> Start = BoxCorner(3, 0))
				{
					LaunchShot(BerserkerShot::DrumBlast, *Start, {FacingX, 1.0f});
					Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 0);
				}
			}
			return;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	bool FBerserker::TackleSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Charge(Parameters.Float(Parameter::TackleSpeed), 0.0f, 0.0f, Parameters.Float(Parameter::TackleSlowing),
					Parameters.Float(Parameter::TackleRate), Level + 1, 0x36, 0x37, 0x38, Point, -1, ChargeAttack, -1, false,
					false))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			return PlayToEnd(Level + 1, 0x39);
		default:
			return false;
		}
	}

	void FBerserker::ShotAtBox(int32 Kind, std::array<float, 2> Way)
	{
		if (!ShotPointPosed())
		{
			return;
		}
		if (const std::optional<std::array<float, 2>> Start = BoxCorner(3, 0))
		{
			LaunchShot(Kind, *Start, Way);
		}
	}

	void FBerserker::FanAtBox(int32 Kind, std::array<float, 2> Way, float MostDegrees, int32 Count)
	{
		if (!ShotPointPosed())
		{
			return;
		}
		const std::optional<std::array<float, 2>> Start = BoxCorner(3, 0);
		if (!Start)
		{
			return;
		}
		LaunchShot(Kind, *Start, Way);
		const auto Quarter = GameQuarterSine();
		for (int32 Index = 1; Index <= Count; ++Index)
		{
			const float Degrees = static_cast<float>(Index) * (MostDegrees / static_cast<float>(Count));
			for (const float Turn : {Degrees * 0.017453292f, Degrees * -0.017453292f})
			{
				std::array<float, 2> Turned = Way;
				Simulation::TurnPoint(Quarter, Turn, Turned[0], Turned[1]);
				if (FRefinedShot* Axe = LaunchShot(Kind, *Start, Turned))
				{
					Axe->SetStartSpeed(Combat::RandomBetween(Random, Axe->Speeds()[0], Axe->Speeds()[1]));
				}
			}
		}
	}

	void FBerserker::DressShot(int32 Kind, FShotLook& Look)
	{
		// Its own sprite's look at a pose, or the common effects'.
		const auto Own = [this, &Look](int32 Pose)
		{
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = Pose;
		};
		switch (Kind)
		{
		case BerserkerShot::SlashWave:
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
			Look.Poses[3] = 0x29;
			return;
		case BerserkerShot::Axe:
		case BerserkerShot::AirAxe:
			Own(0x58);
			Look.Bounce.Bounces = static_cast<int32>(Parameters.Float(Parameter::AxeBounces));
			return;
		case BerserkerShot::StraightAxe:
			Own(0x58);
			return;
		case BerserkerShot::ArchedAxe:
			Own(0x58);
			Look.Gravity = Parameters.Float(Parameter::ArchGravity);
			return;
		case BerserkerShot::DrumBlast:
			Own(0x54);
			return;
		default:
			return;
		}
	}

	void FBerserker::ChooseScriptedMode()
	{
		// The settings' chances of its drum and of an item: none in the stage manager's mode 0 below the stage's level 5.
		int32 DrumChance = 50, ItemChance = 50;
		if (Settings().StageMode == 0 && Settings().StageLevel < 5)
		{
			DrumChance = ItemChance = 0;
		}
		const auto Share = [](int32 Chance)
		{
			return static_cast<int32>(static_cast<float>(Chance) * 65535.0f * 0.01f);
		};
		// Nothing, an item, or its drum while its wait is out; drawn again while it is the mode just over (ten draws at
		// most).
		const uint16 Current = ScriptedMode();
		int32 Mode = EnemyAction::FirstScripted;
		for (int32 Tries = 1;; ++Tries)
		{
			Combat::FWeightedChoices Table;
			Table.Add(EnemyAction::FirstScripted, 0x7FFF);
			if (0 < ItemChance)
			{
				Table.Add(ItemList, Share(ItemChance));
			}
			if (0 < DrumChance && DrumWait == 0)
			{
				Table.Add(DrumList, Share(DrumChance));
			}
			Mode = Table.Pick(Random);
			if (Mode != Current || 10 <= Tries)
			{
				break;
			}
		}
		StartScriptedMode(static_cast<uint16>(Mode));
		EndAction(0);
	}

	void FBerserker::ScriptedList(int32 Index)
	{
		switch (Index)
		{
		case DrumList - 140:
			// Its drumming; its fellows called in unless it was struck meanwhile.
			if (RunCommands(1, {{BerserkerAction::Drumming}}) == 1)
			{
				if (!ScriptedModeStruck())
				{
					SummonFellows();
				}
				EndScriptedList();
			}
			return;
		case ItemList - 140:
			TakeUpItemList();
			return;
		default:
			return;
		}
	}

	void FBerserker::SummonFellows()
	{
		if (Objects == nullptr)
		{
			return;
		}
		const std::array<float, 2> Place = Body.Motion.Position;
		const auto Call = [&](int32 Kind, float Side, int32 Mode)
		{
			if (FRefinedEnemy* Fellow = Objects->Summon(Kind, 0, *this, Place, FacingX))
			{
				Fellow->EnterFromViewEdge(Side, Mode);
			}
		};
		// Valkyries dropped in from above, a dwarf walking in: on drawn sides, then from the left.
		constexpr int32 DropIn = 4, WalkIn = 2;
		for (const float Side : {0.0f, 1.0f})
		{
			Call(FValkyrie::Type, Side, DropIn);
			Call(FValkyrie::Type, Side, DropIn);
			Call(FDwarf::Type, Side, WalkIn);
		}
	}

	bool FBerserker::CounterStep(uint32 Level)
	{
		AttackId = ShieldBashAttack;
		return AttackSequence(1.0f, Parameters.Float(Parameter::BashSpeed), Parameters.Float(Parameter::BashSlowing), Level,
			0x2A, 0x2B, 0x2C, -1, -1, false);
	}
}
