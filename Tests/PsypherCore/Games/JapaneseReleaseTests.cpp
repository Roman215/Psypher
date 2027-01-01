#include "Formats/RefinedParameters.h"
#include "Foundation/LittleEndian.h"
#include "Games/ProgramLetters.h"
#include "Games/ReleaseSheets.h"
#include "Platforms/PlayStation4/Package.h"
#include "Simulation/Interface/SettingsScreen.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/Attic.h"
#include "Support/TitleWalk.h"
#include "Text/PortLines.h"

#include <bit>
#include <set>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	constexpr EReleaseId Europe = EReleaseId::PlayStation4Europe, Japan = EReleaseId::PlayStation4Japan;

	bool Alike(const FGlyphTable& Left, const FGlyphTable& Right)
	{
		const auto Grid = [](const FGlyphTable& Of) { return std::array{Of.CellWidth, Of.CellHeight, Of.PadAcross, Of.PadDown, Of.Columns, Of.Rows}; };
		if (Grid(Left) != Grid(Right)) { return false; }
		for (uint32 Character = 0; Character < 0x10000; ++Character)
		{
			const FGlyph* const One = Left.Find(static_cast<uint16>(Character));
			const FGlyph* const Other = Right.Find(static_cast<uint16>(Character));
			if ((One == nullptr) != (Other == nullptr)) { return false; }
			if (One != nullptr && std::tuple(One->Cell, One->Width, One->Offset, One->Rise) != std::tuple(Other->Cell, Other->Width, Other->Offset, Other->Rise))
			{
				return false;
			}
		}
		return true;
	}

	/** The package a release's own archives, or its update's, lie in; empty when they lie in a folder. */
	std::filesystem::path PackageOf(const FFoundRelease& Release, uint8 Update)
	{
		const auto Found = std::ranges::find_if(Release.Archives, [Update](const FFoundArchive& Each) { return Each.Role.Update == Update; });
		return Found != Release.Archives.end() && !Found->PathInPackage.empty() ? Found->Path : std::filesystem::path();
	}

	/** The Japanese game without its update: its package alone in a folder of the test's own. */
	struct FFirstGame
	{
		std::filesystem::path Path = std::filesystem::path(PSYPHER_GAMES_DIR).parent_path() / "out" / "PsypherTests-FirstJapanese";
		std::optional<FFoundRelease> Release;

		FFirstGame()
		{
			PSYPHER_REQUIRE_RELEASE(Whole, Japan);
			const std::filesystem::path Package = PackageOf(Whole, 0);
			if (Package.empty()) { SkipTest("the Japanese release is not in its package"); }
			std::filesystem::remove_all(Path);
			std::filesystem::create_directories(Path);
			LinkFile(Package, Path / "Game.pkg");
			Release = FindTestRelease(Japan, Path);
			REQUIRE(Release);
		}
		~FFirstGame()
		{
			Release.reset();
			std::error_code Ignored;
			std::filesystem::remove_all(Path, Ignored);
		}
	};

	/** The characters of a text in UTF-8, none past three bytes. */
	std::vector<uint16> Characters(std::string_view Words)
	{
		std::vector<uint16> Out;
		for (const char Each : Words)
		{
			const auto Byte = static_cast<uint8>(Each);
			if (Byte < 0x80) { Out.push_back(Byte); }
			else if (Byte < 0xC0) { Out.back() = static_cast<uint16>(Out.back() << 6 | (Byte & 0x3F)); }
			else { Out.push_back(Byte < 0xE0 ? Byte & 0x1F : Byte & 0x0F); }
		}
		return Out;
	}

	FGameFiles Bound(const FFoundRelease& Release, EArchiveSet Mode)
	{
		TResult<FGameFiles> Files = FGameFiles::Open(Release, FirstLanguage(Release.Release));
		REQUIRE(Files);
		REQUIRE_FALSE(Files->BindMode(Mode));
		return std::move(*Files);
	}
}

TEST_CASE("The letters a PS4 program is read for are those the port knows of it", "[Games][Text][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, Europe);
	const FLettering Known(Europe);
	int32 Programs = 0;
	for (const uint8 Update : {uint8{0}, uint8{1}})
	{
		const std::filesystem::path Path = PackageOf(Release, Update);
		if (Path.empty()) { continue; }
		const auto Package = PlayStation4::FPackage::Open(Path);
		REQUIRE(Package);
		const auto* const File = Package->Find("eboot.bin");
		REQUIRE(File != nullptr);
		const FByteSourcePtr Source = Package->OpenFile(*File);
		const auto Bytes = ReadBytes(*Source, 0, Source->Size());
		REQUIRE(Bytes);
		const TResult<FLettering> Read = ReadProgramLetters(*Bytes, Europe);
		INFO((Read ? "" : Read.Error().Message));
		REQUIRE(Read);
		CHECK(ProgramTakesByCross(*Bytes) == Release.bCrossTakes);
		for (const EGameFont Font : {EGameFont::A, EGameFont::B, EGameFont::C})
		{
			CAPTURE(static_cast<int32>(Font));
			CHECK(Alike(Read->Font(Font).Layout, Known.Font(Font).Layout));
			CHECK(Alike(Read->Font(Font).Drawing, Known.Font(Font).Drawing));
		}
		CHECK(Alike(Read->Names(), Known.Names()));
		CHECK(std::ranges::equal(Read->Classic().Icons, Known.Classic().Icons, [](const FClassicIcon& Left, const FClassicIcon& Right)
		{ return Left.Animation == Right.Animation && Left.Width == Right.Width; }));
		++Programs;
	}
	if (Programs == 0) { SkipTest("the European release is not in its packages"); }
	CHECK_FALSE(ReadProgramLetters(std::vector<uint8>(0x100), Europe));
	CHECK_FALSE(ProgramTakesByCross(std::vector<uint8>(0x100)));
	CHECK_FALSE(ProgramTakesByCross({}));
}

TEST_CASE("The Japanese release is found with its update and its own letters, and offered beside the others", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, Japan);
	CHECK(ReleasePlatform(Japan) == EPlatform::PlayStation4);
	CHECK(ReleaseName(Japan) == "PlayStation 4 (Japan)");
	CHECK(FoundLanguages(Release) == std::vector{ELanguage::Japanese});
	CHECK(FindArchive(Release, EArchiveSet::Shared, ELanguage::Japanese) != nullptr);
	CHECK(Release.Archives.size() == (FindArchive(Release, EArchiveSet::Refined, ELanguage::Japanese, 1) != nullptr ? 6u : 4u));
	CHECK(Release.Trophies != nullptr);
	CHECK(Release.Letters.Width() == 1.0f);
	CHECK_FALSE(Release.Letters.TrimsCells());
	CHECK_FALSE(Release.bCrossTakes);
	CHECK(FLettering(Europe).Width() == 0.9f);
	CHECK(LanguageToPlay(Release, ELanguage::French, "de") == ELanguage::Japanese);
	if (const auto Other = FindTestRelease(Europe))
	{
		CHECK(Other->Elsewhere == std::vector{ELanguage::Japanese});
		CHECK(Release.Elsewhere.size() == FoundLanguages(*Other).size());
	}
	Presentation::FInterfaceArtwork Artwork;
	Artwork.Language = ELanguage::Spanish;
	CHECK(Artwork.WordsPlace() == 4);
	Artwork.Language = ELanguage::Japanese;
	CHECK(Artwork.WordsPlace() == 0);
	const FGameFiles Files = Bound(Release, EArchiveSet::Refined);
	CHECK_FALSE(Files.HasEnglishVoices());
	CHECK(Files.Languages().Now == ELanguage::Japanese);
}

TEST_CASE("The copy with the language wanted is played, else the PS4's before the PS3's", "[Games]")
{
	const auto Made = [](EReleaseId Id)
	{
		FFoundRelease Release;
		Release.Release = Id;
		return Release;
	};
	const std::vector<FFoundRelease> All{Made(EReleaseId::PlayStation3America), Made(Europe), Made(Japan)};
	const auto Order = [&All](ELanguage Wanted)
	{
		std::vector<EReleaseId> Out;
		for (const FFoundRelease* const Each : OrderToPlay(All, Wanted)) { Out.push_back(Each->Release); }
		return Out;
	};
	CHECK(Order(ELanguage::English) == std::vector{Europe, EReleaseId::PlayStation3America, Japan});
	CHECK(Order(ELanguage::German) == std::vector{Europe, Japan, EReleaseId::PlayStation3America});
	CHECK(Order(ELanguage::Japanese) == std::vector{Japan, Europe, EReleaseId::PlayStation3America});
	CHECK(WantedLanguage({}, "ja-JP") == ELanguage::Japanese);
	CHECK(WantedLanguage({}, "pt_BR") == ELanguage::English);
	CHECK(WantedLanguage(ELanguage::Italian, "ja") == ELanguage::Italian);
	CHECK(FindNamed(All, "ps4jp")->Release == Japan);
	CHECK(FindNamed(All, "")->Release == EReleaseId::PlayStation3America);
	CHECK(FindNamed(All, "ps5") == nullptr);
}

TEST_CASE("The first Japanese sheets' lines are given their later numbers, none lost", "[Games][Text]")
{
	struct FSheet
	{
		std::string_view Path;
		std::size_t First, Later;
	};
	for (const FSheet& Sheet : {FSheet{"msgsheet/SystemMsg.fms", 1705, 1779}, FSheet{"msgsheet/ItemList.fms", 2566, 2620}, FSheet{"SysMsg.txt", 1941, 2186}})
	{
		CAPTURE(Sheet.Path);
		std::vector<std::string> Lines(Sheet.First);
		for (std::size_t Line = 0; Line < Lines.size(); ++Line) { Lines[Line] = std::to_string(Line); }
		const std::vector<std::string> Own = Lines;
		GiveLaterNumbers(Europe, Sheet.Path, Lines);
		CHECK(Lines == Own);
		GiveLaterNumbers(Japan, Sheet.Path, Lines);
		CHECK(Lines.size() == Sheet.Later);
		std::multiset<std::string> Kept(Lines.begin(), Lines.end());
		CHECK(Kept.erase("") == Sheet.Later - Sheet.First);
		CHECK(Kept == std::multiset<std::string>(Own.begin(), Own.end()));
		// Those of the update are numbered so already.
		const std::vector<std::string> Moved = Lines;
		GiveLaterNumbers(Japan, Sheet.Path, Lines);
		CHECK(Lines == Moved);
	}
}

TEST_CASE("The Japanese game says the same by the same numbers with its update and without", "[Games][Text][GameData]")
{
	const FFirstGame First;
	PSYPHER_REQUIRE_RELEASE(Whole, Japan);
	CHECK(First.Release->Archives.size() == 4);
	CHECK(First.Release->Letters.Width() == 1.0f);
	const bool bUpdated = FindArchive(Whole, EArchiveSet::Refined, ELanguage::Japanese, 1) != nullptr;
	const std::vector<std::string> Refined = *Bound(*First.Release, EArchiveSet::Refined).ReadMessages("msgsheet/SystemMsg.fms");
	CHECK(Refined.size() == 1779);
	// "Do you want to load this data?", and the last item's words after both gaps.
	CHECK(Refined[0x7E] == "\xE3\x82\xBB\xE3\x83\xBC\xE3\x83\x96\xE3\x83\x87\xE3\x83\xBC\xE3\x82\xBF\xE3\x82\x92\xE3\x83\xAD\xE3\x83\xBC\xE3\x83\x89\xE3\x81\x97\xE3\x81\xBE\xE3\x81\x99\xE3\x81\x8B\xEF\xBC\x9F");
	const std::vector<std::string> Classic = *Bound(*First.Release, EArchiveSet::Classic).ReadMessages("SysMsg.txt");
	CHECK(Classic.size() == 2186);
	// "Text Archive": Shift-JIS in the file, UTF-8 for all that draws it.
	CHECK(Classic[2].starts_with("\xE3\x83\x86\xE3\x82\xAD\xE3\x82\xB9\xE3\x83\x88\xE3\x82\xA2\xE3\x83\xBC\xE3\x82\xAB\xE3\x82\xA4\xE3\x83\x96"));
	if (!bUpdated) { return; }
	for (const auto& [Mode, Path] : {std::pair{EArchiveSet::Refined, "msgsheet/SystemMsg.fms"}, std::pair{EArchiveSet::Refined, "msgsheet/ItemList.fms"},
		std::pair{EArchiveSet::Classic, "SysMsg.txt"}})
	{
		const std::vector<std::string> Old = *Bound(*First.Release, Mode).ReadMessages(Path), New = *Bound(Whole, Mode).ReadMessages(Path);
		REQUIRE(Old.size() == New.size());
		int32 Same = 0, Others = 0;
		for (std::size_t Line = 0; Line < Old.size(); ++Line)
		{
			if (Old[Line].empty()) { continue; }
			(Old[Line] == New[Line] ? Same : Others) += 1;
		}
		CAPTURE(Path, Same, Others);
		// What the update words anew is little.
		CHECK(Others * 10 < Same);
	}
}

TEST_CASE("The Japanese game's tuning values stand where the later releases have them", "[Formats][RefinedParameters][GameData]")
{
	const FFirstGame First;
	PSYPHER_REQUIRE_RELEASE(Later, Europe);
	const auto Parameters = [](const FFoundRelease& Release)
	{
		const auto Bytes = Bound(Release, EArchiveSet::Refined).Read("DbReg/DbReg.drg");
		REQUIRE(Bytes);
		auto Read = ReadRefinedParameters(*Bytes, EPlatform::PlayStation4);
		INFO((Read ? "" : Read.Error().Message));
		REQUIRE(Read);
		REQUIRE(Read->Values.size() == FRefinedParameters::Count);
		return std::move(*Read);
	};
	const FRefinedParameters Own = Parameters(Later), Old = Parameters(*First.Release);
	std::size_t Same = 0;
	for (std::size_t Index = 0; Index < FRefinedParameters::Count; ++Index) { Same += Own.Values[Index] == Old.Values[Index] ? 1 : 0; }
	CAPTURE(Same);
	CHECK(FRefinedParameters::Count - 200 < Same);
	if (const auto Whole = FindTestRelease(Japan); Whole && FindArchive(*Whole, EArchiveSet::Refined, ELanguage::Japanese, 1) != nullptr)
	{
		// With the update they are the later releases', but for those these alone have.
		const FRefinedParameters Updated = Parameters(*Whole);
		for (std::size_t Index = 0; Index < FRefinedParameters::Count; ++Index)
		{
			const bool bLacks = (122 <= Index && Index < 128) || (433 <= Index && Index < 435) || (5750 <= Index && Index < 5786) || 6654 <= Index;
			CAPTURE(Index);
			if (!bLacks) { CHECK(Updated.Values[Index] == Own.Values[Index]); }
		}
	}
}

TEST_CASE("The port's lines have only letters the Japanese game's fonts have", "[Games][Text][Options][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, Japan);
	for (int32 Line = PortLine::First; Line < PortLine::End; ++Line)
	{
		const std::string Words(PortLineIn(ELanguage::Japanese, Line));
		for (const uint16 Character : Characters(Words))
		{
			if (Character <= ' ') { continue; }
			for (const EGameFont Font : {EGameFont::A, EGameFont::B})
			{
				const FGlyph* const Letter = Release.Letters.Font(Font).Drawing.Find(Character);
				CAPTURE(Words, Character);
				CHECK((Letter != nullptr && Letter->Cell != 0));
			}
		}
	}
}

TEST_CASE("The Japanese game asks for no voices' language and offers none", "[Games][GameData][Title][Options]")
{
	PSYPHER_REQUIRE_RELEASE(Found, Japan);
	const FSavesFolder Folder("JapaneseVoices");
	FGameSaves Saves(Folder.Path);
	FRoundWalk Walk = AtTitle(Found, Saves, true, ELanguage::Japanese);
	ToMenu(Walk);
	Take(Walk, ETitleItem::Options);
	REQUIRE(Walk.Until([&] { return Walk.Screens().OptionsMenu.Running(); }, 200));
	Walk.Run(1, {ELogicalInput::MenuConfirm});
	REQUIRE(Walk.Until([&] { return Walk.Screens().Settings != nullptr && Walk.Screens().Settings->Running(); }, 120));
	const FSettingsScreen& Screen = *Walk.Screens().Settings;
	CHECK(Screen.ItemCount() == 10);
	for (int32 Place = 0; Place < Screen.ItemCount(); ++Place) { CHECK(Screen.Setting(Place) != ESetting::Language); }

	REQUIRE_FALSE(Walk.Scene->OpenTitle(*Walk.Files, Walk.Platform));
	ToMenu(Walk);
	Take(Walk, ETitleItem::NewGame);
	REQUIRE(Walk.Until([&] { return Walk.Objects().Attic != nullptr || Walk.Screens().Message.Waits(); }, 200));
	CHECK_FALSE(Walk.Screens().Message.Waits());
	CHECK(Walk.Player().Character == PlayerCharacter::Alice);
	REQUIRE(Walk.Until([&] { return !Walk.Scene->IsAway(); }, 400));
}
