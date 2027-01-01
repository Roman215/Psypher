#include "Formats/Cri/HcaDecoder.h"

#include "Formats/Cri/Data/HcaTableData.h"
#include "Formats/Cri/HcaTransform.h"

#include <algorithm>
#include <iterator>

namespace Psypher::Cri
{
	namespace
	{
		constexpr int32 Done = 11;
		/** The furthest from the first sample a subframe may be and still be read (not passed over). */
		constexpr int64 ReadReach = 0x480;
		/** The furthest it may be and still be transformed. */
		constexpr int64 TransformReach = 0x100;
		constexpr std::size_t BlockSlack = 4;

		/** Each channel's part, by its track's channel count and the channels' arrangement (the library's table). */
		std::array<uint8, HcaMaxChannels> ChannelKinds(uint32 Channels, uint32 Tracks, uint32 Arrangement, bool bStereo)
		{
			std::array<uint8, HcaMaxChannels> Kinds{};
			const uint32 PerTrack = Channels / Tracks;
			if (!bStereo || PerTrack == 1)
			{
				return Kinds;
			}
			std::array<uint8, 8> Pattern{};
			switch (PerTrack)
			{
			case 2: Pattern = {1, 2}; break;
			case 3: Pattern = {1, 2, 0}; break;
			case 4: Pattern = Arrangement == 0 ? std::array<uint8, 8>{1, 2, 1, 2} : std::array<uint8, 8>{1, 2, 0, 0}; break;
			case 5: Pattern = Arrangement < 3 ? std::array<uint8, 8>{1, 2, 0, 1, 2} : std::array<uint8, 8>{1, 2, 0, 0, 0}; break;
			case 6: Pattern = {1, 2, 0, 0, 1, 2}; break;
			case 7: Pattern = {1, 2, 0, 0, 1, 2, 0}; break;
			case 8: Pattern = {1, 2, 0, 0, 1, 2, 1, 2}; break;
			default: break;
			}
			for (uint32 Track = 0; Track < Tracks; ++Track)
			{
				for (uint32 Index = 0; Index < PerTrack && Index < Pattern.size(); ++Index)
				{
					Kinds[Track * PerTrack + Index] = Pattern[Index];
				}
			}
			return Kinds;
		}
	}

	TResult<FHcaDecoder> FHcaDecoder::Create(const FHcaHeader& Header)
	{
		FHcaDecoder Decoder;
		if (std::optional<FError> Error = Decoder.Restart(Header))
		{
			return *Error;
		}
		return Decoder;
	}

	std::optional<FError> FHcaDecoder::Restart(const FHcaHeader& Header)
	{
		if (Header.Channels < 1 || Header.Channels > HcaMaxChannels || Header.Tracks < 1 || Header.MinResolution != 1 ||
			Header.MaxResolution != 15 || Header.TotalBands > 128 || Header.BaseBands + Header.StereoBands > 128)
		{
			return MakeError("HCA: a layout the game's decoder does not take");
		}
		const int32 Groups = Header.HighGroups();
		if (Header.HighGroupBands > 0 && Header.BaseBands + Header.StereoBands + std::max(Groups, 0) > 128)
		{
			return MakeError("HCA: more high groups than its scale factors hold");
		}
		Format = Header;
		HighGroups = Groups;
		const std::array<uint8, HcaMaxChannels> Kinds =
			ChannelKinds(Header.Channels, Header.Tracks, Header.Arrangement, Header.StereoBands > 0);
		Channels.resize(Header.Channels);
		for (uint32 Index = 0; Index < Header.Channels; ++Index)
		{
			Channels[Index] = FChannel{};
			Channels[Index].Kind = Kinds[Index];
			Channels[Index].Coded = Header.BaseBands + (Kinds[Index] != 2 ? Header.StereoBands : 0);
		}
		Block.assign(Header.BlockSize + BlockSlack, 0);
		Position = 0;
		Noise = 0;
		Boundary = 0;
		Step = Done;
		SkipLeft = 0;
		CountLeft = 0;
		return std::nullopt;
	}

	std::optional<FError> FHcaDecoder::Feed(std::span<const uint8> Bytes)
	{
		if (Bytes.size() < Format.BlockSize || Bytes[0] != 0xFF || Bytes[1] != 0xFF)
		{
			return MakeError("HCA: a block without its sync");
		}
		std::copy_n(Bytes.begin(), Format.BlockSize, Block.begin());
		Position = 0;
		Step = 1;
		return std::nullopt;
	}

	uint32 FHcaDecoder::Bits(uint32 At, uint32 Count) const
	{
		const uint32 Byte = std::min<uint32>(At >> 3, static_cast<uint32>(Block.size() - 2));
		const uint32 Window = (static_cast<uint32>(Block[Byte]) << 8 | Block[Byte + 1]) & (0xFFFFu >> (At & 7));
		return Window >> (16 - Count - (At & 7));
	}

	std::optional<FError> FHcaDecoder::ReadBlockHeader()
	{
		uint32 At = Position;
		Noise = Bits(At + 16, 9);
		Boundary = Bits(At + 25, 7);
		At += 32;
		for (FChannel& Channel : Channels)
		{
			const uint32 Value = Bits(At, 9);
			const uint32 DeltaBits = Value >> 6;
			const uint32 First = Value & 0x3F;
			if (DeltaBits == 0)
			{
				Channel.Scales.fill(0);
				At += 3;
			}
			else
			{
				const uint32 Start = At;
				At += 9;
				Channel.Scales[0] = static_cast<uint8>(First);
				if (Value < 0x180)
				{
					const uint32 Escape = (1u << DeltaBits) - 1;
					uint32 Scale = First;
					for (uint32 Band = 1; Band < Channel.Coded; ++Band)
					{
						const uint32 Delta = Bits(At, DeltaBits);
						At += DeltaBits;
						if (Delta == Escape)
						{
							Scale = Bits(At, 6);
							At += 6;
						}
						else
						{
							Scale = Scale - (Escape >> 1) + Delta;
						}
						Channel.Scales[Band] = static_cast<uint8>(Scale);
					}
				}
				else if (Channel.Coded > 1)
				{
					for (uint32 Band = 1; Band < Channel.Coded; ++Band)
					{
						Channel.Scales[Band] = static_cast<uint8>(Bits(At, 6));
						At += 6;
					}
					At = Start + 3 + Channel.Coded * 6;
				}
			}
			if (Channel.Kind == 2)
			{
				// A first intensity of 15 leaves the block's others as the last block left them, and reads no further.
				const uint32 Pair = Bits(At, 8);
				Channel.Intensity[0] = static_cast<uint8>(Pair >> 4);
				if ((Pair >> 4) < 15)
				{
					Channel.Intensity[1] = static_cast<uint8>(Pair & 0xF);
					for (uint32 Index = 1; Index < 4; ++Index)
					{
						const uint32 Next = Bits(At + 8 * Index, 8);
						Channel.Intensity[2 * Index] = static_cast<uint8>(Next >> 4);
						Channel.Intensity[2 * Index + 1] = static_cast<uint8>(Next & 0xF);
					}
					At += 32;
				}
			}
			else
			{
				const uint32 Base = Format.BaseBands + Format.StereoBands;
				for (int32 Group = 0; Group < HighGroups; ++Group)
				{
					Channel.Scales[Base + Group] = static_cast<uint8>(Bits(At, 6));
					At += 6;
				}
			}
		}

		const int32 Packed = static_cast<int32>(Noise << 8) - static_cast<int32>(Boundary);
		const int32 Curve = static_cast<int32>(std::size(HcaTableData::Resolutions));
		for (FChannel& Channel : Channels)
		{
			for (uint32 Band = 0; Band < Channel.Coded; ++Band)
			{
				const uint8 Scale = Channel.Scales[Band];
				if (Scale == 0)
				{
					Channel.Resolutions[Band] = 0;
					continue;
				}
				const int32 Place = ((Packed + static_cast<int32>(Band)) >> 8) - 2 - ((Scale * 5) >> 1);
				Channel.Resolutions[Band] = Place <= -4 ? uint8{15} : Place + 3 < Curve ? HcaTableData::Resolutions[Place + 3] : uint8{1};
			}
			std::fill(Channel.Resolutions.begin() + Channel.Coded, Channel.Resolutions.end(), uint8{0});
			for (uint32 Band = 0; Band < Channel.Coded; ++Band)
			{
				if (Channel.Scales[Band] >= std::size(HcaTableData::Scales))
				{
					return MakeError("HCA: a scale factor past the decoder's table");
				}
				Channel.Gains[Band] = HcaTableData::Ranges[Channel.Resolutions[Band]] * HcaTableData::Scales[Channel.Scales[Band]];
			}
		}
		if (At <= Format.BlockSize * 8)
		{
			Position = At;
		}
		++Step;
		return std::nullopt;
	}

	void FHcaDecoder::CopySubframe(std::span<float> Out)
	{
		Step = std::max(Step, 2);
		const std::size_t First = static_cast<std::size_t>(Step - 2) * HcaSubframeSamples;
		for (std::size_t Channel = 0; Channel < Channels.size() && !Out.empty(); ++Channel)
		{
			for (std::size_t Sample = 0; Sample < HcaSubframeSamples; ++Sample)
			{
				const std::size_t At = 2 + ((First + Sample) * Channels.size() + Channel) * 2;
				Out[Channel * HcaSubframeSamples + Sample] = static_cast<float>(static_cast<int16>(Block[At] << 8 | Block[At + 1])) / 32768.0f;
			}
		}
		++Step;
		if (Step == 10)
		{
			Step = Done;
		}
	}

	std::optional<FError> FHcaDecoder::DecodeSubframe(std::span<float> Out)
	{
		if (Format.bPlain)
		{
			CopySubframe(Out);
			return std::nullopt;
		}
		if (Step == 1)
		{
			if (std::optional<FError> Error = ReadBlockHeader())
			{
				return Error;
			}
		}
		const int32 Subframe = Step - 2;

		// The coefficients, read through a word refilled 16 bits at a time.
		uint32 At = Position;
		uint32 Word = Bits(At & ~7u, 16);
		int32 Held = 16 - static_cast<int32>(At & 7);
		std::size_t Next = (At >> 3) + 2;
		for (FChannel& Channel : Channels)
		{
			for (uint32 Band = 0; Band < Channel.Coded; ++Band)
			{
				const uint8 Resolution = Channel.Resolutions[Band];
				const int32 Width = HcaTableData::CodeWidths[Resolution];
				if (Held < 16)
				{
					const std::size_t Byte = std::min(Next, Block.size() - 2);
					Word = Word << 16 | static_cast<uint32>(Block[Byte]) << 8 | Block[Byte + 1];
					Next += 2;
					Held += 16;
				}
				const uint32 Code = (Word >> ((Held - Width) & 31)) & ((1u << Width) - 1);
				float Value;
				int32 Used;
				if (Resolution < 8)
				{
					Value = HcaTableData::CodeValues[Resolution][Code];
					Used = HcaTableData::CodeBits[Resolution][Code];
				}
				else
				{
					const int32 Signed = (1 - static_cast<int32>((Code * 2) & 2)) * static_cast<int32>(Code >> 1);
					Value = static_cast<float>(Signed);
					Used = Width - (Signed == 0 ? 1 : 0);
				}
				Held -= Used;
				Channel.Spectra[Band] = Channel.Gains[Band] * Value;
			}
			std::fill(Channel.Spectra.begin() + Channel.Coded, Channel.Spectra.end(), 0.0f);
		}
		At = (At - (At & 7)) - static_cast<uint32>(Held) + static_cast<uint32>(Next - (Position >> 3)) * 8;
		if (At <= Format.BlockSize * 8)
		{
			Position = At;
		}
		++Step;

		// The high bands rebuilt from the bands below them, mirrored down from the base's top.
		if (static_cast<int32>(Format.HighGroupBands) > 0)
		{
			const int32 Base = static_cast<int32>(Format.BaseBands + Format.StereoBands);
			const int32 Total = static_cast<int32>(Format.TotalBands);
			for (FChannel& Channel : Channels)
			{
				if (Channel.Kind == 2)
				{
					continue;
				}
				int32 Target = Base;
				int32 Source = Base - 1;
				for (int32 Group = 0; Group < HighGroups; ++Group)
				{
					if (Target >= Total)
					{
						continue;
					}
					const int32 Count = std::min(static_cast<int32>(Format.HighGroupBands), Total - Target);
					for (int32 Band = 0; Band < Count; ++Band, ++Target, --Source)
					{
						const int32 Index = Channel.Scales[Base + Group] + 63 - (Source >= 0 ? Channel.Scales[Source] : 0);
						if (Source < 0 || Index < 0 || Index >= static_cast<int32>(std::size(HcaTableData::HighBandScale)))
						{
							return MakeError("HCA: a high band rebuilt from past the decoder's table");
						}
						Channel.Spectra[Target] = HcaTableData::HighBandScale[Index] * Channel.Spectra[Source];
					}
				}
				Channel.Spectra[127] = 0.0f;
			}
		}

		// Intensity stereo: the first channel's stereo bands shared out between the pair.
		if (Format.StereoBands > 0)
		{
			for (std::size_t Index = 0; Index + 1 < Channels.size(); ++Index)
			{
				FChannel& First = Channels[Index];
				FChannel& Second = Channels[Index + 1];
				if (First.Kind != 1)
				{
					continue;
				}
				const float Ratio = HcaTableData::Intensity[Second.Intensity[Subframe]];
				const float Other = 2.0f - Ratio;
				for (uint32 Band = Format.BaseBands; Band < Format.TotalBands; ++Band)
				{
					const float Low = First.Spectra[Band];
					First.Spectra[Band] = Ratio * Low;
					Second.Spectra[Band] = Other * Low;
				}
			}
		}

		if (!Out.empty())
		{
			for (std::size_t Index = 0; Index < Channels.size(); ++Index)
			{
				FChannel& Channel = Channels[Index];
				InverseTransform(Channel.Overlap, Channel.Spectra, Out.subspan(Index * HcaSubframeSamples).first<HcaSubframeSamples>());
			}
		}
		if (Step == 10)
		{
			Step = Done;
		}
		return std::nullopt;
	}

	TResult<uint32> FHcaDecoder::Decode(std::span<float> Out)
	{
		if (Out.size() < Channels.size() * HcaSubframeSamples)
		{
			return MakeError("HCA: no room for a subframe's samples");
		}
		if (Step < 1 || Step > 10)
		{
			return 0u;
		}
		if (SkipLeft < 1 && CountLeft >= HcaSubframeSamples)
		{
			if (std::optional<FError> Error = DecodeSubframe(Out))
			{
				return *Error;
			}
			CountLeft -= HcaSubframeSamples;
			if (CountLeft == 0)
			{
				Step = Done;
			}
			return HcaSubframeSamples;
		}
		if (CountLeft < 1)
		{
			Step = Done;
			return 0u;
		}
		if (SkipLeft > ReadReach)
		{
			// Far from the first sample: the subframe is passed over unread, its block's header with it.
			if (Step == 1)
			{
				Step = 2;
			}
			Step += Step + 1 == 10 ? 2 : 1;
			SkipLeft -= HcaSubframeSamples;
			return 0u;
		}
		if (SkipLeft > TransformReach)
		{
			if (std::optional<FError> Error = DecodeSubframe({}))
			{
				return *Error;
			}
			SkipLeft -= HcaSubframeSamples;
			return 0u;
		}
		if (std::optional<FError> Error = DecodeSubframe(Out))
		{
			return *Error;
		}
		if (SkipLeft >= HcaSubframeSamples)
		{
			SkipLeft -= HcaSubframeSamples;
			return 0u;
		}
		const int64 End = std::min<int64>(HcaSubframeSamples, CountLeft + SkipLeft);
		const int64 Made = End - SkipLeft;
		if (SkipLeft > 0)
		{
			for (std::size_t Index = 0; Index < Channels.size(); ++Index)
			{
				float* Samples = Out.data() + Index * HcaSubframeSamples;
				std::copy(Samples + SkipLeft, Samples + End, Samples);
			}
			SkipLeft = 0;
		}
		CountLeft -= Made;
		if (CountLeft < 1)
		{
			Step = Done;
		}
		return static_cast<uint32>(Made);
	}
}
