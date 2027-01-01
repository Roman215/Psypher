#include "Simulation/Objects/RefinedObjects.h"

#include "Simulation/Items/RewardChest.h"
#include "Simulation/LibrarySort.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/ObjectGroups.h"
#include "Simulation/Objects/StagePlaces.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Props/RestaurantBell.h"
#include "Simulation/Props/StagePiece.h"
#include "Simulation/StageCamera.h"

#include <cmath>

namespace Psypher
{
	namespace
	{
		/** The square of the distance between two places, as a query measures it. */
		float SquaredDistance(std::array<float, 2> From, std::array<float, 2> To, EQueryDistance Measure)
		{
			switch (Measure)
			{
			case EQueryDistance::Straight:
				return (From[0] - To[0]) * (From[0] - To[0]) + (From[1] - To[1]) * (From[1] - To[1]);
			case EQueryDistance::Down:
			{
				const float Down = std::fabs(From[1] - To[1]);
				return Down * Down;
			}
			case EQueryDistance::Across:
			default:
			{
				const float Across = std::fabs(From[0] - To[0]);
				return Across * Across;
			}
			}
		}

		float HitPointShare(const FRefinedObject& Body)
		{
			return Body.HitPointShare();
		}
	}

	bool FRefinedObjects::Matches(const FRefinedObject& Body, const FActorQuery& Query, float& Squared) const
	{
		const FRefinedObject* Source = Query.Source;
		if (&Body == Source || (Query.Type != -1 && Query.Type != Body.ObjectType)
			|| (0 <= Query.Variant && Query.Variant != Body.Variant))
		{
			return false;
		}
		const auto Checked = [&Query](uint32 Admit) { return (Query.Admits & Admit) == 0; };
		if ((Checked(FActorQuery::Hidden) && (Body.ObjectFlags[0] & ObjectFlags::Object::OutOfSight) != 0)
			|| (Checked(FActorQuery::Dead) && Body.HitPoints == 0)
			|| (Checked(FActorQuery::Owned) && (Body.AsShot() != nullptr || &Body.StrikesFor() != &Body))
			|| (Checked(FActorQuery::Airborne) && !Body.Grounded())
			|| (Checked(FActorQuery::Down) && Body.Action() == ObjectAction::Down))
		{
			return false;
		}
		if (Checked(FActorQuery::OffView) && (Body.Body.Motion.ContactFlags & ObjectFlags::Contact::OutOfView) != 0)
		{
			return false;
		}
		// Statuses 3 and 5 and the attached tasks that hold a body are not kept by the port's objects yet: no body is
		// under them. A body whose task has ended is never taken.
		if (Body.Ended())
		{
			return false;
		}
		if (Query.Action != -1)
		{
			const bool bSame = Body.Action() == static_cast<uint16>(Query.Action);
			if (Checked(FActorQuery::NotAction) ? !bSame : bSame)
			{
				return false;
			}
		}
		if (Query.Level != -1 && Body.StatusLevel != Query.Level)
		{
			return false;
		}
		// The distance from the point (or the source's place), the body's place the nearer way round a looping stage.
		std::optional<std::array<float, 2>> From = Query.Point;
		if (!From && Source != nullptr)
		{
			From = Source->Body.Motion.Position;
		}
		if (From)
		{
			std::array<float, 2> Place = Body.SoughtAt();
			Place[0] = StagePlaces::NearerX(&Layout, (*From)[0], Place[0]);
			Squared = SquaredDistance(*From, Place, Query.Distance);
			if (Query.Radius < 100000.0f && Query.Radius * Query.Radius <= Squared)
			{
				return false;
			}
		}
		switch (Query.Side)
		{
		case EQuerySide::Any:
			break;
		case EQuerySide::Hostile:
			if (Source != nullptr && !ObjectGroups::Hostile(Source->Group, Body.Group))
			{
				return false;
			}
			break;
		case EQuerySide::Friendly:
			if (Source != nullptr && !ObjectGroups::Friendly(Source->Group, Body.Group))
			{
				return false;
			}
			break;
		case EQuerySide::Players:
			if (Body.Group != 1)
			{
				return false;
			}
			break;
		case EQuerySide::Enemies:
			if (Body.Group != 0)
			{
				return false;
			}
			break;
		}
		if (Source == nullptr || Query.Facing == EQueryFacing::Either)
		{
			return true;
		}
		// Ahead of the source: on the side it faces.
		const float Side = StagePlaces::SideOf(&Layout, Source->Body.Motion.Position[0], Body.Body.Motion.Position[0]);
		const bool bAhead = (0.0f < Source->FacingX && 0.0f < Side) || (Source->FacingX < 0.0f && Side < 0.0f);
		return Query.Facing == EQueryFacing::Ahead ? bAhead : !bAhead;
	}

	FRefinedObject* FRefinedObjects::Query(const FActorQuery& Query, std::vector<FRefinedObject*>* Found) const
	{
		if (Found != nullptr)
		{
			Found->clear();
		}
		struct FListed
		{
			FRefinedObject* Body;
			float Squared;
		};
		std::vector<FListed> Listed;
		FRefinedObject* Named = nullptr;
		float Best = Query.Order == EQueryOrder::Farthest ? -1.0e10f : 1.0e10f;
		float LeastShare = 100000.0f;
		for (FRefinedObject* Body : List)
		{
			float Squared = 0.0f;
			if (!Matches(*Body, Query, Squared))
			{
				continue;
			}
			if (Found != nullptr)
			{
				Listed.push_back({Body, Squared});
			}
			// The last of equal distances is named; of equal shares, the first.
			switch (Query.Order)
			{
			case EQueryOrder::Nearest:
				if (Squared <= Best)
				{
					Best = Squared;
					Named = Body;
				}
				break;
			case EQueryOrder::Farthest:
				if (Best <= Squared)
				{
					Best = Squared;
					Named = Body;
				}
				break;
			case EQueryOrder::MostHurt:
				if (const float Share = HitPointShare(*Body); Share < LeastShare)
				{
					LeastShare = Share;
					Named = Body;
				}
				break;
			}
		}
		if (Found == nullptr)
		{
			return Named;
		}
		// The list in the query's order, sorted as the library sorts.
		const auto Compare = [&Query](const FListed& A, const FListed& B)
		{
			float First = A.Squared, Second = B.Squared;
			switch (Query.Order)
			{
			case EQueryOrder::Farthest:
				std::swap(First, Second);
				break;
			case EQueryOrder::MostHurt:
				First = HitPointShare(*B.Body);
				Second = HitPointShare(*A.Body);
				if (Query.bMostHurtFirst)
				{
					std::swap(First, Second);
				}
				break;
			case EQueryOrder::Nearest:
				break;
			}
			return static_cast<int>(Second < First) - static_cast<int>(First < Second);
		};
		Simulation::SortAsLibrary(std::span{Listed}, Compare, Simulation::ELibrarySort::Sequence);
		for (const FListed& Entry : Listed)
		{
			Found->push_back(Entry.Body);
		}
		return Named;
	}

	FRefinedObject* FRefinedObjects::NearestToTurnTo(const FRefinedPlayer& StagePlayer) const
	{
		constexpr std::size_t OpenDistance = 0xCB;
		constexpr float MostDown = 200.0f, PieceReach = 225.0f;
		FActorQuery Query;
		Query.Source = &StagePlayer;
		Query.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::OffView | FActorQuery::Status5
			| FActorQuery::Attached | FActorQuery::Status3 | FActorQuery::Hidden;
		FRefinedObject* Nearest = nullptr;
		float Best = 1.0e10f;
		for (FRefinedObject* Body : List)
		{
			const bool bPiece = Body->ObjectType == FStagePiece::Type;
			Query.Radius = bPiece ? PieceReach : Registry.Float(OpenDistance);
			const bool bTurnsTo = Body->ObjectType == FRewardChest::Type ? !static_cast<const FRewardChest*>(Body)->StoodOpen()
				: bPiece ? static_cast<const FStagePiece*>(Body)->Message().has_value()
				: Body->ObjectType == FRestaurantBell::Type && !static_cast<const FRestaurantBell*>(Body)->Answered()
					&& std::fabs(Body->Body.Motion.Position[1] - StagePlayer.Body.Motion.Position[1]) <= MostDown;
			float Squared = 0.0f;
			if (bTurnsTo && Matches(*Body, Query, Squared) && Squared <= Best)
			{
				Best = Squared;
				Nearest = Body;
			}
		}
		return Nearest;
	}

	int32 FRefinedObjects::Count(int32 Type, int32 Variant) const
	{
		FActorQuery Query;
		Query.Type = Type;
		Query.Variant = Variant;
		Query.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::OffView | FActorQuery::Status5
			| FActorQuery::Attached | FActorQuery::Status3;
		int32 Counted = 0;
		for (const FRefinedObject* Body : List)
		{
			float Squared = 0.0f;
			Counted += Matches(*Body, Query, Squared) ? 1 : 0;
		}
		return Counted;
	}
}
