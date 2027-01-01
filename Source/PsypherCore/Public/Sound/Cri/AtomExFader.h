#pragma once

#include "Foundation/Types.h"

namespace Psypher::Cri
{
	/**
	 * A fader a player of the sound library may have attached: each start fades the new playback in and the one before
	 * out, a stop fades the playing one out, and a playback faded out is stopped once its fade and an end delay have
	 * passed. Its volume is the fader's factor (EAtomExParameter::FaderVolume) the library gives each playback it fades,
	 * linear in its time. A playback it fades in is held (paused) until its fade has begun, which waits for it to be
	 * served; a stop always fades from where the fade in had reached, and stops at once a playback not yet heard.
	 *
	 * Its times are milliseconds of the library's clock, a step a server call by the milliseconds since the last (at most
	 * 67).
	 */
	struct FAtomExFader
	{
		/** The playback it last faded in, before any start (none), and once a stop has faded it out. */
		static constexpr uint32 NoPlayback = 0;
		static constexpr uint32 FadedOut = ~0u;
		/** The most milliseconds a step takes from the clock, however long since the last. */
		static constexpr int32 MostStep = 67;

		enum class EStatus : uint8
		{
			Stopped,
			/** Waiting for the playback it fades in to be served. */
			Starting,
			Fading,
			Done,
		};

		/** As the game may set them: the fade in's and out's lengths, and the end delay before a faded playback stops. */
		int32 InTime = 0;
		int32 OutTime = 500;
		int32 EndDelay = 500;

		uint32 Current = NoPlayback;
		uint32 Previous = NoPlayback;

		/** The fade under way: set at each start and stop. */
		EStatus Status = EStatus::Stopped;
		bool bFading = false;
		bool bPaused = false;
		bool bPreviousStopped = false;
		/** Its milliseconds since it began, and those it was begun with. */
		int32 Time = 0;
		int32 FadeInTime = 0;
		int32 FadeOutTime = 0;
		int32 FadeEndDelay = 0;
		/** Where the fade in has reached, and the fade out; the volume the fade out began from. */
		float InVolume = 0.0f;
		float OutVolume = 0.0f;
		float OutFrom = 0.0f;

		/** A fade begun from OutFrom, of these lengths: waiting for the playback faded in. */
		void Begin(float From, int32 In, int32 Out, int32 Delay)
		{
			bFading = true;
			OutFrom = From;
			FadeInTime = In;
			FadeOutTime = Out;
			FadeEndDelay = Delay;
			bPreviousStopped = false;
			InVolume = 0.0f;
			OutVolume = From;
			Status = EStatus::Starting;
		}

		/** The volume of a fader's place in its fade: within 0 to 1 (linear, the only curve the game uses). */
		static float Curve(float Value)
		{
			if (!(Value >= 0.0f))
			{
				return 0.0f;
			}
			return Value > 1.0000153f ? 1.0f : Value;
		}
	};
}
