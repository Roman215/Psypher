#include "Simulation/StageClearRecord.h"

#include <optional>

namespace Psypher
{
	namespace
	{
		std::optional<std::size_t> GradeSlot(int32 Player, int32 Round, int32 Index)
		{
			if (Player < 0 || Player > 4 || Round < 1 || Round > 10) { return {}; }
			const int32 Base = Round == 10 ? 0x500+Player*32 : Player*256+(Round-1)*32;
			const int64 Slot = static_cast<int64>(Base)+Index;
			if (Slot < 0 || Slot >= 0x600) { return {}; }
			return static_cast<std::size_t>(Slot);
		}
	}

	int32 FStageGrades::Best(int32 Player, int32 Round, int32 Index) const
	{
		const auto Slot = GradeSlot(Player,Round,Index);
		if (!Slot) { return -1; }
		const uint8 Code = Bytes[*Slot];
		return Code >= 1 && Code <= 5 ? 5-Code : -1;
	}

	void FStageGrades::Improve(int32 Player, int32 Round, int32 Index, int32 Grade)
	{
		const auto Slot = GradeSlot(Player,Round,Index);
		if (!Slot) { return; }
		const auto Previous = Best(Player,Round,Index);
		if (Previous < 0 || Previous > Grade)
		{
			Bytes[*Slot] = Grade >= 0 && Grade <= 4 ? static_cast<uint8>(5-Grade) : 0;
		}
	}

	void FStageGrades::Forget(int32 Player, int32 Round, int32 Index)
	{
		if (const auto Slot = GradeSlot(Player,Round,Index)) { Bytes[*Slot] = 0; }
	}
}
