#include "Simulation/Enemies/Warrior.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** WARRIOR.*: its idle, its paces, its quick step, its slashes and finish, its leap, its ranges, its barehanded
		 * time. */
		namespace Parameter
		{
			constexpr std::size_t IdleFrames = 0xA6D, MoveSpeed = 0xA6E, DashSpeed = 0xA6F;
			constexpr std::size_t StepSpeedX = 0xA70, StepSpeedY = 0xA71;
			constexpr std::size_t SlashSpeed = 0xA72, SlashDeceleration = 0xA73;
			constexpr std::size_t SecondSlashSpeed = 0xA74, SecondSlashDeceleration = 0xA75;
			constexpr std::size_t FinishWait = 0xA76, FinishSpeed = 0xA77, FinishDeceleration = 0xA78;
			constexpr std::size_t JumpSlashPace = 0xA79, JumpSlashGravity = 0xA7A;
			constexpr std::size_t RangeNearest = 0xA7B, RangeShort = 0xA7C, RangeMiddle = 0xA7D, RangeLong = 0xA7E;
			constexpr std::size_t FarHeight = 0xA7F, LimitHeight = 0xA80, BarehandTimeout = 0xA81;
		}

		/** Its attacks: the slashes, the finish, the jumping slash falling and landed. */
		constexpr int32 SlashAttack = 0x70A, SecondSlashAttack = 0x70B, FinishAttack = 0x70C;
		constexpr int32 JumpFallAttack = 0x70D, JumpLandAttack = 0x70E;
		/** The box of its hand, from which it throws and its blows strike the ground; how far up rubble may rise. */
		constexpr uint32 HandBox = 3;
		constexpr float RubbleStep = 60.0f;
		/** The jumping slash's recovery frames; its armed run distance. */
		constexpr int32 JumpSlashRecovery = 0x3C;
		constexpr float ArmedRunFrom = 400.0f;

		/** Its animations by request: armed, and barehanded (-1: none). */
		struct FPose
		{
			int32 Request, Armed, Barehanded;
		};
		constexpr FPose Poses[] = {
			{10000, 1, 2}, {10001, 0x34, 0x3E}, {10002, 7, -1}, {10003, 6, -1}, {10004, 8, -1}, {10005, 9, -1},
			{10007, 0xB, -1}, {10008, 0xA, -1}, {10009, 0xC, -1}, {10010, 0xD, -1}, {10012, 0xF, 0x13},
			{10013, 0xE, 0x12}, {10014, 0x10, 0x14}, {10015, 0x11, 0x15}, {10016, 0x16, 0x1C}, {10017, 0x17, 0x1D},
			{10018, 0x18, 0x1E}, {10019, 0x1B, 0x21}, {10020, 0x19, 0x1F}, {10021, 0x35, 0x3F}, {10022, 0x36, 0x40},
			{10023, 0x37, 0x41}, {10028, 0x38, 0x42}, {10029, 0x3B, 0x45}, {10030, 0x39, 0x43}, {10031, 0x2A, -1},
			{10032, 0x2B, -1}, {10033, 0x2C, -1}, {10034, 0x2D, -1}, {10035, 0x2E, -1}, {10036, 0x2F, -1},
			{10038, 0x30, -1}, {10039, 0x31, -1}, {10046, 0x59, -1}, {10047, 0x5B, -1}, {10048, 0x5E, -1},
			{10050, 0x32, 0x3C}, {10058, 0x46, 0x49}, {10059, 0x47, 0x4A}, {10060, 0x48, 0x4B}, {10061, 0x32, 0x3C},
			{10062, 4, 5}, {20002, 0x16, 0x1C}, {20003, 0x17, 0x1D}, {20004, 0x18, 0x1E}, {20005, 0x19, 0x1F},
			{20006, 0x22, 0x26}, {20007, 0x23, 0x27}, {20008, 0x24, 0x28}, {20009, 0x19, 0x1F},
		};
	}

	FWarrior::FWarrior(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	void FWarrior::Forget(const FRefinedObject& Gone)
	{
		if (Weapon == &Gone)
		{
			Weapon = nullptr;
		}
		FRefinedEnemy::Forget(Gone);
	}

	int32 FWarrior::MapAnimation(int32 Request)
	{
		for (const FPose& Pose : Poses)
		{
			if (Pose.Request == Request)
			{
				return bBarehanded ? Pose.Barehanded : Pose.Armed;
			}
		}
		return -1;
	}

	std::array<float, 4> FWarrior::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	float FWarrior::RunFrom() const
	{
		// Barehanded, it always runs.
		return bBarehanded ? 0.0f : ArmedRunFrom;
	}

	int32 FWarrior::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return Parameters.Int(Parameter::IdleFrames);
	}

	FMoveSpeeds FWarrior::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::MoveSpeed), 0.4f, 0.2f};
	}

	FMoveSpeeds FWarrior::RunSpeeds() const
	{
		return {Parameters.Float(Parameter::DashSpeed), 1.2f, 0.2f};
	}

	std::array<float, 2> FWarrior::HopSpeed() const
	{
		return {Parameters.Float(Parameter::StepSpeedX), -Parameters.Float(Parameter::StepSpeedY)};
	}

	std::array<float, 2> FWarrior::HopBackSpeed() const
	{
		return HopSpeed();
	}

	void FWarrior::AfterStep()
	{
		// Barehanded, it counts the frames so and pushes no one.
		if (bBarehanded)
		{
			if (BarehandFrames != ~0u)
			{
				++BarehandFrames;
			}
			ObjectFlags[0] |= Object::NoPush;
		}
	}

	void FWarrior::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind == WarriorShot::Rubble)
		{
			// The common effects' rubble, one of two looks by a draw.
			Look = FShotLook{};
			Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
			Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) + 0x2B;
		}
		else if (Kind == WarriorShot::Weapon)
		{
			// Its weapon flies and lies in its own body.
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = 0x67;
			Look.Poses[7] = 0x69;
		}
	}

	int32 FWarrior::Choose(const FTargetMeasure& Of)
	{
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		const float Gap = Of.Gap, Rise = Of.Height;
		const bool bFar = Parameters.Float(Parameter::FarHeight) <= Rise;
		const bool bBeyond = Parameters.Float(Parameter::LimitHeight) <= Rise;
		constexpr int32 Walk = ObjectAction::Walk, Guard = ObjectAction::Guard, Turn = ObjectAction::Turn;
		constexpr int32 Hop = EnemyAction::Hop, HopBack = EnemyAction::HopBack;
		if (Of.bBehind)
		{
			if (Short <= Gap)
			{
				constexpr int32 Choices[] = {Turn, Walk};
				constexpr int32 Weights[] = {0xB332, 0x4CCC};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			constexpr int32 Choices[] = {Turn, HopBack};
			constexpr int32 Weights[] = {0xB332, 0x4CCC};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		if (Gap <= Short)
		{
			if (bFar)
			{
				constexpr int32 Choices[] = {Guard, WarriorAction::GuardedMove, -1};
				constexpr int32 Weights[] = {0x7FFF, 0x3333, 0x4CCC};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			constexpr int32 Choices[] = {WarriorAction::Slash, WarriorAction::SecondSlash, WarriorAction::Combination,
				Guard, WarriorAction::GuardedMove};
			constexpr int32 Weights[] = {0x4CCC, 0x4CCC, 0x4CCC, 0x1999, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0x11996);
		}
		if (Gap <= Middle)
		{
			if (bFar && bBeyond)
			{
				constexpr int32 Choices[] = {Walk, WarriorAction::GuardedMove};
				constexpr int32 Weights[] = {0xB332, 0x4CCC};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
			}
			if (bFar)
			{
				constexpr int32 Choices[] = {Walk, WarriorAction::GuardedMove, WarriorAction::Lob};
				constexpr int32 Weights[] = {0x7FFF, 0x3333, 0x1999};
				return Combat::WeightedPick(Random, Choices, Weights, 0xCCCB);
			}
			constexpr int32 Choices[] = {Walk, Hop, WarriorAction::GuardedMove, WarriorAction::Throw};
			constexpr int32 Weights[] = {0x6666, 0x4CCC, 0x3333, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
		}
		if (Gap <= Long)
		{
			if (bFar && bBeyond)
			{
				constexpr int32 Choices[] = {Walk, -1};
				constexpr int32 Weights[] = {0xCCCC, 0x3333};
				return Combat::WeightedPick(Random, Choices, Weights, 0xFFFF);
			}
			if (bFar)
			{
				constexpr int32 Choices[] = {Walk, WarriorAction::JumpSlash, WarriorAction::Lob};
				constexpr int32 Weights[] = {0x6666, 0x3333, 0x1999};
				return Combat::WeightedPick(Random, Choices, Weights, 0xB332);
			}
			constexpr int32 Choices[] = {Walk, WarriorAction::JumpSlash, WarriorAction::Lob};
			constexpr int32 Weights[] = {0x7FFF, 0x4CCC, 0x1999};
			return Combat::WeightedPick(Random, Choices, Weights, 0xE664);
		}
		constexpr int32 Choices[] = {Walk, -1};
		constexpr int32 Weights[] = {0x7FFF, 0x7FFF};
		return Combat::WeightedPick(Random, Choices, Weights, 0xFFFE);
	}

	int32 FWarrior::ChooseBarehanded()
	{
		// It takes up its weapon close by; else, barehanded long enough, it draws another; else it walks to it.
		if (Weapon == nullptr)
		{
			return ObjectAction::Walk;
		}
		const FTargetMeasure ToWeapon = MeasureTarget(*Weapon);
		if (ToWeapon.Gap < Parameters.Float(Parameter::RangeNearest))
		{
			return WarriorAction::TakeUp;
		}
		if (static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::BarehandTimeout))) < BarehandFrames)
		{
			return WarriorAction::Rearm;
		}
		return ObjectAction::Walk;
	}

	bool FWarrior::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		const int32 Chosen = bBarehanded ? ChooseBarehanded() : Choose(Measure);
		const auto Bounds = Ranges();
		const float Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		switch (Chosen)
		{
		case -1:
			return false;
		case ObjectAction::Walk:
			// Armed (or with nothing to fetch), it walks to within its short range from beyond it, else out to between
			// its middle and long; barehanded, right up to its weapon.
			if (!bBarehanded || Weapon == nullptr)
			{
				const bool bBeyond = Short < Measure.Gap;
				return OrderWalk(Combat::RandomBetween(Random, bBeyond ? 0.0f : Middle, bBeyond ? Short : Long), *Target,
					false);
			}
			return OrderWalk(0.0f, *Weapon, true);
		case WarriorAction::GuardedMove:
		{
			// Facing its target, it steps on its guard its short range back when close, else as far on.
			FacingX = Measure.Side;
			const auto& Own = Body.Motion.Position;
			Point = Own;
			Point[0] = Measure.Gap <= Short ? Own[0] - Short * FacingX : Short * FacingX + Own[0];
			break;
		}
		case WarriorAction::JumpSlash:
			Point = Measure.Place;
			break;
		case WarriorAction::Lob:
			Point = Measure.Centre;
			break;
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FWarrior::ClassAction(uint16 Number)
	{
		bool bDone = false;
		switch (Number)
		{
		case WarriorAction::GuardedMove:
			if (GuardedMoveTo({1.0f, 1.0f, 1.0f}, 1, Point))
			{
				Request(ObjectAction::Guard);
			}
			return;
		case WarriorAction::TakeUp:
			bDone = TakeUp();
			break;
		case WarriorAction::Slash:
			bCutting = true;
			AttackId = SlashAttack;
			bDone = AttackSequence(1.0f, Parameters.Float(Parameter::SlashSpeed),
				Parameters.Float(Parameter::SlashDeceleration), 1, 0x50, 0x51, 0x52, -1, -1, false);
			break;
		case WarriorAction::SecondSlash:
			bCutting = true;
			AttackId = SecondSlashAttack;
			bDone = AttackSequence(1.0f, Parameters.Float(Parameter::SecondSlashSpeed),
				Parameters.Float(Parameter::SecondSlashDeceleration), 1, 0x54, 0x56, 0x57, -1, -1, false);
			break;
		case WarriorAction::Combination:
			bCutting = true;
			bDone = Combination();
			break;
		case WarriorAction::JumpSlash:
			bDone = JumpSlash();
			break;
		case WarriorAction::Throw:
			bDone = Throw(false);
			break;
		case WarriorAction::Lob:
			bDone = Throw(true);
			break;
		case WarriorAction::Rearm:
			bDone = Rearm();
			break;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	bool FWarrior::TakeUp()
	{
		constexpr uint32 Level = 1;
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
		ObjectFlags[0] |= Object::NoPush;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// To just short of where its weapon lies, facing the way it was thrown.
			if (Sequence.OnEntry(Level, true) && Weapon != nullptr)
			{
				const auto& Lying = Weapon->Body.Motion.Position;
				Point = Lying;
				Point[0] = NearerX(Body.Motion.Position[0], Lying[0] + Weapon->Way()[0] * -30.0f);
				FacingX = Weapon->Way()[0];
			}
			SteerToward(Point, {3.0f, 0.4f, 0.2f}, false, false);
			if (PlayToEnd(Level + 1, 0x65))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				Armed();
			}
			return PlayToEnd(Level + 1, 0x66);
		default:
			return false;
		}
	}

	bool FWarrior::Combination()
	{
		constexpr uint32 Level = 1;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		case 1:
		{
			const bool bFirst = Sequence.Steps()[Level] == 0;
			AttackId = bFirst ? SlashAttack : SecondSlashAttack;
			const bool bStruck = bFirst
				? AttackSequence(1.0f, Parameters.Float(Parameter::SlashSpeed), Parameters.Float(Parameter::SlashDeceleration),
					Level + 1, 0x50, 0x51, -1, -1, -1, false)
				: AttackSequence(1.0f, Parameters.Float(Parameter::SecondSlashSpeed),
					Parameters.Float(Parameter::SecondSlashDeceleration), Level + 1, 0x55, 0x56, -1, -1, -1, false);
			if (bStruck)
			{
				Sequence.SetStep(Level, static_cast<uint16>(Sequence.Steps()[Level] + 1));
			}
			return false;
		}
		case 2:
			AttackId = FinishAttack;
			return Finish(Level + 1, 0x5A, static_cast<int32>(Parameters.Float(Parameter::FinishWait)));
		default:
			return false;
		}
	}

	bool FWarrior::Finish(uint32 Level, int32 WindUp, int32 RecoveryFrames)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (AttackSequence(1.0f, Parameters.Float(Parameter::FinishSpeed), Parameters.Float(Parameter::FinishDeceleration),
				Level + 1, WindUp, 0x5B, -1, -1, -1, false))
			{
				Sequence.SetStep(Level, 1);
			}
			// The blow raises rubble along the ground from its hand.
			if (ShotPointPosed())
			{
				if (const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0))
				{
					LaunchGroundShot(WarriorShot::Rubble, *Hand, {FacingX, 0.0f}, 0, 1.0f, (*Hand)[1], RubbleStep);
				}
			}
			return false;
		case 1:
			return Recover(Level + 1, RecoveryFrames);
		default:
			return false;
		}
	}

	bool FWarrior::Recover(uint32 Level, int32 Frames)
	{
		ObjectFlags[1] |= Object1::Weightless;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x5D);
			}
			if (static_cast<uint32>(Frames) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x5E);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FWarrior::JumpSlash()
	{
		constexpr uint32 Level = 1;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			const float Pull = Parameters.Float(Parameter::JumpSlashGravity);
			const std::array<float, 2> Leap = LeapSpeedTo(Parameters.Float(Parameter::JumpSlashPace), Pull,
				Body.Motion.Position, Point);
			if (LeapAttack(Pull, Level + 1, 10016, 10017, 0x6D, 0x6E, -1, Leap, JumpFallAttack, JumpLandAttack, -1))
			{
				Sequence.SetStep(Level, 1);
			}
			if (ShotPointPosed())
			{
				if (const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0))
				{
					LaunchGroundShot(WarriorShot::Rubble, *Hand, {FacingX, 0.0f}, 0, 1.0f, (*Hand)[1], RubbleStep);
				}
			}
			return false;
		}
		case 1:
			return Recover(Level + 1, JumpSlashRecovery);
		default:
			return false;
		}
	}

	bool FWarrior::Throw(bool bLob)
	{
		const bool bDone = PlayToEnd(1, bLob ? 0x6A : 100);
		if (bDone)
		{
			EndAction(0);
		}
		if (!ShotPointPosed())
		{
			return false;
		}
		const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0);
		if (!Hand)
		{
			return false;
		}
		if (!bLob)
		{
			ThrowWeapon(*Hand, {FacingX, -0.5f});
			return false;
		}
		// Lobbed onto its point at its kind's speed, which it flies at whatever the leap asks.
		const FShotRecord* Record = FindShot(WarriorShot::Weapon);
		const float Pace = Record != nullptr ? Record->Speed() : 10.0f;
		const std::array<float, 2> Way = LeapSpeedTo(Pace, 0.7f, *Hand, Point);
		if (FRefinedShot* Thrown = ThrowWeapon(*Hand, Way))
		{
			const float Speed = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
			Thrown->SetTopSpeed(Speed);
			Thrown->SetStartSpeed(Speed);
		}
		return false;
	}

	FRefinedShot* FWarrior::ThrowWeapon(std::array<float, 2> Place, std::array<float, 2> Way)
	{
		if (bBarehanded || Weapon != nullptr)
		{
			return nullptr;
		}
		Weapon = LaunchShot(WarriorShot::Weapon, Place, Way);
		bBarehanded = true;
		return Weapon;
	}

	bool FWarrior::Rearm()
	{
		constexpr uint32 Level = 1;
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
		ObjectFlags[0] |= Object::NoPush;
		if (Sequence.Steps()[Level] != 0)
		{
			return false;
		}
		if (Sequence.OnEntry(Level, true))
		{
			Armed();
		}
		return PlayToEnd(Level + 1, 3);
	}

	void FWarrior::Armed()
	{
		if (Weapon != nullptr)
		{
			Weapon->EndTask();
		}
		bBarehanded = false;
		if (Settings().WarriorBarehand == EWarriorBarehand::Afresh)
		{
			BarehandFrames = 0;
		}
	}

	bool FWarrior::CounterStep(uint32 Level)
	{
		AttackId = CounterAttack();
		return Finish(Level, 0x59, 60);
	}
}
