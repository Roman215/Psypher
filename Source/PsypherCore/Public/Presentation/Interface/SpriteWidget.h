#pragma once

#include "Presentation/Interface/InterfaceArtwork.h"
#include "Presentation/Interface/Widget.h"
#include "Presentation/SpriteSubmission.h"
#include "Simulation/Sprites/Sprite.h"
#include "Sound/StageSounds.h"

namespace Psypher::Presentation
{
	/** A part that is an animation: of the interface's own sprites, or of another sheet. */
	class FSpriteWidget : public FWidget
	{
	public:
		PSYPHERCORE_API FSpriteWidget(const FSpriteSheet& Sheet, int32 Animation);
		FSpriteWidget(const FInterfaceArtwork& Artwork, int32 Animation) : FSpriteWidget(Artwork.Sprites, Animation) {}

		/** Played from its start, unless it plays already. */
		PSYPHERCORE_API void Change(int32 Animation);
		int32 Playing() const { return Sprite.Animation; }
		/** An animation of its sheet's by name; -1: there is none. */
		int32 Named(std::string_view Name) const { return Sprite.FindAnimation(Name); }
		/** Played from its start at a pace, whatever plays; a number the sheet has not shows nothing. */
		PSYPHERCORE_API void Restart(int32 Animation, float Pace = 1.0f);
		/** The pace it plays at from now. */
		void SetPace(float Pace) { Sprite.Speed = static_cast<int32>(Pace * 1000.0f); }
		/** Its place among what its layer draws, the least first. */
		void SetDepth(int32 Depth) { Sprite.Depth = Depth; }
		/** Turned the other way across. */
		PSYPHERCORE_API void Mirror(bool bMirrored);
		/** Its colours mixed with another by so much of 255; none, as they are. */
		void SetFog(uint8 Amount, const std::array<uint8, 3>& Into)
		{
			Look.FogColours[0] = {Into[0], Into[1], Into[2], 0xFF};
			Look.FogSwitch = Amount != 0 ? 1 : 0;
			Look.FogAmount = Amount;
		}
		/** Its colours whitened by so much of 255. */
		void Whiten(uint8 Amount)
		{
			Look.FogSwitch = Amount != 0 ? 1 : 0;
			Look.FogBlend = Amount;
		}
		/** Drawn under a mask, or as it is. */
		void SetMask(const std::optional<FScreenMask>& Mask) { Look.Mask = Mask; }
		/** Where the edge of the original's screen cuts it off it goes on to a wider one's. */
		void RunOn() { Look.bRunsOn = true; }
		/** The same for a picture moved across the screen: it goes on only from the ends of the whole of it. */
		void RunOnWhole() { Look.bRunsOn = Look.bWhole = true; }
		/** What its keyframes add to its place moves it among its view's layers, never into another view. */
		void KeepInView() { Sprite.Flags |= Simulation::SpriteFlags::OffsetPriority; }
		/** It has played through: a keyframe that marks its end has passed, or it turned back or stopped. */
		PSYPHERCORE_API bool Over() const;
		/** Its animation's length in steps. */
		PSYPHERCORE_API int32 Length() const;
		/** The animation stands at a share of its length (0 to 1). */
		PSYPHERCORE_API void StandAt(float Share);
		/** The same at a time in steps. */
		PSYPHERCORE_API void StandAtTime(float Steps);

		/** Its tracks, by number: shown or not, stopped or let run, set to one of their keyframes (past its last: the
		 * first), or to a share of all of them in hundredths. */
		int32 TrackCount() const { return static_cast<int32>(Sprite.Tracks.size()); }
		PSYPHERCORE_API void ShowTrack(int32 Track, bool bShown = true);
		PSYPHERCORE_API void HideTracks();
		PSYPHERCORE_API void PauseTrack(int32 Track, bool bPaused = true);
		PSYPHERCORE_API void PauseTracks();
		PSYPHERCORE_API void SetTrackKey(int32 Track, int32 Key);
		PSYPHERCORE_API void SetTrackShare(int32 Track, int32 Hundredths);
		/** Every track set to one of its keyframes. */
		PSYPHERCORE_API void SetTracksKey(int32 Key);
		/** A number on a run of tracks that each hold the ten digits: its last digit on one, the others on those before
		 * it. The tracks of the digits it has not are left as they are. */
		PSYPHERCORE_API void ShowNumber(int32 LastDigitTrack, int32 Value, int32 MostDigits);

	protected:
		PSYPHERCORE_API void DrawOwn(FDisplayList& List, const FPlaced& At) override;
		PSYPHERCORE_API void StepOwn() override;

	private:
		Simulation::FSpriteTrack* Track(int32 Index);
		const FSpriteSequence* Sequence(int32 Index) const;

		Simulation::FSprite Sprite;
		FSpriteLook Look;
		uint32 Picture = 0;
		const FStageSounds* Sounds = nullptr;
		FSpriteVoice Voice;
	};

	/** How many digits a number is written in. */
	PSYPHERCORE_API int32 DigitCount(int32 Value);
}
