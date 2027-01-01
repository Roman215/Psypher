#include "Simulation/Objects/RefinedObject.h"

#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Math/Approach.h"
#include "Simulation/Objects/StagePlaces.h"
#include "Simulation/Sprites/PosedBox.h"
#include "Simulation/StageCamera.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	using StagePlaces::EMeasure;
	using Simulation::Approach;

	namespace
	{
		constexpr float Epsilon = 1.1920929e-07f;

		/** A vector scaled to a length, or none when it has none. */
		std::array<float, 2> Scaled(const std::array<float, 2>& Vector, float Length)
		{
			const float Own = std::sqrt(Vector[0] * Vector[0] + Vector[1] * Vector[1]);
			if (Own < Epsilon)
			{
				return {0.0f, 0.0f};
			}
			const float Scale = Length / Own;
			return {Vector[0] * Scale, Vector[1] * Scale};
		}

		/** Whether a body facing one way has a place ahead of it. */
		bool Ahead(float Facing, float Side)
		{
			return (0.0f < Facing && 0.0f < Side) || (Facing < 0.0f && Side < 0.0f);
		}
	}

	const FStageCameraLayout* FRefinedObject::StageLayout() const
	{
		return Objects != nullptr ? &Objects->Stage() : nullptr;
	}

	float FRefinedObject::NearerX(float From, float X) const
	{
		return StagePlaces::NearerX(StageLayout(), From, X);
	}

	float FRefinedObject::SideOf(float X, float OtherX) const
	{
		return StagePlaces::SideOf(StageLayout(), X, OtherX);
	}

	bool FRefinedObject::WithinReach(std::array<float, 2> Point, bool bStraight) const
	{
		if ((ObjectFlags[0] & Object::NoPush) == 0 && (Body.Motion.ContactFlags & Contact::PushedToward) != 0)
		{
			return true;
		}
		const auto& Own = Body.Motion.Position;
		const float Width = MoveWidth();
		return StagePlaces::DistanceSquared(Own, {NearerX(Own[0], Point[0]), Point[1]},
			bStraight ? StagePlaces::EMeasure::Straight : StagePlaces::EMeasure::Across) < Width * Width;
	}

	bool FRefinedObject::LiesAhead(float X) const
	{
		const float Side = SideOf(Body.Motion.Position[0], X);
		return (0.0f < FacingX && 0.0f < Side) || (FacingX < 0.0f && Side < 0.0f);
	}

	float FRefinedObject::DistanceTo(const FRefinedObject& Other) const
	{
		const auto [X, Y] = Body.Motion.Position;
		const float Across = X - NearerX(X, Other.Body.Motion.Position[0]), Down = Y - Other.Body.Motion.Position[1];
		return std::sqrt(Across * Across + Down * Down);
	}

	float FRefinedObject::DistanceAcross(const FRefinedObject& Other, bool bLessWidths) const
	{
		const float Apart = std::fabs(Body.Motion.Position[0] - NearerX(Body.Motion.Position[0], Other.Body.Motion.Position[0]));
		return bLessWidths ? std::max(0.0f, Apart + ScaledWidth() * -0.5f + Other.ScaledWidth() * -0.5f) : Apart;
	}

	float FRefinedObject::DistanceDown(const FRefinedObject& Other, bool bLessWidths) const
	{
		const float Apart = std::fabs(Body.Motion.Position[1] - Other.Body.Motion.Position[1]);
		return bLessWidths ? std::max(0.0f, Apart + ScaledWidth() * -0.5f + Other.ScaledWidth() * -0.5f) : Apart;
	}

	std::array<float, 2> FRefinedObject::UnitWayTo(std::array<float, 2> Point) const
	{
		const auto& Place = Body.Motion.Position;
		const float Across = NearerX(Place[0], Point[0]) - Place[0];
		const float Down = Point[1] - Place[1];
		const float Distance = std::sqrt(Across * Across + Down * Down);
		if (Distance < 1.1920929e-07f)
		{
			return {};
		}
		const float Inverse = 1.0f / Distance;
		return {Across * Inverse, Down * Inverse};
	}

	bool FRefinedObject::BodyMeetsBox(const FStrikeBox& Box) const
	{
		if (Box.Empty())
		{
			return false;
		}
		const FStrikeBox Mine = Boxes().Kinds[StrikeKind::Body].At(Body.Motion.Position[0], Body.Motion.Position[1]);
		const auto Meets = [&Mine](const FStrikeBox& Other)
		{
			return !(Other.X1 < Mine.X0 || Mine.X1 < Other.X0 || Other.Y1 < Mine.Y0 || Mine.Y1 < Other.Y0);
		};
		if (Meets(Box))
		{
			return true;
		}
		// On a looping stage, the box a lap over.
		const FStageCameraLayout* Stage = StageLayout();
		if (Stage == nullptr || !Stage->Loop)
		{
			return false;
		}
		const float Width = Stage->StageWidth;
		if (0.0f <= Box.X0 && Box.X1 <= Width)
		{
			return false;
		}
		const float Lap = 0.0f <= Box.X0 ? Width : -Width;
		FStrikeBox Over = Box;
		Over.X0 -= Lap;
		Over.X1 -= Lap;
		return Meets(Over);
	}

	float FRefinedObject::BodyWidth() const
	{
		const FCharacterCombat* Row = FindCharacterCombat(ObjectType, Variant);
		return Row != nullptr ? Row->Width() : 100.0f;
	}

	std::array<float, 2> FRefinedObject::MoveTargetPoint(float Distance, const FRefinedObject& Target, bool bExact,
		float Height) const
	{
		const auto& Own = Body.Motion.Position;
		const auto& Theirs = Target.Body.Motion.Position;
		// The direction from the target to this body, across only.
		const float Across = NearerX(Theirs[0], Own[0]) - Theirs[0];
		const float Down = Own[1] - Theirs[1];
		const float Length = std::sqrt(Across * Across + Down * Down);
		const float Direction = Epsilon <= Length ? Across * (1.0f / Length) : 0.0f;
		const float DirectionLength = std::sqrt(Direction * Direction + 0.0f);
		std::array<float, 2> Offset{0.0f, 0.0f};
		if (Epsilon <= DirectionLength)
		{
			if (!bExact)
			{
				Distance = Target.ScaledWidth() + ScaledWidth() + Distance;
			}
			const float Scale = Distance / DirectionLength;
			Offset = {Direction * Scale, Scale * 0.0f};
		}
		std::array<float, 2> Point{NearerX(Own[0], Theirs[0]) + Offset[0], Theirs[1] + Offset[1]};
		// A floater heads for its height above the floor under the point, when the point lies nearer it than that.
		const FStageCameraLayout* Stage = StageLayout();
		if (0.0f < Height && Stage != nullptr && Stage->Floors)
		{
			const float Floor = Stage->Floors->HeightAt(Point[0], Point[1]);
			if (StagePlaces::Distance(Point, {Point[0], Floor}, EMeasure::Down) < Height)
			{
				Point[1] = Floor - Height;
			}
		}
		return Point;
	}

	bool FRefinedObject::SetUpMove(const FMoveOrder& Order)
	{
		bMoveArrived = false;
		uint32& Contacts = Body.Motion.ContactFlags;
		Contacts &= ~(Contact::MovingAway | Contact::Running);
		const auto& Own = Body.Motion.Position;
		if (!Order.bFollows)
		{
			MovePoint = {Order.Point[0], Order.Point[1] - Order.Height};
		}
		else if (Order.Target == nullptr)
		{
			MovePoint = Own;
		}
		else
		{
			MovePoint = MoveTargetPoint(Order.Distance, *Order.Target, (Order.Flags & FMoveOrder::Exact) != 0,
				Order.Height);
		}
		const EMeasure Measure = (ObjectFlags[0] & Object::Floating) != 0 ? EMeasure::Straight : EMeasure::Across;
		const float Left = StagePlaces::Distance(Own, {NearerX(Own[0], MovePoint[0]), MovePoint[1]}, Measure);
		// Already within its width of the point: no move.
		if (Left <= MoveWidth())
		{
			return false;
		}
		if (Order.RunFrom <= Left)
		{
			Contacts |= Contact::Running;
		}
		if (Order.Target != nullptr)
		{
			// The point lies away from the object it watches: it steps back.
			const bool bFacesTarget = Ahead(FacingX, SideOf(Own[0], Order.Target->Body.Motion.Position[0]));
			const bool bPointAhead = Ahead(FacingX, SideOf(Own[0], MovePoint[0]));
			if (bFacesTarget != bPointAhead)
			{
				Contacts |= Contact::MovingAway;
			}
		}
		Move = Order;
		// The speeds the order leaves to the class.
		const FMoveSpeeds Walk = WalkSpeeds(), Run = RunSpeeds();
		const auto Fill = [](float& Value, float Class)
		{
			if (Value == FMoveOrder::ClassSpeed)
			{
				Value = Class;
			}
		};
		Fill(Move.Walk.Speed, Walk.Speed);
		Fill(Move.Walk.Acceleration, Walk.Acceleration);
		Fill(Move.Walk.Deceleration, Walk.Deceleration);
		Fill(Move.Run.Speed, Run.Speed);
		Fill(Move.Run.Acceleration, Run.Acceleration);
		Fill(Move.Run.Deceleration, Run.Deceleration);
		return true;
	}

	bool FRefinedObject::StartMove(const FMoveOrder& Order)
	{
		if (!SetUpMove(Order))
		{
			return false;
		}
		Request(ObjectAction::Walk);
		return true;
	}

	bool FRefinedObject::WalkStep(uint32 Level)
	{
		std::array<int32, MovePose::Count> Poses;
		for (std::size_t Index = 0; Index < Poses.size(); ++Index)
		{
			Poses[Index] = MapAnimation(Move.Poses[Index]);
		}
		const uint32 Contacts = Body.Motion.ContactFlags;
		const bool bBack = Poses[MovePose::Back] >= 0 && (Contacts & Contact::MovingAway) != 0
			&& (Move.Flags & FMoveOrder::NeverStepsBack) == 0;
		const bool bRun = Poses[MovePose::Run] >= 0 && !bBack && (Contacts & Contact::Running) != 0
			&& (Move.Flags & FMoveOrder::NeverRuns) == 0;
		// A class that moves by its pose walks and steps back as far as its pose carries it; it runs as any does.
		const bool bByPose = (Contacts & Contact::MovesByPose) != 0 && !bRun;
		const bool bFloating = (ObjectFlags[0] & Object::Floating) != 0;
		const EMeasure Measure = bFloating ? EMeasure::Straight : EMeasure::Across;
		const auto& Own = Body.Motion.Position;
		float Left = StagePlaces::Distance(Own, {NearerX(Own[0], MovePoint[0]), MovePoint[1]}, Measure);
		float Side = SideOf(Own[0], MovePoint[0]);
		const FRefinedObject* Target = Move.Target;
		if (Target != nullptr && Move.bFollows)
		{
			// Keep up with the target: its point anew, and the gap between the two bodies.
			const auto Point = MoveTargetPoint(Move.Distance, *Target, (Move.Flags & FMoveOrder::Exact) != 0,
				Move.Height);
			MovePoint = {NearerX(Own[0], Point[0]), Point[1]};
			const auto& Theirs = Target->Body.Motion.Position;
			const float Apart = StagePlaces::Distance(Own, {NearerX(Own[0], Theirs[0]), Theirs[1]}, Measure);
			Left = std::max(0.0f, Apart + ScaledWidth() * -0.5f + Target->ScaledWidth() * -0.5f);
			Side = SideOf(Own[0], Theirs[0]);
		}
		bool bDecelerate = false;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Setting off: turning first to a point behind (stepping back turns the other way round).
			if (Sequence.OnEntry(Level, true))
			{
				int32 Pose;
				if (Ahead(FacingX, SideOf(Own[0], MovePoint[0])))
				{
					if (!bBack)
					{
						Pose = bRun ? Poses[MovePose::RunStart] : Poses[MovePose::WalkStart];
					}
					else
					{
						FacingX = -FacingX;
						Pose = Poses[MovePose::BackStart];
					}
				}
				else if (bBack)
				{
					Pose = Poses[MovePose::BackTurn];
				}
				else
				{
					FacingX = -FacingX;
					Pose = bRun ? Poses[MovePose::RunTurn] : Poses[MovePose::WalkTurn];
				}
				if (Pose < 0)
				{
					Sequence.SetStep(Level, Sequence.Steps()[Level] + 1);
					return false;
				}
				SetAnimation(Pose);
			}
			ObjectFlags[0] |= Object::GuardStance;
			if (const int32 Held = EventTime(9); Held >= 0 && BodySprite.Time < static_cast<float>(Held))
			{
				ObjectFlags[0] |= Object::TwentyFour;
			}
			if (AnimationEnded() || BodySprite.MainTrackTurnedBack() || MayCutAnimation())
			{
				Sequence.SetStep(Level, Sequence.Steps()[Level] + 1);
			}
			break;
		case 1:
		{
			// Under way: running, stepping back or walking, until the point is reached or passed.
			const int32 Pose = bRun ? Poses[MovePose::Run] : (bBack ? Poses[MovePose::Back] : Poses[MovePose::Walk]);
			if (Pose >= 0)
			{
				ChangeAnimation(Pose);
			}
			if (bBack)
			{
				ObjectFlags[0] |= Object::GuardStance;
			}
			else if ((Body.Motion.ContactFlags & Contact::Running) == 0 && Move.RunFrom <= Left && 0.0f < Side * FacingX)
			{
				Body.Motion.ContactFlags |= Contact::Running;
			}
			bool bArrived = true;
			if ((ObjectFlags[0] & Object::NoPush) != 0 || (Body.Motion.ContactFlags & Contact::PushedToward) == 0)
			{
				const float Squared = StagePlaces::DistanceSquared(Own, {NearerX(Own[0], MovePoint[0]), MovePoint[1]}, Measure);
				const float Width = MoveWidth();
				bArrived = Squared < Width * Width;
			}
			if (Move.bFollows && (Target == nullptr
				|| ((Move.Flags & FMoveOrder::KeepsFacing) != 0 && !Ahead(FacingX, SideOf(Own[0], Target->Body.Motion.Position[0])))))
			{
				bArrived = true;
			}
			// A wall it walks into stops it.
			if (((Body.Motion.ContactFlags & Contact::WallLeft) != 0 && VelocityX < 0.0f)
				|| ((Body.Motion.ContactFlags & Contact::WallRight) != 0 && 0.0f < VelocityX))
			{
				bArrived = true;
			}
			// So does a point it has passed, unless it steps back to it.
			if (!Ahead(FacingX, SideOf(Own[0], MovePoint[0])) && !bBack)
			{
				bArrived = true;
			}
			if (Move.FrameLimit < Sequence.Ages()[0] || bArrived)
			{
				bMoveArrived = true;
			}
			if ((Move.Flags & FMoveOrder::FinishesLoop) != 0
				&& (BodySprite.Flags & Simulation::SpriteFlags::MarkedThisStep) == 0 && !BodySprite.MainTrackTurnedBack())
			{
				break;
			}
			if (bMoveArrived)
			{
				Sequence.SetStep(Level, Sequence.Steps()[Level] + 1);
			}
			break;
		}
		case 2:
		{
			// Stopping: its stopping pose (another inside its window), slowing to a stand.
			if (Sequence.OnEntry(Level, true))
			{
				int32 Pose = Poses[MovePose::RunStop];
				if (!bRun)
				{
					const bool bInWindow = ((bBack && Poses[MovePose::BackStopInWindow] >= 0)
						|| (Poses[MovePose::WalkStopInWindow] >= 0 && !bBack)) && InEventWindow(5, 6);
					Pose = bBack ? Poses[bInWindow ? MovePose::BackStopInWindow : MovePose::BackStop]
						: Poses[bInWindow ? MovePose::WalkStopInWindow : MovePose::WalkStop];
				}
				if (Pose >= 0)
				{
					SetAnimation(Pose);
				}
				// Stopping hard from a run raises dust.
				RaiseStopDust(Sequence.Ages()[0]);
			}
			const bool bStopped = bByPose || std::fabs(MoveSpeed) < Epsilon;
			const bool bPoseDone = BodySprite.Animation != MapAnimation(10000) ? AnimationEnded() : bStopped;
			if (bPoseDone && bStopped)
			{
				return true;
			}
			bDecelerate = true;
			break;
		}
		default:
			break;
		}
		if (bByPose)
		{
			SetVelocity({bDecelerate ? 0.0f : PoseMotion()[0], 0.0f});
			return false;
		}
		SteerMove(bRun ? Move.Run : Move.Walk, bFloating, bDecelerate);
		return false;
	}

	float FRefinedObject::Ease(float Speed, float Step, float Floor)
	{
		// The processor's maximum: the eased speed unless the floor is greater, so a speed of -0 stays -0.
		const auto Most = [](float Least, float Value) { return Least > Value ? Least : Value; };
		return Speed < 0.0f ? -Most(Floor, -Speed - Step) : Most(Floor, Speed - Step);
	}

	float FRefinedObject::GainedSpeed(float Speed, float Step, float Most)
	{
		return Speed < 0.0f ? -std::min(Most, Step - Speed) : std::min(Most, Speed + Step);
	}

	bool FRefinedObject::TurnStep(uint32 Level)
	{
		if (Sequence.OnEntry(Level, true))
		{
			VelocityX = 0.0f;
			Body.Ground.VerticalVelocity = 0.0f;
			FacingX = -FacingX;
			const int32 Turn = MapAnimation(10062);
			if (Turn < 0)
			{
				return true;
			}
			SetAnimation(Turn);
		}
		return AnimationEnded();
	}

	void FRefinedObject::KeepSpeedAcross(float Rate, float Least)
	{
		if (Least < std::fabs(VelocityX))
		{
			VelocityX *= Rate;
			return;
		}
		VelocityX = VelocityX < 0.0f ? -Least : Least;
	}

	void FRefinedObject::KeepSpeedDown(float Rate, float Least)
	{
		float& Down = Body.Ground.VerticalVelocity;
		if (Least < std::fabs(Down))
		{
			Down *= Rate;
			return;
		}
		Down = Down < 0.0f ? -Least : Least;
	}

	void FRefinedObject::EaseToward(std::array<float, 2> Toward, float Share, float Most)
	{
		std::array<float, 2>& Place = Body.Motion.Position;
		if (Place == Toward)
		{
			return;
		}
		std::array<float, 2> Step{Share * (Place[0] - Toward[0]), Share * (Place[1] - Toward[1])};
		const float Length = std::sqrt(Step[0] * Step[0] + Step[1] * Step[1]);
		if (Most < Length)
		{
			Step = 1.1920929e-07f <= Length ? std::array{Step[0] * (1.0f / Length) * Most, Step[1] * (1.0f / Length) * Most}
				: std::array{0.0f, 0.0f};
		}
		Place = {Place[0] - Step[0], Place[1] - Step[1]};
	}

	void FRefinedObject::DampSpeed(float Rate, float Least)
	{
		const float Length = std::sqrt(VelocityX * VelocityX + Body.Ground.VerticalVelocity * Body.Ground.VerticalVelocity);
		if (Least < Length)
		{
			VelocityX *= Rate;
			Body.Ground.VerticalVelocity *= Rate;
			return;
		}
		float UnitX = 0.0f, UnitY = 0.0f;
		if (1.1920929e-07f <= Length)
		{
			const float Inverse = 1.0f / Length;
			UnitX = Inverse * VelocityX;
			UnitY = Inverse * Body.Ground.VerticalVelocity;
		}
		VelocityX = UnitX * Least;
		Body.Ground.VerticalVelocity = UnitY * Least;
	}

	void FRefinedObject::LimitSpeed(float Limit)
	{
		const float Length = std::sqrt(VelocityX * VelocityX + Body.Ground.VerticalVelocity * Body.Ground.VerticalVelocity);
		const float Held = Limit < Length ? Limit : Length;
		float UnitX = 0.0f, UnitY = 0.0f;
		if (1.1920929e-07f <= Length)
		{
			const float Inverse = 1.0f / Length;
			UnitX = Inverse * VelocityX;
			UnitY = Inverse * Body.Ground.VerticalVelocity;
		}
		VelocityX = Held * UnitX;
		Body.Ground.VerticalVelocity = Held * UnitY;
	}

	std::array<float, 2> FRefinedObject::PoseMotion()
	{
		constexpr uint32 MotionBox = 11;
		constexpr float Unsampled = 100000.0f;
		BodySprite.Update(false, &BodyEvents);
		const std::optional<Simulation::FPosedBox> Box = Simulation::FindPosedBox(BodySprite, MotionBox,
			Simulation::ESpriteSpace::Local);
		if (!Box)
		{
			return {0.0f, 0.0f};
		}
		const auto [X, Y] = Box->Corner(0, Simulation::EMultiplyAdd::Rounded);
		std::array<float, 2>& Last = BodyEvents.LastPoint;
		if (Last[0] == Unsampled)
		{
			Last[0] = X;
		}
		if (Last[1] == Unsampled)
		{
			Last[1] = Y;
		}
		// The point slides back as the pose steps forward; a step against the last one's way counts for nothing.
		float Across = Last[0] - X;
		if (Across * BodyEvents.LastStep < 0.0f)
		{
			Across = 0.0f;
			BodyEvents.LastStep = 0.0f;
		}
		if (Across != 0.0f)
		{
			BodyEvents.LastStep = Across;
		}
		const float Up = Last[1] - Y;
		Last = {X, Y};
		if ((BodySprite.Flags & Simulation::SpriteFlags::MirrorX) != 0)
		{
			Across = -Across;
		}
		return {Across, Up};
	}

	void FRefinedObject::SteerMove(const FMoveSpeeds& Speeds, bool bFloating, bool bDecelerate)
	{
		SteerToward(MovePoint, Speeds, bFloating, bDecelerate);
	}

	void FRefinedObject::SteerToward(std::array<float, 2> Goal, const FMoveSpeeds& Speeds, bool bFloating,
		bool bDecelerate)
	{
		auto& Own = Body.Motion.Position;
		const std::array<float, 2> Point{NearerX(Own[0], Goal[0]), Goal[1]};
		// The way to the point, and how far it is.
		std::array<float, 2> Way;
		if (bFloating)
		{
			Way = Scaled({Point[0] - Own[0], Point[1] - Own[1]}, 1.0f);
		}
		else
		{
			Way = {SideOf(Own[0], Goal[0]), 0.0f};
		}
		const float Left = StagePlaces::Distance(Own, Point, bFloating ? EMeasure::Straight : EMeasure::Across);
		std::array<float, 2> ToPoint = Scaled(Way, Left);
		if (!bFloating)
		{
			ToPoint[1] = 0.0f;
		}
		float& Vertical = Body.Ground.VerticalVelocity;
		float Speed = bFloating ? std::sqrt(VelocityX * VelocityX + Vertical * Vertical) : std::fabs(VelocityX);
		if (bDecelerate)
		{
			Drag = 0.0f;
			if (Speeds.Deceleration == 0.0f)
			{
				Speed = 0.0f;
			}
			else
			{
				Approach(0.0f, Speeds.Deceleration, Speed);
			}
			const auto Velocity = Scaled({VelocityX, Vertical}, Speed);
			VelocityX = Velocity[0];
			Vertical = Velocity[1];
			MoveSpeed = Speed;
			return;
		}
		const float ToGo = std::sqrt(ToPoint[0] * ToPoint[0] + ToPoint[1] * ToPoint[1]);
		if (Speeds.Acceleration == 0.0f)
		{
			Speed = Speeds.Speed;
		}
		else
		{
			Approach(Speeds.Speed, Speeds.Acceleration, Speed);
		}
		std::array<float, 2> Velocity = ToPoint;
		if (0.0f < ToGo)
		{
			// The next step would pass the point: set there and stand.
			if (ToGo < Speed)
			{
				Own[0] = Goal[0];
				if (bFloating)
				{
					Own[1] = Goal[1];
				}
				VelocityX = 0.0f;
				Vertical = 0.0f;
				return;
			}
			const auto Heading = Scaled(ToPoint, 1.0f);
			Velocity = {Heading[0] * Speeds.Acceleration + VelocityX, Heading[1] * Speeds.Acceleration + Vertical};
			const float Length = std::sqrt(Velocity[0] * Velocity[0] + Velocity[1] * Velocity[1]);
			if (Speeds.Speed < Length)
			{
				Velocity = Length < Epsilon ? std::array<float, 2>{0.0f, 0.0f}
					: std::array<float, 2>{Velocity[0] * (Speeds.Speed / Length), Velocity[1] * (Speeds.Speed / Length)};
				Speed = Speeds.Speed;
			}
			else
			{
				Speed = Length;
			}
		}
		VelocityX = Velocity[0];
		Vertical = Velocity[1];
		MoveSpeed = Speed;
	}
}
