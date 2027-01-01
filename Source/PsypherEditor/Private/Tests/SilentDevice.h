#pragma once

#include "AudioDeviceManager.h"
#include "AudioMixerDevice.h"
#include "AudioMixerPlatformNonRealtime.h"
#include "AudioThread.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"

/**
 * An audio device of a world's own that no speaker plays: the engine's mixer, which runs only as far as it is asked to.
 * A game played by a test sounds through it, so that the machine it runs on stays quiet.
 */
class FSilentDevice
{
public:
	explicit FSilentDevice(UWorld& World) : Volume(FApp::GetVolumeMultiplier())
	{
		// A window that is not in front is silent.
		FApp::SetVolumeMultiplier(1.0f);
		if (FAudioDeviceManager* Devices = GEngine->GetAudioDeviceManager())
		{
			FAudioDeviceParams Params;
			Params.AssociatedWorld = &World;
			Params.Scope = EAudioDeviceScope::Unique;
			Params.bIsNonRealtime = true;
			Params.AudioModule = FModuleManager::LoadModulePtr<IAudioDeviceModule>(TEXT("NonRealtimeAudioRenderer"));
			Handle = Devices->RequestAudioDevice(Params);
			World.SetAudioDevice(Handle);
			// Its clock is the test's alone: the engine would have every update pass a frame of its own as well.
			IConsoleManager::Get().FindConsoleVariable(TEXT("au.nrt.RenderEveryTick"))->Set(0);
			// Of several devices only the one in use sounds, unless it is told otherwise.
			IConsoleManager::Get().FindConsoleVariable(TEXT("au.NeverMuteNonRealtimeAudioDevices"))->Set(1);
		}
	}

	~FSilentDevice() { FApp::SetVolumeMultiplier(Volume); }

	/** None where the engine runs without sound. */
	bool IsValid() const { return Handle.IsValid(); }

	/** The time passes for the device. */
	void Pass(double Seconds)
	{
		Audio::FMixerDevice& Mixer = *static_cast<Audio::FMixerDevice*>(Handle.GetAudioDevice());
		Mixer.Update(true);
		Finish();
		static_cast<Audio::FMixerPlatformNonRealtime*>(Mixer.GetAudioMixerPlatform())->RenderAudio(Seconds);
	}

	void Record(float Seconds)
	{
		Handle->StartRecording(nullptr, Seconds);
		Finish();
	}
	/** What the device has played since, its channels by turns. */
	TArray<float> Recorded(int32& Channels, int32& Rate)
	{
		float FoundChannels = 0.0f, FoundRate = 0.0f;
		const Audio::FAlignedFloatBuffer& Samples = Handle->StopRecording(nullptr, FoundChannels, FoundRate);
		Channels = FMath::RoundToInt(FoundChannels);
		Rate = FMath::RoundToInt(FoundRate);
		return TArray<float>(Samples.GetData(), Samples.Num());
	}

private:
	/** The audio thread's commands so far carried out. */
	static void Finish()
	{
		FAudioCommandFence Fence;
		Fence.BeginFence();
		Fence.Wait();
	}

	float Volume;
	FAudioDeviceHandle Handle;
};
