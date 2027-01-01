#include "Simulation/PlayerInventory.h"
#include "Simulation/Player/Skills.h"
#include "Support/GameFiles.h"
#include "Support/RoundWalk.h"
#include "Support/TitleWalk.h"

#include <catch_amalgamated.hpp>

#include <cmath>
#include <random>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	/** A pad played at random: a button or two held for a few frames, most of them what a fight is played with. */
	class FRandomPad
	{
	public:
		explicit FRandomPad(uint32 Seed) : Random(Seed) {}

		/** Its next frame; a menu it is in too long is backed out of. */
		FPadState Next(bool bInMenu)
		{
			constexpr int32 LongEnough = 90, WayOut = 40;
			InMenu = bInMenu ? InMenu + 1 : 0;
			if (LongEnough < InMenu)
			{
				FPadState Back;
				Back.Hold(EPadButton::Cross, InMenu % 8 < 2);
				InMenu = InMenu == LongEnough + WayOut ? 0 : InMenu;
				return Back;
			}
			if (Left == 0)
			{
				Left = std::uniform_int_distribution<int32>(1, 45)(Random);
				Draw();
			}
			--Left;
			// Square is struck again and again as often as it is held.
			FPadState Now = Held;
			Now.Hold(EPadButton::Square, Held.Held(EPadButton::Square) && (!bStruck || Left % 8 < 4));
			return Now;
		}

	private:
		std::mt19937 Random;
		FPadState Held;
		int32 Left = 0, InMenu = 0;
		bool bStruck = false;

		bool OneIn(int32 Count) { return std::uniform_int_distribution<int32>(1, Count)(Random) == 1; }

		void Draw()
		{
			Held = {};
			const int32 Way = std::uniform_int_distribution<int32>(0, 9)(Random);
			Held.Push(EPadAxis::LeftX, Way < 5 ? 1.0f : Way < 8 ? -1.0f : 0.0f);
			Held.Push(EPadAxis::LeftY, OneIn(6) ? 1.0f : OneIn(6) ? -1.0f : 0.0f);
			Held.Push(EPadAxis::RightX, OneIn(12) ? 1.0f : OneIn(12) ? -1.0f : 0.0f);
			Held.Push(EPadAxis::RightY, OneIn(12) ? 1.0f : OneIn(12) ? -1.0f : 0.0f);
			Held.Hold(EPadButton::Square, OneIn(2));
			bStruck = !OneIn(4);
			constexpr std::pair<EPadButton, int32> Others[] = {{EPadButton::Cross, 5}, {EPadButton::Circle, 5},
				{EPadButton::Triangle, 10}, {EPadButton::R1, 6}, {EPadButton::L1, 8}, {EPadButton::L2, 10},
				{EPadButton::R2, 10}, {EPadButton::Options, 60}, {EPadButton::TouchPad, 60}};
			for (const auto& [Button, Count] : Others)
			{
				Held.Hold(Button, OneIn(Count));
			}
		}
	};

	/** All she could have learned, her skills on her shortcuts as far as they go, and something of each thing to use. */
	void Equip(FRefinedPlayer& Player, int32 Character)
	{
		std::array<FSkillShortcut, 20>& Shortcuts = Player.Progress.Shortcuts[static_cast<std::size_t>(Character)];
		std::size_t Next = 0;
		for (int32 Skill = 0; Skill < Skills::Count; ++Skill)
		{
			if (!Skills::IsCharacterSkill(Character, Skill))
			{
				continue;
			}
			Player.Progress.Acquired.Indexed[static_cast<std::size_t>(Skill)] = static_cast<uint8>(Skills::MaxLevel(Skill));
			const FSkillRecord* Record = Skills::LevelRecord(Skill, 1);
			if (Record != nullptr && Record->Kind == 0 && !Record->bPassive && Next < Shortcuts.size())
			{
				Shortcuts[Next] = {Skill, static_cast<int32>(ELogicalInput::FirstSkillCall) + static_cast<int32>(Next),
					Record->bAirOnly};
				++Next;
			}
		}
		Player.RefreshSkills();
		std::vector<int32> Stacks;
		for (const FInventoryItem& Item : Player.Inventory.Items())
		{
			Stacks.push_back(Item.Item);
		}
		for (const int32 Item : Stacks)
		{
			Player.Inventory.SetCount(Item, 9);
		}
		constexpr int32 FirstPotion = 0x177, LastPotion = 0x193;
		for (int32 Potion = FirstPotion; Potion <= LastPotion; ++Potion)
		{
			(void)Player.Inventory.Store({Potion, 1});
		}
	}

	/** The stages of a round that a door leads into, each with its first door. */
	std::vector<std::pair<std::string, std::string>> StagesOf(const FRoundStages& Round)
	{
		std::vector<std::pair<std::string, std::string>> Stages;
		for (const FRoundStages::FStage& Stage : Round.Stages())
		{
			if (Stage.Item != nullptr && Stage.Fields != nullptr && Stage.FirstDoor != Stage.EndDoor)
			{
				Stages.emplace_back(Stage.Item->Label, Round.Doors()[Stage.FirstDoor].Fields->PortalLabel);
			}
		}
		return Stages;
	}
}

TEST_CASE("Every stage of every round stands a pad played at random", "[.][Soak]")
{
	// Long: a round to a section, so that the sections can be run side by side. Another seed plays otherwise.
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr const char* Names[] = {"Gwendolyn", "Cornelius", "Mercedes", "Oswald", "Velvet"};
	constexpr int32 Rounds = 8, Frames = 6000;
	// Each character's chapters leave out one of the rounds.
	constexpr int32 LeftOut[] = {8, 6, 4, 6, 5};
	for (int32 Character = 0; Character < static_cast<int32>(std::size(Names)); ++Character)
	{
		for (int32 Number = 1; Number <= Rounds; ++Number)
		{
			if (Number == LeftOut[Character])
			{
				continue;
			}
			DYNAMIC_SECTION(Names[Character] << " " << Number)
			{
				const auto Stages = StagesOf(FRoundWalk::Begun(Found, Character, Number).Round());
				REQUIRE_FALSE(Stages.empty());
				uint32 Seed = Catch::getSeed() + static_cast<uint32>(Character * 1000 + Number * 100);
				const FSavesFolder Folder("Soak-" + std::to_string(Seed));
				for (const auto& [Label, Portal] : Stages)
				{
					INFO(Label << " from " << Portal << ", pad " << Seed);
					FRandomPad Pad(Seed++);
					FGameSaves Saves(Folder.Path);
					FRoundWalk Walk = FRoundWalk::Begun(Found, Character, Number, Label, Portal);
					Walk.Scene->Play(std::make_unique<FGameSave>(), &Saves);
					if (Walk.Player().Character == Character)
					{
						Equip(Walk.Player(), Character);
					}
					bool bPlaced = true;
					for (int32 Frame = 0; Frame < Frames && bPlaced; ++Frame)
					{
						if (FRefinedPlayer* Player = Walk.Scene->Player())
						{
							Player->HitPoints = std::max(Player->HitPoints, 100);
							Player->PhozonPoints = std::max(Player->PhozonPoints, 100.0f);
						}
						Walk.Play(1, Pad.Next(Walk.Objects().HeldForMenu() || Walk.Objects().Paused()));
						for (const FRefinedObject* Object : Walk.Objects().Objects())
						{
							bPlaced = bPlaced && std::isfinite(Object->Body.Motion.Position[0])
								&& std::isfinite(Object->Body.Motion.Position[1]);
						}
					}
					CHECK(bPlaced);
				}
			}
		}
	}
}
