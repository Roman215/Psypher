#include "Simulation/ArrangementEncounter.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	namespace
	{
		bool Crossed(float Trigger, const FEncounterCrossing& Crossing)
		{
			auto Between = [Trigger](float A, float B) { return std::min(A,B) <= Trigger && Trigger <= std::max(A,B); };
			const auto [A,B,Width,Loop] = Crossing;
			if (Between(A,B)) { return true; }
			if (!Loop) { return false; }
			if (A < 0 && B >= 0) { return Between(A+Width,B+Width); }
			return A < Width && B >= Width && Between(A-Width,B-Width);
		}

		void Send(const FEncounterNotify& Notify, EEncounterEvent Event)
		{
			if (Notify) { Notify(Event); }
		}
	}

	bool FEncounterScroll::Ready(const FEncounterCrossing& Crossing, const FEncounterScroll* PreviousScroll,
		bool DelayEnabled, const FArrangementWave* Target, const FRefinedParameters& Parameters)
	{
		const auto Flags = Definition.Flags;
		if (Flags & 1)
		{
			if (PreviousScroll && PreviousScroll->Enemies > Definition.TriggerEnemyNum) { return false; }
			if (DelayEnabled && !FirstChild && ++DelayTicks < static_cast<uint32>(Parameters.Int(6639))) { return false; }
		}
		if ((Flags & 2) && !Crossed(Definition.TriggerPos[0],Crossing)) { return false; }
		return !(Flags & 4) || (Target && Target->Step >= 2 && Target->Outstanding == 0);
	}

	FArrangementEncounter FArrangementEncounter::Prepare(const FItemTree& Tree, FArrangementPreparation Context,
		const FStageProgress& Progress, const FRefinedParameters& Parameters, EBelialScoreTime Belial,
		uint8 Difficulty, bool bInLesson)
	{
		FArrangementEncounter Encounter;
		Encounter.ScoreDifficulty = Difficulty;
		float Seconds = 0;
		// A label resolves to the first matching descendant, even when its kind cannot trigger a death.
		std::vector<std::pair<std::string_view,int32>> Labels;
		auto Add = [&](auto&& Self, const FItem& Item, int32 Group, int32 Previous, bool First) -> int32 {
			int32 ScrollIndex = -1, WaveIndex = -1;
			if (const auto* Scroll = std::get_if<FScrollFields>(&Item.Fields))
			{
				Group = ScrollIndex = static_cast<int32>(Encounter.Scrolls.size());
				auto& S = Encounter.Scrolls.emplace_back();
				S.Definition = *Scroll;
				S.Previous = Previous;
				S.FirstChild = First;
				S.FirstWave = Encounter.Waves.size();
			}
			if (const auto* C = std::get_if<FCharacterFields>(&Item.Fields); C && Group >= 0)
			{
				Context.Saved = C->SaveFlagIndex != 0xffff && Progress.Flags.test(C->SaveFlagIndex);
				Context.Remembered = Progress.CharacterCount(C->CharaIndex);
				WaveIndex = static_cast<int32>(Encounter.Waves.size());
				auto& W = Encounter.Waves.emplace_back(FArrangementWave::Prepare(*C,Context,Parameters));
				Encounter.WaveScroll.push_back(static_cast<std::size_t>(Group));
				auto& S = Encounter.Scrolls[Group];
				S.Remaining += W.RemainingAtEntry;
				if (W.CountsAsEnemy())
				{
					S.Enemies += W.RemainingAtEntry;
					const auto& R = W.Replacement;
					uint32 Ordinary = W.RemainingAtEntry;
					float Replaced = 0;
					if (R.ObjectType != -1)
					{
						if (R.Count <= Ordinary) { Ordinary -= R.Count; }
						Replaced = R.Count*RefinedActorScoreSeconds(R.ObjectType,R.Variant,Belial);
					}
					Seconds += Ordinary*RefinedActorScoreSeconds(C->ObjType,C->VariType,Belial)+Replaced;
				}
				if (W.Character.RoundClearBoss)
				{
					Encounter.BossType = C->Npc ? -1 : C->ObjType;
				}
			}
			if (&Item != &Tree.Root && !Item.Label.empty()) { Labels.emplace_back(Item.Label,WaveIndex); }
			int32 PreviousChild = -1;
			for (const auto& Child : Item.Children)
			{
				PreviousChild = Self(Self,Child,Group,PreviousChild,&Child == &Item.Children.front());
			}
			if (ScrollIndex >= 0)
			{
				auto& S = Encounter.Scrolls[ScrollIndex];
				S.EndWave = Encounter.Waves.size();
			}
			return ScrollIndex;
		};
		Add(Add,Tree.Root,-1,-1,true);
		for (auto& S : Encounter.Scrolls)
		{
			std::string_view Label = S.Definition.TriggerCharaDieLabel;
			if (Label.starts_with("e@")) { Label.remove_prefix(2); }
			if (Label.empty() || (Label.size() > 1 && Label[1] == '@')) { continue; }
			const auto It = std::find_if(Labels.begin(),Labels.end(),[Label](auto Entry) { return Entry.first == Label; });
			if (It != Labels.end()) { S.DeathTarget = It->second; }
		}
		const float Scale = Difficulty == 2 ? Parameters.Float(6640) : Difficulty == 3 ? Parameters.Float(6641) : 1.f;
		Encounter.ScoreTimeLimit = static_cast<uint32>(Simulation::TruncateToInt64((Parameters.Float(6633)+Seconds)*Scale*60.f));
		if (bInLesson) { Encounter.ScoreTimeLimit += 36000; }
		return Encounter;
	}

	void FArrangementEncounter::IssueOnEntry(const FEmit& Emit)
	{
		for (std::size_t I = 0; I < Waves.size(); ++I)
		{
			if (Waves[I].UsesQueuedEntry()) { Waves[I].IssueOnEntry([&](uint32 Ordinal) { Emit(I,Ordinal); }); }
		}
	}

	void FArrangementEncounter::Begin(const FEncounterFrame& Frame, const FMapStageFields* Map,
		bool RoundFlag1, bool bLessonKept, const FEncounterNotify& Notify)
	{
		SetStep(0);
		for (auto& S : Scrolls)
		{
			S.Enabled = S.Remaining != 0;
			S.Counted = S.Enabled && !(S.Definition.Flags & 4);
			Groups += S.Counted;
		}
		for (const auto& W : Waves)
		{
			if (W.Character.RoundClearBoss) { Bosses += W.RemainingAtEntry; }
			if (W.Character.MiddleBoss) { MiddleBosses += W.RemainingAtEntry; }
		}
		InitialBosses = Bosses;
		InitialMiddleBosses = MiddleBosses;
		const bool Battle = Map && Map->StageBattle != 3 && (Map->StageBattle == 2 || Map->PortalLock || InitialMiddleBosses)
			&& !(RoundFlag1 && Frame.Round >= 1 && Frame.Round <= 8);
		if (Battle)
		{
			if (Groups) { StartBattle(Frame,Notify); }
		}
		else if (Frame.RoundFlag0 && bLessonKept) { BlockActivation = true; }
		Score.Begin(ScoreDifficulty);
	}

	void FArrangementEncounter::StartBattle(const FEncounterFrame& Frame, const FEncounterNotify& Notify)
	{
		if (Step == 1) { return; }
		const bool WasBlocked = Frame.RoundFlag0 && BlockActivation;
		if (Frame.RoundFlag0)
		{
			DelayEnabled = true;
			BlockActivation = false;
			if (!HasRoundBoss(Frame.Round))
			{
				Send(Notify,EEncounterEvent::StartBattleDisplay);
			}
		}
		else { Send(Notify,EEncounterEvent::StartBattle); }
		SetStep(1);
		if (WasBlocked) { Send(Notify,EEncounterEvent::RefreshMusic); }
	}

	void FArrangementEncounter::Advance(const FEncounterFrame& Frame, FStageProgress& Progress,
		const FRefinedParameters& Parameters, const FEmit& Emit, const FEncounterNotify& Notify)
	{
		AdvanceManager(Frame,Notify);
		for (auto& S : Scrolls)
		{
			if (!S.Enabled) { continue; }
			if (S.Step == 0)
			{
				const auto* Previous = S.Previous >= 0 ? &Scrolls[S.Previous] : nullptr;
				const auto* Target = S.DeathTarget >= 0 ? &Waves[S.DeathTarget] : nullptr;
				if (BlockActivation || !S.Ready(Frame.Crossing,Previous,DelayEnabled,Target,Parameters)) { continue; }
				if (!S.Counted) { S.Counted = true; ++Groups; }
				if ((S.Definition.Flags & 16) && !Frame.RoundFlag0) { StartBattle(Frame,Notify); }
				S.Step = 1;
			}
			if (S.Step == 1 && !S.Enemies)
			{
				S.Step = 2;
				if (S.Counted) { --Groups; }
				const bool BossPending = Frame.Round == 10 ? !AgainstLastDragon() && InitialBosses != 0
					: InitialMiddleBosses != 0;
				if (!BossPending && Step == 1 && Groups == 0) { Finish(Frame,Progress,Notify); }
			}
			for (std::size_t I = S.FirstWave; I < S.EndWave; ++I)
			{
				auto Timing = Frame.Timing;
				Timing.DelayOrdinary = DelayEnabled;
				Timing.OtherActorsPresent = Enemies != 0;
				Waves[I].Advance(Timing,Parameters,[&](uint32 Ordinal) { Emit(I,Ordinal); });
			}
		}
		if (Frame.Performance) { Score.Sample(*Frame.Performance,Frame.Timing.StageTicks,ScoreTimeLimit,Parameters); }
	}

	void FArrangementEncounter::ActorIssued(std::size_t Index)
	{
		const auto& Wave = Waves[Index];
		if (Wave.CountsAsEnemy()) { ++Enemies; }
		if (Wave.Character.MiddleBoss) { MiddleBossIssued = true; }
	}

	void FArrangementEncounter::ActorDefeated(std::size_t Index, int32 ActorType, bool& AlreadyCounted,
		const FEncounterFrame& Frame, FStageProgress& Progress, const FRefinedParameters& Parameters, const FEncounterNotify& Notify)
	{
		if (AlreadyCounted) { return; }
		AlreadyCounted = true;
		auto& W = Waves[Index];
		auto& S = Scrolls[WaveScroll[Index]];
		--S.Remaining;
		const bool Ordinary = W.CountsAsEnemy();
		if (Ordinary) { --S.Enemies; }
		if (W.Character.RoundClearBoss)
		{
			if (Bosses && --Bosses == 0) { Finish(Frame,Progress,Notify); }
		}
		else if (W.Character.MiddleBoss && --MiddleBosses == 0 && !HasRoundBoss(Frame.Round))
		{
			Finish(Frame,Progress,Notify);
		}
		if (Ordinary && Enemies) { --Enemies; }
		if (!DelayEnabled)
		{
			const uint32 Credit = ActorType == W.Replacement.ObjectType ? static_cast<uint32>(std::ceil(Parameters.Float(6672))) :
				static_cast<uint32>(ActorType == (W.Character.Npc ? -1 : W.Character.ObjType));
			const auto Key = W.Character.CharaIndex;
			Progress.SetCharacterCount(Key,Progress.CharacterCount(Key)+Credit);
		}
		if (W.Outstanding) { --W.Outstanding; }
	}

	void FArrangementEncounter::Finish(const FEncounterFrame& Frame, FStageProgress& Progress, const FEncounterNotify& Notify)
	{
		for (auto& W : Waves)
		{
			if (!W.CountsAsEnemy()) { continue; }
			Progress.SetCharacterCount(W.Character.CharaIndex,std::max<uint32>(W.Character.CreateNum,W.Total));
			W.Step = 3;
			W.StepAge = 0;
		}
		const bool RoundBoss = HasRoundBoss(Frame.Round);
		if (!Frame.Crossing.Loop && !RoundBoss) { SetStep(0); return; }
		Send(Notify,EEncounterEvent::FinishOverlay);
		if (RoundBoss || (Frame.Round == 10 ? InitialBosses != 0 : InitialMiddleBosses != 0))
		{
			Send(Notify,EEncounterEvent::BossEffect);
		}
		Score.Tally(Frame.Scoring,Frame.Timing.StageTicks);
		Send(Notify,EEncounterEvent::TallyRewards);
		Send(Notify,EEncounterEvent::FinishScene);
		SetStep(2);
	}
}
