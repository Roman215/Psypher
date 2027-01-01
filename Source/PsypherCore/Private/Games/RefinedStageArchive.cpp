#include "Games/RefinedStageScene.h"

#include "Games/StaffRollLoad.h"

namespace Psypher
{
	namespace
	{
		/** Every scene is open, for trying things out. */
		constexpr std::size_t AllOpenParameter = 0x190E;
		/** What is heard fades as the staff roll is left. */
		constexpr int32 RollFades = 200;
	}

	void FRefinedStageScene::TellArchive()
	{
		for (std::size_t Book = 0; Book < Archive.Told.size(); ++Book)
		{
			Archive.Told[Book] = Game != nullptr ? Game->Books[Book].Story.Told : FStoryTold{};
		}
		if (!LateBook && static_cast<std::size_t>(Round.Character) < Archive.Told.size())
		{
			Archive.Told[static_cast<std::size_t>(Round.Character)] = Story.Told();
		}
		Archive.Flags = RoundMemory.Progress.PrefixFlags;
		Archive.bAllOpen = 0.0f < StageObjects->Objects().Parameters().Float(AllOpenParameter);
	}

	std::optional<FError> FRefinedStageScene::PlayArchived(const FGameFiles& Files)
	{
		const FArchiveCell& Cell = *Archive.Chosen();
		const FArchivedScene Scene{Cell.Book, Cell.Part, Archive.bToEnd};
		return PlayScript(Files, FArchivedScene::Script, {.Book = Cell.Book, .Archived = Scene},
			[this](const FGameFiles& In, EPlatform On) { return GoOnFromArchived(In, On); });
	}

	std::optional<FError> FRefinedStageScene::GoOnFromArchived(const FGameFiles& Files, EPlatform Platform)
	{
		if (Archive.bToEnd && Archive.GoOn())
		{
			return PlayArchived(Files);
		}
		Archive.bAsked = Archive.bToEnd = false;
		if (Attic != nullptr)
		{
			LeaveAttic();
			bFromBook = false;
			if (auto Failed = EnterAttic(Files, Platform)) { return Failed; }
			StageObjects->Objects().AskArchive(true);
			return std::nullopt;
		}
		// The stage again as it was, and the pause menu behind the dark, which opens the archive once more.
		RoundMemory = Entered->Memory;
		FGoing Going;
		Going.bRetry = true;
		Going.Door = CameBy;
		Going.Before = WentBy;
		Going.Stage = StageIndex;
		if (auto Failed = ComeTo(Files, Platform, Going)) { return Failed; }
		FRefinedObjects& Objects = StageObjects->Objects();
		Objects.Screens.Wipe.Clear();
		Objects.Screens.Fade.Cover();
		constexpr int32 OnScenes = 3;
		Objects.AskPause(OnScenes);
		return std::nullopt;
	}

	std::optional<FError> FRefinedStageScene::ReadArchivesRoll(const FGameFiles& Files)
	{
		FArchiveScreen* const Screen = StageObjects ? StageObjects->Objects().Screens.Archive.get() : nullptr;
		if (Screen == nullptr || !Screen->Rolls())
		{
			ArchivesRoll.reset();
			return std::nullopt;
		}
		if (!ArchivesRoll)
		{
			Presentation::FSceneCardView::SetUpView(List);
			auto Made = LoadStaffRoll(Files, ScenePictures, Animations, Sound.get(), true, true);
			if (!Made) { return Made.Error(); }
			ArchivesRoll.emplace(std::move(*Made));
		}
		else if (ArchivesRoll->End() != Presentation::FStaffRollView::EEnd::None)
		{
			Screen->EndRoll();
		}
		return std::nullopt;
	}

	void FRefinedStageScene::DrawArchivesRoll()
	{
		if (ArchivesRoll->Step(StageObjects->Heard().Pressed(ELogicalInput::Pause)) && Sound)
		{
			Sound->Owner().StopMusic(RollFades);
			Sound->Owner().StopVoice(RollFades);
		}
		ArchivesRoll->Draw(List);
		ArchivesRoll->Finish();
	}
}
