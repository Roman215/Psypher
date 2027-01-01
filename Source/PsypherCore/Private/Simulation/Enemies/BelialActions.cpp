#include "Simulation/Enemies/Belial.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/BelialParameters.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Simulation/Objects/StagePlaces.h"
#include "Text/GameTables.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = BelialParameter;

	namespace
	{
		constexpr float Precision = 1.1920929e-07f;
		/** Its mouth's box (where its vacuum draws to and what it holds is held), and the box its shots leave from. */
		constexpr uint32 MouthBox = 0x10, ShotBox = 3;
		/** The common effects' sand its vacuum draws in, either way from its mouth, and how far off it stands. */
		constexpr int32 VacuumSand = 0x226;
		constexpr float VacuumSandApart = 750.0f;
		/** How near its mouth its vacuum takes what it draws in. */
		constexpr float VacuumReach = 64.0f;
		/** Its flag (the first word's) as it moves under the sand. */
		constexpr uint32 UnderSand = 1u << 20;
	}

	void FBelial::ClassAction(uint16 Number)
	{
		using namespace BelialAction;
		const auto Strike = [this](int32 Attack, std::size_t Speed, std::size_t Slowing, int32 WindUp, int32 Active,
			int32 Recovery)
		{
			AttackId = Attack;
			if (AttackSequence(1.0f, Parameters.Float(Speed), Parameters.Float(Slowing), 1, WindUp, Active, Recovery, -1,
					-1, false))
			{
				EndAction(0);
			}
		};
		switch (Number)
		{
		case SideBite:
			Strike(0x2B, Parameter::SideBiteSpeed, Parameter::SideBiteSlowing, 0x1E, 0x1F, 0x20);
			return;
		case DownBite:
			Strike(0x2C, Parameter::DownBiteSpeed, Parameter::DownBiteSlowing, 0x22, 0x23, 0x24);
			return;
		case UpperTail:
			Strike(0x2E, Parameter::UpperTailSpeed, Parameter::UpperTailSlowing, 0x26, 0x27, 0x28);
			return;
		case DownTail:
			Strike(0x2F, Parameter::DownTailSpeed, Parameter::DownTailSlowing, 0x2A, 0x2B, 0x2C);
			return;
		case Bites:
			// A bite down, then into one across.
			if (Sequence.Steps()[1] == 0)
			{
				AttackId = 0x2D;
				if (AttackSequence(1.0f, Parameters.Float(Parameter::DownBiteSpeed),
						Parameters.Float(Parameter::DownBiteSlowing), 2, 0x22, 0x23, -1, -1, -1, false))
				{
					Sequence.NextStep(1);
				}
			}
			else if (Sequence.Steps()[1] == 1)
			{
				AttackId = 0x2B;
				if (AttackSequence(1.0f, Parameters.Float(Parameter::SideBiteSpeed),
						Parameters.Float(Parameter::SideBiteSlowing), 2, -1, 0x1F, 0x20, -1, -1, false))
				{
					EndAction(0);
				}
			}
			return;
		case Dive:
			if (Sequence.Steps()[1] == 0)
			{
				if (Sink(2))
				{
					Sequence.NextStep(1);
				}
			}
			else if (Sequence.Steps()[1] == 1)
			{
				// Its swim is long once the dive as a whole (its sinking with it) has run past its limit.
				Swim(2, static_cast<uint32>(Parameters.Float(Parameter::SwimLimit)) < Sequence.Ages()[0]);
			}
			return;
		case Vacuum:
			if (VacuumSteps(1))
			{
				EndAction(0);
			}
			return;
		case DustBall:
			DustBallAction();
			return;
		case Tackle:
			if (TackleSteps(1))
			{
				EndAction(0);
			}
			return;
		case Smash:
			AttackId = 0x33;
			SmashSteps(1);
			return;
		case BelialAction::Burrow:
			BurrowAction();
			return;
		case Spew:
			if (SpewSteps(1, static_cast<int32>(Parameters.Float(Parameter::SpewCount))))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	void FBelial::ThrowDust(int32 Count, int32 FirstDelay, int32 Every)
	{
		// Each grain from a place about it (behind it a little to ahead of it, and up), away from it.
		int32 Delay = FirstDelay;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const std::array<float, 2>& Own = Body.Motion.Position;
			const float Across = Combat::RandomBetween(Random, FacingX * -30.0f, FacingX * 50.0f);
			const float Up = Combat::RandomBetween(Random, 50.0f, 150.0f);
			const std::array<float, 2> Place{Across + Own[0], Own[1] - Up};
			LaunchShot(BelialShot::Dust, Place, {Place[0] - Own[0], Place[1] - Own[1]}, Delay);
			Delay += Every;
		}
	}

	bool FBelial::Sink(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(20013);
			}
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				// Down into the sand, its sand thrown up where it went; dust thrown up while the stage holds little.
				SetAnimation(20014);
				const int32 Sand = MapAnimation(20015);
				if (0 < Sand)
				{
					if (FStageEffect* Effect = RaiseOwnEffect(Sand))
					{
						Effect->Place = Body.Motion.Position;
					}
				}
				const int32 Room = static_cast<int32>(Parameters.Float(Parameter::DustStageMost)) - DustOut - DustEaten;
				if (0 < Room)
				{
					const int32 Count = std::min(Room, static_cast<int32>(Parameters.Float(Parameter::DiveDust)));
					ThrowDust(Count, 50, static_cast<int32>(Parameters.Float(Parameter::DiveDustEvery)));
				}
			}
			AttackId = 0x30;
			ObjectFlags[1] |= Object1::Weightless | Object1::RefusesStagger | Object1::RefusesDown | Object1::Unstoppable;
			ObjectFlags[0] |= UnderSand;
			if (CommandWindowOpen())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			return 60u < Sequence.Ages()[Level];
		default:
			return false;
		}
	}

	void FBelial::Swim(uint32 Level, bool bLong)
	{
		ObjectFlags[0] |= Object::NoPush | Object::OwnMotion | UnderSand;
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// It swims; past its limit it bursts out, into a strike up at its target just ahead.
			if (!SwimAlong(Level + 1) && !bLong)
			{
				return;
			}
			if (!bLong)
			{
				Sequence.SetStep(Level, 1);
				return;
			}
			if (Engaged != nullptr && Engaged->CanBeTargeted() && LiesAhead(Engaged->Body.Motion.Position[0])
				&& DistanceAcrossTo(Engaged->Body.Motion.Position[0]) < Parameters.Float(Parameter::RangeShort))
			{
				Sequence.SetStep(Level, 3);
			}
			else
			{
				Sequence.SetStep(Level, 2);
			}
			return;
		case 1:
			if (SwimAttack(Level + 1, static_cast<uint32>(Parameters.Float(Parameter::SwimAttackLimit))
					< Sequence.Ages()[Level]))
			{
				Sequence.SetStep(Level, 0);
			}
			return;
		case 2:
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
			}
			if (BounceOut(Level + 1, Sequence.Steps()[Level] == 3))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	bool FBelial::SwimAlong(uint32 Level)
	{
		Drag = 0.0f;
		ObjectFlags[0] |= Object::NoPush | Object::OwnMotion | UnderSand;
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
		const float Gain = Parameters.Float(Parameter::SwimGain), Speed = Parameters.Float(Parameter::SwimSpeed);
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(20016);
				VelocityX = FacingX;
			}
			VelocityX = FRefinedEnemy::Gain(VelocityX, Gain, Speed);
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(20017);
			}
			VelocityX = FRefinedEnemy::Gain(VelocityX, Gain, Speed);
			// With a target it swims its least, then rises to strike.
			return static_cast<uint32>(Parameters.Float(Parameter::SwimLeast)) < Sequence.Ages()[Level]
				&& Engaged != nullptr;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(20018);
				FacingX = -FacingX;
			}
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::SwimSlowing));
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
				VelocityX = FacingX;
			}
			return false;
		default:
			return false;
		}
	}

	void FBelial::SwapSandEffect(int32 Request)
	{
		// The last pose's sand ends; the new pose's, when the round has one, attached to it.
		if (SandEffect != nullptr)
		{
			SandEffect->PlayFrames = 1;
		}
		const int32 Sand = MapAnimation(Request);
		if (Sand <= 0)
		{
			return;
		}
		SandEffect.LetGo();
		if (FStageEffect* Effect = RaiseOwnEffect(Sand))
		{
			SandEffect.Hold(*Effect);
			Effect->Attach(*this, true, Action());
		}
	}

	bool FBelial::SwimAttack(uint32 Level, bool bLong)
	{
		Drag = 0.0f;
		ObjectFlags[0] |= Object::NoPush | Object::OwnMotion;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(20020);
				SwapSandEffect(20024);
				Body.Motion.ContactFlags &= ~Contact::Struck;
			}
			VelocityX = FRefinedEnemy::Gain(VelocityX, Parameters.Float(Parameter::SwimGain),
				Parameters.Float(Parameter::SwimSpeed));
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(20021);
				SwapSandEffect(20025);
			}
			VelocityX = FRefinedEnemy::Gain(VelocityX, Parameters.Float(Parameter::SwimAttackGain),
				Parameters.Float(Parameter::SwimAttackSpeed));
			AttackId = 0x31;
			if (Sequence.Ages()[Level] <= static_cast<uint32>(Parameters.Float(Parameter::SwimAttackLeast)))
			{
				return false;
			}
			if (Engaged == nullptr)
			{
				Sequence.SetStep(Level, 3);
				return false;
			}
			// Past its target and well away from it, it turns back; else, its time up (or having struck), it ends.
			const float Across = DistanceAcrossTo(Engaged->Body.Motion.Position[0]);
			const bool bAway = NotFacing(Engaged);
			if (!bAway || (Body.Motion.ContactFlags & Contact::Struck) != 0
				|| Across <= Parameters.Float(Parameter::RangeMiddle))
			{
				if (bLong)
				{
					Sequence.SetStep(Level, 3);
				}
				return false;
			}
			Sequence.SetStep(Level, 2);
			return false;
		}
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(20022);
				FacingX = -FacingX;
				SwapSandEffect(20026);
			}
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::SwimAttackSlowing));
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
				VelocityX = FacingX;
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(20023);
				SwapSandEffect(20027);
			}
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::SwimAttackSlowing));
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FBelial::BounceOut(uint32 Level, bool bAttack)
	{
		ObjectFlags[0] |= Object::NoPush | UnderSand;
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
		const uint16 Step = Sequence.Steps()[Level];
		switch (Step)
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(20028);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, bAttack ? 2 : 1);
			}
			return false;
		case 1:
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				// Out of the sand, its sand thrown up, dust thrown out about it; its next dive's wait begun.
				SetAnimation(Step == 2 ? 20030 : 20029);
				const int32 Sand = MapAnimation(20033);
				if (0 < Sand)
				{
					if (FStageEffect* Effect = RaiseOwnEffect(Sand))
					{
						Effect->Place = Body.Motion.Position;
					}
				}
				ThrowDust(static_cast<int32>(Parameters.Float(Parameter::BounceOutDust)), 30, 0);
				DiveWait = static_cast<int32>(Parameters.Float(Parameter::DiveInterval));
			}
			AttackId = 0x32;
			if (!AnimationEnded())
			{
				return false;
			}
			if (Step != 2)
			{
				return true;
			}
			Sequence.SetStep(Level, 3);
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(20031);
			}
			AttackId = 0x2C;
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(20032);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FBelial::VacuumSteps(uint32 Level)
	{
		ObjectFlags[0] |= Object::NoPush | Object::PassesShots;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x2E);
			}
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
		{
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x2F);
			}
			const int32 Frames = static_cast<int32>(Parameters.Float(Parameter::VacuumFrames));
			if (const std::optional<std::array<float, 2>> Mouth = BoxCorner(MouthBox, 0))
			{
				// Everything on the stage drawn toward its mouth (what comes near enough eaten), and the sand drawn in
				// from either way.
				if (Objects != nullptr)
				{
					FForceZone Zone;
					Zone.Point = *Mouth;
					Zone.Power = Parameters.Float(Parameter::VacuumPower);
					Zone.bHostileOnly = false;
					Zone.Owner = this;
					Zone.Reach = VacuumReach;
					Objects->AddForceZone(Zone);
				}
				for (std::size_t Side = 0; Side < VacuumEffects.size(); ++Side)
				{
					if (VacuumEffects[Side] != nullptr)
					{
						continue;
					}
					const float Way = Side == 0 ? FacingX : -FacingX;
					if (FStageEffect* Sand = RaiseCommonEffect(VacuumSand))
					{
						VacuumEffects[Side].Hold(*Sand);
						Sand->Place = {Way * VacuumSandApart + (*Mouth)[0], (*Mouth)[1]};
						Sand->Direction = {Way, 0.0f};
						Sand->PlayFrames = Frames;
					}
				}
			}
			AttackId = 0x35;
			if (static_cast<uint32>(Frames) < Sequence.Ages()[Level])
			{
				for (FStageEffect* Sand : VacuumEffects)
				{
					if (Sand != nullptr)
					{
						Sand->PlayFrames = 1;
					}
				}
				Sequence.NextStep(Level);
			}
			return false;
		}
		case 2:
		{
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x30);
			}
			if (!AnimationEnded())
			{
				return false;
			}
			// Its target ahead: dust spewed, or a dust ball (each by a draw, hurt enough); else it ends.
			if (Engaged == nullptr || !Engaged->CanBeTargeted() || !LiesAhead(Engaged->Body.Motion.Position[0]))
			{
				return true;
			}
			const float Share = HitPointShare();
			if (Part != 2 && Share <= Parameters.Float(Parameter::SpewShare) && Random.Next() % 100u < 50u)
			{
				Request(BelialAction::Spew);
				return false;
			}
			if (Share <= Parameters.Float(Parameter::BallShare) && Random.Next() % 100u < 50u)
			{
				Request(BelialAction::DustBall);
				return false;
			}
			return true;
		}
		default:
			return false;
		}
	}

	void FBelial::DustBallAction()
	{
		// Its dust ball thrown from its mouth, ahead and down, as its mouth is posed.
		if (Sequence.OnEntry(0, true))
		{
			ChangeAnimation(0x33);
		}
		if (AnimationEnded())
		{
			EndAction(0);
		}
		if (ShotPointPosed())
		{
			if (const std::optional<std::array<float, 2>> Mouth = BoxCorner(ShotBox, 0))
			{
				LaunchShot(BelialShot::DustBall, *Mouth, {FacingX, 1.0f});
			}
		}
	}

	bool FBelial::TackleSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x13);
			}
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x10);
				VelocityX = FacingX;
			}
			// Along the ground at its pace, its least frames, then on while it faces its target, its most at most.
			Drag = 0.0f;
			AnimationRate = Parameters.Float(Parameter::TacklePace);
			AttackId = 0x2A;
			VelocityX = FRefinedEnemy::Gain(VelocityX, Parameters.Float(Parameter::TackleGain),
				Parameters.Float(Parameter::TackleSpeed));
			const uint32 Age = Sequence.Ages()[Level];
			bool bOn = true;
			if (static_cast<uint32>(Parameters.Float(Parameter::TackleLeast)) < Age)
			{
				bOn = !NotFacing(Engaged);
			}
			if (bOn && Age <= static_cast<uint32>(Parameters.Float(Parameter::TackleMost)))
			{
				return false;
			}
			Sequence.NextStep(Level);
			return false;
		}
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x12);
			}
			Drag = 0.0f;
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::TackleSlowing));
			if (!AnimationEnded())
			{
				return false;
			}
			VelocityX = 0.0f;
			Body.Ground.VerticalVelocity = 0.0f;
			return true;
		default:
			return false;
		}
	}

	void FBelial::SmashSteps(uint32 Level)
	{
		if (ShotPointPosed())
		{
			// From either end of its body its shock along the ground, and a row of waves away from it.
			const float Apart = Parameters.Float(Parameter::SmashWaveApart), Step = Parameters.Float(Parameter::SmashWaveStep);
			const int32 Count = static_cast<int32>(Parameters.Float(Parameter::SmashWaves));
			const int32 Every = static_cast<int32>(Parameters.Float(Parameter::SmashWaveEvery));
			for (uint32 End = 0; End < 2; ++End)
			{
				if (const std::optional<std::array<float, 2>> From = BoxCorner(ShotBox, 0, End))
				{
					constexpr float ShockStep = 60.0f;
					LaunchGroundShot(BelialShot::Shock, *From, {FacingX, 0.0f}, 0, 1.0f, (*From)[1], ShockStep);
					LaunchGroundRow(BelialShot::Wave, *From, End == 0 ? -Apart : Apart, Step, 1.0f, 0.0f, Count, 0, Every,
						1);
				}
			}
			if (BlocksFall())
			{
				// Blocks fall from above either way, each a draw of frames later (the odd ones later still).
				const int32 Blocks = static_cast<int32>(Parameters.Float(Parameter::BlockCount));
				for (float Way : {1.0f, -1.0f})
				{
					for (int32 Index = 0; Index < Blocks; ++Index)
					{
						const int32 Spacing = static_cast<int32>(Parameters.Float(Parameter::BlockApart));
						const float X = Way < 0.0f
							? Body.Motion.Position[0] - static_cast<float>(Spacing * Index)
							: static_cast<float>(Spacing * Index) + Body.Motion.Position[0];
						const float Y = Parameters.Float(Parameter::BlockFrom) + Body.Motion.Position[1];
						const int32 Wait = Combat::RandomInt(Random, static_cast<int32>(Parameters.Float(Parameter::BlockLeast)),
							static_cast<int32>(Parameters.Float(Parameter::BlockMost)));
						LaunchShot(BelialShot::Block, {X, Y}, {1.0f, 0.0f}, (Index & 1) != 0 ? Wait + 30 : Wait);
					}
				}
			}
		}
		ObjectFlags[1] |= Object1::Weightless;
		if (AttackSequence(1.0f, 0.0f, 0.5f, Level, 0x6F, 0x70, 0x71, -1, -1, false))
		{
			EndAction(0);
		}
	}

	void FBelial::BurrowAction()
	{
		if (Sequence.Steps()[1] == 0)
		{
			if (SinkAway(2))
			{
				Sequence.SetStep(1, 1);
			}
			return;
		}
		if (Sequence.Steps()[1] != 1)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			// Up beside its target: a draw of a side and a distance between its short and middle ranges, beyond its
			// width, on the floor there, facing it.
			float X = Body.Motion.Position[0];
			float Y = Body.Motion.Position[1];
			if (Engaged != nullptr && Engaged->CanBeTargeted())
			{
				const uint32 Side = Random.Next();
				const float Distance = Combat::RandomBetween(Random, Parameters.Float(Parameter::RangeShort),
					Parameters.Float(Parameter::RangeMiddle));
				const float Way = Side % 100u < 50u ? -1.0f : 1.0f;
				Y = Engaged->Body.Motion.Position[1];
				X = StagePlaces::WrapX(StageLayout(), (ScaledWidth() + Distance) * Way + Engaged->Body.Motion.Position[0]);
			}
			Y = FloorHeightAt({X, Y});
			Body.Motion.Position = {X, Y};
			if (NotFacing(Engaged))
			{
				FacingX = -FacingX;
			}
		}
		if (RiseNear(2))
		{
			EndAction(0);
		}
	}

	bool FBelial::SinkAway(uint32 Level)
	{
		ObjectFlags[0] |= Object::Sixteen;
		const FMoveSpeeds Walk = WalkSpeeds();
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(10008);
				VelocityX = -FacingX;
			}
			Drag = 0.0f;
			VelocityX = FRefinedEnemy::Gain(VelocityX, Walk.Acceleration, Walk.Speed);
			AnimationRate = 1.5f;
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(10009);
			}
			Drag = 0.0f;
			VelocityX = FRefinedEnemy::Gain(VelocityX, Walk.Acceleration, Walk.Speed);
			AnimationRate = 1.5f;
			if (FadeSprite(-4))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
			}
			ObjectFlags[0] |= Object::NoPush;
			ObjectFlags[2] |= Object2::Hidden;
			return 120u < Sequence.Ages()[Level];
		default:
			return false;
		}
	}

	bool FBelial::RiseNear(uint32 Level)
	{
		ObjectFlags[0] |= Object::Sixteen;
		const FMoveSpeeds Walk = WalkSpeeds();
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(10004);
				VelocityX = Walk.Speed * FacingX;
			}
			Drag = 0.0f;
			VelocityX = FRefinedEnemy::Gain(VelocityX, Walk.Acceleration, Walk.Speed);
			AnimationRate = 1.5f;
			if (BodySprite.Colours[0].A < 0x40)
			{
				ObjectFlags[0] |= Object::NoPush;
			}
			if (FadeSprite(4))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(10005);
			}
			VelocityX = Ease(VelocityX, Walk.Deceleration);
			if (!AnimationEnded())
			{
				return false;
			}
			VelocityX = 0.0f;
			Body.Ground.VerticalVelocity = 0.0f;
			return true;
		default:
			return false;
		}
	}

	bool FBelial::SpewSteps(uint32 Level, int32 Most)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			Sequence.SetStep(Level, 2);
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(BodySprite.Animation == 0x7A ? 0x7B : 0x81);
			}
			return AnimationEnded();
		default:
			// Spews in a row while its belly holds dust and its target stays low or high ahead of it.
			if (!SpewOnce(Level + 1))
			{
				return false;
			}
			if (static_cast<int32>(Sequence.Steps()[Level]) <= Most && 0 < DustEaten
				&& (TargetInZone(Engaged, 1) || TargetInZone(Engaged, 2)))
			{
				Sequence.NextStep(Level);
			}
			else
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		}
	}

	bool FBelial::SpewOnce(uint32 Level)
	{
		const int32 Pose = BodySprite.Animation;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				// Its spew's start: low or high, by a draw, out of the spew it ends in.
				const uint32 Roll = Random.Next() % 100u;
				int32 Start = Roll < 50u ? 0x79 : 0x7F;
				if (Pose == 0x80)
				{
					Start = 50u <= Roll ? 0x83 : 0x82;
				}
				else if (Pose == 0x7A)
				{
					Start = 50u <= Roll ? 0x7D : 0x7C;
				}
				SetAnimation(Start);
			}
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
		{
			if (Sequence.OnEntry(Level, true))
			{
				// Spewed high from a high start (0x79, 0x7C, 0x82), low else.
				const uint32 From = static_cast<uint32>(Pose - 0x79);
				SetAnimation(From < 10u && ((0x209u >> From) & 1u) != 0 ? 0x7A : 0x80);
			}
			if (AnimationEnded())
			{
				return true;
			}
			if (!ShotPointPosed())
			{
				return false;
			}
			const std::optional<std::array<float, 2>> Mouth = BoxCorner(ShotBox, 0);
			if (!Mouth)
			{
				return false;
			}
			// Its way at its spew's angle (high or low), the way it faces.
			const float Degrees = Parameters.Float(BodySprite.Animation == 0x7A ? Parameter::SpewAngleAloft
				: Parameter::SpewAngleLow);
			const std::array<float, 2> Unit = Simulation::TableWay(GameQuarterSine(), Degrees * 0.017453292f);
			const std::array<float, 2> Way{Unit[0] * FacingX, Unit[1]};
			// Its sonic waves along its way, each further and later; one that would pass the floor going down meets it
			// as a wave along the ground instead, and the rest go no further.
			const int32 Sonics = static_cast<int32>(Parameters.Float(Parameter::SonicCount));
			const int32 SonicEvery = static_cast<int32>(Parameters.Float(Parameter::SonicEvery));
			const float SonicApart = Parameters.Float(Parameter::SonicApart);
			int32 Delay = 0;
			for (int32 Index = 0; Index < Sonics; ++Index)
			{
				const float Length = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
				std::array<float, 2> Offset{};
				if (Precision <= Length)
				{
					const float Rate = (static_cast<float>(Index) * SonicApart) / Length;
					Offset = {Way[0] * Rate, Way[1] * Rate};
				}
				const std::array<float, 2> Place{Offset[0] + (*Mouth)[0], Offset[1] + (*Mouth)[1]};
				if (0.0f < Way[1] && Body.Ground.Contact.Position[1] <= Place[1])
				{
					LaunchGroundShot(BelialShot::Wave, Place, Way, Index * SonicEvery, 1.0f, 100000.0f, 320.0f);
					break;
				}
				LaunchShot(BelialShot::Sonic, Place, Way, Delay);
				Delay += SonicEvery;
			}
			// Its dust spread about its way, each grain a draw within its share of the spread.
			const int32 Grains = static_cast<int32>(Parameters.Float(Parameter::SpewDust));
			if (Grains < 1)
			{
				return false;
			}
			const float Spread = Parameters.Float(Parameter::SpewSpread);
			const float Share = Spread / static_cast<float>(Grains);
			std::array<float, 2> Grain = Way;
			Simulation::TurnPoint(GameQuarterSine(), Spread * -0.5f * 0.017453292f, Grain[0], Grain[1]);
			for (int32 Index = 0; Index < Grains; ++Index)
			{
				const float Turn = Combat::RandomBetween(Random, Share * -0.5f, Share * 0.5f);
				Simulation::TurnPoint(GameQuarterSine(), (Turn + Share) * 0.017453292f, Grain[0], Grain[1]);
				if (0 < DustEaten)
				{
					--DustEaten;
					if (FRefinedShot* Dust = LaunchShot(BelialShot::Dust, *Mouth, Grain))
					{
						Dust->SetStartSpeed(Parameters.Float(Parameter::SpewDustSpeed));
					}
				}
			}
			return false;
		}
		default:
			return false;
		}
	}
}
