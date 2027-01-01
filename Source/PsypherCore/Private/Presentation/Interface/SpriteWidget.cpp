#include "Presentation/Interface/SpriteWidget.h"

#include <algorithm>

namespace Psypher::Presentation
{
	using namespace Simulation;

	FSpriteWidget::FSpriteWidget(const FSpriteSheet& Sheet, int32 Animation) : Picture(Sheet.Picture), Sounds(Sheet.Sounds)
	{
		Sprite.Set = Sheet.Sprites;
		Sprite.Flags |= SpriteFlags::Playing;
		Sprite.SetAnimation(Animation, 0.0f, nullptr);
	}

	void FSpriteWidget::Change(int32 Animation)
	{
		if (Sprite.Animation != Animation)
		{
			Sprite.SetAnimation(Animation, 0.0f, nullptr);
		}
	}

	void FSpriteWidget::Restart(int32 Animation, float Pace)
	{
		Sprite.SetAnimation(Animation, 0.0f, nullptr);
		Sprite.Speed = static_cast<int32>(Pace * 1000.0f);
	}

	void FSpriteWidget::Mirror(bool bMirrored)
	{
		Sprite.Flags = bMirrored ? Sprite.Flags | SpriteFlags::MirrorX : Sprite.Flags & ~SpriteFlags::MirrorX;
	}

	bool FSpriteWidget::Over() const
	{
		return (Sprite.Flags & SpriteFlags::Marked) != 0 || Sprite.MainTrackTurnedBack();
	}

	int32 FSpriteWidget::Length() const { return Sprite.SequenceDuration(Sprite.Animation); }

	void FSpriteWidget::StandAt(float Share)
	{
		StandAtTime(Share * static_cast<float>(Sprite.SequenceDuration(Sprite.Animation)));
	}

	void FSpriteWidget::StandAtTime(float Steps) { Sprite.SetAnimation(Sprite.Animation, Steps, nullptr); }

	FSpriteTrack* FSpriteWidget::Track(int32 Index)
	{
		return Index >= 0 && static_cast<std::size_t>(Index) < Sprite.Tracks.size() ? &Sprite.Tracks[static_cast<std::size_t>(Index)] : nullptr;
	}

	const FSpriteSequence* FSpriteWidget::Sequence(int32 Index) const
	{
		if (Sprite.Set == nullptr || Index < 0 || static_cast<std::size_t>(Index) >= Sprite.Tracks.size())
		{
			return nullptr;
		}
		const std::size_t Number = Sprite.Tracks[static_cast<std::size_t>(Index)].Sequence;
		return Number < Sprite.Set->Sequences.size() ? &Sprite.Set->Sequences[Number] : nullptr;
	}

	void FSpriteWidget::ShowTrack(int32 Index, bool bShown)
	{
		Sprite.ShowTrack(Index, bShown);
	}

	void FSpriteWidget::HideTracks()
	{
		for (std::size_t Index = 0; Index < Sprite.Tracks.size(); ++Index)
		{
			ShowTrack(static_cast<int32>(Index), false);
		}
	}

	void FSpriteWidget::PauseTrack(int32 Index, bool bPaused)
	{
		if (FSpriteTrack* Found = Track(Index))
		{
			Found->Flags = static_cast<uint16>(bPaused ? Found->Flags | SpriteTrackFlags::Paused
				: Found->Flags & ~SpriteTrackFlags::Paused);
		}
	}

	void FSpriteWidget::PauseTracks()
	{
		for (std::size_t Index = 0; Index < Sprite.Tracks.size(); ++Index)
		{
			PauseTrack(static_cast<int32>(Index));
		}
	}

	void FSpriteWidget::SetTracksKey(int32 Key)
	{
		for (std::size_t Index = 0; Index < Sprite.Tracks.size(); ++Index)
		{
			SetTrackKey(static_cast<int32>(Index), Key);
		}
	}

	void FSpriteWidget::SetTrackKey(int32 Index, int32 Key)
	{
		FSpriteTrack* Found = Track(Index);
		const FSpriteSequence* Path = Sequence(Index);
		if (Found == nullptr || Path == nullptr)
		{
			return;
		}
		Found->Key = static_cast<int16>(Key < 0 || Path->Keys + Found->Start <= Key ? 0 : Key);
		const int32 Relative = Found->Start + Found->Key;
		const std::size_t Number = static_cast<std::size_t>(Path->FirstKey + Relative);
		if (0 <= Relative && Relative < Path->Keys && Number < Sprite.Set->Keys.size())
		{
			Found->Duration = Sprite.Set->Keys[Number].Duration;
			Found->Remaining = Found->Duration * 1000;
		}
	}

	void FSpriteWidget::SetTrackShare(int32 Index, int32 Hundredths)
	{
		FSpriteTrack* Found = Track(Index);
		const FSpriteSequence* Path = Sequence(Index);
		if (Found == nullptr || Path == nullptr)
		{
			return;
		}
		// Each keyframe but the last covers an equal part of the hundred, gone through as its time runs.
		const int32 Part = 100 / std::max(Path->Keys - 1, 1);
		SetTrackKey(Index, Hundredths / Part);
		Found->Remaining = (Part - Hundredths % Part) * 1000;
	}

	void FSpriteWidget::ShowNumber(int32 LastDigitTrack, int32 Value, int32 MostDigits)
	{
		for (int32 Digit = 0; Digit < MostDigits && 0 < Value; ++Digit, Value /= 10)
		{
			ShowTrack(LastDigitTrack - Digit);
			SetTrackKey(LastDigitTrack - Digit, Value % 10);
		}
	}

	void FSpriteWidget::DrawOwn(FDisplayList& List, const FPlaced& At)
	{
		Sprite.Matrix = At.World;
		if ((Sprite.Flags & SpriteFlags::MirrorX) != 0)
		{
			for (float& Value : Sprite.Matrix.Rows[0]) { Value = -Value; }
		}
		Sprite.Colours[0] = {At.Colour[0], At.Colour[1], At.Colour[2], At.Colour[3]};
		Sprite.DisplayList = static_cast<int16>(At.View);
		Sprite.Priority = At.Layer;
		Sprite.Pose();
		QueueSpriteDraws(List, Sprite, Look, Picture);
	}

	void FSpriteWidget::StepOwn() { Voice.Step(Sounds, Sprite, nullptr, {}); }

	int32 DigitCount(int32 Value)
	{
		int32 Count = 1;
		for (; 9 < Value; Value /= 10)
		{
			++Count;
		}
		return Count;
	}
}
