#pragma once

#include <SDL3/SDL_audio.h>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>

namespace SdlKit
{
	class FAndroidSound;

	/**
	 * A stereo sound heard through the platform's default playback device: SDL's audio thread pulls the samples as the device
	 * wants them, as many at a time as it does; on Android the system's own thread, past SDL.
	 */
	class FSoundOutput
	{
	public:
		/** Fills Samples, left and right in turn, with the sound that comes next; on the audio thread. */
		using FRender = std::function<void(std::span<std::int16_t> Samples)>;

		/** Held until SetHeld lets it go. Null where there is no device to play through (SDL_GetError says why). */
		static std::unique_ptr<FSoundOutput> Open(int SampleRate, FRender Render);

		~FSoundOutput();
		FSoundOutput(const FSoundOutput&) = delete;
		FSoundOutput& operator=(const FSoundOutput&) = delete;

		/** What it is heard through, for a log. */
		std::string Told() const;
		/** Called now and then: a way to the speaker that is gone is replaced, where SDL does not see to it. */
		void KeepUp();

		/** Silent and still while held. */
		void SetHeld(bool bHeld);
		/** Unheard while it goes on. */
		void SetMuted(bool bMuted);

	private:
		/** The most samples made at a time: no more than the device asks for. */
		static constexpr int ChunkSamples = 2048;

		explicit FSoundOutput(FRender InRender);

		static void SDLCALL Feed(void* Output, SDL_AudioStream* Stream, int Wanted, int Total);

		FRender Render;
		SDL_AudioStream* Stream = nullptr;
#if defined(SDL_PLATFORM_ANDROID)
		std::unique_ptr<FAndroidSound> Own;
#endif
		std::array<std::int16_t, ChunkSamples * 2> Chunk{};
	};
}
