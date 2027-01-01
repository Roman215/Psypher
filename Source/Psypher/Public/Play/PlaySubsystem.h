#pragma once

#include "CoreMinimal.h"
#include "Games/GamePlay.h"
#include "Games/WebPages.h"
#include "Input/PadKeys.h"
#include "Input/PlayersTyping.h"
#include "Play/FrameCounter.h"
#include "Play/PlayWindow.h"
#include "Rendering/GameTextures.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"

#include "PlaySubsystem.generated.h"

class UAudioComponent;

/** The game being played from the player's own copy, as the engine runs it: advanced every frame, its keys, its sound, its pictures and its
 * window. */
UCLASS()
class PSYPHER_API UPlaySubsystem final : public UGameInstanceSubsystem, public FTickableGameObject, public Psypher::IGameProgram
{
	GENERATED_BODY()

public:
	/** Where the player has their games: beside the packaged game, or in the project's folder, until they choose another. */
	static FString GamesFolder();
	/** The one they choose is played from, now and from the next start on. */
	bool PlayFrom(const FString& Folder);
	/** Where they put their mods, and where what mods are made from is written: beside the games. */
	static FString ModsFolder();
	static FString ExportsFolder();
	/** Where the saved games and the options lie: with what else is kept for the player. */
	static FString SavesFolder();

	/** Looks through the Games folder and begins to play; false when no release is there, or none that plays. */
	bool Begin();
	/** The saved games lie in another folder: told before it begins. */
	void KeepSavesIn(const FString& Folder) { Saves = Folder; }
	bool IsPlaying() const { return Game != nullptr && Game->IsPlaying(); }
	/** Null while no game is played. */
	const Psypher::FGameRun* Playing() const { return Game != nullptr ? Game->Playing() : nullptr; }
	/** What it draws with: kept alive by whoever still draws it. */
	TSharedRef<const FGameTextures, ESPMode::ThreadSafe> Pictures() const { return Textures; }
	/** Why a release that is there does not play (empty: none is there). */
	FString Problem() const;
	/** What the player is told while no game is played. */
	FString Notice() const;

	/** The keys and the pad's buttons, as the window hears them. */
	FPadKeys& Keys() { return PadKeys; }
	/** The text a menu asks for, which the keyboard types while it does (else: null). */
	Psypher::FPlayersTyping* TextAsked() { return Typed.IsAsked() ? &Typed : nullptr; }

	void Advance(double Seconds);
	/** Another window has come in front of the game's, or the game's has come back. */
	void SetInBackground(bool bBehind);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override { return IsPlaying(); }
	virtual ETickableTickType GetTickableTickType() const override;
	virtual UWorld* GetTickableGameObjectWorld() const override { return GetWorld(); }
	virtual TStatId GetStatId() const override;

private:
	virtual Psypher::IPictureShelf& NewShelf() override;
	/** Unheard where there is no sound device. */
	virtual void Hear(std::shared_ptr<Psypher::FSoundQueue> Sound) override;
	virtual Psypher::IGameWindow* Window() override { return PlayWindow.Get(); }
	virtual Psypher::IWebPages* Web() override;
	virtual bool IsKeptUpToDate() const override;
	virtual Psypher::IGameTyping* Typing() override { return &Typed; }
	virtual std::string Version() const override;
	virtual void Quit() override;
	virtual std::string ComputersLanguage() const override;
	virtual void Tell(ETold What, const std::string& Line) override;

	/** The pad's large motor turns as the game has it (of 255), through the engine. */
	void ShakePad(uint8 Strength);

	FPadKeys PadKeys;
	Psypher::FPlayersTyping Typed;
	/** In the editor the window is the editor's: null. */
	TUniquePtr<FPlayWindow> PlayWindow;
	FFrameCounter Counter;
	TSharedRef<FGameTextures, ESPMode::ThreadSafe> Textures = MakeShared<FGameTextures, ESPMode::ThreadSafe>();
	FString Saves;
	/** The game asks on it, and goes first. */
	TUniquePtr<Psypher::IWebPages> WebPages;
	std::unique_ptr<Psypher::FGamePlay> Game;
	bool bInBackground = false;
	/** How the pad shakes now, and the engine's number for that. */
	uint8 Shaking = 0;
	uint64 ShakingNumber = 0;
	UPROPERTY()
	TObjectPtr<UAudioComponent> Output;
};
