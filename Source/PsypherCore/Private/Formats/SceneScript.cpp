#include "Formats/SceneScript.h"

#include "Foundation/LittleEndian.h"

#include <algorithm>
#include <bit>

namespace Psypher
{
	namespace
	{
		constexpr std::size_t FileHeaderSize = 0x20;
		constexpr std::size_t PageHeaderSize = 0x30;
		constexpr std::size_t TrackHeaderSize = 0x40;
		constexpr std::size_t KeySize = 0x80;

		struct FChunk
		{
			std::size_t BodySize = 0;
			std::size_t HeaderSize = 0;
			uint16 Children = 0;
		};

		/** The chunk at Offset, if it is tagged Tag and lies within End. */
		TResult<FChunk> ReadChunk(std::span<const uint8> Bytes, std::size_t Offset, std::string_view Tag, std::size_t End)
		{
			if (Offset > End || End - Offset < 0x10 || !std::equal(Tag.begin(), Tag.end(), Bytes.begin() + Offset))
			{
				return MakeError("scene script: no " + std::string(Tag) + " chunk where one belongs");
			}
			FChunk Chunk{LittleEndian::ReadU32(Bytes, Offset + 4), LittleEndian::ReadU32(Bytes, Offset + 8),
				LittleEndian::ReadU16(Bytes, Offset + 0xC)};
			if (Chunk.HeaderSize > End - Offset || Chunk.BodySize > End - Offset - Chunk.HeaderSize)
			{
				return MakeError("scene script: a " + std::string(Tag) + " chunk runs past its parent");
			}
			return Chunk;
		}

		std::string ReadName(std::span<const uint8> Bytes, std::size_t Offset, std::size_t Size)
		{
			const auto First = Bytes.begin() + static_cast<std::ptrdiff_t>(Offset);
			return std::string(First, std::find(First, First + static_cast<std::ptrdiff_t>(Size), uint8{0}));
		}

		float ReadFloat(std::span<const uint8> Bytes, std::size_t Offset)
		{
			return std::bit_cast<float>(LittleEndian::ReadU32(Bytes, Offset));
		}

		FSceneKey ReadKey(std::span<const uint8> Bytes, std::size_t At)
		{
			FSceneKey Key;
			Key.Kind = static_cast<ESceneKeyKind>(Bytes[At]);
			Key.Start = LittleEndian::ReadU16(Bytes, At + 2);
			Key.Length = LittleEndian::ReadU16(Bytes, At + 4);
			Key.Message = LittleEndian::ReadS16(Bytes, At + 6);
			Key.Flags = LittleEndian::ReadU16(Bytes, At + 8);
			Key.Options = LittleEndian::ReadU16(Bytes, At + 0xA);
			Key.Fields = LittleEndian::ReadU16(Bytes, At + 0xC);
			for (std::size_t Index = 0; Index < 4; ++Index)
			{
				Key.Values[Index] = ReadFloat(Bytes, At + 0x10 + Index * 4);
				Key.Integers[Index] = LittleEndian::ReadS32(Bytes, At + 0x30 + Index * 4);
			}
			Key.Command = ReadName(Bytes, At + 0x20, 0x10);
			Key.Animation = ReadName(Bytes, At + 0x40, 0x18);
			Key.NextAnimation = ReadName(Bytes, At + 0x58, 0x18);
			return Key;
		}

		TResult<FSceneTrack> ReadTrack(std::span<const uint8> Bytes, std::size_t At, std::size_t End)
		{
			TResult<FChunk> Chunk = ReadChunk(Bytes, At, "ODBT", End);
			if (!Chunk)
			{
				return Chunk.Error();
			}
			if (Chunk->HeaderSize < TrackHeaderSize)
			{
				return MakeError("scene script: a track header is too short");
			}
			const std::size_t Keys = LittleEndian::ReadU16(Bytes, At + 0x10);
			if (Chunk->BodySize != 0 || Chunk->Children != 0 || Chunk->HeaderSize != TrackHeaderSize + Keys * KeySize)
			{
				return MakeError("scene script: a track's keys do not fill it");
			}
			FSceneTrack Track;
			Track.Actor = ReadName(Bytes, At + 0x28, 0x18);
			Track.Flags = Bytes[At + 0x13];
			std::copy_n(Bytes.begin() + static_cast<std::ptrdiff_t>(At + 0x14), 4, Track.Colour.begin());
			Track.X = ReadFloat(Bytes, At + 0x18);
			Track.Y = ReadFloat(Bytes, At + 0x1C);
			Track.Layer = Bytes[At + 0x20];
			Track.Slot = static_cast<int8>(Bytes[At + 0x21]);
			Track.Keys.reserve(Keys);
			for (std::size_t Index = 0; Index < Keys; ++Index)
			{
				Track.Keys.push_back(ReadKey(Bytes, At + TrackHeaderSize + Index * KeySize));
			}
			return Track;
		}

		TResult<FScenePage> ReadPage(std::span<const uint8> Bytes, std::size_t At, std::size_t End)
		{
			TResult<FChunk> Chunk = ReadChunk(Bytes, At, "ODBP", End);
			if (!Chunk)
			{
				return Chunk.Error();
			}
			if (Chunk->HeaderSize != PageHeaderSize || Chunk->Children != Bytes[At + 0x10])
			{
				return MakeError("scene script: a page has an unknown header");
			}
			FScenePage Page;
			const uint8 Tracks = Bytes[At + 0x10];
			Page.Flags = Bytes[At + 0x11];
			Page.Length = LittleEndian::ReadU16(Bytes, At + 0x12);
			Page.Zoom = ReadFloat(Bytes, At + 0x18);
			std::copy_n(Bytes.begin() + static_cast<std::ptrdiff_t>(At + 0x1C), 4, Page.Tint.begin());
			Page.Sound = LittleEndian::ReadS32(Bytes, At + 0x20);
			const std::size_t BodyEnd = At + Chunk->HeaderSize + Chunk->BodySize;
			std::size_t Position = At + Chunk->HeaderSize;
			Page.Tracks.reserve(Tracks);
			for (uint8 Index = 0; Index < Tracks; ++Index)
			{
				TResult<FSceneTrack> Track = ReadTrack(Bytes, Position, BodyEnd);
				if (!Track)
				{
					return Track.Error();
				}
				Position += TrackHeaderSize + Track->Keys.size() * KeySize;
				Page.Tracks.push_back(std::move(*Track));
			}
			if (Position != BodyEnd)
			{
				return MakeError("scene script: a page does not end with its tracks");
			}
			return Page;
		}
	}

	TResult<FSceneScript> ReadSceneScript(std::span<const uint8> Bytes)
	{
		TResult<FChunk> File = ReadChunk(Bytes, 0, "ODB0", Bytes.size());
		if (!File)
		{
			return File.Error();
		}
		if (File->HeaderSize != FileHeaderSize)
		{
			return MakeError("scene script: an unknown header");
		}
		const std::size_t End = File->HeaderSize + File->BodySize;
		FSceneScript Script;
		std::size_t Position = File->HeaderSize;
		for (uint16 Index = 0; Index < File->Children; ++Index)
		{
			TResult<FScenePage> Page = ReadPage(Bytes, Position, End);
			if (!Page)
			{
				return Page.Error();
			}
			Position += PageHeaderSize + LittleEndian::ReadU32(Bytes, Position + 4);
			Script.Pages.push_back(std::move(*Page));
		}
		if (Position != End)
		{
			return MakeError("scene script: the file does not end with its pages");
		}
		return Script;
	}
}
