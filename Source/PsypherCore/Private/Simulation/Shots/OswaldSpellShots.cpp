#include "Simulation/Shots/OswaldSpellShots.h"

#include "Simulation/Combat/HitRecord.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ActorQuery.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StagePlaces.h"
#include "Simulation/Player/OswaldParameters.h"
#include "Text/GameTables.h"

#include <cmath>

namespace Psypher
{
	namespace Parameter = OswaldParameter;

	namespace
	{
		constexpr float Epsilon = 1.1920929e-07f;
		/** The wave's reach across, and how far above it its eruption rises from. */
		constexpr float WaveReach = 50.0f, EruptionRise = 20.0f;
		constexpr int32 EruptionKind = 0x1A8, GriefKind = 0x199;
		/** The drain the eclipse's burst sends back. */
		constexpr int32 EclipseDrain = 6;
		/** The grief's pose by the bounds still to come (none left past the table), and its foot's effect. */
		constexpr std::array<int32, 3> GriefPoses{0x189, 0x188, 0x186};
		constexpr int32 LastGriefPose = 0x184, GriefEffect = 0x183;
		/** How far ahead and above each bound lands. */
		constexpr float GriefAhead = 320.0f, GriefRise = 64.0f;
		/** A shade's swelling: its wave's step a frame (degrees) and size; the first of a trail is a little larger. */
		constexpr float SwellStep = 33.0f, SwellSize = 0.3f, LeaderSwell = 0.1f;
		/** The shade's flight before it turns back; the turn a frame of a shade's homing (degrees). */
		constexpr uint32 ShadeOutward = 40;
		constexpr float ShadeTurn = 5.5f;
		/** The pulser shade's centre: far ahead of Oswald, and above the floor there or above its enemy. */
		constexpr float PulserAhead = 1000.0f, PulserAboveFloor = 500.0f, PulserAboveEnemy = 100.0f;
	}

	bool FGroundWave::FlightEnds(uint32)
	{
		if (Objects == nullptr)
		{
			return false;
		}
		FActorQuery Query;
		Query.Source = this;
		Query.Radius = WaveReach;
		Query.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::OffView | FActorQuery::Status5
			| FActorQuery::Attached | FActorQuery::Status3;
		if (Objects->Query(Query) == nullptr)
		{
			return false;
		}
		const auto& [X, Y] = Body.Motion.Position;
		LaunchAsOwner(EruptionKind, {X, Y - EruptionRise}, {0.0f, -1.0f});
		return true;
	}

	bool FEruption::FlightEnds(uint32)
	{
		Heading = {0.0f, -1.0f};
		return false;
	}

	bool FGrief::FlightEnds(uint32 Level)
	{
		if (Sequence.Steps()[Level] != 0)
		{
			return false;
		}
		if (Sequence.OnEntry(Level, true))
		{
			SetAnimation(0 <= Bounds && Bounds < static_cast<int32>(GriefPoses.size())
				? GriefPoses[static_cast<std::size_t>(Bounds)] : LastGriefPose);
			// Its owner's effect at its foot, drawn under it.
			if (Objects != nullptr && Owner() != nullptr)
			{
				FStageEffect& Effect = Objects->Effects().Make(StageEffectKind::Plain);
				Effect.SetAnimation(OwnerAnimations(), GriefEffect);
				Effect.Place = Body.Motion.Position;
				Effect.Direction = {FacingX, 0.0f};
				Effect.Scale = Owner()->BodyScale();
				Effect.Layer = 1;
				Effect.AttachAtFoot(*this, true, -1);
			}
		}
		if (Sequence.Ages()[1] == static_cast<uint32>(Parameters.Int(Parameter::GriefInterval)) && 0 < Bounds)
		{
			--Bounds;
			const auto& [X, Y] = Body.Motion.Position;
			if (FRefinedShot* Next = LaunchAsOwner(GriefKind, {X + FacingX * GriefAhead, Y - GriefRise}, {FacingX, 0.0f}))
			{
				static_cast<FGrief*>(Next)->SetBounds(Bounds);
			}
		}
		return AnimationEnded();
	}

	void FEclipseBurst::AfterStrike(FHitRecord& Hit)
	{
		FRefinedShot::AfterStrike(Hit);
		FRefinedObject* Drained = Hit.Target;
		if (Drained != nullptr && Drained->AsShot() == nullptr && Drained->AsEnemy() != nullptr && Owner() != nullptr)
		{
			Drained->SendDrain(*Owner(), EclipseDrain, 0);
		}
	}

	bool FGouacheFire::FlightEnds(uint32 Level)
	{
		if (Sequence.Steps()[Level] == 0
			&& static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::FlameBegin))) <= Sequence.Ages()[1])
		{
			Sequence.SetStep(Level, 1);
		}
		return false;
	}

	void FTrailingShade::Lead(int32 Count, bool bInBerserk)
	{
		Children = Count;
		bLeader = true;
		bBerserk = bInBerserk;
	}

	void FTrailingShade::Forget(const FRefinedObject& Gone)
	{
		FHomingShot::Forget(Gone);
		if (Ahead == &Gone)
		{
			Ahead = nullptr;
		}
	}

	void FTrailingShade::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind != ChildKind())
		{
			return;
		}
		Look.Animations = &OwnerAnimations();
		Look.Poses[3] = 0x199;
		Look.Poses[8] = 0x19A;
	}

	void FTrailingShade::ShotLoosed(FRefinedShot& Shot)
	{
		if (Shot.Kind() != ChildKind())
		{
			return;
		}
		auto& Child = static_cast<FTrailingShade&>(Shot);
		Child.Ahead = this;
		Child.Children = Children - 1;
		const FTrailPoint& Point = TrailAt(Parameters.Int(Parameter::PulserChildInterval));
		if (!TakesOnlyKeptPlaces() || Point.bKept)
		{
			Child.Body.Motion.Position = Point.Place;
			Child.Heading = Point.Way;
		}
	}

	void FTrailingShade::VanishStep()
	{
		// It strikes on as it vanishes; a while in, the one ahead of it ends its flight.
		StrikeWith(Record().Attack());
		if (static_cast<uint32>(Parameters.Int(Parameter::PulserChildDelete)) < Sequence.Ages()[0] && Ahead != nullptr)
		{
			Ahead->bEnd = true;
		}
		FHomingShot::VanishStep();
	}

	void FTrailingShade::FollowTrail()
	{
		Trail[static_cast<std::size_t>(TrailNext)] = {true, Body.Motion.Position, Heading};
		TrailNext = (TrailNext + 1) % static_cast<int32>(Trail.size());
		if (Ahead != nullptr)
		{
			const FTrailPoint& Point = Ahead->TrailAt(Parameters.Int(Parameter::PulserChildInterval));
			Body.Motion.Position = Point.Place;
			Heading = Point.Way;
		}
	}

	const FTrailingShade::FTrailPoint& FTrailingShade::TrailAt(int32 FramesBack) const
	{
		const int32 Count = static_cast<int32>(Trail.size());
		if (FramesBack < 0)
		{
			return Trail[0];
		}
		// Back from the next to be kept, or the first kept after it (the fifth looked at whether kept or not).
		int32 Index = ((TrailNext - FramesBack - 1) % Count + Count) % Count;
		for (int32 Look = 0; Look < Count - 1 && !Trail[static_cast<std::size_t>(Index)].bKept; ++Look)
		{
			Index = (Index + 1) % Count;
		}
		return Trail[static_cast<std::size_t>(Index)];
	}

	void FTrailingShade::Swell()
	{
		const uint16 Angle = Simulation::TableAngle(Phase * 0.017453292f);
		const float Wave = Simulation::TableSine(GameQuarterSine(), static_cast<uint16>(Angle + 0x4000));
		Phase += SwellStep;
		if (360.0f < Phase)
		{
			Phase -= 360.0f;
		}
		const float Base = bLeader ? 1.0f + LeaderSwell : 1.0f;
		const float Size = Wave * SwellSize + Base;
		DrawScale = {Size, Size};
	}

	void FTrailingShade::LooseChild(uint32 Age, uint32 Interval)
	{
		if (Children != 0 && !bChildLoosed && Interval <= Age)
		{
			LaunchShot(ChildKind(), Body.Motion.Position, {FacingX, 0.0f});
			bChildLoosed = true;
		}
	}

	bool FTrailingShade::LostAhead() const
	{
		return Ahead == nullptr || Ahead->Action() != ShotAction::Flight;
	}

	void FShade::Forget(const FRefinedObject& Gone)
	{
		FTrailingShade::Forget(Gone);
		if (HomeObject == &Gone)
		{
			HomeObject = nullptr;
		}
	}

	bool FShade::FlightEnds(uint32 Level)
	{
		FollowTrail();
		Swell();
		const auto Next = [this, Level] { Sequence.SetStep(Level, static_cast<uint16>(Sequence.Steps()[Level] + 1)); };
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Its children take their way from the trail at once; the first flies out a while.
			if (Sequence.OnEntry(Level, true) && !bLeader)
			{
				Next();
			}
			if (ShadeOutward < Sequence.Ages()[Level])
			{
				Next();
			}
			break;
		case 1:
			if (!bLeader)
			{
				break;
			}
			if (Sequence.OnEntry(Level, true))
			{
				// It turns about, slowed to a crawl, and gathers speed again on its way back.
				Heading[0] = -Heading[0];
				const float Speed = std::sqrt(VelocityX * VelocityX
					+ Body.Ground.VerticalVelocity * Body.Ground.VerticalVelocity);
				if (Epsilon <= Speed)
				{
					const float Inverse = 1.0f / Speed;
					VelocityX = Inverse * VelocityX;
					Body.Ground.VerticalVelocity = Inverse * Body.Ground.VerticalVelocity;
				}
				else
				{
					VelocityX = 0.0f;
					Body.Ground.VerticalVelocity = 0.0f;
				}
			}
			if (HomeObject != nullptr)
			{
				SteerAt(HomeObject->DamageCentre(), ShadeTurn);
			}
			break;
		default:
			break;
		}
		LooseChild(Sequence.Ages()[Level], static_cast<uint32>(Parameters.Int(Parameter::ShadeChildInterval)));
		return bEnd || (!bLeader && LostAhead());
	}

	FPulserShade::FPulserShade(int32 Kind, FRefinedObject& InOwner, const FShotLook& InLook,
		std::array<float, 2> Place, std::array<float, 2> Direction, int32 InDelay)
		: FTrailingShade(Kind, InOwner, InLook, Place, Direction, InDelay)
	{
		Radius = Parameters.Float(Parameter::PulserRadius);
	}

	void FPulserShade::Circle(const FRefinedObject& Caster, std::span<FRefinedObject* const> Enemies, bool bBehind)
	{
		const auto& [X, Y] = Caster.Body.Motion.Position;
		const float Facing = Caster.Facing();
		Turning = bBehind ? -Facing : Facing;
		if (!bBehind)
		{
			// The highest enemy ahead of him (the first of equals).
			const FRefinedObject* Highest = nullptr;
			for (const FRefinedObject* Enemy : Enemies)
			{
				if (0.0f <= StagePlaces::SideOf(StageLayout(), X, Enemy->Body.Motion.Position[0]) * Facing
					&& (Highest == nullptr || Enemy->Body.Motion.Position[1] < Highest->Body.Motion.Position[1]))
				{
					Highest = Enemy;
				}
			}
			if (Highest != nullptr)
			{
				const std::array<float, 2> At = Highest->DamageCentre();
				Centre = {At[0], At[1] - PulserAboveEnemy};
				return;
			}
		}
		Centre[0] = X + Facing * PulserAhead;
		Centre[1] = FloorHeightAt({Centre[0], Y}) - (bBehind ? PulserAboveEnemy : PulserAboveFloor);
	}

	bool FPulserShade::FlightEnds(uint32 Level)
	{
		FollowTrail();
		Swell();
		if (bEnd)
		{
			return true;
		}
		if (Children != 0)
		{
			LooseChild(Sequence.Ages()[0], static_cast<uint32>(Parameters.Int(Parameter::PulserChildInterval)));
		}
		else if (static_cast<uint32>(Parameters.Int(bBerserk ? Parameter::BPulserTimer : Parameter::PulserTimer))
			< Sequence.Ages()[0])
		{
			return true;
		}
		if (!bLeader)
		{
			return LostAhead();
		}
		Spiral(Level);
		return false;
	}

	void FPulserShade::Spiral(uint32 Level)
	{
		if (Sequence.OnEntry(Level, true) && Objects != nullptr)
		{
			Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, 0);
		}
		Angle = Angle - Parameters.Float(Parameter::PulserTurn) * Turning;
		if (360.0f < Angle)
		{
			Angle -= 360.0f;
		}
		if (Angle < 0.0f)
		{
			Angle += 360.0f;
		}
		Radius = std::fmax(0.0f, Parameters.Float(Parameter::PulserGrowth) + Radius);
		// The centre runs on away from it at its own speed.
		const float Across = Centre[0] - Body.Motion.Position[0], Down = Centre[1] - Body.Motion.Position[1];
		const float Distance = std::sqrt(Across * Across + Down * Down);
		std::array<float, 2> Run{};
		if (Epsilon <= Distance)
		{
			const float Speed = std::sqrt(VelocityX * VelocityX
				+ Body.Ground.VerticalVelocity * Body.Ground.VerticalVelocity);
			const float Share = Speed / Distance;
			Run = {Across * Share, Down * Share};
		}
		Centre = {Run[0] + Centre[0], Run[1] + Centre[1]};
		const std::array<float, 2> Way = Simulation::TableWay(GameQuarterSine(), Angle * 0.017453292f);
		SteerAt({Centre[0] + Radius * Way[0], Centre[1] + Radius * Way[1]}, ShadeTurn);
	}
}
