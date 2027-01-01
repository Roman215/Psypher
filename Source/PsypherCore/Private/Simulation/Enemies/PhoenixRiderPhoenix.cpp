#include "Simulation/Enemies/PhoenixRider.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/PhoenixRiderParameters.h"
#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/PhoenixRiderShots.h"

#include <algorithm>
#include <cmath>

// The phoenix rider's phoenix: its flight across the stage and out of the view, its dive from above or its bounce out
// of the ground, its rise and its return, and its landing.

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = PhoenixRiderParameter;
	using PhoenixRiderParameter::Frames;

	namespace
	{
		/** The phoenix's attacks: starting off, flying, diving, bursting out of the ground, rising and coming back. */
		constexpr int32 StartAttack = 0x560, FlyAttack = 0x561, DiveAttack = 0x562, BurstAttack = 0x563,
			RiseAttack = 0x564;
		/** Its after-images' colour, less their alpha. */
		constexpr uint32 ImageColour = 0x00000080u;
		/** The camera's pose: the view's centre and zoom (the stage's origin at unit zoom without a manager). */
		FStageCameraPose ViewOf(const FRefinedObjects* Objects)
		{
			return Objects != nullptr ? Objects->Camera().Pose() : FStageCameraPose{0.0f, 0.0f, 1.0f};
		}
	}

	bool FPhoenixRider::PhoenixSteps(uint32 Level, bool bTimeUp)
	{
		ObjectFlags[0] |= Object::Rising;
		const bool bTargeted = Engaged != nullptr && Engaged->CanBeTargeted();
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PhoenixStart(Level + 1))
			{
				Sequence.SetStep(Level, 1);
			}
			// Turned along its flight, no after-images yet.
			DrawTurn = Simulation::VectorAngle(Velocity(), FacingX, DrawTurn);
			return false;
		case 1:
			if (PhoenixFly(Level + 1))
			{
				// Out of the view: on to rise and come back, or to dive; with no target or its time out, to land.
				if (bTargeted && !bTimeUp)
				{
					const int32 Choices[] = {4, 2};
					const int32 Weights[] = {0xB332, 0x4CCC};
					Sequence.SetStep(Level, static_cast<uint16>(Combat::WeightedPick(Random, Choices, Weights, 0xFFFE)));
				}
				else
				{
					Sequence.SetStep(Level, 6);
				}
			}
			break;
		case 2:
			if (PhoenixDive(Level + 1))
			{
				Sequence.SetStep(Level, 3);
			}
			break;
		case 3:
			if (PhoenixBounceOut(Level + 1))
			{
				const int32 Choices[] = {5, 2};
				const int32 Weights[] = {0xCCCC, 0x3333};
				Sequence.SetStep(Level, static_cast<uint16>(Combat::WeightedPick(Random, Choices, Weights, 0xFFFF)));
			}
			break;
		case 4:
			if (PhoenixRise(Level + 1))
			{
				const int32 Choices[] = {5, 2};
				const int32 Weights[] = {0xB332, 0x4CCC};
				Sequence.SetStep(Level, static_cast<uint16>(Combat::WeightedPick(Random, Choices, Weights, 0xFFFE)));
			}
			break;
		case 5:
			if (PhoenixReturn(Level + 1))
			{
				Sequence.SetStep(Level, bTargeted && !bTimeUp ? 1 : 6);
			}
			break;
		case 6:
			if (PhoenixLand(Level + 1))
			{
				return true;
			}
			DrawTurn = Simulation::VectorAngle(Velocity(), FacingX, DrawTurn);
			return false;
		default:
			break;
		}
		// Turned along its flight, leaving after-images.
		DrawTurn = Simulation::VectorAngle(Velocity(), FacingX, DrawTurn);
		const uint32 Alpha = static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::ImageAlpha))) & 0xFFu;
		RaiseAfterImage(Sequence.Ages()[Level], static_cast<int32>(Parameters.Float(Parameter::ImageEvery)),
			static_cast<int32>(Parameters.Float(Parameter::ImageFrames)), static_cast<int32>(Parameters.Float(Parameter::ImageFade)),
			(Alpha << 24) | ImageColour);
		return false;
	}

	bool FPhoenixRider::PhoenixStart(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x4A);
			}
			if (16u <= Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			// Its phoenix's fire gathers about it.
			if (Sequence.OnEntry(Level, true))
			{
				if (FStageEffect* Fire = RaiseCommonEffect(0x1A1))
				{
					Fire->AttachAtCentre(*this, true, Action());
				}
			}
			if (Frames(Parameters.Float(Parameter::PhoenixStartWait)) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			// Off, gaining its pace, then at full speed.
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x4B);
				VelocityX = Parameters.Float(Parameter::PhoenixGain) * FacingX;
			}
			VelocityX = Gain(VelocityX, Parameters.Float(Parameter::PhoenixGain), Parameters.Float(Parameter::PhoenixStartSpeed));
			ObjectFlags[0] |= Object::NoPush | Object::Sixteen;
			AttackId = StartAttack;
			if (AnimationEnded())
			{
				VelocityX = Parameters.Float(Parameter::PhoenixSpeed) * FacingX;
				return true;
			}
			return false;
		default:
			return false;
		}
	}

	bool FPhoenixRider::PhoenixFly(uint32 Level)
	{
		ObjectFlags[0] |= Object::NoPush | Object::Sixteen;
		AttackId = FlyAttack;
		if (Sequence.Steps()[Level] != 0)
		{
			return false;
		}
		if (Sequence.OnEntry(Level, true))
		{
			ChangeAnimation(0x4C);
			// Its trail behind it.
			if (FStageEffect* Trail = RaiseCommonEffect(0x8E))
			{
				const std::array<float, 2> Centre = DamageCentre();
				Trail->Place = {Centre[0] - ScaledWidth() * FacingX, Centre[1] + 30.0f};
				Trail->Direction = {FacingX, 0.0f};
				Trail->Scale = {1.5f, 1.5f};
			}
		}
		const float Speed = Parameters.Float(Parameter::PhoenixSpeed);
		VelocityX = Gain(VelocityX, Parameters.Float(Parameter::PhoenixGain), Speed);
		if (Speed <= std::fabs(VelocityX))
		{
			LeaveGroundFire(Parameters.Float(Parameter::PhoenixFireHeight), 0.0f, 1.0f, Frames(Parameters.Float(Parameter::PhoenixFireLeast)),
				Frames(Parameters.Float(Parameter::PhoenixFireMost)));
		}
		// Done once it has flown its while, unless its target lies ahead within its short range.
		const uint32 Age = Sequence.Ages()[Level];
		const uint32 Least = Frames(Parameters.Float(Parameter::PhoenixFlyLeast));
		if (Engaged != nullptr && Engaged->CanBeTargeted() && LiesAhead(Engaged->Body.Motion.Position[0])
			&& DistanceTo(*Engaged) < Ranges()[1])
		{
			return false;
		}
		return Least < Age;
	}

	void FPhoenixRider::HideOutOfView()
	{
		ObjectFlags[0] |= Object::OutOfSight;
		ObjectFlags[2] |= Object2::Hidden;
	}

	bool FPhoenixRider::OutOfViewWait(uint32 Level)
	{
		const float Pace = Parameters.Float(Parameter::OutPace);
		if (Sequence.OnEntry(Level, true))
		{
			SetVelocity({0.0f, 0.0f});
		}
		HideOutOfView();
		// As long as it would take to cross to its point at its pace out, at most a while.
		int32 Wait = static_cast<int32>(static_cast<int64>(DistanceAcrossTo(Point[0]) / std::max(1.0f, Pace)));
		const int32 Most = static_cast<int32>(Parameters.Float(Parameter::OutMost));
		if (Most < Wait)
		{
			Wait = Most;
		}
		return static_cast<uint32>(Wait) < Sequence.Ages()[Level];
	}

	bool FPhoenixRider::PhoenixDive(uint32 Level)
	{
		ObjectFlags[0] |= Object::NoPush | Object::Sixteen;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Up out of the view, unless already out of it.
			if (Sequence.OnEntry(Level, true) && (ObjectFlags[2] & Object2::Hidden) != 0)
			{
				Sequence.SetStep(Level, 2);
				return false;
			}
			if (PhoenixRise(Level + 1))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({0.0f, 0.0f});
			}
			HideOutOfView();
			if (60u < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			// Over its target, somewhere within its middle range (past it by its short range without one).
			if (Sequence.OnEntry(Level, true))
			{
				Point = Body.Motion.Position;
				Point[0] = Ranges()[1] * FacingX + Point[0];
				if (Engaged != nullptr && Engaged->CanBeTargeted())
				{
					Point[0] = Engaged->Body.Motion.Position[0];
					const float Middle = Ranges()[2];
					Point[0] = Combat::RandomBetween(Random, -Middle, Middle) + Point[0];
				}
			}
			if (OutOfViewWait(Level + 1))
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 3:
			// Straight down from above the view; near the floor, its dive into the ground ahead of it.
			if (Sequence.OnEntry(Level, true))
			{
				const FStageCameraPose View = ViewOf(Objects);
				const float Top = -224.0f / View.Zoom + View.Y - (ScaledWidth() + 200.0f);
				Point[1] = Top;
				Body.Motion.Position = {Point[0], Top};
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = Parameters.Float(Parameter::PhoenixSpeed);
			}
			AttackId = DiveAttack;
			if (HeightAboveFloor() < Parameters.Float(Parameter::DiveStart))
			{
				DiveShot = LaunchShot(PhoenixRiderShot::Dive,
					{Body.Motion.Position[0] + FacingX * 130.0f, Body.Ground.Contact.Position[1]}, {FacingX, 0.0f});
				Sequence.SetStep(Level, 4);
			}
			return false;
		case 4:
			// Into it, raising lava.
			AttackId = DiveAttack;
			if (HeightAboveFloor() < Parameters.Float(Parameter::DiveEnd))
			{
				if (DiveShot != nullptr)
				{
					RainLava(*DiveShot, DiveShot->Body.Motion.Position);
				}
				Sequence.SetStep(Level, 5);
			}
			return false;
		case 5:
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({0.0f, 0.0f});
			}
			HideOutOfView();
			return Frames(Parameters.Float(Parameter::DiveEndWait)) < Sequence.Ages()[Level];
		default:
			return false;
		}
	}

	bool FPhoenixRider::PhoenixBounceOut(uint32 Level)
	{
		ObjectFlags[0] |= Object::NoPush | Object::Sixteen;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Under its target's feet (under its own without one).
			if (Sequence.OnEntry(Level, true))
			{
				Point = {Body.Motion.Position[0], Body.Ground.Contact.Position[1]};
				if (Engaged != nullptr && Engaged->CanBeTargeted())
				{
					Point = {Engaged->Body.Motion.Position[0], Engaged->Body.Ground.Contact.Position[1]};
				}
			}
			if (OutOfViewWait(Level + 1))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
		{
			// The ground erupts there; as it does, lava flies and it comes out of it.
			if (Sequence.OnEntry(Level, true))
			{
				DiveShot = LaunchShot(PhoenixRiderShot::BounceOut, Point, {FacingX, 0.0f});
			}
			HideOutOfView();
			if (DiveShot != nullptr)
			{
				if (DiveShot->Kind() == PhoenixRiderShot::BounceOut
					&& !static_cast<const FPhoenixBounceOut*>(DiveShot)->Erupted())
				{
					return false;
				}
				const std::array<float, 2> At = DiveShot->Body.Motion.Position;
				RainLava(*DiveShot, At);
				const FStrikeBox& Own = Boxes().Kinds[StrikeKind::Body];
				Body.Motion.Position = {At[0] + ((Own.Y1 - Own.Y0) * 0.5f + -40.0f) * FacingX, At[1] + -170.0f};
			}
			Sequence.SetStep(Level, 2);
			return false;
		}
		case 2:
			// Straight up and out of the view.
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x4C);
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = -Parameters.Float(Parameter::PhoenixSpeed);
			}
			ObjectFlags[0] |= Object::PassesCeilings;
			AttackId = BurstAttack;
			if ((Body.Motion.ContactFlags & Contact::AboveView) != 0)
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({0.0f, 0.0f});
			}
			HideOutOfView();
			return 10u < Sequence.Ages()[Level];
		default:
			return false;
		}
	}

	bool FPhoenixRider::PhoenixRise(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Up and away, slowing across, until above the view.
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x4C);
				Body.Ground.VerticalVelocity = -Parameters.Float(Parameter::RiseGain);
			}
			ObjectFlags[0] |= Object::NoPush | Object::Sixteen | Object::PassesCeilings;
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::RiseSlowing), 0.0f);
			Body.Ground.VerticalVelocity =
				Hasten(Body.Ground.VerticalVelocity, Parameters.Float(Parameter::RiseGain), Parameters.Float(Parameter::PhoenixSpeed));
			AttackId = RiseAttack;
			if ((Body.Motion.ContactFlags & Contact::AboveView) != 0)
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({0.0f, 0.0f});
			}
			HideOutOfView();
			return 10u < Sequence.Ages()[Level];
		default:
			return false;
		}
	}

	bool FPhoenixRider::PhoenixReturn(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Far behind its target from the view's side, turned toward it.
			if (Sequence.OnEntry(Level, true))
			{
				Point = Body.Motion.Position;
				if (Engaged != nullptr && Engaged->CanBeTargeted())
				{
					const float Side = SideOf(Body.Motion.Position[0], ViewOf(Objects).X);
					Point[0] = Engaged->Body.Motion.Position[0] - Side * Parameters.Float(Parameter::ReturnApart);
					FacingX = Side;
				}
			}
			if (OutOfViewWait(Level + 1))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
		{
			// In from there, a drawn way below the view's top, gaining speed across and slowing its fall to level.
			const float Speed = Parameters.Float(Parameter::PhoenixSpeed);
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x4C);
				const float Drop =
					Combat::RandomBetween(Random, Parameters.Float(Parameter::ReturnDropLeast), Parameters.Float(Parameter::ReturnDropMost));
				const FStageCameraPose View = ViewOf(Objects);
				const float Y = (-224.0f / View.Zoom + View.Y - ScaledWidth()) - Drop;
				Point[1] = Y;
				Body.Motion.Position = {Point[0], Y};
				VelocityX = Parameters.Float(Parameter::PhoenixStartSpeed) * FacingX;
				Body.Ground.VerticalVelocity = Speed * 0.8f;
			}
			ObjectFlags[0] |= Object::NoPush | Object::Sixteen;
			VelocityX = Gain(VelocityX, Parameters.Float(Parameter::ReturnGain), Speed * 0.8f);
			Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity, Parameters.Float(Parameter::ReturnSlowing), 0.0f);
			AttackId = RiseAttack;
			if (std::fabs(Body.Ground.VerticalVelocity) <= 0.1f)
			{
				Body.Ground.VerticalVelocity = 0.0f;
				return true;
			}
			return false;
		}
		default:
			return false;
		}
	}

	bool FPhoenixRider::PhoenixLand(uint32 Level)
	{
		ObjectFlags[0] |= Object::NoPush | Object::Sixteen;
		if (Sequence.Steps()[Level] != 0)
		{
			return false;
		}
		if (Sequence.OnEntry(Level, true))
		{
			ChangeAnimation(0x4D);
		}
		VelocityX = Ease(VelocityX, Parameters.Float(Parameter::PhoenixSlowing), 0.0f);
		if (AnimationEnded())
		{
			VelocityX = 0.0f;
			return true;
		}
		return false;
	}
}
