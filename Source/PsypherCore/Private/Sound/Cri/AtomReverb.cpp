#include "Sound/Cri/AtomReverb.h"

#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Math/SingleFloat.h"
#include "Sound/Cri/AtomDelayLines.h"
#include "Sound/Cri/AtomShelfFilter.h"

#include <algorithm>
#include <array>

namespace Psypher::Cri
{
	using Simulation::FloatFromBits;
	using Simulation::MinimumOf;

	namespace
	{
		constexpr uint32 MostChannels = 6;
		constexpr uint32 BlockFrames = 256;

		/** The network's delays (milliseconds), left and right, stage by stage. */
		constexpr std::array<float, 5> LeftNetworkDelays = {5.43216f, 8.45346f, 12.4367f, 21.5463f, 34.3876f};
		constexpr std::array<float, 5> RightNetworkDelays = {4.73216f, 9.23446f, 13.4367f, 22.5463f, 33.3876f};

		/** The late reverb's four lines (milliseconds), and the all-pass after each. */
		constexpr std::array<float, 4> LineDelays = {60.0f, 71.9345f, 86.7545f, 95.945f};
		constexpr std::array<float, 4> DiffuserDelays = {7.8f, 1.31f, 6.53f, 3.75f};

		/** What each line's shelf scales the decay's high-frequency ratio by. */
		constexpr std::array<float, 4> DecayShelfFactors = {0x1.e7dc2ep-1f, 0x1.bdcf54p-1f, 0x1.f25f64p-1f, 0x1.b605d8p-1f};

		/** Frames for Milliseconds at Rate, as the library counts them. */
		uint32 FramesFor(float Rate, float Milliseconds)
		{
			return static_cast<uint32>(Simulation::TruncateToInt64((Rate * Milliseconds) / 1000.0f));
		}

		/** A level in millibels as an amplitude: silent at or below -10000, whole at or above 0. */
		float Amplitude(float Millibels)
		{
			if (-10000.0f >= Millibels)
			{
				return 0.0f;
			}
			if (Millibels >= 0.0f)
			{
				return 1.0f;
			}
			return Simulation::Powf(10.0f, (Millibels * 0.01f) / 20.0f);
		}

		/** Value kept within [Low, High] as the library keeps a parameter (below Low: Low). */
		float Within(float Value, float Low, float High)
		{
			return Low > Value ? Low : MinimumOf(High, Value);
		}

		/** Diffusion and density: from 0, scaled to Scale per percent, Whole beyond 100. */
		float Percent(float Value, float Scale, float Whole)
		{
			if (0.0f > Value)
			{
				return 0.0f;
			}
			return 100.0f < Value ? Whole : Value * Scale;
		}

		void Scale(float* Out, const float* In, float Gain, uint32 Frames)
		{
			for (uint32 Frame = 0; Frame < Frames; ++Frame)
			{
				Out[Frame] = Gain * In[Frame];
			}
		}

		void Accumulate(float* Out, const float* In, float Gain, uint32 Frames)
		{
			for (uint32 Frame = 0; Frame < Frames; ++Frame)
			{
				Out[Frame] = Gain * In[Frame] + Out[Frame];
			}
		}

		void Add(float* Out, const float* In, uint32 Frames)
		{
			for (uint32 Frame = 0; Frame < Frames; ++Frame)
			{
				Out[Frame] = In[Frame] + Out[Frame];
			}
		}
	}

	struct FAtomReverb::FState
	{
		uint32 OutputChannels = 0;
		uint32 Rate = 0;
		FAtomReverbParameters Parameters;

		float ReflectionsGain = 0.0f;
		float ReverbGain = 0.0f;
		float Feedback = 0.0f;
		/** The network's stage gains: the left side's five, then the right side's. */
		std::array<float, 10> NetworkGains{};
		float FrontInput = 0.0f;
		float BackInput = 0.0f;
		float CentreInput = 0.0f;
		float FrontOutput = 0.0f;
		float BackOutput = 0.0f;
		float CentreOutput = 0.0f;
		/** The frames the tail still sounds for, and its whole length from the last input. */
		int32 TailLeft = 0;
		int32 TailLength = 0;

		FAtomBiquadBlock RoomShelf;
		std::array<std::array<float, 4>, 2> RoomStates{};
		std::array<FAtomBiquadBlock, 4> DecayShelves;
		std::array<std::array<float, 4>, 4> DecayStates{};
		FAtomFadingDelay Reflections;
		FAtomFadingDelay LateDelay;
		std::array<FAtomDelayLine, 5> LeftNetwork;
		std::array<FAtomDelayLine, 5> RightNetwork;
		std::array<FAtomDelayLine, 4> Lines;
		std::array<FAtomAllpass, 4> Diffusers;

		std::array<std::array<float, BlockFrames>, 8> Work{};

		void Apply(const FAtomReverbParameters& Given);
		void ProcessBlock(uint32 InputChannels, uint32 Frames, uint32 Offset, std::span<float* const> Inputs,
			std::span<float* const> Outputs);
	};

	FAtomReverb::FAtomReverb(uint32 Channels, uint32 Rate) : State(std::make_unique<FState>())
	{
		FState& S = *State;
		S.OutputChannels = std::min(Channels, MostChannels);
		S.Rate = Rate;
		const float WideRate = static_cast<float>(Rate);
		S.Reflections.Initialize(2, Rate * 300 / 1000);
		S.LateDelay.Initialize(2, Rate * 100 / 1000);
		for (std::size_t Stage = 0; Stage < LeftNetworkDelays.size(); ++Stage)
		{
			const uint32 Left = FramesFor(WideRate, LeftNetworkDelays[Stage]);
			S.LeftNetwork[Stage].Initialize(1, Left);
			S.LeftNetwork[Stage].SetDelay(Left);
			const uint32 Right = FramesFor(WideRate, RightNetworkDelays[Stage]);
			S.RightNetwork[Stage].Initialize(1, Right);
			S.RightNetwork[Stage].SetDelay(Right);
		}
		for (std::size_t Line = 0; Line < LineDelays.size(); ++Line)
		{
			const uint32 Frames = FramesFor(WideRate, LineDelays[Line]);
			S.Lines[Line].Initialize(1, Frames);
			S.Lines[Line].SetDelay(Frames);
			S.Diffusers[Line].Initialize(1, FramesFor(WideRate, DiffuserDelays[Line]));
		}
		S.Apply(S.Parameters);
	}

	FAtomReverb::~FAtomReverb() = default;
	FAtomReverb::FAtomReverb(FAtomReverb&& Other) noexcept = default;
	FAtomReverb& FAtomReverb::operator=(FAtomReverb&& Other) noexcept = default;

	void FAtomReverb::SetParameters(const FAtomReverbParameters& Parameters)
	{
		State->Apply(Parameters);
	}

	void FAtomReverb::FState::Apply(const FAtomReverbParameters& Given)
	{
		Parameters = Given;
		const float Room = Within(Given.Room, -10000.0f, 0.0f);
		const float RoomHighFrequency = Within(Given.RoomHighFrequency, -10000.0f, 0.0f);
		const float Decay = Within(Given.DecayTime, 0.1f, 20.0f);
		const float Ratio = Within(Given.DecayHighFrequencyRatio, 0.1f, 2.0f);
		const float ReflectionsLevel = Within(Given.Reflections, -10000.0f, 1000.0f);
		const float ReflectionsDelay = Within(Given.ReflectionsDelay, 0.0f, 0.3f);
		const float ReverbLevel = Within(Given.Reverb, -10000.0f, 2000.0f);
		const float ReverbDelay = Within(Given.ReverbDelay, 0.0f, 0.1f);
		const float Diffusion = Percent(Given.Diffusion, 0.81f, 81.0f);
		const float Density = Percent(Given.Density, 0.01f, 1.0f);
		const float Reference = Within(Given.HighFrequencyReference, 20.0f, 20000.0f);
		const float WideRate = static_cast<float>(Rate);

		ReflectionsGain = Amplitude(Room + ReflectionsLevel);
		ReverbGain = Amplitude(Room + ReverbLevel);
		Feedback = Simulation::Powf(0.001f, 0.1f / Decay) * 0.5f;
		RoomShelf.Set(HighShelf(WideRate, Reference, 1.0f, Amplitude(RoomHighFrequency)));
		Reflections.SetTarget(static_cast<uint32>(Simulation::TruncateToInt64(WideRate * ReflectionsDelay)));
		LateDelay.SetTarget(static_cast<uint32>(Simulation::TruncateToInt64(WideRate * ReverbDelay)));

		const float Coefficient = Diffusion / 100.0f;
		for (std::size_t Line = 0; Line < Diffusers.size(); ++Line)
		{
			Diffusers[Line].Set(FramesFor(WideRate, DiffuserDelays[Line]), Coefficient);
		}

		NetworkGains = {Density * -0x1.aa10e0p-1f, Density * 0x1.81c582p-1f, FloatFromBits(0xBF22FEC5u),
			FloatFromBits(0xBF605532u), FloatFromBits(0x3F49A027u), Density * 0x1.b4f8b6p-1f,
			Density * -0x1.c0aa64p-1f, FloatFromBits(0x3F40E2C1u), FloatFromBits(0xBF550870u),
			FloatFromBits(0xBF22FEC5u)};

		for (std::size_t Line = 0; Line < DecayShelves.size(); ++Line)
		{
			const float Factor = DecayShelfFactors[Line];
			DecayShelves[Line].Set(1.0f <= Ratio ? LowShelf(WideRate, Reference, 0.8f, Factor / Ratio)
												 : HighShelf(WideRate, Reference, 0.8f, Ratio * Factor));
		}

		FrontInput = Amplitude(Given.FrontInput);
		BackInput = Amplitude(Given.BackInput);
		CentreInput = Amplitude(Given.CentreInput);
		FrontOutput = Amplitude(Given.FrontOutput);
		BackOutput = Amplitude(Given.BackOutput);
		CentreOutput = Amplitude(Given.CentreOutput) * 0.71f;
		TailLength = Simulation::TruncateToInt32(((ReverbDelay + ReflectionsDelay) + Decay) * WideRate);
	}

	FAtomReverbOutput FAtomReverb::Process(uint32 InputChannels, uint32 InputFrames, std::span<float* const> Inputs,
		uint32 Frames, std::span<float* const> Outputs)
	{
		FState& S = *State;
		uint32 Present = InputFrames;
		if (InputChannels == 0)
		{
			if (S.TailLeft < 0)
			{
				return {};
			}
			InputChannels = 1;
			Present = 0;
			S.TailLeft -= static_cast<int32>(Frames);
		}
		else
		{
			S.TailLeft = S.TailLength;
		}
		uint32 Count = Present;
		if (Present < Frames)
		{
			for (uint32 Channel = 0; Channel < InputChannels; ++Channel)
			{
				std::fill(Inputs[Channel] + Present, Inputs[Channel] + Frames, 0.0f);
			}
			Count = Frames;
		}
		for (uint32 Done = 0; Done < Count;)
		{
			const uint32 Block = std::min(Count - Done, BlockFrames);
			S.ProcessBlock(InputChannels, Block, Done, Inputs, Outputs);
			Done += Block;
		}
		return {S.OutputChannels, Count};
	}

	void FAtomReverb::FState::ProcessBlock(uint32 InputChannels, uint32 Frames, uint32 Offset,
		std::span<float* const> Inputs, std::span<float* const> Outputs)
	{
		float* Left = Work[0].data();
		float* Right = Work[1].data();
		float* LeftDelayed = Work[2].data();
		float* RightDelayed = Work[3].data();
		float* LeftSum = Work[4].data();
		float* Line1 = Work[5].data();
		float* RightSum = Work[6].data();
		float* Line3 = Work[7].data();

		// The input brought to two channels.
		if (InputChannels == 0)
		{
			std::fill_n(Left, Frames, 0.0f);
			std::fill_n(Right, Frames, 0.0f);
		}
		else
		{
			Scale(Left, Inputs[0] + Offset, FrontInput, Frames);
			Scale(Right, Inputs[InputChannels == 1 ? 0 : 1] + Offset, FrontInput, Frames);
			if (InputChannels > 2)
			{
				Accumulate(Left, Inputs[2] + Offset, CentreInput, Frames);
				Accumulate(Right, Inputs[2] + Offset, CentreInput, Frames);
				if (InputChannels > 5)
				{
					Accumulate(Left, Inputs[4] + Offset, BackInput, Frames);
					Accumulate(Right, Inputs[5] + Offset, BackInput, Frames);
				}
			}
		}

		// The room's high frequencies, then the early reflections' delay.
		float* const Sides[] = {Left, Right};
		RoomShelf.Process(RoomStates, Frames, Sides);
		Reflections.Process(Frames, Sides);

		// The network: each side's sum with its delayed difference, the difference scaled and delayed again.
		Scale(LeftDelayed, Left, NetworkGains[0], Frames);
		Scale(RightDelayed, Right, NetworkGains[5], Frames);
		LeftNetwork[0].Pass(Frames, LeftDelayed);
		RightNetwork[0].Pass(Frames, RightDelayed);
		for (uint32 Stage = 1; Stage < 5; ++Stage)
		{
			const float LeftGain = NetworkGains[Stage];
			const float RightGain = NetworkGains[5 + Stage];
			for (uint32 Frame = 0; Frame < Frames; ++Frame)
			{
				const float A = Left[Frame];
				const float B = LeftDelayed[Frame];
				LeftSum[Frame] = A + B;
				LeftDelayed[Frame] = LeftGain * (A - B);
			}
			for (uint32 Frame = 0; Frame < Frames; ++Frame)
			{
				const float A = Right[Frame];
				const float B = RightDelayed[Frame];
				RightSum[Frame] = A + B;
				RightDelayed[Frame] = RightGain * (A - B);
			}
			LeftNetwork[Stage].Pass(Frames, LeftDelayed);
			RightNetwork[Stage].Pass(Frames, RightDelayed);
			std::swap(Left, LeftSum);
			std::swap(Right, RightSum);
		}
		Add(Left, RightDelayed, Frames);
		Add(Right, LeftDelayed, Frames);
		float* const Early[] = {Left, Right};
		LateDelay.Process(Frames, Early);

		// The late lines read, mixed by sums and differences, filtered, diffused and decayed.
		float* const Line[] = {LeftSum, Line1, RightSum, Line3};
		for (uint32 Index = 0; Index < 4; ++Index)
		{
			float* const Buffer[] = {Line[Index]};
			Lines[Index].ReadFrames(Frames, Buffer);
		}
		for (uint32 Frame = 0; Frame < Frames; ++Frame)
		{
			const float A = Line[0][Frame];
			const float B = Line[1][Frame];
			const float C = Line[2][Frame];
			const float D = Line[3][Frame];
			const float SumAB = A + B;
			const float DifferenceAB = A - B;
			const float SumCD = C + D;
			const float DifferenceCD = C - D;
			Line[0][Frame] = SumAB + SumCD;
			Line[1][Frame] = DifferenceAB + DifferenceCD;
			Line[2][Frame] = SumAB - SumCD;
			Line[3][Frame] = DifferenceAB - DifferenceCD;
		}
		for (uint32 Index = 0; Index < 4; ++Index)
		{
			float* const Buffer[] = {Line[Index]};
			DecayShelves[Index].Process(std::span(DecayStates).subspan(Index, 1), Frames, Buffer);
		}
		for (uint32 Index = 0; Index < 4; ++Index)
		{
			Diffusers[Index].Process(Frames, Line[Index]);
		}
		for (uint32 Index = 0; Index < 4; ++Index)
		{
			Scale(Line[Index], Line[Index], Feedback, Frames);
		}

		// The output: the late lines and the early reflections at their levels, by speaker.
		if (OutputChannels > 1)
		{
			const auto Out = [&](uint32 Channel) { return Outputs[Channel] + Offset; };
			if (FrontOutput <= 0.0f)
			{
				std::fill_n(Out(0), Frames, 0.0f);
				std::fill_n(Out(1), Frames, 0.0f);
			}
			else
			{
				Scale(Out(0), Line[0], FrontOutput * ReverbGain, Frames);
				Scale(Out(1), Line[1], ReverbGain * FrontOutput, Frames);
				Accumulate(Out(0), Left, ReflectionsGain * FrontOutput, Frames);
				Accumulate(Out(1), Right, ReflectionsGain * FrontOutput, Frames);
			}
			if (OutputChannels > 2)
			{
				if (CentreOutput <= 0.0f)
				{
					std::fill_n(Out(2), Frames, 0.0f);
				}
				else
				{
					Scale(Out(2), Line[0], CentreOutput * ReverbGain, Frames);
					Accumulate(Out(2), Line[1], ReverbGain * CentreOutput, Frames);
					Accumulate(Out(2), Left, ReflectionsGain * CentreOutput, Frames);
					Accumulate(Out(2), Right, ReflectionsGain * CentreOutput, Frames);
				}
				if (OutputChannels > 3)
				{
					std::fill_n(Out(3), Frames, 0.0f);
					if (OutputChannels > 5)
					{
						if (BackOutput <= 0.0f)
						{
							std::fill_n(Out(4), Frames, 0.0f);
							std::fill_n(Out(5), Frames, 0.0f);
						}
						else
						{
							Scale(Out(4), Line[2], BackOutput * ReverbGain, Frames);
							Scale(Out(5), Line[3], ReverbGain * BackOutput, Frames);
							Accumulate(Out(4), Right, -(ReflectionsGain * BackOutput), Frames);
							Accumulate(Out(5), Left, -(ReflectionsGain * BackOutput), Frames);
						}
					}
				}
			}
		}

		// The early reflections fed into the first two lines, and the lines written back.
		Add(Line[0], Left, Frames);
		Add(Line[1], Right, Frames);
		for (uint32 Index = 0; Index < 4; ++Index)
		{
			float* const Buffer[] = {Line[Index]};
			Lines[Index].WriteFrames(Frames, Buffer);
		}
	}
}
