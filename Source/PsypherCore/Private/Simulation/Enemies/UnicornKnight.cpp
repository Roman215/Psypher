#include "Simulation/Enemies/UnicornKnight.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/HitRecord.h"
#include "Simulation/Enemies/ElfCaster.h"
#include "Simulation/Enemies/ElfHunter.h"
#include "Simulation/Enemies/ElfKnight.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		namespace Parameter
		{
			constexpr std::size_t IdleFrames = 0x13C1, TutorialIdleFrames = 0x13C2,
				TutorialGuardFrames = 0x13C3;
			constexpr std::size_t ThrustRate = 0x13C4, ThrustSpeed = 0x13C5, ThrustSlowing = 0x13C6;
			constexpr std::size_t WhirlwindLift = 0x13C7, WhirlwindHeight = 0x13C8;
			constexpr std::size_t SwingSpeed = 0x13C9, SwingSlowing = 0x13CA;
			constexpr std::size_t JumpThrustPace = 0x13CB, JumpThrustGravity = 0x13CC;
			constexpr std::size_t TackleInterval = 0x13CD, TackleRate = 0x13CE, TackleSpeed = 0x13CF,
				TackleSlowing = 0x13D0, TacklePast = 0x13D1, TackleWindUp = 0x13D2;
			constexpr std::size_t LongTackleFrames = 0x13D3, LongTacklePush = 0x13D4, LongTackleMost = 0x13D5,
				LongTackleRate = 0x13D6, LongTackleSpeed = 0x13D7, LongTackleSlowing = 0x13D8, LongTackleWindUp = 0x13D9;
			constexpr std::size_t UpwardThrustRate = 0x13DA, SwingRate = 0x13DB;
			constexpr std::size_t ChargedRate = 0x13DC, ChargedActiveRate = 0x13DD, ChargeFrames = 0x13DE,
				ChargedHoldFrames = 0x13DF;
			constexpr std::size_t LungeSpeed = 0x13E0, LungeSlowing = 0x13E1, LungeImageEvery = 0x13E2,
				LungeImageFrames = 0x13E3, LungeImageFade = 0x13E4;
			constexpr std::size_t ChargedSwingSpeed = 0x13E5, ChargedSwingSlowing = 0x13E6;
			constexpr std::size_t WaveCount = 0x13E7, WaveDelay = 0x13E8, WaveSpacing = 0x13E9, WaveStep = 0x13EA;
			constexpr std::size_t SkyWaveScale = 0x13EB;
			constexpr std::size_t SlideRate = 0x13EC, SlideSpeed = 0x13ED, SlideSlowing = 0x13EE,
				SlideImageEvery = 0x13EF, SlideImageFrames = 0x13F0, SlideImageFade = 0x13F1;
			constexpr std::size_t RangeNearest = 0x13F2, RangeShort = 0x13F3, RangeMiddle = 0x13F4, RangeLong = 0x13F5;
			constexpr std::size_t FarHeight = 0x13F6, LimitHeight = 0x13F7;
		}

		/** Its poses by the request each answers. */
		struct FPose
		{
			int32 Request, Animation;
		};
		constexpr FPose Poses[] = {
			{10000, 2}, {10001, 0x36}, {10002, 8}, {10003, 7}, {10004, 9}, {10005, 10}, {10006, 0xB}, {10007, 0xD},
			{10008, 0xC}, {10009, 0xE}, {10010, 0xF}, {10011, 0x10}, {10016, 0x27}, {10017, 0x28}, {10018, 0x29},
			{10019, 0x2C}, {10020, 0x2A}, {10021, 0x37}, {10022, 0x38}, {10023, 0x39}, {10028, 0x3A}, {10029, 0x3B},
			{10030, 0x3C}, {10031, 3}, {10032, 4}, {10033, 5}, {10034, 6}, {10046, 0x16}, {10047, 0x17}, {10048, 0x18},
			{10050, 0x3D}, {10058, 0x3E}, {10059, 0x3F}, {10060, 0x40}, {10061, 0x3D}, {10062, 1}, {10073, 0x45},
			{10074, 0x46}, {10075, 0x47}, {10080, 0x48}, {10082, 0x44}, {20000, 0x41}, {20001, 0x42},
		};

		/** Its zones (boxes about its body, turned with it): level ahead of it, above that, and high above it close
		 * by. */
		constexpr std::array<float, 4> Zones[] = {
			{0.0f, -180.0f, 400.0f, 50.0f},
			{0.0f, -440.0f, 400.0f, -180.0f},
			{10.0f, -480.0f, 110.0f, -220.0f},
		};

		/** Its attacks: its thrusts low, high and level; its leaping thrust falling and landing; its thrust upward; its
		 * swing; the combination's three; its sky wave's and lunge's thrusts; its tackles. */
		constexpr int32 LowThrustAttack = 0x5BA, HighThrustAttack = 0x5BB, LevelThrustAttack = 0x5BC;
		constexpr int32 LeapFallingAttack = 0x5BD, LeapLandingAttack = 0x5BE;
		constexpr int32 UpwardThrustAttack = 0x5BF, SwingAttack = 0x5C0;
		constexpr int32 ComboFirstAttack = 0x5C1, ComboSecondAttack = 0x5C2, ComboThirdAttack = 0x5C3;
		constexpr int32 SkyThrustAttack = 0x5C5, LungeAttack = 0x5C6, TackleAttack = 0x5C8;
		/** Its after-images' colour. */
		constexpr uint32 AfterImageColour = 0xC0FF2020u;
		/** How far back from its lance its leaping thrust's place lies at least and at most. */
		constexpr float LeapLeast = 200.0f, LeapMost = 1000.0f;
		/** Its tutorial part. */
		constexpr int32 TutorialPart = 3;
	}

	FUnicornKnight::FUnicornKnight(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// Its class sets its scale here, but the object's set-up then sets every body's scale back to 1, so it keeps
		// its ordinary size.
		Body.Motion.ContactFlags |= Contact::MovesByPose;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FUnicornKnight::MapAnimation(int32 Request)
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

	int32 FUnicornKnight::ChoosePart(int32 StageLevel) const
	{
		// The tutorial's; else by the stage's level: the first two levels' part, the third's, and the full one beyond.
		if (Variant == Tutorial)
		{
			return TutorialPart;
		}
		if (StageLevel <= 1)
		{
			return 1;
		}
		return StageLevel < 3 ? 2 : 0;
	}

	std::array<float, 4> FUnicornKnight::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	const std::array<float, 4>* FUnicornKnight::Zone(int32 Index) const
	{
		return 0 <= Index && Index < 3 ? &Zones[Index] : nullptr;
	}

	int32 FUnicornKnight::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return Parameters.Int(Part == TutorialPart ? Parameter::TutorialIdleFrames : Parameter::IdleFrames);
	}

	bool FUnicornKnight::LowersGuard(uint32 Frames)
	{
		if (Part == TutorialPart)
		{
			return Parameters.Int(Parameter::TutorialGuardFrames) < static_cast<int32>(Frames);
		}
		return FRefinedEnemy::LowersGuard(Frames);
	}

	bool FUnicornKnight::MayChooseAfter(uint16 Number) const
	{
		// In the tutorial only after an idle; else also after its slide and its tackle.
		if (Part == TutorialPart)
		{
			return Number == ObjectAction::Idle;
		}
		return FRefinedEnemy::MayChooseAfter(Number) || (Number & ~1u) == UnicornKnightAction::SlideStep;
	}

	void FUnicornKnight::ClassBeforeStep()
	{
		if (Action() != UnicornKnightAction::Tackle && 0 < TackleWait)
		{
			--TackleWait;
		}
	}

	void FUnicornKnight::DressShot(int32 Kind, FShotLook& Look)
	{
		// Each of the common effects' looks.
		const auto Common = [this, &Look](int32 Pose)
		{
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
			Look.Poses[3] = Pose;
		};
		switch (Kind)
		{
		case UnicornKnightShot::GroundWave:
			Common(static_cast<int32>(Random.Next() & 1u) + 0x35);
			return;
		case UnicornKnightShot::SkyWave:
		{
			Common(0x86);
			const float Scale = Parameters.Float(Parameter::SkyWaveScale);
			Look.Scale = std::array<float, 2>{Scale, Scale};
			return;
		}
		case UnicornKnightShot::LungeBlast:
			Common(0x97);
			Look.Scale = std::array<float, 2>{0.8f, 0.8f};
			return;
		case UnicornKnightShot::LandingShock:
			Common(static_cast<int32>(Random.Next() & 1u) + 0x2D);
			return;
		case UnicornKnightShot::Whirlwind:
			Common(0x12);
			return;
		default:
			return;
		}
	}

	int32 FUnicornKnight::ChooseTutorial(const FTargetMeasure& Of)
	{
		// Behind it, a turn; beyond its middle range a walk; else its tackle or its guard, the nearer the more its guard.
		if (Of.bBehind)
		{
			return ObjectAction::Turn;
		}
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2];
		if (Short <= Of.Gap)
		{
			if (Middle <= Of.Gap)
			{
				return ObjectAction::Walk;
			}
			constexpr int32 Choices[] = {UnicornKnightAction::Tackle, ObjectAction::Guard};
			constexpr int32 Weights[] = {0xB332, 0x4CCC};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		constexpr int32 Choices[] = {ObjectAction::Guard, UnicornKnightAction::Tackle};
		constexpr int32 Weights[] = {0xB332, 0x4CCC};
		return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
	}

	int32 FUnicornKnight::Choose(const FTargetMeasure& Of)
	{
		using namespace UnicornKnightAction;
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		const auto Chance = [this](uint32 Percent)
		{
			return Random.Next() % 100u < Percent;
		};
		// The second and third levels' parts leave out its slide, its turn back to tackle and its combination; only the
		// full part thrusts upward and swings.
		const bool bFull = Part == 0, bSlides = (Part | 2) != 3;
		// Its target high above it, close: often its thrust upward.
		if (bFull && TargetInZone(Engaged, 2) && Chance(70))
		{
			return UpwardThrust;
		}
		if (ChosenAfter == SlideStep)
		{
			// After its slide: its high thrust at a target above, else its low or level one at a target level with it.
			if (TargetInZone(Engaged, 1))
			{
				return HighThrust;
			}
			if (!TargetInZone(Engaged, 0))
			{
				return -1;
			}
			constexpr int32 Choices[] = {LowThrust, LevelThrust};
			constexpr int32 Weights[] = {0x9999, 0x6666};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
		}
		if (bSlides && Of.Gap < Short && Of.Height < Limit && Chance(30))
		{
			return SlideStep;
		}
		if (bSlides && ChosenAfter == Tackle && Of.bBehind && Of.Gap < Long && Of.Height < Limit)
		{
			// Turned about by its tackle, again at once, less likely each time running.
			const uint32 Again = 2 < Repeats ? 0u : (1 < Repeats ? 30u : 60u);
			if (Chance(Again))
			{
				return Tackle;
			}
		}
		if (Of.bBehind)
		{
			constexpr int32 Choices[] = {ObjectAction::Turn, SlideStep, JumpThrust, RandomJumpThrust};
			constexpr int32 Weights[] = {0xB332, 0x1999, 0x1999, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFD);
		}
		if (TackleWait == 0 && Of.Height < Far && Chance(30) && Chance(Of.Gap <= Long ? 30u : 60u))
		{
			return Tackle;
		}
		if (bFull && Of.Gap < Short && Of.Height < Limit && Chance(30))
		{
			return Swing;
		}
		if (bSlides && Of.Gap < Short && Of.Height < Far && Chance(20))
		{
			return Combination;
		}
		if (Of.Gap < Short)
		{
			constexpr Combat::FTableChoice Table[] = {
				{LowThrust, 20}, {HighThrust, 20}, {LevelThrust, 20}, {JumpThrust, 30}, {Tackle, 10},
				{ObjectAction::Guard, 10},
			};
			return Combat::TablePick(Random, Table);
		}
		if (Of.Gap < Middle)
		{
			if (Far <= Of.Height)
			{
				if (Limit <= Of.Height)
				{
					constexpr int32 Choices[] = {ObjectAction::Walk, ObjectAction::Guard};
					constexpr int32 Weights[] = {0xB332, 0x4CCC};
					return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
				}
				constexpr int32 Choices[] = {JumpThrust, ObjectAction::Walk, ObjectAction::Guard};
				constexpr int32 Weights[] = {0xB332, 0x3333, 0x1999};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			constexpr int32 Choices[] = {Tackle, LevelThrust, JumpThrust, ObjectAction::Guard};
			constexpr int32 Weights[] = {0x4CCC, 0x4CCC, 0x4CCC, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFD);
		}
		if (Long <= Of.Gap)
		{
			constexpr int32 Choices[] = {ObjectAction::Walk, -1};
			constexpr int32 Weights[] = {0xCCCC, 0x3333};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
		}
		if (Far <= Of.Height)
		{
			if (Limit <= Of.Height)
			{
				constexpr int32 Choices[] = {ObjectAction::Walk, -1};
				constexpr int32 Weights[] = {0xB332, 0x4CCC};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			constexpr int32 Choices[] = {JumpThrust, ObjectAction::Walk};
			constexpr int32 Weights[] = {0x9999, 0x6666};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
		}
		constexpr int32 Choices[] = {JumpThrust, ObjectAction::Walk};
		constexpr int32 Weights[] = {0xB332, 0x4CCC};
		return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
	}

	bool FUnicornKnight::ChooseAttacking()
	{
		using namespace UnicornKnightAction;
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		int32 Chosen = Part == TutorialPart ? ChooseTutorial(Measure) : Choose(Measure);
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		const auto Chance = [this](uint32 Percent)
		{
			return Random.Next() % 100u < Percent;
		};
		const bool bFull = Part == 0;
		switch (Chosen)
		{
		case -1:
			return false;
		case ObjectAction::Walk:
			// In to its middle range from within its short one, else right up to its target.
			return OrderWalk(Measure.Gap <= Short ? Middle : 0.0f, *Target, false);
		case SlideStep:
			// Its slide goes back from a target close ahead: it turns its back to slide away.
			if (!Measure.bBehind && Measure.Gap <= Short)
			{
				FacingX = -FacingX;
			}
			break;
		case Tackle:
			// Past its target by its long range (and the gap, from beyond its short range), at its own height.
			Point = {Body.Motion.Position[0] + (Short <= Measure.Gap ? Measure.Gap + Long : Long) * Measure.Side,
				Body.Motion.Position[1]};
			break;
		case JumpThrust:
			Point = Measure.Place;
			break;
		case LowThrust:
			// Outside the tutorial its thrusts may charge: the low one surely at a target level with it beyond its
			// short range, the high one at a target above it within its middle range.
			if (Part != TutorialPart && Chance(Measure.Height < Far && Short < Measure.Gap ? 100u : 30u))
			{
				Chosen = GroundWaveThrust;
			}
			break;
		case HighThrust:
			if (Part != TutorialPart && Chance(Far < Measure.Height && Measure.Gap < Middle ? 100u : 30u))
			{
				Chosen = SkyWaveThrust;
			}
			break;
		case LevelThrust:
			if (bFull && Chance(30))
			{
				Chosen = Lunge;
			}
			break;
		case Swing:
			if (bFull && Chance(Measure.Height < Limit && Measure.Gap < Long ? 60u : 30u))
			{
				Chosen = WhirlwindSwing;
			}
			break;
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FUnicornKnight::ClassAction(uint16 Number)
	{
		using namespace UnicornKnightAction;
		constexpr uint32 Level = 1;
		bool bDone = false;
		switch (Number)
		{
		case SlideStep:
			bDone = SlideBack(Level);
			break;
		case Tackle:
			TackleAction();
			return;
		case JumpThrust:
		{
			// At its point, though never nearer than its least leap nor further than its most, at the point's height.
			const float X = Body.Motion.Position[0];
			float Across = Point[0] - X;
			Across = 0.0f <= Across ? std::min(LeapMost, std::max(LeapLeast, Across))
				: std::max(-LeapMost, std::min(-LeapLeast, Across));
			JumpThrustAt({Across + X, Point[1]});
			return;
		}
		case RandomJumpThrust:
		{
			// Each frame a place drawn anew, either way of it, at the height of none.
			const float X = Body.Motion.Position[0];
			const uint32 Way = Random.Next();
			const float Reach = Combat::RandomBetween(Random, 500.0f, 1000.0f);
			JumpThrustAt({Reach * ((Way & 1u) == 0 ? 1.0f : -1.0f) + X, 0.0f});
			return;
		}
		case LowThrust:
		case HighThrust:
		case LevelThrust:
		{
			constexpr int32 Attacks[] = {LowThrustAttack, HighThrustAttack, LevelThrustAttack};
			constexpr std::array<int32, 3> Thrusts[] = {{0x16, 0x17, 0x18}, {0x20, 0x21, 0x22}, {0x1D, 0x1E, 0x1F}};
			const std::size_t Which = Number - LowThrust;
			AttackId = Attacks[Which];
			bDone = AttackSequence(Parameters.Float(Parameter::ThrustRate), Parameters.Float(Parameter::ThrustSpeed),
				Parameters.Float(Parameter::ThrustSlowing), Level, Thrusts[Which][0], Thrusts[Which][1], Thrusts[Which][2], -1,
				-1, false);
			break;
		}
		case UpwardThrust:
			AttackId = UpwardThrustAttack;
			bDone = AttackSequence(Parameters.Float(Parameter::UpwardThrustRate), 0.0f, 0.5f, Level, 0x24, 0x25, 0x26,
				-1, -1, false);
			break;
		case Swing:
			AttackId = SwingAttack;
			bDone = AttackSequence(Parameters.Float(Parameter::SwingRate), Parameters.Float(Parameter::SwingSpeed),
				Parameters.Float(Parameter::SwingSlowing), Level, 0x19, 0x1A, 0x1B, -1, -1, false);
			break;
		case Combination:
			CombinationAction();
			return;
		case GroundWaveThrust:
			GroundWaveAction();
			return;
		case SkyWaveThrust:
			SkyWaveAction();
			return;
		case Lunge:
			LungeAction();
			return;
		case WhirlwindSwing:
			WhirlwindAction();
			return;
		case LongTackle:
			LongTackleAction();
			return;
		case TurnToPoint:
			TurnToPointAction();
			return;
		case SummonThrust:
			// Its upward thrust (keeping the attack it last set), its fellows summoned as it ends.
			bDone = AttackSequence(Parameters.Float(Parameter::UpwardThrustRate), 0.0f, 0.5f, Level, 0x24, 0x25, 0x26,
				-1, -1, false);
			if (bDone)
			{
				SummonFellows();
			}
			break;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	void FUnicornKnight::LeaveAfterImage(uint32 Frame, int32 Every, int32 Frames, int32 FadeFrames)
	{
		RaiseAfterImage(Frame, Every, Frames, FadeFrames, AfterImageColour);
	}

	bool FUnicornKnight::SlideBack(uint32 Level)
	{
		AnimationRate = Parameters.Float(Parameter::SlideRate);
		const float Speed = Parameters.Float(Parameter::SlideSpeed);
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Its start, until a few frames into it.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x33);
			}
			if (BodySprite.Time < 7.0f)
			{
				return false;
			}
			Sequence.SetStep(Level, 1);
			return false;
		case 1:
		{
			// Sent back against its facing, unpushed and slowed, leaving after-images (and its dust while fast on the
			// ground), until stopped as its pose comes round.
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = -(Speed * FacingX);
			}
			ObjectFlags[0] |= Object::NoPush;
			ObjectFlags[1] |= 1u << 9;
			Drag = 0.0f;
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::SlideSlowing));
			const uint32 Age = Sequence.Ages()[Level];
			LeaveAfterImage(Age, Parameters.Int(Parameter::SlideImageEvery), Parameters.Int(Parameter::SlideImageFrames),
				Parameters.Int(Parameter::SlideImageFade));
			if (Grounded() && Speed * 0.5f <= std::fabs(VelocityX) && (Age & 1u) == 0)
			{
				RaiseFloorEffect(1, -30.0f);
			}
			if (!BodySprite.MainTrackTurnedBack() || 0.0f < std::fabs(VelocityX))
			{
				return false;
			}
			Sequence.SetStep(Level, 2);
			return false;
		}
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x34);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	void FUnicornKnight::TackleAction()
	{
		constexpr uint32 Level = 1;
		if (Sequence.OnEntry(0, true))
		{
			// Not chosen again for a while; its point pushed on past where it lay, across and (as the game has it) down
			// or up by as much.
			TackleWait = static_cast<int32>(Parameters.Float(Parameter::TackleInterval));
			const float Past = Parameters.Float(Parameter::TacklePast);
			if (Body.Motion.Position[0] <= Point[0])
			{
				Point = {Past + Point[0], Past + Point[1]};
			}
			else
			{
				Point = {Point[0] - Past, Point[1] - Past};
			}
		}
		AttackId = TackleAttack;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Charge(Parameters.Float(Parameter::TackleSpeed), 0.0f, 0.0f, Parameters.Float(Parameter::TackleSlowing),
					Parameters.Float(Parameter::TackleRate), Level + 1, 0x31, 0x32, 0x33, Point,
					static_cast<int32>(Parameters.Float(Parameter::TackleWindUp)), TackleAttack, -1, !LiesAhead(Point[0]),
					true))
			{
				Sequence.SetStep(Level, 1);
			}
			return;
		case 1:
			if (PlayToEnd(Level + 1, 0x34))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	void FUnicornKnight::JumpThrustAt(std::array<float, 2> To)
	{
		constexpr uint32 Level = 1;
		const float Pull = Parameters.Float(Parameter::JumpThrustGravity);
		const std::array<float, 2> Speed =
			LeapSpeedTo(Parameters.Float(Parameter::JumpThrustPace), Pull, Body.Motion.Position, To);
		if (LeapAttack(Pull, Level, 0x2D, 0x2E, 0x2F, 0x30, -1, Speed, LeapFallingAttack, LeapLandingAttack, -1))
		{
			EndAction(0);
		}
		// Its shock along the ground where its lance marks.
		if (!ShotPointPosed())
		{
			return;
		}
		if (const std::optional<std::array<float, 2>> Tip = BoxCorner(3, 0))
		{
			LaunchGroundShot(UnicornKnightShot::LandingShock, *Tip, {FacingX, 0.0f}, 0, 1.0f, 100000.0f, 320.0f);
		}
	}

	void FUnicornKnight::CombinationAction()
	{
		constexpr uint32 Level = 1, Inner = 2;
		const uint16 Step = Sequence.Steps()[Level];
		bool bDone = false;
		switch (Step)
		{
		case 0:
			AttackId = ComboFirstAttack;
			bDone = AttackSequence(1.0f, 0.0f, 0.5f, Inner, 0x16, 0x17, -1, -1, -1, false);
			break;
		case 1:
			AttackId = ComboSecondAttack;
			bDone = AttackSequence(1.0f, Parameters.Float(Parameter::SwingSpeed),
				Parameters.Float(Parameter::SwingSlowing), Inner, -1, 0x1A, -1, -1, -1, false);
			break;
		case 2:
			// Its last thrust; its target then behind it, a draw spent.
			AttackId = ComboThirdAttack;
			if (AttackSequence(1.0f, Parameters.Float(Parameter::ThrustSpeed), Parameters.Float(Parameter::ThrustSlowing),
					Inner, 0x1C, 0x1E, 0x1F, -1, -1, false))
			{
				if (Engaged != nullptr && NotFacing(Engaged))
				{
					Random.Next();
				}
				EndAction(0);
			}
			return;
		default:
			return;
		}
		if (!bDone)
		{
			return;
		}
		// Each of the first two over: its target behind it, half the time it stops there.
		if (Engaged == nullptr || !NotFacing(Engaged) || 49u < Random.Next() % 100u)
		{
			Sequence.SetStep(Level, static_cast<uint16>(Step + 1));
			return;
		}
		EndAction(0);
	}

	void FUnicornKnight::GroundWaveAction()
	{
		constexpr uint32 Level = 1;
		if (SecondSequence(Parameters.Float(Parameter::ChargedRate), Parameters.Float(Parameter::ChargedActiveRate),
				0.0f, 0.0f, Level, 0x16, 0x17, 0x18, Parameters.Int(Parameter::ChargeFrames),
				Parameters.Int(Parameter::ChargedHoldFrames)))
		{
			EndAction(0);
		}
		if (!ShotPointPosed())
		{
			return;
		}
		if (const std::optional<std::array<float, 2>> Tip = BoxCorner(3, 0))
		{
			// A row of waves along the ground from a little behind its lance.
			const std::array<float, 2> Start{FacingX * -150.0f + (*Tip)[0], (*Tip)[1]};
			LaunchGroundRow(UnicornKnightShot::GroundWave, Start, Parameters.Float(Parameter::WaveSpacing) * FacingX,
				Parameters.Float(Parameter::WaveStep), 1.0f, 0.0f, Parameters.Int(Parameter::WaveCount), 20,
				Parameters.Int(Parameter::WaveDelay), 1);
		}
	}

	void FUnicornKnight::SkyWaveAction()
	{
		constexpr uint32 Level = 1;
		AttackId = SkyThrustAttack;
		if (SecondSequence(Parameters.Float(Parameter::ChargedRate), Parameters.Float(Parameter::ChargedActiveRate),
				0.0f, 0.0f, Level, 0x20, 0x21, 0x22, Parameters.Int(Parameter::ChargeFrames),
				Parameters.Int(Parameter::ChargedHoldFrames)))
		{
			EndAction(0);
		}
		if (!ShotPointPosed())
		{
			return;
		}
		if (const std::optional<std::array<float, 2>> Tip = BoxCorner(3, 0))
		{
			// Up and ahead, from 80 back along its way.
			const std::array<float, 2> Way{FacingX, -1.0f};
			const float Length = std::sqrt(Way[0] * Way[0] + 1.0f);
			std::array<float, 2> Back{0.0f, 0.0f};
			if (1.1920929e-07f <= Length)
			{
				const float Share = -80.0f / Length;
				Back = {Way[0] * Share, -Share};
			}
			LaunchShot(UnicornKnightShot::SkyWave, {Back[0] + (*Tip)[0], Back[1] + (*Tip)[1]}, Way);
		}
	}

	void FUnicornKnight::LungeAction()
	{
		constexpr uint32 Level = 1;
		AttackId = LungeAttack;
		const float Speed = Parameters.Float(Parameter::LungeSpeed);
		if (SecondSequence(Parameters.Float(Parameter::ChargedRate), Parameters.Float(Parameter::ChargedActiveRate),
				Speed, Parameters.Float(Parameter::LungeSlowing), Level, 0x1D, 0x1E, 0x1F,
				Parameters.Int(Parameter::ChargeFrames), Parameters.Int(Parameter::ChargedHoldFrames)))
		{
			EndAction(0);
		}
		if (ShotPointPosed())
		{
			if (const std::optional<std::array<float, 2>> Tip = BoxCorner(3, 0))
			{
				LaunchShot(UnicornKnightShot::LungeBlast, *Tip, {FacingX, 0.0f});
			}
		}
		// Fast, it leaves after-images, and its dust on the ground every other frame.
		if (Speed * 0.5f <= std::fabs(VelocityX))
		{
			const uint32 Age = Sequence.Ages()[0];
			LeaveAfterImage(Age, Parameters.Int(Parameter::LungeImageEvery), Parameters.Int(Parameter::LungeImageFrames),
				Parameters.Int(Parameter::LungeImageFade));
			if (Grounded() && (Age & 1u) == 0)
			{
				RaiseFloorEffect(1, -30.0f);
			}
		}
	}

	void FUnicornKnight::WhirlwindAction()
	{
		constexpr uint32 Level = 1;
		ObjectFlags[1] |= Object1::RefusesStagger;
		if (SecondSequence(Parameters.Float(Parameter::ChargedRate), Parameters.Float(Parameter::ChargedActiveRate),
				Parameters.Float(Parameter::ChargedSwingSpeed), Parameters.Float(Parameter::ChargedSwingSlowing), Level,
				0x19, 0x1A, 0x1B, Parameters.Int(Parameter::ChargeFrames), Parameters.Int(Parameter::ChargedHoldFrames)))
		{
			EndAction(0);
		}
		if (!ShotPointPosed())
		{
			return;
		}
		if (BoxCorner(3, 0))
		{
			// Two whirlwinds from its place, either way, flattened; every other swing's higher up.
			std::array<float, 2> At = Body.Motion.Position;
			if (bHighWhirlwind)
			{
				At[1] = Parameters.Float(Parameter::WhirlwindLift) + At[1];
			}
			const float Flattened = Parameters.Float(Parameter::WhirlwindHeight);
			for (const float Way : {FacingX, -FacingX})
			{
				if (FRefinedShot* Whirlwind = LaunchShot(UnicornKnightShot::Whirlwind, At, {Way, 0.0f}))
				{
					Whirlwind->Rescale({Whirlwind->BodyScale()[0], Flattened});
				}
			}
		}
		bHighWhirlwind = !bHighWhirlwind;
	}

	void FUnicornKnight::LongTackleAction()
	{
		constexpr uint32 Level = 1;
		LeaveAfterImage(Sequence.Ages()[0], 5, 20, 4);
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			// Its point runs on ahead of it for a time (across, and down or up as much); then it is its target's place.
			if (Sequence.Ages()[0] < static_cast<uint32>(Parameters.Int(Parameter::LongTackleFrames)))
			{
				const float Past = Parameters.Float(Parameter::TacklePast);
				if (Body.Motion.Position[0] <= Point[0])
				{
					Point = {Past + Point[0], Past + Point[1]};
				}
				else
				{
					Point = {Point[0] - Past, Point[1] - Past};
				}
			}
			else if (Target != nullptr && Target->CanBeTargeted())
			{
				Point = Target->Body.Motion.Position;
			}
			if (10.0f < std::fabs(VelocityX) && (Sequence.Ages()[Level] & 7u) == 0)
			{
				RaiseFloorEffect(5, 0.0f, 3.0f);
			}
			if (Charge(Parameters.Float(Parameter::LongTackleSpeed), Parameters.Float(Parameter::LongTacklePush),
					Parameters.Float(Parameter::LongTackleMost), Parameters.Float(Parameter::LongTackleSlowing),
					Parameters.Float(Parameter::LongTackleRate), Level + 1, 0x31, 0x35, 0x33, Point,
					Parameters.Int(Parameter::LongTackleWindUp), TackleAttack, -1, !LiesAhead(Point[0]), false))
			{
				Sequence.SetStep(Level, 1);
			}
			return;
		}
		case 1:
			// Its end played, it stands stunned.
			if (PlayToEnd(Level + 1, 0x34))
			{
				FHitRecord Unstruck;
				AddStatus(StatusNumber::Stun, 100.0f, 100.0f, 100.0f, Unstruck);
				Sequence.SetStep(Level, 2);
			}
			return;
		case 2:
			EndAction(0);
			return;
		default:
			return;
		}
	}

	void FUnicornKnight::TurnToPointAction()
	{
		constexpr uint32 Level = 1;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (LiesAhead(Point[0]))
			{
				EndAction(0);
				return;
			}
			Sequence.SetStep(Level, 1);
			return;
		case 1:
			if (TurnStep(Level + 1))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	void FUnicornKnight::SummonFellows()
	{
		if (Objects == nullptr)
		{
			return;
		}
		const std::array<float, 2> Place = Body.Motion.Position;
		// Two casters, walking in from the far side of either edge; or two hunters and two knights, the way it faces
		// and the other by turns.
		if (!bOtherSummons)
		{
			for (const float Side : {-1.0f, 1.0f})
			{
				if (FRefinedEnemy* Fellow = Objects->Summon(FElfCaster::Type, 0, *this, Place, FacingX))
				{
					Fellow->EnterFromViewEdge(Side, 2);
				}
			}
			return;
		}
		float Facing = FacingX;
		for (const int32 Kind : {FElfHunter::Type, FElfHunter::Type, FElfKnight::Type, FElfKnight::Type})
		{
			if (FRefinedEnemy* Fellow = Objects->Summon(Kind, 0, *this, Place, Facing))
			{
				Fellow->EnterFromViewEdge(Facing, 2);
			}
			Facing = -Facing;
		}
	}

	void FUnicornKnight::ChooseScriptedMode()
	{
		// A mode drawn anew (up to ten draws while it is the mode just over): just after its boss gauge broke, its
		// summons; with the target it is set on behind it its slides and leaps, its whirlwinds or two slides; else also
		// its waves, its tackles, an item and its thrusts.
		constexpr Combat::FTableChoice Summons[] = {{145, 100}};
		constexpr Combat::FTableChoice Behind[] = {{140, 20}, {143, 20}, {148, 20}, {EnemyAction::FirstScripted, 40}};
		constexpr Combat::FTableChoice Ahead[] = {
			{140, 20}, {141, 20}, {142, 20}, {143, 20}, {146, 20}, {147, 20}, {EnemyAction::FirstScripted, 40},
		};
		const uint16 Current = ScriptedMode();
		const bool bSummons = bGaugeBroken;
		bGaugeBroken = false;
		const bool bFromBehind = !bSummons && Engaged != nullptr && NotFacing(Engaged);
		int32 Mode = EnemyAction::FirstScripted;
		for (int32 Tries = 1;; ++Tries)
		{
			Mode = bSummons ? Combat::TablePick(Random, Summons)
				: bFromBehind ? Combat::TablePick(Random, Behind) : Combat::TablePick(Random, Ahead);
			if (Mode != Current || 10 <= Tries)
			{
				break;
			}
		}
		StartScriptedMode(static_cast<uint16>(Mode));
	}

	void FUnicornKnight::ScriptedList(int32 Index)
	{
		using namespace UnicornKnightAction;
		constexpr uint32 Level = 1;
		int32 Run = 0;
		switch (Index)
		{
		case 0:
			// A slide, then its leaping thrust three times, turning to its point between.
			Run = RunCommands(Level, {{SlideStep}, {JumpThrust}, {TurnToPoint}, {JumpThrust}, {TurnToPoint},
				{JumpThrust}});
			break;
		case 1:
			// Two slides, then three waves along the ground.
			Run = RunCommands(Level, {{SlideStep}, {SlideStep}, {GroundWaveThrust}, {GroundWaveThrust},
				{GroundWaveThrust}});
			break;
		case 2:
			// A slide, a leap either way, two tackles and its long tackle.
			Run = RunCommands(Level, {{SlideStep}, {RandomJumpThrust}, {Tackle}, {Tackle}, {LongTackle}});
			break;
		case 3:
			// A leaping thrust and three whirlwind swings.
			Run = RunCommands(Level, {{JumpThrust}, {WhirlwindSwing}, {WhirlwindSwing}, {WhirlwindSwing}});
			break;
		case 4:
		case 5:
			// Its summoning thrust, for casters (144) or for hunters and knights (145).
			bOtherSummons = Index == 5;
			if (RunCommand(Level, {SummonThrust}) == 1)
			{
				EndScriptedList();
			}
			return;
		case 6:
			TakeUpItemList();
			return;
		case 7:
			// Its three thrusts, a lunge and a leaping thrust; over early once its target is behind it.
			Run = RunCommands(Level, {{LowThrust}, {HighThrust}, {LevelThrust}, {Lunge}, {JumpThrust}});
			if (Run == 2 && Engaged != nullptr && NotFacing(Engaged))
			{
				Run = 1;
			}
			break;
		case 8:
			Run = RunCommands(Level, {{SlideStep}, {SlideStep}});
			break;
		default:
			return;
		}
		if (Run == 1)
		{
			EndScriptedList();
		}
	}
}
