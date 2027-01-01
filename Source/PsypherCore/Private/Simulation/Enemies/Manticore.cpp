#include "Simulation/Enemies/Manticore.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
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
			constexpr std::size_t IdleFrames = 0x132F, LongIdleFrames = 0x1330;
			constexpr std::size_t RunSpeed = 0x1331, RunGain = 0x1332, RunSlowing = 0x1333;
			constexpr std::size_t HopAcross = 0x1334, HopUp = 0x1335;
			constexpr std::size_t BiteRate = 0x1336;
			constexpr std::size_t TackleInterval = 0x1337, TackleRate = 0x1338, TackleSpeed = 0x1339,
				TackleSlowing = 0x133A, TackleRepeats = 0x133B;
			constexpr std::size_t PressInterval = 0x133D, PressSpeed = 0x133E, PressWaitFrames = 0x133F;
			constexpr std::size_t PoisonShare = 0x1340, PoisonInterval = 0x1341, PoisonRate = 0x1342,
				PoisonRaised = 0x1343, PoisonFrames = 0x1344, PoisonLowered = 0x1345, PoisonEvery = 0x1346;
			constexpr std::size_t BackTailRate = 0x1347;
			constexpr std::size_t ScratchRate = 0x1348, ScratchSpeed = 0x1349;
			constexpr std::size_t RangeNearest = 0x134A, RangeShort = 0x134B, RangeMiddle = 0x134C,
				RangeLong = 0x134D, FarHeight = 0x134E, LimitHeight = 0x134F;
		}

		/** Its poses by the request each answers. */
		struct FPose
		{
			int32 Request, Animation;
		};
		constexpr FPose Poses[] = {
			{10000, 1}, {10001, 0x31}, {10002, 7}, {10003, 6}, {10004, 8}, {10005, 9}, {10007, 0xF}, {10008, 0xE},
			{10009, 0x10}, {10010, 0x11}, {10012, 0x17}, {10013, 0x16}, {10014, 0x18}, {10015, 0x19}, {10016, 0x1B},
			{10017, 0x1C}, {10018, 0x1D}, {10019, 0x20}, {10020, 0x1E}, {10021, 0x33}, {10022, 0x34}, {10023, 0x35},
			{10028, 0x36}, {10029, 0x38}, {10030, 0x37}, {10031, 0x2B}, {10032, 0x2C}, {10033, 0x2D}, {10034, 0x2E},
			{10046, 0x42}, {10047, 0x43}, {10048, 0x44}, {10050, 0x2F}, {10051, 0x30}, {10058, 0x39}, {10059, 0x3A},
			{10060, 0x3B}, {10061, 0x2F}, {10062, 4}, {20002, 0x1B}, {20003, 0x1C}, {20004, 0x1D}, {20005, 0x1E},
			{20006, 0x1B}, {20007, 0x1C}, {20008, 0x1D}, {20009, 0x1E},
		};

		/** Its one zone (a box about its body, turned with it): close behind it, its tail's reach. */
		constexpr std::array<float, 4> TailZone{-300.0f, -350.0f, -150.0f, 0.0f};

		/** Its attacks: its scratch; its bite level and upward, and its second bite; its press falling and landing;
		 * its tackle; its poisoned tail; its tail swept behind it. */
		constexpr int32 ScratchAttack = 0x337, BiteAttack = 0x338, SecondBiteAttack = 0x33A, PressFallAttack = 0x33B,
			PressLandAttack = 0x33C, TackleAttack = 0x33D, PoisonTailAttack = 0x33E, BackTailAttack = 0x33F;
		/** The common effect of its poisoned tail's cloud. */
		constexpr int32 PoisonCloud = 0x60;
	}

	FManticore::FManticore(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FManticore::MapAnimation(int32 Request)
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

	int32 FManticore::ChoosePart(int32 StageLevel) const
	{
		return StageLevel < 3 ? 1 : 0;
	}

	std::array<float, 4> FManticore::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	float FManticore::RunFrom() const
	{
		return Parameters.Float(Parameter::RangeLong);
	}

	FMoveSpeeds FManticore::RunSpeeds() const
	{
		return {Parameters.Float(Parameter::RunSpeed), Parameters.Float(Parameter::RunGain),
			Parameters.Float(Parameter::RunSlowing)};
	}

	std::array<float, 2> FManticore::HopSpeed() const
	{
		return {Parameters.Float(Parameter::HopAcross), -Parameters.Float(Parameter::HopUp)};
	}

	std::array<float, 2> FManticore::HopBackSpeed() const
	{
		return {Parameters.Float(Parameter::HopAcross), -Parameters.Float(Parameter::HopUp)};
	}

	const std::array<float, 4>* FManticore::Zone(int32 Index) const
	{
		return Index == 0 ? &TailZone : nullptr;
	}

	int32 FManticore::IdleChoiceFrames(uint16 Ended) const
	{
		// It idles longer after its tackles have run their most, or after a bite that struck.
		const int32 MostTackles = static_cast<int32>(Parameters.Float(Parameter::TackleRepeats));
		bool bLong = false;
		if (Ended == ManticoreAction::Tackle)
		{
			bLong = 1 < MostTackles && MostTackles <= Repeats;
		}
		else if (static_cast<uint16>(Ended - ManticoreAction::Bite) < 2)
		{
			bLong = (Body.Motion.ContactFlags & Contact::Struck) != 0;
		}
		return static_cast<int32>(Parameters.Float(bLong ? Parameter::LongIdleFrames : Parameter::IdleFrames));
	}

	bool FManticore::MayChooseAfter(uint16 Number) const
	{
		if (FRefinedEnemy::MayChooseAfter(Number) || static_cast<uint16>(Number - ManticoreAction::BackTail) < 2)
		{
			return true;
		}
		// After a tackle, while it has tackled no more than its most running.
		const int32 MostTackles = static_cast<int32>(Parameters.Float(Parameter::TackleRepeats));
		return Number == ManticoreAction::Tackle && 0 < MostTackles && Repeats <= MostTackles;
	}

	void FManticore::ClassBeforeStep()
	{
		// Each wait runs down but in its own action.
		const uint16 Number = Action();
		if (Number != ManticoreAction::Tackle && 0 < TackleWait)
		{
			--TackleWait;
		}
		if (Number != ManticoreAction::JumpPress && 0 < PressWait)
		{
			--PressWait;
		}
		if (Number != ManticoreAction::PoisonTail && 0 < PoisonWait)
		{
			--PoisonWait;
		}
	}

	void FManticore::DressShot(int32 Kind, FShotLook& Look)
	{
		// The common effects' looks, each of two by a draw.
		const auto Pick = [this](int32 First) { return static_cast<int32>(Random.Next() & 1u) + First; };
		switch (Kind)
		{
		case ManticoreShot::PressShock:
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
			Look.Poses[3] = Pick(0x2D);
			return;
		case ManticoreShot::PoisonBubble:
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
			Look.Poses[2] = Pick(0x61);
			Look.Poses[3] = Pick(0x63);
			Look.Poses[4] = Pick(0x65);
			Look.Poses[6] = Pick(0x65);
			Look.Poses[7] = Pick(0x65);
			return;
		default:
			return;
		}
	}

	int32 FManticore::Choose(const FTargetMeasure& Of, uint16 Ended)
	{
		using namespace ManticoreAction;
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		const int32 MostTackles = static_cast<int32>(Parameters.Float(Parameter::TackleRepeats));
		const auto Chance = [this](uint32 Percent)
		{
			return Random.Next() % 100u < Percent;
		};
		if (Ended == Tackle)
		{
			// Its tackle carried it past its target: it may tackle back through it.
			if (0 < MostTackles && Repeats < MostTackles && Of.bBehind && Of.Gap < Long)
			{
				return Tackle;
			}
		}
		else if (Ended == Scratch)
		{
			// After its scratch only a bite follows, its target close ahead: level, or upward at one above it.
			if (!Of.bBehind && Of.Gap < Short)
			{
				if (Of.Height < Far)
				{
					return Bite;
				}
				if (Of.Height < Limit)
				{
					return BiteUp;
				}
			}
			return -1;
		}
		if (Of.bBehind)
		{
			if (Short <= Of.Gap)
			{
				constexpr int32 Choices[] = {ObjectAction::Turn, ObjectAction::Walk};
				constexpr int32 Weights[] = {0xB332, 0x4CCC};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			// Close behind, at its tail's reach, it may sweep its tail.
			if (TargetInZone(Target, 0) && Chance(30))
			{
				return BackTail;
			}
			constexpr int32 Choices[] = {ObjectAction::Turn, EnemyAction::HopBack};
			constexpr int32 Weights[] = {0x7FFF, 0x7FFF};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		// Ahead, its tackle's wait out (which its leap and press heed too; their own wait is read by nothing): within
		// its long range a tackle, within its middle one its leap and press, its target below its limit height.
		if (TackleWait == 0)
		{
			if (Of.Gap < Long && Of.Height < Limit && Chance(60))
			{
				return Tackle;
			}
			if (Of.Gap < Middle && Of.Height < Limit && Chance(50))
			{
				return JumpPress;
			}
		}
		// Worn down, its poison's wait out, its poisoned tail.
		if (HitPointShare() <= Parameters.Float(Parameter::PoisonShare) && PoisonWait == 0 && Of.Gap < Long
			&& Of.Height < Limit && Chance(30))
		{
			return PoisonTail;
		}
		if (Short <= Of.Gap)
		{
			if (Middle <= Of.Gap)
			{
				if (Of.Gap < Long)
				{
					constexpr int32 Choices[] = {ObjectAction::Walk, EnemyAction::Hop};
					constexpr int32 Weights[] = {0x6666, 0x9999};
					return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
				}
				return ObjectAction::Walk;
			}
			if (Of.Height < Far)
			{
				constexpr int32 Choices[] = {Scratch, ObjectAction::Walk};
				constexpr int32 Weights[] = {0xCCCC, 0x3333};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
			}
			return ObjectAction::Walk;
		}
		if (Far <= Of.Height)
		{
			if (Limit <= Of.Height)
			{
				constexpr int32 Choices[] = {EnemyAction::HopBack, ObjectAction::Walk};
				constexpr int32 Weights[] = {0x6666, 0x9999};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
			}
			constexpr int32 Choices[] = {BiteUp, EnemyAction::HopBack};
			constexpr int32 Weights[] = {0xCCCC, 0x3333};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
		}
		constexpr int32 Choices[] = {Bite, Scratch, EnemyAction::HopBack};
		constexpr int32 Weights[] = {0x9999, 0x4CCC, 0x1999};
		return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
	}

	bool FManticore::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		const int32 Chosen = Choose(Measure, ChosenAfter);
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		switch (Chosen)
		{
		case -1:
			return false;
		case ObjectAction::Walk:
			// Away to its long range from within its short one; right up from within its middle; else to its short.
			return OrderWalk(Measure.Gap <= Short ? Long : (Measure.Gap < Middle ? 0.0f : Short), *Target, false);
		case ManticoreAction::Tackle:
		{
			// Through its target to its long range beyond (beyond the gap too, from its short range on), facing it.
			FacingX = Measure.Side;
			Point = Body.Motion.Position;
			const float Reach = Short <= Measure.Gap ? Measure.Gap + Long : Long;
			Point[0] = Body.Motion.Position[0] + Reach * Measure.Side;
			break;
		}
		case ManticoreAction::JumpPress:
			Point = Measure.Centre;
			break;
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FManticore::ClassAction(uint16 Number)
	{
		using namespace ManticoreAction;
		constexpr uint32 Level = 1;
		bool bDone = false;
		switch (Number)
		{
		case Bite:
		case BiteUp:
			bDone = BiteSteps(Level, Number == BiteUp);
			break;
		case Tackle:
			Sequence.OnEntry(0, true);
			if (Charge(Parameters.Float(Parameter::TackleSpeed), 0.0f, 0.0f, Parameters.Float(Parameter::TackleSlowing),
					Parameters.Float(Parameter::TackleRate), Level, 0x59, 0x5A, 0x5B, Point, -1, TackleAttack, -1, false,
					false))
			{
				TackleWait = static_cast<int32>(Parameters.Float(Parameter::TackleInterval));
				bDone = true;
			}
			break;
		case JumpPress:
			JumpPressAction();
			return;
		case PoisonTail:
			PoisonTailAction();
			return;
		case BackTail:
			AttackId = BackTailAttack;
			bDone = BackTailSteps(Level);
			break;
		case Scratch:
			bCutting = true;
			AttackId = ScratchAttack;
			bDone = AttackSequence(Parameters.Float(Parameter::ScratchRate), Parameters.Float(Parameter::ScratchSpeed),
				0.5f, Level, 0x62, 0x63, 0x64, -1, -1, false);
			break;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	bool FManticore::BiteSteps(uint32 Level, bool bUpward)
	{
		const auto Pose = [bUpward](int32 Plain, int32 Upward) { return bUpward ? Upward : Plain; };
		ObjectFlags[1] |= Object1::Weightless;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Its wind-up, slowed.
			AnimationRate = Parameters.Float(Parameter::BiteRate);
			if (PlayToEnd(Level + 1, Pose(0x42, 0x49)))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			// The bite: when it struck, a second bite follows.
			AttackId = BiteAttack | (bUpward ? 1 : 0);
			if (PlayToEnd(Level + 1, Pose(0x43, 0x4A)))
			{
				Sequence.SetStep(Level, (Body.Motion.ContactFlags & Contact::Struck) != 0 ? 3 : 2);
			}
			return false;
		case 2:
			return PlayToEnd(Level + 1, Pose(0x44, 0x4B));
		case 3:
			if (PlayToEnd(Level + 1, Pose(0x45, 0x4C)))
			{
				Sequence.SetStep(Level, 4);
			}
			return false;
		case 4:
			AttackId = SecondBiteAttack;
			if (PlayToEnd(Level + 1, Pose(0x46, 0x4D)))
			{
				Sequence.SetStep(Level, 5);
			}
			return false;
		case 5:
			return PlayToEnd(Level + 1, Pose(0x47, 0x4E));
		default:
			return false;
		}
	}

	void FManticore::JumpPressAction()
	{
		constexpr uint32 Level = 1;
		if (Sequence.OnEntry(0, true))
		{
			PressWait = static_cast<int32>(Parameters.Float(Parameter::PressInterval));
		}
		// Down on the place of the target it is set on (its own, with none).
		const std::array<float, 2> Under = Engaged != nullptr ? Engaged->Body.Motion.Position : Body.Motion.Position;
		if (DropAttack(Parameters.Float(Parameter::PressSpeed), Level + 1, 0x51, 0x53, 0x54, 0x56, Under, PressFallAttack,
				PressLandAttack, static_cast<uint32>(Parameters.Int(Parameter::PressWaitFrames)), -1))
		{
			EndAction(0);
		}
		// As it crouches to leap and as it lands, its feet posed: a shock along the ground ahead.
		const int32 Posed = BodySprite.Animation;
		if ((Posed == 0x51 || Posed == 0x56) && ShotPointPosed())
		{
			if (const std::optional<std::array<float, 2>> Feet = BoxCorner(3, 0))
			{
				constexpr float AnyHeight = 100000.0f, ShockStep = 320.0f;
				LaunchGroundShot(ManticoreShot::PressShock, *Feet, {FacingX, 0.0f}, 0, 1.0f, AnyHeight, ShockStep);
			}
		}
	}

	void FManticore::PoisonTailAction()
	{
		constexpr uint32 Level = 1;
		ObjectFlags[1] |= Object1::Weightless;
		const auto Frames = [this](std::size_t Number) { return static_cast<uint32>(Parameters.Int(Number)); };
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Raised slowly; its wait set anew.
			if (Sequence.OnEntry(Level, true))
			{
				PoisonWait = static_cast<int32>(Parameters.Float(Parameter::PoisonInterval));
			}
			AnimationRate = Parameters.Float(Parameter::PoisonRate);
			if (PlayToEnd(Level + 1, 0x3E))
			{
				Sequence.SetStep(Level, 1);
			}
			return;
		case 1:
			// Held up until its tip is posed.
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x3F);
			}
			AttackId = PoisonTailAttack;
			if (BoxCorner(3, 0).has_value())
			{
				Sequence.SetStep(Level, 2);
			}
			return;
		case 2:
			// Its cloud at its tip for the frames the poison lasts; a while before the bubbles.
			if (Sequence.OnEntry(Level, true))
			{
				if (FStageEffect* Cloud = RaiseCommonEffect(PoisonCloud))
				{
					Cloud->PlayFrames = Parameters.Int(Parameter::PoisonFrames);
					Cloud->AttachAtCorner(*this, 3, 0, true, Action());
				}
			}
			AttackId = PoisonTailAttack;
			if (Frames(Parameter::PoisonRaised) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 3);
			}
			return;
		case 3:
		{
			// Bubbles from its tip every few frames, drifting up ahead at their own speeds and sizes.
			if (Frames(Parameter::PoisonFrames) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 4);
			}
			if (Sequence.Ages()[Level] % Frames(Parameter::PoisonEvery) != 0)
			{
				return;
			}
			const std::optional<std::array<float, 2>> Tip = BoxCorner(3, 0);
			if (!Tip)
			{
				return;
			}
			const float Rise = Combat::RandomBetween(Random, -3.0f, -2.0f);
			if (FRefinedShot* Bubble = LaunchShot(ManticoreShot::PoisonBubble, *Tip, {FacingX, Rise}))
			{
				const float Speed = Combat::RandomBetween(Random, -5.0f, 10.0f);
				Bubble->SetStartSpeed(Speed + Bubble->Speeds()[0]);
				const float Size = Combat::RandomBetween(Random, 0.8f, 1.2f);
				Bubble->SetScale({Size, Size});
			}
			return;
		}
		case 4:
			if (Frames(Parameter::PoisonLowered) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 5);
			}
			return;
		case 5:
			if (PlayToEnd(Level + 1, 0x40))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	bool FManticore::BackTailSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Its sweep; then, its target ahead of it now, its plain end, else its turning end.
			if (AttackSequence(Parameters.Float(Parameter::BackTailRate), 0.0f, 0.5f, Level + 1, 0x5D, 0x5E, -1, -1, -1,
					false))
			{
				const bool bAhead = Engaged != nullptr && Engaged->CanBeTargeted()
					&& LiesAhead(Engaged->Body.Motion.Position[0]);
				Sequence.SetStep(Level, bAhead ? 2 : 1);
			}
			return false;
		case 1:
			if (PlayToEnd(Level + 1, 0x60))
			{
				FacingX = -FacingX;
				return true;
			}
			return false;
		case 2:
			return PlayToEnd(Level + 1, 0x5F);
		default:
			return false;
		}
	}

	bool FManticore::CounterStep(uint32 Level)
	{
		return BiteSteps(Level, false);
	}
}
