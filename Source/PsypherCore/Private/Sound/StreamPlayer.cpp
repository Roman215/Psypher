#include "Sound/StreamPlayer.h"

#include "SoundPlacement.h"

#include "Sound/Cri/AtomExCueSheet.h"
#include "Sound/Cri/AtomExLibrary.h"
#include "Sound/Cri/AtomExPlayer.h"
#include "Sound/SoundManager.h"

#include <utility>

namespace Psypher
{
	namespace
	{
		Cri::FAtomExPlayer& MakePlayer(Cri::FAtomExLibrary& Library, int32 FadeIn, int32 FadeOut)
		{
			Cri::FAtomExPlayer& Player = Library.CreatePlayer();
			Player.AttachFader();
			Player.SetFadeInTime(FadeIn);
			Player.SetFadeOutTime(FadeOut);
			return Player;
		}
	}

	FStreamPlayer::FStreamPlayer(FSoundManager& Manager)
		: Manager(Manager)
		, Current(&MakePlayer(Manager.Library(), FadeIn, FadeOut))
		, Other(&MakePlayer(Manager.Library(), FadeIn, FadeOut))
	{
	}

	uint32 FStreamPlayer::Play(int32 Cue, bool bPaused, uint32 StartTime)
	{
		PlacedVolume = 1.0f;
		if (CurrentPlayback != 0)
		{
			Current->SetFadeOutTime(FadeOut);
			Current->Stop();
		}
		std::swap(Current, Other);
		CurrentPlayback = 0;
		CurrentCue = -1;
		if (Cue < 0)
		{
			return 0;
		}
		Current->SetStartTime(StartTime);
		Cri::FAtomExCueSheet* Sheet = Manager.FindSheet(Cue);
		if (!Sheet)
		{
			return 0;
		}
		Current->SetCue(*Sheet, static_cast<uint32>(Cue));
		Current->SetFadeInTime(FadeIn);
		Current->SetFadeOutTime(FadeOut);
		const Cri::FWaveform* Waveform = Sheet->CueWaveform(static_cast<uint32>(Cue));
		Current->SetVoicePool(Waveform && Waveform->Channels == 2 ? Cri::FAtomExLibrary::StereoStreamPool
			: Cri::FAtomExLibrary::MonoStreamPool);
		Current->ResetParameters();
		Current->SetVolume(1.0f);
		Level = 127;
		CurrentPlayback = Current->Start();
		Current->Pause(bPaused);
		Manager.Library().PausePlayback(CurrentPlayback, bPaused);
		CurrentCue = Cue;
		return CurrentPlayback;
	}

	void FStreamPlayer::Stop(int32 FadeOutTime)
	{
		if (IsPlaying())
		{
			Current->SetFadeOutTime(FadeOutTime < 0 ? FadeOut : FadeOutTime);
			Current->Stop();
		}
		CurrentPlayback = 0;
		CurrentCue = -1;
	}

	void FStreamPlayer::Pause(bool bPause)
	{
		Current->Pause(bPause);
	}

	void FStreamPlayer::Place(const FSoundPoint* Point)
	{
		PlacedVolume = PlaceSound(*Current, static_cast<float>(Level) / 127.0f, Point, Manager.Attenuation());
		Current->Update();
	}

	void FStreamPlayer::Step()
	{
		Current->Update();
	}

	bool FStreamPlayer::IsPlaying() const
	{
		const Cri::EAtomExPlaybackStatus Status = Manager.Library().Status(CurrentPlayback);
		return Status == Cri::EAtomExPlaybackStatus::Preparing || Status == Cri::EAtomExPlaybackStatus::Playing;
	}

	uint32 FStreamPlayer::Time() const { return static_cast<uint32>(Current->Time()); }

	bool FStreamPlayer::IsPreparing() const
	{
		return Manager.Library().Status(CurrentPlayback) == Cri::EAtomExPlaybackStatus::Preparing;
	}
}
