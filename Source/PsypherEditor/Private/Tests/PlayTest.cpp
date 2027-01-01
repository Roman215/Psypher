#include "DummyViewport.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Games/ClassicGame.h"
#include "Games/RefinedStageScene.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Play/PlaySubsystem.h"
#include "Presentation/PsypherViewportClient.h"
#include "RenderingThread.h"
#include "SilentDevice.h"
#include "Simulation/Player/RefinedPlayer.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** A window that is never shown, drawn into a texture. */
	class FHiddenWindow final : public FDummyViewport
	{
	public:
		FHiddenWindow(UGameViewportClient* Drawn, FIntPoint Size)
		{
			SetViewportClient(Drawn);
			SetInitialSize(Size);
			BeginInitResource(this);
		}

		virtual ~FHiddenWindow() override
		{
			BeginReleaseResource(this);
			FlushRenderingCommands();
		}
	};

	/** The game in such a window, its keys pressed by the test. */
	class FPlayedWindow
	{
	public:
		explicit FPlayedWindow(FIntPoint Size)
			: Game(NewObject<UGameInstance>(GEngine))
		{
			Game->InitializeStandalone();
			World = Game->GetWorld();
			Client = NewObject<UPsypherViewportClient>(GEngine);
			Client->Init(*Game->GetWorldContext(), Game, false);
			// The window brings the world the machine's own device, whatever it is asked.
			Device = MakeUnique<FSilentDevice>(*World);
			Window = MakeUnique<FHiddenWindow>(Client, Size);
			Play = Game->GetSubsystem<UPlaySubsystem>();
			IFileManager::Get().DeleteDirectory(*SavesFolder(), false, true);
			Play->KeepSavesIn(SavesFolder());
		}

		~FPlayedWindow()
		{
			Window.Reset();
			Game->Shutdown();
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
			IFileManager::Get().DeleteDirectory(*SavesFolder(), false, true);
		}

		/** No games of the player's are touched. */
		static FString SavesFolder() { return FPaths::ConvertRelativePathToFull(FPaths::ProjectIntermediateDir() / TEXT("PlayedSaves")); }

		void Press(const FKey& Key) { Client->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.0f)); }
		void Release(const FKey& Key) { Client->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.0f)); }
		void Push(const FKey& Axis, float Value) { Client->InputAxis(FInputKeyEventArgs::CreateSimulated(Axis, IE_Axis, Value)); }

		void Pass(double Seconds)
		{
			constexpr double Frame = 1.0 / 120.0;
			for (double Passed = 0.0; Passed < Seconds; Passed += Frame)
			{
				Play->Advance(Frame);
			}
		}

		/** A key pressed and let go, again and again, until something has come. */
		bool Tap(const FKey& Key, TFunctionRef<bool()> Come, double Most)
		{
			constexpr double Held = 0.1, Between = 0.5;
			for (double Passed = 0.0; Passed < Most && !Come(); Passed += Held + Between)
			{
				Press(Key);
				Pass(Held);
				Release(Key);
				Pass(Between);
			}
			return Come();
		}

		TArray<FColor> Draw()
		{
			Window->Draw(false);
			FlushRenderingCommands();
			TArray<FColor> Pixels;
			Window->ReadPixels(Pixels);
			return Pixels;
		}

		const Psypher::FRefinedStageScene& Stage() const { return *Play->Playing()->Refined(); }
		const Psypher::FStageScreens& Screens() const { return Stage().Objects()->Objects().Screens; }
		float Across() const { return Stage().Player()->Body.Motion.Position[0]; }

		UGameInstance* Game;
		UWorld* World = nullptr;
		TUniquePtr<FSilentDevice> Device;
		UPsypherViewportClient* Client = nullptr;
		TUniquePtr<FHiddenWindow> Window;
		UPlaySubsystem* Play = nullptr;
	};

	int32 LitIn(const TArray<FColor>& Pixels, int32 From, int32 To)
	{
		int32 Lit = 0;
		for (int32 Index = From; Index < To; ++Index)
		{
			Lit += Pixels[Index].R + Pixels[Index].G + Pixels[Index].B > 0 ? 1 : 0;
		}
		return Lit;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayTest, "Psypher.Play.KeysPlayTheGameFromItsTitle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayTest::RunTest(const FString&)
{
	// Less wide than the game's screen: black above and below it.
	const FIntPoint Size(800, 600);
	FPlayedWindow Played(Size);
	if (!Played.Play->Begin())
	{
		AddWarning(FString::Printf(TEXT("No release to play in %s"), *UPlaySubsystem::GamesFolder()));
		return Played.Play->Problem().IsEmpty();
	}
	Played.Pass(1.0);
	const auto Chooses = [&Played] { return Played.Screens().Title != nullptr && !Played.Screens().Title->Items().empty(); };
	if (!TestTrue(TEXT("Enter goes on from the title's picture to its menu"), Played.Tap(EKeys::Enter, Chooses, 10.0)))
	{
		return false;
	}
	const std::size_t First = Played.Screens().Title->Choice();
	const auto Below = [&Played, First] { return First < Played.Screens().Title->Choice(); };
	TestTrue(TEXT("The down key goes down it"), Played.Tap(EKeys::Down, Below, 2.0));
	TestTrue(TEXT("The pad's directions go back"), Played.Tap(EKeys::Gamepad_DPad_Up, [&Below] { return !Below(); }, 2.0));
	const auto InAttic = [&Played] { return !Played.Stage().IsAway() && Played.Stage().Objects()->Objects().Attic != nullptr; };
	if (!TestTrue(TEXT("A new game comes to the attic"), Played.Tap(EKeys::Gamepad_FaceButton_Bottom, InAttic, 90.0)))
	{
		return false;
	}
	Played.Pass(6.0);

	const float Start = Played.Across();
	Played.Press(EKeys::D);
	Played.Pass(1.0);
	Played.Release(EKeys::D);
	Played.Pass(0.5);
	const float Along = Played.Across();
	TestTrue(TEXT("The right key walks her to the right"), Start + 100.0f < Along);

	Played.Push(EKeys::Gamepad_LeftX, -1.0f);
	Played.Pass(0.5);
	Played.Client->LostFocus(Played.Window.Get());
	// She slides to a standstill.
	Played.Pass(1.0);
	const float Stopped = Played.Across();
	TestTrue(TEXT("The stick walks her to the left"), Stopped < Along - 50.0f);
	Played.Pass(0.5);
	TestTrue(TEXT("The window's focus lost, she stands"), FMath::Abs(Played.Across() - Stopped) < 1.0f);

	const TArray<FColor> Pixels = Played.Draw();
	if (TestEqual(TEXT("The window is drawn"), Pixels.Num(), Size.X * Size.Y))
	{
		const int32 Edge = (Size.Y - Size.X * 9 / 16) / 2, Half = Size.Y / 2;
		TestEqual(TEXT("Nothing is drawn past the game's screen"), LitIn(Pixels, 0, Edge * Size.X), 0);
		TestTrue(TEXT("The stage is drawn in it"), LitIn(Pixels, Half * Size.X, (Half + 10) * Size.X) > 5 * Size.X);
	}

	// Behind another window the game stands still, unless the player has it go on.
	const auto WalksOn = [&Played]
	{
		const float From = Played.Across();
		Played.Press(EKeys::D);
		Played.Pass(0.5);
		Played.Release(EKeys::D);
		return From + 10.0f < Played.Across();
	};
	const auto TimePlayed = [&Played] { return Played.Stage().PlayedGame()->Frames; };
	Played.Play->SetInBackground(true);
	const auto Before = TimePlayed();
	TestFalse(TEXT("Behind another window she stands"), WalksOn());
	Played.Pass(5.0);
	TestTrue(TEXT("and no time is counted as played"), TimePlayed() == Before);
	Played.Play->SetInBackground(false);
	Played.Pass(0.5);
	TestTrue(TEXT("In front again, only the time since is"), Before < TimePlayed() && TimePlayed() <= Before + 31);
	TestTrue(TEXT("and she goes on"), WalksOn());

	// Both shoulders, select and start go back to the title from where she is.
	for (const FKey& Key : {EKeys::Gamepad_LeftShoulder, EKeys::Gamepad_RightShoulder, EKeys::Gamepad_Special_Left, EKeys::Gamepad_Special_Right})
	{
		Played.Press(Key);
	}
	Played.Pass(0.1);
	TestTrue(TEXT("The reset's buttons go back to the title"), Played.Play->IsPlaying() && Played.Stage().PlayedGame() == nullptr);
	TestTrue(TEXT("which takes the keys again"), Played.Tap(EKeys::Enter, Chooses, 10.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayClassicTest, "Psypher.Play.ClassicIsPlayedFromTheTitleAndLeftForIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayClassicTest::RunTest(const FString&)
{
	using EItem = Psypher::Presentation::FClassicTitle::EItem;
	const FIntPoint Size(1280, 720);
	FPlayedWindow Played(Size);
	if (!Played.Play->Begin())
	{
		AddWarning(FString::Printf(TEXT("No release to play in %s"), *UPlaySubsystem::GamesFolder()));
		return Played.Play->Problem().IsEmpty();
	}
	Played.Pass(1.0);
	const auto Refined = [&Played] { return Played.Play->Playing()->Refined(); };
	const auto Classic = [&Played] { return Played.Play->Playing()->Classic(); };
	const auto Chooses = [&] { return Refined() != nullptr && Played.Screens().Title != nullptr && !Played.Screens().Title->Items().empty(); };
	if (!TestTrue(TEXT("Refined's title comes to its menu"), Played.Tap(EKeys::Enter, Chooses, 10.0)))
	{
		return false;
	}
	const auto OnClassic = [&Played]
	{
		const Psypher::FTitleScreen& Title = *Played.Screens().Title;
		return Title.Items()[Title.Choice()] == Psypher::ETitleItem::Classic;
	};
	TestTrue(TEXT("Its Classic item is gone down to"), Played.Tap(EKeys::Down, OnClassic, 6.0));
	if (!TestTrue(TEXT("and the Classic game comes"), Played.Tap(EKeys::Gamepad_FaceButton_Bottom, [&] { return Classic() != nullptr; }, 20.0)))
	{
		return false;
	}
	const auto MayChoose = [&] { return Classic() != nullptr && Classic()->Title() != nullptr && Classic()->Title()->CanChoose(); };
	TestTrue(TEXT("Its title comes to its menu"), Played.Tap(EKeys::Enter, MayChoose, 20.0));
	const TArray<FColor> Pixels = Played.Draw();
	TestTrue(TEXT("which is drawn"), Pixels.Num() == Size.X * Size.Y && LitIn(Pixels, 0, Pixels.Num()) > Pixels.Num() / 4);
	const auto InRoom = [&] { return Classic()->Title() == nullptr; };
	TestTrue(TEXT("A new game is begun there"), Played.Tap(EKeys::Gamepad_FaceButton_Bottom, InRoom, 20.0));
	Played.Pass(3.0);

	for (const FKey& Key : {EKeys::Gamepad_LeftShoulder, EKeys::Gamepad_RightShoulder, EKeys::Gamepad_Special_Left, EKeys::Gamepad_Special_Right})
	{
		Played.Press(Key);
	}
	Played.Pass(0.1);
	for (const FKey& Key : {EKeys::Gamepad_LeftShoulder, EKeys::Gamepad_RightShoulder, EKeys::Gamepad_Special_Left, EKeys::Gamepad_Special_Right})
	{
		Played.Release(Key);
	}
	TestTrue(TEXT("The reset's buttons go back to its own title"), Classic() != nullptr && Classic()->Title() != nullptr);
	TestTrue(TEXT("which takes the keys again"), Played.Tap(EKeys::Enter, MayChoose, 20.0));
	TestTrue(TEXT("The other game's item is gone down to"), Played.Tap(EKeys::Down, [&] { return Classic()->Title()->Chosen() == EItem::Modes; }, 6.0));
	TestTrue(TEXT("and leads back to Refined's title"), Played.Tap(EKeys::Gamepad_FaceButton_Bottom, [&] { return Refined() != nullptr; }, 20.0));
	TestTrue(TEXT("which takes the keys as before"), Played.Tap(EKeys::Enter, Chooses, 10.0));
	return true;
}

#endif
