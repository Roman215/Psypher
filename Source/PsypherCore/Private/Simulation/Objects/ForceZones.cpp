#include "Simulation/Objects/RefinedObjects.h"

#include "Simulation/Objects/ObjectGroups.h"

#include <cmath>

namespace Psypher
{
	namespace
	{
		constexpr float Least = 1.1920929e-07f;
		/** A held body is not moved; a moved one is marked. */
		constexpr uint32 HeldFlag = 1u << 14, ForcedFlag = 1u << 13;

		/** Neither box empty, and neither inside the other nor meeting it. */
		bool Apart(const FStrikeBox& A, const FStrikeBox& B)
		{
			if (A.Empty() || B.Empty())
			{
				return true;
			}
			const bool bANotInB = A.X0 < B.X0 || B.X1 < A.X1 || A.Y0 < B.Y0 || B.Y1 < A.Y1;
			const bool bBNotInA = B.X0 < A.X0 || A.X1 < B.X1 || B.Y0 < A.Y0 || A.Y1 < B.Y1;
			FStrikeBox Shared;
			return bANotInB && bBNotInA && !FStrikeBox::Overlap(A, B, Shared);
		}
	}

	std::array<float, 2> FRefinedObjects::ZoneForce(const FForceZone& Zone, const FRefinedObject& Body) const
	{
		if (Zone.Kind == FForceZone::EKind::AlongWay)
		{
			const float Length = std::sqrt(Zone.Point[0] * Zone.Point[0] + Zone.Point[1] * Zone.Point[1]);
			if (Length < Least)
			{
				return {};
			}
			const float Share = Zone.Power / Length;
			return {Zone.Point[0] * Share, Zone.Point[1] * Share};
		}
		// The way to its point (the nearer copy round a looping stage), made a unit.
		const std::array<float, 2> Way = Body.UnitWayTo(Zone.Point);
		const float Length = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
		std::array<float, 2> Force{};
		if (Least <= Length)
		{
			const float Share = Zone.Power / Length;
			Force = {Share * Way[0], Share * Way[1]};
		}
		constexpr uint32 Unbounded = 1u << 0;
		if ((Body.ObjectFlags[0] & Unbounded) != 0 || Body.Grounded())
		{
			Force[1] = 0.0f;
		}
		return Force;
	}

	FForceZone& FRefinedObjects::AddForceZone(const FForceZone& Zone)
	{
		FForceZone Registered = Zone;
		if (Zone.Owner != nullptr)
		{
			Registered.Group = Zone.Owner->Group;
			for (FForceZone& Kept : Zones)
			{
				if (Kept.Owner == Zone.Owner)
				{
					Kept = Registered;
					return Kept;
				}
			}
		}
		return Zones.emplace_back(Registered);
	}

	void FRefinedObjects::Shine(const FStrikeBox& Light)
	{
		Lights.push_back(Light);
	}

	void FRefinedObjects::ShineOnShields()
	{
		for (std::size_t Index = 0; Index < List.size() && !Lights.empty(); ++Index)
		{
			FRefinedObject& Body = *List[Index];
			if (Body.bTaskEnded || !Body.IsEnemy() || !Body.CarriesShield())
			{
				continue;
			}
			for (const FStrikeBox& Light : Lights)
			{
				if (Body.BodyMeetsBox(Light))
				{
					Body.LightMet();
				}
			}
		}
		Lights.clear();
	}

	void FRefinedObjects::ApplyForceZones()
	{
		if (Zones.empty())
		{
			return;
		}
		for (FRefinedObject* Body : List)
		{
			if (Body->bTaskEnded || Body->WeightClass() == 0 || (Body->ObjectFlags[1] & HeldFlag) != 0)
			{
				continue;
			}
			FStrikeBox Reach = Body->PushBox();
			Reach.X1 = Reach.X1 + 30.0f;
			Reach.X0 = Reach.X0 + -30.0f;
			std::array<float, 2> Sum{};
			const FForceZone* Last = nullptr;
			for (const FForceZone& Zone : Zones)
			{
				if (Zone.Owner == Body)
				{
					continue;
				}
				if (Zone.Owner != nullptr && Zone.Owner->IsPlayer())
				{
					// A player's zone leaves the dead alone, and the bodies touching her.
					if (Body->HitPoints == 0 || !Apart(Reach, Zone.Owner->PushBox()))
					{
						continue;
					}
				}
				if (Zone.bHostileOnly && Zone.Group != -1 && !ObjectGroups::Hostile(Body->SideStruck(), Zone.Group, false))
				{
					continue;
				}
				if (!Zone.Area.Empty() && !Body->BodyMeetsBox(Zone.Area))
				{
					continue;
				}
				const std::array<float, 2> Force = ZoneForce(Zone, *Body);
				// Drawn within its reach of the point, the zone's owner is told.
				if (Zone.Kind == FForceZone::EKind::TowardPoint && Zone.Owner != nullptr)
				{
					const auto& Place = Body->Body.Motion.Position;
					const float Across = Body->NearerX(Place[0], Zone.Point[0]) - Place[0];
					const float Down = Zone.Point[1] - Place[1];
					if (std::sqrt(Across * Across + Down * Down) <= Zone.Reach)
					{
						Zone.Owner->ZoneReached(Zone, *Body);
					}
				}
				if (Least <= Force[1] * Force[1] + Force[0] * Force[0])
				{
					Sum[0] = Sum[0] + Force[0];
					Sum[1] = Sum[1] + Force[1];
					Last = &Zone;
				}
			}
			if (Least <= Sum[1] * Sum[1] + Sum[0] * Sum[0])
			{
				Body->ZonePush = Sum;
				Body->ZoneMover = Last != nullptr ? Last->Owner : nullptr;
				if (Last != nullptr)
				{
					Body->bZoneDrewToPoint = Last->Kind == FForceZone::EKind::TowardPoint;
					Body->ZonePoint = Last->Point;
				}
				Body->ObjectFlags[1] |= ForcedFlag;
			}
		}
		Zones.clear();
	}
}
