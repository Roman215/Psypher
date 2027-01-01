#include "Kit/AndroidSound.h"

#if defined(SDL_PLATFORM_ANDROID)
#include <SDL3/SDL_loadso.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <utility>

namespace SdlKit
{
	namespace
	{
		constexpr std::int32_t Channels = 2;
		/** The bursts that wait to be played: one more each time it was too late. */
		constexpr std::int32_t FirstBursts = 2;
		/** The milliseconds until another way to the speaker is tried once one is gone. */
		constexpr std::uint64_t BetweenTries = 250;

		/** The quickest way to the speaker, memory shared with its driver, is left alone: some phones offer it, take a second over it and
		 * then play nothing through it. The usual one is a few milliseconds longer. */
		void KeepToUsualWay()
		{
			constexpr int Never = 1;
			using FSetPolicy = int (*)(int);
			SDL_SharedObject* const Library = SDL_LoadObject("libaaudio.so");
			if (const auto SetPolicy = Library != nullptr ? reinterpret_cast<FSetPolicy>(SDL_LoadFunction(Library, "AAudio_setMMapPolicy")) : nullptr) { SetPolicy(Never); }
			SDL_UnloadObject(Library);
		}
	}

	std::unique_ptr<FAndroidSound> FAndroidSound::Open(int SampleRate, FRender Render)
	{
		KeepToUsualWay();
		std::unique_ptr<FAndroidSound> Sound(new FAndroidSound(SampleRate, std::move(Render)));
		if (!Sound->OpenStream()) { return nullptr; }
		SDL_AddEventWatch(&FAndroidSound::Follow, Sound.get());
		return Sound;
	}

	FAndroidSound::~FAndroidSound()
	{
		SDL_RemoveEventWatch(&FAndroidSound::Follow, this);
		CloseStream();
	}

	bool FAndroidSound::OpenStream()
	{
		AAudioStreamBuilder* Builder = nullptr;
		if (AAudio_createStreamBuilder(&Builder) != AAUDIO_OK) { return false; }
		AAudioStreamBuilder_setFormat(Builder, AAUDIO_FORMAT_PCM_I16);
		AAudioStreamBuilder_setChannelCount(Builder, Channels);
		AAudioStreamBuilder_setSampleRate(Builder, SampleRate);
		AAudioStreamBuilder_setSharingMode(Builder, AAUDIO_SHARING_MODE_SHARED);
		AAudioStreamBuilder_setPerformanceMode(Builder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
		AAudioStreamBuilder_setUsage(Builder, AAUDIO_USAGE_GAME);
		AAudioStreamBuilder_setDataCallback(Builder, &FAndroidSound::Fill, this);
		AAudioStreamBuilder_setErrorCallback(Builder, &FAndroidSound::Lose, this);
		const aaudio_result_t Opened = AAudioStreamBuilder_openStream(Builder, &Stream);
		AAudioStreamBuilder_delete(Builder);
		if (Opened != AAUDIO_OK)
		{
			SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "AAudio does not open: %s", AAudio_convertResultToText(Opened));
			Stream = nullptr;
			return false;
		}
		Late = 0;
		bGoes = false;
		AAudioStream_setBufferSizeInFrames(Stream, FirstBursts * AAudioStream_getFramesPerBurst(Stream));
		return true;
	}

	void FAndroidSound::CloseStream()
	{
		if (Stream == nullptr) { return; }
		AAudioStream_requestStop(Stream);
		// Waits for its thread to return, so the sound outlives every use of it.
		AAudioStream_close(Stream);
		Stream = nullptr;
	}

	void FAndroidSound::SetHeld(bool bHeld)
	{
		bIsHeld = bHeld;
		Pace();
	}

	void FAndroidSound::Pace()
	{
		const bool bToGo = !bIsHeld && !bBehind;
		if (Stream == nullptr || bToGo == bGoes) { return; }
		bGoes = bToGo;
		if (!bToGo) { AAudioStream_requestPause(Stream); }
		else if (AAudioStream_requestStart(Stream) != AAUDIO_OK) { bLost = true; }
	}

	void FAndroidSound::KeepUp()
	{
		if (!bLost || SDL_GetTicks() < LastTried + BetweenTries) { return; }
		LastTried = SDL_GetTicks();
		CloseStream();
		bLost = !OpenStream();
		if (bLost) { return; }
		SDL_Log("Heard through %s", Told().c_str());
		Pace();
	}

	std::string FAndroidSound::Told() const
	{
		const bool bQuick = AAudioStream_getPerformanceMode(Stream) == AAUDIO_PERFORMANCE_MODE_LOW_LATENCY;
		return "AAudio, " + std::to_string(AAudioStream_getFramesPerBurst(Stream)) + " frames at a time" + (bQuick ? "" : ", none of the quick ways being free");
	}

	bool SDLCALL FAndroidSound::Follow(void* Sound, SDL_Event* Event)
	{
		if (Event->type == SDL_EVENT_DID_ENTER_BACKGROUND || Event->type == SDL_EVENT_WILL_ENTER_FOREGROUND)
		{
			FAndroidSound& Self = *static_cast<FAndroidSound*>(Sound);
			Self.bBehind = Event->type == SDL_EVENT_DID_ENTER_BACKGROUND;
			Self.Pace();
		}
		return true;
	}

	void FAndroidSound::Lose(AAudioStream*, void* Sound, aaudio_result_t)
	{
		// Android forbids opening another on this thread.
		static_cast<FAndroidSound*>(Sound)->bLost = true;
	}

	aaudio_data_callback_result_t FAndroidSound::Fill(AAudioStream* From, void* Sound, void* Samples, std::int32_t Frames)
	{
		FAndroidSound& Self = *static_cast<FAndroidSound*>(Sound);
		const std::span<std::int16_t> Filled(static_cast<std::int16_t*>(Samples), static_cast<std::size_t>(Frames) * Channels);
		Self.Render(Filled);
		if (Self.bIsMuted) { std::ranges::fill(Filled, std::int16_t{0}); }
		if (const std::int32_t Now = AAudioStream_getXRunCount(From); Self.Late < Now)
		{
			Self.Late = Now;
			AAudioStream_setBufferSizeInFrames(From, AAudioStream_getBufferSizeInFrames(From) + AAudioStream_getFramesPerBurst(From));
		}
		return AAUDIO_CALLBACK_RESULT_CONTINUE;
	}
}
#endif
