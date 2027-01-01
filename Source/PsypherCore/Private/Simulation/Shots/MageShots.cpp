#include "Simulation/Shots/MageShots.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Enemies/MageBase.h"
#include "Simulation/Enemies/MageParameters.h"
#include "Simulation/Objects/ActorQuery.h"
#include "Simulation/Objects/RefinedObjects.h"

namespace Psypher
{
	namespace
	{
		namespace Parameter = MageParameter;

		/** The steps of its flight: steering, then what follows it; how often it looks for a target. */
		constexpr uint16 SteerStep = 1, AfterSteering = 2;
		constexpr uint32 SearchInterval = 30;
	}

	FMageSword::FMageSword(int32 Kind, FRefinedObject& InOwner, const FShotLook& InLook, std::array<float, 2> Place,
		std::array<float, 2> Direction, int32 InDelay)
		: FHomingShot(Kind, InOwner, InLook, Place, Direction, InDelay)
	{
		WaitFrames = static_cast<int32>(Parameters.Float(Parameter::SwordWait));
		SearchRange = Parameters.Float(Parameter::SwordSearchRange);
	}

	void FMageSword::AimAt(std::array<float, 2> Point)
	{
		Homing.Point = Point;
		Homing.Target = nullptr;
	}

	bool FMageSword::FlightEnds(uint32 Level)
	{
		// It flies on only while its mage stands able.
		const FRefinedObject* Mage = Owner();
		if (Mage == nullptr || Mage->HitPoints == 0 || Mage->Action() == ObjectAction::Down
			|| Mage->HasEffect(EffectKind::Stun) || 1 < Mage->FreezeLevel())
		{
			return true;
		}
		if (Mage->CombatSettings().Balance.SorsalSwords == ESorsalSwords::Seeking)
		{
			const uint16 Step = Sequence.Steps()[Level];
			if (Step == AfterSteering)
			{
				return HoldAndSearch(Level + 1);
			}
			// The option's: within a frame's flight of its point, its steering ends there.
			if (Step == SteerStep)
			{
				float Distance = 0.0f;
				WayTo(HomingPoint(), Distance);
				if (!(Speed() < Distance))
				{
					Sequence.SetStep(Level, AfterSteering);
					return false;
				}
			}
		}
		return FHomingShot::FlightEnds(Level);
	}

	bool FMageSword::HoldAndSearch(uint32 Level)
	{
		const uint32 Age = Sequence.Ages()[Level];
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({0.0f, 0.0f});
			}
			if (static_cast<uint32>(WaitFrames) < Age)
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
		{
			if (Age % SearchInterval != 0)
			{
				return false;
			}
			if (Owner() == nullptr)
			{
				return true;
			}
			// The nearest hostile body in its range, whatever holds it; its mage looses a blade at it.
			FActorQuery Query;
			Query.Source = this;
			Query.Radius = SearchRange;
			Query.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::OffView | FActorQuery::Status5
				| FActorQuery::Attached | FActorQuery::Status3;
			FRefinedObject* Found = Objects != nullptr ? Objects->Query(Query) : nullptr;
			if (Found != nullptr)
			{
				LaunchAsOwner(MageShot::Blade, Body.Motion.Position, UnitWayTo(Found->DamageCentre()));
				bTaskEnded = true;
			}
			return false;
		}
		default:
			return false;
		}
	}

	void FMageSword::VanishStep()
	{
		// As it goes its mage drops a blade straight down from it, and it is gone at once.
		if (!Sequence.OnEntry(0, true))
		{
			return;
		}
		LaunchAsOwner(MageShot::FallenBlade, Body.Motion.Position, {0.0f, 1.0f});
		if (FRefinedObject* Mage = Owner())
		{
			Mage->ShotEnded(*this, false);
		}
		bTaskEnded = true;
	}
}
