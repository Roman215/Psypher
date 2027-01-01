#include "Sound/Cri/AtomMixerVoice.h"

#include "Simulation/Math/SingleFloat.h"
#include "Sound/Cri/AtomRack.h"

#include <algorithm>
#include <cstring>

namespace Psypher::Cri
{
	void FAtomPacket::Consume(uint32 Count)
	{
		const uint32 Taken = std::min(Count, Frames);
		Frames -= Taken;
		for (uint32 Channel = 0; Channel < Channels && Channel < AtomSpeakers; ++Channel)
		{
			Samples[Channel] += Taken;
		}
	}

	FAtomMixerVoice::FAtomMixerVoice(uint32 Channels, uint32 MostRate)
		: ChannelCount(Channels)
		, InputRate(MostRate)
		, Resampler(FAtomResampler::Made(Channels))
		, Shape(FAtomEnvelope::Made(MostRate))
		, Mix(FAtomRouting::Made())
	{
		Mix.SetSend(0, 1.0f, 0);
	}

	FAtomMixerVoice::~FAtomMixerVoice()
	{
		Detach();
	}

	void FAtomMixerVoice::ReleasePackets()
	{
		while (Head != nullptr)
		{
			FAtomPacket* Packet = Head;
			Head = Packet->Next;
			Packet->Next = nullptr;
			Packet->bQueued = false;
		}
		Tail = nullptr;
	}

	void FAtomMixerVoice::Attach(FAtomRack& Into, uint32 Channels)
	{
		ReleasePackets();
		ChannelCount = Channels;
		OutputChannels = Into.OutputChannels();
		MixerRate = Into.Rate();
		Played = 0;
		Resampler.Reset();
		Shape.Rate = static_cast<float>(MixerRate);
		Flags = (Flags & ~0xFFu) | Waiting;
		Into.Join(*this);
	}

	void FAtomMixerVoice::Detach()
	{
		if (Rack != nullptr)
		{
			Rack->Leave(*this);
		}
	}

	void FAtomMixerVoice::Start()
	{
		if ((Flags & Playing) != 0)
		{
			return;
		}
		Flags = (Flags & ~(Playing | Waiting)) | Playing;
		Played = 0;
		DelayPlayed = 0;
		float Gain = 1.0f;
		if ((Flags & EnvelopeOn) != 0)
		{
			Shape.Start();
			Gain = Shape.Level;
		}
		Mix.SetGain(Gain);
		Mix.CommitAtOnce();
	}

	void FAtomMixerVoice::Stop()
	{
		const uint32 Was = Flags;
		Flags = Was & ~Waiting;
		if ((Was & Playing) == 0)
		{
			return;
		}
		if ((Was & Paused) == 0)
		{
			Flags = (Was & ~Waiting) | Released;
			if ((Was & EnvelopeOn) != 0)
			{
				Shape.Release();
			}
			return;
		}
		Flags = Was & ~(Playing | Released | DataEnded | Waiting);
		Played = 0;
	}

	void FAtomMixerVoice::SetPaused(bool bPaused)
	{
		Flags = bPaused ? Flags | PauseRequested : Flags & ~(Paused | PauseRequested);
	}

	void FAtomMixerVoice::EndData()
	{
		Flags |= DataEnded;
	}

	void FAtomMixerVoice::Update()
	{
		if ((Flags & Released) == 0)
		{
			return;
		}
		if ((Flags & (EnvelopeOn | Paused)) == EnvelopeOn && Shape.Stage == EAtomEnvelopeStage::Release)
		{
			return;
		}
		Flags &= ~(Playing | Released | DataEnded);
		Played = 0;
	}

	void FAtomMixerVoice::Queue(FAtomPacket& Packet)
	{
		Packet.Next = nullptr;
		Packet.bQueued = true;
		if (Tail == nullptr)
		{
			Head = &Packet;
		}
		else
		{
			Tail->Next = &Packet;
		}
		Tail = &Packet;
	}

	void FAtomMixerVoice::SetRate(uint32 Rate)
	{
		InputRate = Rate;
		Resampler.SetRate(static_cast<int32>(Rate), static_cast<int32>(MixerRate));
	}

	void FAtomMixerVoice::SetMatrix(int32 Rows, int32 Columns, std::span<const float* const> RowValues)
	{
		const int32 UsedRows = std::min(Rows, static_cast<int32>(AtomSpeakers));
		const int32 UsedColumns = std::min(Columns, static_cast<int32>(AtomSpeakers));
		std::array<float, AtomSpeakers * AtomSpeakers> Packed{};
		for (int32 Row = 0; Row < UsedRows; ++Row)
		{
			for (int32 Column = 0; Column < UsedColumns; ++Column)
			{
				Packed[static_cast<std::size_t>(Row * UsedColumns + Column)]
					= RowValues[static_cast<std::size_t>(Row)][Column];
			}
		}
		Mix.SetMatrix(UsedRows, UsedColumns, Packed);
	}

	void FAtomMixerVoice::EnableModule(EAtomVoiceModule Module, bool bEnabled)
	{
		if (Module == EAtomVoiceModule::Envelope)
		{
			Flags = bEnabled ? Flags | EnvelopeOn : Flags & ~EnvelopeOn;
		}
	}

	void FAtomMixerVoice::SetModuleParameter(EAtomVoiceModule Module, uint32 Index, float Value)
	{
		if (Module == EAtomVoiceModule::Envelope)
		{
			if (Index <= static_cast<uint32>(EAtomEnvelopeParameter::Sustain))
			{
				Shape.Set(static_cast<EAtomEnvelopeParameter>(Index), Value);
			}
		}
		else if (Module == EAtomVoiceModule::StartDelay && Index == 0)
		{
			// The processor's maximum: the value itself unless zero is greater (a NaN kept).
			StartDelay = 0.0f > Value ? 0.0f : Value;
		}
	}

	void FAtomMixerVoice::ResetParameters()
	{
		Shape.Set(EAtomEnvelopeParameter::Attack, 0.0f);
		Shape.Set(EAtomEnvelopeParameter::Hold, 0.0f);
		Shape.Set(EAtomEnvelopeParameter::Decay, 0.0f);
		Shape.Set(EAtomEnvelopeParameter::Release, 0.0f);
		Shape.Set(EAtomEnvelopeParameter::Sustain, 1.0f);
		Flags &= ~EnvelopeOn;
		StartDelay = 0.0f;
	}

	void FAtomMixerVoice::SetSend(int8 Bus, float Level, uint8 Kind)
	{
		Mix.SetSend(Bus, Level, Kind);
	}

	void FAtomMixerVoice::ResetSends()
	{
		Mix.ClearSends();
		Mix.SetSend(0, 1.0f, 0);
	}

	uint32 FAtomMixerVoice::Render(uint32 Frames, std::span<float* const> Work)
	{
		if ((Flags & (Playing | Paused)) != Playing)
		{
			return 0;
		}
		const uint32 DelayFrames = static_cast<uint32>(
			Simulation::TruncateToInt64((static_cast<float>(MixerRate) * StartDelay) / 1000.0f));
		uint32 Silent = 0;
		if (DelayPlayed < DelayFrames)
		{
			Silent = std::min(Frames, DelayFrames - DelayPlayed);
			for (uint32 Channel = 0; Channel < ChannelCount; ++Channel)
			{
				std::memset(Work[Channel], 0, Silent * sizeof(float));
			}
			DelayPlayed += Silent;
		}

		std::array<float*, AtomSpeakers> Out{};
		for (uint32 Channel = 0; Channel < ChannelCount; ++Channel)
		{
			Out[Channel] = Work[Channel] + Silent;
		}
		// The library carries the resampler's channel count from call to call: a call that makes nothing leaves none,
		// and the calls after it then make frames without writing them.
		uint32 Count = ChannelCount;
		uint32 Produced = 0;
		const uint32 Wanted = Frames - Silent;
		while (Produced < Wanted && Head != nullptr)
		{
			FAtomPacket& Packet = *Head;
			const uint32 Left = Wanted - Produced;
			uint32 Used = 0;
			uint32 Output = 0;
			if (!Resampler.Converts())
			{
				Used = std::min(Packet.Frames, Left);
				Output = Used;
				for (uint32 Channel = 0; Channel < Count; ++Channel)
				{
					std::memcpy(Out[Channel], Packet.Samples[Channel], Used * sizeof(float));
					Out[Channel] += Used;
				}
			}
			else
			{
				Used = std::min(Resampler.InputFor(Left), Packet.Frames);
				const FAtomResampled Made = Resampler.Resample(Count, Used, std::span(Packet.Samples).first(Count),
					Left, std::span(Out).first(Count));
				Count = Made.Channels;
				Output = Made.Frames;
				for (uint32 Channel = 0; Channel < Count; ++Channel)
				{
					Out[Channel] += Output;
				}
			}
			Played += Used;
			Produced += Output;
			Packet.Consume(Used);
			if (Packet.Frames == 0)
			{
				Head = Packet.Next;
				Packet.Next = nullptr;
				Packet.bQueued = false;
				if (Head == nullptr)
				{
					Tail = nullptr;
				}
			}
		}
		const uint32 Made = Silent + Produced;

		if ((Flags & DataEnded) != 0 && Made == 0)
		{
			Flags &= ~(Playing | Released | DataEnded);
			return 0;
		}
		if ((Flags & EnvelopeOn) != 0)
		{
			Shape.Advance(Made);
		}
		if ((Flags & PauseRequested) != 0)
		{
			Flags = (Flags & ~(Paused | PauseRequested)) | Paused;
		}
		float Gain = (Flags & Released) != 0 ? 0.0f : 1.0f;
		if ((Flags & EnvelopeOn) != 0)
		{
			Gain = Shape.Level;
		}
		if ((Flags & Paused) != 0)
		{
			Gain = 0.0f;
		}
		Mix.SetGain(Gain);
		return Made;
	}
}
