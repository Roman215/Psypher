#include "Formats/ClassicStageScript.h"

#include "Foundation/LittleEndian.h"

#include <algorithm>
#include <array>
#include <bit>
#include <map>
#include <optional>
#include <string_view>

namespace Psypher
{
	namespace
	{
		/** A command and its arguments' kinds: i a whole number, f a number, s a name. */
		struct FForm
		{
			uint16 Code;
			std::string_view Arguments;
		};

		constexpr std::array Forms = std::to_array<FForm>({{0x8000, ""}, {0x8001, ""}, {0x8002, "i"}, {0x8003, "i"},
			{0x8004, ""}, {0x8005, ""}, {0x8006, "ii"}, {0x8007, "i"}, {0x8008, "si"}, {0x800A, "s"}, {0x800B, "siisiii"},
			{0x800C, "s"}, {0x800D, ""}, {0x800E, ""}, {0x800F, "issiiiii"}, {0x8010, "s"}, {0x8011, "f"}, {0x8012, "f"},
			{0x8013, ""}, {0x8014, "s"}, {0x8015, ""}, {0x8016, "i"}, {0x8017, "i"}, {0x8018, "i"}, {0x8019, "i"}, {0x801A, ""}, {0x801B, ""},
			{0x8020, "s"}, {0x8021, "i"}, {0x8022, "ffs"}, {0x8023, ""}, {0x8024, ""}, {0x802B, "iis"}, {0x802C, "s"}, {0x802D, "ii"},
			{0x802E, "i"}, {0x802F, "i"}, {0x8030, "i"}, {0x8031, "i"}, {0x8032, "i"}, {0x8033, "sfff"}, {0x8034, "sfff"}, {0x8035, "i"},
			{0x8037, ""}, {0x803B, ""}, {0x803C, ""}, {0x803D, "i"}, {0x803E, ""}, {0x803F, "i"}, {0x8040, ""}, {0x8041, "si"},
			{0x8043, ""}, {0x8044, "i"}, {0x8045, "iiiii"}, {0x8046, "s"}, {0x8047, "i"}, {0x8048, "i"}, {0x8049, "i"}, {0x804A, "ss"},
			{0x804D, "s"}, {0x804E, ""}, {0x804F, ""}, {0x8050, ""}, {0x8051, ""}, {0x8052, ""}, {0x8053, ""}, {0x8054, ""}, {0x8055, ""},
			{0x8056, ""}, {0x8057, "siii"}, {0x8058, ""}, {0x805A, "siisiiissif"}, {0x805B, "i"}, {0x805C, ""}, {0x805D, "sii"},
			{0x805E, "sii"}, {0x805F, ""}, {0x8060, "s"}, {0x8061, "ii"}, {0x8062, ""}, {0x8063, ""}, {0x8064, ""}, {0x8065, "sii"},
			{0x8066, ""}, {0x8067, "si"}, {0x8069, "i"}, {0x806A, "ii"}, {0x806B, ""}, {0x806F, "i"}, {0x8070, "ii"}, {0x8071, "i"},
			{0x8072, ""}, {0x8073, "s"}, {0x8074, "i"}, {0x8075, "s"}, {0x8076, "ii"}, {0x8077, ""}, {0x8078, ""}, {0x8079, "ii"},
			{0x807A, ""}, {0x807C, ""}, {0x807D, ""}, {0x807E, ""}, {0x807F, "ii"}, {0x8083, ""}, {0x8084, ""}, {0x8085, ""}, {0x8086, ""},
			{0x8087, ""}, {0x8088, ""}, {0x808B, ""}, {0x808C, "i"}, {0x808D, "i"}, {0x808E, "i"}, {0x808F, ""}, {0x8090, "i"},
			{0x8092, "i"}, {0x8093, "i"}, {0x8094, "i"}, {0x8095, ""}, {0x8096, ""}, {0x8097, ""}, {0x8099, "ii"}, {0x809A, ""},
			{0x809B, "i"}, {0x809C, ""}, {0x809D, ""}});

		/** An argument at At, which is put past it; none when it runs past the file. */
		std::optional<FStageArgument> ReadArgument(std::span<const uint8> Bytes, std::size_t& At, char Kind)
		{
			if (Kind == 's')
			{
				const auto First = Bytes.begin() + static_cast<std::ptrdiff_t>(At), Last = std::find(First, Bytes.end(), uint8{0});
				const std::size_t Length = static_cast<std::size_t>(Last - First), Filled = (Length + 4) & ~std::size_t{3};
				if (Bytes.size() - At < Filled) { return std::nullopt; }
				At += Filled;
				return std::string(First, Last);
			}
			if (Bytes.size() - At < 4) { return std::nullopt; }
			const uint32 Word = LittleEndian::ReadU32(Bytes, At);
			At += 4;
			return Kind == 'f' ? FStageArgument(std::bit_cast<float>(Word)) : FStageArgument(static_cast<int32>(Word));
		}
	}

	TResult<FClassicStageScript> ReadClassicStageScript(std::span<const uint8> Bytes)
	{
		FClassicStageScript Script;
		std::map<std::size_t, int32> Places;
		std::size_t At = 0;
		while (4 <= Bytes.size() - At && LittleEndian::ReadU32(Bytes, At) != StageCommands::End)
		{
			const uint32 Word = LittleEndian::ReadU32(Bytes, At);
			const auto Form = std::ranges::find(Forms, Word, &FForm::Code);
			if (Form == Forms.end())
			{
				return MakeError("stage script: a command that is not known");
			}
			Places.emplace(At, static_cast<int32>(Script.Commands.size()));
			At += 4;
			FStageCommand Command{Form->Code, {}};
			for (const char Kind : Form->Arguments)
			{
				std::optional<FStageArgument> Argument = ReadArgument(Bytes, At, Kind);
				if (!Argument)
				{
					return MakeError("stage script: a command runs past the script's end");
				}
				Command.Arguments.push_back(std::move(*Argument));
			}
			Script.Commands.push_back(std::move(Command));
		}
		Places.emplace(At, static_cast<int32>(Script.Commands.size()));
		for (FStageCommand& Command : Script.Commands)
		{
			if (Command.Code != StageCommands::Jump && Command.Code != StageCommands::JumpUnless) { continue; }
			const auto Place = Places.find(static_cast<std::size_t>(static_cast<uint32>(Command.Whole(0))));
			if (Place == Places.end())
			{
				return MakeError("stage script: a jump goes to no command");
			}
			Command.Arguments[0] = Place->second;
		}
		return Script;
	}
}
