#include "Formats/Fmbs.h"
#include "Games/GameFiles.h"
#include "Games/RefinedSpriteResource.h"
#include "Games/RefinedStageTalk.h"
#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Npcs/RefinedNpc.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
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
#include "Support/TipsTold.h"

#include <bit>
#include <cstdio>
#include <fstream>
#include <map>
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

	/** A visit to one of the stage's merchants: who stands there, their shop, the scene they speak in and their name in
	 * it, and who comes with how many coins. */
	struct FVisit
	{
		const char* Name;
		int32 Character, Kind, Variant, Shop;
		const char* Scene;
		const char* Label;
		const char* Sheet;
		int32 Coins;
		std::vector<FHold> Holds;
		const char* Digest;
		/** An item box stands beside the merchant. */
		bool bBoxBeside = false;
		/** What the stage gives her, each before a frame. */
		std::vector<std::array<int32, 2>> Gifts = {};
		/** Where the arrangement places the one she speaks to; a box beside it is as high. */
		std::array<float, 2> Place = {120.0f, 0.0f};
	};

	/** Where an item box beside a merchant stands. */
	constexpr float BoxPlace = 420.0f;
	constexpr int32 ItemBoxKind = 34, ItemBoxLook = 3;
	/** Where a thing given her is taken from. */
	constexpr std::array<float, 2> GivenAt = {60.0f, -80.0f};

	/** What her bag holds, each thing with its grade, and her item box; and what she has found before of what waits for
	 * that. */
	constexpr int32 Bag[][2] = {{212, 0}, {33, 0}, {216, 0}, {382, 2}, {250, 0}};
	constexpr int32 Stored[][2] = {{33, 0}, {217, 0}, {381, 1}, {250, 0}};
	constexpr int32 FoundBefore = 322;

	// Digests of the original's own frames (PS4 1.01): the player, the merchant and an item box as any speakers, what is
	// made during play, the shop's screens, her bag and her box beside each other, the item menu with the question's and
	// the message's windows and the stage's own hold, the camera, her coins, her bag, her box and the frame's draws.
	using I = ELogicalInput;
	const std::vector<FVisit> Visits = {
		{"pooka", 0, 39, 1, 9, "EventTxt/A4_1_3.ODB", "vendor_pooka02", "msgsheet/DramaMsg_GWE4.fms", 5000,
			{{20}, {2, {I::MenuConfirm, I::Talk}}, {60}, {2, {I::MenuCancel}}, {30}, {2, {I::MenuDown}}, {8},
			{2, {I::MenuConfirm}}, {131}, {2, {I::MenuSquare}}, {38}, {2, {I::MenuSquare}}, {38}, {2, {I::MenuCancel}},
			{38}, {2, {I::MenuRight}}, {18}, {2, {I::MenuSquare}}, {38}, {2, {I::MenuConfirm}}, {62},
			{2, {I::MenuConfirm}}, {113}, {2, {I::MenuConfirm}}, {62}, {2, {I::MenuCancel}}, {44}, {2, {I::MenuView}},
			{92}, {2, {I::MenuDown}}, {18}, {2, {I::MenuSquare}}, {38}, {2, {I::MenuConfirm}}, {278}}, "372c0c4ff2c133c1"},
		{"village", 0, 39, 0, 112, "EventTxt/G6_1_1.ODB", "vendor_pooka", "msgsheet/DramaMsg_COMMON.fms", 60,
			{{20}, {2, {I::MenuConfirm, I::Talk}}, {60}, {2, {I::MenuCancel}}, {30}, {2, {I::MenuConfirm}}, {102},
			{1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7},
			{1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7},
			{1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7},
			{1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7},
			{1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {5}, {2, {I::MenuConfirm}}, {432}}, "e35034a3707abf99"},
		{"merchant", 1, 35, 0, 24, "EventTxt/B2_1_4.ODB", "vendor_name", "msgsheet/DramaMsg_COR2.fms", 5000,
			{{20}, {2, {I::MenuConfirm, I::Talk}}, {23}, {2, {I::MenuCancel}}, {30}, {2, {I::MenuConfirm}}, {117},
			{2, {I::MenuDown}}, {138}, {2, {I::MenuDown}}, {76}, {1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7},
			{1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7},
			{1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {5}, {2, {I::MenuConfirm}}, {62},
			{2, {I::MenuCancel}}, {53}, {2, {I::MenuLeft}}, {18}, {2, {I::MenuLeft}}, {58}, {1, {I::MenuDown}}, {7},
			{1, {I::MenuDown}}, {7}, {1, {I::MenuDown}}, {7}, {1, {I::MenuDown}}, {141}, {2, {I::MenuUp}}, {20},
			{2, {I::MenuConfirm}}, {86}, {2, {I::MenuConfirm}}, {581}}, "4e9f9da752a17e2a"},
		{"ghost", 0, 36, 0, 19, "EventTxt/A7_3_2.ODB", "vendor_ghost", "msgsheet/DramaMsg_GWE_REST7.fms", 5000,
			{{20}, {2, {I::MenuConfirm, I::Talk}}, {52}, {2, {I::MenuCancel}}, {30}, {2, {I::MenuConfirm}}, {270},
			{2, {I::MenuConfirm}}, {62}, {2, {I::MenuConfirm}}, {695}}, "6aabb98b86447b8c"},
		{"ghostware", 0, 36, 0, 19, "EventTxt/A7_3_2.ODB", "vendor_ghost", "msgsheet/DramaMsg_GWE_REST7.fms", 5000,
			{{20}, {2, {I::MenuConfirm, I::Talk}}, {52}, {2, {I::MenuCancel}}, {30}, {2, {I::MenuConfirm}}, {71},
			{2, {I::MenuDown}}, {233}, {2, {I::MenuDown}}, {151}, {1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {11},
			{2, {I::MenuConfirm}}, {62}, {2, {I::MenuConfirm}}, {617}}, "fd4a39ae7fa7b322"},
		{"goblin", 1, 37, 0, 30, "EventTxt/B3_3_1.ODB", "vendor_goblin", "msgsheet/DramaMsg_COR_REST3.fms", 5000,
			{{20}, {2, {I::MenuConfirm, I::Talk}}, {47}, {2, {I::MenuCancel}}, {30}, {2, {I::MenuConfirm}}, {284},
			{2, {I::MenuUp}}, {60}, {2, {I::MenuUp}}, {130}, {2, {I::MenuCancel}}, {117}, {2, {I::MenuDown}}, {8},
			{2, {I::MenuConfirm}}, {138}, {2, {I::MenuCancel}}, {81}, {2, {I::MenuDown}}, {18}, {2, {I::MenuDown}},
			{18}, {2, {I::MenuConfirm}}, {421}}, "a17256b71f8d5169"},
		{"town", 0, 38, 1, 4, "EventTxt/A2_3_1.ODB", "vendor_npc02", "msgsheet/DramaMsg_GWE_REST2.fms", 5000,
			{{20}, {2, {I::MenuConfirm, I::Talk}}, {95}, {2, {I::MenuCancel}}, {30}, {2, {I::MenuConfirm}}, {91},
			{2, {I::MenuDown}}, {75}, {2, {I::MenuConfirm}}, {83}, {2, {I::MenuConfirm}}, {642}}, "30e2caee266b8e0f"},
		{"towncor", 1, 38, 0, 29, "EventTxt/B3_3_2.ODB", "vendor_npc01", "msgsheet/DramaMsg_COR_REST3.fms", 5000,
			{{20}, {2, {I::MenuConfirm, I::Talk}}, {138}, {2, {I::MenuCancel}}, {30}, {2, {I::MenuConfirm}}, {91},
			{2, {I::MenuUp}}, {75}, {1, {I::MenuRight}}, {31}, {2, {I::MenuConfirm}}, {62}, {2, {I::MenuConfirm}},
			{642}}, "d73adae8b8e682fc"},
		{"box", 0, ItemBoxKind, ItemBoxLook, 0xffff, "", "", "msgsheet/DramaMsg_GWE4.fms", 5000,
			{{20}, {2, {I::MenuConfirm, I::Talk}}, {88}, {2, {I::MenuConfirm}}, {18}, {2, {I::MenuConfirm}}, {18},
			{1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7},
			{1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7},
			{1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {30}, {2, {I::MenuConfirm}}, {18}, {2, {I::MenuDown}}, {11},
			{2, {I::MenuConfirm}}, {10}, {2, {I::MenuUp}}, {11}, {2, {I::MenuNext}}, {11}, {2, {I::MenuBack}}, {11},
			{2, {I::MenuUp}}, {11}, {2, {I::MenuConfirm}}, {10}, {2, {I::MenuUp}}, {11}, {2, {I::MenuConfirm}}, {18},
			{1, {I::MenuLeft}}, {7}, {1, {I::MenuLeft}}, {7}, {1, {I::MenuLeft}}, {7}, {1, {I::MenuLeft}}, {7},
			{1, {I::MenuLeft}}, {7}, {1, {I::MenuLeft}}, {7}, {1, {I::MenuLeft}}, {7}, {1, {I::MenuLeft}}, {30},
			{2, {I::MenuUp}}, {11}, {2, {I::MenuConfirm}}, {10}, {2, {I::MenuDown}}, {11}, {2, {I::MenuConfirm}}, {10},
			{2, {I::MenuTriangle}}, {10}, {2, {I::MenuCancel}}, {447}}, "ae917988fd127abf"},
		{"boxshop", 0, 39, 1, 9, "EventTxt/A4_1_3.ODB", "vendor_pooka02", "msgsheet/DramaMsg_GWE4.fms", 5000,
			{{20}, {2, {I::MenuConfirm, I::Talk}}, {100}, {2, {I::MenuCancel}}, {40}, {2, {I::MenuDown}}, {10},
			{2, {I::MenuDown}}, {10}, {2, {I::MenuConfirm}}, {72}, {2, {I::MenuConfirm}}, {18}, {1, {I::MenuRight}},
			{7}, {1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7}, {1, {I::MenuRight}},
			{7}, {1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {7}, {1, {I::MenuRight}}, {43}, {2, {I::MenuConfirm}},
			{18}, {2, {I::MenuCancel}}, {52}, {2, {I::MenuUp}}, {10}, {2, {I::MenuConfirm}}, {101},
			{2, {I::MenuTriangle}}, {62}, {2, {I::MenuSquare}}, {38}, {2, {I::MenuDown}}, {11}, {2, {I::MenuSquare}},
			{38}, {2, {I::MenuConfirm}}, {52}, {2, {I::MenuConfirm}}, {39}, {2, {I::MenuTriangle}}, {52},
			{2, {I::MenuView}}, {38}, {2, {I::MenuTriangle}}, {51}, {2, {I::MenuCancel}}, {90}, {2, {I::MenuDown}},
			{10}, {2, {I::MenuDown}}, {10}, {2, {I::MenuConfirm}}, {434}}, "4bc94c911bf4658f", true},
		// A bigger bag, then two things held up in turn, with no one in her reach.
		{"gifts", 0, ItemBoxKind, ItemBoxLook, 0xffff, "", "", "msgsheet/DramaMsg_GWE4.fms", 5000,
			{{215}, {2, {I::MenuConfirm}}, {275}, {2, {I::MenuConfirm}}, {176}, {2, {I::MenuConfirm}}, {18}}, "1d7160892962c597", false, {{40, 371}, {260, 616}, {262, 704}}, {900.0f, 0.0f}},
		// Placed above the floor, a merchant and a box stand on it from their first frame.
		{"raised", 0, 36, 0, 19, "EventTxt/A7_3_2.ODB", "vendor_ghost", "msgsheet/DramaMsg_GWE_REST7.fms", 5000,
			{{30}}, "157fdef5e1236ab7", true, {}, {120.0f, -400.0f}},
	};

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

	FItemTree Arrangement(const FVisit& Visit)
	{
		FItemTree Tree;
		FItem& Scroll = Tree.Root.Children.emplace_back();
		Scroll.Fields = FScrollFields{};
		FCharacterFields Row;
		Row.Npc = true;
		Row.ObjType = Visit.Kind;
		Row.VariType = Visit.Variant;
		Row.CreateNum = 1;
		Row.AbsPosUse = true;
		Row.AbsPos = Visit.Place;
		Row.NpcLabel = Visit.Label;
		Row.NpcShopIndex = static_cast<uint16>(Visit.Shop);
		Scroll.Children.emplace_back().Fields = Row;
		if (Visit.bBoxBeside)
		{
			Row.ObjType = ItemBoxKind;
			Row.VariType = ItemBoxLook;
			Row.AbsPos = {BoxPlace, Visit.Place[1]};
			Row.NpcLabel = "";
			Row.NpcShopIndex = 0xffff;
			Scroll.Children.emplace_back().Fields = Row;
		}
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

	void RecordSpeaker(FOutcome& Out, FRefinedNpc& Npc, const Presentation::FStageConversations& Talks)
	{
		Record(Out, Npc);
		Out.U32(Npc.Talk().Request);
		Out.U32(Npc.Talk().Phase);
		Out.U8(static_cast<uint8>(Npc.HeadSlot));
		Out.U8(Npc.bTurned ? 1 : 0);
		for (const float Value : {Npc.Mark.Opacity, Npc.Mark.Target})
		{
			Out.U32(std::bit_cast<uint32>(Value));
		}
		const Simulation::FSprite& Mouth = *Npc.SpriteAt(1);
		Out.U16(static_cast<uint16>(Mouth.Animation));
		Out.U32(std::bit_cast<uint32>(Mouth.Time));
		Out.U8((Mouth.Flags & Simulation::SpriteFlags::Hidden) != 0 ? 1 : 0);
		Out.U8(Talks.ScenePlays(Npc) ? 1 : 0);
		Out.U32(Talks.SceneClock(Npc));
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

	void RecordScreen(FOutcome& Out, const FInterfaceScreen& Screen, int32 State)
	{
		for (std::size_t Level = 0; Level < 3; ++Level)
		{
			Out.U16(Screen.Sequence.Steps()[Level]);
		}
		Out.U32(static_cast<uint32>(State));
	}

	void RecordSteps(FOutcome& Out, const FInterfaceScreen& Screen)
	{
		for (std::size_t Level = 0; Level < 3; ++Level)
		{
			Out.U16(Screen.Sequence.Steps()[Level]);
		}
	}

	/** The shop and its four parts, as they stand or as none do. */
	void RecordShop(FOutcome& Out, const FShopScreen* Shop)
	{
		if (Shop == nullptr)
		{
			for (int32 Byte = 0; Byte < 11; ++Byte)
			{
				Out.U8(0);
			}
			for (int32 Part = 0; Part < 4; ++Part)
			{
				Out.U16(ScreenStep::Closed);
				Out.U16(0);
				Out.U16(0);
				Out.U32(0);
			}
			return;
		}
		const FShopWares& Wares = Shop->Wares;
		RecordScreen(Out, *Shop, Shop->Total);
		Out.U8(Shop->bPaid ? 1 : 0);
		RecordScreen(Out, Shop->Purse, 0);
		RecordScreen(Out, Shop->Choice, static_cast<int32>(Shop->Choice.Chosen));
		RecordScreen(Out, Wares, static_cast<int32>(Wares.Result));
		RecordScreen(Out, Shop->Sale, 0);
		Out.U32(static_cast<uint32>(Wares.Lines().size()));
		Out.U32(static_cast<uint32>(Wares.Line()));
		Out.U32(static_cast<uint32>(Wares.Counted()));
		for (const int32 Pieces : Wares.Pieces())
		{
			Out.U8(static_cast<uint8>(Pieces));
		}
		Out.U32(static_cast<uint32>(Shop->Sale.Count()));
	}

	/** Her bag beside an item box, as they stand or as they are not there. */
	void RecordExchange(FOutcome& Out, const FExchangeScreen* Exchange)
	{
		if (Exchange == nullptr)
		{
			for (int32 Level = 0; Level < 3; ++Level)
			{
				Out.U16(0);
			}
			return;
		}
		RecordScreen(Out, *Exchange, static_cast<int32>(Exchange->Box.BoxOf));
		Out.U8(Exchange->FromBag() ? 1 : 0);
		for (const FItemBag* View : {&Exchange->Bag, &Exchange->Box})
		{
			RecordScreen(Out, *View, static_cast<int32>(View->Key));
			for (const int32 Value : {View->Page, View->Row, View->Column()})
			{
				Out.U32(static_cast<uint32>(Value));
			}
		}
	}

	void RecordItems(FOutcome& Out, const FPlayerInventory& Inventory)
	{
		for (const FInventoryItem& Item : Inventory.Items())
		{
			Out.U32(static_cast<uint32>(Item.Item));
			Out.U32(static_cast<uint32>(Item.Count));
			Out.U8(static_cast<uint8>(Item.Grade));
		}
	}

	void RecordMenu(FOutcome& Out, const FRefinedObjects& Objects)
	{
		RecordScreen(Out, Objects.Screens.Menu, static_cast<int32>(Objects.Screens.Menu.State));
		RecordSteps(Out, Objects.Screens.Question);
		RecordSteps(Out, Objects.Screens.Message);
		const auto& Steps = Objects.StageSteps().Steps();
		Out.U16(Steps[0]);
		Out.U16(Steps[1]);
		// The stage goes on behind the shop.
		constexpr uint32 GoesOn = 5, WholeHeld = 4, ObjectsHeld = 3;
		constexpr uint16 ScreenUp = 6;
		Out.U32(Objects.HeldWhole() ? WholeHeld : Objects.HeldForMenu() ? ObjectsHeld
			: Steps[0] == ScreenUp ? GoesOn : 0u);
	}

	/** The inputs a recording of the original held, frame by frame. */
	std::vector<FHold> Recorded(const std::string& Path)
	{
		std::vector<FHold> Played;
		std::ifstream Replay(Path);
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
		return Played;
	}
}

TEST_CASE("The stage's merchants welcome the player, sell to her and buy from her as in the original", "[Npc][Shop][GameData]")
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
	// A folder of the oracle's recordings, each visit played from its own there and written beside it.
	const std::optional<std::string> DumpFolder = EnvironmentValue("PSYPHER_SHOP_DUMP");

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
			Objects.Add(*Player);
			Player->Enter(0, 0, 1, 0);
			Player->EnterCamera(Objects.Camera());
			Player->Inventory.Gold = Visit.Coins;
			Player->Progress.FindEquipment(FoundBefore);
			TellEveryTip(*Player);
			Objects.CameraMoved();
			Objects.MeasureLane = [](const FStageCameraViews& Views) { return std::optional(Lane(Views.Pose)); };

			Cri::FAtomRack Rack(Cri::AtomSpeakers, 48000, 8);
			Cri::FAtomExLibrary Library(Rack, *SoundConfiguration, "FX_NONE");
			FSoundManager Manager(Library);
			FRefinedSound Sound(Manager, 0);
			const FItemTree Tree = Arrangement(Visit);
			std::map<int32, FSpriteAnimationSet> Bodies;
			for (const FItem& Speaker : Tree.Root.Children[0].Children)
			{
				const FCharacterFields& Row = std::get<FCharacterFields>(Speaker.Fields);
				const FRefinedActorAssets* Assets = RefinedActorAssets(Row);
				REQUIRE(Assets != nullptr);
				Bodies.emplace(Row.ObjType, Sprites(*Files, Assets->Animation));
			}
			const std::vector<FStageTalkScene> Scenes = {{Visit.Scene, Visit.Kind != ItemBoxKind}};
			auto TalkFiles = LoadStageTalk(*Files, EReleaseId::PlayStation4Europe, *Parameters, Visit.Sheet, Scenes, true);
			INFO((TalkFiles ? std::string() : TalkFiles.Error().Message));
			REQUIRE(TalkFiles);
			constexpr uint32 CharacterView = 3;
			Presentation::FStageConversations Talks(Objects, std::move(*TalkFiles), Sound, CharacterView);
			Talks.bSpeakersAnswer = true;
			Objects.Conversations = &Talks;

			FStageEncounterSetting Setting;
			Setting.SpeakerBodies = [&Bodies](int32 Kind, int32) { return &Bodies.at(Kind); };
			Setting.SpeakerScene = [&Visit](const FCharacterFields& Speaker)
			{
				return std::string(Speaker.ObjType != ItemBoxKind ? Visit.Scene : "");
			};
			const FStageProgress Progress;
			// Far enough into the story for an item box to stand where one does.
			FArrangementPreparation Preparation;
			Preparation.Progress = 3;
			FStageEncounter Encounter(Objects, FArrangementEncounter::Prepare(Tree, Preparation, Progress,
				*Parameters, OriginalBelialScoreTime(EReleaseId::PlayStation4Europe)), std::move(Setting), {});
			Objects.Encounter = &Encounter;
			Encounter.Enter();
			REQUIRE(Encounter.Issued().size() == (Visit.bBoxBeside ? 2u : 1u));

			FLogicalInputs Inputs;
			Talks.SetInputs(&Inputs);
			FILE* Dump = nullptr;
			if (DumpFolder)
			{
				Dump = OpenStepLog(*DumpFolder + "/" + Visit.Name + ".port");
				REQUIRE(Dump != nullptr);
			}
			FOutcome Out;
			int32 Frame = 0;
			for (const FHold& Hold : DumpFolder ? Recorded(*DumpFolder + "/" + Visit.Name + ".rec") : Visit.Holds)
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
						for (const auto& [Item, Grade] : Bag)
						{
							Player->StoreItem(Item, static_cast<int8>(Grade));
						}
						for (const auto& [Item, Grade] : Stored)
						{
							Player->ItemBox().Store({Item, static_cast<int8>(Grade)}, false);
						}
					}
					Inputs.Advance(Held);
					Player->SetFrame({&Inputs, true});
					for (const auto& [Given, Item] : Visit.Gifts)
					{
						if (Given == Frame)
						{
							Player->ReceiveItem(Item, 0, GivenAt);
						}
					}
					Simulation::FMersenneTwister Before = Random;
					Objects.Frame();
					// The stage manager's play begins behind the first frame.
					Objects.MenuInputs = &Inputs;
					uint32 Draws = 0;
					for (; !(Before == Random); ++Draws)
					{
						Before.Next();
					}
					FParts Parts(Out);
					Parts.Begin("player");
					Record(Out, *Player);
					Parts.Begin("vendor");
					RecordSpeaker(Out, *Encounter.Issued().front()->AsNpc(), Talks);
					if (Visit.bBoxBeside)
					{
						Parts.Begin("other");
						RecordSpeaker(Out, *Encounter.Issued().back()->AsNpc(), Talks);
					}
					int32 Index = 0;
					Objects.ForEach([&](FRefinedObject& Object)
					{
						if (Object.IsPlayer() || Object.AsNpc() != nullptr || Object.Ended())
						{
							return;
						}
						Parts.Begin("made" + std::to_string(Index++));
						Out.U32(static_cast<uint32>(-Object.ObjectType));
						Record(Out, Object);
						if (Object.ObjectType == FWorldItem::Type)
						{
							const auto& Item = static_cast<const FWorldItem&>(Object);
							Out.U32(static_cast<uint32>(Item.Item()));
							Out.U8(static_cast<uint8>(Item.Grade()));
							Out.U8(Item.Bounces());
						}
					});
					Parts.Begin("shop");
					RecordShop(Out, Objects.Screens.Shop.get());
					Parts.Begin("exchange");
					RecordExchange(Out, Objects.Screens.Exchange.get());
					Parts.Begin("menu");
					RecordMenu(Out, Objects);
					Parts.Begin("camera");
					RecordCamera(Out, Objects, *Player);
					Parts.Begin("gold");
					Out.U32(static_cast<uint32>(Player->Inventory.Gold));
					Parts.Begin("bag");
					RecordItems(Out, Player->Inventory);
					Parts.Begin("box");
					RecordItems(Out, Player->ItemBox());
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
			CHECK(Out.Digest() == Visit.Digest);
		}
	}
}
