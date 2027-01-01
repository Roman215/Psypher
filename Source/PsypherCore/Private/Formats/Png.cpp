#include "Formats/Png.h"

#include "Formats/Deflate.h"
#include "Formats/Inflate.h"
#include "Foundation/BigEndian.h"
#include "Foundation/Crc32.h"

#include <algorithm>
#include <array>
#include <cstdlib>

namespace Psypher
{
	namespace
	{
		constexpr std::array<uint8, 8> Signature{0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
		constexpr uint32 Header = 0x49484452, Palette = 0x504C5445, Clearness = 0x74524E53, Data = 0x49444154, End = 0x49454E44;
		constexpr uint32 MostPixels = 16384;

		/** What a picture's pixels are made of, by its header's number. */
		enum class EKind : uint8 { Grey = 0, Colour = 2, Listed = 3, GreyAndAlpha = 4, ColourAndAlpha = 6 };

		constexpr std::size_t ChannelsOf(EKind Kind)
		{
			switch (Kind)
			{
			case EKind::Colour: return 3;
			case EKind::GreyAndAlpha: return 2;
			case EKind::ColourAndAlpha: return 4;
			default: return 1;
			}
		}

		bool IsRead(EKind Kind, uint8 Depth)
		{
			switch (Kind)
			{
			case EKind::Grey: return Depth == 1 || Depth == 2 || Depth == 4 || Depth == 8 || Depth == 16;
			case EKind::Listed: return Depth == 1 || Depth == 2 || Depth == 4 || Depth == 8;
			case EKind::Colour: case EKind::GreyAndAlpha: case EKind::ColourAndAlpha: return Depth == 8 || Depth == 16;
			default: return false;
			}
		}

		/** The neighbour a row's fourth filter adds: of the left, the upper and the upper left, the nearest to their slope. */
		uint8 Predict(uint8 Left, uint8 Above, uint8 AboveLeft)
		{
			const int32 Slope = int32{Left} + Above - AboveLeft;
			const int32 A = std::abs(Slope - Left), B = std::abs(Slope - Above), C = std::abs(Slope - AboveLeft);
			return A <= B && A <= C ? Left : B <= C ? Above : AboveLeft;
		}

		/** What a filter takes a byte to be by its neighbours. */
		int32 Expected(uint8 Filter, uint8 Left, uint8 Above, uint8 AboveLeft)
		{
			return Filter == 1 ? Left : Filter == 2 ? Above : Filter == 3 ? (Left + Above) / 2 : Filter == 4 ? Predict(Left, Above, AboveLeft) : 0;
		}

		/** The rows' filters undone in place; false for a filter there is none of. */
		bool Unfilter(std::vector<uint8>& Rows, std::size_t RowBytes, std::size_t PixelBytes)
		{
			const std::size_t Stride = RowBytes + 1;
			for (std::size_t Row = 0; Row * Stride < Rows.size(); ++Row)
			{
				uint8* const Now = Rows.data() + Row * Stride + 1;
				const uint8* const Before = Row != 0 ? Now - Stride : nullptr;
				const uint8 Filter = Now[-1];
				if (4 < Filter)
				{
					return false;
				}
				for (std::size_t At = 0; At < RowBytes; ++At)
				{
					const uint8 Left = PixelBytes <= At ? Now[At - PixelBytes] : uint8{0};
					const uint8 Above = Before != nullptr ? Before[At] : uint8{0};
					const uint8 AboveLeft = Before != nullptr && PixelBytes <= At ? Before[At - PixelBytes] : uint8{0};
					Now[At] = static_cast<uint8>(Now[At] + Expected(Filter, Left, Above, AboveLeft));
				}
			}
			return true;
		}

		/** A row's pixels from its samples, as wide as they are stored. */
		void ReadRow(const uint8* From, std::span<uint8> Into, EKind Kind, uint8 Depth, std::span<const uint8> Colours, std::span<const uint8> Clear)
		{
			const std::size_t Channels = ChannelsOf(Kind);
			const auto Sample = [From, Depth](std::size_t Index) -> uint8
			{
				if (Depth == 16) { return From[Index * 2]; }
				const std::size_t Bit = Index * Depth;
				return static_cast<uint8>(From[Bit / 8] >> (8 - Depth - Bit % 8) & ((1 << Depth) - 1));
			};
			for (std::size_t Pixel = 0; Pixel * 4 < Into.size(); ++Pixel)
			{
				uint8* const To = Into.data() + Pixel * 4;
				To[3] = 0xFF;
				const uint8 First = Sample(Pixel * Channels);
				if (Kind == EKind::Listed)
				{
					// A colour the palette has not got stays black.
					for (std::size_t Channel = 0; Channel < 3; ++Channel)
					{
						const std::size_t At = std::size_t{First} * 3 + Channel;
						To[Channel] = At < Colours.size() ? Colours[At] : uint8{0};
					}
					To[3] = First < Clear.size() ? Clear[First] : uint8{0xFF};
				}
				else if (Kind == EKind::Grey || Kind == EKind::GreyAndAlpha)
				{
					To[0] = To[1] = To[2] = Depth < 8 ? static_cast<uint8>(First * 255 / ((1 << Depth) - 1)) : First;
					if (Kind == EKind::GreyAndAlpha) { To[3] = Sample(Pixel * Channels + 1); }
				}
				else
				{
					for (std::size_t Channel = 0; Channel < Channels; ++Channel) { To[Channel] = Sample(Pixel * Channels + Channel); }
				}
			}
		}

		void PutWord(std::vector<uint8>& Into, uint32 Value)
		{
			for (const int32 Shift : {24, 16, 8, 0}) { Into.push_back(static_cast<uint8>(Value >> Shift)); }
		}

		void PutChunk(std::vector<uint8>& Into, uint32 Kind, std::span<const uint8> Bytes)
		{
			PutWord(Into, static_cast<uint32>(Bytes.size()));
			const std::size_t Start = Into.size();
			PutWord(Into, Kind);
			Into.insert(Into.end(), Bytes.begin(), Bytes.end());
			PutWord(Into, Crc32(std::span<const uint8>(Into).subspan(Start)));
		}
	}

	TResult<FTexture> ReadPng(std::span<const uint8> File)
	{
		if (File.size() < Signature.size() || !std::equal(Signature.begin(), Signature.end(), File.begin()))
		{
			return MakeError("not a PNG picture");
		}
		FTexture Picture;
		Picture.Format = ETextureFormat::Rgba8;
		EKind Kind = EKind::Grey;
		uint8 Depth = 0;
		bool bInterlaced = false;
		std::vector<uint8> Packed, Colours, Clear;
		for (std::size_t At = Signature.size(); At + 12 <= File.size();)
		{
			const std::size_t Size = BigEndian::ReadU32(File, At);
			const uint32 Named = BigEndian::ReadU32(File, At + 4);
			if (File.size() - At - 12 < Size)
			{
				break;
			}
			const std::span<const uint8> Chunk = File.subspan(At + 8, Size);
			if (Named == Header && Size == 13)
			{
				Picture.Width = BigEndian::ReadU32(Chunk, 0);
				Picture.Height = BigEndian::ReadU32(Chunk, 4);
				Kind = static_cast<EKind>(Chunk[9]);
				Depth = Chunk[10] == 0 && Chunk[11] == 0 ? Chunk[8] : uint8{0};
				bInterlaced = Chunk[12] != 0;
			}
			else if (Named == Palette) { Colours.assign(Chunk.begin(), Chunk.end()); }
			else if (Named == Clearness) { Clear.assign(Chunk.begin(), Chunk.end()); }
			else if (Named == Data) { Packed.insert(Packed.end(), Chunk.begin(), Chunk.end()); }
			else if (Named == End)
			{
				break;
			}
			At += Size + 12;
		}
		if (bInterlaced)
		{
			return MakeError("an interlaced PNG picture, a kind not read");
		}
		if (!IsRead(Kind, Depth) || Picture.Width == 0 || Picture.Height == 0 || MostPixels < Picture.Width || MostPixels < Picture.Height)
		{
			return MakeError("a PNG picture of a kind not read");
		}
		const std::size_t PixelBits = ChannelsOf(Kind) * Depth, RowBytes = (std::size_t{Picture.Width} * PixelBits + 7) / 8;
		std::vector<uint8> Rows((RowBytes + 1) * Picture.Height);
		if (auto Failed = InflateZlib(Packed, Rows))
		{
			return *Failed;
		}
		if (!Unfilter(Rows, RowBytes, std::max<std::size_t>(PixelBits / 8, 1)))
		{
			return MakeError("a damaged PNG picture");
		}
		const std::size_t Across = std::size_t{Picture.Width} * 4;
		std::vector<uint8>& Pixels = Picture.Levels.emplace_back(Across * Picture.Height);
		for (std::size_t Row = 0; Row < Picture.Height; ++Row)
		{
			ReadRow(Rows.data() + Row * (RowBytes + 1) + 1, std::span(Pixels).subspan(Row * Across, Across), Kind, Depth, Colours,
				Kind == EKind::Listed ? std::span<const uint8>(Clear) : std::span<const uint8>());
		}
		return Picture;
	}

	std::vector<uint8> WritePng(uint32 Width, uint32 Height, std::span<const uint8> Pixels)
	{
		constexpr std::size_t PixelBytes = 4;
		const std::size_t RowBytes = std::size_t{Width} * PixelBytes;
		std::vector<uint8> Rows;
		Rows.reserve((RowBytes + 1) * Height);
		std::vector<uint8> Tried(RowBytes), Best(RowBytes);
		const std::vector<uint8> Nothing(RowBytes);
		for (std::size_t Row = 0; Row < Height; ++Row)
		{
			const uint8* const Now = Pixels.data() + Row * RowBytes;
			const uint8* const Before = Row != 0 ? Now - RowBytes : Nothing.data();
			// The filter whose row strays least from nothing, which packs best as a rule.
			uint64 Least = ~uint64{0};
			uint8 Chosen = 0;
			for (const uint8 Filter : {uint8{0}, uint8{1}, uint8{2}, uint8{4}})
			{
				uint64 Strays = 0;
				for (std::size_t At = 0; At < RowBytes; ++At)
				{
					const uint8 Left = PixelBytes <= At ? Now[At - PixelBytes] : uint8{0};
					const uint8 AboveLeft = PixelBytes <= At ? Before[At - PixelBytes] : uint8{0};
					Tried[At] = static_cast<uint8>(Now[At] - Expected(Filter, Left, Before[At], AboveLeft));
					Strays += static_cast<uint64>(std::abs(static_cast<int8>(Tried[At])));
				}
				if (Strays < Least)
				{
					Least = Strays;
					Chosen = Filter;
					Best.swap(Tried);
				}
			}
			Rows.push_back(Chosen);
			Rows.insert(Rows.end(), Best.begin(), Best.end());
		}
		std::vector<uint8> File(Signature.begin(), Signature.end()), Told;
		PutWord(Told, Width);
		PutWord(Told, Height);
		Told.insert(Told.end(), {8, static_cast<uint8>(EKind::ColourAndAlpha), 0, 0, 0});
		PutChunk(File, Header, Told);
		PutChunk(File, Data, DeflateZlib(Rows));
		PutChunk(File, End, {});
		return File;
	}
}
