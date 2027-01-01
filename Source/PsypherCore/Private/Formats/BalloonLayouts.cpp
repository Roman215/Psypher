#include "Formats/BalloonLayouts.h"

#include "Foundation/BigEndian.h"
#include "Foundation/LittleEndian.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		constexpr std::size_t NameSize = 12;
		constexpr std::size_t LayoutSize = 8;

		/** The file's numbers in its console's byte order and pointer width. */
		struct FConsoleReader
		{
			std::span<const uint8> Bytes;
			bool bBigEndian = false;

			std::size_t PointerWidth() const { return bBigEndian ? 4 : 8; }

			uint32 U32(std::size_t At) const
			{
				return bBigEndian ? BigEndian::ReadU32(Bytes, At) : LittleEndian::ReadU32(Bytes, At);
			}

			int16 S16(std::size_t At) const
			{
				return bBigEndian ? BigEndian::ReadS16(Bytes, At) : LittleEndian::ReadS16(Bytes, At);
			}

			uint64 Pointer(std::size_t At) const
			{
				return bBigEndian ? BigEndian::ReadU32(Bytes, At) : LittleEndian::ReadU64(Bytes, At);
			}
		};
	}

	TResult<FBalloonLayouts> ReadBalloonLayouts(std::span<const uint8> Bytes, EPlatform Platform)
	{
		const FConsoleReader Reader{Bytes, Platform == EPlatform::PlayStation3};
		if (Bytes.size() < 8)
		{
			return MakeError("balloon layouts: too short for their count");
		}
		const std::size_t Count = Reader.U32(0);
		if (Count > (Bytes.size() - 8) / Reader.PointerWidth())
		{
			return MakeError("balloon layouts: their table runs past the file's end");
		}
		const std::size_t RecordHeader = NameSize + 4 + Reader.PointerWidth();

		FBalloonLayouts Layouts;
		for (std::size_t Index = 0; Index < Count; ++Index)
		{
			const uint64 At = Reader.Pointer(8 + Index * Reader.PointerWidth());
			if (At > Bytes.size() || Bytes.size() - At < RecordHeader)
			{
				return MakeError("balloon layouts: a record runs past the file's end");
			}
			const std::size_t First = static_cast<std::size_t>(At) + RecordHeader;
			const std::size_t Messages = Reader.U32(static_cast<std::size_t>(At) + NameSize);
			if (Messages > (Bytes.size() - First) / LayoutSize)
			{
				return MakeError("balloon layouts: a record's messages run past the file's end");
			}
			const auto Name = Bytes.begin() + static_cast<std::ptrdiff_t>(At);
			std::vector<FBalloonLayout>& Sheet =
				Layouts.Sheets[std::string(Name, std::find(Name, Name + NameSize, uint8{0}))];
			Sheet.reserve(Messages);
			for (std::size_t Message = 0; Message < Messages; ++Message)
			{
				const std::size_t Entry = First + Message * LayoutSize;
				Sheet.push_back({Reader.S16(Entry), Reader.S16(Entry + 2), Reader.S16(Entry + 4), Reader.S16(Entry + 6)});
			}
		}
		return Layouts;
	}
}
