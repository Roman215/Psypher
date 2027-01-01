#include "SaberLightning.h"

#include "Presentation/RefinedSpritePlacement.h"
#include "Simulation/Math/TableArctangent.h"

#include <cmath>
#include <numbers>

namespace Psypher
{
	namespace
	{
		constexpr int32 GatheringLook = 0x7F, CaughtLook = 0x80, BladeLook = 0x81;
		constexpr int32 Layer = 6;
		constexpr int32 FadeFrames = 20;
		/** The length of blade its look is drawn for. */
		constexpr float LookLength = 15.0f;
	}

	void FSaberLightning::Show(bool bShown)
	{
		Sprite.ColourTargets[0] = {255, 255, 255, static_cast<uint8>(bShown ? 255 : 0)};
		Sprite.ColourFades[0] = FadeFrames;
	}

	void FSaberLightning::Play(int32 Animation)
	{
		if (Sprite.Animation != Animation)
		{
			SetRefinedSpritePose(Sprite, Animation, 0.0f, &Events);
		}
	}

	void FSaberLightning::Step(const FSpriteAnimationSet& Animations, const FBearer& Bearer)
	{
		Sequence.Update([&](ESequencePhase Phase)
		{
			if (Phase != ESequencePhase::Step)
			{
				return true;
			}
			switch (Sequence.Steps()[1])
			{
			case Unmade:
				Sprite.Set = &Animations;
				Sprite.Priority = Layer;
				Sprite.Flags |= Simulation::SpriteFlags::Playing;
				Sequence.SetStep(1, None);
				break;
			case Gathering:
				Play(GatheringLook);
				if (!Bearer.bUsesSkill)
				{
					Sequence.SetStep(1, None);
				}
				break;
			case Caught:
				Play(CaughtLook);
				if (Bearer.bSaberDrawn)
				{
					Sequence.SetStep(1, Settling);
				}
				break;
			case Settling:
				if (Bearer.bSaberDrawn)
				{
					Play(BladeLook);
					Sequence.SetStep(1, AlongBlade);
					Sequence.StopRepeating = true;
				}
				break;
			case AlongBlade:
				if (!Bearer.bSaberDrawn)
				{
					Sequence.SetStep(1, None);
				}
				break;
			default:
				break;
			}
			return true;
		});
	}

	void FSaberLightning::Pose(const FHeld& Held)
	{
		const uint16 Step = Sequence.Steps()[1];
		bHidden = Step <= None || (Step == AlongBlade && !Held.Blade);
		if (bHidden)
		{
			return;
		}
		Presentation::FRefinedSpritePlacement Placement;
		Placement.Position = Held.Place;
		if (Step == AlongBlade)
		{
			// From the hilt to the point, turned and stretched with it.
			const auto& [Hilt, Point] = *Held.Blade;
			const float Across = Point[0] - Hilt[0], Down = Point[1] - Hilt[1];
			float Turn = static_cast<float>(Simulation::TableArctangent(Down, Across)) * 9.58738e-05f;
			if (Held.Facing < 0.0f)
			{
				Turn = std::numbers::pi_v<float> + Turn;
			}
			Placement.Position = Hilt;
			Placement.Rotation[2] = Turn;
			Stretch = std::sqrt(Across * Across + Down * Down) / LookLength;
		}
		Placement.Scale = {Stretch, 1.0f};
		if (Held.Facing < 0.0f)
		{
			Sprite.Flags |= Simulation::SpriteFlags::MirrorX;
		}
		else
		{
			Sprite.Flags &= ~Simulation::SpriteFlags::MirrorX;
		}
		Sprite.DisplayList = static_cast<int16>(Held.View);
		Sprite.Matrix = Presentation::RefinedSpriteMatrix(Placement, Sprite.Flags);
		Sprite.Pose();
	}

	void FSaberLightning::Advance(const FStageSounds* Sounds)
	{
		if (Sprite.Set != nullptr && 0 <= Sprite.Animation)
		{
			FSpriteSoundFrame Heard;
			Heard.PlaceSounds = true;
			Voice.Step(Sounds, Sprite, &Events, Heard);
		}
	}
}
