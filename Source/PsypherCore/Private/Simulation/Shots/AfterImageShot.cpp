#include "Simulation/Shots/AfterImageShot.h"

#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Player/PlayerMotion.h"

#include <algorithm>

namespace Psypher
{
	using namespace ObjectFlags;
	using PlayerMotion::TowardZero;

	namespace
	{
		namespace Parameter
		{
			/** The thrust's levels' lunges across and up, its gravities rising and falling and its slowing across. */
			constexpr std::size_t LungeAcross[] = {600, 602, 604}, LungeUp[] = {601, 603, 605};
			constexpr std::size_t RiseGravity = 606, FallGravity = 607, Slowing = 608;
			/** The frames over which it is drawn in to its owner in full. */
			constexpr std::size_t DrawInFrames = 537;
		}

		/** Its lunge's animation by the thrust's level; its rise, fall and end follow it. */
		constexpr int32 LevelAnimations[] = {119, 119, 123, 127};
		/** Its kind's flags it changes as it flies: weightless, and its flight ending by its frames alone. */
		constexpr uint32 Weightless = 0x1u, OutlastsAnimation = 0x8000u;
		/** Its frames as it lunges, and its tint's fades in and out. */
		constexpr int32 LungeFrames = 120, FadeIn = 10, FadeOut = 20;
		/** Its strike as it rises. */
		constexpr int32 RisingAttack = 0x2F2;
		/** The frames of its fall after which it stops falling, and how near its owner it stops. */
		constexpr uint32 FallLimit = 180;

		/** The thrust's animation that follows the one playing at a step (1 the rise, 2 the fall, 3 the end): the next of
		 * the third level's, else of the second's, else of the first's. */
		int32 Following(int32 Playing, int32 Step)
		{
			if (Playing == LevelAnimations[3] + Step - 1)
			{
				return LevelAnimations[3] + Step;
			}
			return (Playing == LevelAnimations[2] + Step - 1 ? LevelAnimations[2] : LevelAnimations[0]) + Step;
		}
	}

	FAfterImageShot::FAfterImageShot(FRefinedObject& InOwner, const FShotLook& Look, std::array<float, 2> Place,
		std::array<float, 2> Direction, int32 InDelay)
		: FRefinedShot(Kind, InOwner, Look, Place, Direction, InDelay)
	{
		// Its dressing binds it to its owner: it stands where its owner stands, facing its way.
		Body.Motion.Position = InOwner.Body.Motion.Position;
		FacingX = InOwner.Facing();
		DrawLayer = InOwner.DrawLayer;
		DrawRank = 4;
		SilenceBody();
	}

	FSpriteColour FAfterImageShot::TintAt(uint8 Alpha) const
	{
		return {static_cast<uint8>(Tint), static_cast<uint8>(Tint >> 8), static_cast<uint8>(Tint >> 16), Alpha};
	}

	std::array<float, 2> FAfterImageShot::Lunge() const
	{
		if (Level == 3 || Level == 2)
		{
			const std::size_t Index = static_cast<std::size_t>(Level - 1);
			return {Parameters.Float(Parameter::LungeAcross[Index]), Parameters.Float(Parameter::LungeUp[Index])};
		}
		if (Level < 2)
		{
			return {Parameters.Float(Parameter::LungeAcross[0]), Parameters.Float(Parameter::LungeUp[0])};
		}
		return {0.0f, 0.0f};
	}

	bool FAfterImageShot::FlightEnds(uint32)
	{
		uint32& KindFlags = ShotFlags();
		KindFlags = (KindFlags & ~(Weightless | OutlastsAnimation)) | OutlastsAnimation;
		ObjectFlags[2] |= (1u << 8) | Object2::OffRadar;
		ObjectFlags[1] |= Object1::BodySilent;
		const auto Falls = [this](std::size_t Weight)
		{
			const float Value = Parameters.Float(Weight);
			SetLookGravity(Value);
			this->Gravity = Value;
			VelocityX = TowardZero(VelocityX, Parameters.Float(Parameter::Slowing));
		};
		FRefinedObject* Of = Owner();
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				// It fades in to its tint as it lunges as the thrust's level gives (nothing sets the level: the first's).
				SetFrames(LungeFrames);
				BodySprite.ColourTargets[1] = BodySprite.Colours[1] = TintAt(0);
				BodySprite.ColourTargets[1] = TintAt(static_cast<uint8>(Tint >> 24));
				BodySprite.ColourFades[1] = FadeIn;
				SetAnimation(static_cast<std::size_t>(Level) < 4 ? LevelAnimations[Level] : 0x77);
				const std::array<float, 2> Speed = Lunge();
				VelocityX = Speed[0] * FacingX;
				Body.Ground.VerticalVelocity = Speed[1];
			}
			else if (AnimationEnded())
			{
				Sequence.SetStep(1, 1);
			}
			Falls(Parameter::RiseGravity);
			break;
		case 1:
			AttackId = RisingAttack;
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(Following(BodySprite.Animation, 1));
			}
			else if (0.0f <= Body.Ground.VerticalVelocity)
			{
				Sequence.SetStep(1, 2);
			}
			Falls(Parameter::RiseGravity);
			break;
		case 2:
		{
			bool bLanded = false;
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(Following(BodySprite.Animation, 2));
			}
			else
			{
				bLanded = Grounded();
			}
			// It falls until it lands, its time is out or it nears its owner; but its nearness is measured from itself, so
			// it is always near and its fall ends at once.
			const bool bNear = true;
			if (Of == nullptr || bNear || bLanded || FallLimit <= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, 3);
				SetLookGravity(0.0f);
				Gravity = 0.0f;
				break;
			}
			Falls(Parameter::FallGravity);
			break;
		}
		case 3:
			// It stands where its owner stands, weightless, and fades out as its end plays.
			KindFlags |= Weightless | OutlastsAnimation;
			SetLookGravity(0.0f);
			Gravity = 0.0f;
			if (Of != nullptr)
			{
				const auto& Place = Of->Body.Motion.Position;
				Body.Motion.Position = {Place[0] - NearerX(Place[0], Body.Motion.Position[0]) + Body.Motion.Position[0],
					Place[1]};
			}
			if (Sequence.OnEntry(1, true))
			{
				BodySprite.ColourTargets[1] = TintAt(0);
				BodySprite.ColourFades[1] = FadeOut;
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				SetAnimation(Following(BodySprite.Animation, 3));
			}
			else if (AnimationEnded())
			{
				return true;
			}
			break;
		default:
			break;
		}
		DrawIn();
		return false;
	}

	void FAfterImageShot::DrawIn()
	{
		const FRefinedObject* Of = Owner();
		if (Of == nullptr)
		{
			return;
		}
		// A share that grows with its age to all of it, eased out, squared.
		const float Progress = static_cast<float>(static_cast<int32>(Sequence.Ages()[0]))
			/ static_cast<float>(Parameters.Int(Parameter::DrawInFrames));
		const float Clamped = 0.0f <= Progress ? std::min(1.0f, Progress) : 0.0f;
		const float Eased = 1.0f - (1.0f - Clamped) * (1.0f - Clamped);
		auto& Place = Body.Motion.Position;
		const auto& To = Of->Body.Motion.Position;
		Place[0] = Eased * (Eased * (To[0] - NearerX(To[0], Place[0]))) + Place[0];
		VelocityX = (1.0f - Eased) * VelocityX;
		Place[1] = Place[1] + Eased * (Eased * (To[1] - Place[1]));
	}
}
