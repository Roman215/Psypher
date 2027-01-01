#include "Sound/Cri/AtomVoice.h"

#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Math/SingleFloat.h"
#include "Sound/Cri/AtomRack.h"

#include <algorithm>

namespace Psypher::Cri
{
	namespace
	{
		constexpr float QuarterPi = 0.78539819f;

		FAtomVoice::FRow WholeRow()
		{
			FAtomVoice::FRow Row{};
			Row[0] = 1.0f;
			return Row;
		}
	}

	FAtomVoice::FAtomVoice(uint32 ChannelCapacity, uint32 MostRate)
		: MixerVoice(ChannelCapacity, MostRate)
		, RowCount(std::min(ChannelCapacity, Speakers))
		, Rate(MostRate)
	{
		ResetParameters();
	}

	void FAtomVoice::ResetParameters()
	{
		Gain = 1.0f;
		Ratio = 1.0f;
		for (uint32 Row = 0; Row < RowCount; ++Row)
		{
			Rows[Row] = WholeRow();
		}
		Changed |= RowsChanged | RateChanged | PauseChanged;
	}

	void FAtomVoice::Attach(FAtomRack& Rack, uint32 SoundChannels, FAtomDecoder& Decoder)
	{
		Source = &Decoder;
		Channels = SoundChannels;
		MixerVoice.Attach(Rack, SoundChannels);
	}

	void FAtomVoice::RequestStop()
	{
		bPlayRequested = false;
		if (State == EState::Ended || State == EState::Failed)
		{
			State = EState::Stopped;
		}
	}

	void FAtomVoice::SetPaused(bool bPause)
	{
		bPaused = bPause;
		Changed |= PauseChanged;
	}

	EAtomVoiceStatus FAtomVoice::Status() const
	{
		switch (State)
		{
		case EState::Stopped: return EAtomVoiceStatus::Stopped;
		case EState::Ended: return EAtomVoiceStatus::Ended;
		case EState::Failed: return EAtomVoiceStatus::Failed;
		case EState::Waiting: return EAtomVoiceStatus::Waiting;
		case EState::Playing:
		case EState::Stopping: return EAtomVoiceStatus::Playing;
		}
		return EAtomVoiceStatus::Failed;
	}

	void FAtomVoice::SetRate(uint32 Value)
	{
		Rate = Value;
		Changed |= RateChanged;
	}

	void FAtomVoice::SetGain(float Value)
	{
		Gain = Value;
		Changed |= RowsChanged;
	}

	void FAtomVoice::SetFrequencyRatio(float Value)
	{
		Ratio = Value;
		Changed |= RateChanged;
	}

	void FAtomVoice::SetPan(uint32 Channel, float Pan)
	{
		const float Left = Simulation::Sinf((Pan + -1.0f) * QuarterPi);
		const float Right = Simulation::Sinf((Pan + 1.0f) * QuarterPi);
		if (Channel < RowCount)
		{
			Rows[Channel][1] = -Left;
			Rows[Channel][2] = Right;
			Changed |= RowsChanged;
		}
	}

	void FAtomVoice::ClearLevels()
	{
		for (uint32 Row = 0; Row < RowCount; ++Row)
		{
			std::fill(Rows[Row].begin() + 1, Rows[Row].end(), 0.0f);
		}
		Changed |= RowsChanged;
	}

	void FAtomVoice::SetLevel(uint32 Channel, uint32 Speaker, float Level)
	{
		if (Speaker < Speakers && Channel < RowCount)
		{
			Rows[Channel][1 + Speaker] = Level;
			Changed |= RowsChanged;
		}
	}

	void FAtomVoice::SetLevels(uint32 Channel, std::span<const float> Levels)
	{
		if (Channel >= RowCount)
		{
			return;
		}
		FRow& Row = Rows[Channel];
		if (Levels.size() == 4)
		{
			// The front pair, then the back pair.
			Row[1] = Levels[0];
			Row[2] = Levels[1];
			Row[5] = Levels[2];
			Row[6] = Levels[3];
		}
		else
		{
			std::copy_n(Levels.begin(), std::min<std::size_t>(Levels.size(), Speakers), Row.begin() + 1);
		}
		Changed |= RowsChanged;
	}

	void FAtomVoice::Apply()
	{
		bAppliedPause = bPaused;
		AppliedRatio = Ratio;
		AppliedGain = Gain;
		std::copy_n(Rows.begin(), RowCount, AppliedRows.begin());
		if ((Changed & PauseChanged) != 0)
		{
			MixerVoice.SetPaused(bAppliedPause);
		}
		if ((Changed & RowsChanged) != 0)
		{
			// The game's output has eight speakers, for which the library mixes the rows down to nothing fewer.
			std::array<std::array<float, Speakers>, Speakers> Matrix{};
			std::array<const float*, Speakers> Pointers{};
			const float Scale = Volume * AppliedGain;
			for (uint32 Channel = 0; Channel < Channels; ++Channel)
			{
				const float ChannelGain = Scale * AppliedRows[Channel][0];
				for (uint32 Speaker = 0; Speaker < Speakers; ++Speaker)
				{
					Matrix[Channel][Speaker] = ChannelGain * AppliedRows[Channel][1 + Speaker];
				}
				Pointers[Channel] = Matrix[Channel].data();
			}
			MixerVoice.SetMatrix(static_cast<int32>(Channels), static_cast<int32>(Speakers), Pointers);
		}
		if ((Changed & RateChanged) != 0)
		{
			MixerVoice.SetRate(static_cast<uint32>(Simulation::TruncateToInt32(static_cast<float>(Rate) * AppliedRatio)));
		}
		Changed &= ~(RowsChanged | RateChanged | PauseChanged);
	}

	void FAtomVoice::Give(FAtomSamplePacket& Packet)
	{
		Packet.bWithVoice = true;
		MixerVoice.Queue(Packet.Packet);
	}

	void FAtomVoice::Step()
	{
		MixerVoice.Update();
		if (!bPlayRequested && State != EState::Stopping)
		{
			MixerVoice.Stop();
			State = EState::Stopping;
		}
		if (!MixerVoice.IsPlaying())
		{
			if (State == EState::Stopping)
			{
				State = EState::Stopped;
			}
			else if (State == EState::Playing)
			{
				State = EState::Ended;
			}
			return;
		}
		if (Changed != 0)
		{
			Apply();
		}
		while (FAtomSamplePacket* Packet = Source->TakeHanded())
		{
			if (Packet->Packet.Frames == 0)
			{
				Source->Free(*Packet);
			}
			else
			{
				Give(*Packet);
			}
			if (Packet->bEnd)
			{
				MixerVoice.EndData();
			}
		}
	}

	void FAtomVoice::Serve()
	{
		if (State == EState::Stopped)
		{
			if (!bPlayRequested)
			{
				return;
			}
			State = EState::Waiting;
		}
		if (State == EState::Waiting)
		{
			if (!bPlayRequested)
			{
				State = EState::Stopping;
				Step();
				return;
			}
			FAtomSamplePacket* First = Source->TakeHanded();
			if (First == nullptr)
			{
				return;
			}
			if (Changed != 0)
			{
				Apply();
			}
			Give(*First);
			if (First->bEnd)
			{
				MixerVoice.EndData();
			}
			MixerVoice.Start();
			State = EState::Playing;
			Step();
			if (State == EState::Stopping)
			{
				Step();
			}
			return;
		}
		if (State == EState::Playing || State == EState::Stopping)
		{
			Step();
		}
	}
}
