#include "Formats/ClassicArea.h"

#include "Foundation/LittleEndian.h"

#include <algorithm>
#include <bit>
#include <optional>
#include <string_view>
#include <tuple>

namespace Psypher
{
	namespace
	{
		constexpr std::size_t FileHeaderSize = 0x20;
		constexpr std::size_t StageHeaderSize = 0x60;
		constexpr std::size_t NameSize = 0x20;
		constexpr std::size_t LaneHeaderSize = 0x20;
		constexpr std::size_t PartSize = 0x30;
		constexpr std::size_t FloorSize = 0x14;
		constexpr std::size_t ShadeHeaderSize = 0x20;
		constexpr std::size_t SpanSize = 0x20;

		/** A chunk's bytes: its header and, after it, its body. */
		struct FChunk
		{
			std::span<const uint8> Header;
			std::span<const uint8> Body;
			uint16 Children = 0;

			std::size_t Size() const { return Header.size() + Body.size(); }
		};

		TResult<FChunk> ReadChunk(std::span<const uint8> Bytes, std::string_view Tag, std::size_t LeastHeader)
		{
			if (Bytes.size() < 0x10 || !std::equal(Tag.begin(), Tag.end(), Bytes.begin()))
			{
				return MakeError("area: no " + std::string(Tag) + " chunk where one belongs");
			}
			const std::size_t Body = LittleEndian::ReadU32(Bytes, 4), Header = LittleEndian::ReadU32(Bytes, 8);
			if (Header < LeastHeader || Bytes.size() < Header || Bytes.size() - Header < Body)
			{
				return MakeError("area: a " + std::string(Tag) + " chunk runs past its parent");
			}
			return FChunk{Bytes.first(Header), Bytes.subspan(Header, Body), LittleEndian::ReadU16(Bytes, 0xC)};
		}

		float ReadFloat(std::span<const uint8> Bytes, std::size_t Offset)
		{
			return std::bit_cast<float>(LittleEndian::ReadU32(Bytes, Offset));
		}

		template <std::size_t Count>
		std::array<uint8, Count> ReadBytes(std::span<const uint8> Bytes, std::size_t Offset)
		{
			std::array<uint8, Count> Out{};
			std::copy_n(Bytes.begin() + static_cast<std::ptrdiff_t>(Offset), Count, Out.begin());
			return Out;
		}

		std::array<float, 4> ReadBox(std::span<const uint8> Bytes, std::size_t Offset)
		{
			return {ReadFloat(Bytes, Offset), ReadFloat(Bytes, Offset + 4), ReadFloat(Bytes, Offset + 8),
				ReadFloat(Bytes, Offset + 12)};
		}

		FAreaPart ReadPart(std::span<const uint8> Bytes, std::size_t At)
		{
			FAreaPart Part;
			Part.X = ReadFloat(Bytes, At);
			Part.Y = ReadFloat(Bytes, At + 4);
			Part.ScaleX = ReadFloat(Bytes, At + 8);
			Part.ScaleY = ReadFloat(Bytes, At + 0xC);
			Part.Turn = ReadFloat(Bytes, At + 0x10);
			Part.AnimationFile = LittleEndian::ReadU16(Bytes, At + 0x14);
			Part.Picture = LittleEndian::ReadU16(Bytes, At + 0x16);
			Part.Animation = LittleEndian::ReadU16(Bytes, At + 0x18);
			Part.Flags = LittleEndian::ReadU16(Bytes, At + 0x1A);
			Part.Colour = ReadBytes<4>(Bytes, At + 0x1C);
			Part.FogColour = ReadBytes<3>(Bytes, At + 0x20);
			Part.Clear = ReadFloat(Bytes, At + 0x24);
			Part.Shade = LittleEndian::ReadS16(Bytes, At + 0x28);
			Part.Delay = LittleEndian::ReadS32(Bytes, At + 0x2C);
			return Part;
		}

		TResult<FAreaLane> ReadLane(const FChunk& Chunk)
		{
			const std::span<const uint8> Bytes = Chunk.Header;
			const std::size_t Parts = LittleEndian::ReadU16(Bytes, 0x18), Floors = LittleEndian::ReadU16(Bytes, 0x1A);
			if (!Chunk.Body.empty() || Bytes.size() < LaneHeaderSize + Parts * PartSize + Floors * FloorSize)
			{
				return MakeError("area: a lane's parts and floors run past it");
			}
			FAreaLane Lane;
			Lane.FactorX = ReadFloat(Bytes, 0x10);
			Lane.FactorY = ReadFloat(Bytes, 0x14);
			Lane.Flags = LittleEndian::ReadU16(Bytes, 0x1C);
			Lane.Shade = LittleEndian::ReadS16(Bytes, 0x1E);
			Lane.Parts.reserve(Parts);
			for (std::size_t Index = 0; Index < Parts; ++Index)
			{
				Lane.Parts.push_back(ReadPart(Bytes, LaneHeaderSize + Index * PartSize));
			}
			for (std::size_t Index = 0; Index < Floors; ++Index)
			{
				const std::size_t At = LaneHeaderSize + Parts * PartSize + Index * FloorSize;
				const std::array<float, 4> Ends = ReadBox(Bytes, At);
				Lane.Floors.push_back({{Ends[0], Ends[1]}, {Ends[2], Ends[3]}, LittleEndian::ReadU32(Bytes, At + 0x10)});
			}
			return Lane;
		}

		std::optional<FError> ReadStage(const FChunk& Chunk, FClassicArea& Area)
		{
			const std::span<const uint8> Bytes = Chunk.Header;
			const std::size_t Names = LittleEndian::ReadU16(Bytes, 0x10);
			if (Bytes.size() != StageHeaderSize + Names * NameSize)
			{
				return MakeError("area: its files' names do not fill the stage's header");
			}
			Area.Width = ReadFloat(Bytes, 0x14);
			Area.Height = ReadFloat(Bytes, 0x18);
			Area.ViewBounds = ReadBox(Bytes, 0x40);
			Area.ActorBounds = ReadBox(Bytes, 0x50);
			for (std::size_t Index = 0; Index < Names; ++Index)
			{
				const std::span<const uint8> Name = Bytes.subspan(StageHeaderSize + Index * NameSize, NameSize);
				Area.Files.emplace_back(Name.begin(), std::find(Name.begin(), Name.end(), uint8{0}));
			}
			std::span<const uint8> Rest = Chunk.Body;
			for (uint16 Index = 0; Index < Chunk.Children; ++Index)
			{
				const TResult<FChunk> Child = ReadChunk(Rest, "OLAN", LaneHeaderSize);
				if (!Child) { return Child.Error(); }
				TResult<FAreaLane> Lane = ReadLane(*Child);
				if (!Lane) { return Lane.Error(); }
				for (const FAreaPart& Part : Lane->Parts)
				{
					if (Names <= Part.Picture || Names <= Part.AnimationFile)
					{
						return MakeError("area: a part is drawn from a file the area does not name");
					}
				}
				Area.Lanes.push_back(std::move(*Lane));
				Rest = Rest.subspan(Child->Size());
			}
			return Rest.empty() ? std::nullopt : std::optional(MakeError("area: the stage does not end with its lanes"));
		}

		std::optional<FError> ReadShades(const FChunk& Chunk, std::vector<FAreaShadeSpan>& Into)
		{
			const std::size_t Spans = LittleEndian::ReadU16(Chunk.Header, 0x10);
			if (Chunk.Body.size() != Spans * SpanSize)
			{
				return MakeError("area: a shade's spans do not fill it");
			}
			for (std::size_t At = 0; At < Chunk.Body.size(); At += SpanSize)
			{
				const std::span<const uint8> Bytes = Chunk.Body.subspan(At, SpanSize);
				Into.push_back({ReadFloat(Bytes, 0), ReadFloat(Bytes, 4), LittleEndian::ReadS16(Bytes, 8),
					{ReadBytes<3>(Bytes, 0xA), ReadBytes<3>(Bytes, 0xD)}, {ReadFloat(Bytes, 0x10), ReadFloat(Bytes, 0x14)},
					{ReadBytes<4>(Bytes, 0x18), ReadBytes<4>(Bytes, 0x1C)}});
			}
			return std::nullopt;
		}
	}

	TResult<FClassicArea> ReadClassicArea(std::span<const uint8> Bytes)
	{
		const TResult<FChunk> File = ReadChunk(Bytes, "OARE", FileHeaderSize);
		if (!File) { return File.Error(); }
		const TResult<FChunk> Stage = ReadChunk(File->Body, "OSTG", StageHeaderSize);
		if (!Stage) { return Stage.Error(); }
		FClassicArea Area;
		if (const auto Failed = ReadStage(*Stage, Area)) { return *Failed; }
		std::span<const uint8> Rest = File->Body.subspan(Stage->Size());
		for (const auto& [Counted, Tag, Into] : {std::tuple{0x18, "OSSE", &Area.LaneShades}, std::tuple{0x1C, "OSOE", &Area.ActorShades}})
		{
			if (LittleEndian::ReadU32(File->Header, static_cast<std::size_t>(Counted)) == 0) { continue; }
			const TResult<FChunk> Shades = ReadChunk(Rest, Tag, ShadeHeaderSize);
			if (!Shades) { return Shades.Error(); }
			if (const auto Failed = ReadShades(*Shades, *Into)) { return *Failed; }
			if (Into == &Area.LaneShades) { Area.Shades = LittleEndian::ReadS32(Shades->Header, 0x14); }
			Rest = Rest.subspan(Shades->Size());
		}
		if (!Rest.empty()) { return MakeError("area: the file does not end with its shades"); }
		return Area;
	}
}
