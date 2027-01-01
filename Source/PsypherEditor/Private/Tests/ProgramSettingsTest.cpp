#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Shell/ProgramSettings.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProgramSettingsTest, "Psypher.Shell.WhatTheProgramKeepsIsThereAtTheNextStart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FProgramSettingsTest::RunTest(const FString&)
{
	const FString File = FPaths::Combine(FPaths::AutomationTransientDir(), TEXT("Program settings"), TEXT("Program.ini"));
	IFileManager::Get().Delete(*File, false, true, true);
	TestEqual(TEXT("Nothing is kept at first"), ProgramSettings::Read(TEXT("GamesFolder"), File), FString());

	const FString Folder = TEXT("D:\\My games = \u738B; \\");
	ProgramSettings::Keep(TEXT("GraphicsApi"), TEXT("DirectX11"), File);
	ProgramSettings::Keep(TEXT("GamesFolder"), TEXT("C:/Before"), File);
	ProgramSettings::Keep(TEXT("GamesFolder"), Folder, File);
	TestEqual(TEXT("The folder as it was last chosen"), ProgramSettings::Read(TEXT("GamesFolder"), File), Folder);
	TestEqual(TEXT("What was kept beside it"), ProgramSettings::Read(TEXT("GraphicsApi"), File), FString(TEXT("DirectX11")));
	TestEqual(TEXT("A name is taken whole"), ProgramSettings::Read(TEXT("Games"), File), FString());
	return true;
}

#endif
