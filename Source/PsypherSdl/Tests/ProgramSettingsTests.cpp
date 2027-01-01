#include "App/ProgramSettings.h"

#include <catch_amalgamated.hpp>

#include <filesystem>

using namespace Psypher;
using namespace Psypher::Sdl;

TEST_CASE("The program's settings come back as they were kept", "[Sdl]")
{
	FProgramSettings Settings;
	CHECK(FProgramSettings::FromText(Settings.Text()) == Settings);
	Settings.Mode = EWindowMode::Windowed;
	Settings.Size = {1600, 900};
	Settings.Display = 1;
	Settings.Pace.bVerticalSync = false;
	Settings.Pace.Most = 144;
	Settings.Pace.MostLines = 1080;
	Settings.GamesFolder = "D:\\Spiele = \xC3\x9C\xC3\xA4\\Odin";
	CHECK(FProgramSettings::FromText(Settings.Text()) == Settings);

	const std::filesystem::path Folder = std::filesystem::temp_directory_path() / "PsypherTests-ProgramSettings";
	std::filesystem::remove_all(Folder);
	CHECK(FProgramSettings::Read(Folder / "Program.txt") == FProgramSettings());
	Settings.Keep(Folder / "Program.txt");
	CHECK(FProgramSettings::Read(Folder / "Program.txt") == Settings);
	std::filesystem::remove_all(Folder);
}

TEST_CASE("What the settings' file says wrongly, or not at all, is as it is without one", "[Sdl]")
{
	const FProgramSettings Usual;
	CHECK(FProgramSettings::FromText("") == Usual);
	CHECK(FProgramSettings::FromText("nonsense\n=\n\n\r\nWindowMode\n") == Usual);
	CHECK(FProgramSettings::FromText("WindowWidth=wide\nWindowHeight=900\nDisplay=-1\nMostFrames=99999\n") == Usual);
	const FProgramSettings Edited = FProgramSettings::FromText("MostFrames=60\r\nWindowMode=Windowed\r\nWindowWidth=1280\r\nWindowHeight=720");
	CHECK(Edited.Pace.Most == 60);
	CHECK(Edited.Mode == EWindowMode::Windowed);
	CHECK(Edited.Size == FWindowSize{1280, 720});
}
