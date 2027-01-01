#include "Formats/Fmbs.h"
#include "Games/GameFiles.h"
#include "Games/RefinedSpriteResource.h"
#include "Games/RefinedStageTalk.h"
#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Interface/BookshelfScreen.h"
#include "Simulation/Npcs/RestaurantCook.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Props/RestaurantBell.h"
#include "Simulation/Random/LibraryRandom.h"
#include "Simulation/StageFloors.h"
#include "Simulation/StageGeometry.h"
#include "Sound/Cri/AtomExLibrary.h"
#include "Sound/Cri/AtomRack.h"
#include "Sound/RefinedSound.h"
#include "Sound/SoundManager.h"
#include "Support/Environment.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"
#include "Support/StepLog.h"

#include <bit>
#include <cstdio>
#include <fstream>
#include <sstream>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	/** Frames for which the pad's logical inputs hold. */
	struct FHold
	{
		int32 Frames;
		std::vector<ELogicalInput> Held = {};
	};

	constexpr ELogicalInput Confirm = ELogicalInput::MenuConfirm, Cancel = ELogicalInput::MenuCancel;

	/** A key pressed at the table, so many frames after the last one. */
	struct FPress
	{
		int32 After;
		ELogicalInput Key = Confirm;
		int32 Frames = 2, Times = 1;
	};

	struct FVisit
	{
		const char* Name;
		int32 Character;
		/** The recipes she knows, and the ingredients in her bag. */
		std::vector<int32> Recipes, Bag;
		/** How long she waits for the cook behind the bell's ring, and walks to him. */
		int32 Waits, Walks;
		std::vector<FPress> Presses;
		const char* Digest;
		/** How often she has eaten the first recipe's dish before. */
		uint8 Eaten = 0;
		/** The recipe whose page is opened to her once she has read that it is taught; no recording has it to compare. */
		int32 Reads = 0;
	};

	// Digests of the original's own frames (PS4 1.01): the player, the bell, the cook with what he has set out and serves,
	// his own state, his menu's with its question's and its messages', the camera, what her meals have given her, her bag
	// and the frame's draws.
	const std::vector<FVisit> Visits = {
		{"meal", 0, {644}, {7, 212}, 370, 22, {{282}, {93}, {50}, {8, Confirm, 2, 2}, {92}, {578}, {76},
			{120, Cancel}, {91}}, "c51635f03b59fbd7"},
		{"left", 0, {644}, {7, 212}, 370, 22, {{282}, {93, Cancel}, {91}}, "f5e04f2681173dcf"},
		{"away", 0, {670}, {33, 212}, 370, 22, {{282}, {93}, {50}, {8, Confirm, 2, 2}, {92}, {578}, {120, Cancel},
			{91}}, "323aeb4d623dcd3f"},
		{"taught", 0, {693}, {212}, 370, 22, {{282}, {93}, {50}, {8}, {92}, {1647, Cancel}, {91}},
			"fe85ac20e4bd0aed"},
		{"learnt", 0, {693}, {212}, 370, 22, {{282}, {93}, {50}, {8}, {92}, {1560}},
			"419c96c846c7a287", 2},
		{"read", 0, {693}, {212}, 370, 22, {{282}, {93}, {50}, {8}, {92}, {1623}, {123}}, "", 2, 678},
		{"hurried", 4, {693}, {212}, 366, 27, {{345}, {93}, {50}, {8}, {92}, {103, Confirm, 1, 1},
			{7, Confirm, 1, 112}, {78, Cancel}, {91}}, "faed445c6ed79a03"},
		{"skipped", 0, {693}, {212}, 370, 22, {{282}, {93}, {50}, {8}, {92}, {102, Cancel}, {424, Cancel}, {91}},
			"96fa60a03cb5b5bc"},
		{"skippedaway", 1, {670}, {33, 212}, 381, 24, {{354}, {93}, {50}, {8, Confirm, 2, 2}, {92}, {102, Cancel},
			{161}, {120, Cancel}, {91}}, "a91c894e3da2f456"},
		{"mercedes", 2, {691}, {216, 35}, 359, 29, {{372}, {93}, {50}, {8, Confirm, 2, 2}, {92}, {1810, Cancel},
			{91}}, "b6c0cb2c755d6a48"},
		{"oswald", 3, {644}, {7, 212}, 375, 22, {{300}, {93}, {50}, {8, Confirm, 2, 2}, {92}, {578}, {76},
			{120, Cancel}, {91}}, "f56eb0523e5631e0"},
	};

	/** The bell hangs above her: her upward slash rings it. Then she walks to the cook, talks and presses. */
	std::vector<FHold> Holds(const FVisit& Visit)
	{
		using enum ELogicalInput;
		std::vector<FHold> Made = {{4}, {3, {Up}}, {2, {Square, Guard, Up}}, {1, {Tap, Up}}, {2, {Up}}, {50},
			{Visit.Waits}, {Visit.Walks, {Right}}, {4}, {2, {Interact, Talk}}};
		for (const FPress& Press : Visit.Presses)
		{
			for (int32 Time = 0; Time < Press.Times; ++Time)
			{
				Made.push_back({Press.After});
				Made.push_back({Press.Frames, {Press.Key}});
			}
		}
		// Her farewell, until she stands again.
		Made.push_back({240});
		return Made;
	}

	FStageCameraLayout Stage()
	{
		FStageFields Fields;
		Fields.CamLimitMin = {-3000, -1500};
		Fields.CamLimitMax = {3000, 400};
		Fields.MasterLoopTimes = 1;
		Fields.MinCameraZoom = 0.8f;
		FFloorFields Floor;
		Floor.Material = 3;
		Floor.Point0 = {-3000, 0};
		Floor.Point1 = {3000, 0};
		Floor.LinkXL = Floor.LinkXR = 100000;
		std::vector<FItem> Items = {{EItemKind::Floor, {}, 0, Floor, {}}};
		FItemTree Tree{{}, {EItemKind::StageTree, {}, 0, FStageTreeFields{}, {{EItemKind::Stage, {}, 0, Fields,
			std::move(Items)}}}};
		auto Layout = BuildStageGeometry(Tree, {});
		REQUIRE(Layout);
		Layout->Walls = FStageWallCollision{};
		return std::move(*Layout);
	}

	/** A stage's arrangement of one bell. */
	FItemTree Arrangement(float X)
	{
		FItemTree Tree;
		FItem& Scroll = Tree.Root.Children.emplace_back();
		Scroll.Fields = FScrollFields{};
		FCharacterFields Row;
		Row.ObjType = FRestaurantBell::Type;
		Row.CreateNum = 1;
		Row.AbsPosUse = true;
		Row.AbsPos = {X, 0.0f};
		Scroll.Children.emplace_back().Fields = Row;
		return Tree;
	}

	/** Each part of a frame's record, by its name, as it is written. */
	class FParts
	{
	public:
		explicit FParts(FOutcome& InOut) : Out(InOut) {}
		void Begin(const std::string& Name)
		{
			End();
			Line += (Line.empty() ? "" : " ") + Name + ":";
			Start = Out.Size();
		}
		std::string Take()
		{
			End();
			return std::move(Line);
		}

	private:
		void End()
		{
			if (Start)
			{
				Line += Out.HexFrom(*Start);
			}
			Start.reset();
		}
		FOutcome& Out;
		std::string Line;
		std::optional<std::size_t> Start;
	};

	void Record(FOutcome& Out, const FRefinedObject& Object)
	{
		const auto& Steps = Object.Steps().Steps();
		const auto Velocity = Object.Velocity();
		const auto& Position = Object.Body.Motion.Position;
		for (const uint16 Step : {Steps[0], Steps[1], Steps[2]})
		{
			Out.U16(Step);
		}
		for (const float Value : {Position[0], Position[1], Velocity[0], Velocity[1], Object.Facing()})
		{
			Out.U32(std::bit_cast<uint32>(Value));
		}
		Out.U16(static_cast<uint16>(Object.Sprite().Animation));
		Out.U32(std::bit_cast<uint32>(Object.Sprite().Time));
		Out.U32(static_cast<uint32>(Object.HitPoints));
		Out.U32(Object.Body.Motion.ContactFlags);
	}

	void RecordCook(FOutcome& Out, const FRestaurantCook& Cook)
	{
		const FCookLine& Line = Cook.Spoken();
		for (const int32 Value : {Cook.ChosenDish(), Cook.ChosenRecipe(), Line.Line, Line.Voice, Line.Length, Line.Shown})
		{
			Out.U32(static_cast<uint32>(Value));
		}
		Out.U8(Line.bWaits ? 1 : 0);
		Out.U8(Line.bStands ? 1 : 0);
		Out.U32(Cook.StateBits());
	}

	void RecordSteps(FOutcome& Out, const FInterfaceScreen& Screen)
	{
		for (std::size_t Level = 0; Level < 3; ++Level)
		{
			Out.U16(Screen.Sequence.Steps()[Level]);
		}
	}

	void RecordMenu(FOutcome& Out, const FStageScreens& Screens)
	{
		const FCookMenu& Menu = Screens.Cook;
		RecordSteps(Out, Menu);
		const bool bUp = Menu.Step() != ScreenStep::Closed;
		Out.U32(bUp ? static_cast<uint32>(Menu.Result) : 0);
		Out.U8(bUp ? static_cast<uint8>(Menu.Page()) : 0);
		Out.U32(bUp ? static_cast<uint32>(Menu.Line()) : 0);
		RecordSteps(Out, Screens.Question);
		RecordSteps(Out, Screens.Message);
	}

	/** The oracle's character lane: the camera's view about its place. */
	FStageCameraBounds Lane(const FStageCameraPose& Pose)
	{
		const float Across = 400.0f / Pose.Zoom, Down = 224.0f / Pose.Zoom;
		return {Pose.X - Across, Pose.Y - Down, Pose.X + Across, Pose.Y + Down};
	}

	void RecordCamera(FOutcome& Out, const FRefinedObjects& Objects, const FRefinedPlayer& Player)
	{
		const FStageCameraPose& Pose = Objects.Camera().Pose();
		const auto& Offset = Objects.Camera().Sequence.Shake.Offset();
		const FPlayerCameraTracking& Tracking = Player.CameraTracking;
		for (const float Value : {Pose.X, Pose.Y, Pose.Zoom, Offset[0], Offset[1]})
		{
			Out.U32(std::bit_cast<uint32>(Value));
		}
		Out.U32(static_cast<uint32>(Tracking.Framing));
		Out.U32(static_cast<uint32>(Tracking.Side));
		for (const float Value : {Tracking.Pose.X, Tracking.Pose.Y, Tracking.Pose.Zoom})
		{
			Out.U32(std::bit_cast<uint32>(Value));
		}
	}

	FSpriteAnimationSet Sprites(const FGameFiles& Files, std::string_view Path)
	{
		const auto File = Files.Read(Path);
		REQUIRE(File);
		auto Set = ReadFmbs(*File);
		REQUIRE(Set);
		return std::move(*Set);
	}
}

TEST_CASE("The travelling restaurant seats, serves and bids the player farewell as in the original", "[Restaurant][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	const auto SoundFile = Files->Read("Sound/os_sound.acf");
	REQUIRE(SoundFile);
	const auto SoundConfiguration = Cri::FSoundConfiguration::Parse(*SoundFile);
	REQUIRE(SoundConfiguration);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const FSpriteAnimationSet Effects = Sprites(*Files, "OnMemory/REHD_Effect.mbs");
	const FSpriteAnimationSet OnMemory = Sprites(*Files, "OnMemory/REHD_OnMemory.mbs");
	const FSpriteAnimationSet Interface = Sprites(*Files, "GUI/REHD_Interface.mbs");
	const FSpriteAnimationSet Kitchen = Sprites(*Files, "GUI/REHD_Kitchin.mbs");
	const FSpriteAnimationSet Dishes = Sprites(*Files, "Character/REHD_Restaurant.mbs");
	FCharacterFields BellRow;
	BellRow.ObjType = FRestaurantBell::Type;
	const FSpriteAnimationSet BellBody = Sprites(*Files, RefinedActorAssets(BellRow)->Animation);
	// A folder to write each visit's frames to, to set beside the oracle's.
	const std::optional<std::string> DumpFolder = EnvironmentValue("PSYPHER_RESTAURANT_DUMP");

	for (const FVisit& Visit : Visits)
	{
		DYNAMIC_SECTION(Visit.Name)
		{
			FStageCameraLayout Geometry = Stage();
			Simulation::FMersenneTwister Random;
			Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
			FCharacterFields PlayerRow;
			PlayerRow.ObjType = 2;
			PlayerRow.VariType = Visit.Character;
			const FSpriteAnimationSet PlayerBody = Sprites(*Files, RefinedActorAssets(PlayerRow)->Animation);
			const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(Visit.Character, PlayerBody, *Parameters, Random);
			FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
			Objects.SetEffectAnimations(&Effects);
			Objects.SetItemAnimations(&OnMemory);
			Objects.Screens.SetAnimations(&Interface);
			Objects.Screens.Cook.SetKitchen(&Kitchen);
			Objects.SetDishAnimations(&Dishes, nullptr);
			Objects.Add(*Player);
			Player->Enter(0, 0, 1, 0);
			Player->EnterCamera(Objects.Camera());
			Objects.CameraMoved();
			Objects.MeasureLane = [](const FStageCameraViews& Views) { return std::optional(Lane(Views.Pose)); };
			for (const int32 Recipe : Visit.Recipes)
			{
				constexpr int32 FirstCounted = 573;
				Player->Progress.Acquired.Counts[static_cast<std::size_t>(Recipe - FirstCounted)] = 1;
			}
			constexpr int32 FirstRecipe = 643;
			Player->Progress.DishesEaten[static_cast<std::size_t>(Visit.Recipes.front() - FirstRecipe)] = Visit.Eaten;

			Cri::FAtomRack Rack(Cri::AtomSpeakers, 48000, 8);
			Cri::FAtomExLibrary Library(Rack, *SoundConfiguration, "FX_NONE");
			FSoundManager Manager(Library);
			FRefinedSound Sound(Manager, 0);
			auto TalkFiles = LoadStageTalk(*Files, EReleaseId::PlayStation4Europe, *Parameters, "", {}, true);
			REQUIRE(TalkFiles);
			constexpr uint32 CharacterView = 3;
			Presentation::FStageConversations Talks(Objects, std::move(*TalkFiles), Sound, CharacterView);
			Talks.bSpeakersAnswer = true;
			Objects.Conversations = &Talks;

			const FItemTree Tree = Arrangement(80.0f);
			const FStageProgress Progress;
			FArrangementPreparation Preparation;
			Preparation.Type16Enabled = true;
			Preparation.Progress = 3;
			FStageEncounter Encounter(Objects, FArrangementEncounter::Prepare(Tree, Preparation, Progress, *Parameters,
				OriginalBelialScoreTime(EReleaseId::PlayStation4Europe)), FStageEncounterSetting{},
				[&BellBody](int32, int32) { return &BellBody; });
			Objects.Encounter = &Encounter;
			Encounter.Enter();
			REQUIRE(Encounter.Issued().size() == 1);

			std::vector<FHold> Played = Holds(Visit);
			if (DumpFolder)
			{
				Played.clear();
				std::ifstream Replay(*DumpFolder + "/" + Visit.Name + ".rec");
				for (std::string Line; std::getline(Replay, Line);)
				{
					FHold& Hold = Played.emplace_back();
					Hold.Frames = 1;
					std::istringstream Keys(Line.substr(0, Line.find('|')));
					for (std::string Key; std::getline(Keys, Key, ',');)
					{
						Hold.Held.push_back(static_cast<ELogicalInput>(std::stoi(Key)));
					}
				}
			}
			FLogicalInputs Inputs;
			Talks.SetInputs(&Inputs);
			FILE* Dump = nullptr;
			if (DumpFolder)
			{
				Dump = OpenStepLog(*DumpFolder + "/" + Visit.Name + ".port");
				REQUIRE(Dump != nullptr);
			}
			FOutcome Out;
			int32 Frame = 0, TableFrames = 0;
			std::optional<int32> PageRead;
			for (const FHold& Hold : Played)
			{
				FLogicalInputs::FHeld Held;
				for (const ELogicalInput Input : Hold.Held)
				{
					Held.set(static_cast<std::size_t>(Input));
				}
				for (int32 Count = 0; Count < Hold.Frames; ++Count, ++Frame)
				{
					if (Frame == 1)
					{
						for (const int32 Item : Visit.Bag)
						{
							Player->StoreItem(Item, 0);
						}
					}
					Inputs.Advance(Held);
					Player->SetFrame({&Inputs, true});
					Simulation::FMersenneTwister Before = Random;
					const uint16 ActionBefore = Player->Action();
					Objects.Frame();
					// At the table her keyframes lay her parts among the layers, elsewhere they sort them.
					if (Player->Action() == ActionBefore)
					{
						using namespace Simulation::SpriteFlags;
						const bool bAtTable = PlayerAction::Seated <= ActionBefore && ActionBefore <= PlayerAction::GettingUp;
						TableFrames += bAtTable ? 1 : 0;
						CHECK((Player->Sprite().Flags & (OffsetPriority | OffsetDepth)) == (bAtTable ? OffsetPriority : OffsetDepth));
					}
					// The stage manager's play begins behind the first frame.
					Objects.MenuInputs = &Inputs;
					if (const auto& Page = Objects.Screens.TextPage; Page != nullptr && Page->Reading() != nullptr)
					{
						PageRead = Page->Reading()->Entry();
					}
					uint32 Draws = 0;
					for (; !(Before == Random); ++Draws)
					{
						Before.Next();
					}
					FParts Parts(Out);
					Parts.Begin("player");
					Record(Out, *Player);
					int32 Index = 0;
					const FRestaurantCook* Cook = nullptr;
					Objects.ForEach([&](FRefinedObject& Object)
					{
						if (Object.IsPlayer() || Object.Ended())
						{
							return;
						}
						Parts.Begin("body" + std::to_string(Index++));
						Out.U32(static_cast<uint32>(Object.ObjectType));
						Record(Out, Object);
						if (const FRefinedNpc* Npc = Object.AsNpc())
						{
							Cook = static_cast<const FRestaurantCook*>(Npc);
						}
					});
					Parts.Begin("cook");
					if (Cook != nullptr)
					{
						RecordCook(Out, *Cook);
					}
					Parts.Begin("menu");
					RecordMenu(Out, Objects.Screens);
					Parts.Begin("camera");
					RecordCamera(Out, Objects, *Player);
					Parts.Begin("growth");
					Out.U32(static_cast<uint32>(Player->Level()));
					Out.U32(static_cast<uint32>(Player->Experience));
					Out.U32(static_cast<uint32>(Player->EatenHitPoints));
					Parts.Begin("display");
					const FExperienceGauge& Shown = Objects.Screens.Experience;
					Out.U8(Shown.WindowAlpha());
					Out.U32(static_cast<uint32>(Shown.StaysFor()));
					Out.U32(static_cast<uint32>(Shown.ShownLevel()));
					Out.U32(std::bit_cast<uint32>(Shown.ShownExperience()));
					Parts.Begin("bag");
					for (const FInventoryItem& Item : Player->Inventory.Items())
					{
						Out.U32(static_cast<uint32>(Item.Item));
						Out.U32(static_cast<uint32>(Item.Count));
					}
					Parts.Begin("draws");
					Out.U32(Draws);
					if (Dump != nullptr)
					{
						std::fprintf(Dump, "%s\n", Parts.Take().c_str());
					}
				}
			}
			if (Dump != nullptr)
			{
				std::fclose(Dump);
			}
			if (Visit.Reads != 0)
			{
				CHECK(PageRead == *FInventoryProgress::TextPlace(Visit.Reads) * FBookReading::Levels);
				continue;
			}
			CHECK_FALSE(PageRead);
			CHECK(Out.Digest() == Visit.Digest);
			CHECK(0 < TableFrames);
		}
	}
}
