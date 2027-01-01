#include "Kit/SoundOutput.h"

#include "Kit/AndroidSound.h"

#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_stdinc.h>

#include <algorithm>

namespace SdlKit
{
	namespace
	{
#if defined(SDL_PLATFORM_ANDROID)
		/** What SDL would play through is Android's newer sound, which is heard without it. */
		bool IsNewerSound()
		{
			const char* const Driver = SDL_GetCurrentAudioDriver();
			return Driver != nullptr && SDL_strcasecmp(Driver, "AAudio") == 0;
		}

		void TakeOlderSound()
		{
			SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "openslES");
			SDL_QuitSubSystem(SDL_INIT_AUDIO);
			SDL_InitSubSystem(SDL_INIT_AUDIO);
		}
#endif
	}

	FSoundOutput::FSoundOutput(FRender InRender) : Render(std::move(InRender)) {}

	std::unique_ptr<FSoundOutput> FSoundOutput::Open(int SampleRate, FRender Render)
	{
		std::unique_ptr<FSoundOutput> Output(new FSoundOutput(std::move(Render)));
#if defined(SDL_PLATFORM_ANDROID)
		if (IsNewerSound())
		{
			Output->Own = FAndroidSound::Open(SampleRate, Output->Render);
			if (Output->Own) { return Output; }
			TakeOlderSound();
		}
#endif
		const SDL_AudioSpec Spec{SDL_AUDIO_S16, 2, SampleRate};
		Output->Stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &Spec, &FSoundOutput::Feed, Output.get());
		if (Output->Stream == nullptr)
		{
			return nullptr;
		}
		return Output;
	}

	FSoundOutput::~FSoundOutput()
	{
		// Destroying the stream waits for its callback to return, so the sound outlives every use of it.
		SDL_DestroyAudioStream(Stream);
	}

	std::string FSoundOutput::Told() const
	{
#if defined(SDL_PLATFORM_ANDROID)
		if (Own) { return Own->Told(); }
#endif
		const char* const Driver = SDL_GetCurrentAudioDriver();
		return Driver != nullptr ? Driver : "nothing";
	}

	void FSoundOutput::KeepUp()
	{
#if defined(SDL_PLATFORM_ANDROID)
		if (Own) { Own->KeepUp(); }
#endif
	}

	void FSoundOutput::SetHeld(bool bHeld)
	{
#if defined(SDL_PLATFORM_ANDROID)
		if (Own) { return Own->SetHeld(bHeld); }
#endif
		if (bHeld)
		{
			SDL_PauseAudioStreamDevice(Stream);
		}
		else
		{
			SDL_ResumeAudioStreamDevice(Stream);
		}
	}

	void FSoundOutput::SetMuted(bool bMuted)
	{
#if defined(SDL_PLATFORM_ANDROID)
		if (Own) { return Own->SetMuted(bMuted); }
#endif
		SDL_SetAudioStreamGain(Stream, bMuted ? 0.0f : 1.0f);
	}

	void SDLCALL FSoundOutput::Feed(void* Output, SDL_AudioStream* Stream, int Wanted, int)
	{
		FSoundOutput& Self = *static_cast<FSoundOutput*>(Output);
		constexpr int SampleBytes = 2 * static_cast<int>(sizeof(std::int16_t));
		for (int Samples = Wanted / SampleBytes; Samples > 0;)
		{
			const int Made = std::min(Samples, ChunkSamples);
			const std::span<std::int16_t> Filled(Self.Chunk.data(), static_cast<std::size_t>(Made) * 2);
			Self.Render(Filled);
			SDL_PutAudioStreamData(Stream, Filled.data(), Made * SampleBytes);
			Samples -= Made;
		}
	}
}
