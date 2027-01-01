#include "Formats/RefinedTables.h"
#include "Games/GameSaves.h"
#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Interface/DifficultyScreen.h"
#include "Simulation/Interface/Lessons.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Items/RewardChest.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Story/GameSave.h"
#include "Support/TitleWalk.h"

#include <algorithm>
#include <cmath>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	using enum ELogicalInput;
	constexpr int32 Valentine = 1, Elrit = 2;

	/** A round played by itself, then a game begun in its stead, its scenes and cards played out. */
	FRoundWalk WithGame(const FFoundRelease& Found, std::unique_ptr<FGameSave> Game, FGameSaves* Saves = nullptr)
	{
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Valentine);
		Walk.Scene->Play(std::move(Game), Saves);
		Walk.bWatchesScenes = true;
		return Walk;
	}

	void Open(FRoundWalk& Walk, int32 Book)
	{
		const auto Failed = Walk.Scene->OpenBook(*Walk.Files, Walk.Platform, Book);
		INFO("book " << Book << ": " << (Failed ? Failed->Message : std::string()));
		REQUIRE_FALSE(Failed);
	}

	/** The event that plays passed over, until something has come. */
	bool PastScenes(FRoundWalk& Walk, const std::function<bool()>& Come)
	{
		for (int32 Scenes = 0; Scenes < 60 && !Come(); ++Scenes)
		{
			if (Walk.Scene->StoryScenes() != nullptr)
			{
				Walk.Scene->PassOverScenes();
			}
			Walk.Run(1);
		}
		return Come();
	}

	bool Plays(const FRoundWalk& Walk) { return !Walk.Scene->IsAway(); }
	bool CardUp(const FRoundWalk& Walk) { return Walk.Scene->Card() != nullptr && Walk.Scene->IsAway(); }

	/** It is asked whether to save, on no stage. */
	void OffersToSave(FRoundWalk& Walk)
	{
		constexpr int32 AsksToSave = 0x7F;
		REQUIRE(Walk.Until([&] { return Walk.Screens().Saves != nullptr && Walk.AsksByQuestion(); }, 600));
		CHECK_FALSE(Plays(Walk));
		CHECK(Walk.Screens().Question.Message() == AsksToSave);
		CHECK(Walk.Screens().Saves->Kind() == FSavesScreen::EKind::Save);
	}
}

TEST_CASE("A new book opens on its plate, its first event and its lesson; a game's first asks how hard it is to be",
	"[Games][GameData][Books]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = WithGame(Found, std::make_unique<FGameSave>());
	Open(Walk, PlayerCharacter::Gwendolyn);

	// The plate plays through by itself.
	REQUIRE(Walk.Scene->ShowsCard());
	CHECK(Walk.Scene->Card() == nullptr);
	Walk.Run(1200);
	CHECK(Walk.Scene->ShowsCard());
	REQUIRE(Walk.Until([&] { return !Walk.Scene->ShowsCard(); }, 4800));
	CHECK(Walk.Scene->StoryScenes() != nullptr);
	CHECK(Walk.Scene->Memory().Progress.PrefixFlags.test(GameFlag::PlateShown));

	// The event's scenes over, the lesson's stage has its card, then begins.
	REQUIRE(PastScenes(Walk, [&] { return CardUp(Walk); }));
	CHECK(Walk.Scene->PlayedRound().Number == Lesson::Round);
	CHECK(Walk.Scene->Card()->Plays(0) == "battle");
	REQUIRE(Walk.Until([&] { return Plays(Walk); }, 600));
	REQUIRE(Walk.Objects().Lessons.Running() != nullptr);
	CHECK(Walk.Objects().Lessons.Running()->Number() == Lesson::FirstStage);

	// Once it is over the difficulty is asked: three of them, the easy one first.
	REQUIRE(Walk.Player().Objects->LeaveLesson());
	REQUIRE(Walk.Until([&] { return Walk.Screens().Difficulty != nullptr; }, 600));
	const FDifficultyScreen& Asks = *Walk.Screens().Difficulty;
	CHECK(Asks.Items() == 3);
	CHECK(Asks.Choice() == 0);
	Walk.Run(60);
	Walk.Run(1, {MenuDown});
	Walk.Run(20);
	Walk.Run(1, {MenuDown});
	Walk.Run(20);
	CHECK(Asks.Choice() == 2);
	Walk.Run(1, {MenuConfirm});
	REQUIRE(Walk.Until([&] { return Walk.Screens().Difficulty == nullptr; }, 300));
	CHECK(Walk.Scene->PlayedRound().Difficulty == EDifficulty::Hard);
	CHECK(Walk.Scene->PlayedGame()->Difficulty == EDifficulty::Hard);

	// Then the first chapter, on its round's home stage, whose card fades over it.
	CHECK(Walk.Scene->StoryScenes() != nullptr);
	REQUIRE(PastScenes(Walk, [&] { return Walk.Screens().Message.Waits(); }));
	// Its first event has left her a text.
	REQUIRE(Walk.CloseMessages(10));
	REQUIRE(PastScenes(Walk, [&] { return CardUp(Walk); }));
	CHECK(Walk.Scene->Card()->Plays(0) == "home");
	REQUIRE(Walk.Until([&] { return Plays(Walk); }, 600));
	CHECK(Walk.Scene->Card() != nullptr);
	CHECK(Walk.Scene->StoryNow().Chapter() == 1);
	CHECK(Walk.Scene->PlayedRound().Number == Walk.Scene->StoryNow().StoryArea());
	CHECK(Walk.Scene->MapStage() == Walk.Round().Home());
	REQUIRE(Walk.Until([&] { return Walk.Scene->Card() == nullptr; }, 120));
	CHECK(Walk.Objects().Settings.Difficulty == EDifficulty::Hard);
}

TEST_CASE("Another's book has no difficulty to ask; the hardest is among them once a game has been cleared", "[Games][GameData][Books]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Game = std::make_unique<FGameSave>();
	Game->Flags.set(GameFlag::Cleared);
	FRoundWalk Walk = WithGame(Found, std::move(Game));
	const auto EndLesson = [&]
	{
		Walk.bWatchesScenes = false;
		REQUIRE(Walk.Until([&] { return Plays(Walk) && Walk.Objects().Lessons.Running() != nullptr; }, 600));
		REQUIRE(Walk.Player().Objects->LeaveLesson());
	};
	Open(Walk, PlayerCharacter::Cornelius);
	EndLesson();
	REQUIRE(Walk.Until([&] { return Plays(Walk) && Walk.Scene->StoryNow().Chapter() == 1; }, 600));
	CHECK(Walk.Screens().Difficulty == nullptr);

	Open(Walk, PlayerCharacter::Gwendolyn);
	EndLesson();
	REQUIRE(Walk.Until([&] { return Walk.Screens().Difficulty != nullptr; }, 600));
	CHECK(Walk.Screens().Difficulty->Items() == 4);
}

TEST_CASE("Before a book's first chapter, and as each turns, it is offered to save; a game saved there begins the chapter",
	"[Games][GameData][Books]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr int32 Place = 3;
	const FSavesFolder Folder("BookTurns");
	FGameSaves Saves(Folder.Path);
	FRoundWalk Walk = WithGame(Found, std::make_unique<FGameSave>(), &Saves);
	Walk.bWatchesScenes = false;
	const auto ComesHome = [](FRoundWalk& On, int32 Chapter)
	{
		REQUIRE(On.Until([&] { return Plays(On); }, 600));
		CHECK(On.Scene->StoryNow().Chapter() == Chapter);
		CHECK(On.Scene->PlayedRound().Number == On.Scene->StoryNow().StoryArea());
		CHECK(On.Scene->MapStage() == On.Round().Home());
		CHECK(On.Screens().Saves == nullptr);
	};
	Open(Walk, PlayerCharacter::Cornelius);
	REQUIRE(Walk.Until([&] { return Plays(Walk) && Walk.Objects().Lessons.Running() != nullptr; }, 600));
	REQUIRE(Walk.Player().Objects->LeaveLesson());

	// Not wanted, the chapter begins.
	OffersToSave(Walk);
	CHECK(Walk.Scene->StoryNow().Chapter() == 1);
	// The prologue behind him is a trophy.
	constexpr int32 Prologue = Trophy::FirstTale + PlayerCharacter::Cornelius * Trophy::TaleParts;
	CHECK(Walk.Scene->TrophyTold() == Prologue);
	CHECK(Walk.Scene->NewTrophies().empty());
	Walk.Answer(FQuestionDialog::EAnswer::No);
	ComesHome(Walk, 1);
	CHECK(Saves.Last() == -1);

	// Its boss won over and what she has found seen, it is offered again, and kept in a place.
	Walk.Run(30);
	Walk.Scene->Objects()->Objects().LeaveRound();
	for (int32 Presses = 0; Presses < 100 && Walk.Screens().Saves == nullptr; ++Presses)
	{
		Walk.Run(1, {Walk.Screens().Message.Waits() ? MenuConfirm : MenuCancel});
		Walk.Run(40);
	}
	OffersToSave(Walk);
	CHECK(Walk.Screens().Skills == nullptr);
	// It has been saved on its own already, as a place would have it.
	const auto Alone = Saves.Latest();
	REQUIRE_FALSE(Alone.empty());
	CHECK(Alone.front().As == ESavedAs::OnItsOwn);
	CHECK(Saves.Aside(Alone.front().Number).bInBook);
	CHECK_FALSE(Alone.front().Game->Books[PlayerCharacter::Cornelius].Place);
	CHECK(Alone.front().Game->Books[PlayerCharacter::Cornelius].Story.Played == 2);
	Walk.Answer(FQuestionDialog::EAnswer::Yes);
	const FSavesScreen& Screen = ToSaves(Walk);
	while (Screen.Choice() != Place)
	{
		Walk.Run(1, {MenuDown});
		Walk.Run(3);
	}
	Walk.Run(1, {MenuConfirm});
	REQUIRE(Walk.Until([&] { return Saves.At(Place) != nullptr; }, 200));
	const FGameSave::FBook& Kept = Saves.At(Place)->Books[PlayerCharacter::Cornelius];
	CHECK(Kept.bPlayed);
	CHECK_FALSE(Kept.Place);
	CHECK(Kept.Story.Played == 2);
	CHECK(Saves.At(Place)->LastBook == PlayerCharacter::Cornelius);

	// The list stays after that, and is left for the next chapter.
	Walk.Run(200);
	REQUIRE(Screen.Chooses());
	Walk.Run(1, {MenuCancel});
	ComesHome(Walk, 2);

	// Going out without a battle won, she is saved anew: the one that begins the chapter stays.
	const FSaveDate Begun = Alone.front().Game->Saved;
	const auto OnTheirOwn = [&Saves]
	{
		std::vector<TSavedGame<FGameSave>> Kept = Saves.Latest();
		std::erase_if(Kept, [](const TSavedGame<FGameSave>& Of) { return Of.As != ESavedAs::OnItsOwn; });
		return Kept;
	};
	const std::size_t Before = OnTheirOwn().size();
	// What the chapter's turn has given him is looked at first, the skill it holds too.
	for (int32 Presses = 0; Presses < 100 && !Walk.Objects().MayPause(Walk.Player()); ++Presses)
	{
		Walk.Run(1, {Walk.Screens().Message.Waits() ? MenuConfirm : MenuCancel});
		Walk.Run(40);
	}
	Walk.LeaveForWorld();
	const auto Out = OnTheirOwn();
	REQUIRE(Out.size() == Before + 1);
	CHECK(Out.front().Game->Books[PlayerCharacter::Cornelius].Place);
	CHECK(Out[1].Game->Saved == Begun);
	CHECK_FALSE(Out[1].Game->Books[PlayerCharacter::Cornelius].Place);

	// The saved one, opened elsewhere, begins the same chapter.
	FGameSaves Read(Folder.Path);
	CHECK(Read.Trophies().Count() == 1);
	CHECK(Read.Trophies().When(Prologue));
	REQUIRE(Read.At(Place) != nullptr);
	FRoundWalk Other = WithGame(Found, std::make_unique<FGameSave>(*Read.At(Place)), &Read);
	Open(Other, PlayerCharacter::Cornelius);
	ComesHome(Other, 2);
}

TEST_CASE("As the last place shown is saved to, an empty one comes behind it", "[Games][GameData][Books]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("BookManySaves");
	FGameSaves Saves(Folder.Path);
	FGameSave Before;
	Before.Frames = 100;
	for (int32 Place = 0; Place < 9; ++Place) { REQUIRE_FALSE(Saves.Save(Place, Before, FGameSaves::Now())); }
	FRoundWalk Walk = WithGame(Found, std::make_unique<FGameSave>(), &Saves);
	Walk.bWatchesScenes = false;
	Open(Walk, PlayerCharacter::Cornelius);
	REQUIRE(Walk.Until([&] { return Plays(Walk) && Walk.Objects().Lessons.Running() != nullptr; }, 600));
	REQUIRE(Walk.Player().Objects->LeaveLesson());
	OffersToSave(Walk);
	Walk.Answer(FQuestionDialog::EAnswer::Yes);
	const FSavesScreen& Screen = ToSaves(Walk);
	CHECK(Screen.Count() == 10);
	for (int32 Place = 9; Place < 12; ++Place)
	{
		CAPTURE(Place);
		REQUIRE(Screen.Choice() == Place);
		Walk.Run(1, {MenuConfirm});
		REQUIRE(Walk.Until([&] { return Saves.At(Place) != nullptr; }, 200));
		CHECK(Screen.Count() == Place + 2);
		REQUIRE(Walk.Until([&] { return Screen.Chooses() && Walk.Screens().Message.Gone(); }, 300));
		Walk.Run(5);
		Walk.Run(1, {MenuDown});
		Walk.Run(3);
	}

	// The last one deleted, the list is as long as it was until it is opened again.
	Walk.Run(1, {MenuUp});
	Walk.Run(3);
	Walk.Run(1, {MenuSquare});
	REQUIRE(Walk.Until([&] { return Walk.AsksByQuestion(); }, 30));
	Walk.Answer(FQuestionDialog::EAnswer::Yes);
	REQUIRE(Walk.Until([&] { return Saves.At(11) == nullptr; }, 60));
	CHECK(Screen.Choice() == 11);
	CHECK(Screen.Count() == 13);
}

TEST_CASE("A book put down is gone on with where she stood, with what she had, another played between", "[Games][GameData][Books]")
{
	for (const EReleaseId Id : {EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe})
	{
		PSYPHER_REQUIRE_RELEASE(Found, Id);
		constexpr int32 Mulberry = 47;
		auto New = std::make_unique<FGameSave>();
		FGameSave::FBook& His = New->Books[PlayerCharacter::Cornelius];
		His.bPlayed = true;
		His.Story = {1, 1, FStory::EAct::Begun};
		New->Difficulty = EDifficulty::Easy;

		// She leaves something on a stage, is hurt, and stands in the midst of it.
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE21", {}, 2);
		Walk.Scene->Play(std::move(New));
		Walk.Run(60);
		const std::array<float, 2> From = Walk.Player().Body.Motion.Position;
		REQUIRE(Walk.Player().Objects->MakeWorldItem(Mulberry, 0, {From[0] + 400.0f, From[1] - 100.0f}, {0.0f, 0.0f}));
		Walk.Run(60, {Right});
		Walk.Run(90);
		Walk.Player().HitPoints -= 7;
		const int32 HitPoints = Walk.Player().HitPoints;
		const std::array<float, 2> Place = Walk.Player().Body.Motion.Position;
		const float Facing = Walk.Player().Facing();
		CHECK(Place[0] != From[0]);
		Walk.Scene->KeepBook();
		CHECK(Walk.Scene->PlayedGame()->LastBook == PlayerCharacter::Gwendolyn);

		// Another's book, opened at its chapter's home.
		Open(Walk, PlayerCharacter::Cornelius);
		REQUIRE(Walk.Until([&] { return Plays(Walk); }, 600));
		CHECK(Walk.Player().Character == PlayerCharacter::Cornelius);
		CHECK(Walk.Scene->StoryNow().Chapter() == 1);
		CHECK(Walk.Scene->MapStage() == Walk.Round().Home());
		CHECK(Walk.Objects().Settings.StageMode == PlayerCharacter::Cornelius);
		CHECK(Walk.Objects().Settings.Difficulty == EDifficulty::Easy);
		Walk.Run(120);
		Walk.Scene->KeepBook();
		CHECK(Walk.Scene->PlayedGame()->LastBook == PlayerCharacter::Cornelius);

		// Hers again, as it was.
		Open(Walk, PlayerCharacter::Gwendolyn);
		REQUIRE(Walk.Until([&] { return Plays(Walk); }, 600));
		CHECK(Walk.Player().Character == PlayerCharacter::Gwendolyn);
		CHECK(Walk.Scene->PlayedRound().Number == Elrit);
		CHECK(Walk.Label() == "MAPSTAGE21");
		CHECK(Walk.Scene->StoryNow().Chapter() == 2);
		CHECK(Walk.Scene->StoryNow().Act() == FStory::EAct::Entered);
		CHECK(Walk.Player().HitPoints == HitPoints);
		const std::array<float, 2> Back = Walk.Player().Body.Motion.Position;
		CHECK(std::abs(Back[0] - Place[0]) < 1.0f);
		CHECK(std::abs(Back[1] - Place[1]) < 2.0f);
		CHECK(Walk.Player().Facing() == Facing);
		CHECK(std::ranges::any_of(Walk.Objects().Objects(), [](const FRefinedObject* Object)
		{
			return Object->ObjectType == FWorldItem::Type && static_cast<const FWorldItem*>(Object)->Item() == Mulberry;
		}));
		Walk.Run(120);
	}
}

TEST_CASE("A game saved in a battle is kept as she came onto the stage", "[Games][GameData][Books]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE03");
	Walk.Scene->Play(std::make_unique<FGameSave>());
	const auto Held = [&] { return Walk.Scene->Objects()->Arrangement()->State().HoldsDoors(); };
	const auto Kept = [&]() -> const FGameSave::FBook&
	{
		Walk.Scene->KeepBook();
		return Walk.Scene->PlayedGame()->Books[PlayerCharacter::Gwendolyn];
	};
	Walk.Run(60);
	Walk.Player().Inventory.Gold = 120;
	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL00")));
	REQUIRE(Walk.Label() == "MAPSTAGE08");
	const float From = Walk.Player().Body.Motion.Position[0];
	REQUIRE(Walk.Until(Held, 300));
	Walk.Run(90, {0.0f < Walk.Player().Facing() ? Right : Left});
	Walk.Player().Inventory.Gold = 500;
	const float Place = Walk.Player().Body.Motion.Position[0];
	REQUIRE(100.0f < std::abs(Place - From));
	REQUIRE(Held());
	CHECK(Kept().Player.Inventory.Gold == 120);
	REQUIRE(Kept().Place);
	CHECK(Kept().Place->Stage == Walk.Scene->MapStage());
	CHECK(std::abs(Kept().Place->Position[0] - From) < 60.0f);

	// The battle won, as she stands.
	Walk.Win();
	REQUIRE(Walk.CloseResults());
	CHECK(500 <= Kept().Player.Inventory.Gold);
	CHECK(Kept().Place->Position == Walk.Player().Body.Motion.Position);
}

TEST_CASE("A second game teaches nothing, and its foes are more, others and of higher levels", "[Games][GameData][Books][SecondGame]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const auto Second = []
	{
		auto Game = std::make_unique<FGameSave>();
		Game->Flags.set(GameFlag::Cleared);
		Game->BeginAgain();
		return Game;
	};
	{
		// The first event over, the first chapter begins at its home.
		FRoundWalk Walk = WithGame(Found, Second());
		Open(Walk, PlayerCharacter::Cornelius);
		Walk.bWatchesScenes = false;
		REQUIRE(Walk.Until([&]
		{
			CHECK(Walk.Scene->PlayedRound().Number != Lesson::Round);
			return Plays(Walk) && Walk.Scene->StoryNow().Chapter() == 1;
		}, 600));
		CHECK(Walk.Scene->MapStage() == Walk.Round().Home());
		CHECK(Walk.Objects().Lessons.Running() == nullptr);
		CHECK(Walk.Objects().Settings.bSecondGame);

		Open(Walk, PlayerCharacter::Gwendolyn);
		REQUIRE(Walk.Until([&] { return Walk.Screens().Difficulty != nullptr; }, 600));
	}

	// A book gone on with at its round's first battle.
	struct FFoes
	{
		uint32 Count = 0, Others = 0;
		int32 Level = 0;
		bool bOwnFlag = false;
		int32 HitPoints = 0, MostHitPoints = 0;
	};
	constexpr int32 Upgraded = 0x16A;
	const auto Foes = [&](std::unique_ptr<FGameSave> Game, bool bFoundTreasure)
	{
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Valentine);
		const std::vector<FRoundStages::FStage>& Stages = Walk.Round().Stages();
		const auto Battle = std::ranges::find_if(Stages, [](const FRoundStages::FStage& Stage) { return Stage.IsBattle(); });
		REQUIRE(Battle != Stages.end());
		FGameSave::FBook& Hers = Game->Books[PlayerCharacter::Gwendolyn];
		Hers.bPlayed = Hers.bOwnFlag = true;
		Hers.Story = {1, 1, FStory::EAct::Begun};
		Hers.Place = FGameSave::FPlace{Valentine, static_cast<std::size_t>(Battle - Stages.begin()), {0.0f, 0.0f}, 1.0f};
		Hers.Player.HitPoints = 5;
		if (bFoundTreasure)
		{
			Hers.Player.Progress.FindEquipment(Upgraded);
		}
		Walk.Scene->Play(std::move(Game));
		Open(Walk, PlayerCharacter::Gwendolyn);
		REQUIRE(Walk.Until([&] { return Plays(Walk); }, 600));
		FFoes Seen;
		const FStageEncounter* Arranged = Walk.Scene->Objects()->Arrangement();
		REQUIRE(Arranged != nullptr);
		for (const FArrangementWave& Wave : Arranged->State().Waves)
		{
			Seen.Count += Wave.CountsAsEnemy() ? Wave.Total : 0;
			Seen.Others += Wave.Replacement.Count;
		}
		REQUIRE(Walk.Until([&] { return !Arranged->Issued().empty(); }, 900));
		Seen.Level = Arranged->Issued().front()->Level();
		Seen.bOwnFlag = Walk.Scene->Memory().Progress.Flags.test(FStageProgress::OwnFlag);
		Seen.HitPoints = Walk.Player().HitPoints;
		Seen.MostHitPoints = Walk.Player().MostHitPoints();
		return Seen;
	};
	const FFoes Plain = Foes(std::make_unique<FGameSave>(), false), Tough = Foes(Second(), false);
	CHECK(Plain.Count < Tough.Count);
	CHECK(Plain.Others == 0);
	CHECK(0 < Tough.Others);
	CHECK(Plain.Level + 10 < Tough.Level);
	// Her treasure may be had again unless it was come across; before her first chapter is begun she stands whole.
	CHECK(Plain.bOwnFlag);
	CHECK_FALSE(Tough.bOwnFlag);
	CHECK(Foes(Second(), true).bOwnFlag);
	CHECK(Plain.HitPoints == 5);
	CHECK(Tough.HitPoints == Tough.MostHitPoints);
}

TEST_CASE("A second game's foes drop better things, and each of their other variants has its body", "[Games][GameData][Books][SecondGame]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	for (const bool bSecond : {false, true})
	{
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Valentine);
		const auto Battle = std::ranges::find_if(Walk.Round().Stages(), [](const FRoundStages::FStage& Stage) { return Stage.IsBattle(); });
		REQUIRE(Battle != Walk.Round().Stages().end());
		Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Valentine, Battle->Item->Label);
		const auto File = Walk.Files->Read("Other/SecondGameItem.bin");
		REQUIRE(File);
		const auto Better = ReadSecondGameItems(*File, Walk.Platform);
		REQUIRE(Better);
		REQUIRE_FALSE(Better->empty());
		const int32 Held = static_cast<int32>(Better->front().first), Other = static_cast<int32>(Better->front().second);
		FCombatSettings& Settings = Walk.Player().Objects->Settings;
		Settings.bSecondGame = bSecond;
		Settings.SecondGameItems = *Better;

		std::optional<int32> Dropped;
		Walk.Win([&]
		{
			for (const std::unique_ptr<FRefinedObject>& Made : Walk.Scene->Objects()->Arrangement()->Issued())
			{
				if (Made->AsEnemy() != nullptr && 0 < Made->HitPoints)
				{
					Made->Body.Drops.Items = {{Held, 0, 1}};
					Made->Body.Drops.SkipTableRoll = true;
				}
			}
			for (const FRefinedObject* Object : Walk.Objects().Objects())
			{
				if (!Dropped && Object->ObjectType == FRewardChest::Type && Object->Variant == FRewardChest::DropBag
					&& !Object->Body.Drops.Items.empty())
				{
					Dropped = Object->Body.Drops.Items.front().Item;
				}
			}
		});
		CHECK(Dropped == (bSecond ? Other : Held));
	}

	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Valentine);
	int32 Pairs = 0;
	for (int32 Type = 0; Type < 100; ++Type)
	{
		for (const int32 Variant : {0, 2})
		{
			if (const std::optional<int32> Stronger = SecondGameVariant(Type, Variant))
			{
				++Pairs;
				const auto Failed = Walk.Scene->AddEnemy(*Walk.Files, Walk.Platform, Type, *Stronger, 600.0f, 0.0f, -1.0f);
				INFO("type " << Type << ", variant " << *Stronger << (Failed ? ": " + Failed->Message : std::string()));
				CHECK_FALSE(Failed);
			}
		}
	}
	CHECK(Pairs == 11);
}
