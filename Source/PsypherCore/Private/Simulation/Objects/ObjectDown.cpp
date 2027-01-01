#include "Simulation/Objects/RefinedObject.h"

#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Combat/DownKinds.h"
#include "Simulation/Combat/VelvetMark.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/RefinedShot.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		namespace Parameter
		{
			/** The frames a knocked-down body cannot steer itself at first. */
			constexpr std::size_t DownHeld = 0xCC;
		}

		/** A body lying on the ground (the down's landing and lying, and the slide). */
		constexpr uint32 Lying = 1u << 31;
	}

	void FRefinedObject::BounceOffCamera()
	{
		// OBJECT.BLOWDOWN_CAMERA_BOUND_ENABLE, _MIN_SPD_X and _ADD_MOVE_Y.
		constexpr std::size_t Enabled = 222, LeastSpeed = 223, Rise = 224;
		const float Rate = DownKinds::CameraBounceRate(Parameters, DownKind);
		if (Parameters.Int(Enabled) == 0 || Group != 0 || Rate < 0.0f || Action() != ObjectAction::Down || Grounded()
			|| Objects == nullptr)
		{
			return;
		}
		const FStageCameraTask& Camera = Objects->Camera();
		// Its place the nearer way round from the camera, to the whole unit.
		const float X = static_cast<float>(static_cast<int32>(Objects->NearerTheView(Body.Motion.Position[0])));
		const bool bOutLeft = X < Camera.Left() && VelocityX < 0.0f;
		const bool bOutRight = Camera.Right() < X && 0.0f < VelocityX;
		if (!bOutLeft && !bOutRight)
		{
			return;
		}
		Objects->Camera().Sequence.Shake.Queue(ECameraShakeAxis::Horizontal, {10.0f, 10.0f, 10.0f, 0.95f, 20});
		StopTimer = 10;
		VelocityX = -(Rate * VelocityX);
		// Bouncing back fast, it is thrown up a little too.
		if (Parameters.Float(LeastSpeed) <= std::fabs(VelocityX))
		{
			Body.Ground.VerticalVelocity = Parameters.Float(Rise) + Body.Ground.VerticalVelocity;
		}
	}

	bool FRefinedObject::KnockDown(float Facing, int32 Kind, const FHitRecord* Hit, std::array<float, 2>* Sent)
	{
		DownKind = Kind;
		// The striker: the hit's, or without a hit the last striker while it is remembered.
		const FRefinedObject* Striker = Hit != nullptr ? Hit->Attacker : LastStriker;
		DownKinds::FLaunchByHeight ByHeight;
		if (Striker != nullptr && DownKinds::LaunchByHeight(Parameters, Kind, ByHeight))
		{
			// The launch between the kind's upper and lower ones by how far below its striker the body stands; an attack
			// so marked measures from the point the body's own action launched it from, when it has one.
			const FAttackRecord* Record = Hit != nullptr ? Hit->Record : FindAttack(Striker->Attack());
			constexpr uint32 FromLaunchPoint = 1u << 30;
			float FromY = Striker->Body.Motion.Position[1];
			if (Record != nullptr && (Record->Flags() & FromLaunchPoint) != 0 && LaunchPoint[0] != NoLaunchPoint)
			{
				FromY = LaunchPoint[1];
			}
			const float Below = Body.Motion.Position[1] - FromY;
			float Height = ByHeight.UpperHeight;
			if (ByHeight.UpperHeight <= Below)
			{
				Height = std::min(ByHeight.LowerHeight, Below);
			}
			float Span = ByHeight.UpperHeight - ByHeight.LowerHeight;
			if (Span == 0.0f)
			{
				Span = 1.0f;
			}
			const float Share = (Height - ByHeight.LowerHeight) / Span;
			return SetUpDown(Facing, {(1.0f - Share) * ByHeight.Lower[0] + Share * ByHeight.Upper[0],
				(1.0f - Share) * ByHeight.Lower[1] + Share * ByHeight.Upper[1]}, Sent);
		}
		return SetUpDown(Facing, DownKinds::Launch(Parameters, Kind), Sent);
	}

	bool FRefinedObject::SetUpDown(float Facing, std::array<float, 2> Launch, std::array<float, 2>* Sent)
	{
		if (MapAnimation(10021) < 0 || (HitPoints != 0 && (ObjectFlags[1] & Object1::RefusesDown) != 0))
		{
			return false;
		}
		// Struck again once its recovery is out, a body already down is not launched upward.
		if (DownRecover == 0 && Action() == ObjectAction::Down && Launch[1] < 0.0f)
		{
			Launch[1] = 0.0f;
		}
		DownGauge = 0.0f;
		Stagger = 0.0f;
		if ((ObjectFlags[0] & Object::TwentyFour) == 0)
		{
			if ((ObjectFlags[1] & Object1::KeepsFacingDown) == 0)
			{
				FacingX = -Facing;
			}
			Launch[0] = Launch[0] * Facing;
			VelocityX = Launch[0];
			Body.Ground.VerticalVelocity = Launch[1];
			const float Y = Body.Motion.Position[1] + Launch[1];
			Body.Motion.Position[0] = Body.Motion.Position[0] + Launch[0];
			Body.Motion.Position[1] = Y;
		}
		Request(ObjectAction::Down);
		if (Sent != nullptr)
		{
			*Sent = Launch;
		}
		return true;
	}

	void FRefinedObject::DownAction()
	{
		if (Sequence.OnEntry(0, true))
		{
			DownBegun();
		}
		ObjectFlags[0] &= ~Object::Floating;
		ObjectFlags[0] |= Object::OwnMotion;
		if (Sequence.Ages()[0] < static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::DownHeld))))
		{
			ObjectFlags[0] |= Object::TwentyFour;
		}
		if (IsPlayer() && HitPoints == 0)
		{
			ObjectFlags[0] |= Object::Sixteen;
		}
		// Its phases at the next level.
		if (DownPhases(1))
		{
			Request(ObjectAction::GetUp);
		}
	}

	bool FRefinedObject::DownPhases(uint32 Level)
	{
		// The flight, the landing and lying there.
		ObjectFlags[0] |= Object::Walking;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (DownFlight(Level + 1))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (DownLanding(Level + 1))
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			return DownLying(Level + 1);
		default:
			return false;
		}
	}

	void FRefinedObject::DownGravity()
	{
		if ((Body.Motion.ContactFlags & Contact::OwnGravity) == 0)
		{
			Gravity = Body.Ground.VerticalVelocity <= 0.0f ? DownKinds::RisingGravity(Parameters, DownKind)
				: DownKinds::FallingGravity(Parameters, DownKind);
		}
	}

	bool FRefinedObject::DownFlight(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			// Thrown: the launch pose to its end, then falling.
			const int32 Pose = MapAnimation(10021);
			bool bNext = true;
			if (Pose >= 0)
			{
				if (Sequence.OnEntry(Level + 1, true))
				{
					ChangeAnimation(Pose);
				}
				bNext = AnimationEnded() || BodySprite.MainTrackTurnedBack();
			}
			if (bNext)
			{
				Sequence.SetStep(Level, 1);
			}
			DownGravity();
			return false;
		}
		case 1:
		{
			DownGravity();
			if (Sequence.OnEntry(Level, true))
			{
				const int32 Pose = MapAnimation(10022);
				if (Pose != -1)
				{
					SetAnimation(Pose);
				}
				return false;
			}
			// A class with a slide along the ground lands in it, unless the attack that downed it forbids one; stunned,
			// only a class that has no landing on its back.
			const FAttackRecord* Record = FindAttack(LastStrikerAttack);
			const bool bNoSlide = Record != nullptr && (Record->Flags() & 0x80000000u) != 0;
			const bool bSlides = !bNoSlide && (!HasEffect(EffectKind::Stun) || MapAnimation(10023) < 0);
			if (HitPoints != 0 && MapAnimation(10027) >= 0 && bSlides)
			{
				constexpr int32 SlidesAfterAMoment = 0x60;
				if (ObjectType == SlidesAfterAMoment && 60u < Sequence.Ages()[Level])
				{
					Request(ObjectAction::GroundSlide);
				}
				if (Grounded())
				{
					Request(ObjectAction::GroundSlide);
				}
				return false;
			}
			return Grounded();
		}
		default:
			return false;
		}
	}

	bool FRefinedObject::BounceOffGround()
	{
		const float Rate = DownKinds::GroundBounceRate(DownKind);
		if (Rate == 0.0f)
		{
			return false;
		}
		constexpr int32 BounceFrames = 5;
		ShakeFor(BounceFrames);
		StopTimer = BounceFrames;
		Body.Ground.VerticalVelocity = -std::fabs(Rate * Body.Ground.LandingSpeed);
		return true;
	}

	bool FRefinedObject::DownLanding(uint32 Level)
	{
		const auto PlayToEnd = [this](uint32 At, int32 Request)
		{
			const int32 Pose = MapAnimation(Request);
			if (Pose < 0)
			{
				return true;
			}
			if (Sequence.OnEntry(At, true))
			{
				ChangeAnimation(Pose);
			}
			return AnimationEnded() || BodySprite.MainTrackTurnedBack();
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				// A mark on it bursts for the striker that downed it (a shot's owner).
				const FRefinedObject* Striker = LastStriker;
				if (Striker != nullptr && Striker->AsShot() != nullptr)
				{
					Striker = Striker->AsShot()->Owner();
				}
				BurstMarkFor(Striker);
			}
			// Landing on its back (and bouncing), or on its front.
			if (MapAnimation(10023) >= 0)
			{
				Sequence.SetStep(Level, 1);
			}
			else if (MapAnimation(10024) >= 0)
			{
				Sequence.SetStep(Level, 3);
			}
			else
			{
				return true;
			}
			return false;
		case 1:
			// On its back: on the phase's first frame straight to lying there unless it bounces, else once it rests on the
			// ground.
			if ((Sequence.OnEntry(1, true) && !BounceOffGround())
				|| (0.0f <= Body.Ground.VerticalVelocity && Grounded()))
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
		{
			ObjectFlags[0] |= Lying;
			// Its slide across ends at the event of kind 9 in the animation of its 10002 pose.
			const int32 Held = EventTimeOf(MapAnimation(10002), 9);
			if (Held >= 0 && static_cast<float>(Held) <= BodySprite.Time)
			{
				VelocityX = 0.0f;
			}
			return PlayToEnd(Level + 1, 10023);
		}
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				BounceOffGround();
			}
			if (PlayToEnd(Level + 1, 10024))
			{
				Sequence.SetStep(Level, 4);
			}
			return false;
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(10025);
				return false;
			}
			if (Grounded())
			{
				Sequence.SetStep(Level, 5);
			}
			return false;
		case 5:
			ObjectFlags[0] |= Lying;
			return PlayToEnd(Level + 1, 10026);
		default:
			return false;
		}
	}

	bool FRefinedObject::DownLying(uint32 Level)
	{
		ObjectFlags[0] |= Lying;
		if (Sequence.Steps()[Level] != 0)
		{
			return false;
		}
		if (Sequence.OnEntry(Level, true) && MapAnimation(10028) != -1)
		{
			ChangeAnimation(10028);
		}
		if (HitPoints == 0)
		{
			Request(ObjectAction::Death);
			return false;
		}
		// Stunned, it lies there until the stun wears off.
		return !HasEffect(EffectKind::Stun) && static_cast<uint32>(LyingFrames()) < Sequence.Ages()[Level];
	}

	void FRefinedObject::GroundSlideAction()
	{
		ObjectFlags[0] &= ~Object::Floating;
		ObjectFlags[0] |= Object::OwnMotion;
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
		constexpr uint32 Level = 1;
		bool bDone = false;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			// Thrown along the ground until it is low enough, or for as long as the class allows.
			if (Sequence.Ages()[Level] <= SlideFrames())
			{
				const float Floor = Body.Ground.Contact.Position[1];
				const float Above = Floor < 100000.0f ? std::fabs(Body.Motion.Position[1] - Floor) : 100000.0f;
				if (20.0f <= Above && !Grounded())
				{
					break;
				}
			}
			Sequence.SetStep(Level, 1);
			break;
		}
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(MapAnimation(10027));
				VelocityX = -(FacingX * 8.0f);
				Body.Ground.VerticalVelocity = -10.0f;
			}
			ObjectFlags[0] |= Object::Floating;
			VelocityX = Ease(VelocityX, 0.15f, 0.0f);
			Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity, 0.35f, 0.0f);
			if (AnimationEnded())
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				DownGauge = 0.0f;
				Stagger = 0.0f;
				bDone = true;
			}
			break;
		default:
			break;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	void FRefinedObject::GetUpAction()
	{
		if (!IsPlayer())
		{
			ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
		}
		else
		{
			ObjectFlags[0] |= Object::Sixteen;
		}
		if (GetUpStep(1))
		{
			EndAction(0);
		}
	}

	bool FRefinedObject::GetUpStep(uint32 Level)
	{
		if (MapAnimation(10029) != -1)
		{
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(10029);
			}
			if (!AnimationEnded() && !BodySprite.MainTrackTurnedBack())
			{
				return false;
			}
		}
		DownGauge = 0.0f;
		Stagger = 0.0f;
		return true;
	}

	void FRefinedObject::BurstMarkFor(const FRefinedObject* Striker)
	{
		if (auto* Mark = static_cast<FVelvetMark*>(FindEffect(EffectKind::VelvetMark)))
		{
			Mark->Burst(Striker);
		}
	}
}
