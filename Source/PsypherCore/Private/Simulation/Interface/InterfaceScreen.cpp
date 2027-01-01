#include "Simulation/Interface/InterfaceScreen.h"

#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** A character's animations past the character's before. */
		constexpr int32 CharacterStride = 22, Characters = 5;
	}

	void FScreenSprite::SetAnimations(const FSpriteAnimationSet* Set)
	{
		Sprite = {};
		Sprite.Set = Set;
		Number = -1;
	}

	void FScreenSprite::Change(int32 Animation)
	{
		if (Number != Animation)
		{
			Restart(Animation, 1.0f);
		}
	}

	void FScreenSprite::Restart(int32 Animation, float Pace)
	{
		Number = Animation;
		Events.BeginAnimation();
		if (Sprite.Set == nullptr)
		{
			return;
		}
		Sprite.SetAnimation(Animation, 0.0f, &Events);
		Sprite.Speed = static_cast<int32>(Pace * 1000.0f);
		Sprite.Flags |= Simulation::SpriteFlags::Playing;
	}

	void FScreenSprite::SetPace(float Pace)
	{
		Sprite.Speed = static_cast<int32>(Pace * 1000.0f);
	}

	void FScreenSprite::FadeColour(FSpriteColour Target, int16 Frames)
	{
		Sprite.ColourTargets[0] = Target;
		Sprite.ColourFades[0] = Frames;
	}

	void FScreenSprite::SetColour(FSpriteColour Colour)
	{
		Sprite.Colours[0] = Colour;
		Sprite.ColourTargets[0] = Colour;
		Sprite.ColourFades[0] = 0;
	}

	void FScreenSprite::SetAlpha(uint8 Alpha)
	{
		Sprite.Colours[0].A = Alpha;
	}

	void FScreenSprite::HideTracks()
	{
		for (Simulation::FSpriteTrack& Track : Sprite.Tracks)
		{
			Track.Flags |= Simulation::SpriteTrackFlags::Hidden | Simulation::SpriteTrackFlags::Paused;
		}
	}

	void FScreenSprite::ShowTrack(int32 Track)
	{
		if (0 <= Track && Track < TrackCount())
		{
			Simulation::FSpriteTrack& Shown = Sprite.Tracks[static_cast<std::size_t>(Track)];
			Shown.Flags &= static_cast<uint16>(~(Simulation::SpriteTrackFlags::Hidden | Simulation::SpriteTrackFlags::Paused));
		}
	}

	void FScreenSprite::Pose(const Simulation::FMatrix44& Matrix, int16 View, int32 Order)
	{
		if (!Posable())
		{
			return;
		}
		Sprite.Matrix = Matrix;
		Sprite.DisplayList = View;
		Sprite.Priority = Order;
		Sprite.Update(false, nullptr);
	}

	bool FScreenSprite::Posable() const
	{
		return Sprite.Set != nullptr && (Sprite.Flags & Simulation::SpriteFlags::Playing) != 0 &&
			(Sprite.Flags & Simulation::SpriteFlags::Hidden) == 0;
	}

	bool FScreenSprite::Shown() const
	{
		return (Sprite.Flags & Simulation::SpriteFlags::Shown) != 0;
	}

	bool FScreenSprite::PlacedExtent(std::array<float, 4>& Out) const
	{
		if (Sprite.Set == nullptr || Sprite.Animation < 0 ||
			Sprite.Set->Animations.size() <= static_cast<std::size_t>(Sprite.Animation))
		{
			return false;
		}
		// Its corners placed by the matrix, each a sum in the program's order.
		const std::array<float, 4>& Extent = Sprite.Set->Animations[static_cast<std::size_t>(Sprite.Animation)].Bounds;
		const float X0 = std::min(Extent[0], Extent[2]), X1 = std::max(Extent[0], Extent[2]);
		const float Y0 = std::min(Extent[1], Extent[3]), Y1 = std::max(Extent[1], Extent[3]);
		const auto& M = Sprite.Matrix.Rows;
		constexpr float Far = 100000.0f;
		Out = {Far, Far, -Far, -Far};
		for (const auto& [X, Y] : {std::array<float, 2>{X0, Y0}, {X1, Y0}, {X1, Y1}, {X0, Y1}})
		{
			const float PlacedX = M[3][0] + X * M[0][0] + Y * M[1][0];
			const float PlacedY = M[3][1] + X * M[0][1] + Y * M[1][1];
			Out = {std::min(PlacedX, Out[0]), std::min(PlacedY, Out[1]), std::max(PlacedX, Out[2]),
				std::max(PlacedY, Out[3])};
		}
		return true;
	}

	void FScreenSprite::Step()
	{
		if (Sprite.Set != nullptr && 0 <= Number)
		{
			Sprite.Step(&Events);
		}
	}

	bool FScreenSprite::Signalled() const
	{
		return Sprite.Set == nullptr || (Events.Flags & 32u) != 0;
	}

	bool FScreenSprite::Marked() const
	{
		return Sprite.Set == nullptr || (Sprite.Flags & Simulation::SpriteFlags::Marked) != 0;
	}

	bool FScreenSprite::MarkedThisStep() const
	{
		return Sprite.Set == nullptr || (Sprite.Flags & Simulation::SpriteFlags::MarkedThisStep) != 0;
	}

	bool FScreenSprite::TurnedBack() const
	{
		return Sprite.Set == nullptr || Sprite.MainTrackTurnedBack();
	}

	bool FScreenFrame::Pressed(ELogicalInput Input) const
	{
		return !Screens.Message.Waits() && !Objects.Lessons.ShutsMenuKeys() && Inputs.Pressed(Input);
	}

	bool FScreenFrame::Held(ELogicalInput Input) const
	{
		return !Screens.Message.Waits() && !Objects.Lessons.ShutsMenuKeys() && Inputs.Held(Input);
	}

	bool FScreenFrame::Repeated(ELogicalInput Input) const
	{
		return !Screens.Message.Waits() && !Objects.Lessons.ShutsMenuKeys() && Inputs.Repeated(Input);
	}

	float FScreenFrame::Value(ELogicalInput Input) const
	{
		return !Screens.Message.Waits() && !Objects.Lessons.ShutsMenuKeys() ? Inputs[Input].Value : 0.0f;
	}

	void FScreenFrame::PlaySound(int32 Number) const { Objects.PlaySound(Number); }

	bool FScreenFrame::Answer(bool bAccepted) const
	{
		PlaySound(bAccepted ? MenuSound::Decided : MenuSound::Refused);
		return bAccepted;
	}

	void FScreenFrame::Refuse(int32 Message) const
	{
		Screens.Message.Show(Message);
		PlaySound(MenuSound::Refused);
	}

	FInterfaceScreen::FInterfaceScreen()
	{
		Sequence.SetStep(0, ScreenStep::Closed);
	}

	void FInterfaceScreen::Logic(FScreenFrame& Frame)
	{
		if (bPaused)
		{
			return;
		}
		if (!bLogicHeld)
		{
			Sequence.Update([this, &Frame](ESequencePhase Phase)
			{
				if (Phase == ESequencePhase::Step)
				{
					Turn(Frame);
				}
				return true;
			});
		}
		Carry(Frame);
	}

	void FInterfaceScreen::Finish()
	{
		if (!bPaused)
		{
			FinishPictures();
		}
	}

	void FInterfaceScreen::Turn(FScreenFrame& Frame)
	{
		const uint16 Current = Step();
		switch (Current)
		{
		case ScreenStep::Made:
			Sequence.SetStep(0, ScreenStep::Closed);
			break;
		case ScreenStep::Closed:
			bCloseAsked = false;
			WhileClosed(Frame);
			if (bOpenAsked)
			{
				Sequence.SetStep(0, ScreenStep::Opening);
			}
			break;
		case ScreenStep::Opening:
			bOpenAsked = false;
			WhileOpening(Frame);
			break;
		case ScreenStep::Closing:
			bOpenAsked = bCloseAsked = false;
			WhileClosing(Frame);
			break;
		default:
			if (bCloseAsked)
			{
				Sequence.SetStep(0, ScreenStep::Closing);
				return;
			}
			if (Current == ScreenStep::Running)
			{
				WhileRunning(Frame);
			}
			break;
		}
		InStep(Frame, Current);
	}

	int32 CharacterAnimation(int32 Animation, const FRefinedPlayer& Player)
	{
		const int32 Character = Player.Character;
		return 0 <= Character && Character < Characters ? Animation + Character * CharacterStride : Animation;
	}
}
