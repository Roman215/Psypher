#include "Sound/Cri/AtomRouting.h"

#include "Simulation/Math/SingleFloat.h"

#include <algorithm>

namespace Psypher::Cri
{
	namespace
	{
		using FGains = std::array<float, AtomSpeakers * AtomSpeakers>;

		/** A send's gain from each channel to each speaker, for the given level, gain and matrix. */
		FGains SendGains(uint8 Kind, float Level, float Gain, const FGains& Matrix, uint32 Channels)
		{
			FGains Gains{};
			if (Kind == static_cast<uint8>(EAtomSendKind::Matrix))
			{
				const float Scale = Level * Gain;
				for (uint32 Index = 0; Index < Channels * AtomSpeakers; ++Index)
				{
					Gains[Index] = Scale * Matrix[Index];
				}
			}
			else if (Kind == static_cast<uint8>(EAtomSendKind::Direct)
				|| Kind == static_cast<uint8>(EAtomSendKind::DirectUnscaled))
			{
				const float Scale = Kind == static_cast<uint8>(EAtomSendKind::Direct) ? Level * Gain : Level;
				for (uint32 Channel = 0; Channel < Channels; ++Channel)
				{
					Gains[Channel * (AtomSpeakers + 1)] = Scale;
				}
			}
			return Gains;
		}

		void MultiplyAdd(float* Out, const float* In, uint32 Frames, float Gain)
		{
			for (uint32 Frame = 0; Frame < Frames; ++Frame)
			{
				Out[Frame] = Gain * In[Frame] + Out[Frame];
			}
		}

		/**
		 * The gain ramped from From to To over Frames, four frames abreast as the original's vector loop: the lanes
		 * start a step apart, and each moves four steps after each group of four.
		 */
		void MultiplyAddRampedFours(float* Out, const float* In, uint32 Frames, float From, float To)
		{
			const float Step = (To - From) / static_cast<float>(Frames);
			const float Advance = Step * 4.0f;
			std::array<float, 4> Lanes = {From, Step + From, (Step + Step) + From, Step * 3.0f + From};
			for (uint32 Frame = 0; Frame < Frames; Frame += 4)
			{
				for (uint32 Lane = 0; Lane < 4; ++Lane)
				{
					Out[Frame + Lane] = Lanes[Lane] * In[Frame + Lane] + Out[Frame + Lane];
					Lanes[Lane] = Advance + Lanes[Lane];
				}
			}
		}

		void MultiplyAddRamped(float* Out, const float* In, uint32 Frames, float From, float To)
		{
			const float Step = (To - From) / static_cast<float>(Frames);
			float Gain = From;
			for (uint32 Frame = 0; Frame < Frames; ++Frame)
			{
				Out[Frame] = Gain * In[Frame] + Out[Frame];
				Gain = Step + Gain;
			}
		}

		/** The bus's written extent grown to the speakers and frames a send has just written. */
		void Account(FAtomBusBuffer& Bus, uint32 Speakers, uint32 Frames)
		{
			if (Speakers == 0)
			{
				return;
			}
			Bus.Channels = std::max((Speakers + 1) & ~1u, Bus.Channels);
			Bus.Frames = (std::max(Frames, Bus.Frames) + 31) & ~31u;
		}

		FAtomBusBuffer* SendBus(const FAtomSend& Send, std::span<FAtomBusBuffer* const> Buses)
		{
			const auto Number = static_cast<uint32>(Send.Bus);
			return Send.Bus >= 0 && Number < Buses.size() ? Buses[Number] : nullptr;
		}

		void MixSteady(const FAtomRouting& Routing, const FAtomSend& Send, FAtomBusBuffer& Bus, uint32 Channels,
			uint32 Frames, std::span<const float* const> Input)
		{
			const FGains Gains = SendGains(Send.Kind, Send.Level, Routing.Gain, Routing.Matrix, Channels);
			uint32 Speakers = 0;
			for (uint32 Channel = 0; Channel < Channels; ++Channel)
			{
				for (uint32 Speaker = 0; Speaker < AtomSpeakers; ++Speaker)
				{
					const float Gain = Gains[Channel * AtomSpeakers + Speaker];
					if (!(Gain == 0.0f))
					{
						MultiplyAdd(Bus.Samples[Speaker].data(), Input[Channel], Frames, Gain);
						Speakers = std::max(Speakers, Speaker + 1);
					}
				}
			}
			Account(Bus, Speakers, Frames);
		}

		void MixRamped(const FAtomRouting& Routing, const FAtomSend& Send, FAtomBusBuffer& Bus, uint32 Channels,
			uint32 Frames, std::span<const float* const> Input)
		{
			const FGains From = SendGains(Send.Kind, Send.Level, Routing.Gain, Routing.Matrix, Channels);
			const FGains To = SendGains(Send.Kind, Send.TargetLevel, Routing.TargetGain, Routing.TargetMatrix, Channels);
			// The original ramps the frames in sixteens, then any frames left over by a ramp of their own over the
			// whole move again.
			const uint32 Sixteens = Frames & ~15u;
			uint32 Speakers = 0;
			for (uint32 Channel = 0; Channel < Channels; ++Channel)
			{
				for (uint32 Speaker = 0; Speaker < AtomSpeakers; ++Speaker)
				{
					const float Start = From[Channel * AtomSpeakers + Speaker];
					const float End = To[Channel * AtomSpeakers + Speaker];
					if (Start == 0.0f && End == 0.0f)
					{
						continue;
					}
					float* Out = Bus.Samples[Speaker].data();
					if (Sixteens != 0)
					{
						MultiplyAddRampedFours(Out, Input[Channel], Sixteens, Start, End);
					}
					if (Sixteens < Frames)
					{
						MultiplyAddRamped(Out + Sixteens, Input[Channel] + Sixteens, Frames - Sixteens, Start, End);
					}
					Speakers = std::max(Speakers, Speaker + 1);
				}
			}
			Account(Bus, Speakers, Frames);
		}

		bool IsIdentity(const FGains& Matrix)
		{
			for (uint32 Row = 0; Row < AtomSpeakers; ++Row)
			{
				for (uint32 Column = 0; Column < AtomSpeakers; ++Column)
				{
					const uint32 Expected = Row == Column ? Simulation::FloatBits(1.0f) : 0u;
					if (Simulation::FloatBits(Matrix[Row * AtomSpeakers + Column]) != Expected)
					{
						return false;
					}
				}
			}
			return true;
		}

		/** The targets become the routing's own. */
		void Commit(FAtomRouting& Routing)
		{
			for (FAtomSend& Send : Routing.Sends)
			{
				Send.Level = Send.TargetLevel;
			}
			Routing.Matrix = Routing.TargetMatrix;
			Routing.Gain = Routing.TargetGain;
			Routing.bChanged = false;
			Routing.bPlain = Routing.Gain == 1.0f && IsIdentity(Routing.Matrix);
		}

		FGains Identity()
		{
			FGains Matrix{};
			for (uint32 Speaker = 0; Speaker < AtomSpeakers; ++Speaker)
			{
				Matrix[Speaker * (AtomSpeakers + 1)] = 1.0f;
			}
			return Matrix;
		}
	}

	FAtomRouting FAtomRouting::Made()
	{
		FAtomRouting Routing;
		Routing.Matrix = Identity();
		Routing.TargetMatrix = Routing.Matrix;
		Routing.Gain = 1.0f;
		Routing.TargetGain = 1.0f;
		return Routing;
	}

	void FAtomRouting::SetSend(int8 Bus, float Level, uint8 Kind)
	{
		bChanged = true;
		for (FAtomSend& Send : Sends)
		{
			if (Send.Bus == Bus)
			{
				Send.Kind = Kind;
				Send.TargetLevel = Level;
				return;
			}
		}
		for (FAtomSend& Send : Sends)
		{
			if (Send.Bus == -1)
			{
				Send.Bus = Bus;
				Send.Kind = Kind;
				Send.TargetLevel = Level;
				Send.Level = Level;
				return;
			}
		}
	}

	void FAtomRouting::SetSendLevel(int8 Bus, float Level)
	{
		for (FAtomSend& Send : Sends)
		{
			if (Send.Bus == Bus)
			{
				Send.TargetLevel = Level;
				bChanged = true;
				return;
			}
		}
	}

	void FAtomRouting::ClearSends()
	{
		for (FAtomSend& Send : Sends)
		{
			Send.Bus = -1;
		}
	}

	void FAtomRouting::SetMatrix(int32 Rows, int32 Columns, std::span<const float> Values)
	{
		for (int32 Row = 0; Row < Rows; ++Row)
		{
			for (int32 Column = 0; Column < Columns; ++Column)
			{
				TargetMatrix[static_cast<uint32>(Row) * AtomSpeakers + static_cast<uint32>(Column)]
					= Values[static_cast<std::size_t>(Row) * static_cast<std::size_t>(Columns)
						+ static_cast<std::size_t>(Column)];
			}
		}
		bChanged = true;
	}

	void FAtomRouting::ResetMatrix()
	{
		Matrix = Identity();
		TargetMatrix = Matrix;
		Gain = 1.0f;
		TargetGain = 1.0f;
	}

	void FAtomRouting::SetGain(float NewGain)
	{
		if (!(TargetGain == NewGain))
		{
			TargetGain = NewGain;
			bChanged = true;
		}
	}

	void FAtomRouting::CommitAtOnce()
	{
		Commit(*this);
	}

	void FAtomBusBuffer::Clear()
	{
		if (Channels != 0)
		{
			Channels = 0;
			Frames = 0;
			for (std::array<float, AtomChunkFrames>& Speaker : Samples)
			{
				Speaker.fill(0.0f);
			}
		}
	}

	void MixRouting(FAtomRouting& Routing, std::span<FAtomBusBuffer* const> Buses, uint32 Channels, uint32 Frames,
		std::span<const float* const> Input)
	{
		if (Channels == 0 || Frames == 0)
		{
			if (Routing.bChanged)
			{
				Commit(Routing);
			}
			return;
		}
		if (!Routing.bChanged)
		{
			for (const FAtomSend& Send : Routing.Sends)
			{
				FAtomBusBuffer* Bus = SendBus(Send, Buses);
				if (Bus != nullptr && !(Send.Level == 0.0f))
				{
					MixSteady(Routing, Send, *Bus, Channels, Frames, Input);
				}
			}
			return;
		}
		for (const FAtomSend& Send : Routing.Sends)
		{
			if (FAtomBusBuffer* Bus = SendBus(Send, Buses))
			{
				MixRamped(Routing, Send, *Bus, Channels, Frames, Input);
			}
		}
		Commit(Routing);
	}
}
