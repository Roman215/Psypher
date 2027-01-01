#include "Simulation/StageLayers.h"

namespace Psypher
{
	namespace
	{
		std::optional<std::size_t> VisitBit(int32 Player, int32 Round, std::size_t Sibling)
		{
			if (Player < 0 || Player >= 5 || (Round != 10 && (Round < 1 || Round > 8))) { return {}; }
			const std::size_t Base = Round == 10 ? 0x136 + Player*40 : 0x600 + Player*512 + (Round-1)*64;
			if (Sibling >= 512 + 65536 - Base) { return {}; }
			return Base + Sibling;
		}
	}

	bool FStageProgress::HasVisited(int32 Player, int32 Round, std::size_t Sibling) const
	{
		const auto Bit = VisitBit(Player,Round,Sibling);
		return !Bit || (*Bit < PrefixFlags.size() ? PrefixFlags.test(*Bit) : Flags.test(*Bit-PrefixFlags.size()));
	}

	void FStageProgress::VisitStage(int32 Player, int32 Round, std::size_t Sibling)
	{
		const auto Bit = VisitBit(Player,Round,Sibling);
		if (!Bit) { return; }
		if (*Bit < PrefixFlags.size()) { PrefixFlags.set(*Bit); }
		else { Flags.set(*Bit-PrefixFlags.size()); }
	}
}
