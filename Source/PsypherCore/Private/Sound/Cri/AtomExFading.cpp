#include "Sound/Cri/AtomExLibrary.h"

#include "Simulation/Math/SingleFloat.h"

namespace Psypher::Cri
{
	void FAtomExLibrary::AttachFader(FAtomExPlayer& Player)
	{
		// Attaching stops the player (as the game attaches, with nothing playing) and replaces any fader it had.
		Player.bStarted = false;
		Player.OwnStatus = EAtomExPlayerStatus::Stopped;
		if (Player.Fader)
		{
			--Faders;
		}
		// The faders' clock starts again when the first is attached.
		if (Faders++ == 0)
		{
			FaderClock = LastServe / 1000;
		}
		Player.Fader.emplace();
	}

	void FAtomExLibrary::FadeIn(FAtomExFader& Fader, uint32 Playback)
	{
		using Status = FAtomExFader::EStatus;
		// A fade under way ends, the playback it faded out stopped at once.
		if (Fader.Status == Status::Starting || Fader.Status == Status::Fading)
		{
			Fader.Status = Status::Stopped;
			StopPlaybackById(Fader.Previous);
		}
		const float From = Fader.InVolume;
		Fader.Previous = Fader.Current;
		Fader.Current = Playback;
		Fader.Begin(From, Fader.InTime, Fader.OutTime, Fader.EndDelay);
		SetFaderVolume(Fader.Current, FAtomExFader::Curve(Fader.InTime < 1 ? 1.0f : 0.0f));
		SetFaderVolume(Fader.Previous, FAtomExFader::Curve(From));
	}

	void FAtomExLibrary::FadeOut(FAtomExFader& Fader)
	{
		using Status = FAtomExFader::EStatus;
		Fader.bPaused = false;
		if (Fader.Status == Status::Starting || Fader.Status == Status::Fading)
		{
			Fader.Status = Status::Stopped;
			StopPlaybackById(Fader.Previous);
		}
		if (StatusOf(Fader.Current) == EAtomExPlaybackStatus::Ended)
		{
			return;
		}
		// From where its fade in had reached; a playback not yet heard is stopped at once.
		const float From = Fader.InVolume;
		if (From <= 0.0f)
		{
			StopPlaybackById(Fader.Current);
			return;
		}
		Fader.Previous = Fader.Current;
		Fader.Current = FAtomExFader::FadedOut;
		Fader.Begin(From, 0, Fader.OutTime, Fader.EndDelay);
	}

	void FAtomExLibrary::StepFaders(uint64 Now)
	{
		if (Faders == 0)
		{
			return;
		}
		const uint64 Clock = Now / 1000;
		const uint32 Since = static_cast<uint32>(Clock - FaderClock);
		const int32 Milliseconds = Since <= FAtomExFader::MostStep ? static_cast<int32>(Since) : FAtomExFader::MostStep;
		FaderClock = Clock;
		for (const std::unique_ptr<FAtomExPlayer>& Player : Players)
		{
			if (Player->Fader)
			{
				StepFader(*Player->Fader, Milliseconds);
			}
		}
	}

	void FAtomExLibrary::StepFader(FAtomExFader& Fader, int32 Milliseconds)
	{
		using Simulation::MaximumOf;
		using Simulation::MinimumOf;
		using Status = FAtomExFader::EStatus;

		// Whatever its state, each step gives the playbacks it fades where their fades are.
		if (Fader.bFading)
		{
			SetFaderVolume(Fader.Current, FAtomExFader::Curve(Fader.FadeInTime < 1 ? 1.0f : Fader.InVolume));
			SetFaderVolume(Fader.Previous, FAtomExFader::Curve(Fader.OutVolume));
		}
		if (Fader.Status == Status::Starting)
		{
			// The fade begins once the playback it fades in has been served.
			if (StatusOf(Fader.Current) != EAtomExPlaybackStatus::Preparing)
			{
				Fader.Time = 0;
				Fader.Status = Status::Fading;
			}
			return;
		}
		if (Fader.Status != Status::Fading || Fader.bPaused)
		{
			return;
		}
		const int32 Time = Milliseconds + Fader.Time;
		if (Fader.FadeOutTime >= 0)
		{
			float Out = 0.0f;
			if (Fader.FadeOutTime > 0)
			{
				Out = (1.0f - static_cast<float>(Time) / static_cast<float>(Fader.FadeOutTime)) * Fader.OutFrom;
			}
			Out = MaximumOf(0.0f, MinimumOf(1.0f, Out));
			SetFaderVolume(Fader.Previous, FAtomExFader::Curve(Out));
			Fader.OutVolume = Out;
		}
		float In = 1.0f;
		if (Fader.FadeInTime > 0)
		{
			In = In * (static_cast<float>(Time) / static_cast<float>(Fader.FadeInTime));
		}
		In = MaximumOf(0.0f, MinimumOf(1.0f, In));
		SetFaderVolume(Fader.Current, FAtomExFader::Curve(In));
		// The playback faded in is released as it first sounds.
		if (Fader.InVolume <= 0.0f && In > 0.0f)
		{
			if (FPlayback* Held = FindPlayback(Fader.Current))
			{
				SetPaused(*Held, HeldByFader, false);
			}
		}
		Fader.InVolume = In;
		Fader.Time = Time;
		if (Time < Fader.FadeEndDelay + Fader.FadeOutTime)
		{
			return;
		}
		if (!Fader.bPreviousStopped)
		{
			StopPlaybackById(Fader.Previous);
			Fader.bPreviousStopped = true;
		}
		if (StatusOf(Fader.Previous) == EAtomExPlaybackStatus::Playing)
		{
			return;
		}
		if (Fader.FadeInTime <= Time)
		{
			Fader.Status = Status::Done;
		}
	}

	void FAtomExLibrary::SetFaderVolume(uint32 Id, float Volume)
	{
		if (FPlayback* Playback = FindPlayback(Id))
		{
			Playback->bFaderChanged |= Playback->Own.Store(EAtomExParameter::FaderVolume, Volume);
		}
	}

	void FAtomExLibrary::StopPlaybackById(uint32 Id)
	{
		if (FPlayback* Playback = FindPlayback(Id))
		{
			StopPlayback(*Playback);
		}
	}
}
