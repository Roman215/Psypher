#include "CaptureClassicCommandlet.h"

#include "CaptureFrames.h"
#include "CaptureVideo.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Games/ClassicGame.h"
#include "Games/GameSaves.h"
#include "HAL/FileManager.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Presentation/FrameMotion.h"
#include "UObject/StrongObjectPtr.h"

#include <filesystem>

DEFINE_LOG_CATEGORY_STATIC(LogCaptureClassic, Log, All);

namespace
{
	using Psypher::EPadButton;

	struct FPadStep
	{
		int32 At = 0;
		EPadButton Button = EPadButton::Cross;
		bool bHeld = true;
	};

	TOptional<EPadButton> ButtonNamed(const FString& Name)
	{
		static const TPair<const TCHAR*, EPadButton> Names[] = {{TEXT("Up"), EPadButton::Up}, {TEXT("Down"), EPadButton::Down},
			{TEXT("Left"), EPadButton::Left}, {TEXT("Right"), EPadButton::Right}, {TEXT("Triangle"), EPadButton::Triangle},
			{TEXT("Circle"), EPadButton::Circle}, {TEXT("Cross"), EPadButton::Cross}, {TEXT("Square"), EPadButton::Square},
			{TEXT("Options"), EPadButton::Options}, {TEXT("TouchPad"), EPadButton::TouchPad}, {TEXT("L1"), EPadButton::L1}, {TEXT("R1"), EPadButton::R1},
			{TEXT("L2"), EPadButton::L2}, {TEXT("R2"), EPadButton::R2}};
		for (const auto& Entry : Names)
		{
			if (Name.Equals(Entry.Key, ESearchCase::IgnoreCase))
			{
				return Entry.Value;
			}
		}
		return {};
	}

	/** When each button goes down and comes up again, by the frame; unset when the script does not read. */
	TOptional<TArray<FPadStep>> ReadPad(const FString& Text)
	{
		constexpr int32 Tapped = 2;
		TArray<FPadStep> Steps;
		TArray<FString> Written;
		Text.ParseIntoArray(Written, TEXT(","));
		int32 At = 0;
		for (const FString& Each : Written)
		{
			FString Count, What;
			if (!Each.Split(TEXT(":"), &Count, &What))
			{
				return {};
			}
			At += FCString::Atoi(*Count);
			const bool bDown = What.RemoveFromStart(TEXT("+")), bUp = !bDown && What.RemoveFromStart(TEXT("-"));
			const TOptional<EPadButton> Button = ButtonNamed(What);
			if (!Button)
			{
				return {};
			}
			Steps.Add({At, *Button, !bUp});
			if (!bDown && !bUp)
			{
				Steps.Add({At + Tapped, *Button, false});
			}
		}
		return Steps;
	}
}

UCaptureClassicCommandlet::UCaptureClassicCommandlet()
{
	IsClient = false;
	IsEditor = true;
	IsServer = false;
	LogToConsole = true;
}

int32 UCaptureClassicCommandlet::Main(const FString& Params)
{
	const auto Fail = [](const FString& Why)
	{
		UE_LOG(LogCaptureClassic, Error, TEXT("%s"), *Why);
		return 1;
	};
	FString Out, Wanted, SizeText, Width, Height, PadText, VideoPath, Encoder;
	const bool bVideo = FParse::Value(*Params, TEXT("Video="), VideoPath) && FParse::Value(*Params, TEXT("Encoder="), Encoder);
	if (!FParse::Value(*Params, TEXT("Out="), Out) && !bVideo)
	{
		return Fail(TEXT("Usage: -run=CaptureClassic (-Out=folder | -Video=file.mp4 -Encoder=ffmpeg's path) [-Pad=frames:Button,...] [-Room] [-Book=n [-Won=n]] [-Zone=file [-Stage=n] [-Chapter=n] [-Act=n] [-Level=n] [-Stock=n] [-Coins=n] [-Bag=item:degree,...]] [-Style=refined|classic] [-Buttons=xbox|nintendo|keyboard] [-CircleTakes] [-HudArea=0-2] [-Saved=n] [-Told=n] [-Texts] [-Release=ps3|ps4] [-Size=WxH] [-Frames=n] [-Every=k] [-Mods=folder] [-Pictures=n]"));
	}
	FIntPoint Size(1280, 720);
	if (FParse::Value(*Params, TEXT("Size="), SizeText) && SizeText.Split(TEXT("x"), &Width, &Height))
	{
		Size = FIntPoint(FMath::Max(1, FCString::Atoi(*Width)), FMath::Max(1, FCString::Atoi(*Height)));
	}
	int32 Frames = 1, Every = 1, Saved = 0, Told = 0, Pictures = 1;
	FParse::Value(*Params, TEXT("Pictures="), Pictures);
	Pictures = FMath::Max(1, Pictures);
	FParse::Value(*Params, TEXT("Frames="), Frames);
	FParse::Value(*Params, TEXT("Every="), Every);
	FParse::Value(*Params, TEXT("Saved="), Saved);
	FParse::Value(*Params, TEXT("Told="), Told);
	FParse::Value(*Params, TEXT("Release="), Wanted);
	FParse::Value(*Params, TEXT("Pad="), PadText, false);
	const TOptional<TArray<FPadStep>> Script = ReadPad(PadText);
	if (!Script)
	{
		return Fail(FString::Printf(TEXT("The pad's script does not read: %s"), *PadText));
	}

	const FString Games = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("Games")));
	const std::vector<Psypher::FFoundRelease> Releases = Psypher::FindReleases(std::filesystem::path(*Games));
	const Psypher::FFoundRelease* Release = CaptureFrames::ChooseRelease(Releases, Wanted.ToLower());
	if (Release == nullptr)
	{
		return Fail(FString::Printf(TEXT("No release %s in %s"), *Wanted, *Games));
	}
	const Psypher::ELanguage Language = CaptureFrames::ReadLanguage(Params, *Release);
	auto Files = Psypher::FGameFiles::Open(*Release, Language, CaptureFrames::ReadMods(Params).Open(*Release, Language, {}));
	if (!Files || Files->BindMode(Psypher::EArchiveSet::Refined))
	{
		return Fail(TEXT("The release's archives could not be opened"));
	}

	const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("CapturedClassic")));
	IFileManager::Get().DeleteDirectory(*Folder, false, true);
	Psypher::FGameSaves Saves{std::filesystem::path(*Folder)};
	Psypher::FGameOptions Options = Saves.Options();
	CaptureFrames::ReadInterface(Params, Options.Port);
	(void)Saves.KeepOptions(Options);
	for (int32 Number = 0; Number < FMath::Min(Saved, Psypher::FClassicSaves::Places); ++Number)
	{
		Psypher::Simulation::FClassicSave Game;
		Game.BooksTold = Number + 1;
		Game.Steps = 1234567 + 1000000 * static_cast<Psypher::uint64>(Number);
		(void)Saves.Classic().Save(Number, Game, {2026, 12, 19, 9, 30, Number});
	}
	auto Game = Psypher::FClassicGame::Load(*Files, Saves, true);
	if (!Game)
	{
		return Fail(UTF8_TO_TCHAR(Game.Error().Message.c_str()));
	}
	if (FParse::Param(*Params, TEXT("Room")))
	{
		Psypher::Simulation::FClassicSave& Played = (*Game)->Played();
		Played.BooksTold = Told;
		Played.Flags.SetBit(Psypher::Simulation::ClassicBit::Asked, true);
		if (FParse::Param(*Params, TEXT("Texts")))
		{
			constexpr int32 FirstFound = 9, TextsCount = 122;
			for (int32 Text = 0; Text < TextsCount; ++Text)
			{
				Played.Flags.SetBit(FirstFound + Text, true);
			}
		}
		if (const auto Failed = (*Game)->OpenRoom(*Files, false))
		{
			return Fail(UTF8_TO_TCHAR(Failed->Message.c_str()));
		}
		if (FString Zone; FParse::Value(*Params, TEXT("Zone="), Zone))
		{
			using Psypher::Simulation::FClassicSave;
			int32 Book = 0;
			FParse::Value(*Params, TEXT("Book="), Book);
			Psypher::Simulation::FClassicKept& Last = Played.Of(Book, FClassicSave::EWhen::Last);
			Last.At.File = TCHAR_TO_UTF8(*Zone);
			int32 Stage = 1, Level = 0;
			FParse::Value(*Params, TEXT("Stage="), Stage);
			FParse::Value(*Params, TEXT("Chapter="), Last.Chapter);
			FParse::Value(*Params, TEXT("Act="), Last.Act);
			FParse::Value(*Params, TEXT("Level="), Level);
			Last.At.Stage = Stage;
			Last.Her.emplace();
			Last.Her->Life = TNumericLimits<int16>::Max();
			Last.Her->LifeLevel = Last.Her->StrengthLevel = Level;
			FParse::Value(*Params, TEXT("Stock="), Last.Her->Stock);
			if (int32 Coins = 0; FParse::Value(*Params, TEXT("Coins="), Coins))
			{
				Last.Her->Purse.Receive(Coins);
			}
			if (FString Bag; FParse::Value(*Params, TEXT("Bag="), Bag, false))
			{
				constexpr std::size_t Places = 8;
				TArray<FString> Things;
				Bag.ParseIntoArray(Things, TEXT(","));
				for (const FString& Thing : Things)
				{
					FString Item = Thing, Degree = TEXT("3");
					Thing.Split(TEXT(":"), &Item, &Degree);
					const auto What = Psypher::Simulation::FClassicCarried::Of(static_cast<Psypher::uint16>(FCString::Atoi(*Item)), FCString::Atoi(*Degree));
					if (!What || (!Last.Her->Bags.Put(*What) && !(Last.Her->Bags.Add(Places) && Last.Her->Bags.Put(*What))))
					{
						return Fail(FString::Printf(TEXT("Her bags do not take %s"), *Thing));
					}
				}
			}
			(*Game)->OpenBook(Book);
		}
		else if (int32 Book = 0; FParse::Value(*Params, TEXT("Book="), Book))
		{
			// As the shelf has it, begun anew; or the last battles after so many of them.
			if (int32 Won = 0; FParse::Value(*Params, TEXT("Won="), Won))
			{
				Played.Flags.SetWord(Psypher::Simulation::ClassicWord::BattlesWon, Won);
				Played.KeptFlags = Played.Flags;
			}
			(*Game)->OpenBook(Book);
		}
	}
	else
	{
		(*Game)->OpenTitle();
	}

	TSharedRef<FGameTextures, ESPMode::ThreadSafe> Textures = MakeShared<FGameTextures, ESPMode::ThreadSafe>();
	TStrongObjectPtr<UTextureRenderTarget2D> Target(NewObject<UTextureRenderTarget2D>());
	Target->InitCustomFormat(Size.X, Size.Y, PF_B8G8R8A8, true);
	Target->UpdateResourceImmediate(true);
	Psypher::Presentation::FFrameMotion Motion;
	FCaptureVideo Video;
	Psypher::FPadState Pad;
	(*Game)->SetWindow(static_cast<float>(Size.X) / static_cast<float>(Size.Y));
	int32 Undrawn = 0;
	for (int32 Frame = 0; Frame < Frames; ++Frame)
	{
		Pad.StruckButton.reset();
		for (const FPadStep& Step : *Script)
		{
			if (Step.At == Frame)
			{
				Pad.Hold(Step.Button, Step.bHeld);
				if (Step.bHeld)
				{
					Pad.StruckButton = Step.Button;
				}
			}
		}
		const Psypher::uint32 Entered = (*Game)->Entries();
		if (const auto Failed = (*Game)->GoOn(*Files))
		{
			return Fail(UTF8_TO_TCHAR(Failed->Message.c_str()));
		}
		if (Textures->Upload((*Game)->Pictures()) || (*Game)->Entries() != Entered)
		{
			Motion.Restart();
		}
		Motion.Take((*Game)->Step(Pad));
		for (int32 Each = 0; Each < Pictures; ++Each)
		{
			const int32 Number = Frame * Pictures + Each;
			const bool bPicture = !Out.IsEmpty() && Number % FMath::Max(1, Every) == 0;
			if (!bPicture && !bVideo && !Motion.Newest().KeepsPicture())
			{
				continue;
			}
			FPreparedDisplayFrame Prepared = Pictures == 1 ? FPreparedDisplayFrame::Prepare(Motion.Newest(), *Textures)
				: FPreparedDisplayFrame::Prepare(Motion.At(static_cast<float>(Each) / static_cast<float>(Pictures)), *Textures);
			Undrawn = FMath::Max(Undrawn, Prepared.UndrawnItems());
			const TArray<FColor> Pixels = CaptureFrames::Draw(*Target, MoveTemp(Prepared), Textures);
			if (bVideo && !((Video.Started() || Video.Start(Encoder, VideoPath, Size, Frames, Pictures)) && Video.Add(Pixels)
				&& (Each != 0 || Video.AddSound((*Game)->Mixed()))))
			{
				return Fail(FString::Printf(TEXT("Could not write %s by %s"), *VideoPath, *Encoder));
			}
			if (bPicture && !CaptureFrames::Write(Pixels, Size, Out, Number))
			{
				return Fail(FString::Printf(TEXT("Could not write into %s"), *Out));
			}
		}
	}
	if (!Video.Finish())
	{
		return Fail(FString::Printf(TEXT("The encoder could not make %s"), *VideoPath));
	}
	UE_LOG(LogCaptureClassic, Display, TEXT("%d frames into %s; %d items not drawn"), Frames, bVideo ? *VideoPath : *Out, Undrawn);
	return 0;
}
