#include "Games/GameSaves.h"
#include "Simulation/Interface/SavesScreen.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Interface/TitleScreen.h"
#include "Simulation/Objects/Attic.h"
#include "Support/InterfaceTexts.h"
#include "Support/TitleWalk.h"
#include "Text/PortLines.h"

#include <set>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	using enum ELogicalInput;
	using FItems = std::vector<ETitleItem>;

	/** A game some way into its second book. */
	FGameSave UnderWay()
	{
		FGameSave Game;
		Game.Flags.set(GameFlag::BookLies + 1);
		Game.Flags.set(GameFlag::BookPickedUp);
		Game.Flags.set(GameFlag::BookPickedUp + 1);
		FGameSave::FBook& His = Game.Books[PlayerCharacter::Cornelius];
		His.bPlayed = true;
		His.Story = {3, 3, FStory::EAct::InArea, 2, 40};
		His.Player.Level = 11;
		Game.LastBook = PlayerCharacter::Cornelius;
		Game.Frames = 123456;
		return Game;
	}
}

TEST_CASE("The title's picture gives way to its menu, whose new game begins in the attic", "[Games][GameData][Title]")
{
	for (const EReleaseId Id : {EReleaseId::PlayStation4Europe, EReleaseId::PlayStation3America})
	{
		PSYPHER_REQUIRE_RELEASE(Found, Id);
		const FSavesFolder Folder("TitleNew");
		FGameSaves Saves(Folder.Path);
		FRoundWalk Walk = AtTitle(Found, Saves);
		CHECK(Walk.Scene->IsAway());
		CHECK(Walk.Scene->PlayedGame() == nullptr);
		ToMenu(Walk);
		CHECK(Title(Walk).Items() == FItems{ETitleItem::NewGame, ETitleItem::Load, ETitleItem::Classic, ETitleItem::Options,
			ETitleItem::Exit});
		CHECK(Title(Walk).Choice() == 0);

		// It is held at both its ends.
		Walk.Run(1, {MenuUp});
		Walk.Run(3);
		CHECK(Title(Walk).Choice() == 0);
		// Each new choice is a cut: no picture between two steps carries the rows from the last one's places.
		constexpr std::size_t MenuView = 0x3D;
		for (std::size_t Presses = 1; Presses < 7; ++Presses)
		{
			int32 Cuts = 0;
			for (int32 Frame = 0; Frame < 4; ++Frame)
			{
				if (Frame == 0) { Walk.Run(1, {MenuDown}); }
				else { Walk.Run(1); }
				Cuts += Walk.Frame.Views()[MenuView].Settings.bCut ? 1 : 0;
			}
			CHECK(Title(Walk).Choice() == std::min<std::size_t>(Presses, 4));
			CHECK(Cuts == (Presses <= 4 ? 1 : 0));
		}

		// What is not a story's is left to whoever runs the scene, once the item has been seen taken.
		Take(Walk, ETitleItem::Exit);
		CHECK_FALSE(Walk.Scene->TitleLeftFor());
		REQUIRE(Walk.Until([&] { return Walk.Scene->TitleLeftFor().has_value(); }, 120));
		CHECK(Walk.Scene->TitleLeftFor() == ETitleItem::Exit);
		CHECK(Walk.Scene->LeftFor() == ELeftFor::Nowhere);
		Walk.Run(30);
		REQUIRE_FALSE(Walk.Scene->OpenTitle(*Walk.Files, Walk.Platform));
		CHECK_FALSE(Walk.Scene->TitleLeftFor());
		ToMenu(Walk);
		Take(Walk, ETitleItem::Classic);
		REQUIRE(Walk.Until([&] { return Walk.Scene->LeftFor().has_value(); }, 120));
		CHECK(Walk.Scene->LeftFor() == ELeftFor::Classic);
		REQUIRE_FALSE(Walk.Scene->OpenTitle(*Walk.Files, Walk.Platform));
		ToMenu(Walk);

		Take(Walk, ETitleItem::NewGame);
		// The voices' language is asked on the way, then the game's sign stands before her attic.
		constexpr int32 AsksVoices = 0xA2, JapaneseSet = 0xA8;
		REQUIRE(Walk.Until([&] { return Walk.Screens().Message.Waits(); }, 120));
		const FMessageDialog& Message = Walk.Screens().Message;
		CHECK(Message.Message() == AsksVoices);
		Walk.Run(60);
		Walk.Run(1, {MenuConfirm});
		REQUIRE(Walk.Until([&] { return Walk.Screens().Choice != nullptr; }, 60));
		const FChoiceDialog& Choice = *Walk.Screens().Choice;
		Walk.Run(60);
		CHECK(Choice.Choice() == 0);
		Walk.Run(1, {MenuCancel});
		Walk.Run(5);
		CHECK(Choice.Running());
		for (const std::size_t Next : {1, 0, 1})
		{
			Walk.Run(1, {MenuDown});
			Walk.Run(3);
			CHECK(Choice.Choice() == Next);
		}
		Walk.Run(1, {MenuConfirm});
		REQUIRE(Walk.Until([&] { return Walk.Screens().Choice == nullptr; }, 120));
		CHECK(Message.Message() == JapaneseSet);
		Walk.Run(1);
		CHECK_FALSE(Walk.Scene->PlayedRound().Options.bEnglishVoices);
		CHECK(Walk.Objects().Attic == nullptr);
		Walk.Run(60);
		Walk.Run(1, {MenuConfirm});
		REQUIRE(Walk.Until([&] { return Walk.Objects().Attic != nullptr; }, 120));
		CHECK(Walk.Scene->IsAway());
		CHECK(Walk.Scene->ShowsCard());
		CHECK(Walk.Player().Character == PlayerCharacter::Alice);
		CHECK(Walk.Objects().Attic->Lying == 1);
		REQUIRE(Walk.Scene->PlayedGame() != nullptr);
		CHECK(Walk.Scene->PlayedGame()->LastBook == -1);
		const uint32 Stood = Walk.Objects().FrameCount();
		Walk.Run(150);
		CHECK(Walk.Scene->IsAway());
		REQUIRE(Walk.Until([&] { return !Walk.Scene->IsAway(); }, 120));
		CHECK(Walk.Objects().FrameCount() == Stood);
		const uint64 Played = Walk.Scene->PlayedGame()->Frames;
		Walk.Run(60);
		CHECK(Walk.Scene->PlayedGame()->Frames == Played + 60);

		// Begun anew, the voices are asked again, but the sign has been seen.
		REQUIRE_FALSE(Walk.Scene->OpenTitle(*Walk.Files, Walk.Platform));
		ToMenu(Walk);
		Take(Walk, ETitleItem::NewGame);
		REQUIRE(Walk.Until([&] { return Walk.Screens().Message.Waits(); }, 120));
		bool bSign = false;
		for (int32 Frames = 1; Frames < 600 && Walk.Scene->IsAway(); ++Frames)
		{
			Walk.Run(1, Frames % 40 == 0 ? std::initializer_list<ELogicalInput>{MenuConfirm} : std::initializer_list<ELogicalInput>{});
			bSign = bSign || Walk.Scene->ShowsCard();
		}
		CHECK_FALSE(bSign);
		CHECK(Walk.Objects().Attic != nullptr);
		CHECK(Walk.Scene->PlayedRound().Options.bEnglishVoices);
	}
}

TEST_CASE("A saved game is loaded from the title, which begins on that where there is one", "[Games][GameData][Title]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("TitleLoad");
	FGameSaves Saves(Folder.Path);
	FGameSave Game = UnderWay();
	REQUIRE_FALSE(Saves.Save(1, Game, FGameSaves::Now()));
	REQUIRE_FALSE(Saves.Save(7, Game, FGameSaves::Now()));
	FRoundWalk Walk = AtTitle(Found, Saves);
	ToMenu(Walk);
	CHECK(Title(Walk).Items() == FItems{ETitleItem::Continue, ETitleItem::NewGame, ETitleItem::Load, ETitleItem::Classic,
		ETitleItem::Options, ETitleItem::Exit});
	CHECK(Title(Walk).Choice() == 0);
	Take(Walk, ETitleItem::Load);
	const FSavesScreen& Screen = ToSaves(Walk);
	CHECK(Screen.Kind() == FSavesScreen::EKind::Load);
	CHECK(Screen.Choice() == 7);

	// Left without a choice, the menu stands again as it was.
	Walk.Run(1, {MenuCancel});
	REQUIRE(Walk.Until([&] { return Walk.Screens().Saves == nullptr; }, 60));
	Walk.Run(3);
	CHECK(Title(Walk).Items()[Title(Walk).Choice()] == ETitleItem::Load);
	CHECK_FALSE(Title(Walk).IsTaken());
	Take(Walk, ETitleItem::Load);
	const FSavesScreen& Again = ToSaves(Walk);

	// The one saved last is deleted, which begins on "no"; the list stays.
	constexpr int32 AsksToDelete = 0x43F, AsksToLoad = 0x432;
	Walk.Run(1, {MenuSquare});
	REQUIRE(Walk.Until([&] { return Walk.AsksByQuestion(); }, 30));
	CHECK(Walk.Screens().Question.Message() == AsksToDelete);
	Walk.Run(40);
	Walk.Run(1, {MenuConfirm});
	REQUIRE(Walk.Until([&] { return !Walk.AsksByQuestion(); }, 60));
	CHECK(Saves.At(7) != nullptr);
	Walk.Run(1, {MenuSquare});
	REQUIRE(Walk.Until([&] { return Walk.AsksByQuestion(); }, 30));
	Walk.Answer(FQuestionDialog::EAnswer::Yes);
	REQUIRE(Walk.Until([&] { return Saves.At(7) == nullptr; }, 60));
	CHECK(Saves.Last() == -1);
	Walk.Run(120);
	CHECK(Walk.Screens().Message.Gone());
	CHECK(Again.Chooses());

	// An empty place gives nothing; the other is loaded, and its game gone on with.
	Walk.Run(1, {MenuConfirm});
	Walk.Run(10);
	CHECK_FALSE(Walk.AsksByQuestion());
	while (Again.Choice() != 1)
	{
		Walk.Run(1, {MenuUp});
		Walk.Run(3);
	}
	CHECK(Again.Top() == 0);
	Walk.Run(1, {MenuConfirm});
	REQUIRE(Walk.Until([&] { return Walk.AsksByQuestion(); }, 30));
	CHECK(Walk.Screens().Question.Message() == AsksToLoad);
	Walk.Answer(FQuestionDialog::EAnswer::Yes);
	REQUIRE(Walk.Until([&] { return Walk.Objects().Attic != nullptr; }, 300));
	CHECK(Saves.Last() == 1);
	CHECK(Walk.Scene->PlayedGame()->Frames == 123456);
	CHECK(Walk.Objects().Attic->Lying == 2);
	// She comes in by the door, and out of no book.
	CHECK_FALSE(Walk.Objects().Attic->ComesOutOf);
	CHECK(Walk.Objects().Attic->Standing[1].Level == 11);
}

TEST_CASE("Places past the original's ten are listed with their numbers, and gone over five at a time", "[Games][GameData][Title]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("TitleMany");
	FGameSaves Saves(Folder.Path);
	FGameSave Game = UnderWay();
	for (int32 Place = 0; Place < 12; ++Place) { REQUIRE_FALSE(Saves.Save(Place, Game, FGameSaves::Now())); }
	FRoundWalk Walk = AtTitle(Found, Saves);
	ToMenu(Walk);
	Take(Walk, ETitleItem::Load);
	const FSavesScreen& Screen = ToSaves(Walk);
	CHECK(Screen.Count() == 12);
	CHECK(Screen.Choice() == 11);
	CHECK(Screen.Top() == 7);
	Walk.Run(3);
	constexpr int32 ListView = 0x3D;
	const auto Numbered = [&](std::string_view Number) { return CountTexts(Walk.Frame, ListView, Number, EGameFont::C, EReleaseId::PlayStation4Europe); };
	CHECK(Numbered("11") == 1);
	CHECK(Numbered("12") == 1);
	CHECK(Numbered("10") == 0);

	const auto Goes = [&](ELogicalInput Way)
	{
		Walk.Run(1, {Way});
		Walk.Run(3);
		return Screen.Choice();
	};
	CHECK(Goes(MenuRight) == 11);
	CHECK(Goes(MenuLeft) == 6);
	CHECK(Goes(MenuLeft) == 1);
	CHECK(Goes(MenuLeft) == 0);
	CHECK(Screen.Top() == 0);
	CHECK(Numbered("11") == 0);
	CHECK(Goes(MenuRight) == 5);
	CHECK(Goes(MenuLeft) == 0);
	CHECK(Goes(MenuUp) == 11);
}

TEST_CASE("The game last saved is gone on with from the title, in its book where she was left", "[Games][GameData][Title]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("TitleContinue");
	FGameSaves Saves(Folder.Path);
	FGameSave Game = UnderWay();
	const auto GoesOn = [&](FGameSave& Of)
	{
		REQUIRE_FALSE(Saves.Save(4, Of, FGameSaves::Now()));
		FRoundWalk Walk = AtTitle(Found, Saves);
		ToMenu(Walk);
		CHECK(Title(Walk).Items()[Title(Walk).Choice()] == ETitleItem::Continue);
		GoOnWithLast(Walk);
		REQUIRE(Walk.Until([&] { return Walk.Scene->PlayedGame() != nullptr && (Walk.Objects().Exits != nullptr || Walk.Objects().Attic != nullptr); }, 600));
		return Walk;
	};

	// Another game was saved before it.
	FGameSave Older = UnderWay();
	Older.LastBook = PlayerCharacter::Gwendolyn;
	REQUIRE_FALSE(Saves.Save(0, Older, FGameSaves::Now()));

	constexpr int32 Elrit = 2;
	const FRoundWalk Whole = FRoundWalk::Begun(Found, PlayerCharacter::Cornelius, Elrit);
	FGameSave::FBook& His = Game.Books[PlayerCharacter::Cornelius];
	His.Place = FGameSave::FPlace{Elrit, Whole.Scene->MapStage(), Whole.Player().Body.Motion.Position, -1.0f};
	{
		const FRoundWalk Walk = GoesOn(Game);
		CHECK(Walk.Objects().Attic == nullptr);
		CHECK(Walk.Player().Character == PlayerCharacter::Cornelius);
		CHECK(Walk.Player().Level() == 11);
		CHECK(Walk.Scene->PlayedRound().Number == Elrit);
		CHECK(Walk.Label() == Whole.Label());
		CHECK(std::fabs(Walk.Player().Body.Motion.Position[0] - His.Place->Position[0]) < 10.0f);
		CHECK(Walk.Player().Facing() == -1.0f);
		CHECK(Saves.Last() == 4);
	}
	// A quick save made after it is the one that is gone on with, even with none in the places.
	{
		FGameSave Quick = Game;
		Quick.Books[PlayerCharacter::Cornelius].Place->Facing = 1.0f;
		REQUIRE_FALSE(Saves.SaveQuick(Quick, true, FGameSaves::Now()));
		const FSavesFolder Alone("TitleContinueQuick");
		FGameSaves None(Alone.Path);
		REQUIRE_FALSE(None.SaveQuick(Quick, true, FGameSaves::Now()));
		for (FGameSaves* const Of : {&Saves, &None})
		{
			FRoundWalk Walk = AtTitle(Found, *Of);
			ToMenu(Walk);
			GoOnWithLast(Walk);
			REQUIRE(Walk.Until([&] { return Walk.Scene->PlayedGame() != nullptr && Walk.Objects().Exits != nullptr; }, 600));
			CHECK(Walk.Player().Character == PlayerCharacter::Cornelius);
			CHECK(Walk.Player().Facing() == 1.0f);
			CHECK(Of->Last() == (Of == &Saves ? 4 : -1));
		}
	}
	// His story read through, and the book put down: the next lies in the attic.
	His.Story = {FStory::LastChapter, FStory::LastChapter, FStory::EAct::Over, FStory::LastChapter, 40};
	His.Place.reset();
	CHECK(GoesOn(Game).Objects().Attic != nullptr);
	// So it is for one saved before any book was opened, and for one sent to the last battles, which leaving would end.
	FGameSave Early;
	Early.Flags.set(GameFlag::BookPickedUp);
	Early.Frames = 60;
	CHECK(GoesOn(Early).Objects().Attic != nullptr);
	FGameSave Late = UnderWay();
	Late.LastBattles.Battle = 1;
	Late.LastBattles.Sent[0] = PlayerCharacter::Cornelius;
	CHECK(GoesOn(Late).Objects().Attic != nullptr);
}

TEST_CASE("As she goes on to another stage her game is saved on its own, and the title lists it with the others", "[Games][GameData][Title]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("AutoSaves");
	FGameSaves Saves(Folder.Path);
	constexpr int32 Elrit = 2;
	{
		const FRoundWalk Whole = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE09");
		FGameSave Game = UnderWay();
		Game.LastBook = PlayerCharacter::Gwendolyn;
		FGameSave::FBook& Hers = Game.Books[PlayerCharacter::Gwendolyn];
		Hers = Game.Books[PlayerCharacter::Cornelius];
		Hers.Place = FGameSave::FPlace{Elrit, Whole.Scene->MapStage(), Whole.Player().Body.Motion.Position, -1.0f};
		REQUIRE_FALSE(Saves.Save(4, Game, FGameSaves::Now()));
	}
	const auto Plays = [](const FRoundWalk& Walk) { return Walk.Scene->PlayedGame() != nullptr && Walk.Objects().Exits != nullptr && !Walk.Scene->IsAway(); };
	{
		FRoundWalk Walk = AtTitle(Found, Saves);
		ToMenu(Walk);
		GoOnWithLast(Walk);
		REQUIRE(Walk.Until([&] { return Plays(Walk); }, 600));
		Walk.WinAll();
		REQUIRE(Walk.Label() == "MAPSTAGE09");
		CHECK(Saves.Latest().size() == 1);
		const std::size_t First = Walk.Scene->MapStage();
		REQUIRE(Walk.GoOut(Walk.Exit("PORTAL01")));
		const auto Stage = [&] { return Saves.Latest().front().Game->Books[PlayerCharacter::Gwendolyn].Place->Stage; };
		REQUIRE(Saves.Latest().size() == 2);
		CHECK(static_cast<std::size_t>(Stage()) == First);
		// Nothing was won on the way: the next one takes its place.
		REQUIRE(Walk.Label() == "MAPSTAGE02");
		Walk.Run(30);
		REQUIRE(Walk.GoOut(Walk.Exit("PORTAL00")));
		CHECK(Saves.Latest().size() == 2);
		CHECK(static_cast<std::size_t>(Stage()) != First);
	}

	FGameSaves Again(Folder.Path);
	FRoundWalk Walk = AtTitle(Found, Again);
	ToMenu(Walk);
	Take(Walk, ETitleItem::Continue);
	const FSavesScreen& List = ToSaves(Walk);
	REQUIRE(List.Kind() == FSavesScreen::EKind::Latest);
	REQUIRE(List.Count() == 2);
	CHECK(List.LatestAt(0).As == ESavedAs::OnItsOwn);
	CHECK(List.LatestAt(1).As == ESavedAs::InPlace);
	CHECK(List.LatestAt(1).Number == 4);
	// Nothing is deleted there; left without a choice, the menu stands on it.
	Walk.Run(1, {MenuSquare});
	Walk.Run(10);
	CHECK_FALSE(Walk.AsksByQuestion());
	Walk.Run(1, {MenuDown});
	Walk.Run(3);
	CHECK(List.Choice() == 1);
	Walk.Run(1, {MenuCancel});
	REQUIRE(Walk.Until([&] { return Walk.Screens().Saves == nullptr; }, 60));
	Walk.Run(3);
	CHECK(Title(Walk).Items()[Title(Walk).Choice()] == ETitleItem::Continue);

	// She stands by the door she was to go out by, and stays there.
	GoOnWithLast(Walk);
	REQUIRE(Walk.Until([&] { return Plays(Walk); }, 600));
	CHECK(Walk.Label() == "MAPSTAGE02");
	CHECK(std::fabs(Walk.Player().Body.Motion.Position[0] - Walk.Exit("PORTAL00").Portal->CheckPos[0]) < 60.0f);
	Walk.Run(120);
	CHECK(Walk.Label() == "MAPSTAGE02");
	CHECK(Plays(Walk));
}

TEST_CASE("The title's own words of the port's stand in the bars alone, in every language of the game", "[Games][GameData][Title]")
{
	using namespace Psypher::Presentation;
	PSYPHER_REQUIRE_RELEASE(Europe, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("TitleWords");
	FGameSaves Saves(Folder.Path);
	FGameSave Game = UnderWay();
	REQUIRE_FALSE(Saves.Save(0, Game, FGameSaves::Now()));
	for (int32 Each = 0; Each < LanguageCount; ++Each)
	{
		const ELanguage Language = static_cast<ELanguage>(Each);
		const std::optional<FFoundRelease> Own = ReleaseIn(Language, Europe);
		if (!Own) { continue; }
		FRoundWalk Walk = AtTitle(*Own, Saves, false, Language);
		ToMenu(Walk);
		REQUIRE(Title(Walk).Items() == FItems{ETitleItem::Continue, ETitleItem::NewGame, ETitleItem::Load, ETitleItem::Classic, ETitleItem::Options, ETitleItem::Exit});

		// What a bar shows: its two lines, and one word, which is the game's or as many letters of the port's.
		constexpr std::size_t MenuView = 0x3D;
		constexpr float LineWidth = 750.0f;
		int32 Lines = 0;
		std::multiset<std::size_t> Letters;
		for (const FDisplayItem& Item : Walk.Frame.Views()[MenuView].Items)
		{
			const FSpriteDrawItem* const Sprite = std::get_if<FSpriteDrawItem>(&Item);
			if (Sprite == nullptr) { continue; }
			std::size_t Upright = 0;
			const FSpriteFrame& Shown = *Sprite->Frames[1];
			for (std::size_t Part = Shown.FirstPart; Part < static_cast<std::size_t>(Shown.FirstPart) + Shown.Parts; ++Part)
			{
				const FSpritePart& Of = Sprite->Animation->Parts[Part];
				const auto [Left, Right] = std::ranges::minmax(Sprite->Animation->PositionFans[Of.Positions], {}, &FSpritePoint::X);
				const bool bSeen = (Of.Flags & SpritePartFlags::Hidden) == 0;
				Lines += bSeen && Right.X - Left.X == LineWidth ? 1 : 0;
				Upright += bSeen && Right.X - Left.X < 60.0f ? 1 : 0;
			}
			// One alone is the picture's behind, no word.
			if (1 < Upright) { Letters.insert(Upright); }
		}
		CAPTURE(Each);
		CHECK(Lines == 2 * 6);
		std::multiset<std::size_t> Words;
		for (const int32 Line : {PortLine::TitleContinue, PortLine::TitleOptions, PortLine::TitleExit}) { Words.insert(PortLineIn(Language, Line).size()); }
		CHECK(Letters == Words);
	}
}

TEST_CASE("A cleared game is begun again from the title, its foes tougher, the characters as they were", "[Games][GameData][Title]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("TitleAgain");
	FGameSaves Saves(Folder.Path);
	FGameSave Game = UnderWay();
	REQUIRE_FALSE(Saves.Save(0, Game, FGameSaves::Now()));
	for (std::size_t Book = 1; Book < AtticBooks::Stories; ++Book)
	{
		Game.Flags.set(GameFlag::BookLies + Book);
	}
	Game.Flags.set(GameFlag::Cleared);
	REQUIRE_FALSE(Saves.Save(1, Game, FGameSaves::Now()));
	FRoundWalk Walk = AtTitle(Found, Saves);
	ToMenu(Walk);
	CHECK(Title(Walk).Items().size() == 7);
	Take(Walk, ETitleItem::NewFromCleared);
	const FSavesScreen& Screen = ToSaves(Walk);
	CHECK(Screen.Kind() == FSavesScreen::EKind::Cleared);
	CHECK(Screen.Choice() == 0);

	// Only a cleared one will do, and none is deleted here.
	Walk.Run(1, {MenuConfirm});
	Walk.Run(10);
	CHECK_FALSE(Walk.AsksByQuestion());
	Walk.Run(1, {MenuSquare});
	Walk.Run(10);
	CHECK_FALSE(Walk.AsksByQuestion());
	Walk.Run(1, {MenuDown});
	Walk.Run(3);
	Walk.Run(1, {MenuConfirm});
	REQUIRE(Walk.Until([&] { return Walk.AsksByQuestion(); }, 30));
	Walk.Answer(FQuestionDialog::EAnswer::Yes);
	Walk.ToAttic();
	const FGameSave& Played = *Walk.Scene->PlayedGame();
	CHECK(Played.bTough());
	CHECK_FALSE(Played.bCleared());
	CHECK(Played.Frames < 5);
	CHECK(Walk.Objects().Attic->Lying == 1);
	CHECK(Walk.Objects().Attic->bSpeaks);
	CHECK_FALSE(Walk.Objects().Attic->ComesOutOf);
	CHECK(Played.Books[1].Player.Level == 11);
	CHECK(Played.Books[1].Story.Furthest == 0);
	// The saved one stays what it is.
	CHECK(Saves.At(1)->bCleared());
	CHECK(Saves.At(1)->Frames == 123456);
	Walk.Run(120);
}

TEST_CASE("Left alone, the title shows the game's scenes, which any button ends", "[Games][GameData][Title]")
{
	for (const EReleaseId Id : {EReleaseId::PlayStation4Europe, EReleaseId::PlayStation3America})
	{
		PSYPHER_REQUIRE_RELEASE(Found, Id);
		const FSavesFolder Folder("TitleAlone");
		FGameSaves Saves(Folder.Path);
		FRoundWalk Walk = AtTitle(Found, Saves);
		ToMenu(Walk);
		Walk.Run(700);
		// A press counts anew.
		Walk.Run(1, {MenuDown});
		Walk.Run(700);
		CHECK(Walk.Scene->StoryScenes() == nullptr);
		REQUIRE(Walk.Until([&] { return Walk.Scene->StoryScenes() != nullptr; }, 100));
		REQUIRE(Walk.Until([&] { return Walk.Scene->StoryScenes()->Playing() != nullptr; }, 1200));
		Walk.Run(60);
		Walk.Run(1, {MenuCancel});
		CHECK(Walk.Scene->StoryScenes()->Question() == nullptr);
		REQUIRE(Walk.Until([&] { return Walk.Screens().Title != nullptr; }, 120));
		CHECK(Title(Walk).Items().empty());
		ToMenu(Walk);
	}
}
