#include "Sound/Cri/AtomRack.h"

#include "Simulation/LibrarySort.h"
#include "Sound/Cri/AtomMixerVoice.h"

#include <algorithm>
#include <cstring>

namespace Psypher::Cri
{
	FAtomRack::FAtomRack(uint32 OutputChannels, uint32 Rate, uint32 BusCount)
		: Speakers(OutputChannels)
		, FrameRate(Rate)
		, Buses(std::min(BusCount, AtomMostBuses))
		, BusBuffers(AtomMostBuses, nullptr)
	{
		for (uint32 Number = 0; Number < Buses.size(); ++Number)
		{
			BusBuffers[Number] = &Buses[Number].Buffer;
		}
		for (uint32 Speaker = 0; Speaker < AtomSpeakers; ++Speaker)
		{
			WorkPointers[Speaker] = Work[Speaker].data();
			WorkInputs[Speaker] = Work[Speaker].data();
			OutputPointers[Speaker] = OutputBuffers[Speaker].data();
		}
		if (!Buses.empty())
		{
			Buses[0].Routing.SetSend(0, 1.0f, 0);
		}
		UpdateOrder();
	}

	FAtomRack::~FAtomRack()
	{
		while (FirstVoice != nullptr)
		{
			Leave(*FirstVoice);
		}
	}

	FAtomReverb& FAtomRack::AttachReverb(uint32 Number, uint32 Slot, uint32 Channels, bool bBypassed)
	{
		FAtomBus& Target = Buses[Number];
		Target.Effects[Slot].emplace(Channels, FrameRate);
		Target.Bypassed[Slot] = bBypassed;
		return *Target.Effects[Slot];
	}

	uint32 FAtomRack::Measure(uint32 Number)
	{
		FAtomBus& Measured = Buses[Number];
		Measured.bMeasuring = true;
		uint32 Below = 0;
		for (const FAtomSend& Send : Measured.Routing.Sends)
		{
			const auto Target = static_cast<uint32>(Send.Bus);
			if (Send.Bus < 0 || Target >= Buses.size() || Buses[Target].bMeasuring)
			{
				continue;
			}
			const uint32 Depth = Measure(Target);
			if (Measured.Depth < Depth)
			{
				Measured.Depth = static_cast<uint8>(Depth);
			}
			++Below;
		}
		Measured.bMeasuring = false;
		if (Below == 0)
		{
			Measured.Depth = 0;
			return 1;
		}
		return Measured.Depth + 1u;
	}

	void FAtomRack::UpdateOrder()
	{
		for (uint32 Number = 0; Number < Buses.size(); ++Number)
		{
			Measure(Number);
		}
		Order.fill(-1);
		for (uint32 Number = 0; Number < Buses.size(); ++Number)
		{
			Order[Number] = static_cast<int32>(Number);
		}
		// Deepest first; the order among equals is the console's sort's, which the master's sums depend on.
		Simulation::SortAsLibrary(std::span(Order), [this](int32 A, int32 B) {
			if (A == B)
			{
				return 0;
			}
			if (A < 0)
			{
				return 1;
			}
			if (B < 0)
			{
				return -1;
			}
			return static_cast<int>(Buses[static_cast<uint32>(B)].Depth)
				- static_cast<int>(Buses[static_cast<uint32>(A)].Depth);
		});
	}

	void FAtomRack::Join(FAtomMixerVoice& Voice)
	{
		if (Voice.Rack != nullptr)
		{
			Voice.Rack->Leave(Voice);
		}
		Voice.Rack = this;
		Voice.Next = nullptr;
		Voice.Previous = LastVoice;
		if (LastVoice != nullptr)
		{
			LastVoice->Next = &Voice;
		}
		LastVoice = &Voice;
		if (FirstVoice == nullptr)
		{
			FirstVoice = &Voice;
		}
	}

	void FAtomRack::Leave(FAtomMixerVoice& Voice)
	{
		if (Voice.Rack != this)
		{
			return;
		}
		(Voice.Previous != nullptr ? Voice.Previous->Next : FirstVoice) = Voice.Next;
		(Voice.Next != nullptr ? Voice.Next->Previous : LastVoice) = Voice.Previous;
		Voice.Rack = nullptr;
		Voice.Previous = nullptr;
		Voice.Next = nullptr;
	}

	void FAtomRack::MixVoices(uint32 Frames)
	{
		FAtomMixerVoice* Voice = FirstVoice;
		while (Voice != nullptr)
		{
			const uint32 Made = Voice->Render(Frames, WorkPointers);
			MixRouting(Voice->Mix, BusBuffers, Voice->ChannelCount, Made, WorkInputs);
			FAtomMixerVoice* Following = Voice->Next;
			if ((Voice->Flags & (FAtomMixerVoice::Playing | FAtomMixerVoice::Waiting)) == 0)
			{
				Leave(*Voice);
			}
			Voice = Following;
		}
	}

	void FAtomRack::Process(FAtomBus& Processed, uint32 Frames)
	{
		std::array<float*, AtomSpeakers> Own{};
		for (uint32 Speaker = 0; Speaker < AtomSpeakers; ++Speaker)
		{
			Own[Speaker] = Processed.Buffer.Samples[Speaker].data();
		}
		std::span<float* const> Current = Own;
		std::span<float* const> Other = WorkPointers;
		for (uint32 Slot = 0; Slot < AtomBusEffects; ++Slot)
		{
			if (!Processed.Effects[Slot].has_value() || Processed.Bypassed[Slot])
			{
				continue;
			}
			const FAtomReverbOutput Made = Processed.Effects[Slot]->Process(Processed.Buffer.Channels,
				Processed.Buffer.Frames, Current, Frames, Other);
			Processed.Buffer.Channels = Made.Channels;
			Processed.Buffer.Frames = Made.Frames;
			std::swap(Current, Other);
		}
		if (&Processed == &Buses[0])
		{
			// The master is its own output: when its effects left their result in its own buffer and its routing is
			// plain and unchanged, it is left as it is; else its sound moves aside and its routing mixes it back.
			if (Current.data() == Own.data())
			{
				if (!Processed.Routing.bChanged && Processed.Routing.bPlain)
				{
					return;
				}
				for (uint32 Speaker = 0; Speaker < Processed.Buffer.Channels; ++Speaker)
				{
					std::memcpy(WorkPointers[Speaker], Own[Speaker], Frames * sizeof(float));
				}
				Current = WorkPointers;
			}
			for (std::array<float, AtomChunkFrames>& Speaker : Processed.Buffer.Samples)
			{
				Speaker.fill(0.0f);
			}
		}
		std::array<const float*, AtomSpeakers> Input{};
		std::copy(Current.begin(), Current.end(), Input.begin());
		MixRouting(Processed.Routing, BusBuffers, Processed.Buffer.Channels, Processed.Buffer.Frames, Input);
	}

	uint32 FAtomRack::Mix(uint32 Frames, std::span<float* const> Output)
	{
		for (FAtomBus& Cleared : Buses)
		{
			Cleared.Buffer.Clear();
		}
		MixVoices(Frames);
		for (const int32 Number : Order)
		{
			if (Number >= 0)
			{
				Process(Buses[static_cast<uint32>(Number)], Frames);
			}
		}
		const FAtomBusBuffer& Master = Buses[0].Buffer;
		for (uint32 Speaker = 0; Speaker < Output.size() && Speaker < AtomSpeakers; ++Speaker)
		{
			std::memcpy(Output[Speaker], Master.Samples[Speaker].data(), Master.Frames * sizeof(float));
		}
		return Master.Frames;
	}
}
