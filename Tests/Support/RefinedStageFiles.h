#pragma once

#include "Games/GameFiles.h"
#include "Simulation/StageFloors.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"

#include <bit>
#include <set>

namespace Psypher::Tests
{
	inline std::set<std::string> EnglishRefinedFiles(const FFoundRelease& Found, std::string_view Suffix)
	{
		std::set<std::string> Paths;
		for (const auto& Source : Found.Archives)
		{
			if (Source.Role.Set != EArchiveSet::Refined || Source.Role.Language != ELanguage::English) { continue; }
			auto Archive = OpenArchive(Source);
			REQUIRE(Archive);
			for (const auto& Entry : Archive->Entries())
			{
				if (Entry.Path.ends_with(Suffix)) { Paths.insert(Entry.Path); }
			}
		}
		return Paths;
	}

	inline void RecordFloorList(FOutcome& Out, const FStageFloorCollision& Collision)
	{
		Out.U32(static_cast<uint32>(Collision.Segments().size()));
		for (const auto& S : Collision.Segments())
		{
			for (float V : {S.Start[0],S.Start[1],S.End[0],S.End[1],S.MinX,S.MaxX,S.MaxY})
			{
				Out.U32(std::bit_cast<uint32>(V));
			}
			Out.U32(S.Flags);
			Out.U32(S.Material);
			Out.U32(static_cast<uint32>(S.FloorView));
			Out.U32(S.LinkedFloor ? static_cast<uint32>(Collision.LinkedFloors()[*S.LinkedFloor].SourceIndex) : ~0u);
		}
	}
}
