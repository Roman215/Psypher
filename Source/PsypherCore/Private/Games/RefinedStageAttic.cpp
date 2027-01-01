#include "Games/RefinedStageScene.h"

#include "Simulation/Objects/Attic.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** The voices' language: told of, its two lines with their help, and what is said once either is set. */
		namespace VoicesLine
		{
			constexpr int32 Told = 0xA2, English = 0xA3, Japanese = 0xA4, EnglishHelp = 0xA5, JapaneseHelp = 0xA6;
			constexpr int32 EnglishSet = 0xA7, JapaneseSet = 0xA8;
		}
	}

	std::unique_ptr<FAttic> FRefinedStageScene::MakeAttic(bool bOutOfBook) const
	{
		auto Made = std::make_unique<FAttic>();
		for (std::size_t Number = 0; Number < FGameSave::BookCount; ++Number)
		{
			const FGameSave::FBook& Book = Game->Books[Number];
			const FStory::FStanding& Stands = Book.Story;
			Made->Standing[Number] = {Stands.Played, Stands.Furthest, Stands.ActShown, PlaceLine(Stands.PlaceShown), Book.Player.Level,
				Book.Player.Inventory.Gold, static_cast<uint32>(Book.Frames)};
		}
		const FLastBattles& Battles = Game->LastBattles;
		Made->Standing[AtticBooks::LastBattles] = {.Played = Battles.Battle, .Act = Battles.ActShown,
			.Frames = static_cast<uint32>(Battles.Frames)};
		Made->Order = Battles.Sent;
		Made->bAsksEnding = Game->SawLastScenes();
		// The first lies here from the beginning, each of the others once the one before it has been read through.
		while (Made->Lying < AtticBooks::Count && Game->Flags.test(GameFlag::BookLies + static_cast<std::size_t>(Made->Lying)))
		{
			++Made->Lying;
		}
		if (bOutOfBook && 0 <= Game->LastBook && Game->LastBook < AtticBooks::Endings)
		{
			Made->ComesOutOf = Game->LastBook;
		}
		Made->Shelved = static_cast<int32>(std::ranges::count_if(Game->Progress.TextFound, [](uint8 Standing) { return Standing != 0; }));
		Made->bSpeaks = Game->bCleared() || Game->bTough();
		return Made;
	}

	std::optional<FError> FRefinedStageScene::OpenAttic(const FGameFiles& Files, EPlatform Platform, bool bOutOfBook)
	{
		if (StageObjects)
		{
			LeaveStage();
		}
		LeaveAttic();
		LateBook.reset();
		if (auto Failed = BecomeAlice(Files, Platform)) { return Failed; }
		bFromBook = bOutOfBook;
		if (!Game->Flags.test(GameFlag::BookPickedUp) && Files.HasEnglishVoices())
		{
			AskVoices();
			return std::nullopt;
		}
		return EnterAttic(Files, Platform);
	}

	std::optional<FError> FRefinedStageScene::BecomeAlice(const FGameFiles& Files, EPlatform Platform)
	{
		FPlayerRecord Had;
		Had.Progress = Game->Progress;
		Round.Difficulty = Game->Difficulty;
		if (auto Failed = ChangeCharacter(Files, Platform, PlayerCharacter::Alice, Had)) { return Failed; }
		Story = FStory(PlayerCharacter::Alice, 0, {});
		StageObjects->Settings().StageLevel = Story.Chapter();
		RoundMemory = {};
		RoundMemory.Progress.Flags = Game->StageFlags;
		RoundMemory.Progress.PrefixFlags = Game->Flags;
		RoundMemory.Grades = Game->Grades;
		return std::nullopt;
	}

	void FRefinedStageScene::AskVoices()
	{
		FStageScreens& Screens = StageObjects->Objects().Screens;
		Screens.Fade = {};
		Screens.Message.Show(VoicesLine::Told);
		bVoicesChosen = false;
		Away = EAway::Voices;
		++EntryCount;
	}

	std::optional<FError> FRefinedStageScene::GoOnFromVoices(const FGameFiles& Files, EPlatform Platform)
	{
		FStageScreens& Screens = StageObjects->Objects().Screens;
		if (Screens.Choice != nullptr)
		{
			if (const std::optional<std::size_t> Taken = Screens.Choice->Answer())
			{
				const bool bEnglish = *Taken == 0;
				StageObjects->Settings().Options.bEnglishVoices = bEnglish;
				Screens.Choice.reset();
				Screens.Message.Show(bEnglish ? VoicesLine::EnglishSet : VoicesLine::JapaneseSet);
				bVoicesChosen = true;
			}
			return std::nullopt;
		}
		if (!Screens.Message.Gone())
		{
			return std::nullopt;
		}
		if (bVoicesChosen)
		{
			return EnterAttic(Files, Platform);
		}
		const std::vector<FChoiceDialog::FLine> Lines{{VoicesLine::English, VoicesLine::EnglishHelp},
			{VoicesLine::Japanese, VoicesLine::JapaneseHelp}};
		Screens.Choice = std::make_unique<FChoiceDialog>(Lines, false, Screens.InterfaceAnimations());
		return std::nullopt;
	}

	std::optional<FError> FRefinedStageScene::EnterAttic(const FGameFiles& Files, EPlatform Platform)
	{
		Visit.reset();
		Entered.reset();
		Round.Number = AtticRound;
		Round.bFlag1 = false;
		if (auto Failed = ReadRound(Files, Platform, RoundFile(Round.Character, Round.Number))) { return Failed; }
		Attic = MakeAttic(bFromBook);
		StageObjects->Objects().Attic = Attic.get();
		Away = EAway::No;
		FGoing Going;
		Going.bNewRound = Going.bGivenBack = Going.bLessonKept = true;
		return ComeTo(Files, Platform, Going);
	}

	std::optional<FError> FRefinedStageScene::ShowSign(const FGameFiles& Files)
	{
		const auto Sprites = Animations.Load(Files, "GUI/REHD_Logo.mbs");
		if (!Sprites) { return Sprites.Error(); }
		const auto Picture = ScenePictures.Load(Files, "GUI/HD_Logo.ftx");
		if (!Picture) { return Picture.Error(); }
		Passing = std::make_unique<Presentation::FPassingPicture>(Presentation::FSpriteSheet{*Sprites, *Picture, Heard()}, 0);
		// It fades away over her attic, which stands in full light behind it.
		StageObjects->Objects().Screens.Fade = {};
		bSignShown = true;
		Away = EAway::Sign;
		return std::nullopt;
	}

	void FRefinedStageScene::GoOnFromSign()
	{
		if (Passing->IsOver())
		{
			Passing.reset();
			Away = EAway::No;
			return;
		}
		const FLogicalInputs& Inputs = StageObjects->Heard();
		if (Inputs.Pressed(ELogicalInput::CrossButton) || Inputs.Pressed(ELogicalInput::MenuEquip))
		{
			constexpr float Hurried = 4.0f;
			Passing->Hurry(Hurried);
		}
	}

	void FRefinedStageScene::LeaveAttic()
	{
		if (Attic == nullptr)
		{
			return;
		}
		// What has been seen and picked up there is the game's.
		Game->Flags = RoundMemory.Progress.PrefixFlags;
		StageObjects->Objects().Attic = nullptr;
		Attic.reset();
	}
}
