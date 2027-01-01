#include "CaptureStageCommandlet.h"

#include "CaptureFrames.h"
#include "CaptureVideo.h"
#include "Engine/Engine.h"
#include "FrameRecord.h"
#include "PadScript.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Games/GameLibrary.h"
#include "Games/GameSaves.h"
#include "Games/RefinedStageScene.h"
#include "HAL/FileManager.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Presentation/FrameMotion.h"
#include "Presentation/RefinedViews.h"
#include "Simulation/Items/ItemUse.h"
#include "Simulation/Objects/Attic.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Rendering/DisplayListRendering.h"
#include "Rendering/GameTextures.h"
#include "UObject/StrongObjectPtr.h"

#include <optional>
#include <string>

DEFINE_LOG_CATEGORY_STATIC(LogCaptureStage, Log, All);

namespace
{
	/**
	 * The frame drawn only up to its first Limit sprites, in drawing order: each view's settings, its items queued in
	 * the order they were drawn.
	 */
	Psypher::Presentation::FDisplayFrame FirstItems(const Psypher::Presentation::FDisplayFrame& Frame, int32 Limit)
	{
		namespace Draw = Psypher::Presentation;
		Draw::FDisplayList List;
		List.Screen = Frame.Screen();
		int32 Kept = 0;
		for (std::size_t View = 0; View < Frame.Views().size(); ++View)
		{
			List.Settings[View] = Frame.Views()[View].Settings;
			for (const Draw::FDisplayItem& Item : Frame.Views()[View].Items)
			{
				if (Kept < Limit && std::holds_alternative<Draw::FSpriteDrawItem>(Item))
				{
					List.Queue(static_cast<Psypher::uint32>(View), 0, 0, Item);
					++Kept;
				}
			}
		}
		return List.FinishFrame();
	}

	/** The window the options tell of where there is none: it takes any shape at once, and draws nothing. */
	class FStandInWindow final : public Psypher::IGameWindow
	{
	public:
		virtual Psypher::FWindowShape Shape() const override { return Stands; }
		virtual int32 Displays() const override { return 2; }
		virtual std::vector<Psypher::FWindowSize> Sizes(Psypher::EWindowMode Mode, int32) const override
		{
			return Mode == Psypher::EWindowMode::FullScreen ? std::vector{Whole} : Psypher::WindowSizes(Whole, {});
		}
		virtual Psypher::FWindowSize Free(int32) const override { return Whole; }
		virtual void Take(const Psypher::FWindowShape& Shape) override { Stands = Shape; }
		virtual Psypher::FWindowPace Pace() const override { return Runs; }
		virtual void Take(const Psypher::FWindowPace& Pace) override { Runs = Pace; }

	private:
		static constexpr Psypher::FWindowSize Whole{2560, 1440};
		Psypher::FWindowShape Stands{Psypher::EWindowMode::FullScreen, Whole};
		Psypher::FWindowPace Runs;
	};
}

UCaptureStageCommandlet::UCaptureStageCommandlet()
{
	IsClient = false;
	IsEditor = true;
	IsServer = false;
	LogToConsole = true;
}

int32 UCaptureStageCommandlet::Main(const FString& Params)
{
	FString Stage;
	FString Out;
	// A video of every frame by an encoder (ffmpeg's program), instead of the pictures or beside them.
	FString VideoPath, Encoder;
	const bool bVideo = FParse::Value(*Params, TEXT("Video="), VideoPath) && FParse::Value(*Params, TEXT("Encoder="), Encoder);
	// A round's map stage (its round file and map label, "start" the one it begins on) plays with its arrangement; a bare
	// stage file without one.
	FString RoundPath, MapLabel;
	const bool bMapStage = FParse::Value(*Params, TEXT("Round="), RoundPath) && FParse::Value(*Params, TEXT("Map="), MapLabel);
	if ((!bMapStage && !FParse::Value(*Params, TEXT("Stage="), Stage)) || (!FParse::Value(*Params, TEXT("Out="), Out) && !bVideo))
	{
		UE_LOG(LogCaptureStage, Error, TEXT("Usage: -run=CaptureStage (-Stage=path | -Round=path -Map=label|start [-Area=n] [-Entry=n]) (-Out=folder | -Video=file.mp4 -Encoder=ffmpeg's path) [-Release=ps3|ps4] [-Size=WxH] [-Frames=n] [-Every=k] [-FromX=x] [-ToX=x] [-Y=y] [-Zoom=z] [-Record] [-PlainArt] [-Items=n] [-Player=x,y | -Portal=label|start] [-Character=n] [-Difficulty=n] [-HudArea=n] [-Style=refined|classic] [-Skills=n,...] [-Tutorials=n,...] [-Event=n | -Book=n [-LessonOver=frame] [-PassScenes] [-Battle=n] [-SawScenes] | -Attic=n [-OutOf=n] | -Title=n [-ConsoleSaves=folder]] [-Shortcut=n] [-Points=p] [-Coins=n] [-Equipment=item,...] [-Recipes=n[:times],...] [-Bag=item,grade,frame[;...]] [-Enemies=type,variant,x,y[,facing[,droptable[,mode,tox,toy]]];...] [-Mods=folder] [-Script=steps]"));
		return 1;
	}
	if (bMapStage)
	{
		Stage = RoundPath + TEXT(" ") + MapLabel;
		MapLabel = MapLabel == TEXT("start") ? FString() : MapLabel;
	}
	FIntPoint Size(1920, 1080);
	FString SizeText, Width, Height;
	if (FParse::Value(*Params, TEXT("Size="), SizeText) && SizeText.Split(TEXT("x"), &Width, &Height))
	{
		Size = FIntPoint(FMath::Max(1, FCString::Atoi(*Width)), FMath::Max(1, FCString::Atoi(*Height)));
	}
	int32 Frames = 1;
	int32 Every = 1;
	float FromX = 0.0f, ToX = 0.0f, Y = 0.0f, Zoom = 1.0f;
	FString Wanted;
	FParse::Value(*Params, TEXT("Frames="), Frames);
	FParse::Value(*Params, TEXT("Every="), Every);
	// The video's pictures for each step, as a faster display shows them.
	int32 Pictures = 1;
	FParse::Value(*Params, TEXT("Pictures="), Pictures);
	// The art read as the original reads it, whatever the options say.
	const bool bPlainArt = FParse::Param(*Params, TEXT("PlainArt"));
	FParse::Value(*Params, TEXT("FromX="), FromX);
	FParse::Value(*Params, TEXT("ToX="), ToX);
	FParse::Value(*Params, TEXT("Y="), Y);
	FParse::Value(*Params, TEXT("Zoom="), Zoom);
	FParse::Value(*Params, TEXT("Release="), Wanted);
	Frames = FMath::Max(1, Frames);
	Every = FMath::Max(1, Every);
	// Each captured frame's items and draws written beside its picture, with the files they name.
	const bool bRecord = FParse::Param(*Params, TEXT("Record")) && !Out.IsEmpty();
	// Only each frame's first n sprites drawn (and recorded): where a picture first differs is found by halving n.
	int32 ItemLimit = -1;
	FParse::Value(*Params, TEXT("Items="), ItemLimit);

	const FString Games = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("Games")));
	const std::vector<Psypher::FFoundRelease> Releases = Psypher::FindReleases(std::filesystem::path(*Games));
	const Psypher::FFoundRelease* Release = CaptureFrames::ChooseRelease(Releases, Wanted.ToLower());
	if (Release == nullptr)
	{
		UE_LOG(LogCaptureStage, Error, TEXT("No release %s in %s"), *Wanted, *Games);
		return 1;
	}
	const Psypher::ELanguage Language = CaptureFrames::ReadLanguage(Params, *Release);
	Psypher::FPlayersMods Mods = CaptureFrames::ReadMods(Params);
	auto Files = Psypher::FGameFiles::Open(*Release, Language, Mods.Open(*Release, Language, {}));
	if (!Files || Files->BindMode(Psypher::EArchiveSet::Refined))
	{
		UE_LOG(LogCaptureStage, Error, TEXT("The release's Refined archives could not be opened"));
		return 1;
	}
	// The round a map stage is played in: the player's character, the round's number by its area and its level entry.
	Psypher::FStageRound Round;
	FParse::Value(*Params, TEXT("Character="), Round.Character);
	FParse::Value(*Params, TEXT("Area="), Round.Number);
	int32 Entry = 0;
	FParse::Value(*Params, TEXT("Entry="), Entry);
	Round.Entry = static_cast<uint32>(FMath::Max(0, Entry));
	// The difficulty played on: 0 Easy, 1 Normal (unless given), 2 Hard, 3 Hardest.
	int32 Difficulty = static_cast<int32>(Psypher::EDifficulty::Normal);
	FParse::Value(*Params, TEXT("Difficulty="), Difficulty);
	Round.Difficulty = static_cast<Psypher::EDifficulty>(FMath::Clamp(Difficulty, 0, 3));
	// Where the gauges stand on a wide picture: 0 within 16:9 (unless given), 1 within 21:9, 2 at the screen's edges.
	CaptureFrames::ReadInterface(Params, Round.Options.Port);
	auto Scene = bMapStage
		? Psypher::FRefinedStageScene::LoadMapStage(*Files, Psypher::ReleasePlatform(Release->Release),
			TCHAR_TO_UTF8(*RoundPath), TCHAR_TO_UTF8(*MapLabel), Round)
		: Psypher::FRefinedStageScene::Load(*Files, Psypher::ReleasePlatform(Release->Release), TCHAR_TO_UTF8(*Stage));
	if (!Scene)
	{
		UE_LOG(LogCaptureStage, Error, TEXT("%s"), UTF8_TO_TCHAR(Scene.Error().Message.c_str()));
		return 1;
	}
	if (bVideo)
	{
		(*Scene)->Hear();
	}
	// Trophies told of at the beginning, by their numbers, in the dress of the PS3's system files in a folder or plainly.
	FString TrophiesText, SystemFolder;
	if (FParse::Value(*Params, TEXT("Trophies="), TrophiesText, false))
	{
		TArray<FString> Trophies;
		TrophiesText.ParseIntoArray(Trophies, TEXT(","));
		for (const FString& Trophy : Trophies)
		{
			(*Scene)->TellTrophy(FCString::Atoi(*Trophy));
		}
	}
	if (FParse::Value(*Params, TEXT("SystemFiles="), SystemFolder))
	{
		auto Found = Psypher::PlayStation3::FindSystemFiles(std::filesystem::path(*SystemFolder));
		auto Dress = Psypher::Presentation::FNoticeDress::Read(Found ? std::move(*Found) : Psypher::PlayStation3::FSystemFiles(),
			Files->Language());
		if (!Dress)
		{
			UE_LOG(LogCaptureStage, Error, TEXT("No PS3 system files in %s"), *SystemFolder);
			return 1;
		}
		(*Scene)->DressNotices(std::make_shared<const Psypher::Presentation::FNoticeDress>(std::move(*Dress)));
	}
	// The player (Gwendolyn, or -Character's) standing below the point, the camera following her, driven by the pad's
	// script.
	FString PlayerAt, ScriptText;
	TOptional<FPadScript> Script;
	float StartPoints = -1.0f;
	int32 StartCoins = -1;
	// No blow takes her last hit point, so that a fight is filmed on past where she would have fallen.
	const bool bSpared = FParse::Param(*Params, TEXT("Spared"));
	TOptional<Psypher::FUsedItem> Used;
	TOptional<float> UsedAhead;
	// Items stored in her bag as the second frame begins, each handed to her and used at its frame: item, grade, frame.
	TArray<FIntVector> BagUses;
	TArray<int32> BagSlots;
	// Or a map stage entered by one of its portals, by its label ("start": the one it is begun from).
	FString PortalLabel;
	const bool bByPortal = FParse::Value(*Params, TEXT("Portal="), PortalLabel);
	if (FParse::Value(*Params, TEXT("Player="), PlayerAt, false) || bByPortal)
	{
		FString PlayerX, PlayerY;
		if (!bByPortal && !PlayerAt.Split(TEXT(","), &PlayerX, &PlayerY))
		{
			UE_LOG(LogCaptureStage, Error, TEXT("-Player wants x,y"));
			return 1;
		}
		int32 Character = Psypher::PlayerCharacter::Gwendolyn;
		FParse::Value(*Params, TEXT("Character="), Character);
		// Her save: the skills learned at their first level, one of them on the pad's shortcut.
		Psypher::FInventoryProgress Save;
		FString SkillsText;
		if (FParse::Value(*Params, TEXT("Skills="), SkillsText, false))
		{
			TArray<FString> Skills;
			SkillsText.ParseIntoArray(Skills, TEXT(","));
			for (const FString& Skill : Skills)
			{
				const int32 Number = FCString::Atoi(*Skill);
				if (Number < 0 || static_cast<std::size_t>(Number) >= Save.Acquired.Indexed.size())
				{
					UE_LOG(LogCaptureStage, Error, TEXT("No skill %d"), Number);
					return 1;
				}
				Save.Acquired.Indexed[static_cast<std::size_t>(Number)] = 1;
			}
		}
		int32 ShortcutSkill = -1;
		if (FParse::Value(*Params, TEXT("Shortcut="), ShortcutSkill))
		{
			Save.Shortcuts[static_cast<std::size_t>(Character)][0] = {ShortcutSkill,
				static_cast<int32>(CaptureShortcut), false};
		}
		FString TutorialsText;
		if (FParse::Value(*Params, TEXT("Tutorials="), TutorialsText, false))
		{
			TArray<FString> Done;
			TutorialsText.ParseIntoArray(Done, TEXT(","));
			for (const FString& Each : Done)
			{
				const std::size_t Tutorial = static_cast<std::size_t>(FCString::Atoi(*Each));
				if (Tutorial < Save.TutorialsDone.size())
				{
					Save.TutorialsDone.set(Tutorial);
				}
			}
		}
		FParse::Value(*Params, TEXT("Points="), StartPoints);
		FParse::Value(*Params, TEXT("Coins="), StartCoins);
		// The recipes she has found, "recipe,recipe", one the travelling cook knows of already as "recipe:2".
		FString RecipesText;
		if (FParse::Value(*Params, TEXT("Recipes="), RecipesText, false))
		{
			TArray<FString> Found;
			// The save counts what she has found from this item on.
			constexpr int32 FirstCounted = 573;
			RecipesText.ParseIntoArray(Found, TEXT(","));
			for (const FString& Each : Found)
			{
				FString Recipe = Each, Times = TEXT("1");
				Each.Split(TEXT(":"), &Recipe, &Times);
				const std::size_t Count = static_cast<std::size_t>(FCString::Atoi(*Recipe) - FirstCounted);
				if (Count < Save.Acquired.Counts.size())
				{
					Save.Acquired.Counts[Count] = static_cast<Psypher::int8>(FCString::Atoi(*Times));
				}
			}
		}
		// Items handed to her from her bag, "item,grade,frame;...", as the item ring hands one over.
		FString BagText;
		if (FParse::Value(*Params, TEXT("Bag="), BagText, false))
		{
			TArray<FString> Entries;
			BagText.ParseIntoArray(Entries, TEXT(";"));
			for (const FString& Written : Entries)
			{
				TArray<FString> Fields;
				Written.ParseIntoArray(Fields, TEXT(","));
				if (Fields.Num() < 3)
				{
					UE_LOG(LogCaptureStage, Error, TEXT("-Bag wants item,grade,frame for each: %s"), *Written);
					return 1;
				}
				BagUses.Add(FIntVector(FCString::Atoi(*Fields[0]), FCString::Atoi(*Fields[1]), FCString::Atoi(*Fields[2])));
			}
		}
		// An item she uses as the second frame begins, "item,grade[,ahead]": held that far ahead of her when given.
		FString UseText;
		if (FParse::Value(*Params, TEXT("Use="), UseText, false))
		{
			TArray<FString> Fields;
			UseText.ParseIntoArray(Fields, TEXT(","));
			if (Fields.Num() < 2)
			{
				UE_LOG(LogCaptureStage, Error, TEXT("-Use wants item,grade[,ahead]: %s"), *UseText);
				return 1;
			}
			Used = Psypher::FUsedItem{FCString::Atoi(*Fields[0]), static_cast<int8>(FCString::Atoi(*Fields[1]))};
			if (Fields.Num() > 2)
			{
				UsedAhead = FCString::Atof(*Fields[2]);
			}
		}
		const Psypher::EPlatform Platform = Psypher::ReleasePlatform(Release->Release);
		const std::string Portal = PortalLabel == TEXT("start") ? std::string() : std::string(TCHAR_TO_UTF8(*PortalLabel));
		if (const auto Failed = bByPortal ? (*Scene)->AddPlayerAt(*Files, Platform, Character, Portal, &Save)
			: (*Scene)->AddPlayer(*Files, Platform, Character, FCString::Atof(*PlayerX), FCString::Atof(*PlayerY), 1.0f, &Save))
		{
			UE_LOG(LogCaptureStage, Error, TEXT("%s"), UTF8_TO_TCHAR(Failed->Message.c_str()));
			return 1;
		}
		// Her worn accessories, by item, in her places in order.
		FString EquipmentText;
		if (FParse::Value(*Params, TEXT("Equipment="), EquipmentText, false))
		{
			TArray<FString> Items;
			EquipmentText.ParseIntoArray(Items, TEXT(","));
			for (int32 Place = 0; Place < Items.Num(); ++Place)
			{
				if (!(*Scene)->Player()->PutOn(FCString::Atoi(*Items[Place]), Place))
				{
					UE_LOG(LogCaptureStage, Error, TEXT("No accessory %s for place %d"), *Items[Place], Place);
					return 1;
				}
			}
		}
		// Enemies, each "type,variant,x,y[,facing[,droptable]]", separated by semicolons, made in order after her; a drop
		// table is the one an arrangement would give it.
		FString EnemiesText;
		if (FParse::Value(*Params, TEXT("Enemies="), EnemiesText, false))
		{
			TArray<FString> Enemies;
			EnemiesText.ParseIntoArray(Enemies, TEXT(";"));
			for (const FString& Enemy : Enemies)
			{
				TArray<FString> Fields;
				Enemy.ParseIntoArray(Fields, TEXT(","));
				if (Fields.Num() < 4)
				{
					UE_LOG(LogCaptureStage, Error,
						TEXT("-Enemies wants type,variant,x,y[,facing[,droptable[,mode,tox,toy]]] for each: %s"), *Enemy);
					return 1;
				}
				const float Facing = Fields.Num() > 4 ? FCString::Atof(*Fields[4]) : 1.0f;
				std::optional<int32> DropTable;
				if (Fields.Num() > 5 && FCString::Atoi(*Fields[5]) >= 0)
				{
					DropTable = FCString::Atoi(*Fields[5]);
				}
				// Its entrance: a mode, and the place it comes in to.
				Psypher::FEnemyEntrance Entrance;
				if (Fields.Num() > 8)
				{
					Entrance.Mode = FCString::Atoi(*Fields[6]);
					Entrance.Destination = {FCString::Atof(*Fields[7]), FCString::Atof(*Fields[8])};
				}
				if (const auto Failed = (*Scene)->AddEnemy(*Files, Psypher::ReleasePlatform(Release->Release),
					FCString::Atoi(*Fields[0]), FCString::Atoi(*Fields[1]), FCString::Atof(*Fields[2]),
					FCString::Atof(*Fields[3]), Facing, DropTable, Entrance))
				{
					UE_LOG(LogCaptureStage, Error, TEXT("%s"), UTF8_TO_TCHAR(Failed->Message.c_str()));
					return 1;
				}
			}
		}
		Script = FPadScript();
		if (FParse::Value(*Params, TEXT("Script="), ScriptText, false))
		{
			Script = FPadScript::Parse(ScriptText);
			if (!Script)
			{
				UE_LOG(LogCaptureStage, Error, TEXT("The pad script does not read: %s"), *ScriptText);
				return 1;
			}
		}
	}
	TSharedRef<FGameTextures, ESPMode::ThreadSafe> Textures = MakeShared<FGameTextures, ESPMode::ThreadSafe>();
	Textures->Upload((*Scene)->Pictures());
	if (bRecord && !FrameRecord::WriteSceneFiles(**Scene, *Files, FPaths::Combine(Out, TEXT("files"))))
	{
		return 1;
	}

	TStrongObjectPtr<UTextureRenderTarget2D> Target(NewObject<UTextureRenderTarget2D>());
	Target->InitCustomFormat(Size.X, Size.Y, PF_B8G8R8A8, true);
	(*Scene)->SetWindow(static_cast<float>(Size.X) / static_cast<float>(Size.Y));
	Target->UpdateResourceImmediate(true);

	// The scenes of an event of the story first, her stage entered anew after them.
	if (int32 Event = 0; FParse::Value(*Params, TEXT("Event="), Event) && (*Scene)->Player() != nullptr)
	{
		if (const auto Failed = (*Scene)->PlayStory(*Files, Psypher::ReleasePlatform(Release->Release), Event))
		{
			UE_LOG(LogCaptureStage, Error, TEXT("%s"), UTF8_TO_TCHAR(Failed->Message.c_str()));
			return 1;
		}
	}

	// A new game's book opened instead; its lesson is left at a frame, as if it were over, and its events may be passed over. The
	// two books after the stories find those read through: the last battles' at one of them, the endings' with every scene seen.
	int32 Book = -1, LessonOver = -1;
	FParse::Value(*Params, TEXT("LessonOver="), LessonOver);
	const bool bPassesScenes = FParse::Param(*Params, TEXT("PassScenes"));
	if (FParse::Value(*Params, TEXT("Book="), Book) && 0 <= Book && Book < Psypher::AtticBooks::Count && (*Scene)->Player() != nullptr)
	{
		auto Game = std::make_unique<Psypher::FGameSave>();
		if (Psypher::AtticBooks::Stories <= Book)
		{
			for (Psypher::FGameSave::FBook& Read : Game->Books)
			{
				Read.bPlayed = true;
				Read.Player.Level = 45;
				Read.Player.HitPoints = 2000;
			}
			// Every lesson read and every skill learned: nothing of them holds the stage.
			Game->Progress.TutorialsDone.set();
			Game->Progress.Acquired.Indexed.fill(1);
			FParse::Value(*Params, TEXT("Battle="), Game->LastBattles.Battle);
			Game->LastBattles.Battle = FMath::Clamp(Game->LastBattles.Battle, 0, Psypher::FLastBattles::Count);
			constexpr int32 InOrder[]{1, 3, 2, 4, 0};
			for (int32 Fought = 0; Fought < Game->LastBattles.Battle - 1; ++Fought)
			{
				Game->LastBattles.Sent[static_cast<std::size_t>(Fought)] = InOrder[Fought];
			}
			for (std::size_t Seen = 0; FParse::Param(*Params, TEXT("SawScenes")) && Seen < Psypher::GameFlag::LastScenesAsked; ++Seen)
			{
				Game->Flags.set(Psypher::GameFlag::LastScenes + Seen);
			}
		}
		(*Scene)->Play(std::move(Game));
		if (const auto Failed = (*Scene)->OpenBook(*Files, Psypher::ReleasePlatform(Release->Release), Book))
		{
			UE_LOG(LogCaptureStage, Error, TEXT("%s"), UTF8_TO_TCHAR(Failed->Message.c_str()));
			return 1;
		}
	}

	// Alice's attic instead, so many books lying in it; come to by its door, or out of a book.
	int32 Lying = 0, OutOfBook = -1;
	FParse::Value(*Params, TEXT("OutOf="), OutOfBook);
	if (FParse::Value(*Params, TEXT("Attic="), Lying) && (*Scene)->Player() != nullptr)
	{
		auto Game = std::make_unique<Psypher::FGameSave>();
		for (int32 More = 1; More < Lying && More < static_cast<int32>(Psypher::FGameSave::BookCount); ++More)
		{
			Game->Flags.set(Psypher::GameFlag::BookLies + static_cast<std::size_t>(More));
		}
		// The books she has had in hand: the voices' language is asked of a game without one.
		if (!FParse::Param(*Params, TEXT("AsksVoices")))
		{
			Game->Flags.set(Psypher::GameFlag::BookPickedUp);
		}
		Game->LastBook = OutOfBook;
		// Her shelf as full as the texts below make it, so that she may look through it.
		if (int32 Copies = 1; FParse::Param(*Params, TEXT("Texts")) || FParse::Value(*Params, TEXT("Texts="), Copies))
		{
			Game->Progress.TextFound.fill(1);
			Game->Progress.TextCopies.fill(static_cast<Psypher::uint8>(FMath::Clamp(Copies, 1, 4)));
		}
		(*Scene)->Play(std::move(Game));
		if (const auto Failed = (*Scene)->OpenAttic(*Files, Psypher::ReleasePlatform(Release->Release), 0 <= OutOfBook))
		{
			UE_LOG(LogCaptureStage, Error, TEXT("%s"), UTF8_TO_TCHAR(Failed->Message.c_str()));
			return 1;
		}
	}

	// Every text of the shelf found: with a page each, or with all there are. One of them opened over the stage, by its entry.
	int32 Pages = 1, OpenText = -1;
	const bool bTexts = FParse::Param(*Params, TEXT("Texts")) || FParse::Value(*Params, TEXT("Texts="), Pages);
	FParse::Value(*Params, TEXT("Text="), OpenText);
	if (Psypher::FRefinedPlayer* Player = (*Scene)->Player(); bTexts && Player != nullptr)
	{
		Player->Progress.TextFound.fill(1);
		Player->Progress.TextCopies.fill(static_cast<Psypher::uint8>(FMath::Clamp(Pages, 1, 4)));
	}

	// The archive of the story told up to a chapter's end; past the last, all of it, in both its orders.
	if (int32 Told = 0; FParse::Value(*Params, TEXT("Told="), Told) && (*Scene)->Player() != nullptr)
	{
		Psypher::FStoryArchive& Archive = *(*Scene)->Objects()->Objects().Archive;
		constexpr int32 LastAct = 6;
		Archive.Told.fill({Told, LastAct});
		if (Psypher::FStory::LastChapter < Told)
		{
			Archive.Flags.set();
		}
	}

	// The title instead, so many saved games in their places: one under way first, then a cleared one.
	std::optional<Psypher::FGameSaves> Saves;
	if (int32 Saved = 0; FParse::Value(*Params, TEXT("Title="), Saved))
	{
		const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("CapturedTitle")));
		IFileManager::Get().DeleteDirectory(*Folder, false, true);
		Saves.emplace(std::filesystem::path(*Folder));
		for (int32 Number = 0; Number < FMath::Min(Saved, Psypher::FGameSaves::Places); ++Number)
		{
			Psypher::FGameSave Game;
			Game.Frames = 1234567 + 1000000 * static_cast<Psypher::uint64>(Number);
			Game.Flags.set(Number == 1 ? Psypher::GameFlag::Cleared : Psypher::GameFlag::FirstPart + static_cast<std::size_t>(Number % 5));
			Saves->Save(Number, Game, {2026, 12, 18, 9, 30, Number});
		}
		// What a console has saved is looked for here.
		if (FString Consoles; FParse::Value(*Params, TEXT("ConsoleSaves="), Consoles))
		{
			Saves->LookIn(std::filesystem::path(*Consoles));
		}
		// The trophies told of are held in them.
		Psypher::FTrophySet Held;
		TArray<FString> Trophies;
		TrophiesText.ParseIntoArray(Trophies, TEXT(","));
		for (const FString& Trophy : Trophies)
		{
			Held.set(static_cast<std::size_t>(FMath::Clamp(FCString::Atoi(*Trophy), 0, static_cast<int32>(Psypher::Trophy::Count) - 1)));
		}
		Psypher::FTrophyRecord Record;
		Record.Earn(Held, {2026, 12, 18, 9, 30, 0});
		Saves->KeepTrophies(Record);
		(*Scene)->Play(nullptr, &*Saves);
		if (const auto Failed = (*Scene)->OpenTitle(*Files, Psypher::ReleasePlatform(Release->Release)))
		{
			UE_LOG(LogCaptureStage, Error, TEXT("%s"), UTF8_TO_TCHAR(Failed->Message.c_str()));
			return 1;
		}
	}

	FStandInWindow Window;
	(*Scene)->SetGameWindow(&Window);
	(*Scene)->SetGameMods(&Mods);

	FCaptureVideo Video;
	Psypher::Presentation::FFrameMotion Motion;
	int32 Undrawn = 0;
	for (int32 Frame = 0; Frame < Frames; ++Frame)
	{
		const float Along = Frames > 1 ? static_cast<float>(Frame) / static_cast<float>(Frames - 1) : 0.0f;
		const Psypher::FLogicalInputs::FHeld Held = Script ? Script->Frame() : Psypher::FLogicalInputs::FHeld{};
		if (bSpared && (*Scene)->Player() != nullptr)
		{
			(*Scene)->Player()->bAlwaysSpared = true;
		}
		// Her phozon points and her purse, given after her entrance has set them.
		if (Frame == 1 && 0.0f <= StartPoints && (*Scene)->Player() != nullptr)
		{
			(*Scene)->Player()->PhozonPoints = StartPoints;
		}
		if (Frame == 1 && 0 <= StartCoins && (*Scene)->Player() != nullptr)
		{
			(*Scene)->Player()->Inventory.Gold = StartCoins;
		}
		if (Frame == 1 && !BagUses.IsEmpty() && (*Scene)->Player() != nullptr)
		{
			for (const FIntVector& Use : BagUses)
			{
				BagSlots.Add((*Scene)->Player()->StoreItem(Use.X, static_cast<int8>(Use.Y)));
			}
		}
		for (int32 Index = 0; Index < BagSlots.Num(); ++Index)
		{
			if (BagUses[Index].Z == Frame && 0 <= BagSlots[Index] && (*Scene)->Player() != nullptr)
			{
				(*Scene)->Player()->HandItem(BagSlots[Index]);
			}
		}
		if (Frame == 1 && Used && (*Scene)->Player() != nullptr)
		{
			Psypher::FRefinedPlayer& Player = *(*Scene)->Player();
			Psypher::FUsedItem Item = *Used;
			if (UsedAhead)
			{
				const std::array<float, 2> At = Player.Body.Motion.Position;
				Item.Place = {At[0] + *UsedAhead * Player.Facing(), At[1]};
				Item.Facing = Player.Facing();
			}
			Player.UseItem(Item);
		}
		constexpr int32 OpensText = 30;
		if (Frame == OpensText && 0 <= OpenText && (*Scene)->Objects() != nullptr)
		{
			(*Scene)->Objects()->Objects().AskTextPage(OpenText);
		}
		if (Frame == LessonOver && (*Scene)->Player() != nullptr)
		{
			(void)(*Scene)->Player()->Objects->LeaveLesson();
		}
		if (bPassesScenes && (*Scene)->StoryScenes() != nullptr)
		{
			(*Scene)->PassOverScenes();
		}
		// She may have left the stage: the next is loaded, or what is up in its stead, and its pictures.
		const uint32 Entered = (*Scene)->Entries();
		if (const auto Failed = (*Scene)->GoOn(*Files, Psypher::ReleasePlatform(Release->Release)))
		{
			UE_LOG(LogCaptureStage, Error, TEXT("%s"), UTF8_TO_TCHAR(Failed->Message.c_str()));
			return 1;
		}
		if (Textures->Upload((*Scene)->Pictures()) || (*Scene)->Entries() != Entered)
		{
			Motion.Restart();
		}
		if (bRecord && (*Scene)->Entries() != Entered
			&& !FrameRecord::WriteSceneFiles(**Scene, *Files, FPaths::Combine(Out, TEXT("files"))))
		{
			return 1;
		}
		Psypher::Presentation::FDisplayFrame Drawn = (*Scene)->Tick({{FromX + (ToX - FromX) * Along, Y, Zoom}, {}}, Held);
		if (ItemLimit >= 0)
		{
			Drawn = FirstItems(Drawn, ItemLimit);
		}
		const FString Stem = FPaths::Combine(Out, FString::Printf(TEXT("frame-%05d"), Frame * Pictures));
		if (bRecord && Frame * Pictures % Every == 0 && !FrameRecord::WriteFrame(Drawn, **Scene, Stem))
		{
			return 1;
		}
		Motion.Take(MoveTemp(Drawn));
		for (int32 Each = 0; Each < Pictures; ++Each)
		{
			const int32 Number = Frame * Pictures + Each;
			FPreparedDisplayFrame Prepared = Pictures == 1 ? FPreparedDisplayFrame::Prepare(Motion.Newest(), *Textures)
				: FPreparedDisplayFrame::Prepare(Motion.At(static_cast<float>(Each) / static_cast<float>(Pictures)), *Textures);
			Prepared.SetSharpArt((*Scene)->Options().Port.bSharpArt && !bPlainArt);
			Undrawn = FMath::Max(Undrawn, Prepared.UndrawnItems());
			const bool bPicture = !Out.IsEmpty() && Number % Every == 0;
			if (!bPicture && !bVideo && !Motion.Newest().KeepsPicture())
			{
				continue;
			}
			const TArray<FColor> Pixels = CaptureFrames::Draw(*Target, MoveTemp(Prepared), Textures);
			if (bVideo && !((Video.Started() || Video.Start(Encoder, VideoPath, Size, Frames, Pictures)) && Video.Add(Pixels)
				&& (Each != 0 || Video.AddSound((*Scene)->Mixed()))))
			{
				UE_LOG(LogCaptureStage, Error, TEXT("Could not write %s by %s"), *VideoPath, *Encoder);
				return 1;
			}
			if (!bPicture)
			{
				continue;
			}
			if (!CaptureFrames::Write(Pixels, Size, Out, Number))
			{
				UE_LOG(LogCaptureStage, Error, TEXT("Could not write into %s"), *Out);
				return 1;
			}
		}
	}
	if (!Video.Finish())
	{
		UE_LOG(LogCaptureStage, Error, TEXT("The encoder could not make %s"), *VideoPath);
		return 1;
	}
	UE_LOG(LogCaptureStage, Display, TEXT("%d frames of %s (%d scenery, camera at %.1f, %.1f) into %s; %d items not drawn"),
		Frames, *Stage, static_cast<int32>((*Scene)->SceneryCount()), (*Scene)->Camera().X, (*Scene)->Camera().Y, bVideo ? *VideoPath : *Out, Undrawn);
	// What the stage's arrangement brought in: each wave's ordinals issued, and the bodies still about.
	if (const Psypher::FStageEncounter* Arrangement = (*Scene)->Objects() ? (*Scene)->Objects()->Arrangement() : nullptr)
	{
		FString Issued;
		for (const Psypher::FArrangementWave& Wave : Arrangement->State().Waves)
		{
			Issued += FString::Printf(TEXT(" %d/%d:%u"), Wave.Character.ObjType, Wave.Character.VariType, Wave.Issued);
		}
		UE_LOG(LogCaptureStage, Display, TEXT("The arrangement issued%s; %d of its bodies about"), *Issued,
			static_cast<int32>(Arrangement->Issued().size()));
	}
	return 0;
}
