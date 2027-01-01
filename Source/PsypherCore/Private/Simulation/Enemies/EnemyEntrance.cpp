#include "Simulation/Enemies/RefinedEnemy.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Objects/ActorQuery.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/ObjectMove.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StagePlaces.h"
#include "Simulation/StageCamera.h"
#include "Simulation/StageFloors.h"

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** ENEMY.APPEAR_MOVESPEED_RANDX: the spread of a walk in's pace about its own; ENEMY.PLAYER_WAIT_RANGE: how near
		 * the player comes before an enemy its arrangement holds stops waiting. */
		constexpr std::size_t WalkInSpread = 0x9D6, WaitRange = 0x9D0;
		/** How far ahead a walk in reckons the player's place by her speed, in frames. */
		constexpr float WalkInLookAhead = 60.0f;
		constexpr float Epsilon = 1.1920929e-07f;
		/** The first action of each mode: readied, its entry pose, the walk in, the leap in, the drop in, and two no
		 * placement gives (thrown in, 32). */
		constexpr uint16 FirstActions[] = {ObjectAction::Readied, EnemyAction::EntryPose, EnemyAction::WalkIn,
			EnemyAction::LeapIn, EnemyAction::DropIn, EnemyAction::ThrownIn, 0x20};
		/** A walk in's pace and its slowing; a leap in's frames, gravity and drag; a drop in's speed and rate. */
		constexpr float WalkInPace = 16.0f, WalkInSlowing = 0.7f;
		constexpr uint32 LeapFrames = 15;
		constexpr float LeapPull = 0.7f, LeapDrag = 0.3f, DropSpeed = 30.0f, DropAnimationRate = 1.5f;
	}

	FActorEntranceTraits FRefinedEnemy::EntranceTraits()
	{
		// Its height is its class's answer to the entry pose's request, which the object's traits ask first.
		FActorEntranceTraits Traits = FRefinedObject::EntranceTraits();
		Traits.EntryHeight = Height;
		return Traits;
	}

	uint16 FRefinedEnemy::ComeIn()
	{
		// Its mode falls back for want of its poses: a leap in to a walk in, a walk in or a drop to readied (then it
		// stands at its destination).
		int32 Mode = Entrance.Mode;
		const auto Lacks = [this](int32 Request) { return MapAnimation(Request) < 0; };
		bool bFellBack = false;
		if (Mode == 3 && Lacks(10016))
		{
			Mode = 2;
		}
		if (Mode == 5)
		{
			bFellBack = Lacks(10021);
		}
		else if (Mode == 4)
		{
			bFellBack = Lacks(10019);
		}
		else if (Mode == 2)
		{
			bFellBack = Lacks(10004);
		}
		if (bFellBack)
		{
			Mode = 0;
			Body.Motion.Position = Entrance.Destination;
		}

		// Standing still, it and its destination are set on the floors under them: readied, by its entry pose or
		// walking in, both lifted to its height (a floater: neither); leaping in, its destination; by a later mode,
		// both.
		const bool bFloats = Floats();
		bool bBodyOnFloor = false, bPointOnFloor = false;
		const float Speed = VelocityX * VelocityX + Body.Ground.VerticalVelocity * Body.Ground.VerticalVelocity;
		if ((ObjectType & ~0x10) != 5 && Speed < Epsilon && !bEntersInTheAir)
		{
			switch (Mode)
			{
			case 0:
			case 1:
			case 2:
				bBodyOnFloor = bPointOnFloor = !bFloats;
				break;
			case 3:
				bPointOnFloor = true;
				break;
			case 4:
			case 5:
				break;
			default:
				bBodyOnFloor = bPointOnFloor = true;
				break;
			}
		}
		const FStageCameraLayout* Stage = StageLayout();
		const bool bSettles = ObjectType != 15 && !(ObjectType == 14 && (Variant == 0 || Variant == 3))
			&& !(EncounterRank == EBossRank::Round && Objects != nullptr && Objects->AgainstLastDragon());
		if (bSettles && Stage != nullptr && Stage->Floors)
		{
			const float Raised = bFloats ? Height : 0.0f;
			const auto& Place = Body.Motion.Position;
			const float X = StagePlaces::WrapX(Stage, Place[0]);
			const std::array<float, 2> Under = Stage->Floors->NearestFloorPlace(X, Place[1], Stage->Bounds.Bottom);
			Body.Motion.Position = {Under[0], bBodyOnFloor ? Under[1] - Raised : Place[1]};
			std::array<float, 2>& Destination = Entrance.Destination;
			const float PointX = NearerX(Body.Motion.Position[0], StagePlaces::WrapX(Stage, Destination[0]));
			const std::array<float, 2> PointUnder = Stage->Floors->NearestFloorPlace(PointX, Destination[1],
				Stage->Bounds.Bottom);
			Destination = {PointUnder[0], bPointOnFloor ? PointUnder[1] - Raised : Destination[1]};
		}
		Body.Motion.Previous = Body.Motion.Position;
		return Mode < static_cast<int32>(std::size(FirstActions)) ? FirstActions[Mode] : ObjectAction::Readied;
	}

	void FRefinedEnemy::EnterFromViewEdge(float Side, int32 Mode)
	{
		Entrance.Mode = Mode;
		if (Objects == nullptr)
		{
			return;
		}
		const FStageCameraTask& Camera = Objects->Camera();
		const float Width = ScaledWidth();
		// The way it faces: the side's, or either by a draw.
		float Way = Side <= 0.0f ? -1.0f : 1.0f;
		if (Side == 0.0f)
		{
			Way = Random.Next() % 100u < 50u ? -1.0f : 1.0f;
		}
		FacingX = Way;
		const float Edge = Way < 0.0f ? Camera.Right() : Camera.Left();
		float StartX = Edge, StartY = 0.0f;
		std::array<float, 2> To{};
		switch (Mode)
		{
		case 0:
		case 1:
		case 6:
			return;
		case 2:
		case 3:
		{
			// Three of its widths beyond the edge, to one inside it; each on the floor under it (the destination's from
			// the camera's height, the start's from there), then each up to 150 further at random.
			const float Across = Way * Width;
			StartX = Edge + Across * -3.0f;
			To[0] = Across * 4.0f + StartX;
			To[1] = FloorHeightAt({To[0], Camera.Pose().Y});
			StartY = FloorHeightAt({StartX, To[1]});
			if (Mode == 3)
			{
				// Leaping in, it starts 400 higher.
				StartY = StartY + -400.0f;
			}
			else
			{
				const float Raised = Floats() ? Height : 0.0f;
				StartY = StartY - Raised;
				To[1] = To[1] - Raised;
			}
			StartX = StartX - Combat::RandomBetween(Random, 0.0f, 150.0f) * Way;
			To[0] = Combat::RandomBetween(Random, 0.0f, 150.0f) * Way + To[0];
			break;
		}
		case 4:
		case 5:
		{
			// Dropped in from 300 above the view's top, a width and up to 150 more inside the edge.
			const float Inside = Way * Width + Edge;
			StartY = Camera.Top() + -300.0f;
			StartX = Combat::RandomBetween(Random, 0.0f, 150.0f) * Way + Inside;
			break;
		}
		default:
			break;
		}
		Entrance.Destination = To;
		Body.Motion.Position = {StagePlaces::WrapX(StageLayout(), StartX), StartY};
		Body.Motion.Previous = Body.Motion.Position;
	}

	void FRefinedEnemy::EndEntrance()
	{
		if (0 <= Entrance.NextAction)
		{
			Request(static_cast<uint16>(Entrance.NextAction));
			return;
		}
		EntranceEnded();
	}

	void FRefinedEnemy::EntranceEnded()
	{
		if (bWaitsForPlayer)
		{
			Request(EnemyAction::WaitForPlayer);
			return;
		}
		EndAction(0);
	}

	void FRefinedEnemy::WaitForPlayerAction()
	{
		constexpr uint32 Level = 1;
		if (Sequence.OnEntry(0, true))
		{
			ChangeAnimation(10000);
		}
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			// Facing the nearest body hostile to it (turning first), it waits while that stands beyond its range; struck,
			// it waits no longer.
			FActorQuery Query;
			Query.Source = this;
			Query.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::OffView | FActorQuery::Status5
				| FActorQuery::Attached | FActorQuery::Status3;
			const FRefinedObject* Nearest = Objects != nullptr ? Objects->Query(Query) : nullptr;
			if (Nearest == nullptr)
			{
				return;
			}
			constexpr uint32 StruckContact = 1u << 25;
			if ((Body.Motion.ContactFlags & StruckContact) == 0)
			{
				if (NotFacing(Nearest))
				{
					Sequence.SetStep(Level, 1);
					return;
				}
				const float AcrossGap = Body.Motion.Position[0] - Nearest->Body.Motion.Position[0];
				const float DownGap = Body.Motion.Position[1] - Nearest->Body.Motion.Position[1];
				const float Range = Parameters.Float(WaitRange);
				if (Range * Range <= AcrossGap * AcrossGap + DownGap * DownGap)
				{
					return;
				}
			}
			Sequence.SetStep(Level, 2);
			return;
		}
		case 1:
			if (TurnStep(Level + 1))
			{
				Sequence.SetStep(Level, 0);
			}
			return;
		case 2:
			EndAction(0);
			return;
		default:
			return;
		}
	}

	void FRefinedEnemy::EntryPoseAction()
	{
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		// Its entry pose played until it ends or loops (none mapped: in at once).
		const int32 Pose = MapAnimation(10063);
		if (0 <= Pose && (Pose < 10000 || MapAnimation(Pose) != -1))
		{
			if (Sequence.OnEntry(2, true))
			{
				ChangeAnimation(Pose);
			}
			if (!AnimationEnded() && !BodySprite.MainTrackTurnedBack())
			{
				return;
			}
		}
		EndEntrance();
	}

	void FRefinedEnemy::WalkInAction()
	{
		constexpr uint32 Level = 1;
		if (Sequence.Steps()[Level] == 1)
		{
			EndEntrance();
			return;
		}
		if (Sequence.Steps()[Level] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(Level, true))
		{
			// Walked (or run) to its destination at a pace drawn about its own, gained at once.
			const float Spread = Parameters.Float(WalkInSpread);
			const float Pace = Combat::RandomBetween(Random, -Spread, Spread) + WalkInPace;
			FMoveOrder Order;
			Order.bFollows = false;
			Order.Point = Entrance.Destination;
			Order.Walk = {Pace, Pace, WalkInSlowing};
			Order.Run = {Pace, Pace, WalkInSlowing};
			if (!SetUpMove(Order))
			{
				Sequence.SetStep(Level, 1);
			}
		}
		// Brought in by its arrangement, it has arrived once the player, reckoned a second ahead by her speed, is no longer
		// ahead of it.
		const FRefinedObject* Player = Objects != nullptr ? Objects->Player() : nullptr;
		if (TakesPart() && Arrangement != nullptr && Player != nullptr)
		{
			const float Ahead = Player->Velocity()[0] * WalkInLookAhead + Player->Body.Motion.Position[0];
			const float Side = SideOf(Body.Motion.Position[0], Ahead);
			const bool bAhead = (0.0f < FacingX && 0.0f < Side) || (FacingX < 0.0f && Side < 0.0f);
			if (!bAhead)
			{
				bMoveArrived = true;
			}
		}
		if (WalkStep(Level + 1))
		{
			Sequence.SetStep(Level, 1);
		}
	}

	void FRefinedEnemy::LeapInAction()
	{
		constexpr uint32 Level = 1;
		ObjectFlags[0] |= Object::OwnMotion | Object::Sixteen;
		if (Sequence.Steps()[Level] != 0)
		{
			return;
		}
		// Sent to its destination in fifteen frames, falling and landing, dragged a little.
		if (Sequence.OnEntry(Level, true))
		{
			SetVelocity(LeapSpeedInFrames(LeapPull, Body.Motion.Position, Entrance.Destination, LeapFrames));
		}
		if (FallToLanding(Level + 1, MapAnimation(10019), MapAnimation(10020)))
		{
			EndEntrance();
		}
		Drag = LeapDrag;
	}

	void FRefinedEnemy::ThrownInAction()
	{
		if (bThrownThroughMovingFloors)
		{
			ObjectFlags[0] |= Object::PassesMovingFloors;
		}
		ObjectFlags[0] &= ~Object::Floating;
		ObjectFlags[0] |= Object::OwnMotion | Object::Sixteen;
		// Its down's phases, then its getting up.
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (DownPhases(1))
			{
				Sequence.SetStep(1, 1);
			}
			return;
		case 1:
			if (GetUpStep(2))
			{
				EndEntrance();
			}
			return;
		default:
			return;
		}
	}

	void FRefinedEnemy::DropInAction()
	{
		constexpr uint32 Level = 1;
		ObjectFlags[0] |= Object::OwnMotion | Object::Sixteen;
		if (Sequence.Steps()[Level] != 0)
		{
			return;
		}
		// Thrown down from above, its fall played fast, landing.
		if (Sequence.OnEntry(Level, true))
		{
			Body.Ground.VerticalVelocity = DropSpeed;
		}
		AnimationRate = DropAnimationRate;
		if (FallToLanding(Level + 1, MapAnimation(10019), MapAnimation(10020)))
		{
			EndEntrance();
		}
	}
}
