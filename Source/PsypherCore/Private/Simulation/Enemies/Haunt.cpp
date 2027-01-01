#include "Simulation/Enemies/Haunt.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StagePlaces.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** HAUNT.*: its paces, its leap, its quick move and after-images, its strikes' wind-ups, its thrust and rocket,
		 * its ranges and heights. */
		namespace Parameter
		{
			constexpr std::size_t MoveSpeed = 0x1237, DashSpeed = 0x1238, DashAccel = 0x1239, DashDecel = 0x123A;
			constexpr std::size_t JumpSpeedX = 0x123B, QuickMoveSpeed = 0x123C;
			constexpr std::size_t ImageEvery = 0x123E, ImageFrames = 0x123F, ImageFade = 0x1240;
			constexpr std::size_t ScratchStart = 0x1241, ThrustStart = 0x1242, ThrustSpeed = 0x1243, ThrustDecel = 0x1244;
			constexpr std::size_t RocketStart = 0x1245, RocketSpeed = 0x1246;
			constexpr std::size_t RangeNearest = 0x1247, RangeShort = 0x1248, RangeMiddle = 0x1249, RangeLong = 0x124A;
			constexpr std::size_t FarHeight = 0x124B, LimitHeight = 0x124C;
		}

		/** Its attacks: the scratch, the thrust, the rocket. */
		constexpr int32 ScratchAttack = 0x2F3, ThrustAttack = 0x2F4, RocketAttack = 0x2F5;
		/** The gravity its leap flies under. */
		constexpr float Pull = 0.7f;

		/** Its animations by request (-1: none). */
		constexpr int32 Poses[][2] = {
			{10000, 1}, {10001, 6}, {10002, 0x23}, {10003, 0x22}, {10004, 0x24}, {10005, 0x25}, {10007, 0x1E},
			{10008, 0x1D}, {10009, 0x1F}, {10010, 0x20}, {10012, 0x28}, {10013, 0x27}, {10014, 0x29}, {10015, 0x2A},
			{10016, 0x2C}, {10017, 0x2D}, {10018, 0x2D}, {10019, 0x2D}, {10020, 0x2E}, {10021, 9}, {10022, 0xA},
			{10024, 0xB}, {10025, 0xC}, {10026, 0xD}, {10028, 0xD}, {10029, 0x10}, {10031, 0x18}, {10032, 0x19},
			{10033, 0x1A}, {10034, 0x1B}, {10046, 0x30}, {10047, 0x31}, {10048, 0x32}, {10050, 4}, {10058, 0x13},
			{10059, 0x14}, {10060, 0x15}, {10061, 4}, {10062, 3}, {10063, 0}, {20002, 0x2C}, {20003, 0x2D},
			{20004, 0x2D}, {20005, 0x2E}, {20006, 0x2C}, {20007, 0x2D}, {20008, 0x2D}, {20009, 0x2E},
		};

		bool Between(float Value, float One, float Other)
		{
			return std::min(One, Other) <= Value && Value <= std::max(One, Other);
		}
	}

	FHaunt::FHaunt(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FHaunt::MapAnimation(int32 Request)
	{
		for (const auto& [Number, Animation] : Poses)
		{
			if (Number == Request)
			{
				return Animation;
			}
		}
		return -1;
	}

	std::array<float, 4> FHaunt::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	FMoveSpeeds FHaunt::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::MoveSpeed), 0.4f, 0.2f};
	}

	FMoveSpeeds FHaunt::RunSpeeds() const
	{
		return {Parameters.Float(Parameter::DashSpeed), Parameters.Float(Parameter::DashAccel),
			Parameters.Float(Parameter::DashDecel)};
	}

	bool FHaunt::MayChooseAfter(uint16 Number) const
	{
		return FRefinedEnemy::MayChooseAfter(Number) || Number == HauntAction::QuickMove;
	}

	void FHaunt::ActionChanging(uint16 Next)
	{
		// Knocked down, a burst of its own where it stands.
		if (Next == ObjectAction::Down)
		{
			if (FStageEffect* Burst = RaiseOwnEffect(8))
			{
				Burst->Place = Body.Motion.Position;
			}
		}
	}

	int32 FHaunt::Choose(const FTargetMeasure& Of, uint16 Ended)
	{
		const auto Bounds = Ranges();
		const float Nearest = Bounds[0], Short = Bounds[1], Middle = Bounds[2];
		const float Far = Parameters.Float(Parameter::FarHeight), Limit = Parameters.Float(Parameter::LimitHeight);
		// Out of a quick move: turned about to a target behind it, or a scratch at one within its nearest range and not
		// far below or above; else nothing.
		if (Ended == HauntAction::QuickMove)
		{
			if (Of.bBehind)
			{
				return ObjectAction::Turn;
			}
			return Of.Gap <= Nearest && Of.Height <= Far ? HauntAction::Scratch : -1;
		}
		Combat::FWeightedChoices Choices;
		if (Of.bBehind)
		{
			Choices.Add(ObjectAction::Turn, 0xB332);
			if (Of.Gap <= Nearest)
			{
				Choices.Add(EnemyAction::HopBack, 0x4CCC);
			}
		}
		else if (Of.Gap <= Short && Far < Of.Height)
		{
			// Close beneath (or above) a target far from its level: a walk, a guard, a hop back or its rocket.
			Choices.Add(ObjectAction::Walk, 0x7FFF);
			Choices.Add(ObjectAction::Guard, 0x4CCC);
			Choices.Add(EnemyAction::HopBack, 0x3333);
			Choices.Add(HauntAction::Rocket, 0x7FFF);
		}
		else if (Of.Gap <= Nearest)
		{
			Choices.Add(HauntAction::Scratch, 0xE665);
			Choices.Add(HauntAction::Thrust, 0x1999);
		}
		else if (Of.Gap <= Short)
		{
			Choices.Add(HauntAction::Thrust, 0x7FFF);
			Choices.Add(ObjectAction::Walk, 0x6666);
			Choices.Add(ObjectAction::Guard, 0x1999);
		}
		else if (Middle < Of.Gap)
		{
			Choices.Add(HauntAction::QuickMove, 0xB332);
		}
		else if (Of.Height <= Limit && Of.Height <= Far)
		{
			Choices.Add(HauntAction::QuickMove, 0xB332);
			Choices.Add(ObjectAction::Jump, 0x3333);
			Choices.Add(EnemyAction::Hop, 0x1999);
		}
		else
		{
			// Within its limit height it darts less often than beyond it.
			Choices.Add(HauntAction::QuickMove, Of.Height <= Limit ? 0x6666 : 0x7FFF);
			Choices.Add(HauntAction::Rocket, 0x3333);
		}
		return Choices.Pick(Random);
	}

	bool FHaunt::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		const int32 Chosen = Choose(Measure, Action());
		const auto Bounds = Ranges();
		const float Nearest = Bounds[0], Short = Bounds[1], Middle = Bounds[2], Long = Bounds[3];
		switch (Chosen)
		{
		case -1:
			return false;
		case HauntAction::QuickMove:
			// Up to its nearest range short of its target (onto it, when already within that range).
			Point = Measure.Place;
			if (Nearest < Measure.Gap)
			{
				Point[0] = Measure.Place[0] - Nearest * Measure.Side;
			}
			break;
		case HauntAction::Rocket:
			Point = Measure.Centre;
			break;
		case ObjectAction::Walk:
		{
			// Out to the next band of its ranges: within its nearest to its short, within its short to its middle; from
			// its long range in to between its middle and long; between them, right up.
			float Distance = 0.0f;
			if (Measure.Gap <= Nearest)
			{
				Distance = Combat::RandomBetween(Random, Nearest, Short);
			}
			else if (Measure.Gap <= Short)
			{
				Distance = Combat::RandomBetween(Random, Short, Middle);
			}
			else if (Long <= Measure.Gap)
			{
				Distance = Combat::RandomBetween(Random, Middle, Long);
			}
			return OrderWalk(Distance, *Target, false);
		}
		case ObjectAction::Jump:
		{
			// A leap over its target, as far past it as it stands from it (its short range at least), in whole frames
			// (60 at least) at its leap's pace.
			const float Reach = std::max(Short, Measure.Gap);
			Point = {Reach * Measure.Side + Measure.Place[0], Body.Motion.Position[1]};
			const int32 Frames = std::max(60, static_cast<int32>(Reach / Parameters.Float(Parameter::JumpSpeedX)));
			return OrderJump(LeapSpeedInFrames(Pull, Body.Motion.Position, Point, static_cast<uint32>(Frames)));
		}
		default:
			break;
		}
		Request(static_cast<uint16>(Chosen));
		return true;
	}

	void FHaunt::ClassAction(uint16 Number)
	{
		constexpr uint32 Level = 1;
		bool bDone = false;
		switch (Number)
		{
		case HauntAction::QuickMove:
			bDone = QuickMove(Parameters.Float(Parameter::QuickMoveSpeed), Level, 10013, 10012, 10014, -1, Point,
				Parameters.Int(Parameter::ImageEvery), Parameters.Int(Parameter::ImageFrames),
				Parameters.Int(Parameter::ImageFade), false);
			break;
		case HauntAction::Scratch:
			AttackId = ScratchAttack;
			bDone = AttackSequence(1.0f, 0.0f, 0.5f, Level, 0x30, 0x31, 0x32,
				static_cast<int32>(Parameters.Float(Parameter::ScratchStart)), -1, false);
			break;
		case HauntAction::Thrust:
			bCutting = true;
			AttackId = ThrustAttack;
			bDone = AttackSequence(1.0f, Parameters.Float(Parameter::ThrustSpeed), Parameters.Float(Parameter::ThrustDecel),
				Level, 0x34, 0x36, 0x37, static_cast<int32>(Parameters.Float(Parameter::ThrustStart)), -1, false);
			break;
		case HauntAction::Rocket:
			bDone = Rocket(Level, Point);
			break;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	bool FHaunt::Rocket(uint32 Level, std::array<float, 2> Goal)
	{
		constexpr int32 Flash = 0x8E;
		constexpr float RocketGravity = 0.07f;
		constexpr uint32 Flying = Object::OwnMotion | Object::NoPush | Object::PassesMovingFloors;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x3A);
				if (!LiesAhead(Goal[0]))
				{
					FacingX = -FacingX;
				}
			}
			ObjectFlags[0] |= Object::TwentyFour;
			if (static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::RocketStart))) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x3B);
				// At its target's centre when that stands ahead and above it, between its far and limit heights and
				// between its short and long ranges across; else its point.
				std::array<float, 2> Aim = Goal;
				Engaged = ThinkTarget();
				if (Engaged != nullptr && Engaged->CanBeTargeted())
				{
					const auto& Own = Body.Motion.Position;
					const auto& Theirs = Engaged->Body.Motion.Position;
					const std::array<float, 2> There{NearerX(Own[0], Theirs[0]), Theirs[1]};
					const float Across = StagePlaces::Distance(Own, There, StagePlaces::EMeasure::Across);
					const float Down = StagePlaces::Distance(Own, There, StagePlaces::EMeasure::Down);
					const auto Bounds = Ranges();
					if (LiesAhead(Theirs[0]) && Theirs[1] < Own[1]
						&& Between(Down, Parameters.Float(Parameter::FarHeight), Parameters.Float(Parameter::LimitHeight))
						&& Between(Across, Bounds[1], Bounds[3]))
					{
						const std::array<float, 2> Centre = Engaged->DamageCentre();
						Aim = {NearerX(Own[0], Centre[0]), Centre[1]};
					}
				}
				Point = Aim;
				const float Across = Aim[0] - Body.Motion.Position[0], Up = Aim[1] - Body.Motion.Position[1];
				const float Length = std::sqrt(Across * Across + Up * Up);
				std::array<float, 2> Speed{0.0f, 0.0f};
				if (1.1920929e-07f <= Length)
				{
					const float Scale = Parameters.Float(Parameter::RocketSpeed) / Length;
					Speed = {Across * Scale, Up * Scale};
				}
				SetVelocity(Speed);
				const float Turn = Simulation::VectorAngle(Speed, FacingX, DrawTurn);
				if (FStageEffect* Burst = RaiseCommonEffect(Flash))
				{
					Burst->Place = DamageCentre();
					Burst->Direction = {FacingX, 0.0f};
					Burst->Turn = Turn;
				}
			}
			ObjectFlags[0] |= Flying;
			AttackId = RocketAttack;
			Gravity = RocketGravity;
			DrawTurn = Simulation::VectorAngle(Velocity(), FacingX, DrawTurn);
			// Rising or in the air it flies on to its point; standing on the floor it lands at once.
			if (Body.Ground.VerticalVelocity < 0.0f || !Grounded())
			{
				if (WithinReach(Point))
				{
					Sequence.SetStep(Level, 2);
				}
			}
			else
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x3C);
				DrawTurn = 0.0f;
			}
			VelocityX = Ease(VelocityX, 0.5f, 10.0f);
			ObjectFlags[0] |= Flying;
			if (Grounded())
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x3D);
				DrawTurn = 0.0f;
			}
			if (AnimationEnded())
			{
				SetVelocity({0.0f, 0.0f});
				return true;
			}
			return false;
		default:
			return false;
		}
	}
}
