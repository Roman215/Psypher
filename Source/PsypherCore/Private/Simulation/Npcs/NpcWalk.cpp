#include "Simulation/Npcs/RefinedNpc.h"

#include "NpcPoses.h"
#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Random/LibraryRandom.h"

#include <cmath>

namespace Psypher
{
	namespace
	{
		/** A walk's own steps: standing, its head taken up toward the player, held, left; walking out, turning where its
		 * way ends and walking back; stopping, and turning about at its end. */
		constexpr uint16 Stand = 0, TakeUp = 1, Hold = 2, Leave = 3, WalkOut = 4, TurnHere = 5, WalkBack = 6, Stop = 7,
			TurnBack = 8;
		/** A floor that ends nearer than this turns it about. */
		constexpr float FloorAhead = 100.0f;
	}

	uint16 FRefinedNpc::DrawWalk() const
	{
		static constexpr uint16 Walks[] = {129, 129, 130, 130, 131, 131, 132, 132, 133, 133, 129, 130, 131, 132, 133, 129};
		return Walks[Objects->LibraryRandom().Next() & 15u];
	}

	bool FRefinedNpc::OutOfRange() const
	{
		const float Away = Body.Motion.Position[0] - Home[0];
		return (FacingX < 0.0f && Away < -Range) || (0.0f < FacingX && Range < Away);
	}

	void FRefinedNpc::TurnAbout(float NewFacing)
	{
		FacingX = NewFacing;
		if (NewFacing < 0.0f)
		{
			BodySprite.Flags |= Simulation::SpriteFlags::MirrorX;
		}
		else
		{
			BodySprite.Flags &= ~Simulation::SpriteFlags::MirrorX;
		}
		SetAnimation(NpcPose::Turning);
		bTurned = true;
	}

	int8 FRefinedNpc::LookAtPlayer() const
	{
		const FRefinedObject* Player = Objects != nullptr ? Objects->Player() : nullptr;
		if (Player == nullptr)
		{
			return 0;
		}
		// From head to head: each the corner of its head's box, else of its eyes', else its body's centre.
		constexpr uint32 HeadBox = 0x20, EyeBox = 0xC;
		const auto HeadOf = [](const FRefinedObject& Object)
		{
			for (const uint32 Kind : {HeadBox, EyeBox})
			{
				if (const auto Corner = Object.BoxCorner(Kind, 0))
				{
					return *Corner;
				}
			}
			return Object.DamageCentre();
		};
		const std::array<float, 2> Hers = HeadOf(*Player), Own = HeadOf(*this);
		const float Across = FacingX < 0.0f ? -(Hers[0] - Own[0]) : Hers[0] - Own[0];
		const float Degrees = static_cast<float>(Simulation::TableArctangent(-(Hers[1] - Own[1]), Across))
			* -9.58738e-05f * 57.295776f;
		if (Degrees < -90.0f)
		{
			return 4;
		}
		if (90.0f < Degrees)
		{
			return 3;
		}
		if (20.0f < Degrees && Degrees < 90.0f)
		{
			return 2;
		}
		return -90.0f < Degrees && Degrees < -20.0f ? 1 : 0;
	}

	void FRefinedNpc::SetOut()
	{
		HeadSlot = 0;
		ChangeAnimation(NpcPose::SettingOut);
		VelocityX = Poses->WalkGain() * FacingX;
	}

	bool FRefinedNpc::WalkOn(float Distance)
	{
		if (Sequence.OnEntry(1, true))
		{
			SetOut();
		}
		else
		{
			const float Speed = std::min(std::fabs(VelocityX) + Poses->WalkGain(), Poses->WalkSpeed());
			VelocityX = VelocityX < 0.0f ? -Speed : Speed;
		}
		if (!AnimationEnded() && !Plays(NpcPose::Walking))
		{
			return false;
		}
		ChangeAnimation(NpcPose::Walking);
		return OutOfRange() || Distance / Poses->WalkSpeed() < static_cast<float>(Sequence.Ages()[1]);
	}

	void FRefinedNpc::StopWalk(bool bTurnsBack)
	{
		ChangeAnimation(NpcPose::Stopping);
		Brake();
		if (0.0f < std::fabs(VelocityX) && !AnimationEnded())
		{
			return;
		}
		if (bTurnsBack || OutOfRange())
		{
			Sequence.SetStep(1, TurnBack);
			return;
		}
		Request(DrawWalk());
	}

	void FRefinedNpc::WalkAction(float Distance, uint32 Frames, bool bTurnsBack)
	{
		switch (Sequence.Steps()[1])
		{
		case Stand:
			if (0 < HeadSlot)
			{
				Sequence.SetStep(1, Hold);
				return;
			}
			if (Sequence.OnEntry(1, true))
			{
				HeadSlot = 0;
				ChangeAnimation(NpcPose::Standing);
			}
			Brake();
			if (Sequence.Ages()[1] <= Frames)
			{
				if (const int8 Look = LookAtPlayer(); Look != 0 && Look != HeadSlot)
				{
					HeadSlot = Look;
					Sequence.SetStep(1, TakeUp);
				}
				return;
			}
			Sequence.SetStep(1, WalkOut);
			return;
		case TakeUp:
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(NpcPose::OfHead(NpcPose::HeadTakenUp, HeadSlot));
			}
			Brake();
			if (PoseDone())
			{
				Sequence.SetStep(1, Hold);
			}
			return;
		case Hold:
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(NpcPose::OfHead(NpcPose::HeadHeld, HeadSlot));
			}
			Brake();
			if (const int8 Look = LookAtPlayer(); Frames * 2 < Sequence.Ages()[1] || Look != HeadSlot)
			{
				Sequence.SetStep(1, Leave);
			}
			return;
		case Leave:
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(NpcPose::OfHead(NpcPose::HeadLeft, HeadSlot));
				HeadSlot = 0;
			}
			Brake();
			if (PoseDone())
			{
				HeadSlot = 0;
				ChangeAnimation(NpcPose::Standing);
				if (Frames < Sequence.Ages()[1])
				{
					Sequence.SetStep(1, WalkOut);
				}
			}
			return;
		case WalkOut:
		{
			if (WalkOn(Distance))
			{
				Sequence.SetStep(1, Stop);
			}
			// At the edge of the stage's character lane, or where its floor ends on either side, it turns about.
			const FStageCameraLayout& Stage = Objects->Stage();
			if (!Stage.Loop && Objects->CharacterLane())
			{
				const FStageCameraBounds& Lane = *Objects->CharacterLane();
				const float X = Body.Motion.Position[0];
				if ((X < Lane.Left && FacingX < 0.0f) || (Lane.Right < X && 0.0f < FacingX))
				{
					Sequence.SetStep(1, TurnHere);
				}
			}
			const FStageFloorContact& Floor = Body.Ground.Contact;
			if (Floor.RightDistance < FloorAhead || Floor.LeftDistance < FloorAhead)
			{
				Sequence.SetStep(1, TurnHere);
			}
			return;
		}
		case TurnHere:
		case TurnBack:
			if (Sequence.OnEntry(1, true) && FacingX != 0.0f)
			{
				TurnAbout(-FacingX);
			}
			Brake();
			if (!PoseDone())
			{
				return;
			}
			if (Sequence.Steps()[1] == TurnHere)
			{
				Sequence.SetStep(1, WalkBack);
				return;
			}
			Request(DrawWalk());
			return;
		case WalkBack:
			if (WalkOn(Distance))
			{
				Sequence.SetStep(1, Stop);
			}
			return;
		case Stop:
			StopWalk(bTurnsBack);
			return;
		default:
			return;
		}
	}
}
