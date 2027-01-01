#include "Simulation/ArrangementDrops.h"

#include "Formats/RefinedParameters.h"
#include "Simulation/Data/ActorDropTables.h"
#include "Simulation/Random/MersenneTwister.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	namespace
	{
		void RollTable(FActorDrops& Drops, Simulation::FMersenneTwister& Random, float Rate, EGuaranteedDrops Guaranteed,
			EDropBonuses Bonuses, ERewardRate Times)
		{
			using namespace ActorDropData;
			if (static_cast<uint32>(Drops.Table) >= std::size(Offsets)-1) { return; }
			const auto First = Offsets[Drops.Table];
			const auto Table = std::span(Rows).subspan(First, Offsets[Drops.Table+1]-First);
			int32 LastGroup = 0;
			for (const auto& Row : Table) { LastGroup = std::max(LastGroup,Row.Group); }
			for (int32 Group = 0; Group <= LastGroup; ++Group)
			{
				float Draw = (static_cast<float>(Random.Next() & 0x7fffu)/32767.f)*100.f;
				// The fix: the draw's top counts as just under 100, so a group whose chances reach 100% pays.
				if (Guaranteed == EGuaranteedDrops::AlwaysPay && Draw >= 100.f) { Draw = std::nextafter(100.f, 0.f); }
				float Total = 0;
				for (const auto& Row : Table) { if (Row.Group == Group) { Total += Row.Chance; } }
				const float Scale = Rate != 0 && Total > 0 ? std::min(Total*Rate,100.f)/Total : 1.f;
				const float Passed = Bonuses == EDropBonuses::EveryRow ? Scale : 1.f;
				if (Times != ERewardRate::Original)
				{
					float Before = 0, Reach = 0;
					for (const auto& Row : Table)
					{
						if (Row.Group != Group) { continue; }
						Reach = std::max(Reach,Before+Scale*Row.Chance);
						Before += Passed*Row.Chance;
					}
					Draw = RatedDraw(Draw,Reach,Times);
				}
				for (const auto& Row : Table)
				{
					if (Row.Group != Group) { continue; }
					if (Draw < Scale*Row.Chance)
					{
						if (Row.Item && Row.Count > 0) { Drops.Items.push_back({Row.Item,Row.Grade,Row.Count}); }
						break;
					}
					// In the original only the comparison scales with the player's drop rate.
					Draw -= Passed*Row.Chance;
				}
			}
		}
	}

	int32 InitialActorDropTable(int32 Type, int32 Variant, uint16 StageTier)
	{
		for (const auto& Actor : ActorDropData::Actors)
		{
			if (Actor.Type == Type && Actor.Variant == Variant) { return Actor.Tier[std::min<uint16>(StageTier,7)]; }
		}
		return -1;
	}

	void FActorDrops::PrepareRelease(Simulation::FMersenneTwister& Random, float EffectRate, float PassiveRate,
		bool Expanded, const FRefinedParameters& Parameters, std::span<const std::pair<uint32,uint32>> Upgrades,
		const FEncounterAcquisitions& Acquired, EGuaranteedDrops Guaranteed, EDropBonuses Bonuses, ERewardRate Rate)
	{
		if (!SkipTableRoll) { RollTable(*this,Random,(1.f+(EffectRate-1.f))+(PassiveRate-1.f),Guaranteed,Bonuses,Rate); }
		if (!Expanded || SkipUpgrade) { return; }
		for (auto& Row : Items)
		{
			Row.Item = UpgradedEncounterItem(Row.Item,Upgrades);
			if (UsesAuthoredDropGrade(Row.Item)) { Row.Grade += Parameters.Int(6676); }
		}
		if (Table == 117)
		{
			for (auto& Row : Items)
			{
				if (Acquired.Contains(Row.Item)) { Row.Item = 400; Row.Grade = 9; break; }
			}
		}
	}
}
