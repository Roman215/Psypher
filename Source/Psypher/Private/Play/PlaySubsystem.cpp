#include "Play/PlaySubsystem.h"

#include "AudioDevice.h"
#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Games/GameLauncher.h"
#include "HAL/PlatformMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#include "Play/EngineWebPages.h"
#include "Play/PlayersProfile.h"
#include "Play/StageSoundWave.h"
#include "PsypherLog.h"
#include "Shell/ProgramSettings.h"
#include "Stats/Stats.h"
#include "UnrealClient.h"

#include <filesystem>

namespace
{
	/** The name the games' folder the player has chosen is kept under. */
	constexpr const TCHAR* FolderSetting = TEXT("GamesFolder");

	/** A folder of the player's. */
	FString PlayersFolder(const TCHAR* Name)
	{
		// A packaged game's root holds its executable; the project's folder lies a level below it.
		const FString Beside = FPlatformProperties::RequiresCookedData() ? FPaths::RootDir() : FPaths::ProjectDir();
		return FPaths::ConvertRelativePathToFull(FPaths::Combine(Beside, Name));
	}
}

FString UPlaySubsystem::GamesFolder()
{
	const FString Chosen = ProgramSettings::Read(FolderSetting);
	return Chosen.IsEmpty() ? PlayersFolder(TEXT("Games")) : Chosen;
}

FString UPlaySubsystem::ModsFolder() { return PlayersFolder(TEXT("Mods")); }

FString UPlaySubsystem::ExportsFolder() { return PlayersFolder(TEXT("Exports")); }

FString UPlaySubsystem::SavesFolder() { return FPaths::Combine(PlayersProfile(), TEXT("SaveGames")); }

void UPlaySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Saves = SavesFolder();
	if (FApp::IsGame() && FSlateApplication::IsInitialized())
	{
		PlayWindow = MakeUnique<FPlayWindow>(*GetGameInstance());
		FSlateApplication::Get().OnApplicationActivationStateChanged().AddWeakLambda(this, [this](bool bActive) { SetInBackground(!bActive); });
	}
}

bool UPlaySubsystem::Begin()
{
	if (Game == nullptr)
	{
		const auto PathOf = [](const FString& Folder) { return std::filesystem::path(*Folder); };
		Game = std::make_unique<Psypher::FGamePlay>(
			Psypher::FPlayersFolders{PathOf(GamesFolder()), PathOf(ModsFolder()), PathOf(ExportsFolder()), PathOf(Saves)}, *this);
		Game->SetInBackground(bInBackground);
	}
	return Game->Begin();
}

bool UPlaySubsystem::PlayFrom(const FString& Folder)
{
	UE_LOG(LogPsypher, Display, TEXT("The games' folder chosen: %s"), *Folder);
	ProgramSettings::Keep(FolderSetting, Folder);
	Game.reset();
	return Begin();
}

FString UPlaySubsystem::Problem() const { return Game != nullptr ? FString(UTF8_TO_TCHAR(Game->Problem().c_str())) : FString(); }

FString UPlaySubsystem::Notice() const { return Game != nullptr ? FString(UTF8_TO_TCHAR(Game->Notice().c_str())) : FString(); }

Psypher::IPictureShelf& UPlaySubsystem::NewShelf()
{
	Textures = MakeShared<FGameTextures, ESPMode::ThreadSafe>();
	return *Textures;
}

void UPlaySubsystem::Hear(std::shared_ptr<Psypher::FSoundQueue> Sound)
{
	if (Output)
	{
		Output->Stop();
		Output = nullptr;
	}
	const UWorld* World = GetGameInstance()->GetWorld();
	if (Sound == nullptr || World == nullptr || !World->GetAudioDevice().IsValid())
	{
		return;
	}
	UStageSoundWave* Wave = NewObject<UStageSoundWave>(this);
	Wave->SetQueue(MoveTemp(Sound));
	Output = UGameplayStatics::CreateSound2D(GetGameInstance(), Wave, 1.0f, 1.0f, 0.0f, nullptr, true, false);
	if (Output)
	{
		Output->Play();
	}
}

Psypher::IWebPages* UPlaySubsystem::Web()
{
	// Nothing is asked where nobody attends, nor from the editor.
	if (!WebPages.IsValid() && FApp::IsGame() && !FApp::IsUnattended())
	{
		WebPages = MakeUnique<FEngineWebPages>();
	}
	return WebPages.Get();
}

bool UPlaySubsystem::IsKeptUpToDate() const { return !FPlatformMisc::GetEnvironmentVariable(ANSI_TO_TCHAR(Psypher::LauncherVariable)).IsEmpty(); }

std::string UPlaySubsystem::Version() const { return TCHAR_TO_UTF8(*ProjectVersion()); }

void UPlaySubsystem::Quit() { UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false); }

std::string UPlaySubsystem::ComputersLanguage() const { return TCHAR_TO_UTF8(*FPlatformMisc::GetDefaultLanguage()); }

void UPlaySubsystem::Tell(ETold What, const std::string& Line)
{
	const FString Words = UTF8_TO_TCHAR(Line.c_str());
	switch (What)
	{
	case ETold::Note: UE_LOG(LogPsypher, Display, TEXT("%s"), *Words); break;
	case ETold::Warning: UE_LOG(LogPsypher, Warning, TEXT("%s"), *Words); break;
	case ETold::Trouble: UE_LOG(LogPsypher, Error, TEXT("%s"), *Words); break;
	}
}

void UPlaySubsystem::ShakePad(uint8 Strength)
{
	APlayerController* Player = GetGameInstance()->GetFirstLocalPlayerController();
	if (Player == nullptr || Strength == Shaking)
	{
		return;
	}
	const auto Action = Strength == 0 ? EDynamicForceFeedbackAction::Stop : EDynamicForceFeedbackAction::Start;
	ShakingNumber = Player->PlayDynamicForceFeedback(static_cast<float>(Strength) / 255.0f, -1.0f, true, false, false, false, Action, ShakingNumber);
	Shaking = Strength;
}

void UPlaySubsystem::Tick(float DeltaTime)
{
	Advance(DeltaTime);
	const Psypher::FGameRun* Run = Playing();
	Counter.Pass(DeltaTime, PlayWindow.IsValid() && Run != nullptr && Run->Options().Port.bFrameCounter, GetGameInstance()->GetGameViewportClient());
	ShakePad(Game->Shakes());
}

void UPlaySubsystem::SetInBackground(bool bBehind)
{
	bInBackground = bBehind;
	if (Game != nullptr)
	{
		Game->SetInBackground(bBehind);
	}
}

void UPlaySubsystem::Advance(double Seconds)
{
	if (const Psypher::FGameRun* Run = Playing(); Run != nullptr && FApp::IsGame())
	{
		const float Behind = Run->Options().Port.bSoundInBackground ? 1.0f : 0.0f;
		if (FApp::GetUnfocusedVolumeMultiplier() != Behind)
		{
			FApp::SetUnfocusedVolumeMultiplier(Behind);
		}
	}
	float Shape = 0.0f;
	if (const UGameViewportClient* View = GetGameInstance()->GetGameViewportClient(); View != nullptr && View->Viewport != nullptr)
	{
		if (const FIntPoint Size = View->Viewport->GetSizeXY(); 0 < Size.X && 0 < Size.Y)
		{
			Shape = static_cast<float>(Size.X) / static_cast<float>(Size.Y);
		}
	}
	PadKeys.LookForPads();
	Game->Advance(Seconds, PadKeys, Shape);
}

void UPlaySubsystem::Deinitialize()
{
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().OnApplicationActivationStateChanged().RemoveAll(this);
	}
	ShakePad(0);
	Counter.Hide();
	Game.reset();
	WebPages.Reset();
	Super::Deinitialize();
}

ETickableTickType UPlaySubsystem::GetTickableTickType() const
{
	return HasAnyFlags(RF_ClassDefaultObject) ? ETickableTickType::Never : ETickableTickType::Conditional;
}

TStatId UPlaySubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UPlaySubsystem, STATGROUP_Tickables);
}
