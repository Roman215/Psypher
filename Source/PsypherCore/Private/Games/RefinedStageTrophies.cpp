#include "Games/RefinedStageScene.h"

#include <algorithm>

namespace Psypher
{
	void FRefinedStageScene::TakeTrophies()
	{
		if (const Simulation::FClassicWorld* const Told = StoryPlay ? StoryPlay->World() : nullptr; Told != nullptr && Told->bGivesCoin) { StoryAsks.GiveCoin(); }
		FTrophySet Asked = StoryAsks.Take();
		if (StageObjects)
		{
			Asked |= StageObjects->Objects().Trophies.Take();
		}
		if (Saves != nullptr)
		{
			Notices.Tell(Saves->EarnTrophies(Asked, EArchiveSet::Refined));
		}
	}

	void FRefinedStageScene::ReadTrophies(const FGameFiles& Files)
	{
		if (!Trophies)
		{
			auto Read = Files.ReadTrophies();
			Trophies = Read ? std::move(*Read) : std::vector<FTrophy>();
		}
	}

	void FRefinedStageScene::FollowTrophies()
	{
		StageObjects->Objects().Screens.bTrophyDress = Notices.HasDress();
		const FTrophiesScreen* const Screen = StageObjects->Objects().Screens.Trophies.get();
		if (Screen == nullptr)
		{
			TrophyPictured.reset();
			return;
		}
		const FTrophyRecord& Record = Saves->Trophies();
		if (Record.Count() != TrophiesListed)
		{
			// The interface holds where the lines lie: each is written over in its place.
			TrophiesListed = Record.Count();
			std::ranges::move(LinesOfTrophies(*Trophies, Record, StageObjects->Artwork().Language), TrophyLines.begin());
		}
		const std::optional<int32> Chosen = Screen->Trophy();
		const bool bEarned = Chosen && Record.When(*Chosen);
		const FTrophy* const Trophy = Chosen ? &(*Trophies)[static_cast<std::size_t>(*Chosen)] : nullptr;
		if (Trophy == nullptr || (Trophy->bHidden && !bEarned))
		{
			StageObjects->ShowTrophy(std::nullopt, false);
			TrophyPictured.reset();
			return;
		}
		if (TrophyPictured != Chosen)
		{
			TrophyPictured = Chosen;
			std::optional<uint32> Picture;
			if (auto Pictures = Presentation::FTrophyNotice::PicturesOf(*Trophy, nullptr))
			{
				Picture = ScenePictures.Put("(the trophy chosen)", std::move(*Pictures));
			}
			StageObjects->ShowTrophy(Picture, bEarned);
		}
	}

	void FRefinedStageScene::TellTrophies(const FGameFiles& Files)
	{
		if (!Notices.IsDue() || !StageObjects)
		{
			return;
		}
		ReadTrophies(Files);
		const auto Chime = Notices.PutUp(*Trophies, Round.Options.Port.TrophyStyle, ScenePictures, StageObjects->Artwork());
		if (Chime != nullptr && bHeard)
		{
			Sound->Ring(Chime);
		}
	}
}
