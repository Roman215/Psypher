#include "Games/Mods.h"
#include "Formats/ZipArchive.h"

#include "Formats/BlockPixels.h"
#include "Formats/Cri/HcaHeader.h"
#include "Formats/MessageText.h"
#include "Formats/Png.h"
#include "Foundation/WholeFiles.h"
#include "Games/GameExport.h"
#include "Games/GameFiles.h"
#include "Games/PlayersMods.h"
#include "Games/SceneResources.h"
#include "Simulation/PortOptions.h"
#include "Sound/Cri/AtomExLibrary.h"
#include "Sound/Cri/AtomRack.h"
#include "Support/GameFiles.h"
#include "Support/SoundBanks.h"
#include "Support/TitleWalk.h"

#include <catch_amalgamated.hpp>

#include <chrono>
#include <map>
#include <thread>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	std::vector<uint8> BytesOf(std::string_view Text) { return {Text.begin(), Text.end()}; }

	std::string TextOf(const FByteSourcePtr& Source)
	{
		if (Source == nullptr) { return "(none)"; }
		const auto Bytes = ReadBytes(*Source, 0, Source->Size());
		return Bytes ? std::string(Bytes->begin(), Bytes->end()) : "(unreadable)";
	}

	void Put(const std::filesystem::path& Path, std::span<const uint8> Bytes) { REQUIRE_FALSE(ReplaceWholeFile(Path, Bytes)); }
	void Put(const std::filesystem::path& Path, std::string_view Text) { Put(Path, BytesOf(Text)); }

	std::size_t FilesIn(const std::filesystem::path& Folder)
	{
		std::size_t Count = 0;
		for (const auto& Each : std::filesystem::recursive_directory_iterator(Folder)) { Count += Each.is_regular_file() ? 1 : 0; }
		return Count;
	}
}

TEST_CASE("Mods are folders and zip files; of their files the first by name counts, and what is meant for this release and language", "[Games][Mods]")
{
	const FSavesFolder Folder("Mods");
	CHECK(FindMods(Folder.Path).empty());
	Put(Folder.Path / "b second" / "Sound" / "bgm.acb", "second's");
	Put(Folder.Path / "b second" / "GUI" / "Only.ftx", "only here");
	Put(Folder.Path / "A first" / "sound" / "BGM.ACB", "first's");
	Put(Folder.Path / "A first" / "PS3" / "Text.txt", "for the PS3");
	Put(Folder.Path / "A first" / "Text.txt", "for all");
	Put(Folder.Path / "A first" / "French" / "Text.txt", "for French");
	Put(Folder.Path / "A first" / "PS4" / "French" / "Text.txt", "for the PS4's French");
	Put(Folder.Path / "A first" / "GUI" / "Set.ftx" / "3 a name.png", "third");
	Put(Folder.Path / "A first" / "GUI" / "Set.ftx" / "12.PNG", "twelfth");
	Put(Folder.Path / "A first" / "GUI" / "Set.ftx" / "remarks.txt", "no part");
	Put(Folder.Path / "b second" / "GUI" / "Set.ftx" / "3.png", "another third");
	Put(Folder.Path / "b second" / "GUI" / "Set.ftx" / "4.png", "fourth");
	Put(Folder.Path / "readme.txt", "no mod");
	const std::vector<FMod> Mods = FindMods(Folder.Path);
	REQUIRE(Mods.size() == 2);
	CHECK(Mods[0].Name == "A first");
	CHECK(Mods[1].Name == "b second");

	const auto Files = FModFiles::Open(Mods, EReleaseId::PlayStation4Europe, ELanguage::English);
	CHECK(TextOf(Files->Find("Sound/bgm.acb")) == "first's");
	CHECK(TextOf(Files->Find("/gui\\ONLY.FTX")) == "only here");
	CHECK(Files->Find("Sound/event.acb") == nullptr);
	CHECK(TextOf(Files->Find("text.TXT")) == "for all");
	std::map<uint32, std::string> Parts;
	for (const auto& [Number, File] : Files->PartsOf("GUI/set.ftx", ".png")) { Parts[Number] = TextOf(File); }
	CHECK(Parts == std::map<uint32, std::string>{{3, "third"}, {4, "fourth"}, {12, "twelfth"}});
	CHECK(TextOf(FModFiles::Open(Mods, EReleaseId::PlayStation4Europe, ELanguage::French)->Find("Text.txt")) == "for the PS4's French");
	CHECK(TextOf(FModFiles::Open(Mods, EReleaseId::PlayStation3America, ELanguage::English)->Find("Text.txt")) == "for the PS3");
	CHECK(TextOf(FModFiles::Open(std::span(Mods).last(1), EReleaseId::PlayStation4Europe, ELanguage::English)->Find("Sound/bgm.acb")) == "second's");

	// One that cannot be read is told of and left out.
	Put(Folder.Path / "c broken.zip", "no zip file at all, only called one");
	std::vector<std::string> Told;
	const std::vector<FMod> Three = FindMods(Folder.Path);
	REQUIRE(Three.size() == 3);
	CHECK(Three[2].Name == "c broken");
	(void)FModFiles::Open(Three, EReleaseId::PlayStation4Europe, ELanguage::English, [&Told](const std::string& What) { Told.push_back(What); });
	REQUIRE(Told.size() == 1);
	CHECK(Told[0].starts_with("c broken: "));
}

TEST_CASE("What a mod holds takes the place of the game's: a whole file, a picture of any size, lines of a sheet", "[Games][GameData][Mods]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("ModsInGame");
	const std::filesystem::path Mod = Folder.Path / "Mine";
	const std::vector<uint8> Pixels(std::size_t{6} * 2 * 4, uint8{0x40});
	Put(Mod / "GUI" / "HD_Interface.ftx" / "0.png", WritePng(6, 2, Pixels));
	Put(Mod / "GUI" / "HD_Interface.ftx" / "99.png", WritePng(6, 2, Pixels));
	Put(Mod / "msgsheet" / "SystemMsg.fms" / "text.txt", "[1]\nMine\nin two lines\n");
	Put(Mod / "SYSMSG.TXT" / "text.txt", "[2]\nClassic's\n");
	Put(Mod / "DbReg" / "DbReg.drg", "whole");
	Put(Mod / "New" / "file.bin", "added");
	std::vector<std::string> Told;
	const auto Mods = FModFiles::Open(FindMods(Folder.Path), Found.Release, ELanguage::English, [&Told](const std::string& What) { Told.push_back(What); });
	auto Plain = FGameFiles::Open(Found, ELanguage::English), Changed = FGameFiles::Open(Found, ELanguage::English, Mods);
	REQUIRE(Plain);
	REQUIRE(Changed);
	REQUIRE_FALSE(Plain->BindMode(EArchiveSet::Refined));
	REQUIRE_FALSE(Changed->BindMode(EArchiveSet::Refined));

	FScenePictures Pictures;
	const auto Set = Pictures.Load(*Changed, "GUI/HD_Interface.ftx");
	REQUIRE(Set);
	const auto Before = Plain->ReadPictures("GUI/HD_Interface.ftx");
	REQUIRE(Before);
	const FTexture& Drawn = Pictures.Sets[*Set][0];
	CHECK(Drawn.Width == Before->front().Width);
	CHECK(Drawn.Height == Before->front().Height);
	REQUIRE(Drawn.Instead);
	CHECK(Drawn.Instead->Width == 6);
	CHECK(Drawn.Instead->Levels[0] == Pixels);
	CHECK_FALSE(Before->front().Instead);
	REQUIRE(Told.size() == 1);
	CHECK(Told[0].find("99.png") != std::string::npos);

	const auto Was = Plain->ReadMessages("msgsheet/SystemMsg.fms"), Is = Changed->ReadMessages("msgsheet/SystemMsg.fms");
	REQUIRE(Was);
	REQUIRE(Is);
	REQUIRE(Was->size() == Is->size());
	CHECK((*Is)[0] == (*Was)[0]);
	CHECK((*Is)[1] == "Mine\nin two lines");
	CHECK((*Is)[2] == (*Was)[2]);
	const auto Whole = Changed->Read("DbReg/DbReg.drg");
	REQUIRE(Whole);
	CHECK(*Whole == BytesOf("whole"));
	CHECK(Changed->Has("new/FILE.bin"));
	CHECK_FALSE(Plain->Has("new/FILE.bin"));

	// Classic's files beside them have the same mods.
	const auto Classic = Changed->OfMode(EArchiveSet::Classic);
	REQUIRE(Classic);
	const auto Lines = Classic->ReadMessages("SYSMSG.TXT");
	REQUIRE(Lines);
	CHECK((*Lines)[2] == "Classic's");
}

TEST_CASE("A mod's recording is heard in the place of a bank's wave, as long as it is", "[Games][GameData][Sound][Mods]")
{
	using namespace Cri;
	const FFoundRelease Found = RequireSoundRelease();
	const FSavesFolder Folder("ModsHeard");
	constexpr uint32 Cue = 3;
	const FTestBank Bank = OpenTestBank(Found, "bgm");
	std::size_t Place = 0;
	{
		const FAtomExCueSheet Sheet(Bank.Sheet, Bank.Stream);
		const std::vector<std::size_t> Waves = Sheet.CueWaveforms(Cue);
		REQUIRE_FALSE(Waves.empty());
		Place = Waves.front();
		CHECK(Sheet.CueWaveform(Cue) == &Bank.Sheet.Waveforms()[Place]);
	}
	// A steady push of a quarter to the left and none to the right, a tenth of a second long, which goes round and round.
	FWaveFile Steady{2, 48000, {}, {}};
	for (int32 Frame = 0; Frame < 4800; ++Frame)
	{
		Steady.Samples.push_back(8192);
		Steady.Samples.push_back(0);
	}
	Put(Folder.Path / "Mine" / "Sound" / "bgm.acb" / (std::to_string(Place) + " my own.wav"), WriteWaveFile(Steady));
	const auto Mods = FModFiles::Open(FindMods(Folder.Path), Found.Release, ELanguage::English);
	auto Files = FGameFiles::Open(Found, ELanguage::English, Mods);
	REQUIRE(Files);

	FAtomExCueSheet Sheet(Bank.Sheet, Bank.Stream);
	auto Recordings = Files->Recordings("Sound/bgm.acb");
	REQUIRE(Recordings.size() == 1);
	REQUIRE(Recordings[0].first == Place);
	Sheet.Replace(Place, std::move(Recordings[0].second));
	const FWaveform& Waveform = Bank.Sheet.Waveforms()[Place];
	CHECK(Sheet.Length(Waveform) == std::pair{uint32{4800}, uint32{48000}});
	REQUIRE(Sheet.ReplacedWave(Waveform));
	CHECK(FHcaHeader::Parse(*Sheet.ReplacedWave(Waveform))->Loops());

	const auto Bytes = Files->Read("Sound/os_sound.acf");
	REQUIRE(Bytes);
	auto Configuration = FSoundConfiguration::Parse(*Bytes);
	REQUIRE(Configuration);
	FAtomRack Rack(AtomSpeakers, 48000, 8);
	FAtomExLibrary Library(Rack, *Configuration, "FX_NONE");
	FAtomExPlayer& Player = Library.CreatePlayer();
	Player.SetVoicePool(FAtomExLibrary::StereoStreamPool);
	Player.SetCue(Sheet, Cue);
	Player.SetVolume(1.0f);
	(void)Player.Start();
	float Left = 0.0f, Right = 0.0f, Least = 1.0f;
	const auto Hear = [&]
	{
		Left = Right = 0.0f;
		Least = 1.0f;
		for (int32 Call = 0; Call < 60; ++Call)
		{
			Library.Run(864, [&](uint32 Frames, std::span<float* const> Speakers)
			{
				for (uint32 Frame = 0; Frame < Frames; ++Frame)
				{
					Left = std::max(Left, Speakers[0][Frame]);
					Right = std::max(Right, std::abs(Speakers[1][Frame]));
					if (30 <= Call) { Least = std::min(Least, Speakers[0][Frame]); }
				}
			});
		}
	};
	Hear();
	INFO(Left << " " << Right << " " << Least);
	CHECK(0.05f < Left);
	CHECK(Right < 0.001f);
	// Past its end, and past the loop many times, it is as loud as ever.
	CHECK(Left * 0.99f < Least);

	// One that is no recording leaves the game's own. It may be saved over the one that plays, which goes on.
	Put(Folder.Path / "Mine" / "Sound" / "bgm.acb" / (std::to_string(Place) + " my own.wav"), "no recording");
	Hear();
	CHECK(0.05f < Least);
	FAtomExCueSheet Again(Bank.Sheet, Bank.Stream);
	for (auto& [Number, Recording] : Files->Recordings("Sound/bgm.acb")) { Again.Replace(Number, std::move(Recording)); }
	CHECK(Again.Length(Waveform) == std::pair{Waveform.Samples, uint32{Waveform.Rate}});
	CHECK_FALSE(Again.ReplacedWave(Waveform));
}

TEST_CASE("What is exported is laid out as a mod has it, and as a mod gives the game back", "[Games][GameData][Mods]")
{
	const EReleaseId Id = GENERATE(EReleaseId::PlayStation4Europe, EReleaseId::PlayStation3America, EReleaseId::PlayStation4America);
	PSYPHER_REQUIRE_RELEASE(Found, Id);
	const FSavesFolder Folder("ModsExport" + std::string(FolderOf(Id)));
	const std::filesystem::path Out = Folder.Path / std::string(FolderOf(Id));

	const auto Texts = ExportGame(Found, EExport::Texts, Folder.Path, {});
	INFO((Texts ? std::string() : Texts.Error().Message));
	REQUIRE(Texts);
	CHECK(100 < Texts->Written);
	CHECK(Texts->Kept == 0);
	CHECK(FilesIn(Folder.Path) == Texts->Written);
	const auto Again = ExportGame(Found, EExport::Texts, Folder.Path, {});
	REQUIRE(Again);
	CHECK(Again->Written == 0);
	CHECK(Again->Kept == Texts->Written);

	// A few of the pictures and waves, then no more.
	for (const EExport What : {EExport::Pictures, EExport::Music, EExport::Sounds, EExport::Files})
	{
		std::size_t Whole = 0;
		const auto Some = ExportGame(Found, What, Folder.Path, [&Whole](std::size_t Done, std::size_t All)
		{
			Whole = All;
			return Done < 12;
		});
		INFO(static_cast<int32>(What) << (Some ? std::string() : Some.Error().Message));
		REQUIRE(Some);
		// A file may hold several pictures; the texts are there already.
		CHECK(12 <= Some->Written + Some->Kept);
		CHECK(0 < Some->Written);
		CHECK(40 < Whole);
	}
	// A sheet whole, beside the folder its text lies in.
	const std::filesystem::path Sheet = Folder.Path / "Files" / std::string(FolderOf(Id)) / "msgsheet" / "SystemMsg.fms";
	REQUIRE(ExportGame(Found, EExport::Files, Folder.Path, [&Sheet](std::size_t, std::size_t) { return !std::filesystem::exists(Sheet); }));
	CHECK(std::filesystem::is_regular_file(Sheet));

	// Every sheet's text read back over other lines gives the game's own, in each language; and so does a picture.
	for (const ELanguage Language : ReleaseLanguages(Id))
	{
		auto Files = FGameFiles::Open(Found, Language);
		REQUIRE(Files);
		REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
		const auto Classic = Files->OfMode(EArchiveSet::Classic);
		REQUIRE(Classic);
		using FSheet = std::pair<const FGameFiles*, std::string>;
		for (const auto& [In, Path] : {FSheet{&*Files, "msgsheet/SystemMsg.fms"}, FSheet{&*Files, "msgsheet/ItemList.fms"}, FSheet{&*Classic, "SYSMSG.TXT"}})
		{
			const auto Lines = In->ReadMessages(Path);
			REQUIRE(Lines);
			std::filesystem::path Written = Language == ELanguage::English ? Out : Out / std::string(FolderOf(Language));
			bool bThere = false;
			for (const auto& Each : std::filesystem::recursive_directory_iterator(Written))
			{
				const std::string Name = FoldedPath(Each.path().lexically_relative(Written).generic_string());
				if (Name != FoldedPath(Path + "/text.txt")) { continue; }
				bThere = true;
				const auto Source = OpenFileSource(Each.path());
				REQUIRE(Source);
				std::vector<std::string> Read(Lines->size(), "another");
				REQUIRE_FALSE(ReadMessageText(TextOf(*Source), Read));
				CHECK(Read == *Lines);
			}
			INFO(Path);
			CHECK(bThere);
		}
	}
	bool bCompared = false;
	const auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	for (const EArchiveSet Mode : {EArchiveSet::Refined, EArchiveSet::Classic})
	{
		const auto Of = Files->OfMode(Mode);
		REQUIRE(Of);
		for (const auto& Each : std::filesystem::recursive_directory_iterator(Out))
		{
			if (Each.path().extension() != ".png") { continue; }
			const std::string Game = Each.path().parent_path().lexically_relative(Out).generic_string();
			if (!Of->Has(Game)) { continue; }
			const auto Own = Of->ReadPictures(Game);
			REQUIRE(Own);
			const auto Source = OpenFileSource(Each.path());
			REQUIRE(Source);
			const auto Picture = ReadPng(*ReadBytes(**Source, 0, (*Source)->Size()));
			REQUIRE(Picture);
			CHECK(Picture->Levels[0] == PlainPixels((*Own)[static_cast<std::size_t>(std::stoi(Each.path().stem().string()))]));
			bCompared = true;
		}
	}
	CHECK(bCompared);
}

TEST_CASE("The player's mods are found, switched and exported beside the game", "[Games][GameData][Mods]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("ModsPlayers");
	Put(Folder.Path / "Mods" / "One" / "New" / "one.txt", "1");
	Put(Folder.Path / "Mods" / "Two" / "New" / "two.txt", "2");
	FPlayersMods Mods(Folder.Path / "Mods", Folder.Path / "Exports");
	CHECK_FALSE(Mods.Export(EExport::Texts));
	FPortOptions Options;
	Options.ModsOff = {"Two", "one that is gone"};
	const auto Open = Mods.Open(Found, ELanguage::English, Options);
	REQUIRE(Open);
	CHECK(Open->Has("new/one.txt"));
	CHECK_FALSE(Open->Has("new/two.txt"));
	CHECK(Mods.Names() == std::vector<std::string>{"One", "Two"});
	CHECK_FALSE(Mods.Changes(Options));
	Options.ModsOff.clear();
	CHECK(Mods.Changes(Options));
	Options.ModsOff = {"Two", "One"};
	CHECK(Mods.Changes(Options));
	CHECK(Mods.Open(Found, ELanguage::English, Options) == nullptr);
	CHECK_FALSE(Mods.Changes(Options));

	// A file of one that is on changed, once it was looked for; of one that is off it does not matter.
	Options.ModsOff = {"Two"};
	REQUIRE(Mods.Open(Found, ELanguage::English, Options));
	Put(Folder.Path / "Mods" / "Two" / "New" / "more.txt", "3");
	Mods.Look();
	CHECK_FALSE(Mods.Changes(Options));
	Put(Folder.Path / "Mods" / "One" / "New" / "one.txt", "another");
	CHECK_FALSE(Mods.Changes(Options));
	Mods.Look();
	CHECK(Mods.Changes(Options));

	// One the player has picked is put among them whole, by a name a file can have, and another of its name takes its place.
	const auto Zipped = [](std::string_view Bytes) { return MakeHeldSource(WriteZip(std::vector{FZippedFile{"New/three.txt", std::vector<uint8>(Bytes.begin(), Bytes.end())}})); };
	CHECK(Mods.Add({"Three: \"3\".ZIP", Zipped("3")}) == EAddedMod::Done);
	CHECK(Mods.Add({"Three_ _3_.zip", Zipped("three")}) == EAddedMod::Done);
	CHECK(Mods.Add({"Four", MakeHeldSource({1, 2, 3})}) == EAddedMod::NoMod);
	CHECK(Mods.Add({"Five", nullptr}) == EAddedMod::NoMod);
	CHECK(Mods.Names() == std::vector<std::string>{"One", "Three_ _3_", "Two"});
	CHECK(Mods.Open(Found, ELanguage::English, Options)->Has("new/three.txt"));
	CHECK(Mods.Delete("Three_ _3_"));
	CHECK(Mods.Delete("no such mod"));
	CHECK(Mods.Names() == std::vector<std::string>{"One", "Two"});

	using EStage = FExportState::EStage;
	CHECK(Mods.State(EExport::Files) == FExportState{});
	REQUIRE(Mods.Export(EExport::Files));
	CHECK_FALSE(Mods.Export(EExport::Texts));
	while (!std::filesystem::exists(Folder.Path / "Exports")) { std::this_thread::sleep_for(std::chrono::milliseconds(5)); }
	CHECK(Mods.State(EExport::Files).Stage == EStage::Runs);
	Mods.StopExport();
	CHECK(Mods.State(EExport::Files).Stage == EStage::Idle);
	REQUIRE(Mods.Export(EExport::Texts));
	while (Mods.State(EExport::Texts).Stage == EStage::Runs) { std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
	CHECK(Mods.State(EExport::Texts) == FExportState{EStage::Done, 100});
	CHECK(100 < FilesIn(Folder.Path / "Exports"));
}
