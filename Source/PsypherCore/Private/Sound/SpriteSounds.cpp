#include "Sound/SpriteSounds.h"

#include "Presentation/ViewDraw.h"
#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/Sprites/SpriteSoundWindow.h"
#include "Sound/SoundManager.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		using namespace Simulation;

		std::span<const FSoundCueTrack> TracksAt(const FSoundTimeline* Timeline, int16 Animation)
		{
			if (!Timeline || Animation < 0 || static_cast<std::size_t>(Animation) >= Timeline->Animations.size()) { return {}; }
			return Timeline->Animations[Animation];
		}

		bool StartsWithCue(std::span<const FSoundCueTrack> Tracks, int32 Cue, const FSpriteSoundFrame& Frame)
		{
			for (const auto& Track : Tracks)
			{
				for (const auto& Key : Track.Cues)
				{
					if (Key.Step == 0 && Frame.Owner.MapCue(static_cast<int32>(Key.Sound)) == Cue && Key.Action == 0) { return true; }
				}
			}
			return false;
		}

		FSoundPoint Project(const FSprite& Sprite, const FSpriteSoundFrame& Frame, int16 OffsetX, int16 OffsetY)
		{
			const float X = Sprite.Matrix.Rows[3][0] + static_cast<float>(OffsetX);
			const float Y = Sprite.Matrix.Rows[3][1] + static_cast<float>(OffsetY);
			if (!Frame.Clip) { return {X - 640, Y - 360, 0}; }
			const auto Pixels = Multiply(*Frame.Clip, Presentation::ViewportMatrix(0, 0, 1280, 720));
			auto Point = TransformPoint(Pixels, X, Y);
			const auto& M = Pixels.Rows;
			const float W = ((X * M[0][3] + Y * M[1][3]) + 0.0f * M[2][3]) + M[3][3];
			if (W != 0)
			{
				const float Reciprocal = 1.0f / W;
				Point[0] *= Reciprocal;
				Point[1] *= Reciprocal;
			}
			return {Point[0] - 640, Point[1] - 360, 0};
		}
	}

	FSpriteSounds::~FSpriteSounds() { StopBoundSounds(); }

	void FSpriteSounds::StopBoundSounds()
	{
		std::erase_if(Active, [&](const FSpriteSound& Sound) {
			if (Sound.EndsWithAnimation) { Manager.Effects().Stop(Sound.Handle, -1); }
			return Sound.EndsWithAnimation;
		});
	}

	void FSpriteSounds::BeforeStep(const Simulation::FSprite& Sprite)
	{
		using namespace Simulation::SpriteFlags;
		if ((Sprite.Flags & (Playing | NotPlayable)) == Playing && Sprite.Animation != -1) { Before = Sprite.TimeSinceSet; }
		else { StopBoundSounds(); }
	}

	void FSpriteSounds::Step(Simulation::FSprite& Sprite, Simulation::ISpriteEvents* Events, const FSoundTimeline* Timeline,
		const FSpriteSoundFrame& Frame)
	{
		BeforeStep(Sprite);
		Sprite.Step(Events);
		AfterStep(Sprite, Timeline, Frame);
	}

	void FSpriteSounds::AfterStep(const Simulation::FSprite& Sprite, const FSoundTimeline* Timeline,
		const FSpriteSoundFrame& Frame)
	{
		const auto Tracks = TracksAt(Timeline, Sprite.Animation);
		std::erase_if(Active, [&](const FSpriteSound& Sound) {
			if (Sound.Animation == Sprite.Animation || !Sound.EndsWithAnimation) { return false; }
			if (Sound.Loop && StartsWithCue(Tracks, Sound.Cue, Frame)) { return false; }
			Manager.Effects().Stop(Sound.Handle, -1);
			return true;
		});
		if (!Frame.SkipTimeline && Timeline && Sprite.Animation >= 0 &&
			static_cast<std::size_t>(Sprite.Animation) < Timeline->Animations.size())
		{
			if (Frame.PlaceSounds) { Centre = Project(Sprite, Frame, 0, 0); }
			for (const auto& Track : Tracks)
			{
				const auto Window = Simulation::SpriteSoundWindow(Sprite, Track.Sequence, Before);
				for (const auto& Key : Track.Cues)
				{
					if (!Window.Contains(Key.Step)) { continue; }
					const int32 Cue = Frame.Owner.MapCue(static_cast<int32>(Key.Sound));
					if (Cue < 0) { continue; }
					if (Key.Action == 0 && !Frame.DisableStarts)
					{
						Start(Key, Cue, Sprite, Frame, SoundPoint(Sprite, Frame, (Key.Flags & 4) != 0, Key.OffsetX, Key.OffsetY));
					}
					if (Key.Action == 1) { StopFirst(Cue); }
				}
			}
		}
		Follow(Sprite, Frame);
	}

	void FSpriteSounds::Play(const Simulation::FSprite& Sprite, int32 Number, uint8 Level, const FSpriteSoundFrame& Frame)
	{
		const int32 Cue = Frame.Owner.MapCue(Number);
		if (Cue < 0) { return; }
		FSoundCue Key;
		Key.Level = Level;
		Start(Key, Cue, Sprite, Frame, Frame.PlaceSounds ? std::optional(Project(Sprite, Frame, 0, 0)) : std::nullopt);
	}

	void FSpriteSounds::Start(const FSoundCue& Key, int32 Cue, const Simulation::FSprite& Sprite, const FSpriteSoundFrame& Frame,
		const std::optional<FSoundPoint>& Point)
	{
		if (Manager.IsOverBudget()) { return; }
		const bool Loop = Manager.IsLoop(Cue);
		if (Loop && std::any_of(Active.begin(), Active.end(), [Cue](const auto& Sound) { return Sound.Cue == Cue; })) { return; }
		if (!Frame.Owner.Accepts(Cue)) { return; }
		const int32 Handle = Manager.Effects().Play(Cue, -1, Point ? &*Point : nullptr, Key.Level ? Key.Level : 127, 0, Frame.Undamped);
		if (Handle != 0)
		{
			Active.push_back({static_cast<uint32>(Handle), Cue, Sprite.Animation, Loop, Loop || (Key.Flags & 1),
				(Key.Flags & 4) != 0, (Key.Flags & 2) != 0, Key.OffsetX, Key.OffsetY});
		}
	}

	std::optional<FSoundPoint> FSpriteSounds::SoundPoint(const Simulation::FSprite& Sprite, const FSpriteSoundFrame& Frame,
		bool Unplaced, int16 X, int16 Y) const
	{
		if (!Frame.PlaceSounds || Unplaced) { return {}; }
		return X || Y ? Project(Sprite, Frame, X, Y) : Centre;
	}

	void FSpriteSounds::StopFirst(int32 Cue)
	{
		const auto Match = std::find_if(Active.begin(), Active.end(), [Cue](const auto& Sound) { return Sound.Cue == Cue; });
		if (Match == Active.end()) { return; }
		Manager.Effects().Stop(Match->Handle, -1);
		Active.erase(Match);
	}

	void FSpriteSounds::Mute()
	{
		std::erase_if(Active, [&](const FSpriteSound& Sound) { return Manager.Effects().IsDone(Sound.Handle); });
		for (const auto& Sound : Active) { Manager.Effects().Mute(Sound.Handle); }
	}

	void FSpriteSounds::Follow(const Simulation::FSprite& Sprite, const FSpriteSoundFrame& Frame)
	{
		const bool Hidden = !AllowHidden && Frame.Owner.Muted(Sprite.Colours[0].A, Sprite.Animation);
		AllowHidden = false;
		auto& Effects = Manager.Effects();
		std::erase_if(Active, [&](const FSpriteSound& Sound) { return Effects.IsDone(Sound.Handle); });
		for (const auto& Sound : Active)
		{
			if (Sound.FollowsSpeed)
			{
				const float Speed = static_cast<float>(Sprite.Speed) * 0.001f;
				const float Pitch = Simulation::Logf(Speed) * 1200 / Simulation::Logf(2);
				Effects.SetPitch(Sound.Handle, Simulation::MinimumOf(1200, Simulation::MaximumOf(-1200, Pitch)));
			}
			if (Hidden) { Effects.Mute(Sound.Handle); continue; }
			const auto Point = SoundPoint(Sprite, Frame, Sound.Unplaced, Sound.OffsetX, Sound.OffsetY);
			Effects.Move(Sound.Handle, Point ? &*Point : nullptr);
		}
	}
}
