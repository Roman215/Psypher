#include "Sound/Cri/AtomPlayer.h"

#include "Simulation/Math/SingleFloat.h"
#include "Sound/Cri/AtomRack.h"

namespace Psypher::Cri
{
	FAtomPlayer::FAtomPlayer(FAtomRack& Into, uint32 Channels, uint32 Rate, uint32 Server)
		: Rack(Into)
		, ChannelCapacity(Channels)
		, MostRate(Rate)
		, SoundDecoder(Channels, Rate, Server)
		, SoundVoice(Channels, Rate)
	{
		SoundDecoder.SetInput(Line);
	}

	void FAtomPlayer::SetData(std::span<const uint8> Bytes, std::shared_ptr<const void> Owner)
	{
		bLooping = false;
		bSeeking = false;
		bGiving = false;
		Data = Bytes;
		DataOwner = std::move(Owner);
		NextOffset = 0;
		NextSize = static_cast<int32>(Bytes.size());
		bNextSet = true;
	}

	void FAtomPlayer::LimitLoops(int32 Count)
	{
		if (Count > -4)
		{
			LoopLimit = Count;
		}
	}

	void FAtomPlayer::SetFrequencyRatio(float Ratio)
	{
		// Checked against the rate of the wave whose header was read last.
		int32 Rate = Simulation::TruncateToInt32(static_cast<float>(static_cast<int32>(Format.Rate)) * Ratio + 0.5f);
		if (static_cast<int32>(MostRate) < Rate)
		{
			Ratio = static_cast<float>(static_cast<int32>(MostRate)) / static_cast<float>(static_cast<int32>(Format.Rate));
			Rate = static_cast<int32>(MostRate);
		}
		SoundDecoder.SetRate(Format.Channels, static_cast<uint32>(Rate > 0 ? Rate : 0));
		SoundVoice.SetFrequencyRatio(Ratio);
		FrequencyRatio = Ratio;
	}

	void FAtomPlayer::SetVolume(float Volume)
	{
		SoundVoice.SetGain(Simulation::MaximumOf(Volume, 0.0f));
	}

	void FAtomPlayer::SetLevels(uint32 Channel, std::span<const float> Levels)
	{
		if (bDefaultLevels)
		{
			SoundVoice.ClearLevels();
			bDefaultLevels = false;
		}
		SoundVoice.SetLevels(Channel, Levels);
	}

	void FAtomPlayer::ResetParameters()
	{
		SoundVoice.ResetParameters();
		bDefaultLevels = true;
		FrequencyRatio = 1.0f;
		StartTime = 0;
		LoopLimit = -1;
	}

	void FAtomPlayer::Prepare()
	{
		bPaused = true;
		ReleasePackets();
		bStopRequested = false;
		bEndGiven = false;
		if (State != EState::Finishing)
		{
			State = EState::ReadHeader;
		}
	}

	void FAtomPlayer::Stop()
	{
		const EAtomPlayerStatus Now = Status();
		if (Now == EAtomPlayerStatus::Preparing || Now == EAtomPlayerStatus::Playing || Now == EAtomPlayerStatus::Failed)
		{
			bStopRequested = true;
		}
		else
		{
			State = EState::Idle;
		}
	}

	EAtomPlayerStatus FAtomPlayer::Status() const
	{
		switch (State)
		{
		case EState::Idle: return EAtomPlayerStatus::Stopped;
		case EState::ReadHeader:
		case EState::TrimData:
		case EState::AwaitData:
		case EState::FillPackets: return EAtomPlayerStatus::Preparing;
		case EState::AwaitResume:
		case EState::Playing:
		case EState::Finishing: return EAtomPlayerStatus::Playing;
		case EState::Ended: return EAtomPlayerStatus::Ended;
		case EState::Failed: return EAtomPlayerStatus::Failed;
		}
		return EAtomPlayerStatus::Failed;
	}

	void FAtomPlayer::Serve(bool bLater)
	{
		const EAtomPlayerStatus Now = Status();
		if (Now == EAtomPlayerStatus::Stopped || (Now == EAtomPlayerStatus::Ended && !bStopRequested))
		{
			return;
		}
		// The server's later steps take only a player still preparing or waiting to be resumed.
		if (bLater && State > EState::AwaitResume)
		{
			return;
		}
		if (SoundDecoder.HasFailed())
		{
			State = EState::Failed;
		}
		EState Was = State;
		Handle(Was);
		while (State != Was)
		{
			Was = State;
			Handle(Was);
		}
	}

	void FAtomPlayer::Handle(EState Now)
	{
		switch (Now)
		{
		case EState::Idle: break;
		case EState::ReadHeader: ReadHeader(); break;
		case EState::TrimData: TrimData(); break;
		case EState::AwaitData: AwaitData(); break;
		case EState::FillPackets: FillPackets(); break;
		case EState::AwaitResume: AwaitResume(); break;
		case EState::Playing: Play(); break;
		case EState::Finishing: Finish(); break;
		case EState::Ended:
			if (bStopRequested)
			{
				State = EState::Idle;
			}
			break;
		case EState::Failed: Fail(); break;
		}
	}

	void FAtomPlayer::ReadHeader()
	{
		Supply();
		CheckStop();
		if (!ReadFormat())
		{
			return;
		}
		if (Format.Channels > ChannelCapacity || Format.Rate > MostRate)
		{
			State = EState::Failed;
			return;
		}
		const int32 Loops = Format.Loops;
		SoundVoice.RequestStop();
		SoundDecoder.Reset();
		if (Loops != 0 && LoopLimit != -1)
		{
			if (LoopLimit == -2)
			{
				SoundDecoder.Codec().DisableLoop();
				Format.Loops = 0;
			}
			else
			{
				Format.Loops = LoopLimit + 1;
			}
		}
		SoundDecoder.SetRate(Format.Channels, static_cast<uint32>(Simulation::TruncateToInt32(
			static_cast<float>(static_cast<int32>(Format.Rate)) * FrequencyRatio)));

		StartSample = 0;
		if (StartTime != 0 && Format.HeaderSize > 0)
		{
			StartSample = static_cast<int64>(uint64{StartTime} * Format.Rate / 1000);
			int64 Seek = StartSample;
			if (Format.Loops != 0 && Format.LoopEndSample <= Seek)
			{
				Seek = (Seek - Format.LoopStartSample) % (Format.LoopEndSample - Format.LoopStartSample) + Format.LoopStartSample;
			}
			SoundDecoder.Codec().Seek(static_cast<int32>(Seek));
		}

		SoundVoice.Attach(Rack, Format.Channels, SoundDecoder);
		if (bDefaultLevels)
		{
			if (Format.Channels == 1)
			{
				SoundVoice.SetPan(0, 0.0f);
			}
			else
			{
				SoundVoice.SetPan(0, -1.0f);
				SoundVoice.SetPan(1, 1.0f);
			}
		}
		SoundVoice.SetRate(Format.Rate);
		SoundVoice.SetVolume(Format.Volume < 1.0f && 0.0f < Format.Volume ? Format.Volume : 1.0f);
		bLooping = Format.Loops != 0;
		bSeeking = StartSample > 0;
		State = bLooping || bSeeking ? EState::TrimData : EState::FillPackets;
	}

	void FAtomPlayer::AwaitData()
	{
		CheckStop();
		if (FAtomDataPacket* Packet = Line.Ready.Take())
		{
			Line.Ready.PutBack(*Packet);
			State = EState::FillPackets;
		}
	}

	void FAtomPlayer::FillPackets()
	{
		SoundDecoder.SetActive(true);
		Supply();
		SupplyNext();
		CheckStop();
		if (!SoundDecoder.HasEnded() && !SoundDecoder.IsFull())
		{
			return;
		}
		State = EState::AwaitResume;
	}

	void FAtomPlayer::AwaitResume()
	{
		Supply();
		SupplyNext();
		CheckStop();
		if (!bPaused)
		{
			SoundVoice.RequestPlay();
			State = EState::Playing;
		}
	}

	void FAtomPlayer::Play()
	{
		Supply();
		SupplyNext();
		CheckStop();
		if (SoundVoice.Status() == EAtomVoiceStatus::Failed)
		{
			State = EState::Failed;
			return;
		}
		if (SoundVoice.IsPaused() != bPaused)
		{
			SoundVoice.SetPaused(bPaused);
		}
		if (SoundVoice.Status() == EAtomVoiceStatus::Ended)
		{
			State = EState::Finishing;
		}
	}

	void FAtomPlayer::Finish()
	{
		SoundDecoder.SetActive(false);
		State = bStopRequested ? EState::Idle : EState::Ended;
	}

	void FAtomPlayer::Fail()
	{
		SoundDecoder.SetActive(false);
		SoundVoice.RequestStop();
		bLooping = false;
		bSeeking = false;
		bGiving = false;
		bNextSet = false;
		if (bStopRequested)
		{
			State = EState::Idle;
		}
	}

	void FAtomPlayer::CheckStop()
	{
		if (!bStopRequested)
		{
			return;
		}
		SoundVoice.RequestStop();
		if (SoundVoice.Status() != EAtomVoiceStatus::Stopped)
		{
			return;
		}
		SoundDecoder.SetActive(false);
		ReleasePackets();
		State = EState::Idle;
		bLooping = false;
		bSeeking = false;
		bGiving = false;
		bNextSet = false;
	}

	void FAtomPlayer::ReleasePackets()
	{
		while (FAtomDataPacket* Packet = Line.Ready.Take())
		{
			Line.Free.Give(*Packet);
		}
		SoundDecoder.FreeHanded();
	}
}
