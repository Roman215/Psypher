#include "Simulation/ArrangementWave.h"
#include "Games/RefinedSpriteResource.h"
#include "Simulation/StageLayers.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		bool Ordinary(const FCharacterFields& Character)
		{
			if (Character.Npc || Character.StageChara) { return false; }
			const auto* Properties = RefinedActorSpawnProperties(Character.ObjType,Character.VariType);
			return !Properties || !Properties->UsesStageEntry;
		}

		// Source type, source variant and replacement variant. The type is retained.
		struct FVariantPair { int32 Type, Source, Replacement; };
		constexpr FVariantPair Variants[] = {{60,0,1},{65,0,1},{66,0,4},{66,2,5},{74,0,1},
			{76,0,1},{77,0,1},{78,0,1},{79,0,1},{85,0,2},{90,0,1}};
	}

	bool UsesQueuedActorEntry(const FCharacterFields& Character)
	{
		const int32 Type = Character.ObjType;
		return Character.AppearWaitTime == 0 && (!Ordinary(Character) || Character.RoundClearBoss ||
			Type == 42 || Type == 47 || Type == 51 || Type == 53 || Type == 67);
	}

	std::optional<int32> SecondGameVariant(int32 Type, int32 Variant)
	{
		const auto* Pair = std::find_if(std::begin(Variants), std::end(Variants), [&](const FVariantPair& One)
		{
			return One.Type == Type && One.Source == Variant;
		});
		return Pair != std::end(Variants) ? std::optional(Pair->Replacement) : std::nullopt;
	}

	bool FArrangementWave::UsesQueuedEntry() const { return UsesQueuedActorEntry(Character); }
	bool FArrangementWave::CountsAsEnemy() const { return Ordinary(Character); }

	FArrangementWave FArrangementWave::Prepare(const FCharacterFields& Definition, const FArrangementPreparation& Context,
		const FRefinedParameters& Parameters)
	{
		FArrangementWave Wave;
		Wave.Character = Definition;
		auto& Runtime = Wave.Character;
		const int32 Type = Runtime.Npc ? -1 : Runtime.ObjType;
		if (Runtime.MiddleBoss && Context.Round == 10) { Runtime.MiddleBoss = false; Runtime.RoundClearBoss = true; }
		uint32 Count = Context.Saved && Type != 7 ? 0 : Runtime.CreateNum;
		if (!Context.Expanded && ((Runtime.Npc && Runtime.ObjType == 34 && Context.Player == 0 && Context.Progress < 3) ||
			(Type == 16 && (!Context.Type16Enabled || Context.Progress < 3)))) { Count = 0; }

		if (Context.Expanded && Count && Context.Map && (Context.Map->StageBattle != 1 || Context.StageType == 1) &&
			Type != -1 && Ordinary(Runtime) && !Runtime.MiddleBoss && !Runtime.RoundClearBoss && Type != 67 && Type != 95 &&
			!(Type == 66 && (Runtime.VariType == 1 || Runtime.VariType == 3)))
		{
			const bool AlreadyReplaced = std::any_of(std::begin(Variants), std::end(Variants), [&](const auto& Pair) {
				return Pair.Type == Type && Pair.Replacement == Runtime.VariType;
			});
			Count += AlreadyReplaced ? 1u : static_cast<uint32>(Parameters.Int(6668));
		}
		Wave.Total = Count;
		if (Type != 7 && Context.Round >= 1 && Context.Round <= 10) { Count -= std::min<uint32>(Count,Context.Remembered); }
		if (Context.Expanded && Count)
		{
			if (Runtime.CreateNum == 1) { Runtime.AppearInterval = 0; }
			if (const std::optional<int32> Stronger = SecondGameVariant(Type, Runtime.VariType))
			{
				const float Divisor = std::max(1.f,Parameters.Float(6672));
				const float Limit = static_cast<float>(std::min(8u,static_cast<uint32>(Parameters.Int(6673))));
				const auto Replaced = static_cast<uint32>(std::min(static_cast<float>(Count)/Divisor,Limit));
				Wave.Replacement = {Type,*Stronger,Replaced};
				const float Keep = static_cast<float>(Count) - Divisor*static_cast<float>(Replaced);
				Count = static_cast<uint32>(std::max(0.f,Keep+static_cast<float>(Replaced)));
			}
		}
		Wave.RemainingAtEntry = Count;
		if (Context.StageType != 1 && (Type == 42 || Type == 47 || Type == 53)) { Runtime.AppearWaitTime = 0; }
		if (!Runtime.UseInterval && Context.RoundFlag0) { Runtime.AppearInterval = static_cast<uint16>(Parameters.Int(6638)); }
		if (Type == 7 && Context.Round == 10 && Runtime.SaveFlagIndex != 0xffff) { Runtime.SaveFlagIndex = FStageProgress::OwnFlag; }
		return Wave;
	}

	void FArrangementWave::IssueBatch(const FEmit& Emit)
	{
		const uint32 Count = RemainingAtEntry;
		for (uint32 Ordinal = 0; Ordinal < Count; ++Ordinal)
		{
			++Issued;
			++Outstanding;
			Emit(Ordinal);
		}
	}

	void FArrangementWave::IssueOnEntry(const FEmit& Emit)
	{
		IssueBatch(Emit);
		IssuedOnEntry = true;
	}

	void FArrangementWave::Advance(const FArrangementTick& Tick, const FRefinedParameters& Parameters, const FEmit& Emit)
	{
		uint32 Previous;
		do {
			Previous = Step;
			StepLogic(Tick,Parameters,Emit);
		} while (Previous != Step);
		++StepAge;
	}

	void FArrangementWave::StepLogic(const FArrangementTick& Tick, const FRefinedParameters& Parameters, const FEmit& Emit)
	{
		switch (Step)
		{
		case 0:
			if (Tick.StageType == 1 && !(Character.AppearCamR < Tick.CameraRight)) { return; }
			break;
		case 1:
		{
			const bool Normal = Ordinary(Character);
			if (Normal && Tick.DelayOrdinary && Tick.StageTicks < static_cast<uint32>(Parameters.Int(6637))) { return; }
			if (StepAge < Character.AppearWaitTime && (!Normal || Tick.OtherActorsPresent || StepAge < 121)) { return; }
			break;
		}
		case 2:
			if (Issued && Tick.StageType == 1) { Character.AbsPos[0] += Tick.ScrollSpeed; }
			if (IntervalLeft) { --IntervalLeft; return; }
			if (!IssuedOnEntry)
			{
				if (!Character.AppearInterval)
				{
					IssueBatch(Emit);
				}
				else if (Issued != RemainingAtEntry)
				{
					const auto Interval = Character.AppearInterval;
					const auto Ordinal = Issued++;
					++Outstanding;
					Emit(Ordinal);
					IntervalLeft = Interval;
					return;
				}
			}
			break;
		default: return;
		}
		++Step;
		StepAge = 0;
	}
}
