#include "Simulation/Objects/RefinedObject.h"

#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Objects/ObjectFlags.h"

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** The box a holder holds a body at (its hand), the hand Mercedes keeps instead (the player's third character, and
		 * the enemy of the type below), and the box a held body is gripped by. */
		constexpr uint32 HoldingBox = 0x10, OwnHoldingBox = 0xF, GripBox = 0x11;
		constexpr int32 OwnHandCharacter = 2, OwnHandType = 0x21;
		/** The holder's flags (its second word): its grip at its box's last corner; the held body turned along the box;
		 * the held body's facing left alone, or the same as its holder's (else against it). */
		constexpr uint32 GripsLastCorner = 1u << 29, TurnsHeld = 1u << 28, LeavesFacing = 1u << 30,
			FacesAlong = 1u << 31;
		/** A held body: out of play while it is held. */
		constexpr uint32 HeldOutOfPlay = 1u << 24;
	}

	void FRefinedObject::Seize(FRefinedObject& Taken)
	{
		if (HeldObject != nullptr)
		{
			HeldObject->HolderObject = nullptr;
		}
		HeldObject = &Taken;
		Taken.HolderObject = this;
	}

	void FRefinedObject::ReleaseHeld(float Speed, std::array<float, 2> Launch)
	{
		FRefinedObject* Taken = HeldObject;
		if (Taken == nullptr)
		{
			return;
		}
		LetHeldGo();
		if (Taken->Action() == ObjectAction::Death)
		{
			return;
		}
		Taken->ObjectFlags[0] &= ~HeldOutOfPlay;
		if (Speed == 0.0f)
		{
			Speed = FacingX;
		}
		// Downed by the throw when it has a down; else knocked back and flinched.
		if (!Taken->SetUpDown(Speed, Launch) && 0 <= Taken->MapAnimation(10001)
			&& (Taken->ObjectFlags[1] & Object1::RefusesStagger) == 0)
		{
			Taken->Knockback(Speed, 4, false);
			Taken->Stagger = 0.0f;
			Taken->Request(ObjectAction::Flinch);
		}
	}

	void FRefinedObject::LetHeldGo()
	{
		FRefinedObject* Taken = HeldObject;
		if (Taken == nullptr)
		{
			return;
		}
		HeldObject = nullptr;
		Taken->HolderObject = nullptr;
		Taken->Body.Ground.FallStartY = Body.Motion.Position[1];
	}

	void FRefinedObject::PlaceHeldBody()
	{
		FRefinedObject* Taken = HeldObject;
		if (Taken == nullptr)
		{
			return;
		}
		if ((ObjectFlags[2] & Object2::HoldsAtPlace) != 0)
		{
			Taken->Body.Motion.Position = Body.Motion.Position;
		}
		else if (const uint32 Box = !InFrogForm() && ((IsPlayer() && Variant == OwnHandCharacter) || ObjectType == OwnHandType)
				? OwnHoldingBox : HoldingBox;
			const std::optional<std::array<float, 2>> Hand = BoxCorner(Box, (ObjectFlags[1] & GripsLastCorner) != 0 ? 3u : 0u))
		{
			// Turned along its holder's box, when the holder asks.
			if ((ObjectFlags[1] & TurnsHeld) != 0)
			{
				if (const std::optional<std::array<float, 2>> Far = BoxCorner(Box, 3))
				{
					float Turn = static_cast<float>(Simulation::TableArctangent((*Far)[1] - (*Hand)[1],
						(*Far)[0] - (*Hand)[0])) * 9.58738e-05f;
					if (FacingX < 0.0f)
					{
						Turn = 3.1415927f - FacingX * Turn;
					}
					Taken->DrawTurn = Turn;
				}
			}
			// Gripped by its own box (or its centre), at its holder's hand.
			std::array<float, 2> Place = *Hand;
			Taken->PoseAtPlace(false);
			std::optional<std::array<float, 2>> Grip = Taken->GripsAtPlace() ? std::optional(Taken->Body.Motion.Position)
				: Taken->BoxCorner(GripBox, 0);
			const bool bByCentre = !Grip;
			if (bByCentre)
			{
				Grip = Taken->DamageCentre();
			}
			const std::array<float, 2>& At = Taken->Body.Motion.Position;
			const float Above = At[1] - (*Grip)[1];
			Place = {(*Hand)[0] + (At[0] - (*Grip)[0]), (*Hand)[1] + (bByCentre && bReflecting ? -Above : Above)};
			Taken->Body.Motion.Position = Taken->Body.Motion.Previous = Place;
		}
		if ((ObjectFlags[1] & LeavesFacing) == 0)
		{
			Taken->FacingX = (ObjectFlags[1] & FacesAlong) != 0 ? FacingX : -FacingX;
		}
		// Posed there anew, drawn in its holder's layer beside it.
		Taken->PlaceSprite();
		CopySpriteState(Taken->BodySprite, BodySprite, SpritePart::View | SpritePart::Layer | SpritePart::Sort);
		Taken->SyncSprites();
		for (Simulation::FSprite* Sprite : Taken->SpritesForDrawing())
		{
			Sprite->Pose();
		}
	}
}
