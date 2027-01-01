#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Games/RefinedStageScene.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Play/PlaySubsystem.h"
#include "Play/StageSoundWave.h"
#include "SilentDevice.h"
#include "Sound/SoundQueue.h"

#include <vector>

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** The game without its window, heard by a device that no speaker plays. */
	struct FHeardGame
	{
		FHeardGame()
			: Game(NewObject<UGameInstance>(GEngine)), World(Begin(*Game)), Device(*World),
			Play(Game->GetSubsystem<UPlaySubsystem>())
		{
			// None are there, and it keeps none.
			Play->KeepSavesIn(FPaths::ConvertRelativePathToFull(FPaths::ProjectIntermediateDir() / TEXT("HeardSaves")));
		}

		~FHeardGame()
		{
			Game->Shutdown();
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}

		UGameInstance* Game;
		UWorld* World;
		FSilentDevice Device;
		UPlaySubsystem* Play;

	private:
		static UWorld* Begin(UGameInstance& Game)
		{
			Game.InitializeStandalone();
			return Game.GetWorld();
		}
	};

	/** How far behind a stretch of sound lies what it is most alike, how alike they are and how loud it is beside that. */
	struct FMatch
	{
		int32 Lag = 0;
		float Likeness = 0.0f, Gain = 0.0f;
	};

	FMatch FindIn(const std::vector<float>& Mixed, const TArray<float>& Played, int32 From, int32 Stretch, int32 MostLag)
	{
		FMatch Best;
		for (int32 Lag = 0; Lag < MostLag; ++Lag)
		{
			double Both = 0.0, Ours = 0.0, Theirs = 0.0;
			for (int32 Sample = From * 2; Sample < (From + Stretch) * 2; ++Sample)
			{
				const double Heard = Played[Sample], Made = Mixed[Sample - Lag * 2];
				Both += Heard * Made;
				Ours += Heard * Heard;
				Theirs += Made * Made;
			}
			const double Likeness = Both / FMath::Sqrt(FMath::Max(Ours * Theirs, UE_DOUBLE_SMALL_NUMBER));
			if (Best.Likeness < Likeness)
			{
				Best = {Lag, static_cast<float>(Likeness), static_cast<float>(Both / Theirs)};
			}
		}
		return Best;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageSoundWaveTest, "Psypher.Play.TheWavePlaysTheStepsSoundInOrder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStageSoundWaveTest::RunTest(const FString&)
{
	constexpr int32 Lead = 1024, Chunk = UStageSoundWave::ChunkFrames, Fade = 128, Behind = 2;
	UStageSoundWave* Wave = NewObject<UStageSoundWave>();
	const auto Queue = std::make_shared<Psypher::FSoundQueue>(Lead);
	Wave->SetQueue(Queue);
	TestEqual(TEXT("Channels"), Wave->NumChannels, 2);
	TestEqual(TEXT("Sample rate"), static_cast<int32>(Wave->GetSampleRateForCurrentPlatform()),
		static_cast<int32>(Psypher::FRefinedStageScene::MixRate));

	std::vector<float> Counted;
	for (int32 Frame = 0; Frame < Lead * 2; ++Frame)
	{
		Counted.push_back(static_cast<float>(Frame) / 32767.0f);
		Counted.push_back(static_cast<float>(-Frame) / 32767.0f);
	}
	Queue->Put(Counted);
	TArray<uint8> Audio;
	for (int32 Frame = 0; Frame < Chunk * 3;)
	{
		TestEqual(TEXT("Samples made"), Wave->OnGeneratePCMAudio(Audio, Chunk * 2), Chunk * 2);
		const int16* Data = reinterpret_cast<const int16*>(Audio.GetData());
		for (int32 Index = 0; Index < Chunk; ++Index, ++Frame)
		{
			if (Fade <= Frame && (Data[Index * 2] != Frame - Behind || Data[Index * 2 + 1] != Behind - Frame))
			{
				AddError(FString::Printf(TEXT("Frame %d reads %d, %d"), Frame, Data[Index * 2], Data[Index * 2 + 1]));
				return false;
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageSoundTest, "Psypher.Play.TheGameIsHeard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStageSoundTest::RunTest(const FString&)
{
	FHeardGame Game;
	if (!Game.Play->Begin())
	{
		AddWarning(FString::Printf(TEXT("No release to play in %s"), *UPlaySubsystem::GamesFolder()));
		return Game.Play->Problem().IsEmpty();
	}
	if (!Game.Device.IsValid())
	{
		AddWarning(TEXT("The engine runs without sound"));
		return true;
	}
	constexpr double Frame = 1.0 / 60.0;
	constexpr int32 Frames = 600;
	Game.Device.Record(Frames * Frame);
	std::vector<float> Mixed;
	int32 Dry = 0;
	std::shared_ptr<const Psypher::Presentation::FFramePlan> Shown;
	for (int32 Passed = 0; Passed < Frames; ++Passed)
	{
		Game.Play->Advance(Frame);
		const Psypher::FGameRun& Run = *Game.Play->Playing();
		if (Run.Shown() != Shown)
		{
			Shown = Run.Shown();
			Mixed.insert(Mixed.end(), Run.Game().Mixed().begin(), Run.Game().Mixed().end());
		}
		Game.Device.Pass(Frame);
		Dry += 60 < Passed && Run.Sound()->Waiting() == 0 ? 1 : 0;
	}
	TestEqual(TEXT("Frames with no sound left to take"), Dry, 0);

	int32 Channels = 0, Rate = 0;
	const TArray<float> Played = Game.Device.Recorded(Channels, Rate);
	if (!TestEqual(TEXT("The device's channels"), Channels, 2)
		|| !TestEqual(TEXT("The device's rate"), Rate, static_cast<int32>(Psypher::FRefinedStageScene::MixRate)))
	{
		return false;
	}
	// A stretch of the music as the device played it is looked for in what the steps mixed.
	constexpr int32 From = 48000 * 6, Stretch = 2048, MostLag = 48000 / 4;
	if (!TestTrue(TEXT("The device has played as long"), (From + Stretch) * 2 <= Played.Num()
		&& (From + Stretch) * 2 <= static_cast<int32>(Mixed.size())))
	{
		return false;
	}
	const FMatch Match = FindIn(Mixed, Played, From, Stretch, MostLag);
	AddInfo(FString::Printf(TEXT("Heard %d frames after it is mixed, %.3f as loud, %.4f alike"), Match.Lag, Match.Gain,
		Match.Likeness));
	TestTrue(TEXT("The device plays what the steps mixed"), 0.99f < Match.Likeness);
	TestTrue(TEXT("As loud as it was mixed"), FMath::IsNearlyEqual(Match.Gain, 1.0f, 0.02f));
	TestTrue(TEXT("Within a tenth of a second"), Match.Lag < 4800);
	return true;
}

#endif
