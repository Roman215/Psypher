#pragma once

#include "Games/GameId.h"

#include <array>

namespace Psypher
{
	enum class ERoundMaskShift { LowFiveBits, LowSixBits };
	constexpr ERoundMaskShift OriginalRoundMaskShift(EReleaseId Release)
	{
		return Release == EReleaseId::PlayStation3America ? ERoundMaskShift::LowSixBits : ERoundMaskShift::LowFiveBits;
	}

	constexpr uint32 StageClearBit(uint32 Index, ERoundMaskShift Shift)
	{
		const uint32 Bit = Index & (Shift == ERoundMaskShift::LowFiveBits ? 31u : 63u);
		return Bit < 32 ? 1u << Bit : 0;
	}

	struct FStageClearLocation
	{
		int32 BattleIndex = -1;
		uint16 MapOrdinal = 0;
	};

	/** Best grades in the save's player, round and battle order. Zero represents an unplayed stage. */
	struct FStageGrades
	{
		std::array<uint8,0x600> Bytes{};
		PSYPHERCORE_API int32 Best(int32 Player, int32 Round, int32 Index) const;
		PSYPHERCORE_API void Improve(int32 Player, int32 Round, int32 Index, int32 Grade);
		PSYPHERCORE_API void Forget(int32 Player, int32 Round, int32 Index);
	};
}
