#pragma once

#include <SDL3/SDL_events.h>

#if defined(SDL_PLATFORM_ANDROID)
#include <aaudio/AAudio.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>

namespace SdlKit
{
	/**
	 * A stereo sound heard through Android's AAudio, on whose own thread the samples are made, as many at a time as it asks for. That
	 * differs from start to start: the few quick ways to the speaker are shared by all that runs on the phone, and without one of
	 * them it wants a fiftieth of a second at once. SDL's own output holds three small chunks ready between two threads, too little
	 * then, and fills the rest with silence.
	 */
	class FAndroidSound
	{
	public:
		/** Fills Samples, left and right in turn, with the sound that comes next. */
		using FRender = std::function<void(std::span<std::int16_t> Samples)>;

		/** Held until SetHeld lets it go. Null where it cannot be had. */
		static std::unique_ptr<FAndroidSound> Open(int SampleRate, FRender Render);

		~FAndroidSound();
		FAndroidSound(const FAndroidSound&) = delete;
		FAndroidSound& operator=(const FAndroidSound&) = delete;

		void SetHeld(bool bHeld);
		void SetMuted(bool bMuted) { bIsMuted = bMuted; }
		/** Another way to the speaker is looked for where the last one is gone, as when headphones are plugged in. */
		void KeepUp();

		/** What it is, for a log. */
		std::string Told() const;

	private:
		FAndroidSound(int InSampleRate, FRender InRender) : SampleRate(InSampleRate), Render(std::move(InRender)) {}

		static aaudio_data_callback_result_t Fill(AAudioStream* From, void* Sound, void* Samples, std::int32_t Frames);
		static void Lose(AAudioStream* From, void* Sound, aaudio_result_t Error);
		/** Still while the program is not in front, where nothing moves on that could be heard. */
		static bool SDLCALL Follow(void* Sound, SDL_Event* Event);

		bool OpenStream();
		void CloseStream();
		/** It goes or stands, as it is to by now. */
		void Pace();

		const int SampleRate;
		const FRender Render;
		AAudioStream* Stream = nullptr;
		bool bIsHeld = true, bBehind = false, bGoes = false;
		std::uint64_t LastTried = 0;
		std::atomic<bool> bIsMuted{false}, bLost{false};
		/** How often its thread was too late so far. */
		std::int32_t Late = 0;
	};
}
#endif
