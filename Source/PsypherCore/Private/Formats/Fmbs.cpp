#include "Formats/Fmbs.h"

#include "Foundation/BigEndian.h"
#include "Foundation/LittleEndian.h"

#include <algorithm>
#include <array>
#include <bit>
#include <optional>
#include <string>

namespace Psypher
{
	namespace
	{
		constexpr std::array<uint8, 4> Signature = {'F', 'M', 'B', 'S'};
		constexpr std::size_t HeaderSize = 0x120;
		constexpr uint16 Version = 0x72;
		constexpr uint8 BigEndianFlag = 0x01;
		constexpr std::size_t NameAt = 0x80;
		constexpr std::size_t NameSize = 0x20;
		constexpr std::size_t AnimationNameSize = 24;

		/** A table's offset slot in the header, its count's field (the parts' is 32 bits) and its record's size. */
		struct FTableLayout
		{
			std::size_t Slot;
			std::size_t CountAt;
			std::size_t Record;
		};

		enum ETable : std::size_t
		{
			ColourFans, TextureFans, PositionFans, BoxShapes, Parts, Boxes, Frames, Transforms, Keys, Animations,
			Sequences, Events, UnusedA, UnusedB, TableCount
		};

		constexpr FTableLayout Layouts[TableCount] = {
			{0xB0, 0x54, 0x18}, {0xB8, 0x56, 0x30}, {0xC0, 0x58, 0x30}, {0xC8, 0x5A, 0x50}, {0xD0, 0x50, 0x10},
			{0xD8, 0x5C, 0x08}, {0xE0, 0x62, 0x1C}, {0xE8, 0x5E, 0x24}, {0xF0, 0x60, 0x20}, {0xF8, 0x64, 0x30},
			{0x100, 0x66, 0x18}, {0x108, 0x6A, 0x14}, {0x110, 0x6C, 0x60}, {0x118, 0x6E, 0x78}};

		/** The file's fields, read in its byte order; the caller guarantees the bytes exist. */
		class FFields
		{
		public:
			FFields(std::span<const uint8> InBytes, bool bInBigEndian) : Bytes(InBytes), bBigEndian(bInBigEndian) {}

			uint8 U8(std::size_t At) const { return Bytes[At]; }
			int8 S8(std::size_t At) const { return static_cast<int8>(Bytes[At]); }
			uint16 U16(std::size_t At) const { return bBigEndian ? BigEndian::ReadU16(Bytes, At) : LittleEndian::ReadU16(Bytes, At); }
			uint32 U32(std::size_t At) const { return bBigEndian ? BigEndian::ReadU32(Bytes, At) : LittleEndian::ReadU32(Bytes, At); }
			int32 S32(std::size_t At) const { return static_cast<int32>(U32(At)); }
			float F32(std::size_t At) const { return std::bit_cast<float>(U32(At)); }

			/** A table's offset: the PS3's 32 bits in its slot's first half, the PS4's the whole 64. */
			uint64 Offset(std::size_t Slot) const { return bBigEndian ? BigEndian::ReadU32(Bytes, Slot) : LittleEndian::ReadU64(Bytes, Slot); }

			FSpritePoint Point(std::size_t At) const { return {F32(At), F32(At + 4)}; }

			std::array<float, 4> Bounds(std::size_t At) const { return {F32(At), F32(At + 4), F32(At + 8), F32(At + 12)}; }

			FSpriteColour Colour(std::size_t At) const { return {U8(At), U8(At + 1), U8(At + 2), U8(At + 3)}; }

			FSpriteEventValues Event(std::size_t At) const { return {U32(At), U16(At + 4), U16(At + 6), U32(At + 8)}; }

			std::string Text(std::size_t At, std::size_t Size) const
			{
				const auto Begin = Bytes.begin() + static_cast<std::ptrdiff_t>(At);
				return std::string(Begin, std::find(Begin, Begin + static_cast<std::ptrdiff_t>(Size), uint8{0}));
			}

		private:
			std::span<const uint8> Bytes;
			bool bBigEndian;
		};

		struct FTable
		{
			std::size_t Offset = 0;
			std::size_t Count = 0;
			std::size_t Record = 0;
		};

		template <typename TRecord, typename TReadOne>
		std::vector<TRecord> ReadRecords(const FTable& Table, TReadOne&& ReadOne)
		{
			std::vector<TRecord> Records;
			Records.reserve(Table.Count);
			for (std::size_t Index = 0; Index < Table.Count; ++Index)
			{
				Records.push_back(ReadOne(Table.Offset + Index * Table.Record));
			}
			return Records;
		}

		template <typename TFan>
		TFan PointFan(const FFields& Fields, std::size_t At)
		{
			TFan Fan;
			for (std::size_t Vertex = 0; Vertex < SpriteFanVertices; ++Vertex)
			{
				Fan[Vertex] = Fields.Point(At + Vertex * 8);
			}
			return Fan;
		}

		void ReadTables(const FFields& Fields, const FTable (&Tables)[TableCount], FSpriteAnimationSet& Set)
		{
			Set.ColourFans = ReadRecords<FSpriteColourFan>(Tables[ColourFans], [&](std::size_t At) {
				FSpriteColourFan Fan;
				for (std::size_t Vertex = 0; Vertex < SpriteFanVertices; ++Vertex)
				{
					Fan[Vertex] = Fields.Colour(At + Vertex * 4);
				}
				return Fan;
			});
			Set.TextureFans = ReadRecords<FSpritePointFan>(Tables[TextureFans], [&](std::size_t At) { return PointFan<FSpritePointFan>(Fields, At); });
			Set.PositionFans = ReadRecords<FSpritePointFan>(Tables[PositionFans], [&](std::size_t At) { return PointFan<FSpritePointFan>(Fields, At); });
			Set.BoxShapes = ReadRecords<FSpriteBoxShape>(Tables[BoxShapes], [&](std::size_t At) {
				FSpriteBoxShape Shape;
				for (std::size_t Corner = 0; Corner < 4; ++Corner)
				{
					Shape.Corners[Corner] = Fields.Point(At + Corner * 8);
					Shape.Edges[Corner] = {Fields.F32(At + 0x20 + Corner * 12), Fields.F32(At + 0x24 + Corner * 12), Fields.F32(At + 0x28 + Corner * 12)};
				}
				return Shape;
			});
			Set.Parts = ReadRecords<FSpritePart>(Tables[Parts], [&](std::size_t At) {
				return FSpritePart{Fields.U8(At + 5), Fields.U8(At + 6), Fields.U8(At + 7), Fields.U16(At + 8), Fields.U16(At + 0xA), Fields.U16(At + 0xC), Fields.U16(At + 0xE), Fields.U32(At)};
			});
			Set.Boxes = ReadRecords<FSpriteBox>(Tables[Boxes], [&](std::size_t At) {
				return FSpriteBox{Fields.U16(At), Fields.U8(At + 2), Fields.U8(At + 3), Fields.U32(At + 4)};
			});
			Set.Frames = ReadRecords<FSpriteFrame>(Tables[Frames], [&](std::size_t At) {
				return FSpriteFrame{Fields.Bounds(At), Fields.U32(At + 0x10), Fields.U16(At + 0x14), Fields.U16(At + 0x16), Fields.U8(At + 0x18), Fields.U8(At + 0x19)};
			});
			Set.Transforms = ReadRecords<FSpriteTransform>(Tables[Transforms], [&](std::size_t At) {
				return FSpriteTransform{{Fields.F32(At), Fields.F32(At + 4), Fields.F32(At + 8)}, {Fields.F32(At + 0xC), Fields.F32(At + 0x10), Fields.F32(At + 0x14)},
					{Fields.F32(At + 0x18), Fields.F32(At + 0x1C)}, Fields.Colour(At + 0x20)};
			});
			Set.Keys = ReadRecords<FSpriteKey>(Tables[Keys], [&](std::size_t At) {
				return FSpriteKey{Fields.U16(At), Fields.U16(At + 4), Fields.U16(At + 6), Fields.U32(At + 8), Fields.U16(At + 0xC), Fields.U8(At + 0xE), Fields.U8(At + 0xF),
					Fields.U8(At + 0x10), Fields.U8(At + 0x11), Fields.U8(At + 0x12), Fields.S8(At + 0x13), Fields.Event(At + 0x14)};
			});
			Set.Animations = ReadRecords<FSpriteAnimation>(Tables[Animations], [&](std::size_t At) {
				return FSpriteAnimation{Fields.Text(At + 0x10, AnimationNameSize), Fields.Bounds(At), Fields.U16(At + 0x28), Fields.U8(At + 0x2A), Fields.U8(At + 0x2B),
					Fields.U16(At + 0x2C), Fields.U8(At + 0x2E), Fields.U8(At + 0x2F)};
			});
			Set.Sequences = ReadRecords<FSpriteSequence>(Tables[Sequences], [&](std::size_t At) {
				return FSpriteSequence{Fields.U16(At), Fields.U16(At + 2), Fields.S32(At + 4), Fields.S32(At + 8),
					Fields.S8(At + 0x13), Fields.U8(At + 0x14)};
			});
			Set.Events = ReadRecords<FSpriteEvent>(Tables[Events], [&](std::size_t At) {
				return FSpriteEvent{Fields.U32(At), Fields.U16(At + 4), Fields.Event(At + 8)};
			});
		}

		bool WithinTable(std::size_t First, std::size_t Count, std::size_t Size)
		{
			return First <= Size && Count <= Size - First;
		}

		std::optional<FError> CheckIndices(const FSpriteAnimationSet& Set)
		{
			for (const FSpritePart& Part : Set.Parts)
			{
				if (Part.TextureCoordinates >= Set.TextureFans.size() || Part.Colours >= Set.ColourFans.size() || Part.Positions >= Set.PositionFans.size())
				{
					return MakeError("a part names a fan the file lacks");
				}
			}
			for (const FSpriteBox& Box : Set.Boxes)
			{
				if (Box.Shape >= Set.BoxShapes.size())
				{
					return MakeError("a collision box names a shape the file lacks");
				}
			}
			for (const FSpriteFrame& Frame : Set.Frames)
			{
				if (!WithinTable(Frame.FirstPart, Frame.Parts, Set.Parts.size()) || (Frame.Boxes > 0 && !WithinTable(Frame.FirstBox, Frame.Boxes, Set.Boxes.size())))
				{
					return MakeError("a frame's parts or boxes run past their table");
				}
			}
			for (const FSpriteKey& Key : Set.Keys)
			{
				if (Key.Frame >= Set.Frames.size() || Key.Transform >= Set.Transforms.size())
				{
					return MakeError("a keyframe names a frame or transform the file lacks");
				}
				if (Key.Step == 0)
				{
					// A keyframe's time is counted in runs of its step: the game divides by it.
					return MakeError("a keyframe advances every 0 steps");
				}
			}
			for (const FSpriteSequence& Sequence : Set.Sequences)
			{
				if (!WithinTable(Sequence.FirstKey, Sequence.Keys, Set.Keys.size()))
				{
					return MakeError("a sequence's keyframes run past their table");
				}
			}
			for (const FSpriteAnimation& Animation : Set.Animations)
			{
				if (!WithinTable(Animation.FirstSequence, Animation.Tracks, Set.Sequences.size()) || (Animation.Tracks > 0 && Animation.MainTrack >= Animation.Tracks)
					|| (Animation.Events > 0 && !WithinTable(Animation.FirstEvent, Animation.Events, Set.Events.size())))
				{
					return MakeError("an animation's tracks or events run past their tables");
				}
			}
			return std::nullopt;
		}
	}

	TResult<FSpriteAnimationSet> ReadFmbs(std::span<const uint8> Bytes)
	{
		if (Bytes.size() < HeaderSize || !std::equal(Signature.begin(), Signature.end(), Bytes.begin()))
		{
			return MakeError("animation: not an FMBS file");
		}
		const FFields Fields(Bytes, (Bytes[0x17] & BigEndianFlag) != 0);
		if (Fields.U16(0x14) != Version)
		{
			return MakeError("animation: version " + std::to_string(Fields.U16(0x14)) + ", not the game's");
		}
		FTable Tables[TableCount];
		for (std::size_t Index = 0; Index < TableCount; ++Index)
		{
			const FTableLayout& Layout = Layouts[Index];
			const uint64 Offset = Fields.Offset(Layout.Slot);
			const std::size_t Count = Index == Parts ? Fields.U32(Layout.CountAt) : Fields.U16(Layout.CountAt);
			if (Count > 0 && (Offset < HeaderSize || Offset > Bytes.size() || Count > (Bytes.size() - Offset) / Layout.Record))
			{
				return MakeError("animation: a table runs past the file's end");
			}
			Tables[Index] = {static_cast<std::size_t>(Offset), Count, Layout.Record};
		}
		if (Tables[UnusedA].Count > 0 || Tables[UnusedB].Count > 0)
		{
			return MakeError("animation: records in tables no file of the game has");
		}
		FSpriteAnimationSet Set;
		Set.Name = Fields.Text(NameAt, NameSize);
		Set.MostTracks = Fields.U8(0x68);
		Set.MostBoxes = Fields.U8(0x69);
		ReadTables(Fields, Tables, Set);
		if (std::optional<FError> Error = CheckIndices(Set))
		{
			return MakeError("animation: " + Error->Message);
		}
		return Set;
	}
}
