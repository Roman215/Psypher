#include "Text/TextDecoding.h"

namespace Psypher::TextDecoding
{
	namespace
	{
		bool IsShiftJisLead(uint8 Byte)
		{
			return (Byte >= 0x81 && Byte <= 0x9F) || (Byte >= 0xE0 && Byte <= 0xFC);
		}

		uint16 DecodeUtf8(const std::string& Text, int32& Position, uint8 Lead)
		{
			uint32 Character = 0;
			int32 Continuations = 0;
			if ((Lead & 0x80) == 0)
			{
				Character = Lead & 0x7F;
			}
			else if ((Lead & 0xE0) == 0xC0)
			{
				Character = Lead & 0x1F;
				Continuations = 1;
			}
			else if ((Lead & 0xF0) == 0xE0)
			{
				Character = Lead & 0x0F;
				Continuations = 2;
			}
			else if ((Lead & 0xF8) == 0xF0)
			{
				Character = Lead & 0x07;
				Continuations = 3;
			}
			else if ((Lead & 0xFC) == 0xF8)
			{
				Character = Lead & 0x03;
				Continuations = 4;
			}
			else if ((Lead & 0xFE) == 0xFC)
			{
				Character = Lead & 0x01;
				Continuations = 5;
			}
			for (int32 Index = 0; Index < Continuations; ++Index)
			{
				++Position;
				const uint8 Byte = ByteAt(Text, Position);
				if ((Byte & 0xC0) != 0x80)
				{
					break;
				}
				Character = Character << 6 | (Byte & 0x3F);
			}
			if (Character - 0x10000 < 0x100000)
			{
				Character = ((Character >> 10 & 0x7FF) - 0x40) | 0xD800;
			}
			return static_cast<uint16>(Character);
		}

		uint16 DecodeShiftJis(const std::string& Text, int32& Position, uint8 Lead, const FShiftJisTable* ShiftJis)
		{
			if (!IsShiftJisLead(Lead))
			{
				return Lead;
			}
			const std::vector<uint16>& Trails = ShiftJis->TrailsOf[Lead];
			if (Trails.empty())
			{
				return 0;
			}
			const uint16 Character = Trails[ByteAt(Text, Position + 1)];
			if (Character != 0)
			{
				++Position;
			}
			return Character;
		}
	}

	uint16 DecodeCharacter(const std::string& Text, int32& Position, ETextDecoding Decoding, const FShiftJisTable* ShiftJis)
	{
		const uint8 Lead = ByteAt(Text, Position);
		if (Lead == 0)
		{
			return 0;
		}
		return Decoding == ETextDecoding::Utf8 ? DecodeUtf8(Text, Position, Lead) : DecodeShiftJis(Text, Position, Lead, ShiftJis);
	}
}
