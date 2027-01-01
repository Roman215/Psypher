#include "Simulation/Shots/BoltergeistShots.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/Boltergeist.h"
#include "Simulation/Enemies/BoltergeistParameters.h"
#include "Simulation/Enemies/Creeps.h"
#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/StageCamera.h"

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** The spear's flash as it rises, the pose it falls in and its attack falling. */
		constexpr int32 RisingFlash = 0x8E, FallingPose = 0x5A, FallingAttack = 0x67;
		/** How far below the view's top it falls from. */
		constexpr float FallFrom = 60.0f;
	}

	void FCreepsSeed::LandedStep()
	{
		if (Sequence.OnEntry(0, true))
		{
			if (Owner() != nullptr)
			{
				Owner()->ShotEnded(*this, true);
			}
			OnLanding();
		}
		// Its landing played out, creeps come up where it lies, facing its way.
		if (PlayOut(1, Pose(10007), (ShotFlags() & ShotFlag::LandsAsFlown) == 0))
		{
			if (Objects != nullptr)
			{
				Objects->MakeActor(FCreeps::Type, FBoltergeist::CreepsVariant, *this, Body.Motion.Position, Way()[0]);
			}
			EndTask();
		}
	}

	void FDragonFire::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind != BoltergeistShot::FireballBurst)
		{
			return;
		}
		Look = FShotLook{};
		Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
		Look.Poses[3] = 0x2D;
		Look.Scale = std::array<float, 2>{1.0f, 1.0f};
	}

	void FDragonFire::OnLanding()
	{
		LaunchShot(BoltergeistShot::FireballBurst, Body.Motion.Position, {Way()[0], 0.0f});
	}

	bool FFallingSpear::FlightEnds(uint32 Level)
	{
		namespace Parameter = BoltergeistParameter;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Up through the ceilings with a flash, never landing, until it is above the view.
			if (Sequence.OnEntry(Level, true))
			{
				if (FStageEffect* Flash = RaiseCommonEffect(RisingFlash))
				{
					Flash->Place = DamageCentre();
					Flash->Turn = Simulation::VectorAngle({0.0f, -1.0f}, FacingX, 0.0f);
				}
			}
			ShotFlags() |= ShotFlag::NeverLands;
			ObjectFlags[0] |= Object::PassesCeilings;
			if ((Body.Motion.ContactFlags & Contact::AboveView) != 0)
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			// Held unseen and out of play there.
			ObjectFlags[0] |= Object::TwentyFour | Object::OutOfSight | Object::PassesCeilings;
			ObjectFlags[2] |= Object2::Hidden | (1u << 10);
			if (static_cast<uint32>(Parameters.Float(Parameter::SpearRoofWait)) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			// From the view's top, somewhere about where it rose, falling at its top speed with its attack.
			if (Sequence.OnEntry(Level, true))
			{
				const float Spread = Parameters.Float(Parameter::SpearSpread);
				const float X = Combat::RandomBetween(Random, -Spread, Spread) + Body.Motion.Position[0];
				const FStageCameraPose View = Objects != nullptr ? Objects->Camera().Pose()
					: FStageCameraPose{0.0f, 0.0f, 1.0f};
				Body.Motion.Position = {X, -224.0f / View.Zoom + View.Y - FallFrom};
				Lift = 0.0f;
				SetAnimation(FallingPose);
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = TopSpeed;
			}
			ShotFlags() &= ~ShotFlag::NeverLands;
			ObjectFlags[0] |= Object::PassesCeilings;
			StrikeWith(FallingAttack);
			return false;
		default:
			return false;
		}
	}

	void FFallingSpear::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind != BoltergeistShot::SpearImpact)
		{
			return;
		}
		Look = FShotLook{};
		Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
		Look.Poses[3] = 0x2B;
		Look.Scale = std::array<float, 2>{0.8f, 0.8f};
	}

	void FFallingSpear::OnLanding()
	{
		LaunchShot(BoltergeistShot::SpearImpact, Body.Motion.Position, {Way()[0], 0.0f});
	}
}
