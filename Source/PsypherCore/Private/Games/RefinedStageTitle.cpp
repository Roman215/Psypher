#include "Games/RefinedStageScene.h"

#include "Reading.h"

#include "Presentation/Interface/PortMark.h"
#include "Presentation/RefinedViews.h"
#include "Simulation/Objects/Attic.h"
#include "Text/PortLines.h"

#include <array>
#include <string_view>

namespace Psypher
{
	TResult<std::unique_ptr<FRefinedStageScene>> FRefinedStageScene::LoadTitle(const FGameFiles& Files, EPlatform Platform,
		const FStageRound& Round, FGameSaves& Saves, bool bHeard)
	{
		std::unique_ptr<FRefinedStageScene> Scene(new FRefinedStageScene());
		Scene->Round = Round;
		Scene->Round.Options = Saves.Options();
		Scene->bHeard = bHeard;
		Scene->Saves = &Saves;
		if (auto Failed = Scene->OpenTitle(Files, Platform)) { return *Failed; }
		return Scene;
	}

	void FRefinedStageScene::SetGameWindow(IGameWindow* Given)
	{
		Window = Given;
		if (StageObjects)
		{
			StageObjects->Objects().Screens.Window = Given;
		}
	}

	void FRefinedStageScene::SetGameMods(IGameMods* Given)
	{
		Mods = Given;
		if (StageObjects)
		{
			StageObjects->Objects().Screens.Mods = Given;
		}
	}

	void FRefinedStageScene::SetGameUpdates(IGameUpdates* Given)
	{
		Updates = Given;
		if (StageObjects)
		{
			StageObjects->Objects().Screens.Updates = Given;
		}
	}

	void FRefinedStageScene::MakePlaces()
	{
		Places.reset();
		if (Saves != nullptr)
		{
			Places = std::make_unique<FSavePlaces>(*Saves, Game);
			Places->KeepsBook = [this]
			{
				// In her attic no book is played; between two chapters it is, though she is on no stage. What the last books
				// leave is in the game already.
				if (LateBook)
				{
					return;
				}
				if ((Exits != nullptr && Attic == nullptr) || Away == EAway::Saves)
				{
					KeepBook();
				}
			};
		}
		if (StageObjects)
		{
			StageObjects->Objects().Screens.Places = Places.get();
		}
	}

	std::optional<FError> FRefinedStageScene::OpenTitle(const FGameFiles& Files, EPlatform Platform)
	{
		if (Saves == nullptr)
		{
			return MakeError("the title is opened without places for saved games");
		}
		if (StageObjects)
		{
			LeaveStage();
		}
		LeaveAttic();
		LateBook.reset();
		Game.reset();
		Visit.reset();
		Entered.reset();
		RoundMemory = {};
		TitleTook.reset();
		MakePlaces();
		Presentation::SetupRefinedViews(List);
		if (auto Failed = ChangeCharacter(Files, Platform, PlayerCharacter::Alice, {})) { return Failed; }

		ScenePictures.LeaveStage();
		Animations.LeaveStage();
		constexpr std::array<std::string_view, 2> Sheets{"GUI/REHD_title.mbs", "GUI/REHD_SAVE_UI.mbs"};
		constexpr std::array<std::string_view, 2> PictureFiles{"GUI/HD_title.ftx", "GUI/HD_SAVE_UI.ftx"};
		std::array<Presentation::FSpriteSheet, 2> Art;
		for (std::size_t Index = 0; Index < Art.size(); ++Index)
		{
			const auto Sprites = Animations.Load(Files, Sheets[Index]);
			if (!Sprites) { return Sprites.Error(); }
			const auto Picture = ScenePictures.Load(Files, PictureFiles[Index]);
			if (!Picture) { return Picture.Error(); }
			Art[Index] = {*Sprites, *Picture, Heard()};
		}
		const auto Letters = ScenePictures.Load(Files, "GUI/HD_Skill_Font.ftx", EKept::ForScene);
		if (!Letters) { return Letters.Error(); }
		StageObjects->OpenTitle(*Places, Art[0], *Letters, Art[1], ScenePictures.Put("(the port's mark)", Presentation::FPortMark::Draw()));
		Away = EAway::Title;
		++EntryCount;
		return std::nullopt;
	}

	void FRefinedStageScene::QuickSave()
	{
		if (!StageObjects || StageObjects->Objects().Screens.SetsOptions())
		{
			return;
		}
		const FRefinedObjects& Objects = StageObjects->Objects();
		const FRefinedPlayer* const Player = StageObjects->Player();
		// Neither a lesson's round nor the last books are places a game is kept at.
		const bool bInBook = Exits != nullptr && Attic == nullptr && !Visit && !LateBook;
		if (Places == nullptr || Game == nullptr || IsAway() || !(bInBook || Attic != nullptr) || Player == nullptr || !Objects.MayPause(*Player))
		{
			Notices.TellLine(PortLine::NoQuickSaveHere);
			return;
		}
		const bool bFights = bInBook && Entered && Objects.Encounter != nullptr && Objects.Encounter->State().HoldsDoors();
		Notices.TellLine(!Places->SaveQuick(bInBook) ? PortLine::QuickSaveFailed : bFights ? PortLine::QuickSavedBattle : PortLine::QuickSaved);
	}

	void FRefinedStageScene::SaveOnLeaving(const FStageLeaving& Left)
	{
		using enum FStageLeaving::EWay;
		const bool bGoesOn = Left.Way == Stage || Left.Way == Town || Left.Way == Back || Left.Way == World || Left.Way == Base;
		if (!bGoesOn || Places == nullptr || Game == nullptr || Exits == nullptr || Attic != nullptr || Visit || LateBook)
		{
			return;
		}
		if (const FStageExit* const Exit = Left.Door ? Exits->Of(*Left.Door) : nullptr)
		{
			// At the edge she goes out by she would be out again at once.
			const FComing Coming = ComesOutOf(Exit);
			StandsInside = FGoing::FAt{Coming.Place, Coming.Way};
		}
		SaveOnItsOwn(true, StageObjects->Objects().bWonHere);
		StandsInside.reset();
	}

	void FRefinedStageScene::SaveOnItsOwn(bool bInBook, bool bWon)
	{
		const FReading Writing(WhileReading);
		if (Places != nullptr && Game != nullptr && !Places->SaveOnItsOwn(bInBook, bWon)) { Notices.TellLine(PortLine::AutoSaveFailed); }
	}

	bool FRefinedStageScene::MayQuickLoad()
	{
		if (Saves == nullptr || (StageObjects && StageObjects->Objects().Screens.SetsOptions()))
		{
			return false;
		}
		const bool bThere = Saves->Quick().Game != nullptr;
		if (!bThere)
		{
			Notices.TellLine(PortLine::NoQuickSave);
		}
		return bThere;
	}

	std::optional<FError> FRefinedStageScene::GoOnFromTitle(const FGameFiles& Files, EPlatform Platform)
	{
		if (std::exchange(bToQuickSave, false))
		{
			if (FGameSaves::FQuick Quick = Saves->Quick(); Quick.Game != nullptr) { return GoOnWithQuick(Files, Platform, std::move(Quick)); }
		}
		const FStageScreens& Screens = StageObjects->Objects().Screens;
		const FPortOptions& Port = Round.Options.Port;
		if (!TitleTook && Screens.OptionsMenu.Closed() && (StageObjects->Settings().Languages.Changes(Port.Language) || (Mods != nullptr && Mods->Changes(Port))))
		{
			TitleTook = ETitleItem::Options;
		}
		const FTitleScreen& Title = *Screens.Title;
		if (!Title.IsOver() || TitleTook)
		{
			return std::nullopt;
		}
		const std::optional<ETitleItem> Taken = Title.Answer();
		if (!Taken)
		{
			// Left alone, the game shows itself, another part of it each time.
			constexpr std::array<std::string_view, 6> Shown{"op_drama.ssb", "op_drama_a.ssb", "op_drama_b.ssb", "op_drama_c.ssb",
				"op_drama_d.ssb", "op_drama_e.ssb"};
			const std::string_view Script = Shown[NextShown];
			NextShown = (NextShown + 1) % Shown.size();
			StageObjects->CloseTitle();
			return PlayScript(Files, Script, {.Book = Round.Character, .bShowsGame = true}, [this](const FGameFiles& In, EPlatform On) { return OpenTitle(In, On); });
		}
		switch (*Taken)
		{
		case ETitleItem::Continue:
			return Places->GoesOnInBook() ? GoOnWithGame(Files, Platform) : OpenAttic(Files, Platform, false);
		case ETitleItem::NewGame:
			Places->Begin();
			return OpenAttic(Files, Platform, false);
		case ETitleItem::NewFromCleared:
			Places->BeginAgain(Title.ClearedPlace());
			return OpenAttic(Files, Platform, false);
		case ETitleItem::Load:
			return OpenAttic(Files, Platform, false);
		default:
			TitleTook = Taken;
			return std::nullopt;
		}
	}

	void FRefinedStageScene::LeaveTitlesMusic()
	{
		if (FStageMusic* Music = Sound ? Sound->Music() : nullptr)
		{
			Music->Silence();
		}
	}

	std::optional<FError> FRefinedStageScene::GoOnWithQuick(const FGameFiles& Files, EPlatform Platform, FGameSaves::FQuick Quick)
	{
		Places->TakeUp(std::move(Quick.Game));
		LeaveTitlesMusic();
		return Quick.bInBook ? GoOnWithGame(Files, Platform) : OpenAttic(Files, Platform, false);
	}

	std::optional<FError> FRefinedStageScene::GoOnWithGame(const FGameFiles& Files, EPlatform Platform)
	{
		const int32 Book = Game->LastBook;
		bool bOpen = Book == AtticBooks::LastBattles && Game->LastBattles.Battle != 0;
		if (0 <= Book && Book < AtticBooks::Stories)
		{
			const FGameSave::FBook& Last = Game->Books[static_cast<std::size_t>(Book)];
			const bool bReadThrough = Last.Story.Played == FStory::LastChapter && Last.Story.Act == FStory::EAct::Over;
			// Whoever has been sent to the last battles gives them up for a story of their own only when asked, in the attic.
			bOpen = Last.bPlayed && (Last.Place || !bReadThrough) && !Game->LastBattles.HasSent(Book);
		}
		return bOpen ? OpenBook(Files, Platform, Book) : OpenAttic(Files, Platform, false);
	}
}
