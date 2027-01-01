#include "Shell/ProgramSettings.h"

#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Play/PlayersProfile.h"
#include "PsypherLog.h"

namespace
{
	/** A name and what is kept under it, each pair a line. */
	TArray<FString> LinesOf(const FString& File)
	{
		TArray<FString> Lines;
		if (FPaths::FileExists(File)) { FFileHelper::LoadFileToStringArray(Lines, *File); }
		return Lines;
	}

	FString StartOf(const FString& Name) { return Name + TEXT("="); }
}

FString ProgramSettings::PlayersFile() { return FPaths::Combine(PlayersProfile(), TEXT("Program.ini")); }

FString ProgramSettings::Read(const FString& Name, const FString& File)
{
	const FString Start = StartOf(Name);
	for (const FString& Line : LinesOf(File))
	{
		if (Line.StartsWith(Start, ESearchCase::CaseSensitive)) { return Line.RightChop(Start.Len()); }
	}
	return FString();
}

void ProgramSettings::Keep(const FString& Name, const FString& Value, const FString& File)
{
	const FString Start = StartOf(Name);
	TArray<FString> Lines = LinesOf(File);
	Lines.RemoveAll([&Start](const FString& Line) { return Line.StartsWith(Start, ESearchCase::CaseSensitive); });
	Lines.Add(Start + Value);
	if (!FFileHelper::SaveStringArrayToFile(Lines, *File, FFileHelper::EEncodingOptions::ForceUTF8))
	{
		UE_LOG(LogPsypher, Warning, TEXT("%s was not kept: %s cannot be written"), *Name, *File);
	}
}
