#include "Formats/Fmbs.h"
#include "Games/GameFiles.h"
#include "Presentation/StageActorPass.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Random/LibraryRandom.h"
#include "Simulation/StageGeometry.h"
#include "Support/Environment.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"
#include "Support/StepLog.h"

#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	struct FHold
	{
		int32 Frames;
		std::vector<ELogicalInput> Held;
	};

	struct FFloor
	{
		FStagePoint Start, End;
		/** The game's bits: 1 a floor that is jumped up through, and dropped through. */
		uint32 Flags = 0;
	};

	struct FScript
	{
		const char* Name;
		std::vector<FHold> Holds;
		/** The original's, made by the oracle. */
		const char* Digest;
		/** One long floor, unless the script plays on its own. */
		std::vector<FFloor> Floors = {{{-3000, 0}, {3000, 0}}};
		/** The options let a tap of down drop her through a floor. */
		bool bTapDropsThrough = false;
	};

	using enum ELogicalInput;

	/** The pad's presses as the game's bindings turn them into logical inputs (square's attack and guard while held,
	 * its tap the frame after a short press or while pressed again soon after one). */
	const std::vector<ELogicalInput> Attack = {Square, Guard};

	std::vector<ELogicalInput> With(std::vector<ELogicalInput> Inputs, std::initializer_list<ELogicalInput> More)
	{
		Inputs.insert(Inputs.end(), More);
		return Inputs;
	}

	/** Two floors to drop through, over one that stops her. */
	const std::vector<FFloor> Ledges = {{{-3000, 0}, {3000, 0}, 1}, {{-3000, 200}, {3000, 200}, 1},
		{{-3000, 400}, {3000, 400}}};
	const std::vector<ELogicalInput> Drop = {Down, DownOnly, Cross, Jump, DropThrough};

	std::vector<FHold> Repeat(std::vector<FHold> Holds, int32 Times)
	{
		std::vector<FHold> Out;
		for (int32 Index = 0; Index < Times; ++Index)
		{
			Out.insert(Out.end(), Holds.begin(), Holds.end());
		}
		return Out;
	}

	std::vector<FHold> Join(std::initializer_list<std::vector<FHold>> Parts)
	{
		std::vector<FHold> Out;
		for (const std::vector<FHold>& Part : Parts)
		{
			Out.insert(Out.end(), Part.begin(), Part.end());
		}
		return Out;
	}

	const std::vector<ELogicalInput> AttackTap = With(Attack, {Tap});

	const FScript Scripts[] = {
		{"walk", {{4, {}}, {40, {Right}}, {40, {}}, {10, {Left}}, {30, {}}, {6, {Left}}, {2, {Right}}, {40, {}}},
			"0b7d7f2a55975199"},
		{"jump", {{4, {}}, {12, {Jump}}, {70, {}}, {3, {Jump}}, {60, {}}}, "588c719ee5aef49f"},
		{"runjump", {{4, {}}, {20, {Right}}, {8, {Right, Jump}}, {50, {Right}}, {40, {}}}, "f3dc91acea05b0a5"},
		{"ledge", {{4, {}}, {60, {Right}}, {60, {}}}, "ac720454980b0d8a",
			{{{-3000, 0}, {400, 0}}, {{-3000, 400}, {3000, 400}}}},
		{"crouch", {{4, {}}, {30, {Down, DownOnly}}, {20, {}}, {10, {Down, Right}}, {30, {}}}, "148a13758d6ea97d"},
		{"guard", {{4, {}}, {19, Attack}, {21, With(Attack, {Charge})}, {40, {}}}, "a7b62f2b5bfd3125"},
		{"dash", {{4, {}}, {2, {Dash, Absorb}}, {1, {DashTap}}, {39, {}}, {6, {Right}}, {2, {Dash, Absorb, Right}},
			{1, {DashTap, Right}}, {5, {Right}}, {40, {}}, {40, {Dash, Absorb}}, {30, {}}}, "b4e2dbc88cef8436"},
		{"combo", Join({{{4, {}}, {2, Attack}, {1, {Tap}}, {5, {}}}, Repeat({{2, AttackTap}, {6, {Tap}}}, 14),
			{{2, AttackTap}, {10, {Tap}}, {56, {}}}}), "45d889e23fc85205"},
		{"aircombo", Join({{{4, {}}, {6, {Cross, Jump}}, {4, {}}, {2, Attack}, {1, {Tap}}, {5, {}}},
			Repeat({{2, AttackTap}, {6, {Tap}}}, 8), {{2, AttackTap}, {10, {Tap}}, {66, {}}}}), "3efccaf4751a0541"},
		{"downattack", {{4, {}}, {6, {Down, DownOnly}}, {2, With(Attack, {DownSquare, Down, DownOnly})},
			{1, {Tap, Down, DownOnly}}, {2, {Down, DownOnly}}, {50, {}}}, "5d83fb818436fc52"},
		{"upattack", {{4, {}}, {3, {Up}}, {2, With(Attack, {Up})}, {1, {Tap, Up}}, {2, {Up}}, {50, {}}},
			"9729c1d6176065be"},
		{"sideattack", {{4, {}}, {14, With(Attack, {Right})}, {1, {Tap}}, {59, {}}}, "615157316f703c3b"},
		{"airdown", {{4, {}}, {6, {Cross, Jump}}, {10, {}}, {3, {Down, DownOnly}},
			{2, With(Attack, {DownSquare, Down, DownOnly})}, {1, {Tap, Down, DownOnly}}, {2, {Down, DownOnly}}, {70, {}}},
			"58b0dd63026eead7"},
		// Crouched, square held with down to the thrust's third level, then to its first.
		{"charge", {{4, {}}, {6, {Down, DownOnly}}, {19, With(Attack, {DownSquare, Down, DownOnly})},
			{91, With(Attack, {Charge, DownSquare, Down, DownOnly})}, {3, {Down, DownOnly}}, {90, {}}},
			"a0c07331fb9c4da8"},
		{"chargelow", {{4, {}}, {6, {Down, DownOnly}}, {19, With(Attack, {DownSquare, Down, DownOnly})},
			{6, With(Attack, {Charge, DownSquare, Down, DownOnly})}, {3, {Down, DownOnly}}, {80, {}}},
			"d45bc13540fd4f41"},
		// A jump, a double jump, cross held again: the glide, ended by down; then the glide's dive.
		{"glide", {{4, {}}, {6, {Cross, Jump}}, {8, {}}, {6, {Cross, Jump}}, {6, {}}, {50, {Cross, Jump}}, {20, {}},
			{4, {Down, DownOnly}}, {60, {}}}, "2759cee4bd30ff4c"},
		{"glidedive", {{4, {}}, {6, {Cross, Jump}}, {8, {}}, {6, {Cross, Jump}}, {6, {}}, {20, {Cross, Jump}},
			{2, {Cross, Jump, Square, Guard}}, {1, {Tap}}, {80, {}}}, "9d594c109e21ee74"},
		// Down and cross: through two floors, crouched and standing; the solid one under them stops her.
		{"drop", {{4, {}}, {12, {Down, DownOnly}}, {8, Drop}, {50, {}}, {3, Drop}, {50, {}}, {8, Drop}, {60, {}}},
			"f746e25dbca69d49", Ledges},
		// Walking, cross held past the landing: no jump until it is pressed anew.
		{"dropheld", {{4, {}}, {24, {Right}}, {44, {Right, Down, Cross, Jump, DropThrough}}, {10, {Right}},
			{6, {Cross, Jump}}, {60, {}}}, "5edf1c8c81e04650", Ledges},
		// Down tapped: a crouch, and with the options' way on, the drop.
		{"tapped", {{4, {}}, {5, {Down, DownOnly}}, {1, {DropByTap}}, {60, {}}}, "c2e1fb53505b62ba", Ledges},
		{"droptap", {{4, {}}, {5, {Down, DownOnly}}, {1, {DropByTap}}, {60, {}}}, "a9da89f4c35392ef", Ledges, true},
	};

	/** The stage's floors on a stage that does not loop, its camera limits around them. */
	FStageCameraLayout Stage(const std::vector<FFloor>& Floors)
	{
		FStageFields Fields;
		Fields.CamLimitMin = {-3000, -1500};
		Fields.CamLimitMax = {3000, 400};
		Fields.MasterLoopTimes = 1;
		std::vector<FItem> Items;
		for (const FFloor& Floor : Floors)
		{
			FFloorFields Record;
			Record.Material = 3;
			Record.Point0 = Floor.Start;
			Record.Point1 = Floor.End;
			Record.Flags = Floor.Flags;
			Record.LinkXL = Record.LinkXR = 100000;
			Items.push_back({EItemKind::Floor, {}, 0, Record, {}});
		}
		FItemTree Tree{{}, {EItemKind::StageTree, {}, 0, FStageTreeFields{}, {{EItemKind::Stage, {}, 0, Fields,
			std::move(Items)}}}};
		auto Layout = BuildStageGeometry(Tree, {});
		REQUIRE(Layout);
		return std::move(*Layout);
	}

	void Record(FOutcome& Out, const FRefinedPlayer& Player, FILE* Dump, std::size_t Frame)
	{
		const auto& Steps = Player.Steps().Steps();
		const auto Velocity = Player.Velocity();
		const auto& Position = Player.Body.Motion.Position;
		const float Ground = Player.Grounded() ? 1.0f : 0.0f;
		for (uint16 Step : {Steps[0], Steps[1], Steps[2]})
		{
			Out.U16(Step);
		}
		for (float Value : {Position[0], Position[1], Velocity[0], Velocity[1], Player.Facing(), Ground})
		{
			Out.U32(std::bit_cast<uint32>(Value));
		}
		Out.U16(static_cast<uint16>(Player.Sprite().Animation));
		Out.U32(std::bit_cast<uint32>(Player.Sprite().Time));
		Out.U32(Player.Draws);
		Out.U32(static_cast<uint32>(Player.Attack()));
		if (Dump != nullptr)
		{
			std::fprintf(Dump, "%zu %u %u %u %.9g %.9g %.9g %.9g %.9g %.0f %d %.9g %u %d\n", Frame, Steps[0], Steps[1],
				Steps[2], Position[0], Position[1], Velocity[0], Velocity[1], Player.Facing(), Ground,
				Player.Sprite().Animation, Player.Sprite().Time, Player.Draws, Player.Attack());
		}
	}
}

TEST_CASE("Gwendolyn moves, guards, dashes and attacks as the original's player does", "[Player][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto Sprite = Files->Read("Character/REHD_Gwendlyn.mbs");
	REQUIRE(Sprite);
	const auto Animations = ReadFmbs(*Sprite);
	REQUIRE(Animations);
	// A folder to write each script's frames to, to set beside the oracle's.
	const std::optional<std::string> DumpFolder = EnvironmentValue("PSYPHER_PLAYER_DUMP");

	for (const FScript& Script : Scripts)
	{
		DYNAMIC_SECTION(Script.Name)
		{
			FStageCameraLayout Geometry = Stage(Script.Floors);
			Simulation::FMersenneTwister Random;
			const std::unique_ptr<FRefinedPlayer> PlayerClass = MakeRefinedPlayer(PlayerCharacter::Gwendolyn, *Animations,
				*Parameters, Random);
			FRefinedPlayer& Player = *PlayerClass;
			Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
			FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
			if (Script.bTapDropsThrough)
			{
				Objects.Settings.Options.bTapDropsThrough = true;
				Player.Objects = &Objects;
			}
			Player.Enter(0, 0, 1);
			FLogicalInputs Inputs;
			FILE* Dump = nullptr;
			if (DumpFolder)
			{
				const std::string Path = *DumpFolder + "/" + Script.Name + ".txt";
				Dump = OpenStepLog(Path);
				REQUIRE(Dump != nullptr);
			}
			FOutcome Out;
			std::size_t Frame = 0;
			for (const FHold& Hold : Script.Holds)
			{
				FLogicalInputs::FHeld Held;
				for (ELogicalInput Input : Hold.Held)
				{
					Held.set(static_cast<std::size_t>(Input));
				}
				for (int32 Count = 0; Count < Hold.Frames; ++Count, ++Frame)
				{
					Inputs.Advance(Held);
					Player.FirstPass();
					Presentation::BuildStageActorCollision(Geometry, std::span(&Player.Body, 1), {}, nullptr, {});
					Player.LogicPass({&Inputs, true});
					Player.Body.MotionRules.IgnoreRideThrough = Player.PassesRideThrough();
					Presentation::ResolveStageActorGround(Geometry, std::span(&Player.Body, 1), {});
					Player.ThirdPass();
					Player.FinalPass();
					Record(Out, Player, Dump, Frame);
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
