#include "Formats/Fmbs.h"
#include "Games/RefinedSpriteResource.h"
#include "Simulation/Objects/Attic.h"
#include "Support/SpriteAnimationDigest.h"
#include "Support/TitleWalk.h"

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	constexpr EReleaseId America = EReleaseId::PlayStation4America;

	FGameFiles Bound(const FFoundRelease& Release, EArchiveSet Mode)
	{
		TResult<FGameFiles> Files = FGameFiles::Open(Release, ELanguage::English);
		REQUIRE(Files);
		REQUIRE_FALSE(Files->BindMode(Mode));
		return std::move(*Files);
	}
}

TEST_CASE("The American PS4 release is found with its update and its own letters, in English alone", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, America);
	CHECK(ReleasePlatform(America) == EPlatform::PlayStation4);
	CHECK(ReleaseName(America) == "PlayStation 4 (Americas)");
	CHECK(FoundLanguages(Release) == std::vector{ELanguage::English});
	const bool bUpdated = FindArchive(Release, EArchiveSet::Refined, ELanguage::English, 1) != nullptr;
	CHECK(Release.Archives.size() == (bUpdated ? 4u : 3u));
	CHECK(Release.Trophies != nullptr);
	CHECK(Release.Letters.Width() == 0.9f);
	CHECK(Release.Letters.TrimsCells());
	CHECK(FindNamed(std::vector{Release}, "ps4us") != nullptr);
	CHECK(LanguageToPlay(Release, ELanguage::French, "de") == ELanguage::English);
	CHECK(WaysOf(Release).LessonBerserk == ELessonBerserk::Slowed);
	// Read from its program: cross takes in it, and circle cancels.
	CHECK(WaysOf(Release).bCrossTakes);
	CHECK(OriginalBelialScoreTime(America) == EBelialScoreTime::TwoMinutes);
	CHECK(Bound(Release, EArchiveSet::Refined).HasEnglishVoices());
}

TEST_CASE("The American PS4 release says and shows what the PS3's does, by the same numbers", "[Games][Text][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, America);
	PSYPHER_REQUIRE_RELEASE(Other, EReleaseId::PlayStation3America);
	for (const auto& [Mode, Sheets, Sprites] : {
		std::tuple{EArchiveSet::Refined, std::vector{"msgsheet/SystemMsg.fms", "msgsheet/ItemList.fms"}, std::vector{"GUI/REHD_Interface.mbs", "GUI/REHD_Title.mbs"}},
		std::tuple{EArchiveSet::Classic, std::vector{"SysMsg.txt"}, std::vector{"Interface.mbs", "Title.mbs"}}})
	{
		const FGameFiles Own = Bound(Release, Mode), Theirs = Bound(Other, Mode);
		for (const char* const Sheet : Sheets)
		{
			CAPTURE(Sheet);
			const auto Lines = Own.ReadMessages(Sheet);
			REQUIRE(Lines);
			CHECK(*Lines == *Theirs.ReadMessages(Sheet));
		}
		for (const char* const Sprite : Sprites)
		{
			CAPTURE(Sprite);
			const auto Digest = [Sprite](const FGameFiles& Files)
			{
				const auto Bytes = Files.Read(Sprite);
				REQUIRE(Bytes);
				const auto Set = ReadFmbs(*Bytes);
				REQUIRE(Set);
				return SpriteAnimationDigest(*Set);
			};
			CHECK(Digest(Own) == Digest(Theirs));
		}
	}
	// The buttons in its lines are the PS4's, the two signs behind them stand where this sheet has them.
	const auto Icons = Release.Letters.Classic().Icons, Sheets = Other.Letters.Classic().Icons, Buttons = FLettering(EReleaseId::PlayStation4Europe).Classic().Icons;
	REQUIRE(Icons.size() == Buttons.size());
	for (std::size_t Icon = 0; Icon < Icons.size(); ++Icon)
	{
		CAPTURE(Icon);
		const bool bSign = Icon == 38 || Icon == 44;
		CHECK(Icons[Icon].Animation == (bSign ? Sheets : Buttons)[Icon].Animation);
		CHECK(Icons[Icon].Width == Buttons[Icon].Width);
	}
}

TEST_CASE("A new game begins from the American PS4 release", "[Games][GameData][Title]")
{
	PSYPHER_REQUIRE_RELEASE(Found, America);
	const FSavesFolder Folder("AmericanTitle");
	FGameSaves Saves(Folder.Path);
	FRoundWalk Walk = AtTitle(Found, Saves);
	ToMenu(Walk);
	Take(Walk, ETitleItem::NewGame);
	REQUIRE(Walk.Until([&] { return Walk.Objects().Attic != nullptr || Walk.Screens().Message.Waits(); }, 200));
	CHECK(Walk.Screens().ManualPages == 45);
}
