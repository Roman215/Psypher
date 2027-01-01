#include "Simulation/Player/Velvet.h"

#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/PlayerMotion.h"
#include "Simulation/Player/VelvetParameters.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Text/GameTables.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace PlayerFlags;
	using namespace PlayerMotion;
	namespace Parameter = VelvetParameter;

	namespace
	{
		/** Her spells' shots: the fire; the tornados on the ground and in the air; the flame road's fires, the fire
		 * pillar, the chain shot. */
		constexpr int32 FireShot = 0x1FE, GroundTornado = 0x1F5, AirTornado = 0x1F7, RoadFire = 0x1FF,
			PillarShot = 0x200, ChainShotKind = 0x201;
		/** Her spells' strikes: the fire's pose, the fire pillar's, the flame road's. */
		constexpr int32 FireAttack = 0x67D, PillarAttack = 0x696, RoadAttack = 0x68C;
		constexpr float DegreesToRadians = 0.017453292f;

		/** A way turned by degrees. */
		std::array<float, 2> Turned(std::array<float, 2> Way, float Degrees)
		{
			Simulation::TurnPoint(GameQuarterSine(), Degrees * DegreesToRadians, Way[0], Way[1]);
			return Way;
		}
	}

	void FVelvet::Fire()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		ObjectFlags[1] |= Object1::AirAttacking;
		float& Rise = Body.Ground.VerticalVelocity;
		const auto Steer = [this](std::size_t Gain, std::size_t Most)
		{
			const EInputSector Way = Sector();
			if (Way != EInputSector::Left && Way != EInputSector::Right)
			{
				return;
			}
			const float Step = Parameters.Float(Gain);
			VelocityX = ClampMagnitude(VelocityX + (Way == EInputSector::Left ? -Step : Step), Parameters.Float(Most));
		};
		switch (Sequence.Steps()[1])
		{
		case 0:
			// From the ground a leap first; in the air the fire at once.
			Sequence.SetStep(1, Grounded() ? 1 : 2);
			return;
		case 1:
		{
			if (Sequence.OnEntry(1, true))
			{
				FacingX = HeldDirection(FacingX);
				VelocityX = FacingX * 3.0f;
			}
			PauseObjects();
			Gravity = Parameters.Float(Parameter::FireLeapGravity);
			Steer(Parameter::FireLeapSteer, Parameter::FireLeapMostAcross);
			const uint16 Step2 = Sequence.Steps()[2];
			if (Step2 == 1)
			{
				if (Sequence.OnEntry(2, true))
				{
					SetAnimation(10017);
				}
				if (0.0f <= Rise || Grounded())
				{
					Sequence.SetStep(1, 2);
				}
			}
			else if (Step2 == 0)
			{
				if (Sequence.OnEntry(2, true))
				{
					Rise = Parameters.Float(Parameter::FireLeapRise);
					SetAnimation(10016);
				}
				if (AnimationEnded())
				{
					Sequence.SetStep(2, 1);
				}
			}
			return;
		}
		case 2:
		{
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(Grounded() ? 0xD4 : 0xD5);
			}
			SetAttack(FireAttack);
			const uint16 Step2 = Sequence.Steps()[2];
			if (Step2 == 1)
			{
				DampSpeed(0.96f, 0.0f);
				ChainFromSkill();
			}
			else if (Step2 == 0)
			{
				if (Parameters.Int(Parameter::FireTiming) < static_cast<int32>(Sequence.Ages()[1]))
				{
					// Down ahead at a slant; in the air it throws her back up the way it came.
					const std::array<float, 2> Way = Turned({1.0f, 0.0f}, FacingX <= 0.0f ? 125.0f : 55.0f);
					const std::array<float, 2>& Place = Body.Motion.Position;
					if (!Grounded())
					{
						LaunchShot(FireShot, {Place[0] + FacingX * 55.0f, Place[1] - 15.0f}, Way);
						const float Recoil = Parameters.Float(Parameter::FireRecoil);
						VelocityX = -(Recoil * Way[0]);
						Rise = -(Recoil * Way[1]);
					}
					else
					{
						LaunchShot(FireShot, {Place[0] + FacingX * 90.0f, Place[1] - 60.0f}, Way);
					}
					Sequence.SetStep(2, 1);
				}
				DampSpeed(0.88f, 0.0f);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 3);
			}
			return;
		}
		case 3:
			ObjectFlags[0] &= ~(Object::Floating | Object::OwnMotion);
			EndAction(0);
			return;
		default:
			return;
		}
	}

	void FVelvet::Tornado()
	{
		const bool bWindowOpen = CommandWindowOpen();
		const std::array<float, 2> Place = Body.Motion.Position;
		switch (Sequence.Steps()[1])
		{
		case 0:
			Sequence.SetStep(1, Grounded() ? 1 : 2);
			return;
		case 1:
			// On the ground: steered until its window opens, then slowing; a pair loosed each way.
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xD9);
			}
			if (bWindowOpen)
			{
				DampSpeed(0.8f, 0.0f);
			}
			else
			{
				const EInputSector Way = Sector();
				if (Way == EInputSector::Left || Way == EInputSector::Right)
				{
					const float Step = Parameters.Float(Parameter::TornadoSteer);
					VelocityX = ClampMagnitude(VelocityX + (Way == EInputSector::Left ? -Step : Step),
						Parameters.Float(Parameter::TornadoMostAcross));
				}
			}
			if (Sequence.Steps()[2] == 1)
			{
				if (Sequence.OnEntry(2, true))
				{
					LaunchShot(GroundTornado, Place, {FacingX, 0.0f});
					LaunchShot(GroundTornado, Place, {-FacingX, -0.0f});
				}
				FinishSkill();
			}
			else if (Sequence.Steps()[2] == 0
				&& static_cast<uint32>(Parameters.Int(Parameter::TornadoTiming)) < Sequence.Ages()[2])
			{
				Sequence.SetStep(2, 1);
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			return;
		case 2:
		{
			// In the air: held nearly still, a pair loosed ahead (a little up, then a little down), then her speed back.
			if (Sequence.OnEntry(1, true))
			{
				PullStart = {VelocityX, Body.Ground.VerticalVelocity};
				SetAnimation(0xDA);
			}
			VelocityX = Keep(VelocityX, 0.98f);
			Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity, 0.9f);
			Drag = 0.0f;
			Gravity = 0.0f;
			ObjectFlags[0] |= Object::OwnMotion;
			if (Sequence.Steps()[2] == 1)
			{
				if (Sequence.OnEntry(2, true))
				{
					std::array<float, 2> Way = Turned({FacingX, 0.0f}, FacingX * -10.0f);
					LaunchShot(AirTornado, Place, Way);
					Way = Turned(Way, FacingX * 40.0f);
					LaunchShot(AirTornado, Place, Way);
				}
				FinishSkill();
			}
			else if (Sequence.Steps()[2] == 0
				&& static_cast<uint32>(Parameters.Int(Parameter::TornadoAirTiming)) < Sequence.Ages()[2])
			{
				Sequence.SetStep(2, 1);
			}
			if (AnimationEnded())
			{
				VelocityX = PullStart[0];
				Body.Ground.VerticalVelocity = PullStart[1];
				ObjectFlags[0] &= ~(Object::Floating | Object::OwnMotion);
				EndAction(0);
			}
			return;
		}
		default:
			return;
		}
	}

	void FVelvet::FirePillar()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		float& Rise = Body.Ground.VerticalVelocity;
		switch (Sequence.Steps()[1])
		{
		case 0:
			// The wind-up, rising a little in the air.
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(Grounded() ? 0xDF : 0xE1);
				FacingX = HeldDirection(FacingX);
				Rise = Grounded() ? 0.0f : Parameters.Float(Parameter::PillarAirRise);
			}
			DampSpeed(Parameters.Float(Parameter::PillarWindUpKeep), 0.0f);
			Gravity = 0.0f;
			if (BodySprite.Animation == 0xDF)
			{
				if (AnimationEnded())
				{
					Sequence.SetStep(1, 1);
					Sequence.StopRepeating = true;
				}
			}
			else if (static_cast<uint32>(Parameters.Int(Parameter::PillarWindUpFrames)) < Sequence.Ages()[1])
			{
				Sequence.SetStep(1, 1);
			}
			return;
		case 1:
		{
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(Grounded() ? 0xE0 : 0xE2);
				FacingX = HeldDirection(FacingX);
				Rise = 0.0f;
			}
			VelocityX = Keep(VelocityX, 0.97f);
			const uint16 Step2 = Sequence.Steps()[2];
			if (Step2 == 2)
			{
				VelocityX = Keep(VelocityX, 0.97f);
				if (!Grounded())
				{
					Gravity = Parameters.Float(Parameter::PillarLeapGravity2);
				}
			}
			else if (Step2 == 1)
			{
				const EInputSector Way = Sector();
				if (Way == EInputSector::Left || Way == EInputSector::Right)
				{
					const float Step = Parameters.Float(Parameter::PillarSteer);
					VelocityX = ClampMagnitude(VelocityX + (Way == EInputSector::Left ? -Step : Step),
						Parameters.Float(Parameter::PillarMostAcross));
				}
				if (static_cast<uint32>(Parameters.Int(Parameter::PillarSlowTiming)) <= Sequence.Ages()[1])
				{
					Sequence.SetStep(2, 2);
				}
				if (!Grounded())
				{
					Gravity = Parameters.Float(Parameter::PillarLeapGravity);
				}
			}
			else if (Step2 == 0
				&& static_cast<uint32>(Parameters.Int(Parameter::PillarTiming)) <= Sequence.Ages()[1])
			{
				// The pillar rises ahead (further with the stick ahead) on the floor there, and she leaps.
				float Ahead = Parameters.Float(Parameter::PillarAhead) * FacingX;
				if (Sector() == (FacingX < 0.0f ? EInputSector::Left : EInputSector::Right))
				{
					Ahead += Parameters.Float(Parameter::PillarFurther) * FacingX;
				}
				const std::array<float, 2>& Place = Body.Motion.Position;
				LaunchGroundShot(PillarShot, {Ahead + Place[0], Place[1]}, {Ahead, 0.0f}, 0, 1.0f);
				VelocityX = Parameters.Float(Parameter::PillarLeapAcross) * Ahead;
				Rise = Parameters.Float(Parameter::PillarLeapRise);
				Sequence.SetStep(2, 1);
			}
			SetAttack(PillarAttack);
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 2);
			}
			return;
		}
		case 2:
			if (!FinishSkill())
			{
				ObjectFlags[0] &= ~(Object::Floating | Object::OwnMotion);
				EndAction(4);
			}
			return;
		default:
			return;
		}
	}

	void FVelvet::FlameRoad()
	{
		if (Sequence.Steps()[1] == 1)
		{
			EndAction(0);
			return;
		}
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			ChangeAnimation(0xDD);
			VelocityX = 0.0f;
			Body.Ground.VerticalVelocity = 0.0f;
		}
		if (Sequence.Steps()[2] == 1)
		{
			FinishSkill();
		}
		else if (Sequence.Steps()[2] == 0
			&& static_cast<uint32>(Parameters.Int(Parameter::RoadTiming)) <= Sequence.Ages()[1])
		{
			// A row of fires along the floor ahead, each a little later and on the floor beside the last.
			const std::array<float, 2> Way{FacingX, 0.0f};
			// The original's fires rise at their usual size whatever the skill's share; the fix keeps the share.
			const float Scale = CombatSettings().FlameRoad == EFlameRoad::Larger ? RoadFireScale().value_or(1.0f) : 1.0f;
			float Height = Body.Motion.Position[1];
			for (int32 Index = 0; Index < Parameters.Int(Parameter::RoadCount); ++Index)
			{
				const float Ahead = Parameters.Float(Parameter::RoadAhead) * FacingX;
				const float X = Body.Motion.Position[0]
					+ static_cast<float>(Index) * Parameters.Float(Parameter::RoadStep) * FacingX + Ahead;
				float Floor = Height;
				if (FRefinedShot* Fire = LaunchGroundShot(RoadFire, {X, Height}, Way,
					Parameters.Int(Parameter::RoadInterval) * Index, Scale, 100000.0f, 100000.0f, &Floor))
				{
					Height = Floor;
					// By turns a little toward the view and away from it.
					Fire->SetDepth(Parameters.Float(Parameter::RoadDepth) * (Index % 2 == 0 ? 1.0f : -1.0f));
					// Every other fire sounds, counted from road to road.
					if (Objects != nullptr && Objects->TakeRoadFireSilence())
					{
						Fire->SilenceBody();
					}
				}
			}
			Sequence.SetStep(2, 1);
		}
		SetAttack(RoadAttack);
		if (AnimationEnded())
		{
			Sequence.SetStep(1, 1);
		}
	}

	std::optional<float> FVelvet::RoadFireScale() const
	{
		const FSkillRecord* Record = AbilityRecord(VelvetSkill::FlameRoad);
		if (Record == nullptr)
		{
			return std::nullopt;
		}
		return static_cast<float>(Record->Values[0]) * 0.01f + 1.0f;
	}

	void FVelvet::ChainShot()
	{
		if (Sequence.Steps()[1] == 1)
		{
			if (Sequence.OnEntry(1, true))
			{
				if (Objects != nullptr)
				{
					Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, 2);
				}
				SetAnimation(0xE7);
				if (const std::optional<std::array<float, 2>> Hand = BoxCorner(3, 3))
				{
					LaunchShot(ChainShotKind, *Hand, {FacingX, 0.0f});
				}
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			return;
		}
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			// Only from the ground.
			if (!Grounded())
			{
				EndAction(0);
				return;
			}
			SetAnimation(0xE6);
		}
		if (CommandWindowOpen()
			&& static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::ChainShotWindUp))) < Sequence.Ages()[1])
		{
			Sequence.SetStep(1, 1);
		}
	}
}
