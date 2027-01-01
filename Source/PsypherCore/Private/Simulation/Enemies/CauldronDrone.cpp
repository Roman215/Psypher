#include "Simulation/Enemies/CauldronDrone.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/Cauldron.h"
#include "Simulation/Enemies/CauldronParameters.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Text/GameTables.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	using namespace CauldronDroneAction;
	namespace Parameter = CauldronDroneParameter;

	namespace
	{
		/** It is as good as still below this speed; the speed it sets off at. */
		constexpr float Still = 0.1f, SettingOff = 0.01f;
		constexpr int32 FloatingPose = 0, TurningPose = 1;
		/** The box its shots leave it at. */
		constexpr uint32 ShotBox = 3;
	}

	FCauldronDrone::FCauldronDrone(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FRefinedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
		bEntersInTheAir = true;
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FCauldronDrone::MapAnimation(int32 Request)
	{
		switch (Request)
		{
		case 10000:
		case 10004: return FloatingPose;
		case 10001: return 7;
		case 10002:
		case 10062: return TurningPose;
		case 10021: return 0x1A;
		case 10022: return 0x1B;
		case 10023: return 0x1C;
		case 10028: return 0x1E;
		case 10029: return 0x1D;
		case 10050:
		case 10052:
		case 10053:
		case 10054:
		case 10055:
		case 10056:
		case 10057:
		case 10061: return 6;
		default: return -1;
		}
	}

	void FCauldronDrone::ClassFrameFlags()
	{
		ObjectFlags[0] |= Object::Floating | Object::NoPush | Object::NearFallStart | Object::Rising;
	}

	void FCauldronDrone::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind != CauldronDroneShot::Laser && Kind != CauldronDroneShot::Missile)
		{
			return;
		}
		Look.Animations = &Animations;
		const bool bMissile = Kind == CauldronDroneShot::Missile;
		Look.Poses[3] = bMissile ? 0x12 : 0xB;
		Look.Poses[4] = Look.Poses[6] = Look.Poses[7] = bMissile ? 0x13 : 0xC;
		if (bMissile)
		{
			Look.Poses[2] = 0x11;
			Look.Poses[5] = Look.Poses[8] = 0x13;
			Look.Homing.Target = Engaged;
			Look.Homing.Wait = static_cast<int32>(Parameters.Float(Parameter::MissileWait));
			Look.Homing.Turn = Parameters.Float(Parameter::MissileTurn);
		}
	}

	// Its choice.

	int32 FCauldronDrone::IdleChoiceFrames(uint16 /*Ended*/) const
	{
		return Parameters.Int(Parameter::IdleFrames);
	}

	bool FCauldronDrone::MayChooseAfter(uint16 Number) const
	{
		return Number == FlyUp || Number == Rush || FRefinedEnemy::MayChooseAfter(Number);
	}

	bool FCauldronDrone::ChooseAttacking()
	{
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		if (ChosenAfter == ObjectAction::GetUp || ChosenAfter == Rush)
		{
			Request(FlyUp);
			return true;
		}
		if (Measure.bBehind)
		{
			Request(ObjectAction::Turn);
			return true;
		}
		constexpr std::array<int32, 5> Actions{FlyUp, Rush, Slash, Laser, Missiles};
		constexpr std::array<std::array<int32, 4>, 4> Weights{{
			{0xCCC, 0, 0xCCC, 0}, {0x7AE, 0x51E, 0, 0xA3D}, {0x7AE, 0x51E, 0, 0x28F}, {0xF5C, 0xA3D, 0, 0}}};
		// Its missiles, only from within the view: a chance in a hundred.
		constexpr std::array<float, 4> MissileChance{0.0f, 1.0f, 4.0f, 0.0f};
		const std::array<float, 4> Bounds = Ranges();
		const std::size_t Row = Measure.Gap < Bounds[1] ? 0 : Measure.Gap < Bounds[2] ? 1 : Measure.Gap < Bounds[3] ? 2 : 3;
		const float InView = (Body.Motion.ContactFlags & Contact::OutOfView) == 0 ? 1.0f : 0.0f;
		Combat::FWeightedChoices Table;
		for (std::size_t Index = 0; Index < Weights[Row].size(); ++Index)
		{
			Table.Add(Actions[Index], Weights[Row][Index]);
		}
		Table.Add(Missiles, static_cast<int32>(InView * MissileChance[Row] * 65535.0f * 0.01f));
		Request(static_cast<uint16>(Table.Pick(Random)));
		return true;
	}

	// Its float.

	FCauldronDrone::FFloat FCauldronDrone::FloatBy(float To, std::size_t Room, std::size_t Gain, std::size_t Most,
		std::size_t Loss) const
	{
		return {To, Parameters.Float(Room), Parameters.Float(Gain), Parameters.Float(Most), Parameters.Float(Loss)};
	}

	float FCauldronDrone::FlyingHeight() const
	{
		return Maker != nullptr && Maker->ObjectType == FCauldronPart::Type
			? static_cast<const FCauldron*>(Maker)->DroneHeight() : Parameters.Float(Parameter::SunkenHeight);
	}

	bool FCauldronDrone::FloatStep(uint32 Level)
	{
		ObjectFlags[0] |= Object::Rising;
		const float Own = Body.Motion.Position[0];
		Across.To = NearerX(Own, Across.To);
		switch (Sequence.Steps()[Level])
		{
		case 0:
			ChangeAnimation(FloatingPose);
			SetVelocity({Across.To - Own < 0.0f ? -SettingOff : SettingOff, 0.0f});
			Sequence.SetStep(Level, 1);
			break;
		case 1:
			if ((0.0f < VelocityX && Own <= Across.To - Across.Room) || (VelocityX < 0.0f && Across.To + Across.Room <= Own))
			{
				VelocityX = Gain(VelocityX, Across.Gain, Across.Most);
			}
			else
			{
				Sequence.SetStep(Level, 2);
			}
			if (NotFacing(Target))
			{
				FacingX = -FacingX;
				ChangeAnimation(TurningPose);
			}
			break;
		case 2:
			VelocityX = Ease(VelocityX, Across.Loss);
			if (std::fabs(VelocityX) < Still)
			{
				VelocityX = 0.0f;
				Sequence.SetStep(Level, 3);
			}
			break;
		default:
			break;
		}
		if (BodySprite.Animation == TurningPose && AnimationEnded())
		{
			ChangeAnimation(FloatingPose);
		}
		const bool bUp = FloatUpStep();
		return bUp && Sequence.Steps()[Level] == 3 && BodySprite.Animation == FloatingPose;
	}

	bool FCauldronDrone::FloatUpStep()
	{
		constexpr float Epsilon = 1.1920929e-07f;
		const float Above = HeightAboveFloor();
		float& Speed = Body.Ground.VerticalVelocity;
		const bool bLow = Above <= Up.To - Up.Room, bHigh = Up.To + Up.Room <= Above;
		if (std::fabs(Speed) < Epsilon)
		{
			if (Above < Up.To - Up.Room)
			{
				Speed = -SettingOff;
				return false;
			}
			if (Up.To + Up.Room < Above)
			{
				Speed = SettingOff;
				return false;
			}
			return true;
		}
		const bool bRising = Speed < 0.0f;
		Speed = Hasten(Speed, Up.Gain, Up.Most);
		if (bRising ? bLow : bHigh)
		{
			return false;
		}
		Speed = Ease(Speed, Up.Loss);
		if (std::fabs(Speed) < Still)
		{
			Speed = 0.0f;
			return true;
		}
		return false;
	}

	// Its actions.

	void FCauldronDrone::ClassAction(uint16 Number)
	{
		constexpr uint32 Level = 1;
		bool bDone = false;
		switch (Number)
		{
		case FlyUp:
			if (Sequence.OnEntry(0, true))
			{
				if (Maker == nullptr)
				{
					bDone = true;
					break;
				}
				SetOut();
			}
			bDone = FloatStep(Level);
			break;
		case Rush:
			if (Sequence.OnEntry(0, true))
			{
				RushAt = Engaged != nullptr ? Engaged->Body.Motion.Position : Body.Motion.Position;
				RushAt[0] = NearerX(Body.Motion.Position[0], RushAt[0]);
			}
			bDone = RushStep(Level);
			break;
		case Slash:
		{
			constexpr int32 SlashAttack = 0x98, StrikeFrames = 30;
			AttackId = SlashAttack;
			bDone = AttackSequence(1.0f, 0.0f, 0.5f, Level, 0x17, 0x18, 0x19, -1, StrikeFrames, false);
			break;
		}
		case Laser:
			bDone = LaserStep(Level);
			break;
		case Missiles:
			if (Sequence.OnEntry(0, true))
			{
				MissilesLoosed = 0;
				MissilesToLoose = static_cast<int32>(Parameters.Float(Parameter::MissileCount));
			}
			bDone = MissilesStep(Level);
			break;
		default:
			break;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	void FCauldronDrone::SetOut()
	{
		// Ahead of its Cauldron, or behind it.
		const float Its = NearerX(Body.Motion.Position[0], Maker->Body.Motion.Position[0]);
		const bool bAhead = (Random.Next() & 1u) != 0;
		const float To = bAhead ? Maker->Facing() * Parameters.Float(Parameter::AheadBy) + Its
			: Its - Maker->Facing() * Parameters.Float(Parameter::BehindBy);
		const float AwayX = Parameters.Float(Parameter::AwayAcross), AwayY = Parameters.Float(Parameter::AwayUp);
		const float OffX = Combat::RandomBetween(Random, -AwayX, AwayX), OffY = Combat::RandomBetween(Random, -AwayY, AwayY);
		Across = FloatBy(OffX + To, Parameter::RoomAcross, Parameter::FloatGain, Parameter::FloatMost, Parameter::FloatLoss);
		Up = FloatBy(FlyingHeight() + OffY, Parameter::RoomUp, Parameter::FloatUpGain, Parameter::FloatUpMost,
			Parameter::FloatUpLoss);
	}

	void FCauldronDrone::FloatOver(float X)
	{
		Across = FloatBy(X, Parameter::RushRoom, Parameter::RushGain, Parameter::RushMost, Parameter::RushLoss);
		Up = FloatBy(FlyingHeight(), Parameter::RoomUp, Parameter::RushUpGain, Parameter::RushUpMost, Parameter::RushUpLoss);
	}

	bool FCauldronDrone::RushStep(uint32 Level)
	{
		constexpr int32 RushAttack = 0x97;
		constexpr int32 ReadyPose = 3, RushPose = 4, RecoveringPose = 5;
		const bool bEntered = Sequence.OnEntry(Level, true);
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (bEntered && !LiesAhead(RushAt[0]))
			{
				FacingX = -FacingX;
				SetAnimation(TurningPose);
			}
			else if (bEntered)
			{
				Sequence.SetStep(Level, 1);
				break;
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
			break;
		case 1:
			if (bEntered)
			{
				FloatOver(RushAt[0]);
			}
			if (FloatStep(Level + 1))
			{
				Sequence.SetStep(Level, 2);
			}
			break;
		case 2:
			if (bEntered)
			{
				SetAnimation(ReadyPose);
			}
			if (static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::RushWait))) <= Sequence.Ages()[Level]
				&& BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 3);
			}
			break;
		case 3:
		{
			AttackId = RushAttack;
			if (bEntered)
			{
				SetAnimation(RushPose);
			}
			const std::array<float, 2>& Own = Body.Motion.Position;
			const float Share = Parameters.Float(Parameter::RushShare), Most = Parameters.Float(Parameter::RushSpeed);
			const std::array<float, 2> Way{NearerX(Own[0], RushAt[0]) - Own[0], RushAt[1] - Own[1]};
			std::array<float, 2> Speed{Share * Way[0], Share * Way[1]};
			if (const float Length = std::sqrt(Speed[0] * Speed[0] + Speed[1] * Speed[1]); Most < Length)
			{
				const float Inverse = 1.0f / Length;
				Speed = {Most * (Inverse * Speed[0]), Most * (Inverse * Speed[1])};
			}
			SetVelocity(Speed);
			if (std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]) < Parameters.Float(Parameter::RushNear))
			{
				Sequence.SetStep(Level, 4);
			}
			break;
		}
		case 4:
			if (bEntered)
			{
				ChangeAnimation(RecoveringPose);
			}
			EaseSpeeds(Parameters.Float(Parameter::RushSlowing));
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 5);
			}
			break;
		case 5:
		{
			const float RisingBy = Parameters.Float(Parameter::RushRise);
			float& Down = Body.Ground.VerticalVelocity;
			if (bEntered)
			{
				ChangeAnimation(FloatingPose);
				Down = -RisingBy;
			}
			Down = Hasten(Down, RisingBy, Parameters.Float(Parameter::RushRiseMost));
			if (static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::RushRiseFrames))) <= Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 6);
			}
			break;
		}
		case 6:
			if (bEntered)
			{
				FloatOver(Body.Motion.Position[0]);
			}
			return FloatStep(Level + 1);
		default:
			break;
		}
		return false;
	}

	bool FCauldronDrone::LaserStep(uint32 Level)
	{
		const bool bEntered = Sequence.OnEntry(Level, true);
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (bEntered)
			{
				SetAnimation(8);
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (bEntered)
			{
				ChangeAnimation(9);
			}
			if (ShotPointPosed())
			{
				if (const std::optional<std::array<float, 2>> Muzzle = BoxCorner(ShotBox, 0))
				{
					LaunchShot(CauldronDroneShot::Laser, *Muzzle, {FacingX, 0.0f});
				}
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			if (bEntered)
			{
				ChangeAnimation(10);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FCauldronDrone::MissilesStep(uint32 Level)
	{
		constexpr int32 ReadyPose = 0xE, LoosingPose = 0xF, RecoveringPose = 0x10;
		const bool bEntered = Sequence.OnEntry(Level, true);
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (bEntered)
			{
				SetAnimation(ReadyPose);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (bEntered)
			{
				ChangeAnimation(LoosingPose);
			}
			if (MissilesToLoose <= MissilesLoosed)
			{
				if (BodySprite.MainTrackTurnedBack())
				{
					Sequence.SetStep(Level, 2);
				}
				return false;
			}
			if (Sequence.Ages()[Level] % static_cast<uint32>(Parameters.Float(Parameter::MissileEvery)) == 0)
			{
				const std::optional<std::array<float, 2>> Muzzle = BoxCorner(ShotBox, 0);
				if (FRefinedShot* Missile = Muzzle
					? LaunchShot(CauldronDroneShot::Missile, *Muzzle, {FacingX, 0.0f}) : nullptr)
				{
					// A fan, each turned a part further from over it down.
					constexpr float RadiansPerDegree = 0.017453292f;
					const float Fan = Parameters.Float(Parameter::MissileFan);
					const float Apart = 1 < MissilesToLoose ? Fan / static_cast<float>(MissilesToLoose - 1) : 0.0f;
					std::array<float, 2> Way{1.0f, 0.0f};
					Simulation::TurnPoint(GameQuarterSine(), (90.0f - (Apart * static_cast<float>(MissilesLoosed) + Fan * -0.5f)
						* FacingX) * RadiansPerDegree, Way[0], Way[1]);
					Missile->HeadAlong(Way);
				}
				if (Muzzle)
				{
					++MissilesLoosed;
				}
			}
			return false;
		case 2:
			if (bEntered)
			{
				ChangeAnimation(RecoveringPose);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}
}
