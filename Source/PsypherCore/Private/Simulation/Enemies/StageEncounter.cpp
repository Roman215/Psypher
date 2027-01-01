#include "Simulation/Enemies/StageEncounter.h"

#include "Games/RefinedSpriteResource.h"
#include "Simulation/ActorPlacement.h"
#include "Simulation/Enemies/EnemyFactory.h"
#include "Simulation/Enemies/RefinedEnemy.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Items/RewardChest.h"
#include "Simulation/Npcs/RefinedNpc.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Props/Breakable.h"
#include "Simulation/Props/Butterfly.h"
#include "Simulation/Props/FairyMushroom.h"
#include "Simulation/Props/HiddenItem.h"
#include "Simulation/Props/Mandragora.h"
#include "Simulation/Props/RestaurantBell.h"
#include "Simulation/Props/StageTrap.h"
#include "Simulation/Props/WildRose.h"
#include "Simulation/StageFloors.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** The levels an arrangement's actor is made at. */
		constexpr int32 LowestLevel = 0, HighestLevel = 98;
		/** The mandragora, whose defeat counts as it is made. */
		constexpr int32 Mandragora = 18;
		/** A chest that comes in later than the stage's start raises these on the floor under it. */
		constexpr int32 ChestRise = 0x21F, ChestGlow = 0x1E0;

		/** A character of a type and variant as the factory makes it; none for a class the port lacks. */
		std::unique_ptr<FRefinedObject> MakeCharacter(int32 Type, int32 Variant, const FSpriteAnimationSet& Body,
			const FRefinedParameters& Parameters, Simulation::FMersenneTwister& Random)
		{
			switch (Type)
			{
			case FRewardChest::Type:
				return 0 <= Variant && Variant <= FRewardChest::Penitent
					? std::make_unique<FRewardChest>(Body, Parameters, Random, Variant) : nullptr;
			case FBreakable::Type:
				return 0 <= Variant && Variant < FBreakable::Variants
					? std::make_unique<FBreakable>(Body, Parameters, Random, Variant) : nullptr;
			case FButterfly::Type:
				return Variant == 0 ? std::make_unique<FButterfly>(Body, Parameters, Random) : nullptr;
			case FFairyMushroom::Type:
				return Variant == 0 ? std::make_unique<FFairyMushroom>(Body, Parameters, Random) : nullptr;
			case FMandragora::Type:
				return 0 <= Variant && Variant < FMandragora::Variants
					? std::make_unique<FMandragora>(Body, Parameters, Random, Variant) : nullptr;
			case FStageTrap::Type:
				return 0 <= Variant && Variant < FStageTrap::Variants
					? std::make_unique<FStageTrap>(Body, Parameters, Random, Variant) : nullptr;
			case FHiddenItem::Type:
				return Variant == 0 || Variant == FHiddenItem::Floating
					? std::make_unique<FHiddenItem>(Body, Parameters, Random, Variant) : nullptr;
			case FRestaurantBell::Type:
				return Variant == 0 ? std::make_unique<FRestaurantBell>(Body, Parameters, Random) : nullptr;
			case FWildRose::Type:
				return Variant == 0 ? std::make_unique<FWildRose>(Body, Parameters, Random) : nullptr;
			default:
				return MakeRefinedEnemy(Type, Variant, Body, Parameters, Random);
			}
		}
	}

	FStageEncounter::FStageEncounter(FRefinedObjects& InObjects, FArrangementEncounter InEncounter,
		FStageEncounterSetting InSetting, FCharacterBodies InBodies)
		: Objects(InObjects), Encounter(std::move(InEncounter)), Setting(std::move(InSetting)),
		  BodySets(std::move(InBodies))
	{
	}

	FEncounterFrame FStageEncounter::Frame() const
	{
		FEncounterFrame Frame;
		const FStageCameraLayout& Stage = Objects.Stage();
		const FStageCameraSequence& Camera = Objects.Camera().Sequence;
		Frame.Timing.StageTicks = Ticks;
		Frame.Timing.StageType = Setting.Map != nullptr ? Setting.Map->StageType : 0;
		Frame.Timing.CameraRight = Camera.ShootingRight(Ticks);
		Frame.Timing.ScrollSpeed = Camera.ScrollSpeed;
		const FRefinedObject* Player = Objects.Player();
		Frame.Crossing = {Origin[0], Player != nullptr ? Player->Body.Motion.Position[0] : Origin[0], Stage.StageWidth,
			Stage.Loop};
		Frame.Round = Setting.Round;
		Frame.RoundFlag0 = Setting.bRoundFlag0;
		Frame.Drops.BossDropAllowed = Setting.bBossDropAllowed;
		Frame.Drops.Expanded = Objects.Settings.bSecondGame;
		if (Player != nullptr)
		{
			Frame.Drops.Acquisitions = &static_cast<const FRefinedPlayer&>(*Player).Progress.Acquired;
		}
		Frame.Scoring = {Setting.Scores, Setting.Map, static_cast<uint32>(ScoreLevel())};
		if (Player != nullptr && Objects.Playing)
		{
			const FRefinedPlayer& StagePlayer = static_cast<const FRefinedPlayer&>(*Player);
			Frame.Performance = FEncounterPerformance{StagePlayer.HitPointShare(), StagePlayer.DamageShareTaken(),
				StagePlayer.RecentDamage()};
		}
		// In flight the results wait for the stage to run out beneath them too.
		Frame.ReadResults = [this](EEncounterWait Wait)
		{
			return Wait == EEncounterWait::ShootingResultsComplete ? Objects.RunOutDone() : !Objects.Screens.Results.Closed();
		};
		return Frame;
	}

	std::size_t FStageEncounter::ScoreLevel() const
	{
		return static_cast<std::size_t>(std::clamp<int32>(Objects.Settings.StageLevel, 0, FScoreTable::Levels - 1));
	}

	void FStageEncounter::OpenResults()
	{
		bScoreShown = false;
		Objects.Screens.Results.Show(Encounter.Score, ScoresAsked(), Objects.Parameters(),
			Setting.IsAreaMastered && Setting.IsAreaMastered());
	}

	std::span<const uint32> FStageEncounter::ScoresAsked() const
	{
		return Setting.Scores != nullptr && ScoreLevel() < Setting.Scores->Thresholds.size()
			? std::span<const uint32>(Setting.Scores->Thresholds[ScoreLevel()]) : std::span<const uint32>();
	}

	uint32 FStageEncounter::RunningScore() const
	{
		std::array<float, FScoreTable::Tallies> Parts{};
		return Encounter.Score.Reckon({Setting.Scores, Setting.Map, static_cast<uint32>(ScoreLevel())}, Parts);
	}

	FEncounterNotify FStageEncounter::Notify()
	{
		return [this](EEncounterEvent Event)
		{
			Raised.push_back(Event);
			bScoreShown = bScoreShown || Event == EEncounterEvent::StartBattleDisplay;
			if (Event == EEncounterEvent::StartBattle && Setting.Map != nullptr)
			{
				Objects.Screens.Banner.Show(*Setting.Map, Objects.BattleDelayed);
			}
			if (FStageMusic* Music = Objects.Music())
			{
				if (Event == EEncounterEvent::RefreshMusic)
				{
					Music->BeginBattle({true, Encounter.BossType});
				}
				if (Event == EEncounterEvent::RequestClearMusic)
				{
					Music->Win();
				}
			}
			switch (Event)
			{
			case EEncounterEvent::FinishOverlay:
				Objects.Gauges().Release();
				break;
			case EEncounterEvent::BossEffect:
				Objects.ShowBossFall();
				break;
			case EEncounterEvent::FinishScene:
				Objects.WinHere();
				if (Setting.Won)
				{
					Setting.Won(Encounter.HasRoundBoss(Setting.Round) ? std::nullopt : std::optional(static_cast<int32>(Encounter.Score.Grade)));
				}
				break;
			case EEncounterEvent::OpenResults:
				OpenResults();
				break;
			case EEncounterEvent::StartShootingResults:
				Objects.BeginRunOut();
				break;
			case EEncounterEvent::DeliverRewards:
				Objects.DeliverClearRewards(Encounter.Score, Encounter.HasRoundBoss(Setting.Round), Setting.bBossDropAllowed);
				break;
			case EEncounterEvent::AdvanceRound:
				Objects.LeaveRound();
				break;
			default:
				break;
			}
		};
	}

	void FStageEncounter::Enter()
	{
		const FRefinedObject* Player = Objects.Player();
		if (bEntered || Player == nullptr)
		{
			return;
		}
		bEntered = true;
		const FEncounterFrame Now = Frame();
		// The queued kinds of every wave issued first (their bodies made, waiting to be placed), then the player's place
		// kept, the queue placed in order, and the battle begun.
		Encounter.IssueOnEntry([this](std::size_t Wave, uint32 Ordinal) { Issue(Wave, Ordinal); });
		Origin = Player->Body.Motion.Position;
		for (const FQueued& Entry : Queue)
		{
			Place(*Entry.Body, Entry.Wave, Entry.Ordinal);
		}
		Queue.clear();
		Encounter.Begin(Now, Setting.Map, Setting.bRoundFlag1, Setting.bLessonKept, Notify());
		Objects.BattleDelayed = Encounter.DelayEnabled;
	}

	void FStageEncounter::StartBattle()
	{
		Encounter.StartBattle(Frame(), Notify());
		Objects.BattleDelayed = Encounter.DelayEnabled;
	}

	void FStageEncounter::Logic()
	{
		// The stage's tree counts its age before the arrangement's runs.
		++Ticks;
		if (!bEntered)
		{
			return;
		}
		Encounter.Advance(Frame(), Progress(), Objects.Parameters(),
			[this](std::size_t Wave, uint32 Ordinal) { Issue(Wave, Ordinal); }, Notify());
		Objects.BattleDelayed = Encounter.DelayEnabled;
		if (Objects.Playing)
		{
			if (const FRefinedObject* Player = Objects.Player())
			{
				Origin = Player->Body.Motion.Position;
			}
		}
	}

	FRefinedObject* FStageEncounter::Make(std::size_t Wave, uint32 Ordinal)
	{
		const FArrangementWave& Row = Encounter.Waves[Wave];
		const FCharacterFields& Character = Row.Character;
		// Its type and variant, the replacement's for the first ordinals it covers. A stage character or a class the port
		// lacks makes nothing; its ordinal is spent all the same.
		if (Character.StageChara || Objects.Player() == nullptr)
		{
			return nullptr;
		}
		int32 Type = Character.ObjType, Variant = Character.VariType;
		if (Row.Replacement.ObjectType != -1 && Ordinal < Row.Replacement.Count)
		{
			Type = Row.Replacement.ObjectType;
			Variant = Row.Replacement.Variant;
		}
		const FCharacterBodies& Sets = Character.Npc ? Setting.SpeakerBodies : BodySets;
		const FSpriteAnimationSet* Body = Sets ? Sets(Type, Variant) : nullptr;
		if (Body == nullptr)
		{
			return nullptr;
		}
		std::unique_ptr<FRefinedObject> Fresh = Character.Npc ? MakeSpeaker(Character, *Body)
			: MakeCharacter(Type, Variant, *Body, Objects.Parameters(), Objects.Random());
		if (!Fresh)
		{
			return nullptr;
		}
		FRefinedObject& Actor = *Fresh;
		if (Actor.IsMandragora())
		{
			static_cast<FMandragora&>(Actor).bStartsAsleep = Character.Param0 != 0;
		}
		FRefinedEnemy* Enemy = Actor.AsEnemy();
		if (Enemy != nullptr)
		{
			Enemy->SetArranged({Character.ParamStr, Character.Param0, Character.Param1});
			Objects.SetBodyAnimations(Type, *Body);
		}
		Objects.Add(Actor);
		Made.push_back(std::move(Fresh));

		// Linked to its wave; a middle boss, the round's boss.
		FLink& Link = Links.emplace_back();
		Link.Owner = this;
		Link.Wave = Wave;
		Actor.Arrangement = &Link;
		if (Character.MiddleBoss)
		{
			Actor.SetBossRank(EBossRank::Middle);
		}
		if (Character.RoundClearBoss)
		{
			Actor.bMiddleBossGauge = Character.MiddleBoss;
			Actor.SetBossRank(EBossRank::Round);
			Actor.Body.Drops.RoundClearBoss = true;
		}
		// Its growth the alternate outside the round's first flag (a looping row's placement takes that away before its
		// first frame); its level the round's, the map's and its row's offsets, held to 0-98.
		const int32 MapOffset = Setting.Map != nullptr ? Setting.Map->LevelOffset : 0;
		const int32 Level = std::clamp(static_cast<int32>(Setting.StageLevel) - 1 + MapOffset + Character.LevelOffset,
			LowestLevel, HighestLevel);
		Actor.bAlternateGrowth = !Setting.bRoundFlag0 && !Character.LoopParam;
		Actor.Prepare(Level, Objects.Settings.Difficulty);

		// Placed now, unless it comes in with the stage's queue (a kind the arrangement holds back while it starts).
		if (UsesQueuedActorEntry(Character))
		{
			Queue.push_back({&Actor, Wave, Ordinal});
		}
		else
		{
			Place(Actor, Wave, Ordinal);
		}
		// An ordinary character of the arrangement (not one of the stage's own roles) is marked so; an enemy that takes
		// part waits for the player as it comes in, outside the round's first flag unless its row asks.
		const FActorSpawnProperties* Properties = Character.Npc ? nullptr
			: RefinedActorSpawnProperties(Character.ObjType, Character.VariType);
		if (!Character.StageChara && (Properties == nullptr || !Properties->UsesStageEntry))
		{
			Actor.bArranged = true;
		}
		if (Enemy != nullptr && Enemy->TakesPart() && (Character.WaitPlayer || !Setting.bRoundFlag0))
		{
			Enemy->bWaitsForPlayer = true;
		}
		// A chest that comes in after a wait rises from the floor under it in a glow.
		if (!Character.Npc && Type == FRewardChest::Type && Character.AppearWaitTime != 0)
		{
			const std::array<float, 2> At = Actor.Body.Motion.Position;
			const FStageCameraLayout& Stage = Objects.Stage();
			const float Floor = Stage.Floors ? Stage.Floors->HeightAt(At[0], At[1], {}) : 100000.0f;
			for (const int32 Look : {ChestRise, ChestGlow})
			{
				if (FStageEffect* Effect = Actor.RaiseCommonEffect(Look))
				{
					Effect->Place = {At[0], Floor};
				}
			}
		}
		return &Actor;
	}

	std::unique_ptr<FRefinedObject> FStageEncounter::MakeSpeaker(const FCharacterFields& Character,
		const FSpriteAnimationSet& Body)
	{
		std::unique_ptr<FRefinedNpc> Speaker = MakeRefinedNpc(Character, Body, Objects.Parameters(), Objects.Random());
		if (Speaker && Setting.SpeakerScene)
		{
			Speaker->SetScene(Setting.SpeakerScene(Character));
		}
		return Speaker;
	}

	void FStageEncounter::Place(FRefinedObject& Body, std::size_t Wave, uint32 Ordinal)
	{
		const FRefinedObject* Player = Objects.Player();
		if (Player == nullptr)
		{
			return;
		}
		const FArrangementWave& Row = Encounter.Waves[Wave];
		const FStageCameraLayout& Stage = Objects.Stage();
		const FStagePlacementContext World{Stage, Objects.Random(), LaneCorners.Left, LaneCorners.Right,
			Objects.Camera().Pose().Y, Setting.Map != nullptr ? Setting.Map->StageType : 0, Setting.Portals};
		FActorEntrance Placed;
		const FStagePoint Start = PlaceStageActor(Placed, Body.EntranceTraits(), Body.ObjectType, Body.Variant,
			Row.Character, Ordinal, Row.Character.AbsPos, Player->Body.Motion.Position[0], World);
		Body.SetDepth(Placed.OffsetZ);
		if (FRefinedEnemy* Enemy = Body.AsEnemy())
		{
			FEnemyEntrance Entrance;
			Entrance.Mode = Placed.Mode;
			Entrance.Destination = Placed.Target;
			Enemy->PlaceForEntrance(Start, Placed.Facing, Entrance);
			return;
		}
		Body.PlaceAt(Start, Placed.Facing);
	}

	void FStageEncounter::Issue(std::size_t Wave, uint32 Ordinal)
	{
		FRefinedObject* Body = Make(Wave, Ordinal);
		if (Body == nullptr)
		{
			return;
		}
		// Its drops as its row gives them (a saved find gives none, and a chest whose treasure was found stands open),
		// then the issue counted; a mandragora's defeat counts at once.
		const FArrangementWave& Row = Encounter.Waves[Wave];
		const uint16 Flag = Row.Character.SaveFlagIndex;
		const bool bSaved = Flag != 0xffff && Progress().Flags.test(Flag);
		if (bSaved && !Row.Character.Npc && Row.Character.ObjType == FRewardChest::Type)
		{
			static_cast<FRewardChest&>(*Body).StandOpen();
		}
		Body->Body.Drops.Assign(Row.Character, bSaved, Frame().Drops);
		Encounter.ActorIssued(Wave);
		if (!Row.Character.Npc && Row.Character.ObjType == Mandragora)
		{
			Count(static_cast<FLink&>(*Body->Arrangement), *Body);
		}
	}

	void FStageEncounter::CollectEnded()
	{
		std::erase_if(Made, [](const std::unique_ptr<FRefinedObject>& Body) { return Body->Ended(); });
	}

	void FStageEncounter::Count(FLink& Link, FRefinedObject& Body)
	{
		Encounter.ActorDefeated(Link.Wave, Body.ObjectType, Link.bCounted, Frame(), Progress(), Objects.Parameters(),
			Notify());
	}

	void FStageEncounter::FLink::Defeated(FRefinedObject& Body)
	{
		Owner->Count(*this, Body);
	}

	void FStageEncounter::FLink::MarkTreasure()
	{
		const uint16 Flag = Owner->Encounter.Waves[Wave].Character.SaveFlagIndex;
		if (Flag != 0xffff)
		{
			Owner->Progress().Flags.set(Flag);
		}
	}
}
