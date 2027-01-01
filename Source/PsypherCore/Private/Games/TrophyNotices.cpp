#include "Games/TrophyNotices.h"

#include "Games/SceneResources.h"
#include "Sound/TrophyChime.h"
#include "Text/PortLines.h"

namespace Psypher
{
	using namespace Presentation;

	std::shared_ptr<const PlayStation3::FSystemSound> FTrophyNotices::PutUp(std::span<const FTrophy> Trophies, ETrophyStyle Style,
		FScenePictures& Pictures, const FInterfaceArtwork& Artwork)
	{
		const int32 Next = Waiting.front();
		Waiting.pop_front();
		if (static_cast<int32>(Trophies.size()) <= Next) { return nullptr; }
		const FTrophy& Trophy = Trophies[static_cast<std::size_t>(Next)];
		Wears = Style == ETrophyStyle::PlayStation3 ? Own : nullptr;
		auto Made = FTrophyNotice::PicturesOf(Trophy, Wears.get());
		if (!Made) { return nullptr; }
		Drawn = Pictures.Put("(a trophy's notice)", std::move(*Made));
		Number = Next;
		Notice = std::make_unique<FTrophyNotice>(Trophy, Drawn, Wears.get(), Artwork);
		return Wears != nullptr ? std::shared_ptr<const PlayStation3::FSystemSound>{Wears, &Wears->Chime} : PlainTrophyChime();
	}

	std::shared_ptr<const PlayStation3::FSystemSound> FTrophyNotices::PutUpAchievement(const std::string& Title, const FTexture* Badge,
		FScenePictures& Pictures, const FInterfaceArtwork& Artwork)
	{
		std::optional<uint32> Picture;
		std::array<float, 2> Texels{};
		if (Badge != nullptr)
		{
			Picture = Pictures.Put("(an achievement's notice)", {*Badge});
			Texels = {static_cast<float>(Badge->Width), static_cast<float>(Badge->Height)};
		}
		Notice = std::make_unique<FTrophyNotice>(PortLine::AchievementUnlocked, Title, Picture, Texels, Artwork);
		return PlainTrophyChime();
	}

	void FTrophyNotices::MakeAnew(std::span<const FTrophy> Trophies, const FInterfaceArtwork& Artwork)
	{
		if (Notice == nullptr || !Number) { return; }
		Notice = std::make_unique<FTrophyNotice>(Trophies[static_cast<std::size_t>(*Number)], Drawn, Wears.get(), Artwork, Notice->Stood());
	}

	void FTrophyNotices::Show(FDisplayFrame& Over, const FInterfaceArtwork* Artwork)
	{
		const bool bTells = Line.Told() && Artwork != nullptr;
		if (Notice == nullptr && !bTells) { return; }
		List.Screen = Over.Screen();
		FTrophyNotice::SetUpView(List);
		if (Notice != nullptr) { Notice->Draw(List); }
		if (bTells)
		{
			Line.Draw(List, *Artwork, Notice != nullptr);
			Line.Step();
		}
		Over.TakeView(List.FinishFrame(), FTrophyNotice::View);
		if (Notice == nullptr) { return; }
		Notice->Step();
		if (!Notice->IsOver()) { return; }
		Notice.reset();
		Number.reset();
	}
}
