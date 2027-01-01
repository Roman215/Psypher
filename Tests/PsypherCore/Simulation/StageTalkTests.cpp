#include "Formats/Fmbs.h"
#include "Games/GameFiles.h"
#include "Games/RefinedSpriteResource.h"
#include "Games/RefinedStageTalk.h"
#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Npcs/SceneSwitch.h"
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

#include <bit>
#include <cstdio>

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

	/** A speaker of the stage's arrangement: its kind and variant, where it stands, the scene its talk plays and its name
	 * in it, how far it wanders, its height and whether it is never spoken to. */
	struct FSpeaker
	{
		int32 Kind = 0, Variant = 0;
		float X = 0.0f;
		const char* Scene = "";
		const char* Name = "";
		float Walk = 0.0f;
		float Y = 0.0f;
		int32 React = 0;
	};

	struct FTalkScript
	{
		const char* Name;
		std::vector<FSpeaker> Speakers;
		std::vector<FHold> Holds;
		const char* Digest;
		int32 Character = 0;
		const char* Sheet = "msgsheet/DramaMsg_GWE1.fms";
	};

	constexpr int32 Brigand = 4, Dwarf = 7, Goblin = 11, Ghost = 12, CoinSpeaker = 19;
	constexpr const char* Valentine = "EventTxt/A1_1_2.ODB";
	const std::vector<ELogicalInput> Talk{ELogicalInput::Interact, ELogicalInput::Talk}, Cancel{ELogicalInput::MenuCancel},
		Jumps{ELogicalInput::Jump, ELogicalInput::Cross}, Right{ELogicalInput::Right}, Left{ELogicalInput::Left},
		CancelAndJump{ELogicalInput::MenuCancel, ELogicalInput::Jump, ELogicalInput::Cross};

	/** Two dwarfs who talk between themselves, and the spot before them that sets their chatter off. */
	std::vector<FSpeaker> Dwarfs(const char* Scene, int32 React)
	{
		return {{Dwarf, 1, 350.0f, "", "dwarfA", 0.0f, 0.0f, 1}, {Dwarf, 0, 490.0f, "", "dwarfB", 0.0f, 0.0f, 1},
			{FSceneSwitch::NpcNumber, 0, 420.0f, Scene, "switch", 0.0f, -137.0f, React}};
	}
	const std::vector<FSpeaker> Passing = Dwarfs("EventTxt/A1_1_1.ODB", 1), Asked = Dwarfs("EventTxt/A2_1_1.ODB", 0);
	constexpr const char* AskedLines = "msgsheet/DramaMsg_GWE2.fms";

	// Digests of the original's own frames (PS4 1.01): the player, each speaker with its talk, its head, its mark and its
	// mouth, and its scene's clock (of the residents' chatter whether she may set it off too), then the camera, the
	// frame's draws and where the balloons stand.
	const std::vector<FTalkScript> Scripts = {
		{"brigand", {{Brigand, 0, 120.0f, Valentine, "brigand"}}, {{20}, {2, Talk}, {2400}},
			"81184655fd5fe8c8"},
		{"skip", {{Brigand, 0, 120.0f, Valentine, "brigand"}}, {{20}, {2, Talk}, {200}, {4, Cancel}, {260}},
			"bbd35c8d455e91e8"},
		{"wander", {{Brigand, 0, 260.0f, Valentine, "brigand", 300.0f}}, {{1400}}, "ccab6c00dd3a8aec"},
		{"close", {{Brigand, 0, 60.0f, Valentine, "brigand", 300.0f}}, {{330}, {2, Talk}, {150}, {4, Cancel}, {260}},
			"6c22fbe2634f5600"},
		{"jump", {{Brigand, 0, 120.0f, Valentine, "brigand"}}, {{20}, {4, Jumps}, {60}, {2, Talk}, {120}, {30, Jumps},
			{4, CancelAndJump}, {60, Jumps}, {4}, {4, Jumps}, {60}}, "b22b6e1ed9e037e9"},
		{"chatter", Passing, {{20}, {28, Right}, {980}, {30, Left}, {20}, {30, Right}, {60}}, "59ccd87934406146"},
		{"chatterpass", Passing, {{20}, {60, Right}, {60}, {4, Jumps}, {60}, {2, Talk}, {30}, {90, Right}, {60}, {90, Left},
			{30}, {4, CancelAndJump}, {60}}, "5476ab6c8ca950d8"},
		{"listen", Asked, {{20}, {28, Right}, {40}, {2, Talk}, {1560}}, "fb599361a9b9e70d", 0, AskedLines},
		{"listenskip", Asked, {{20}, {28, Right}, {40}, {2, Talk}, {200}, {4, Cancel}, {90}, {2, Talk}, {120}},
			"3dbb5166d1c9874a", 0, AskedLines},
		// Cornelius talks to Volkenon's goblin, whose speaking body is his own for Cornelius.
		{"goblin", {{Goblin, 0, 120.0f, "EventTxt/B6_3_3.ODB", "goblin_npc"}}, {{20}, {2, Talk}, {700}}, "181931c8f97fd05e",
			PlayerCharacter::Cornelius, "msgsheet/DramaMsg_COR6.fms"},
		// Cornelius talks to Valentine's Meril, who holds up each coin her talk names.
		{"meril", {{CoinSpeaker, 0, 120.0f, "EventTxt/B5_1_1.ODB", "meril"}}, {{20}, {2, Talk}, {1800}}, "fa65163e3bb400e3",
			PlayerCharacter::Cornelius, "msgsheet/DramaMsg_COR5.fms"},
		// Cornelius talks to the ghost at the Netherworld's gate.
		{"geist", {{Ghost, 1, 120.0f, "EventTxt/B1_1_4.ODB", "geistC"}}, {{20}, {2, Talk}, {900}}, "a05b27225bbb4288",
			PlayerCharacter::Cornelius, "msgsheet/DramaMsg_COR1.fms"},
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

	FItemTree Arrangement(const std::vector<FSpeaker>& Speakers)
	{
		FItemTree Tree;
		FItem& Scroll = Tree.Root.Children.emplace_back();
		Scroll.Fields = FScrollFields{};
		for (const FSpeaker& Speaker : Speakers)
		{
			FCharacterFields Row;
			Row.Npc = true;
			Row.ObjType = Speaker.Kind;
			Row.VariType = Speaker.Variant;
			Row.CreateNum = 1;
			Row.AbsPosUse = true;
			Row.AbsPos = {Speaker.X, Speaker.Y};
			Row.NpcReact = Speaker.React;
			Row.NpcLabel = Speaker.Name;
			Row.NpcWalkRange = Speaker.Walk;
			Scroll.Children.emplace_back().Fields = Row;
		}
		return Tree;
	}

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
		if (const FSceneSwitch* Switch = Npc.AsSwitch())
		{
			Out.U8(Switch->Triggered() ? 1 : 0);
		}
		// Of one who shows coins, the coin as it was last placed in her hand.
		if (Npc.ShowsCoins())
		{
			const Simulation::FSprite& Coin = Npc.CoinDrawing();
			Out.U16(static_cast<uint16>(Coin.Animation));
			Out.U32(std::bit_cast<uint32>(Coin.Matrix.Rows[3][0]));
			Out.U32(std::bit_cast<uint32>(Coin.Matrix.Rows[3][1]));
			Out.U16(static_cast<uint16>(Coin.DisplayList));
			Out.U32(static_cast<uint32>(Coin.Priority));
		}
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

	/** The balloons the frame draws, and where each stands. */
	void RecordBalloons(FOutcome& Out, const Presentation::FStageConversations& Talks)
	{
		std::vector<std::array<float, 2>> Places;
		for (const Presentation::FSceneBalloonTask& Balloon : Talks.OpenBalloons())
		{
			if (Balloon.Ready && !Balloon.Ended)
			{
				Places.push_back(Balloon.Widget.Position);
			}
		}
		Out.U8(static_cast<uint8>(Places.size()));
		for (const std::array<float, 2>& Place : Places)
		{
			Out.U32(std::bit_cast<uint32>(Place[0]));
			Out.U32(std::bit_cast<uint32>(Place[1]));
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

TEST_CASE("The stage's speakers stand, wander and talk with the player as in the original", "[Npc][GameData]")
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
	// A folder to write each script's frames to, to set beside the oracle's.
	const std::optional<std::string> DumpFolder = EnvironmentValue("PSYPHER_TALK_DUMP");

	for (const FTalkScript& Script : Scripts)
	{
		DYNAMIC_SECTION(Script.Name)
		{
			FStageCameraLayout Geometry = Stage();
			Simulation::FMersenneTwister Random;
			Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
			FCharacterFields PlayerRow;
			PlayerRow.ObjType = 2;
			PlayerRow.VariType = Script.Character;
			const FSpriteAnimationSet PlayerBody = Sprites(*Files, RefinedActorAssets(PlayerRow)->Animation);
			const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(Script.Character, PlayerBody, *Parameters, Random);
			FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
			Objects.SetEffectAnimations(&Effects);
			Objects.SetItemAnimations(&OnMemory);
			Objects.Screens.SetAnimations(&Interface);
			Objects.Add(*Player);
			Player->Enter(0, 0, 1, 0);
			Player->EnterCamera(Objects.Camera());
			Objects.CameraMoved();
			Objects.MeasureLane = [](const FStageCameraViews& Views) { return std::optional(Lane(Views.Pose)); };

			Cri::FAtomRack Rack(Cri::AtomSpeakers, 48000, 8);
			Cri::FAtomExLibrary Library(Rack, *SoundConfiguration, "FX_NONE");
			FSoundManager Manager(Library);
			FRefinedSound Sound(Manager, 0);
			std::vector<FStageTalkScene> Scenes;
			std::map<std::pair<int32, int32>, FSpriteAnimationSet> Bodies;
			for (const FSpeaker& Speaker : Script.Speakers)
			{
				Scenes.push_back({Speaker.Scene});
				FCharacterFields Row;
				Row.Npc = true;
				Row.ObjType = Speaker.Kind;
				Row.VariType = Speaker.Variant;
				const FRefinedActorAssets* Assets = RefinedActorAssets(Row);
				REQUIRE(Assets != nullptr);
				Bodies.emplace(std::pair{Speaker.Kind, Speaker.Variant}, Sprites(*Files, Assets->Animation));
			}
			auto TalkFiles = LoadStageTalk(*Files, EReleaseId::PlayStation4Europe, *Parameters, Script.Sheet, Scenes, true);
			REQUIRE(TalkFiles);
			FStageEncounterSetting Setting;
			Setting.SpeakerBodies = [&Bodies](int32 Kind, int32 Variant) { return &Bodies.at({Kind, Variant}); };
			Setting.SpeakerScene = [&Script](const FCharacterFields& Row)
			{
				for (const FSpeaker& Speaker : Script.Speakers)
				{
					if (Row.NpcLabel == Speaker.Name)
					{
						return std::string(Speaker.Scene);
					}
				}
				return std::string();
			};
			const FItemTree Tree = Arrangement(Script.Speakers);
			const FStageProgress Progress;
			FStageEncounter Encounter(Objects, FArrangementEncounter::Prepare(Tree, FArrangementPreparation{}, Progress,
				*Parameters, OriginalBelialScoreTime(EReleaseId::PlayStation4Europe)), std::move(Setting), {});
			Objects.Encounter = &Encounter;
			// Behind the speakers, who outlive a conversation still under way.
			constexpr uint32 CharacterView = 3;
			Presentation::FStageConversations Talks(Objects, std::move(*TalkFiles), Sound, CharacterView);
			Talks.bSpeakersAnswer = true;
			Objects.Conversations = &Talks;
			Encounter.Enter();
			REQUIRE(Encounter.Issued().size() == Script.Speakers.size());

			FLogicalInputs Inputs;
			Talks.SetInputs(&Inputs);
			FILE* Dump = nullptr;
			if (DumpFolder)
			{
				Dump = OpenStepLog(*DumpFolder + "/" + Script.Name + ".txt");
				REQUIRE(Dump != nullptr);
			}
			FOutcome Out;
			for (const FHold& Hold : Script.Holds)
			{
				FLogicalInputs::FHeld Held;
				for (const ELogicalInput Input : Hold.Held)
				{
					Held.set(static_cast<std::size_t>(Input));
				}
				for (int32 Count = 0; Count < Hold.Frames; ++Count)
				{
					Inputs.Advance(Held);
					Player->SetFrame({&Inputs, true});
					Simulation::FMersenneTwister Before = Random;
					Objects.Frame();
					// The stage manager's play begins behind the first frame.
					Objects.MenuInputs = &Inputs;
					uint32 Draws = 0;
					for (; !(Before == Random); ++Draws)
					{
						Before.Next();
					}
					const std::size_t Start = Out.Size();
					Record(Out, *Player);
					for (const auto& Made : Encounter.Issued())
					{
						RecordSpeaker(Out, *Made->AsNpc(), Talks);
					}
					RecordCamera(Out, Objects, *Player);
					Out.U8(Talks.Shared().InteractionActive ? 1 : 0);
					Out.U8(Objects.Camera().Sequence.HoldingFocus() ? 1 : 0);
					Out.U32(Draws);
					RecordBalloons(Out, Talks);
					if (Dump != nullptr)
					{
						std::fprintf(Dump, "%s\n", Out.HexFrom(Start).c_str());
					}
				}
			}
			if (Dump != nullptr)
			{
				std::fclose(Dump);
			}
			CHECK(Out.Digest() == Script.Digest);
		}
	}
}
