#include "Simulation/Enemies/Cauldron.h"
#include "Simulation/Enemies/Galon.h"
#include "Simulation/Enemies/SixEyedBeast.h"
#include "Simulation/Items/RewardChest.h"
#include "Simulation/Objects/Attic.h"
#include "Simulation/Story/GameSave.h"
#include "Support/TitleWalk.h"

#include <set>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	using enum ELogicalInput;
	constexpr int32 Nebulapolis = 4, Endelphia = 7;

	/** A game whose stories have been read through, told whole or not. */
	std::unique_ptr<FGameSave> StoriesRead(bool bWhole)
	{
		auto Game = std::make_unique<FGameSave>();
		Game->Flags.set(GameFlag::BookPickedUp);
		Game->Progress.TutorialsDone.set();
		FGameSave::FBook& Book = Game->Books[PlayerCharacter::Gwendolyn];
		Book.bPlayed = true;
		Book.Story = {FStory::LastChapter, FStory::LastChapter, FStory::EAct::Over};
		Book.Player.Level = 50;
		Book.Player.HitPoints = 900;
		Game->Flags.set(GameFlag::FirstPart + AtticBooks::LastBattles, bWhole);
		return Game;
	}

	/** The map's areas gone over by a press. */
	int32 Press(FRoundWalk& Walk, ELogicalInput Input)
	{
		Walk.Run(1, {Input});
		Walk.Run(1);
		return Walk.Scene->WorldMap()->Choice() + 1;
	}

	/** The Cauldron breaks down open once its eye is out; its body at its last hit point, no gauge standing in for it, it
	 * then closes for its last stand, and falls with its eye. */
	void FellCauldron(FRoundWalk& Walk, FRefinedObject& Body)
	{
		FBossGauges& Gauges = Walk.Player().Objects->Gauges();
		while (FBossGauge* Standing = Gauges.StandingFor(Body))
		{
			Gauges.Damage(*Standing, 1 << 20);
		}
		Walk.Player().Objects->ForEach([&](FRefinedObject& Other)
		{
			if (Other.ObjectType == FCauldron::Type && Other.Variant == FCauldron::EyeVariant)
			{
				constexpr uint16 Closing = 102;
				constexpr int32 FinalBlow = 0xA5;
				if (Other.HitPoints == 0)
				{
					Body.HitPoints = 1;
				}
				else if (Body.Action() != Closing)
				{
					FHitRecord Hit;
					Hit.Attack = FinalBlow;
					Hit.Damage = Other.HitPoints;
					Other.TakeHit(Hit);
				}
			}
		});
	}

	/** The Six-Eyed Beast and King Galon fall once their heads have. */
	void FellHeads(FRoundWalk& Walk, int32 Type)
	{
		Walk.Player().Objects->ForEach([Type](FRefinedObject& Part)
		{
			if (Part.ObjectType == Type && 0 < Part.HitPoints)
			{
				Part.MarkToBeFelled();
			}
		});
	}

	/** Every foe of the stage's battle falls, once it is there to be fought. */
	bool FellAll(FRoundWalk& Walk)
	{
		const int32 Battle = Walk.Exits().MapStage().Battle;
		return Walk.Until([&]
		{
			Walk.Player().HitPoints = std::max(Walk.Player().HitPoints, 500);
			for (const std::unique_ptr<FRefinedObject>& Made : Walk.Scene->Objects()->Arrangement()->Issued())
			{
				if (Made->BossRank() == EBossRank::Round && 0 < Made->HitPoints && Made->Appeared())
				{
					if (Made->ObjectType == FSixEyedBeast::Type || Made->ObjectType == FGalon::Type)
					{
						FellHeads(Walk, Made->ObjectType);
						continue;
					}
					if (Made->ObjectType == FCauldron::Type)
					{
						FellCauldron(Walk, *Made);
						continue;
					}
					Made->MarkToBeFelled();
				}
			}
			return Walk.Scene->Memory().HasWon(Battle);
		}, 5000);
	}

	/** The way on: the one door of the stage that leads to another that is not behind her. */
	const FStageExit* WayOn(const FRoundWalk& Walk, const std::set<std::size_t>& Seen)
	{
		for (const FStageExit& Exit : Walk.Exits().All())
		{
			const FMapPortalFields* Map = Walk.Exits().Door(Exit);
			if (Map == nullptr || Map->AppearOnly || Map->LinkMsLabel.empty())
			{
				continue;
			}
			if (const std::optional<std::size_t> To = Walk.Round().StageOf(Map->LinkMsLabel); To && !Seen.contains(*To))
			{
				return &Exit;
			}
		}
		return nullptr;
	}
}

TEST_CASE("The Churning Rift opens on the world's map once the game has been told whole", "[Games][GameData][BossRush]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const bool bWhole = GENERATE(false, true);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, 1);
	Walk.Scene->Play(StoriesRead(bWhole), nullptr);
	const auto Failed = Walk.Scene->OpenBook(*Walk.Files, Walk.Platform, PlayerCharacter::Gwendolyn);
	INFO((Failed ? Failed->Message : std::string()));
	REQUIRE_FALSE(Failed);
	REQUIRE(Walk.Until([&] { return !Walk.Scene->IsAway(); }, 900));
	TellEveryTip(Walk.Player());
	REQUIRE(Walk.CloseMessages(60));
	// What lies at home for her she finds and holds up first, and its menu is put away.
	for (int32 Waits = 0; Waits < 150 && Walk.Player().HoldsUpReward(); ++Waits)
	{
		Walk.Run(20);
		Walk.Run(1, {Walk.Screens().Message.Waits() ? MenuConfirm : MenuCancel});
	}
	REQUIRE_FALSE(Walk.Player().HoldsUpReward());
	REQUIRE(Walk.CloseMessages(60));
	Walk.LeaveForWorld();
	REQUIRE(Walk.CloseMessages(20));
	Walk.Run(5);
	CHECK(Walk.Scene->WorldMap()->Choice() + 1 == Endelphia);
	CHECK(Press(Walk, MenuRight) == Nebulapolis);
	const int32 Below = Press(Walk, MenuDown);
	CHECK((Below == FStory::Rift) == bWhole);
	if (!bWhole)
	{
		return;
	}
	Walk.Run(1, {MenuConfirm});
	REQUIRE(Walk.Until([&] { return !Walk.Scene->IsAway(); }, 900));
	CHECK(Walk.Scene->PlayedRound().Number == FStory::Rift);
	CHECK(Walk.Label() == "MAPSTAGE16");
	CHECK(Walk.Objects().Settings.RoundLevel == 50);
	CHECK(Walk.Objects().Settings.DropTier == 7);
	CHECK(Walk.Scene->StoryNow().Standing().PlaceShown == 100);
}

TEST_CASE("The Churning Rift is gone through from boss to boss to what it gives, and out to the world",
	"[Games][GameData][BossRush]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("BossRush");
	FGameSaves Saves(Folder.Path);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, FStory::Rift, {}, {}, FStory::LastChapter);
	Walk.Scene->Play(std::make_unique<FGameSave>(), &Saves);
	std::set<std::size_t> Seen;
	int32 Fought = 0;
	const auto BossType = [&] { return Walk.Scene->Objects()->Arrangement()->State().BossType; };
	std::vector<int32> Bosses;
	while (Walk.Label() != "MAPSTAGE18")
	{
		INFO(Walk.Label() << ", the " << Seen.size() + 1 << "th");
		Seen.insert(Walk.Scene->MapStage());
		REQUIRE(Walk.Scene->Objects()->Arrangement() != nullptr);
		if (0 <= Walk.Exits().MapStage().Battle)
		{
			++Fought;
			Bosses.push_back(BossType());
			const int32 Experience = Walk.Player().Experience;
			REQUIRE(FellAll(Walk));
			REQUIRE(Walk.CloseResults());
			CHECK(Walk.Player().Experience == Experience);
			CHECK_FALSE(Walk.Scene->Objects()->Arrangement()->State().HoldsDoors());
		}
		const FStageExit* On = WayOn(Walk, Seen);
		REQUIRE(On != nullptr);
		REQUIRE(Walk.GoOut(*On));
		REQUIRE(Walk.Until([&] { return !Walk.Scene->IsAway(); }, 900));
	}
	CHECK(Fought == 29);
	// Where two of them are fought at once, the one placed last.
	CHECK(Bosses == std::vector<int32>{59, 30, 42, 32, 50, 35, 52, 34, 54, 26, 56, 33, 57, 29, 47, 58, 41, 28, 51, 25, 49, 24, 46,
		30, 53, 38, 39, 27, 36});

	// The last of them done, it leads to a stage of its own, whose chest gives what the Rift is gone through for.
	CHECK(BossType() == 40);
	REQUIRE(Walk.Until([&] { return Walk.Label() == "MAPSTAGE_LAST"; }, 60) == false);
	CHECK_FALSE(Saves.Trophies().When(Trophy::Rift));
	REQUIRE(FellAll(Walk));
	REQUIRE(Walk.Until([&] { return Walk.Label() == "MAPSTAGE_LAST"; }, 3000));
	CHECK(Saves.Trophies().When(Trophy::Rift));
	REQUIRE(Walk.Until([&] { return !Walk.Scene->IsAway(); }, 900));
	const FRewardChest* Chest = nullptr;
	Walk.Player().Objects->ForEach([&](FRefinedObject& Object)
	{
		Chest = Object.ObjectType == FRewardChest::Type ? &static_cast<const FRewardChest&>(Object) : Chest;
	});
	REQUIRE(Chest != nullptr);
	const FStageExit& Out = Walk.Exit("PORTAL01");
	CHECK(Walk.Exits().Door(Out)->PortalDst == PortalLeads::World);
	REQUIRE(Walk.GoOut(Out));
	REQUIRE(Walk.Until([&] { return Walk.Scene->WorldMap() != nullptr; }, 900));
}
