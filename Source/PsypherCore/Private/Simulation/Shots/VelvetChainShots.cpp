#include "Simulation/Shots/VelvetChainShots.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Player/VelvetParameters.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = VelvetParameter;

	namespace
	{
		constexpr float Epsilon = 1.1920929e-07f;
		/** The length a chain is drawn back a frame. */
		constexpr float DrawnBack = 40.0f;
		/** The pose a chain returns in. */
		constexpr int32 ReturningPose = 0xEE;
		/** The lasso's attack weaving out and drawn back. */
		constexpr int32 LassoAttack = 0x628, LassoReturnAttack = 0x62D;
		/** A homing chain's reach either side of its target, and the frames it stands at its end. */
		constexpr float HomingReach = 300.0f;
		constexpr uint32 HomingStands = 0x5A;

		float Length(float X, float Y)
		{
			return std::sqrt(X * X + Y * Y);
		}
	}

	std::array<float, 2> FChainHead::FacedWay(std::array<float, 2> Vector) const
	{
		return bReturning ? std::array<float, 2>{-Vector[0], -Vector[1]} : Vector;
	}

	void FChainHead::ClassStep()
	{
		const float Pace = Parameters.Float(Parameter::ChainLinksPace);
		LinksRun += bReturning ? -Pace : Pace;
	}

	std::optional<FThrownChain> FChainHead::ChainAfter() const
	{
		if (Trail.empty())
		{
			return std::nullopt;
		}
		FThrownChain Chain;
		Chain.Head = Body.Motion.Position;
		Chain.Places = Trail;
		Chain.Run = LinksRun;
		Chain.Opacity = BodySprite.Colours[0].A;
		// It is seen through while its thrower is out of sight.
		const FRefinedObject* const Thrower = Owner();
		Chain.bAdded = Thrower != nullptr && Thrower->IsUnseen();
		return Chain;
	}

	void FChainHead::FlyFree()
	{
		ObjectFlags[0] |= Object::NoPush | Object::Rising | Object::NearFallStart | Object::PassesFloors;
	}

	bool FChainHead::Retract(float Length, std::array<float, 2> From, std::array<float, 2>& Place)
	{
		for (;;)
		{
			const std::array<float, 2> Last = {NearerX(From[0], Trail.back()[0]), Trail.back()[1]};
			const float X = Last[0] - From[0], Y = Last[1] - From[1];
			const float Gap = Psypher::Length(X, Y);
			float UnitX = 0.0f, UnitY = 0.0f;
			if (Epsilon <= Gap)
			{
				const float Inverse = 1.0f / Gap;
				UnitX = X * Inverse;
				UnitY = Y * Inverse;
			}
			if (Length <= Gap)
			{
				Place = {UnitX * Length + From[0], UnitY * Length + From[1]};
				return false;
			}
			Trail.pop_back();
			if (Trail.empty())
			{
				Place = Last;
				return true;
			}
			Length -= Gap;
			From = Last;
		}
	}

	void FChainHead::TurnBack()
	{
		VelocityX = 0.0f;
		SetLookPose(10003, ReturningPose);
		ChangeAnimation(Pose(10003));
		bReturning = true;
	}

	bool FChainHead::StepBack()
	{
		if (Trail.empty())
		{
			return true;
		}
		const std::array<float, 2> Here = Body.Motion.Position;
		std::array<float, 2> Place{};
		const bool bBack = Retract(DrawnBack, Here, Place);
		VelocityX = Place[0] - Here[0];
		Body.Ground.VerticalVelocity = Place[1] - Here[1];
		return bBack;
	}

	void FLassoChain::PlanCourse()
	{
		Course.clear();
		Next = 0;
		if (Objects == nullptr)
		{
			return;
		}
		FActorQuery Query;
		Query.Source = this;
		Query.Side = EQuerySide::Enemies;
		Query.Facing = EQueryFacing::Ahead;
		Query.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::OffView | FActorQuery::Status5
			| FActorQuery::Attached | FActorQuery::Status3;
		std::vector<FRefinedObject*> Ahead;
		Objects->Query(Query, &Ahead);
		const float X = Body.Motion.Position[0], Y = Body.Motion.Position[1];
		Random.Next();
		if (Ahead.empty())
		{
			Course.push_back({FacingX * 50.0f + X, Y});
			return;
		}
		Course.push_back({X + FacingX * 30.0f, Y});
		// Between each enemy and the next, when the next is not behind where it last turned nor far above or below.
		for (std::size_t Index = 0; Index + 1 < Ahead.size(); ++Index)
		{
			const FRefinedObject& Near = *Ahead[Index];
			const std::array<float, 2> Last = Course.back();
			const float NearX = Near.Body.Motion.Position[0];
			if ((0.0f < FacingX && NearX < Last[0]) || (FacingX < 0.0f && Last[0] < NearX)
				|| 300.0f < std::fabs(Y - Near.Body.Motion.Position[1]))
			{
				continue;
			}
			std::array<float, 2> First = Near.DamageCentre(), Second = Ahead[Index + 1]->DamageCentre();
			First[0] = NearerX(X, First[0]);
			Second[0] = NearerX(X, Second[0]);
			Course.push_back({(Second[0] + First[0]) * 0.5f, (First[1] - Last[1]) + (First[1] + Second[1]) * 0.5f});
		}
		// Through the last one's middle, and a little past it.
		const std::array<float, 2> End = Ahead.back()->DamageCentre();
		Course.push_back(End);
		Course.push_back({FacingX * 50.0f + End[0], End[1] + 0.0f});
	}

	void FLassoChain::SteerToNext()
	{
		if (Course.size() <= Next)
		{
			return;
		}
		const std::array<float, 2>& Here = Body.Motion.Position;
		const float Speed = Length(VelocityX, Body.Ground.VerticalVelocity);
		const float X = NearerX(Here[0], Course[Next][0]) - Here[0], Y = Course[Next][1] - Here[1];
		const float Gap = Length(X, Y);
		if (Epsilon <= Gap)
		{
			const float Rate = Speed / Gap;
			VelocityX = X * Rate;
			Body.Ground.VerticalVelocity = Y * Rate;
			return;
		}
		VelocityX = 0.0f;
		Body.Ground.VerticalVelocity = 0.0f;
	}

	void FLassoChain::Weave(uint32 Level)
	{
		if (Sequence.OnEntry(1, true))
		{
			Frames = Parameters.Int(Parameter::LassoFrames);
			SteerToNext();
		}
		// Past the place it weaves to (that place now behind its way), it turns for the next.
		if (Next < Course.size())
		{
			const std::array<float, 2>& Here = Body.Motion.Position;
			const float X = (Course[Next][0] - Here[0]) * VelocityX;
			const float Y = (Course[Next][1] - Here[1]) * Body.Ground.VerticalVelocity;
			if (X + Y < 0.0f)
			{
				++Next;
				Trail.push_back(Here);
				SteerToNext();
			}
		}
		StrikeWith(LassoAttack);
		const uint32 Inner = Level + 1;
		switch (Sequence.Steps()[Inner])
		{
		case 0:
		{
			// It weaves on its frames (more for each strike, to a most), and past them to its course's end.
			const uint32 Age = Sequence.Ages()[Inner];
			const bool bOut = static_cast<uint32>(Parameters.Int(Parameter::LassoMostFrames)) < Age
				|| static_cast<uint32>(Frames) < Age;
			if (bOut || (static_cast<uint32>(Parameters.Int(Parameter::LassoFrames)) < Age && Course.size() <= Next))
			{
				Sequence.SetStep(Inner, 1);
			}
			break;
		}
		case 1:
			if (Sequence.OnEntry(Inner, true))
			{
				if ((Body.Motion.ContactFlags & Contact::Struck) != 0 && Objects != nullptr)
				{
					Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, 0);
					Objects->RequestHitStop(10);
				}
				Acceleration = 0.0f;
			}
			VelocityX *= 0.4f;
			Body.Ground.VerticalVelocity *= 0.4f;
			if (std::fabs(Length(VelocityX, Body.Ground.VerticalVelocity)) < 0.4f)
			{
				Sequence.SetStep(Inner, 2);
			}
			break;
		case 2:
			VelocityX *= 0.15f;
			Body.Ground.VerticalVelocity *= 0.15f;
			if (5 < Sequence.Ages()[Inner])
			{
				Sequence.SetStep(Level, static_cast<uint16>(Sequence.Steps()[Level] + 1));
			}
			break;
		default:
			break;
		}
	}

	bool FLassoChain::FlightEnds(uint32 Level)
	{
		FlyFree();
		switch (Sequence.Steps()[Level])
		{
		case 0:
			PlanCourse();
			Sequence.SetStep(1, static_cast<uint16>(Sequence.Steps()[1] + 1));
			break;
		case 1:
			Weave(Level);
			break;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				TurnBack();
			}
			StrikeWith(LassoReturnAttack);
			if (StepBack())
			{
				bTaskEnded = true;
			}
			break;
		default:
			break;
		}
		// It lasts only while its thrower keeps to her skill.
		const FRefinedObject* Thrower = Owner();
		return Thrower == nullptr || Thrower->Action() != PlayerAction::Skill;
	}

	void FLassoChain::AfterStrike(FHitRecord& Hit)
	{
		Frames += Parameters.Int(Parameter::LassoStrikeFrames);
		FRefinedShot::AfterStrike(Hit);
	}

	void FHomingChain::Aim(const FRefinedObject& Target, bool bLeanBack, bool bSecond, std::array<float, 2> Offset)
	{
		const float Down = bLeanBack ? -1.8f : 1.8f, Across = bSecond ? -1.0f : 1.0f;
		const float Slant = Length(Down, Across);
		float UnitX = 0.0f, UnitY = 0.0f;
		if (Epsilon <= Slant)
		{
			const float Inverse = 1.0f / Slant;
			UnitX = Across * Inverse;
			UnitY = Down * Inverse;
		}
		const std::array<float, 2> Centre = Target.DamageCentre();
		From = {(Centre[0] + Offset[0]) - UnitX * HomingReach, (Centre[1] + Offset[1]) - UnitY * HomingReach};
		To = {UnitX * HomingReach + Centre[0] + Offset[0], UnitY * HomingReach + Centre[1] + Offset[1]};
		if (Trail.empty())
		{
			Trail.push_back(From);
		}
		Trail.front() = From;
		Body.Motion.Position = From;
		// Its whole reach in the frames its flight is given.
		const float Speed = (HomingReach + HomingReach) / Parameters.Float(Parameter::HomingFlightFrames);
		Heading = {UnitX, UnitY};
		VelocityX = Speed * UnitX;
		Body.Ground.VerticalVelocity = UnitY * Speed;
		const float Fast = Length(VelocityX, Body.Ground.VerticalVelocity);
		float WayX = 0.0f, WayY = 0.0f;
		if (Epsilon <= Fast)
		{
			const float Inverse = 1.0f / Fast;
			WayX = Inverse * VelocityX;
			WayY = Inverse * Body.Ground.VerticalVelocity;
		}
		VelocityX = Speed * WayX;
		Body.Ground.VerticalVelocity = Speed * WayY;
		TopSpeed = Speed;
	}

	bool FHomingChain::FlightEnds(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			// Past its slant's far end: a jolt both ways, the play stopped a moment, and it stands.
			const std::array<float, 2>& Here = Body.Motion.Position;
			const std::array<float, 2> End = {NearerX(Here[0], To[0]), To[1]};
			const std::array<float, 2> Start = {NearerX(Here[0], From[0]), From[1]};
			const float X = (End[0] - Start[0]) * (End[0] - Here[0]);
			const float Y = (End[1] - Start[1]) * (End[1] - Here[1]);
			if (X + Y <= 0.0f)
			{
				if (Objects != nullptr)
				{
					FStageCameraShake& Shake = Objects->Camera().Sequence.Shake;
					Shake.QueuePreset(ECameraShakeAxis::Horizontal, 0);
					Shake.QueuePreset(ECameraShakeAxis::Vertical, 0);
					Objects->RequestHitStop(5);
				}
				Sequence.SetStep(Level, 1);
			}
			return false;
		}
		case 1:
			ObjectFlags[2] |= Object2::Hidden;
			if (Sequence.OnEntry(Level, true))
			{
				Acceleration = 0.0f;
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
			}
			if (HomingStands < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			ObjectFlags[2] |= Object2::Hidden;
			return true;
		default:
			return false;
		}
	}

	std::optional<FThrownChain> FHomingChain::ChainAfter() const
	{
		std::optional<FThrownChain> Chain = FChainHead::ChainAfter();
		if (Chain)
		{
			Chain->bFadesToEnds = true;
		}
		return Chain;
	}

	void FHomingChain::ClassStep()
	{
		FChainHead::ClassStep();
		FlyFree();
		if (Action() == ShotAction::Vanish)
		{
			ObjectFlags[2] |= Object2::Hidden;
		}
	}

	bool FHomingChain::SettlesAppearing() const
	{
		return CombatSettings().HomingChains == EHomingChains::Original;
	}
}
