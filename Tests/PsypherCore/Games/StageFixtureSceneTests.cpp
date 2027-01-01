#include "Games/RefinedStageScene.h"
#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Items/RewardChest.h"
#include "Simulation/Items/WorldItem.h"
#include "Support/GameFiles.h"
#include "Support/TipsTold.h"

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

using namespace Psypher;

namespace
{
	using FHeld = FLogicalInputs::FHeld;

	FHeld Holding(std::initializer_list<ELogicalInput> Inputs)
	{
		FHeld Held;
		for (const ELogicalInput Input : Inputs)
		{
			Held.set(static_cast<std::size_t>(Input));
		}
		return Held;
	}

	/** The rules of a kind (what sets them off) on the stage, by their numbers. */
	std::vector<int32> Rules(const FStageLayers& Layers, int32 Trigger)
	{
		std::vector<int32> Found;
		for (int32 Index = 1; Index <= Layers.ItemCount(); ++Index)
		{
			const FAIFields* Rule = Layers.Rule(Index);
			if (Rule != nullptr && Rule->Trigger == Trigger)
			{
				Found.push_back(Index);
			}
		}
		return Found;
	}

	/** How each item of the stage stands: shown or not, and its layer's state. */
	std::vector<std::pair<bool, int16>> Standing(const FStageLayers& Layers)
	{
		std::vector<std::pair<bool, int16>> Out;
		for (int32 Index = 1; Index <= Layers.ItemCount(); ++Index)
		{
			const FStageItemState* Item = Layers.Item(Index);
			Out.emplace_back(Item != nullptr && Item->Active(), Item != nullptr ? Item->State : int16{-1});
		}
		return Out;
	}

	struct FFixtureStage
	{
		const char* Round;
		const char* Map;
		int32 Character = 0, Number = 1;
	};

	struct FStageRun
	{
		FGameFiles& Files;
		EPlatform Platform;
		std::unique_ptr<FRefinedStageScene> Scene;

		void Enter(const FFixtureStage& Stage)
		{
			FStageRound Round;
			Round.Character = Stage.Character;
			Round.Number = Stage.Number;
			auto Loaded = FRefinedStageScene::LoadMapStage(Files, Platform, Stage.Round, Stage.Map, Round);
			REQUIRE(Loaded);
			Scene = std::move(*Loaded);
		}
		void Put(int32 Character, std::array<float, 2> Place)
		{
			REQUIRE_FALSE(Scene->AddPlayer(Files, Platform, Character, Place[0], Place[1], 1.0f));
			Tests::TellEveryTip(*Scene->Player());
		}
		/** Frames with inputs held; the last one's picture. */
		Presentation::FDisplayFrame Run(int32 Frames, const FHeld& Held = {})
		{
			Presentation::FDisplayFrame Frame;
			for (int32 Tick = 0; Tick < Frames; ++Tick)
			{
				Frame = Scene->Tick({}, Held);
			}
			return Frame;
		}
	};
}

TEST_CASE("A round's map stages open their doors to a key, turn by their switches and blow with their wind",
	"[Games][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	FStageRun Run{*Files, ReleasePlatform(Release), {}};
	const FHeld Ask = Holding({ELogicalInput::Up, ELogicalInput::Interact}), Take = Holding({ELogicalInput::MenuConfirm});
	constexpr int32 Door = 7, Switch = 8;

	// The stage is entered, then entered again beside the first door or switch of it.
	const auto EnterBeside = [&Run](const FFixtureStage& Stage, int32 Trigger)
	{
		std::array<float, 2> Place{};
		for (const bool bBeside : {false, true})
		{
			Run.Enter(Stage);
			const FStageCameraBounds Bounds = Run.Scene->Layout().Bounds;
			Run.Put(Stage.Character, bBeside ? std::array{Place[0] - 30.0f, Place[1]}
				: std::array{Bounds.Left + 300.0f, Bounds.Bottom});
			Run.Run(1);
			Place = Run.Scene->StageLayers().Item(Rules(Run.Scene->StageLayers(), Trigger).front())->InteractionPoint;
		}
	};

	SECTION("a door")
	{
		// Gwendolyn in Volkenon: a stage with no battle, its door the round's own key's.
		constexpr int32 Key = 631;
		EnterBeside({"Round/GWE/5_Volkenon.orb", "MAPSTAGE55", PlayerCharacter::Gwendolyn, 7}, Door);
		Run.Run(60);
		FRefinedPlayer& Player = *Run.Scene->Player();
		const FRefinedObjects& Objects = Run.Scene->Objects()->Objects();
		const FStageLayers& Layers = Run.Scene->StageLayers();
		const int32 Rule = Player.DoorInReach();
		REQUIRE(Rule != 0);
		const auto Shut = Standing(Layers);

		// With no key she is told so, and stands again.
		Run.Run(2, Ask);
		CHECK(Objects.Screens.Keys != nullptr);
		Run.Run(120);
		CHECK(Objects.Screens.Message.HoldsStage());
		Run.Run(2, Take);
		Run.Run(120);
		CHECK(Player.Action() == PlayerAction::Idle);
		CHECK(Standing(Layers) == Shut);

		// With it, it is held up, goes, and the door gives way.
		REQUIRE(0 <= Player.StoreItem(Key, 0));
		Run.Run(2, Ask);
		Run.Run(60);
		REQUIRE(Objects.Screens.Keys != nullptr);
		CHECK(Objects.Screens.Keys->Ring.Categories().size() == 1);
		Run.Run(2, Take);
		Run.Run(300);
		CHECK(Player.Action() == PlayerAction::Idle);
		CHECK(Objects.Screens.Keys == nullptr);
		CHECK(Player.Inventory.CountItem(Key) == 0);
		CHECK(Standing(Layers) != Shut);
		CHECK(Player.DoorInReach() != Rule);
	}

	SECTION("a door held by a battle")
	{
		// Gwendolyn in Endelphia: the door stays shut until all the stage sends has fallen.
		EnterBeside({"Round/GWE/7_Endelphia.orb", "MAPSTAGE30", PlayerCharacter::Gwendolyn, 1}, Door);
		Run.Run(30);
		const FRefinedPlayer& Player = *Run.Scene->Player();
		const FStageEncounter& Arrangement = *Run.Scene->Objects()->Arrangement();
		CHECK(Arrangement.State().HoldsDoors());
		CHECK(Player.DoorInReach() == 0);
		int32 Frames = 0;
		for (; Frames < 6000 && Arrangement.State().HoldsDoors(); ++Frames)
		{
			// She strikes at them again and again, each falling at the first blow; the results are hurried away.
			const bool bResults = Run.Scene->Objects()->Objects().Screens.Results.Running();
			Run.Run(1, bResults ? (Frames % 30 == 0 ? Holding({ELogicalInput::Circle}) : FHeld{})
				: Frames % 8 < 2 ? Holding({ELogicalInput::Square, ELogicalInput::Guard, ELogicalInput::Tap}) : FHeld{});
			for (const std::unique_ptr<FRefinedObject>& Made : Arrangement.Issued())
			{
				Made->HitPoints = std::min(Made->HitPoints, 1);
			}
			Run.Scene->Player()->HitPoints = 100;
		}
		CHECK(Frames < 6000);
	}

	SECTION("a switch")
	{
		// Oswald in Endelphia: once pressed, the stage has turned, and it is not pressed again.
		EnterBeside({"Round/OSW/4_Endelphia.orb", "MAPSTAGE07", PlayerCharacter::Oswald, 1}, Switch);
		Run.Run(60);
		const FRefinedPlayer& Player = *Run.Scene->Player();
		const FStageLayers& Layers = Run.Scene->StageLayers();
		const int32 Rule = Player.SwitchInReach();
		REQUIRE(Rule != 0);
		const auto Before = Standing(Layers);
		Run.Run(2, Holding({ELogicalInput::Up}));
		CHECK(Standing(Layers) == Before);
		Run.Run(2, Ask);
		Run.Run(2);
		const auto Turned = Standing(Layers);
		CHECK(Turned != Before);
		CHECK_FALSE(Layers.Item(Rule)->Active());
		CHECK(Player.SwitchInReach() == 0);
		CHECK(Player.Action() == PlayerAction::Idle);
		Run.Run(2, Ask);
		Run.Run(2);
		CHECK(Standing(Layers) == Turned);
	}

	SECTION("a wind")
	{
		// Oswald in Valentine: carried along as he stands, to the place where it has eased off; sheltered by what he wears.
		constexpr int32 Shelter = 354;
		for (const bool bSheltered : {false, true})
		{
			Run.Enter({"Round/OSW/2_Valentine.orb", "MAPSTAGE07", PlayerCharacter::Oswald, 2});
			const FStageCameraBounds Bounds = Run.Scene->Layout().Bounds;
			Run.Put(PlayerCharacter::Oswald, {0.5f * (Bounds.Left + Bounds.Right), Bounds.Top});
			Run.Run(1);
			FRefinedPlayer& Player = *Run.Scene->Player();
			if (bSheltered)
			{
				REQUIRE(Player.PutOn(Shelter, 0));
				Run.Run(2);
			}
			const float From = Player.Body.Motion.Position[0];
			Run.Run(30);
			const float First = Player.Body.Motion.Position[0] - From;
			Run.Run(570);
			const float Last = Player.Body.Motion.Position[0];
			CHECK(Player.Action() == PlayerAction::Idle);
			if (bSheltered)
			{
				CHECK(First == 0.0f);
				CHECK(Last == From);
			}
			else
			{
				CHECK(600.0f < First);
				CHECK(Bounds.Right - 200.0f < Last);
				CHECK(Last < Bounds.Right - 150.0f);
			}
		}
	}

	SECTION("a locked chest")
	{
		// Gwendolyn in Endelphia: its key is held up beside it, and goes as it gives what it holds.
		Run.Enter({"Round/GWE/7_Endelphia.orb", "MAPSTAGE33", PlayerCharacter::Gwendolyn, 1});
		Run.Put(PlayerCharacter::Gwendolyn, {4031.5f, 100.0f});
		FRefinedPlayer& Player = *Run.Scene->Player();
		Run.Run(60);
		REQUIRE(Player.BodyInReach() != nullptr);
		REQUIRE(Player.BodyInReach()->ObjectType == FRewardChest::Type);
		const auto* Chest = static_cast<const FRewardChest*>(Player.BodyInReach());
		REQUIRE(0 <= Player.StoreItem(ItemNumber::ChestKey, 0));
		Run.Run(2, Ask);
		Run.Run(60);
		CHECK_FALSE(Chest->Released());
		Run.Run(2, Take);
		Run.Run(240);
		CHECK(Chest->Released());
		CHECK(Player.Inventory.CountItem(ItemNumber::ChestKey) == 0);
		CHECK(Player.BodyInReach() != Chest);
	}

	SECTION("a chest's keyhole")
	{
		// Told of at the locked one; at any other only as the original has it, with a key and without.
		struct FCase
		{
			FFixtureStage Stage;
			std::array<float, 2> Beside;
			bool bLocked;
		};
		const FCase Case = GENERATE(FCase{{"Round/GWE/7_Endelphia.orb", "MAPSTAGE33", PlayerCharacter::Gwendolyn, 1}, {4031.5f, 100.0f}, true},
			FCase{{"Round/GWE/3_Winterhorn.orb", "MAPSTAGE03", PlayerCharacter::Gwendolyn, 3}, {1430.0f, -60.0f}, false});
		const bool bKey = GENERATE(false, true);
		CAPTURE(Case.bLocked, bKey);
		std::array<std::size_t, 2> Drawn{};
		for (const bool bMends : {false, true})
		{
			Run.Enter(Case.Stage);
			Run.Put(PlayerCharacter::Gwendolyn, Case.Beside);
			FPortOptions& Port = Run.Scene->Objects()->Settings().Options.Port;
			Port.Fixes = EFixesPreset::Custom;
			Port.CustomFixes.set(static_cast<std::size_t>(EPortFix::ChestKeyholes), bMends);
			if (bKey) { REQUIRE(0 <= Run.Scene->Player()->StoreItem(ItemNumber::ChestKey, 0)); }
			const Presentation::FDisplayFrame Frame = Run.Run(120);
			const FRefinedObject* Chest = Run.Scene->Player()->BodyInReach();
			REQUIRE(Chest != nullptr);
			REQUIRE(Chest->ObjectType == FRewardChest::Type);
			REQUIRE((Chest->Variant == FRewardChest::Locked) == Case.bLocked);
			for (const auto& View : Frame.Views()) { Drawn[bMends ? 1 : 0] += View.Items.size(); }
		}
		CHECK((Drawn[0] == Drawn[1]) == Case.bLocked);
		CHECK(Drawn[1] <= Drawn[0]);
	}
}
