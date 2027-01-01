#include "Simulation/Enemies/Brigand.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/BrigandParameters.h"
#include "Simulation/Enemies/ValkyrieCarrier.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/ObjectGroups.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StagePlaces.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = BrigandParameter;

	namespace
	{
		/** Its attacks: blow, smash, cup, catch (drunk, its own); tackle; stamps (drunk, its own); leap's fall and
		 * landing; the drunk dash, its tackle and press's fall and landing; the drink and the roar beside a held
		 * body. */
		constexpr int32 BlowAttack = 0x69, SmashAttack = 0x6A, CupAttack = 0x6B, CatchAttack = 0x70,
			DrunkCatchAttack = 0x7B;
		constexpr int32 TackleAttack = 0x6C;
		constexpr int32 StampAttack = 0x6D, DrunkStampAttack = 0x7E;
		constexpr int32 LeapFallAttack = 0x6E, LeapLandAttack = 0x6F;
		constexpr int32 DashAttack = 0x7C, DashTackleAttack = 0x7D, PressFallAttack = 0x80, PressLandAttack = 0x81;
		constexpr int32 HeldDrinkAttack = 0x71, RoarAttack = 0x72;
		/** The leap's own gravity. */
		constexpr float LeapGravity = 0.7f;
		/** Its waves' and fire's point: the corner of its kind-3 box. */
		constexpr uint32 ShotBox = 3;
		/** A wave's farthest step from the height it is loosed at. */
		constexpr float WaveStep = 320.0f;
		/** Running at this share of its top speed it kicks up dust, every fourth frame of its action (its dash, every
		 * eighth of its step). */
		constexpr float DustShare = 0.8f;
		constexpr int32 RunDust = 0x86;
		/** Its call as it waits for its pot. */
		constexpr int32 CallSound = 0x7ACE7;
		/** Turned after its target ahead, its fire breath gives up after this many frames. */
		constexpr uint32 FireTurnFrames = 120;
		/** Its target not ahead as its breath starts, it breathes these frames before giving up. */
		constexpr uint32 FireBehindFrames = 0x3D;
		/** Its drink's sips, at most, and the frames into its drink's poses it waits. */
		constexpr int32 MostSips = 50;
		constexpr float DrinkPoseFrames = 40.0f;
		/** Beside a held body: its drink's frames and the frames it holds the body up before throwing it. */
		constexpr uint32 HeldDrinkFrames = 0xB5, HoldUpFrames = 0x3C;
		/** The box marking a held body's place in its hands. */
		constexpr uint32 HeldBox = 0x10;
	}

	void FBrigand::ClassAction(uint16 Number)
	{
		using namespace BrigandAction;
		constexpr uint32 Level = 1;
		bool bDone = false;
		switch (Number)
		{
		case Blow:
			AttackId = BlowAttack;
			bDone = AttackSequence(Parameters.Float(Parameter::BlowRate), 0.0f, 0.5f, Level, 8, 10, 0xB,
				Parameters.Int(Parameter::BlowWindUp), -1, false);
			break;
		case Smash:
			SmashAction();
			return;
		case CupSwing:
			AttackId = CupAttack;
			bDone = AttackSequence(Parameters.Float(Parameter::CupRate), 0.0f, 0.5f, Level, 0x11, 0x12, 0x13, -1, -1,
				false);
			break;
		case ThrowHammer:
			HammerAction();
			return;
		case Tackle:
			bDone = Drunk() ? DrunkDash(Level) : TackleSteps(Level);
			break;
		case Stamp:
			StampAction();
			return;
		case BrigandAction::JumpAttack:
			JumpAction();
			return;
		case FireBreath:
			Sequence.OnEntry(0, true);
			bDone = FireSteps(Level);
			break;
		case ThrowLiqueur:
			ThrowLiqueurAction();
			return;
		case Drink:
			DrinkAction();
			return;
		case Catch:
			CatchAction();
			return;
		case SoberUp:
			SoberUpAction();
			return;
		case AwaitPot:
			AwaitPotAction();
			return;
		case AwaitShield:
			AwaitShieldAction();
			return;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	std::optional<std::array<float, 2>> FBrigand::ShotPoint() const
	{
		return ShotPointPosed() ? BoxCorner(ShotBox, 0) : std::nullopt;
	}

	void FBrigand::RaiseRunDust()
	{
		if (FStageEffect* Dust = RaiseOwnEffect(RunDust))
		{
			Dust->Place = Body.Motion.Position;
		}
	}

	void FBrigand::LaunchWaveRows(int32 Kind, std::array<float, 2> From, std::size_t Spacing, std::size_t Step,
		std::size_t Count, std::size_t Delay)
	{
		// A row of waves either way along the ground, each further and later.
		const float Apart = Parameters.Float(Spacing), Rise = Parameters.Float(Step);
		const int32 Waves = Parameters.Int(Count), Later = Parameters.Int(Delay);
		LaunchGroundRow(Kind, From, Apart, Rise, 1.0f, 0.0f, Waves, 0, Later, 1);
		LaunchGroundRow(Kind, From, -Apart, Rise, 1.0f, 0.0f, Waves, 0, Later, 1);
	}

	void FBrigand::SmashAction()
	{
		constexpr uint32 Level = 1;
		AttackId = SmashAttack;
		if (SecondSequence(Parameters.Float(Parameter::SmashRate), 1.0f, 0.0f, 0.5f, Level, 0xD, 0xE, 0xF,
				Parameters.Int(Parameter::SmashWindUp), Parameters.Int(Parameter::SmashHold)))
		{
			EndAction(0);
		}
		if (const std::optional<std::array<float, 2>> Hammer = ShotPoint())
		{
			// A row of waves ahead along the ground.
			LaunchGroundRow(BrigandShot::SmashWave, *Hammer, Parameters.Float(Parameter::SmashWaveSpacing) * FacingX,
				Parameters.Float(Parameter::SmashWaveStep), 1.0f, 0.0f, Parameters.Int(Parameter::SmashWaves), 0,
				Parameters.Int(Parameter::SmashWaveDelay), 1);
		}
	}

	void FBrigand::HammerAction()
	{
		constexpr uint32 Level = 1;
		if (Sequence.OnEntry(0, true))
		{
			HammerWait = Parameters.Int(Parameter::HammerWait);
		}
		if (AttackSequence(1.0f, 0.0f, 0.5f, Level, 0x20, 0x24, 0x25, Parameters.Int(Parameter::HammerWindUp),
				Parameters.Int(Parameter::HammerHold), false))
		{
			EndAction(0);
		}
		if (const std::optional<std::array<float, 2>> Hand = ShotPoint())
		{
			// Thrown ahead and up by a draw.
			LaunchShot(BrigandShot::Hammer, *Hand, {FacingX, Combat::RandomBetween(Random, -0.5f, -1.5f)});
		}
	}

	bool FBrigand::TackleSteps(uint32 Level)
	{
		const float Speed = Parameters.Float(Parameter::TackleSpeed);
		if (DustShare * Speed <= std::fabs(VelocityX) && (Sequence.Ages()[0] & 3u) == 0)
		{
			RaiseRunDust();
		}
		return Charge(Speed, 0.0f, 0.0f, Parameters.Float(Parameter::TackleSlowing),
			Parameters.Float(Parameter::TackleRate), Level, 0x14, 0x15, 0x16, Point, -1, TackleAttack, -1, false,
			false);
	}

	bool FBrigand::DrunkDash(uint32 Level)
	{
		const float Push = Parameters.Float(Parameter::DashGain), Top = Parameters.Float(Parameter::DashSpeed);
		const auto Beyond = [this](float X)
		{
			// The view's reach further on its way, the way round a looping stage.
			const FStageCameraLayout* Layout = StageLayout();
			const float Reach = Layout != nullptr ? Layout->StageReach : 0.0f;
			return StagePlaces::WrapX(Layout, Reach * FacingX + X);
		};
		const auto Run = [this, Push, Top]
		{
			Drag = 0.0f;
			AttackId = DashAttack;
			ObjectFlags[0] |= Object::NoPush;
			VelocityX = Gain(VelocityX, Push, Top);
		};
		const bool bEngaged = Engaged != nullptr && Engaged->CanBeTargeted();
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(Level + 1, 0x48))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			// Off toward its target and a view's reach past it.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x4A);
				VelocityX = Push * FacingX;
				Point = Body.Motion.Position;
				if (bEngaged)
				{
					Point[0] = Engaged->Body.Motion.Position[0];
				}
				Point[0] = Beyond(Point[0]);
			}
			Run();
			if (WithinReach(Point))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
		{
			// On a view's reach more, until its target comes ahead within its short to middle range (a tackle) or,
			// with none to aim at, it reaches its point. The original never ends a run that passes her; the fix ends
			// it once she has been behind it for its time limit.
			if (Sequence.OnEntry(Level, true))
			{
				Point = {Beyond(Body.Motion.Position[0]), Body.Motion.Position[1]};
				DashPastFrames = 0;
			}
			Run();
			if (!bEngaged)
			{
				if (WithinReach(Point))
				{
					Sequence.NextStep(Level);
					return false;
				}
			}
			else if (!LiesAhead(Engaged->Body.Motion.Position[0]))
			{
				if (Settings().Balance.DrunkDash == EDrunkDash::Limited
					&& Parameters.Int(Parameter::DashLimit) <= ++DashPastFrames)
				{
					Sequence.NextStep(Level);
					return false;
				}
			}
			else
			{
				DashPastFrames = 0;
				const float Distance = DistanceTo(*Engaged);
				const float Short = Parameters.Float(Parameter::RangeShort),
					Middle = Parameters.Float(Parameter::RangeMiddle);
				const bool bInRange = Middle <= Short ? Distance <= Short && Middle <= Distance
					: Short <= Distance && Distance <= Middle;
				if (bInRange)
				{
					Sequence.SetStep(Level, 4);
					return false;
				}
			}
			if (DustShare * Top <= std::fabs(VelocityX) && (Sequence.Ages()[Level] & 7u) == 0)
			{
				RaiseRunDust();
			}
			return false;
		}
		case 3:
			Drag = 0.0f;
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::DashSlowing));
			if (PlayToEnd(Level + 1, 0x4E))
			{
				SetVelocity({0.0f, 0.0f});
				return true;
			}
			return false;
		case 4:
			// Its tackle leapt, on its own motion, until it lands.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x4B);
				VelocityX = Parameters.Float(Parameter::DrunkTackleAcross) * FacingX;
				Body.Ground.VerticalVelocity = -Parameters.Float(Parameter::DrunkTackleUp);
			}
			ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
			AttackId = DashTackleAttack;
			if (3u <= Sequence.Ages()[Level] && Grounded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 5:
			// Down where it landed a while.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x4C);
			}
			ObjectFlags[0] |= Object::OwnMotion;
			if (Grounded()
				&& static_cast<uint32>(Parameters.Int(Parameter::DrunkTackleWait)) < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 6:
			return PlayToEnd(Level + 1, 0x4D);
		default:
			return false;
		}
	}

	void FBrigand::StampAction()
	{
		constexpr uint32 Level = 1;
		bool bDone;
		if (Drunk())
		{
			AttackId = DrunkStampAttack;
			bDone = AttackSequence(1.0f, 0.0f, 0.5f, Level, 0x50, 0x51, 0x52, Parameters.Int(Parameter::StampWindUp),
				Parameters.Int(Parameter::DrunkStampHold), false);
		}
		else
		{
			bDone = Stamps(Level);
		}
		if (bDone)
		{
			EndAction(0);
		}
		if (const std::optional<std::array<float, 2>> Foot = ShotPoint())
		{
			// A wave where it stamps, and rows of them either way.
			const int32 Kind = Drunk() ? BrigandShot::DrunkStampWave : BrigandShot::StampWave;
			LaunchGroundShot(Kind, *Foot, {FacingX, 0.0f}, 0, 1.0f, 100000.0f, WaveStep);
			LaunchWaveRows(Kind, *Foot, Parameter::StampWaveSpacing, Parameter::StampWaveStep, Parameter::StampWaves,
				Parameter::StampWaveDelay);
		}
	}

	bool FBrigand::Stamps(uint32 Level)
	{
		AttackId = StampAttack;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, 0x18, 0x19, -1, Parameters.Int(Parameter::StampWindUp), -1,
					false))
			{
				// Its target behind it, a second stamp back; else its recovery.
				Engaged = ThinkTarget();
				if (TargetInZone(Engaged, 1))
				{
					Sequence.SetStep(Level, 2);
				}
				else
				{
					Sequence.NextStep(Level);
				}
			}
			return false;
		case 1:
			return PlayToEnd(Level + 1, 0x1B);
		case 2:
			return AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, 0x1C, 0x1D, 0x1E, -1, -1, false);
		default:
			return false;
		}
	}

	void FBrigand::JumpAction()
	{
		constexpr uint32 Level = 1;
		bool bDone;
		if (Drunk())
		{
			bDone = JumpingPress(Level);
		}
		else
		{
			const std::array<float, 2> Speed = LeapSpeedTo(Parameters.Float(Parameter::LeapPace), LeapGravity,
				Body.Motion.Position, Point);
			bDone = LeapAttack(LeapGravity, Level, 0x26, 0x27, 0x28, 0x29, -1, Speed, LeapFallAttack, LeapLandAttack,
				-1);
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	bool FBrigand::JumpingPress(uint32 Level)
	{
		const uint16 Step = Sequence.Steps()[Level];
		if (Step == 2)
		{
			AttackId = PressLandAttack;
			if (PlayToEnd(Level + 1, 0x42))
			{
				return true;
			}
		}
		else if (Step < 2)
		{
			// Up and down onto its point; then, while drunk half the time, again onto its target within its middle
			// range.
			if (DropAttack(Parameters.Float(Parameter::PressSpeed), Level + 1, Step == 1 ? 0x41 : 0x3E, 0x3F, 0x40, -1,
					Point, PressFallAttack, PressLandAttack, static_cast<uint32>(Parameters.Int(Parameter::PressWait)),
					-1))
			{
				uint16 Next = 2;
				if (DrunkFrames != 0 && Random.Next() % 100u < 50u)
				{
					Engaged = ThinkTarget();
					if (Engaged != nullptr && Engaged->CanBeTargeted()
						&& DistanceAcrossTo(Engaged->Body.Motion.Position[0])
							<= Parameters.Float(Parameter::RangeMiddle))
					{
						Next = 1;
						Point = Engaged->Body.Motion.Position;
					}
				}
				Sequence.SetStep(Level, Next);
			}
		}
		if (const std::optional<std::array<float, 2>> Fist = ShotPoint())
		{
			// A wave where it lands (no further than a step from its fist's height), and rows either way.
			LaunchGroundShot(BrigandShot::PressWave, *Fist, {FacingX, 0.0f}, 0, 1.0f, (*Fist)[1], WaveStep);
			LaunchWaveRows(BrigandShot::PressRowWave, *Fist, Parameter::PressWaveSpacing, Parameter::PressWaveStep,
				Parameter::PressWaves, Parameter::PressWaveDelay);
		}
		return false;
	}

	bool FBrigand::FireSteps(uint32 Level)
	{
		const bool bClose = TargetInZone(Engaged, 2);
		const uint32 Frames = static_cast<uint32>(Parameters.Int(Parameter::FireFrames));
		bool bFires = false;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// A swig, then its breath drawn.
			if (AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, 0x32, 0x33, -1, Parameters.Int(Parameter::FireDrinkFrames),
					-1, false))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (PlayToEnd(Level + 1, 0x34))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
		{
			// Breathing where it faces: at a target close ahead and above until its time is out; at one not ahead a
			// short while; at one ahead further off, turning after it.
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x35);
			}
			const auto TimeOut = [this, Level, Frames]
			{
				if (Frames < Sequence.Ages()[Level])
				{
					Sequence.SetStep(Level, 5);
				}
			};
			if (bClose)
			{
				TimeOut();
			}
			else if (Engaged != nullptr && !LiesAhead(Engaged->Body.Motion.Position[0]))
			{
				if (Sequence.Ages()[Level] < FireBehindFrames)
				{
					TimeOut();
				}
				else
				{
					Sequence.SetStep(Level, 5);
				}
			}
			else
			{
				Sequence.SetStep(Level, 3);
				return false;
			}
			bFires = true;
			break;
		}
		case 3:
			// Turning after its target, its pose carrying it, until it has turned past it a while or its time is out.
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x37);
			}
			if ((!bClose && NotFacing(Engaged) && FireTurnFrames < Sequence.Ages()[Level])
				|| Frames < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 4);
			}
			SetVelocity({PoseMotion()[0], 0.0f});
			bFires = true;
			break;
		case 4:
			if (PlayToEnd(Level + 1, 0x38))
			{
				Sequence.NextStep(Level);
			}
			bFires = true;
			break;
		case 5:
			return PlayToEnd(Level + 1, 0x36);
		default:
			return false;
		}
		if (bFires && Sequence.Ages()[Level] % static_cast<uint32>(Parameters.Int(Parameter::FireEvery)) == 0)
		{
			if (const std::optional<std::array<float, 2>> Mouth = BoxCorner(ShotBox, 0))
			{
				LaunchShot(BrigandShot::Fire, *Mouth, {FacingX, 0.0f});
			}
		}
		return false;
	}

	void FBrigand::ThrowLiqueurAction()
	{
		constexpr uint32 Level = 1;
		Sequence.OnEntry(0, true);
		bool bDone;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// One way or the other by a draw.
			Sequence.SetStep(Level, Random.Next() % 100u < 50u ? 1 : 2);
			return;
		case 1:
			bDone = ThrowLiqueurSteps(Level + 1, 0x8A, BrigandShot::Liqueur);
			break;
		case 2:
			bDone = ThrowLiqueurSteps(Level + 1, 0x8F, BrigandShot::OtherLiqueur);
			break;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	bool FBrigand::ThrowLiqueurSteps(uint32 Level, int32 First, int32 Kind)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(First);
			}
			AnimationRate = Parameters.Float(Parameter::ThrowRate);
			break;
		case 1:
			if (static_cast<uint32>(Parameters.Int(Parameter::ThrowWait)) < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(First + 1);
				LaunchShot(Kind, Body.Motion.Position, {FacingX, 0.0f});
			}
			break;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(First + 2);
			}
			return AnimationEnded();
		default:
			return false;
		}
		if (AnimationEnded())
		{
			Sequence.NextStep(Level);
		}
		return false;
	}

	void FBrigand::CatchAction()
	{
		constexpr uint32 Level = 1;
		const bool bDrunk = Drunk();
		const float Speed = Parameters.Float(Parameter::CatchSpeed);
		AttackId = bDrunk ? DrunkCatchAttack : CatchAttack;
		if (AttackSequence(Parameters.Float(Parameter::CatchRate), Speed, Parameters.Float(Parameter::CatchSlowing),
				Level, bDrunk ? 0x56 : 0x60, bDrunk ? 0x57 : 0x61, bDrunk ? 0x5A : 0x69, -1, -1, false))
		{
			EndAction(0);
		}
		if (DustShare * Speed <= std::fabs(VelocityX) && (Sequence.Ages()[0] & 3u) == 0)
		{
			RaiseRunDust();
		}
	}

	void FBrigand::SoberUpAction()
	{
		constexpr uint32 Level = 1;
		// Sitting down: no stagger meanwhile.
		ObjectFlags[1] |= Object1::RefusesStagger;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(Level + 1, 0x5B))
			{
				Sequence.SetStep(Level, Drunk() ? 1 : 2);
			}
			return;
		case 1:
			// Sober again, a while before it may drink.
			if (Sequence.OnEntry(Level, true))
			{
				Drunkenness = 0.0f;
				Flags &= ~DrunkBit;
				DrinkWait = Parameters.Int(Parameter::DrinkWait);
			}
			if (PlayToEnd(Level + 1, 0x5C))
			{
				Sequence.NextStep(Level);
			}
			return;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x5D);
			}
			if (static_cast<uint32>(Parameters.Int(Parameter::SitWait)) < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return;
		case 3:
			if (PlayToEnd(Level + 1, 0x5E))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	void FBrigand::DrinkAction()
	{
		constexpr uint32 Level = 1;
		const float MostLiqueur = Parameters.Float(Parameter::MostLiqueur);
		const float MostDrunk = Parameters.Float(Parameter::MostDrunk);
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// A sip every few frames, its liqueur down and its drunkenness up, until it has had its fill, its liqueur
			// is out or it is as drunk as it gets.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x32);
				Sips = 0;
			}
			if (Sequence.Ages()[Level] % static_cast<uint32>(Parameters.Int(Parameter::SipEvery)) == 0)
			{
				Liqueur = Liqueur - 1.0f < 0.0f ? 0.0f : std::min(MostLiqueur, Liqueur - 1.0f);
				Drunkenness = Drunkenness + 1.0f < 0.0f ? 0.0f : std::min(MostDrunk, Drunkenness + 1.0f);
				++Sips;
			}
			if (Sips < MostSips && 0.0f < Liqueur && Drunkenness / MostDrunk < 1.0f)
			{
				return;
			}
			break;
		case 1:
			if (BodySprite.TimeUnlooped < DrinkPoseFrames)
			{
				return;
			}
			break;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x33);
			}
			if (BodySprite.TimeUnlooped < DrinkPoseFrames)
			{
				return;
			}
			break;
		case 3:
		{
			// As drunk as it gets: drunk a while.
			const bool bFull = MostDrunk <= Drunkenness;
			if (!PlayToEnd(Level + 1, bFull ? 0x3A : 0x39))
			{
				return;
			}
			if (bFull)
			{
				Flags |= DrunkBit;
				DrunkFrames = Parameters.Int(Parameter::DrunkFrames);
			}
			EndAction(0);
			return;
		}
		default:
			return;
		}
		Sequence.NextStep(Level);
	}

	void FBrigand::AwaitPotAction()
	{
		constexpr uint32 Level = 1;
		ObjectFlags[1] |= Object1::Weightless;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(Level + 1, 0x2F))
			{
				Sequence.NextStep(Level);
			}
			return;
		case 1:
			// Calling it in until no pot's carrier is near.
			if (Sequence.OnEntry(Level, true))
			{
				PlaySound(CallSound, 0x7F);
				SetAnimation(0x30);
			}
			if (Sequence.Ages()[Level] % 10u == 0 && !CarrierNear(FValkyrieCarrier::PotVariant))
			{
				Sequence.NextStep(Level);
			}
			return;
		case 2:
			if (PlayToEnd(Level + 1, 0x31))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	void FBrigand::AwaitShieldAction()
	{
		// Standing for its shields while they come, a while at most.
		ObjectFlags[1] |= Object1::Weightless;
		ChangeAnimation(MapAnimation(10000));
		if (Sequence.Ages()[1] < static_cast<uint32>(Parameters.Int(Parameter::ShieldTimeOut))
			&& ShieldsHeld() != ShieldCount && Objects != nullptr
			&& Objects->Count(FValkyrie::Type, FValkyrieCarrier::ShieldVariant) != 0)
		{
			return;
		}
		EndAction(0);
	}

	bool FBrigand::HoldStep(uint32 Level)
	{
		ObjectFlags[1] |= Object1::Weightless;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			// Held still: drunk it throws the body; sober, a friend it throws back, anyone else it drinks beside (some
			// of the time, its liqueur enough), roars at or throws.
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({0.0f, 0.0f});
			}
			uint16 Next = 4;
			if (!Drunk())
			{
				const FRefinedObject* Held = HeldBody();
				if (Held != nullptr && ObjectGroups::Friendly(SideStriking(), Held->SideStruck()))
				{
					Next = 3;
				}
				else if (Random.Next() % 100u < 30u
					&& Parameters.Float(Parameter::HeldDrinkFromShare) * Parameters.Float(Parameter::MostLiqueur)
						< Liqueur)
				{
					Next = 1;
				}
				else
				{
					Next = static_cast<uint16>((Random.Next() & 1u) | 2u);
				}
			}
			Sequence.SetStep(Level, Next);
			return false;
		}
		case 1:
			return HoldDrink(Level + 1);
		case 2:
			return HoldRoar(Level + 1);
		case 3:
			return HoldThrow(Level + 1, false);
		case 4:
			return HoldDrunkThrow(Level + 1);
		default:
			return false;
		}
	}

	bool FBrigand::HoldDrink(uint32 Level)
	{
		ObjectFlags[1] |= Object1::Weightless;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x62);
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(99);
			}
			AttackId = HeldDrinkAttack;
			if (BodySprite.MainTrackTurnedBack() && HeldDrinkFrames <= Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			return HoldThrow(Level + 1, true);
		default:
			return false;
		}
	}

	bool FBrigand::HoldRoar(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x62);
			}
			if (!BodySprite.MainTrackTurnedBack())
			{
				return false;
			}
			break;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x65);
			}
			if (!AnimationEnded())
			{
				return false;
			}
			break;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x66);
			}
			AttackId = RoarAttack;
			if (!AnimationEnded())
			{
				return false;
			}
			break;
		case 3:
			return HoldThrow(Level + 1, true);
		default:
			return false;
		}
		Sequence.NextStep(Level);
		return false;
	}

	bool FBrigand::HoldThrow(uint32 Level, bool bAtOnce)
	{
		return Throw(Level, bAtOnce, 0x62, 0x68);
	}

	bool FBrigand::HoldDrunkThrow(uint32 Level)
	{
		return Throw(Level, false, 0x58, 0x59);
	}

	bool FBrigand::Throw(uint32 Level, bool bAtOnce, int32 LiftPose, int32 TossPose)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// The body lifted (at once, straight to the throw) and held up a while.
			if (Sequence.OnEntry(Level, true))
			{
				if (bAtOnce)
				{
					Sequence.SetStep(Level, 2);
					return false;
				}
				ChangeAnimation(LiftPose);
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (HoldUpFrames < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			// Thrown as its hands leave it.
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(TossPose);
			}
			if (!BoxCorner(HeldBox, 0))
			{
				ReleaseHeld(0.0f, {Parameters.Float(Parameter::ThrowAcross), Parameters.Float(Parameter::ThrowUp)});
				Sequence.NextStep(Level);
			}
			return false;
		case 3:
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FBrigand::DownPhases(uint32 Level)
	{
		if (Sequence.Steps()[Level] != 0)
		{
			return false;
		}
		Sequence.OnEntry(Level, true);
		return FloatingDown(Level + 1, MapAnimation(10021), false);
	}
}
