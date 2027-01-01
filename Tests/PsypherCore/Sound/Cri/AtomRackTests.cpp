#include "Sound/Cri/AtomMixerVoice.h"
#include "Sound/Cri/AtomRack.h"

#include "Simulation/Math/SingleFloat.h"
#include "Support/AtomRackDigests.h"
#include "Support/AtomReverbCases.h"
#include "Support/Outcome.h"
#include "Support/XorShift32.h"

#include <catch_amalgamated.hpp>

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace Psypher;
using namespace Psypher::Cri;
using namespace Psypher::Tests;

namespace
{
	constexpr uint32 CaseSeed = 0x5241434Bu;
	constexpr std::array<uint32, 4> VoiceChannelCounts = {1, 2, 1, 6};
	constexpr std::array<uint32, 4> ReverbChannelCounts = {2, 8, 6, 1};
	constexpr uint32 MostRate = 96000;
	constexpr uint32 OutputChannels = 8;
	constexpr uint32 MixRate = 48000;

	float Sample(FXorShift32& Random)
	{
		const auto Value = static_cast<int32>(Random.Next());
		return static_cast<float>(Value >> 9) / static_cast<float>(1 << 22);
	}

	float DrawLevel(FXorShift32& Random)
	{
		const uint32 Pick = Random.Below(4);
		if (Pick == 0)
		{
			return 0.0f;
		}
		if (Pick == 1)
		{
			return 1.0f;
		}
		return static_cast<float>(Random.Below(129)) / 64.0f;
	}

	float DrawCell(FXorShift32& Random)
	{
		return Random.Below(3) == 0 ? 0.0f : (static_cast<float>(Random.Below(513)) - 256.0f) / 256.0f;
	}

	uint32 DrawRate(FXorShift32& Random)
	{
		return Random.Below(3) == 0 ? MixRate : 8000 + Random.Below(88001);
	}

	std::vector<float> Cells(FXorShift32& Random, uint32 Count)
	{
		std::vector<float> Values(Count);
		for (float& Value : Values)
		{
			Value = DrawCell(Random);
		}
		return Values;
	}

	/** A send to a drawn bus (one past the last names no bus), at a drawn level, of a drawn kind. */
	struct FDrawnSend
	{
		int8 Bus = 0;
		float Level = 0.0f;
		uint8 Kind = 0;

		static FDrawnSend Draw(FXorShift32& Random, uint32 Buses)
		{
			FDrawnSend Send;
			Send.Bus = static_cast<int8>(Random.Below(Buses + 1));
			Send.Level = DrawLevel(Random);
			Send.Kind = static_cast<uint8>(Random.Below(3));
			return Send;
		}
	};

	struct FVoiceCase
	{
		std::unique_ptr<FAtomMixerVoice> Voice;
		uint32 Channels = 0;
		std::vector<std::vector<std::vector<float>>> Samples;
		std::vector<FAtomPacket> Packets;
		uint32 AttachChunk = 0;
		uint32 StartChunk = 0;
		uint32 Rate = 0;
		std::optional<std::array<float, 5>> Envelope;
		float Delay = 0.0f;
		std::vector<float> Matrix;
		bool bResetSends = false;
		std::vector<FDrawnSend> Sends;
		uint32 Queued = 0;

		void SetMatrix(const std::vector<float>& Rows) const
		{
			std::vector<const float*> Pointers;
			for (uint32 Row = 0; Row < Channels; ++Row)
			{
				Pointers.push_back(Rows.data() + Row * 8);
			}
			Voice->SetMatrix(static_cast<int32>(Channels), 8, Pointers);
		}

		void Attach(FAtomRack& Rack)
		{
			Voice->Attach(Rack, Channels);
			Voice->ResetParameters();
			if (Envelope.has_value())
			{
				for (uint32 Index = 0; Index < Envelope->size(); ++Index)
				{
					Voice->SetModuleParameter(EAtomVoiceModule::Envelope, Index, (*Envelope)[Index]);
				}
				Voice->EnableModule(EAtomVoiceModule::Envelope, true);
			}
			if (Delay != 0.0f)
			{
				Voice->SetModuleParameter(EAtomVoiceModule::StartDelay, 0, Delay);
			}
			Voice->SetRate(Rate);
			SetMatrix(Matrix);
			if (bResetSends)
			{
				Voice->ResetSends();
			}
			for (const FDrawnSend& Send : Sends)
			{
				Voice->SetSend(Send.Bus, Send.Level, Send.Kind);
			}
			for (uint32 Index = 0; Index < Queued; ++Index)
			{
				Voice->Queue(Packets[Index]);
			}
		}
	};

	FVoiceCase DrawVoice(FXorShift32& Random, uint32 Buses)
	{
		FVoiceCase Case;
		Case.Channels = VoiceChannelCounts[Random.Below(4)];
		const uint32 PacketCount = 2 + Random.Below(5);
		for (uint32 Index = 0; Index < PacketCount; ++Index)
		{
			const uint32 Frames = Random.Below(4) == 0 ? 1 + Random.Below(4) : 32 + Random.Below(700);
			std::vector<std::vector<float>>& Channels = Case.Samples.emplace_back(Case.Channels);
			for (std::vector<float>& Channel : Channels)
			{
				Channel.resize(Frames + 1);
				for (float& Value : Channel)
				{
					Value = Sample(Random);
				}
			}
		}
		Case.Packets.resize(PacketCount);
		for (uint32 Index = 0; Index < PacketCount; ++Index)
		{
			FAtomPacket& Packet = Case.Packets[Index];
			Packet.Channels = Case.Channels;
			Packet.Frames = static_cast<uint32>(Case.Samples[Index][0].size()) - 1;
			for (uint32 Channel = 0; Channel < Case.Channels; ++Channel)
			{
				Packet.Samples[Channel] = Case.Samples[Index][Channel].data();
			}
		}
		Case.AttachChunk = Random.Below(3);
		Case.StartChunk = Case.AttachChunk + Random.Below(2);
		Case.Rate = DrawRate(Random);
		if (Random.Below(2) != 0)
		{
			std::array<float, 5> Envelope{};
			for (uint32 Index = 0; Index < 4; ++Index)
			{
				Envelope[Index] = static_cast<float>(Random.Below(161)) / 4.0f;
			}
			Envelope[4] = static_cast<float>(Random.Below(65)) / 64.0f;
			Case.Envelope = Envelope;
		}
		Case.Delay = Random.Below(2) == 0 ? 0.0f : static_cast<float>(Random.Below(129)) / 8.0f;
		Case.Matrix = Cells(Random, Case.Channels * 8);
		Case.bResetSends = Random.Below(2) == 0;
		const uint32 SendCount = Random.Below(3);
		for (uint32 Index = 0; Index < SendCount; ++Index)
		{
			Case.Sends.push_back(FDrawnSend::Draw(Random, Buses));
		}
		Case.Queued = Random.Below(PacketCount + 1);
		Case.Voice = std::make_unique<FAtomMixerVoice>(Case.Channels, MostRate);
		return Case;
	}

	/** A drawn change of one of the rack's buses, made as it is drawn. */
	void ChangeBus(FXorShift32& Random, FAtomRack& Rack, uint32 Buses)
	{
		FAtomRouting& Routing = Rack.Bus(Random.Below(Buses)).Routing;
		switch (Random.Below(7))
		{
		case 0:
			Routing.SetGain(DrawLevel(Random));
			break;
		case 1:
		{
			const auto Target = static_cast<int8>(Random.Below(Buses + 1));
			Routing.SetSendLevel(Target, DrawLevel(Random));
			break;
		}
		case 2:
		{
			const FDrawnSend Send = FDrawnSend::Draw(Random, Buses);
			Routing.SetSend(Send.Bus, Send.Level, Send.Kind);
			break;
		}
		case 3:
			Routing.SetMatrix(8, 8, Cells(Random, 64));
			break;
		case 4:
			Routing.ClearSends();
			break;
		case 5:
			Rack.UpdateOrder();
			break;
		default:
			Routing.CommitAtOnce();
			break;
		}
	}

	/** The rack's buses set as the oracle's script sets them before the first chunk. */
	void SetUpBuses(FXorShift32& Random, FAtomRack& Rack, uint32 Buses)
	{
		for (uint32 Number = 0; Number < Buses; ++Number)
		{
			FAtomRouting& Routing = Rack.Bus(Number).Routing;
			const uint32 SendCount = Random.Below(3);
			for (uint32 Index = 0; Index < SendCount; ++Index)
			{
				const FDrawnSend Send = FDrawnSend::Draw(Random, Buses);
				Routing.SetSend(Send.Bus, Send.Level, Send.Kind);
			}
			if (Random.Below(3) != 0)
			{
				Routing.SetMatrix(8, 8, Cells(Random, 64));
			}
			Routing.SetGain(DrawLevel(Random));
			if (Random.Below(2) == 0)
			{
				Routing.CommitAtOnce();
			}
			if (Random.Below(3) == 0)
			{
				const uint32 Slot = Random.Below(8);
				const bool bBypassed = Random.Below(4) == 0;
				const uint32 Channels = ReverbChannelCounts[Random.Below(4)];
				Rack.AttachReverb(Number, Slot, Channels, bBypassed)
					.SetParameters(DrawReverbParameters(Random).value_or(FAtomReverbParameters{}));
			}
		}
		Rack.UpdateOrder();
	}

	/** A case drawn and run as the oracle's script draws and runs it. */
	std::string DigestCase(uint32 Index)
	{
		FXorShift32 Random(CaseSeed + Index);
		const uint32 Buses = 2 + Random.Below(7);
		FAtomRack Rack(OutputChannels, MixRate, Buses);
		SetUpBuses(Random, Rack, Buses);

		std::vector<FVoiceCase> Voices;
		const uint32 VoiceCount = 1 + Random.Below(4);
		for (uint32 Number = 0; Number < VoiceCount; ++Number)
		{
			Voices.push_back(DrawVoice(Random, Buses));
		}

		std::array<std::array<float, AtomChunkFrames>, OutputChannels> Output{};
		std::array<float*, OutputChannels> OutputPointers{};
		for (uint32 Speaker = 0; Speaker < OutputChannels; ++Speaker)
		{
			OutputPointers[Speaker] = Output[Speaker].data();
		}
		FOutcome Out;
		std::vector<uint32> Queued;
		for (const FVoiceCase& Voice : Voices)
		{
			Queued.push_back(Voice.Queued);
		}
		const uint32 Chunks = 6 + Random.Below(6);
		for (uint32 Chunk = 0; Chunk < Chunks; ++Chunk)
		{
			if (Random.Below(2) == 0)
			{
				for (FVoiceCase& Voice : Voices)
				{
					Voice.Voice->Update();
				}
			}
			for (uint32 Number = 0; Number < Voices.size(); ++Number)
			{
				FVoiceCase& Voice = Voices[Number];
				if (Chunk == Voice.AttachChunk)
				{
					Voice.Attach(Rack);
				}
				if (Chunk == Voice.StartChunk)
				{
					Voice.Voice->Start();
				}
				if (Chunk <= Voice.AttachChunk)
				{
					continue;
				}
				const uint32 Kind = Random.Below(12);
				if (Kind < 4)
				{
					if (Queued[Number] < Voice.Packets.size())
					{
						Voice.Voice->Queue(Voice.Packets[Queued[Number]++]);
					}
				}
				else if (Kind == 4)
				{
					Voice.Voice->SetRate(DrawRate(Random));
				}
				else if (Kind == 5)
				{
					Voice.SetMatrix(Cells(Random, Voice.Channels * 8));
				}
				else if (Kind == 6)
				{
					const FDrawnSend Send = FDrawnSend::Draw(Random, Buses);
					Voice.Voice->SetSend(Send.Bus, Send.Level, Send.Kind);
				}
				else if (Kind == 7)
				{
					Voice.Voice->SetPaused(Random.Below(2) == 1);
				}
				else if (Kind == 8)
				{
					Voice.Voice->Stop();
				}
				else if (Kind == 9)
				{
					Voice.Voice->EndData();
				}
			}
			if (Random.Below(4) == 0)
			{
				ChangeBus(Random, Rack, Buses);
			}
			const uint32 Frames = 32 * (1 + Random.Below(8));
			const uint32 Made = Rack.Mix(Frames, OutputPointers);
			Out.U32(Made);
			for (const std::array<float, AtomChunkFrames>& Speaker : Output)
			{
				for (uint32 Frame = 0; Frame < Made; ++Frame)
				{
					Out.U32(Simulation::FloatBits(Speaker[Frame]));
				}
			}
		}
		for (const FVoiceCase& Voice : Voices)
		{
			Out.U32(Voice.Voice->State());
			Out.U32(Voice.Voice->Position());
		}
		return Out.Digest();
	}
}

TEST_CASE("CRI's mixer mixes voices through its buses chunk by chunk as the original does", "[Sound][Cri]")
{
	for (uint32 Index = 0; Index < AtomRackDigests::Rack.size(); ++Index)
	{
		INFO("case " << Index);
		CHECK(DigestCase(Index) == AtomRackDigests::Rack[Index]);
	}
}
