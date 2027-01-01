#include "CombatLooks.h"

#include "Formats/Fmbs.h"
#include "Games/GameFiles.h"
#include "Games/RefinedSpriteResource.h"
#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Enemies/Elemental.h"
#include "Simulation/Enemies/Frog.h"
#include "Simulation/Enemies/WizardEye.h"
#include "Simulation/Enemies/Mage.h"
#include "Simulation/Enemies/Volcano.h"
#include "Simulation/Enemies/Creeps.h"
#include "Simulation/Enemies/ElfCaster.h"
#include "Simulation/Enemies/ElfHunter.h"
#include "Simulation/Enemies/ElfKnight.h"
#include "Simulation/Enemies/Goblin.h"
#include "Simulation/Enemies/Battleship.h"
#include "Simulation/Enemies/Beehive.h"
#include "Simulation/Enemies/Berserker.h"
#include "Simulation/Enemies/Bugbear.h"
#include "Simulation/Enemies/Alraune.h"
#include "Simulation/Enemies/FrostGiant.h"
#include "Simulation/Enemies/PhoenixRider.h"
#include "Simulation/Enemies/Vulcan.h"
#include "Simulation/Enemies/Wraith.h"
#include "Simulation/Enemies/Grizzly.h"
#include "Simulation/Enemies/GyroDwarf.h"
#include "Simulation/Enemies/Geist.h"
#include "Simulation/Enemies/GeistLady.h"
#include "Simulation/Enemies/Ghoul.h"
#include "Simulation/Enemies/Haunt.h"
#include "Simulation/Enemies/Odette.h"
#include "Simulation/Enemies/Odin.h"
#include "Simulation/Enemies/Cauldron.h"
#include "Simulation/Enemies/CauldronDrone.h"
#include "Simulation/Enemies/Galon.h"
#include "Simulation/Enemies/LastDragon.h"
#include "Simulation/Enemies/Leventhan.h"
#include "Simulation/Enemies/Onyx.h"
#include "Simulation/Enemies/OswaldEnemy.h"
#include "Simulation/Enemies/Dwarf.h"
#include "Simulation/Enemies/Troll.h"
#include "Simulation/Enemies/Salamander.h"
#include "Simulation/Enemies/SteelArmor.h"
#include "Simulation/Enemies/TrollKid.h"
#include "Simulation/Enemies/Valkyrie.h"
#include "Simulation/Enemies/Warrior.h"
#include "Simulation/Enemies/EnemyFactory.h"
#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Items/ItemUse.h"
#include "Simulation/Items/RewardChest.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/OnyxShots.h"
#include "Simulation/Shots/ShotFactory.h"
#include "Simulation/Objects/StageFixtures.h"
#include "Simulation/Player/PadBindings.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Props/Breakable.h"
#include "Simulation/Props/Butterfly.h"
#include "Simulation/Props/WildRose.h"
#include "Simulation/Props/FairyMushroom.h"
#include "Simulation/Props/HiddenItem.h"
#include "Simulation/Props/Mandragora.h"
#include "Simulation/Props/StageTrap.h"
#include "Simulation/Enemies/Penitent.h"
#include "Simulation/Enemies/Griffon.h"
#include "Simulation/Enemies/Gargoyle.h"
#include "Simulation/Enemies/UnicornKnight.h"
#include "Simulation/Enemies/AxeKnight.h"
#include "Simulation/Enemies/KingOoze.h"
#include "Simulation/Enemies/Boltergeist.h"
#include "Simulation/Enemies/Myconid.h"
#include "Simulation/Enemies/VelvetEnemy.h"
#include "Simulation/Enemies/MercedesEnemy.h"
#include "Simulation/Enemies/Belial.h"
#include "Simulation/Enemies/SixEyedBeast.h"
#include "Simulation/Enemies/Skulldy.h"
#include "Simulation/Enemies/Wagner.h"
#include "Simulation/Enemies/Brigand.h"
#include "Simulation/Enemies/ValkyrieCarrier.h"
#include "Simulation/Enemies/Manticore.h"
#include "Simulation/Enemies/Ooze.h"
#include "Simulation/Random/LibraryRandom.h"
#include "Simulation/StageGeometry.h"
#include "Support/Environment.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"
#include "Support/PadByChance.h"
#include "Support/StepLog.h"
#include "Support/TipsTold.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string_view>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	using enum ELogicalInput;

	struct FHold
	{
		int32 Frames;
		std::vector<ELogicalInput> Held;
	};

	/** An enemy the script places: its type, variant and place across. */
	struct FEnemyPlace
	{
		int32 Type;
		int32 Variant;
		float X;
		/** Its level, and its hit points from the second frame (none: as its entrance fills them). */
		int32 Level = 0;
		int32 HitPoints = -1;
		/** Where it starts up or down (the floor's level unless given). */
		float Y = 0.0f;
		/** How it comes into play: its entrance's mode and destination (readied where it stands unless given). */
		int32 Mode = 0;
		float ToX = 0.0f, ToY = 0.0f;
	};

	/** Phozons released at a place before a frame's passes, as a defeat releases them, by the player (-1) or an enemy by
	 * its index. */
	struct FRelease
	{
		std::size_t Frame;
		int32 Source;
		int32 Count;
		std::array<float, 2> Place;
	};

	/** An item she uses: its number and grade, and how far ahead of her it is held, when it is. */
	struct FDrink
	{
		int32 Item = 0;
		int32 Grade = 0;
		std::optional<float> Ahead = {};
	};

	/** An item stored in her bag as the second frame begins, and the frame it is handed to her and used. */
	struct FBagUse
	{
		int32 Item = 0;
		int32 Grade = 0;
		int32 Frame = 0;
	};

	/** An effect attached to her at the script's start: its kind, frames and three values. */
	struct FStartEffect
	{
		int32 Kind = 0;
		int32 Frames = 0;
		std::array<float, 3> Values{};
	};

	/** A character item of the arrangement a script's stage runs, as the oracle's Arranged gives it: its type and
	 * variant, how many it makes, its entrance (its act and side, an absolute place), when it comes (its wait and
	 * interval), its marks (it waits for the player, a middle boss, the round's boss), its level's offset, its drops, how
	 * far toward the view it stands. */
	struct FArrangedItem
	{
		int32 Type = 0, Variant = 0;
		uint8 Count = 1, Act = 0, Side = 0;
		std::optional<std::array<float, 2>> At = {};
		uint16 Wait = 0, Interval = 0;
		bool bWaitPlayer = false, bMiddle = false, bBoss = false;
		int8 Level = 0;
		int16 Table = -1, Item = 0;
		uint16 Grade = 0;
		/** The save's flag its treasure raises once found (none: 0xffff); the oracle's harness keeps no save, so the
		 * flag is the port's alone to check. */
		uint16 SaveFlag = 0xffff;
		int32 Depth = 0;
	};

	/** A door (trigger 7) or a switch (8) of the stage's, the place it is reached from, and the item and the count a door
	 * asks for. */
	struct FFixtureRule
	{
		int32 Trigger = 7;
		float X = 0.0f, Y = 0.0f;
		int32 Item = 0, Count = 0;
	};

	struct FScript
	{
		const char* Name;
		/** The enemies, made in this order after Gwendolyn. */
		std::vector<FEnemyPlace> Enemies;
		std::vector<FHold> Holds;
		/** The original's, made by the oracle. */
		const char* Digest;
		/** The frames held to the original (the script's first ones), or every frame. */
		std::size_t Held = ~std::size_t{0};
		/** The stage's level, which an enemy's part follows. */
		int32 StageLevel = 0;
		std::vector<FRelease> Releases = {};
		/** Each enemy's drop table as its arrangement gives it (in the enemies' order), and the items whose count in
		 * the player's pockets each frame's record takes (with her money and her pickup's frames). */
		std::vector<int32> Tables = {};
		std::vector<int32> Counted = {};
		/** Luck the player has beyond her status's, and the skills she has learned (at their first level). */
		float LuckBonus = 0.0f;
		std::vector<int32> Skills = {};
		/** Her shortcuts, which have each frame's record take her POW gauge. */
		std::vector<FSkillShortcut> Shortcuts = {};
		/** The POW gauge's power from the second frame (none: full), which has the records take the gauge too. */
		float StartPower = -1.0f;
		/** Her phozon points from the second frame (none: as her entrance leaves them). */
		float StartPoints = -1.0f;
		/** The player's character. */
		int32 Character = PlayerCharacter::Gwendolyn;
		/** Oswald's berserk's power from the second frame (none: as his entrance leaves it). */
		float StartBerserk = -1.0f;
		/** As the second frame begins: the accessories she wears (each received, then worn in the next place), the
		 * effects she takes, and her hit points (none: as they are). */
		std::vector<int32> Equipment = {};
		std::vector<FStartEffect> Effects = {};
		int32 StartHitPoints = -1;
		/** Then the items she uses (item, grade, and how far ahead of her it is held, her way: none at the world's
		 * origin, facing neither way). */
		std::vector<FDrink> Drinks = {};
		std::vector<FBagUse> BagUses = {};
		/** The item ring's scripts: the items stored in her bag as the second frame begins (item, grade), which she
		 * then takes from her ring; the records take the stage manager's, the menu's and the ring's steps and her bag. */
		std::vector<std::pair<int32, int32>> RingBag = {};
		/** The menu's other screens taken in the records too, and the save's tutorials done and recipes found. */
		bool bScreens = false;
		std::vector<std::size_t> Tutorials = {};
		std::vector<std::size_t> Recipes = {};
		/** A blessing of hers whose time left the records take (-2 once it has gone). */
		int32 Blessing = -1;
		/** Her level and her experience as she enters (an experience given has the records take her growth), and the
		 * encounter's battle started in its delayed mode. */
		int32 StartLevel = 0;
		int32 StartExperience = -1;
		bool bBattle = false;
		/** A character lane on its stage (the camera's place widened by the screen's halves at unit zoom, at its zoom, as
		 * its tick left it), which the objects' draw passes measure their bodies against. */
		bool bLane = false;
		/** The enemies (by their place in the list) made middle bosses before they appear, each taking up a boss gauge;
		 * with any, each frame's record takes the boss gauges. */
		std::vector<std::size_t> MiddleBosses = {};
		/** The enemies (by their place in the list) made the round's bosses before they appear, each taking up a boss
		 * gauge by the stage's mode; with any, each frame's record takes the boss gauges. */
		std::vector<std::size_t> RoundBosses = {};
		/** The stage's mode (in a story, its character), which a round boss's gauge reads (none unless given). */
		int32 StageMode = -1;
		/** The stage loops (as wide as a stage may be, so that nothing near its start goes round it), and the frame the
		 * bodies made in play lose their hit points as it begins (none: a stage that does not loop). */
		int32 LoopingFelledAt = -1;
		/** The arrangement its stage runs beside the objects (one scroll that opens at once, none when empty), the
		 * round's level, and the round's first flag (raised on a map stage that loops or is a battle's). */
		std::vector<FArrangedItem> Arranged = {};
		uint16 ArrangedLevel = 1;
		bool bRoundFlag0 = false;
		/** The stage's round (numbered by its area of the world), which some classes read (none unless given). */
		int32 Round = -1;
		/** The stage's doors and switches, beside which the records take what is asked of them, the keys she holds and the
		 * keys' window. */
		std::vector<FFixtureRule> Rules = {};
		/** The game's difficulty. */
		EDifficulty Difficulty = EDifficulty::Normal;
		/** Where she is put as the second frame begins (none: where she stands), over a body that is ground, say. */
		std::optional<std::array<float, 2>> Place = {};
		/** The bars of their boss gauges the enemies have had broken as the second frame begins (none given: none). */
		std::optional<int32> GaugeBreaks = {};
		/** The hit points the bodies made in play are left with as a frame begins: the frame, the hit points. */
		std::optional<std::array<int32, 2>> MadeHitPoints = {};
		/** Actions asked as a frame begins: the frame, the body (the first enemy -1, then those made in play but shots, in
		 * the order made), the action. */
		std::vector<std::array<int32, 3>> Asks = {};
		/** The effects the enemies take as the second frame begins (the enemy by its place, the kind, the frames), and
		 * whether the records take how the stage's effects look. */
		std::vector<std::array<int32, 3>> Suffers = {};
		bool bLooks = false;
		/** Played by a pad, frame by frame, through the game's own bindings (none: by what its holds hold). */
		std::vector<FPadState> Pads = {};
	};

	/** A script on a stage with a character lane. */
	FScript LaneScript(const char* Name, std::vector<FEnemyPlace> Enemies, std::vector<FHold> Holds, const char* Digest,
		std::size_t Held = ~std::size_t{0})
	{
		FScript Script{Name, std::move(Enemies), std::move(Holds), Digest, Held};
		Script.bLane = true;
		return Script;
	}

	/** A script she begins at a level. */
	FScript AtLevel(int32 Level, FScript Script)
	{
		Script.StartLevel = Level;
		return Script;
	}

	/** A script on another difficulty than Normal. */
	FScript OnDifficulty(EDifficulty Difficulty, FScript Script)
	{
		Script.Difficulty = Difficulty;
		return Script;
	}

	/** A script she is put at a place in as its second frame begins. */
	FScript PutAt(std::array<float, 2> Place, FScript Script)
	{
		Script.Place = Place;
		return Script;
	}

	/** A script the bodies made in play are left a number of hit points in as a frame of it begins. */
	FScript AtMade(int32 Frame, int32 HitPoints, FScript Script)
	{
		Script.MadeHitPoints = {Frame, HitPoints};
		return Script;
	}

	/** A script some of whose bodies are asked an action as a frame of it begins. */
	FScript Asking(std::vector<std::array<int32, 3>> Asks, FScript Script)
	{
		Script.Asks = std::move(Asks);
		return Script;
	}

	/** A script whose enemies have had bars of their boss gauges broken as its second frame begins. */
	FScript GaugeBroken(int32 Breaks, FScript Script)
	{
		Script.GaugeBreaks = Breaks;
		return Script;
	}

	/** A script on a stage of a level. */
	FScript OfStageMode(int32 Mode, FScript Script)
	{
		Script.StageMode = Mode;
		return Script;
	}

	FScript OnStageLevel(int32 Level, FScript Script)
	{
		Script.StageLevel = Level;
		return Script;
	}

	/** A script on a stage of a round. */
	FScript InRound(int32 Round, FScript Script)
	{
		Script.Round = Round;
		return Script;
	}

	/** A script on a stage with a character lane whose first enemy is a middle boss. */
	FScript MiddleBossScript(const char* Name, std::vector<FEnemyPlace> Enemies, std::vector<FHold> Holds,
		const char* Digest, std::size_t Held = ~std::size_t{0})
	{
		FScript Script = LaneScript(Name, std::move(Enemies), std::move(Holds), Digest, Held);
		Script.MiddleBosses = {0};
		return Script;
	}

	/** The boss rush's two wraiths, both middle bosses, set on Gwendolyn as she stands. */
	FScript WraithPair()
	{
		FScript Script = LaneScript("wraithpair", {{FWraith::Type, 1, 450.0f}, {FWraith::Type, 1, 800.0f}},
			{{1500, {}}}, "e9cb862816b388fe");
		Script.MiddleBosses = {0, 1};
		return Script;
	}

	/** The harness's character lane about the camera: its place widened by the screen's halves at unit zoom, at its
	 * zoom. */
	FStageCameraBounds HarnessLane(const FStageCameraPose& Camera)
	{
		const float Across = 400.0f / Camera.Zoom, Down = 224.0f / Camera.Zoom;
		return {Camera.X - Across, Camera.Y - Down, Camera.X + Across, Camera.Y + Down};
	}

	/** A script whose enemies only its stage's arrangement makes. */
	FScript ArrangedScript(const char* Name, std::vector<FHold> Holds, const char* Digest,
		std::vector<FArrangedItem> Items, uint16 Level = 1, bool bRoundFlag0 = false)
	{
		FScript Script{Name, {}, std::move(Holds), Digest};
		Script.Arranged = std::move(Items);
		Script.ArrangedLevel = Level;
		Script.bRoundFlag0 = bRoundFlag0;
		return Script;
	}

	/** A script whose stage's arrangement places one of its other characters (a chest, a thing that breaks, a
	 * butterfly) at a place across on the floor, with its drop table and its wait, and the items whose count in her
	 * pockets each frame's record takes. */
	FScript ThingScript(const char* Name, std::vector<FHold> Holds, const char* Digest, int32 Type, int32 Variant, float X,
		int16 Table = -1, uint16 Wait = 0, std::vector<int32> Counted = {}, uint16 SaveFlag = 0xffff)
	{
		FArrangedItem Item;
		Item.Type = Type;
		Item.Variant = Variant;
		Item.At = std::array<float, 2>{X, 0.0f};
		Item.Table = Table;
		Item.Wait = Wait;
		Item.SaveFlag = SaveFlag;
		FScript Script = ArrangedScript(Name, std::move(Holds), Digest, {Item});
		Script.Counted = std::move(Counted);
		return Script;
	}

	/** The arrangement of one scroll that opens at once, holding the items. */
	FItemTree ArrangementTree(const std::vector<FArrangedItem>& Items)
	{
		FItemTree Tree;
		FItem& Scroll = Tree.Root.Children.emplace_back();
		Scroll.Fields = FScrollFields{};
		for (const FArrangedItem& Item : Items)
		{
			FCharacterFields Character;
			Character.ObjType = Item.Type;
			Character.VariType = Item.Variant;
			Character.CreateNum = Item.Count;
			Character.AppearAct = Item.Act;
			Character.AppearSide = Item.Side;
			Character.AbsPosUse = Item.At.has_value();
			Character.AbsPos = Item.At.value_or(std::array<float, 2>{});
			Character.AppearWaitTime = Item.Wait;
			Character.AppearInterval = Item.Interval;
			Character.UseInterval = Item.Interval != 0;
			Character.WaitPlayer = Item.bWaitPlayer;
			Character.MiddleBoss = Item.bMiddle;
			Character.RoundClearBoss = Item.bBoss;
			Character.LevelOffset = Item.Level;
			Character.OffsetZ = Item.Depth;
			Character.DropTableIndex = Item.Table;
			Character.DropItemID = Item.Item;
			Character.DropItemGrade = Item.Grade;
			Character.SaveFlagIndex = Item.SaveFlag;
			FItem& Chara = Scroll.Children.emplace_back();
			Chara.Fields = Character;
		}
		return Tree;
	}

	/** A script of hers in accessories and blessings, with abilities learned, as the oracle's PlayerState gives them. */
	FScript DressedScript(const char* Name, std::vector<FEnemyPlace> Enemies, std::vector<FHold> Holds,
		const char* Digest, std::vector<int32> Equipment, std::vector<FStartEffect> Effects = {},
		std::vector<int32> Skills = {}, int32 HitPoints = -1)
	{
		FScript Script{Name, std::move(Enemies), std::move(Holds), Digest};
		Script.Equipment = std::move(Equipment);
		Script.Effects = std::move(Effects);
		Script.Skills = std::move(Skills);
		Script.StartHitPoints = HitPoints;
		return Script;
	}

	/** She and an enemy ahead of her in a bad state from the second frame on, each for its frames, the records taking how
	 * the stage's effects look. */
	FScript Suffering(const char* Name, int32 Kind, int32 Hers, int32 Its, std::vector<FHold> Holds, const char* Digest,
		int32 Enemy)
	{
		FScript Script{Name, {{Enemy, 0, 300.0f}}, std::move(Holds), Digest};
		Script.Effects = {{Kind, Hers, {}}};
		Script.Suffers = {{0, Kind, Its}};
		Script.bLooks = true;
		return Script;
	}

	/** Her accessories received and worn in her places in order, her effects attached, her hit points set. */
	void Dress(FRefinedPlayer& Player, const FScript& Script)
	{
		if (Script.Place)
		{
			Player.Body.Motion.Position = *Script.Place;
		}
		for (std::size_t Place = 0; Place < Script.Equipment.size(); ++Place)
		{
			REQUIRE(Player.PutOn(Script.Equipment[Place], static_cast<int32>(Place)));
		}
		for (const FStartEffect& Effect : Script.Effects)
		{
			Player.MakeEffect(Effect.Kind, Effect.Frames, Effect.Values);
		}
		if (0 <= Script.StartHitPoints)
		{
			Player.HitPoints = Script.StartHitPoints;
		}
		for (const FDrink& Drink : Script.Drinks)
		{
			FUsedItem Used{Drink.Item, static_cast<int8>(Drink.Grade)};
			if (Drink.Ahead)
			{
				const auto [X, Y] = Player.Body.Motion.Position;
				Used.Place = {X + *Drink.Ahead * Player.Facing(), Y};
				Used.Facing = Player.Facing();
			}
			Player.UseItem(Used);
		}
	}

	/** Cornelius against enemies, played by holds (the skills given learned, at their first level). */
	FScript CorneliusScript(const char* Name, std::vector<FEnemyPlace> Enemies, std::vector<FHold> Holds,
		const char* Digest, std::vector<int32> Skills = {}, std::size_t Held = ~std::size_t{0})
	{
		FScript Script{Name, std::move(Enemies), std::move(Holds), Digest, Held};
		Script.Skills = std::move(Skills);
		Script.Character = PlayerCharacter::Cornelius;
		return Script;
	}

	/** Mercedes against enemies, played by holds. */
	FScript MercedesScript(const char* Name, std::vector<FEnemyPlace> Enemies, std::vector<FHold> Holds,
		const char* Digest)
	{
		FScript Script{Name, std::move(Enemies), std::move(Holds), Digest};
		Script.Character = PlayerCharacter::Mercedes;
		return Script;
	}

	using Holds = std::vector<FHold>;

	/** Oswald against enemies, played by holds, his berserk's power from the second frame when given. */
	FScript OswaldScript(const char* Name, std::vector<FEnemyPlace> Enemies, std::vector<FHold> Holds,
		const char* Digest, float Berserk = -1.0f, std::size_t Held = ~std::size_t{0})
	{
		FScript Script{Name, std::move(Enemies), std::move(Holds), Digest, Held};
		Script.Character = PlayerCharacter::Oswald;
		Script.StartBerserk = Berserk;
		return Script;
	}

	/** Velvet against enemies, played by holds; the frames the port holds, unless all of them. */
	FScript VelvetScript(const char* Name, std::vector<FEnemyPlace> Enemies, std::vector<FHold> Holds,
		const char* Digest, std::size_t Held = ~std::size_t{0})
	{
		FScript Script{Name, std::move(Enemies), std::move(Holds), Digest, Held};
		Script.Character = PlayerCharacter::Velvet;
		return Script;
	}

	/** Holds one after another. */
	std::vector<FHold> Joined(std::initializer_list<std::vector<FHold>> Parts)
	{
		std::vector<FHold> Out;
		for (const std::vector<FHold>& Part : Parts)
		{
			Out.insert(Out.end(), Part.begin(), Part.end());
		}
		return Out;
	}

	/** Some of a script's holds: a count of them from the first given. */
	std::vector<FHold> Slice(const std::vector<FHold>& Holds, std::size_t First, std::size_t Count)
	{
		return std::vector<FHold>(Holds.begin() + static_cast<std::ptrdiff_t>(First),
			Holds.begin() + static_cast<std::ptrdiff_t>(First + Count));
	}

	/** Mercedes's taps of square, each a bolt of its own. */
	std::vector<FHold> MercedesTaps()
	{
		std::vector<FHold> Out;
		for (int32 Index = 0; Index < 6; ++Index)
		{
			Out.push_back({2, {Square, Guard}});
			Out.push_back({1, {Tap}});
			Out.push_back({14, {}});
		}
		return Out;
	}

	/** Her flight, taken from a double jump with cross held. */
	std::vector<FHold> MercedesFlight()
	{
		return {{4, {}}, {6, {Cross, Jump}}, {8, {}}, {6, {Cross, Jump}}, {6, {}}, {12, {Cross, Jump}}};
	}

	/** A logical input the skill menu binds a shortcut to (one of the default configuration's two-button
	 * combinations). */
	constexpr int32 ShortcutInput = 0x44;
	const std::vector<ELogicalInput> Shortcut = {static_cast<ELogicalInput>(ShortcutInput)};

	/** One of her skills used from its shortcut at a knight placed before her: its holds, learned and bound. */
	FScript SkillScript(const char* Name, float KnightX, int32 Skill, int32 Frames, const char* Digest)
	{
		std::vector<FEnemyPlace> Enemies;
		if (KnightX != 0.0f)
		{
			Enemies.push_back({65, 0, KnightX});
		}
		return {Name, std::move(Enemies), {{4, {}}, {3, Shortcut}, {Frames, {}}}, Digest, ~std::size_t{0}, 0, {}, {}, {},
			0.0f, {Skill}, {{Skill, ShortcutInput, false}}};
	}

	/** One of her spells or blessings used from its shortcut, her phozon points enough for any. */
	FScript SpellScript(const char* Name, std::vector<FEnemyPlace> Enemies, int32 Skill, int32 Frames, const char* Digest,
		std::size_t Held = ~std::size_t{0})
	{
		FScript Script{Name, std::move(Enemies), {{4, {}}, {3, Shortcut}, {Frames, {}}}, Digest, Held};
		Script.Skills = {Skill};
		Script.Shortcuts = {{Skill, ShortcutInput, false}};
		Script.StartPoints = 30.0f;
		return Script;
	}

	/** Cornelius with one of his skills learned and bound to the shortcut, played by holds, his phozon points enough for
	 * any spell. */
	FScript CorneliusSkillScript(const char* Name, std::vector<FEnemyPlace> Enemies, int32 Skill, std::vector<FHold> Holds,
		const char* Digest)
	{
		FScript Script = CorneliusScript(Name, std::move(Enemies), std::move(Holds), Digest, {Skill});
		Script.Shortcuts = {{Skill, ShortcutInput, false}};
		Script.StartPoints = 30.0f;
		return Script;
	}

	/** One of his skills used from its shortcut (held a moment), then the frames after. */
	FScript CorneliusUseScript(const char* Name, std::vector<FEnemyPlace> Enemies, int32 Skill, int32 Frames,
		const char* Digest, std::size_t Held = ~std::size_t{0})
	{
		FScript Script = CorneliusSkillScript(Name, std::move(Enemies), Skill, {{4, {}}, {3, Shortcut}, {Frames, {}}},
			Digest);
		Script.Held = Held;
		return Script;
	}

	/** Oswald with one of his skills learned and bound to the shortcut, played by holds, his phozon points enough for
	 * any spell. */
	FScript OswaldSkillScript(const char* Name, std::vector<FEnemyPlace> Enemies, int32 Skill, std::vector<FHold> Holds,
		const char* Digest)
	{
		FScript Script{Name, std::move(Enemies), std::move(Holds), Digest};
		Script.Character = PlayerCharacter::Oswald;
		Script.Skills = {Skill};
		Script.Shortcuts = {{Skill, ShortcutInput, false}};
		Script.StartPoints = 30.0f;
		return Script;
	}

	/** One of his skills used from its shortcut (held a moment), then the frames after. */
	FScript OswaldUseScript(const char* Name, std::vector<FEnemyPlace> Enemies, int32 Skill, int32 Frames,
		const char* Digest)
	{
		return OswaldSkillScript(Name, std::move(Enemies), Skill, {{4, {}}, {3, Shortcut}, {Frames, {}}}, Digest);
	}

	/** Velvet with one of her skills learned and bound to the shortcut, played by holds, her phozon points enough for
	 * any spell. */
	FScript VelvetSkillScript(const char* Name, std::vector<FEnemyPlace> Enemies, int32 Skill, std::vector<FHold> Holds,
		const char* Digest)
	{
		FScript Script{Name, std::move(Enemies), std::move(Holds), Digest};
		Script.Character = PlayerCharacter::Velvet;
		Script.Skills = {Skill};
		Script.Shortcuts = {{Skill, ShortcutInput, false}};
		Script.StartPoints = 40.0f;
		return Script;
	}

	/** Velvet with two skills learned, the first on the shortcut and the second on the input after it. */
	FScript VelvetTwoSkillsScript(const char* Name, std::vector<FEnemyPlace> Enemies, int32 First, int32 Second,
		std::vector<FHold> Holds, const char* Digest)
	{
		FScript Script = VelvetSkillScript(Name, std::move(Enemies), First, std::move(Holds), Digest);
		Script.Skills.push_back(Second);
		Script.Shortcuts.push_back({Second, ShortcutInput + 1, false});
		return Script;
	}

	/** One of her skills used from its shortcut (held a moment), then the frames after. */
	FScript VelvetUseScript(const char* Name, std::vector<FEnemyPlace> Enemies, int32 Skill, int32 Frames,
		const char* Digest)
	{
		return VelvetSkillScript(Name, std::move(Enemies), Skill, {{4, {}}, {3, Shortcut}, {Frames, {}}}, Digest);
	}

	/** One of her skills used from its shortcut in a jump's rise, then the frames after. */
	FScript VelvetAirScript(const char* Name, std::vector<FEnemyPlace> Enemies, int32 Skill, int32 Frames,
		const char* Digest)
	{
		return VelvetSkillScript(Name, std::move(Enemies), Skill,
			{{4, {}}, {6, {Cross, Jump}}, {4, {}}, {3, Shortcut}, {Frames, {}}}, Digest);
	}

	/** One of Mercedes's skills used from its shortcut (held a moment), the frames after, then any holds after those;
	 * her phozon points enough for any spell. */
	FScript MercedesUseScript(const char* Name, std::vector<FEnemyPlace> Enemies, int32 Skill, int32 Frames,
		std::vector<FHold> After, const char* Digest)
	{
		FScript Script = MercedesScript(Name, std::move(Enemies),
			Joined({Holds{{4, {}}, {3, Shortcut}, {Frames, {}}}, After}), Digest);
		Script.Skills = {Skill};
		Script.Shortcuts = {{Skill, ShortcutInput, false}};
		Script.StartPoints = 30.0f;
		return Script;
	}

	/** One of the eight directions his lightning saber's teleport reads: straight ahead. */
	constexpr ELogicalInput TeleportAhead = static_cast<ELogicalInput>(0x4B);

	/** The knight's slash met by a tap of R1 with the way toward it held, the gauge half spent: the dash carries her
	 * through the knight, its moment of evasion turns the strike away, and the dodge gives power back. */
	FScript DodgeScript(const char* Digest)
	{
		FScript Script{"dodge", {{65, 0, 130.0f}}, {{4, {}}, {1, {Up}}, {71, {}}, {2, {Dash, Absorb, Right}},
			{1, {DashTap, Right}}, {60, {}}}, Digest};
		Script.StartPower = 5000.0f;
		return Script;
	}

	/** The lunge used again and again with nothing before her, then the gauge left to come back. */
	std::vector<FHold> PowGaugeHolds()
	{
		std::vector<FHold> Out = {{4, {}}};
		for (int32 Use = 0; Use < 4; ++Use)
		{
			Out.push_back({3, Shortcut});
			Out.push_back({60, {}});
		}
		Out.push_back({140, {}});
		return Out;
	}

	const std::vector<ELogicalInput> Attack = {Square, Guard};
	const std::vector<ELogicalInput> AttackTap = {Square, Guard, Tap};

	std::vector<FHold> Combo()
	{
		std::vector<FHold> Out = {{4, {}}, {2, Attack}, {1, {Tap}}, {5, {}}};
		for (int32 Index = 0; Index < 14; ++Index)
		{
			Out.push_back({2, AttackTap});
			Out.push_back({6, {Tap}});
		}
		Out.push_back({2, AttackTap});
		Out.push_back({10, {Tap}});
		Out.push_back({56, {}});
		return Out;
	}

	/** Combos one after another, a count of them, each followed by some frames standing. */
	std::vector<FHold> Combos(int32 Count, int32 Rest = 40)
	{
		std::vector<FHold> Out;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Out = Joined({Out, Combo(), Holds{{Rest, {}}}});
		}
		return Out;
	}

	/** She stands a while, then walks 30 frames, right and left in turn, a count of times; then stands a last while. */
	std::vector<FHold> WalksAbout(int32 Still, int32 Count, int32 Last)
	{
		std::vector<FHold> Out;
		for (int32 Turn = 0; Turn < Count; ++Turn)
		{
			Out.push_back({Still, {}});
			Out.push_back({30, {Turn % 2 != 0 ? Left : Right}});
		}
		if (Last != 0)
		{
			Out.push_back({Last, {}});
		}
		return Out;
	}

	/** The combo's kill of a knight (at a level and left hit points), by her at a level with experience gathered. */
	/** An item used as the second frame begins (at a third of her hit points), the enemies given about her, standing. */
	FScript ItemScript(const char* Name, std::vector<FEnemyPlace> Enemies, int32 Frames, const char* Digest, FDrink Drink,
		int32 HitPoints = 40)
	{
		FScript Script{Name, std::move(Enemies), {{Frames, {}}}, Digest};
		Script.StartHitPoints = HitPoints;
		Script.Drinks = {Drink};
		return Script;
	}

	/** Items of her bag handed to her and used at their frames; her hit points and her POW set when given. */
	FScript BagScript(const char* Name, std::vector<FEnemyPlace> Enemies, std::vector<FHold> Holds, const char* Digest,
		std::vector<FBagUse> Uses, int32 HitPoints = -1, float Power = -1.0f)
	{
		FScript Script{Name, std::move(Enemies), std::move(Holds), Digest};
		Script.BagUses = std::move(Uses);
		Script.StartHitPoints = HitPoints;
		Script.StartPower = Power;
		return Script;
	}

	/** The item ring opened over a bag: the stage's menus read the frame's inputs, in a round. */
	FScript RingScript(const char* Name, std::vector<FEnemyPlace> Enemies, std::vector<FHold> Holds, const char* Digest,
		std::vector<std::pair<int32, int32>> Bag, int32 HitPoints = -1)
	{
		FScript Script{Name, std::move(Enemies), std::move(Holds), Digest};
		Script.RingBag = std::move(Bag);
		Script.StartHitPoints = HitPoints;
		Script.Round = 1;
		return Script;
	}

	/** The ring's scripts' bag (two fruits, two potions, a seed), and a fuller one: eleven fruits (a ring of ten and
	 * one of one), an egg, the material, an accessory, two potions, a seed. */
	const std::vector<std::pair<int32, int32>> RingBag = {{8, 0}, {9, 0}, {375, 0}, {376, 4}, {1, 0}};
	const std::vector<std::pair<int32, int32>> RingFullBag = {{8, 0}, {9, 0}, {10, 0}, {11, 0}, {12, 0}, {13, 0}, {14, 0},
		{15, 0}, {16, 0}, {17, 0}, {18, 0}, {212, 0}, {244, 0}, {250, 0}, {375, 0}, {376, 4}, {1, 0}};

	/** The menu's other screens' bags: food with a potion; seeds (three of one) with a fruit; four accessories with a
	 * fruit; the materials, mandragoras and potions mixed, with what a recipe asks for; more mandragoras for a grade. */
	const std::vector<std::pair<int32, int32>> MenuFood = {{8, 0}, {9, 0}, {10, 0}, {375, 0}};
	const std::vector<std::pair<int32, int32>> MenuSeeds = {{1, 0}, {1, 0}, {1, 0}, {2, 0}, {3, 0}, {8, 0}};
	const std::vector<std::pair<int32, int32>> MenuWear = {{250, 0}, {251, 0}, {252, 0}, {253, 0}, {8, 0}};
	const std::vector<std::pair<int32, int32>> MenuMixed = {{0xF4, 0}, {0xF6, 0}, {0xF6, 0}, {0xF9, 0}, {0x177, 0},
		{0x17E, 2}, {8, 0}, {0xD9, 0}, {0xEB, 0}};
	const std::vector<std::pair<int32, int32>> MenuRaised = {{0xF4, 0}, {0xF6, 0}, {0xF6, 0}, {0xF6, 0}, {0xF6, 0},
		{0xF9, 0}, {0x177, 0}, {0x17E, 2}};
	constexpr std::size_t Alchemy = 3, FirstRecipe = 10;

	/** Triangle opens the menu over a bag, then each press (a button for two frames, and the frames after) in turn. */
	FScript MenuScript(const char* Name, const std::vector<std::pair<std::vector<ELogicalInput>, int32>>& Presses,
		const char* Digest, std::vector<std::pair<int32, int32>> Bag, std::vector<FEnemyPlace> Enemies = {},
		int32 First = 10)
	{
		std::vector<FHold> Holds = {{First, {}}, {2, {Triangle}}, {38, {}}};
		for (const auto& [Buttons, After] : Presses)
		{
			Holds.push_back({2, Buttons});
			Holds.push_back({After, {}});
		}
		FScript Script = RingScript(Name, std::move(Enemies), std::move(Holds), Digest, std::move(Bag));
		Script.bScreens = true;
		Script.Tutorials = {Alchemy};
		return Script;
	}

	/** The keys of the doors' scripts' round, and a chest's. */
	constexpr int32 DoorKey = 617, OtherKey = 618, ChestKey = 632;
	const std::vector<int32> RoundKeys = {DoorKey, OtherKey};
	/** A door's ring is asked for: the interaction's button with up held. */
	const std::vector<ELogicalInput> Ask = {Interact, Up};

	/** She stands by doors and switches of the stage's, keys in her bag: each press (buttons for two frames, and the
	 * frames after) in turn. */
	FScript DoorScript(const char* Name, const std::vector<std::pair<std::vector<ELogicalInput>, int32>>& Presses,
		const char* Digest, std::vector<FFixtureRule> Rules = {{7, 60.0f, 0.0f, DoorKey, 0}},
		std::vector<std::pair<int32, int32>> Bag = {{ChestKey, 0}, {DoorKey, 0}})
	{
		std::vector<FHold> Holds = {{10, {}}};
		for (const auto& [Buttons, After] : Presses)
		{
			Holds.push_back({2, Buttons});
			Holds.push_back({After, {}});
		}
		FScript Script = RingScript(Name, {}, std::move(Holds), Digest, std::move(Bag));
		Script.Round = 7;
		Script.bScreens = true;
		Script.Rules = std::move(Rules);
		return Script;
	}

	/** Frames standing, turned left and back every 400 so that her long idle never begins. */
	std::vector<FHold> Standing(int32 Frames)
	{
		std::vector<FHold> Out;
		for (; 400 < Frames; Frames -= 400)
		{
			Out.push_back({398, {}});
			Out.push_back({1, {Left}});
			Out.push_back({1, {Right}});
		}
		Out.push_back({Frames, {}});
		return Out;
	}

	/** Holds strung together. */
	std::vector<FHold> Then(std::initializer_list<std::vector<FHold>> Parts)
	{
		std::vector<FHold> Out;
		for (const std::vector<FHold>& Part : Parts)
		{
			Out.insert(Out.end(), Part.begin(), Part.end());
		}
		return Out;
	}

	/** A seed planted from her bag at the tenth frame; then phozons released above where it lies, a count at a time
	 * every 40 frames from the 200th, for its plant to take. */
	FScript PlantScript(const char* Name, std::vector<FHold> Holds, const char* Digest, int32 Seed, int32 Releases,
		int32 Each = 2)
	{
		FScript Script{Name, {}, std::move(Holds), Digest};
		Script.BagUses = {{Seed, 0, 10}};
		for (int32 Index = 0; Index < Releases; ++Index)
		{
			Script.Releases.push_back({static_cast<std::size_t>(200 + 40 * Index), -1, Each, {0.0f, -300.0f}});
		}
		return Script;
	}

	/** A cursing cloud ahead of her as the second frame begins, which changes her into a frog; the enemies given about
	 * her, the holds her moves as one, her character. */
	FScript CursedScript(const char* Name, std::vector<FEnemyPlace> Enemies, std::vector<FHold> Holds, const char* Digest,
		int32 Character = PlayerCharacter::Gwendolyn)
	{
		FScript Script{Name, std::move(Enemies), std::move(Holds), Digest};
		Script.Character = Character;
		Script.Drinks = {{387, 4, 180.0f}};
		return Script;
	}

	/** The tongue's combo turned to a knight behind her, its lift up, then a jump and its tongue in the air. */
	std::vector<FHold> CursedCombo()
	{
		std::vector<FHold> Out = {{88, {}}, {4, {Left}}, {4, {}}, {2, Attack}, {1, {Tap}}, {5, {}}};
		for (int32 Index = 0; Index < 6; ++Index)
		{
			Out.push_back({2, AttackTap});
			Out.push_back({6, {Tap}});
		}
		Out.insert(Out.end(), {{30, {}}, {3, {Up}}, {2, {Square, Guard, Up}}, {1, {Tap, Up}}, {2, {Up}}, {50, {}},
			{6, {Cross, Jump}}, {4, {}}, {2, Attack}, {1, {Tap}}, {5, {}}});
		for (int32 Index = 0; Index < 4; ++Index)
		{
			Out.push_back({2, AttackTap});
			Out.push_back({6, {Tap}});
		}
		Out.push_back({70, {}});
		return Out;
	}

	FScript GrowthScript(const char* Name, FEnemyPlace Knight, const char* Digest, int32 Level, int32 Experience,
		bool bBattle = false)
	{
		FScript Script{Name, {Knight}, Combo(), Digest};
		Script.StartLevel = Level;
		Script.StartExperience = Experience;
		Script.bBattle = bBattle;
		return Script;
	}

	/** An upper slash, then an air combo pressed on ahead after what it has thrown. */
	std::vector<FHold> UpperAirCombo()
	{
		std::vector<FHold> Out = {{4, {}}, {3, {Up}}, {2, {Square, Guard, Up}}, {1, {Tap, Up}}, {2, {Up}}, {16, {}}};
		for (int32 Index = 0; Index < 12; ++Index)
		{
			Out.push_back({2, {Square, Guard, Tap, Right}});
			Out.push_back({8, {Tap, Right}});
		}
		Out.push_back({150, {}});
		return Out;
	}

	std::vector<FHold> AirCombo()
	{
		std::vector<FHold> Out = {{4, {}}, {6, {Cross, Jump}}, {4, {}}, {2, Attack}, {1, {Tap}}, {5, {}}};
		for (int32 Index = 0; Index < 8; ++Index)
		{
			Out.push_back({2, AttackTap});
			Out.push_back({6, {Tap}});
		}
		Out.push_back({2, AttackTap});
		Out.push_back({10, {Tap}});
		Out.push_back({66, {}});
		return Out;
	}

	/** A script's holds cut after its first frames. */
	std::vector<FHold> FirstFrames(std::vector<FHold> Holds, int32 Count)
	{
		std::vector<FHold> Out;
		for (FHold& Hold : Holds)
		{
			if (Count <= 0)
			{
				break;
			}
			Hold.Frames = std::min(Hold.Frames, Count);
			Count -= Hold.Frames;
			Out.push_back(std::move(Hold));
		}
		return Out;
	}

	/** A mandragora in the ground beside her, struck out of it by the first of her combo, then left to itself. */
	FScript MandragoraScript(const char* Name, int32 Variant, const char* Digest)
	{
		return ThingScript(Name, Then({FirstFrames(Combo(), 60), Standing(1100)}), Digest, FMandragora::Type, Variant, 100.0f,
			-1, 0, {244, 374, 375, 382});
	}

	/** A script's holds, then frames with nothing held. */
	std::vector<FHold> ThenIdle(std::vector<FHold> Holds, int32 Frames)
	{
		Holds.push_back({Frames, {}});
		return Holds;
	}

	const std::vector<ELogicalInput> R1Held = {Dash, Absorb};
	const std::vector<ELogicalInput> CrouchHeld = {Down, DownOnly};

	/** A character played by chance, alone (1) or against a knight that outlives it (2), his or her own hit points enough
	 * as well. */
	FScript ByChance(const char* Name, int32 Character, int32 Place, const char* Digest)
	{
		constexpr int32 Frames = 1200, Sturdy = 100000;
		FScript Script{Name, {}, {{Frames, {}}}, Digest};
		Script.Character = Character;
		if (Place == 2)
		{
			Script.Enemies = {{FElfKnight::Type, 0, 150.0f, 1, Sturdy}};
			Script.StartHitPoints = Sturdy;
		}
		Script.Pads = PadByChance(static_cast<uint32>(0x100 * (Character + 1) + Place), Frames);
		return Script;
	}

	/** The plain forms' way about: long walks stopped by either foot, turns, crouches, then every button they do not answer. */
	std::vector<FHold> PlainMoves(int32 Still)
	{
		const std::vector<ELogicalInput> Low{Down, DownOnly, Square, Guard, DownSquare}, LowCharged{Square, Guard, Charge, DownSquare, Down, DownOnly};
		return {{Still, {}}, {200, {Right}}, {40, {}}, {47, {Left}}, {40, {}}, {6, {Right}}, {40, {}}, {25, {Left}}, {25, {Right}},
			{30, {}}, {40, CrouchHeld}, {20, {Down, DownOnly, Square, DownSquare}}, {10, {Down, DownOnly, Left}}, {30, CrouchHeld},
			{30, {}}, {6, {Cross, Jump}}, {20, {}}, {2, {Square, Guard}}, {1, {Tap}}, {20, {}}, {20, {Square, Guard, Right}},
			{20, {Up, Square, Guard}}, {40, R1Held}, {1, {DashTap}}, {30, {}}, {30, {Right, Dash, Absorb}}, {60, LowCharged},
			{3, CrouchHeld}, {60, {}}};
	}

	/** Gwendolyn in her dress, Cornelius or Velvet unarmed, alone; as a frog when cursed. */
	FScript PlainFormScript(const char* Name, int32 Form, std::vector<FHold> Holds, const char* Digest, bool bCursed = false)
	{
		FScript Script{Name, {}, std::move(Holds), Digest};
		Script.Character = Form;
		if (bCursed)
		{
			Script.Drinks = {{387, 4, 180.0f}};
		}
		return Script;
	}

	/** What a player does more than once: the attack upward from the ground and again in the air, till it is refused, and
	 * after landing; the one to a side in the air and on the ground; the dive with square held on, let go early and late;
	 * and the double jump held, twice. */
	std::vector<FHold> MovesAgain()
	{
		const std::vector<ELogicalInput> Low{Square, Guard, DownSquare, Down, DownOnly}, LowCharged{Square, Guard, DownSquare, Down, DownOnly, Charge};
		const Holds Upward{{3, {Up}}, {2, {Square, Guard, Up}}, {1, {Tap, Up}}, {2, {Up}}};
		const Holds Side{{14, {Square, Guard, Right}}, {1, {Tap}}, {10, {}}};
		const Holds Jumps{{6, {Cross, Jump}}};
		const auto Dives = [&](int32 HeldOn) { return Joined({Jumps, Holds{{10, {}}, {3, CrouchHeld}, {19, Low}, {HeldOn, LowCharged}, {6, CrouchHeld}, {50, {}}}}); };
		const Holds Glides = Joined({Jumps, Holds{{8, {}}}, Jumps, Holds{{6, {}}, {50, {Cross, Jump}}, {70, {}}}});
		return Joined({Holds{{4, {}}}, Upward, Holds{{26, {}}}, Upward, Holds{{20, {}}}, Upward, Holds{{80, {}}}, Upward, Holds{{90, {}}},
			Jumps, Holds{{4, {}}}, Side, Side, Side, Side, Holds{{60, {}}}, Side, Side, Holds{{40, {}}}, Dives(21), Dives(70), Glides, Glides});
	}

	/** A frog's ways about, then its leap charged to its last level and to its first. */
	std::vector<FHold> CursedMoves()
	{
		const std::vector<ELogicalInput> Gathering = {Square, Guard, DownSquare, Down, DownOnly};
		const std::vector<ELogicalInput> Charged = {Square, Guard, Charge, DownSquare, Down, DownOnly};
		return {{88, {}}, {20, {Right}}, {6, {Cross, Jump}}, {8, {}}, {6, {Cross, Jump}}, {6, {}}, {20, {Cross, Jump}},
			{3, CrouchHeld}, {2, Gathering}, {1, {Tap, Down, DownOnly}}, {40, {}}, {20, CrouchHeld}, {20, {}}, {2, R1Held},
			{1, {DashTap}}, {30, {}}, {40, R1Held}, {20, {}}, {6, CrouchHeld}, {19, Gathering}, {61, Charged},
			{3, CrouchHeld}, {80, {}}, {6, CrouchHeld}, {19, Gathering}, {6, Charged}, {3, CrouchHeld}, {80, {}}};
	}

	/** The player-actions scripts the oracle shares: an up attack, a side attack, a dive from a jump, a glide, the
	 * crouching thrust charged to its third level (its last rest left to the script that uses it). */
	std::vector<FHold> UpAttack()
	{
		return {{4, {}}, {3, {Up}}, {2, {Square, Guard, Up}}, {1, {Tap, Up}}, {2, {Up}}, {50, {}}};
	}

	std::vector<FHold> SideAttack()
	{
		return {{4, {}}, {14, {Square, Guard, Right}}, {1, {Tap}}, {59, {}}};
	}

	std::vector<FHold> AirDown()
	{
		return {{4, {}}, {6, {Cross, Jump}}, {10, {}}, {3, CrouchHeld}, {2, {Square, Guard, DownSquare, Down, DownOnly}},
			{1, {Tap, Down, DownOnly}}, {2, CrouchHeld}, {70, {}}};
	}

	/** Mercedes's homing bolts charged from a crouch and loosed, a number of times. */
	std::vector<FHold> HomingVolleys(int32 Count)
	{
		std::vector<FHold> Out = {{4, {}}};
		for (int32 Volley = 0; Volley < Count; ++Volley)
		{
			Out.push_back({6, CrouchHeld});
			Out.push_back({19, {Square, Guard, DownSquare, Down, DownOnly}});
			Out.push_back({91, {Square, Guard, Charge, DownSquare, Down, DownOnly}});
			Out.push_back({3, CrouchHeld});
			Out.push_back({40, {}});
		}
		return Out;
	}

	std::vector<FHold> GlideHolds()
	{
		return {{4, {}}, {6, {Cross, Jump}}, {8, {}}, {6, {Cross, Jump}}, {6, {}}, {50, {Cross, Jump}}, {20, {}},
			{4, CrouchHeld}, {60, {}}};
	}

	/** Her glides, a count of times over. */
	std::vector<FHold> Glides(int32 Count)
	{
		std::vector<FHold> Out;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Out = Joined({Out, GlideHolds()});
		}
		return Out;
	}

	std::vector<FHold> ThirdCharge()
	{
		return {{4, {}}, {6, CrouchHeld}, {19, {Square, Guard, DownSquare, Down, DownOnly}},
			{91, {Square, Guard, Charge, DownSquare, Down, DownOnly}}, {3, CrouchHeld}};
	}

	/** Oswald's berserk called with its power full, then held until it has played. */
	std::vector<FHold> CallBerserk()
	{
		return {{4, {}}, {20, {Berserk}}, {70, {}}};
	}

	/** One of Oswald's skills used from its shortcut once his berserk, called with its power full, has risen. */
	FScript OswaldBerserkUseScript(const char* Name, std::vector<FEnemyPlace> Enemies, int32 Skill, int32 Frames,
		const char* Digest)
	{
		FScript Script = OswaldSkillScript(Name, std::move(Enemies), Skill,
			Joined({CallBerserk(), Holds{{3, Shortcut}, {Frames, {}}}}), Digest);
		Script.StartBerserk = 100.0f;
		return Script;
	}

	/** The combo's kill, a few steps toward the drops as they land, then a crouch beside the item in reach. */
	std::vector<FHold> TakeDrops()
	{
		std::vector<FHold> Out = FirstFrames(Combo(), 136);
		for (const FHold& Hold : std::initializer_list<FHold>{{60, {}}, {5, {Right}}, {4, {}}, {14, CrouchHeld}, {20, {}}})
		{
			Out.push_back(Hold);
		}
		return Out;
	}

	/** The combo mashed to its fourth hit, then a longer wait. */
	std::vector<FHold> LuckyCombo()
	{
		std::vector<FHold> Out = Combo();
		Out.back().Frames = 90;
		return Out;
	}

	/** His lightning saber drawn with no one about: a walk, a teleport ahead held twice over, then put away. */
	std::vector<FHold> SaberTeleport()
	{
		return {{4, {}}, {3, Shortcut}, {300, {}}, {30, {Right}}, {10, {}}, {30, {Square, Guard, TeleportAhead}},
			{40, {}}, {3, Shortcut}, {90, {}}};
	}

	/** His lightning saber drawn as a knight comes, then his combo mashed into it. */
	std::vector<FHold> SaberCombo()
	{
		std::vector<FHold> Out = {{4, {}}, {3, Shortcut}, {300, {}}};
		const std::vector<FHold> Mash = Combo();
		Out.insert(Out.end(), Mash.begin() + 1, Mash.end());
		return Out;
	}

	/** The combo's kill, ten coins scattered and settled, then a run through them. */
	std::vector<FHold> RunThroughCoins()
	{
		std::vector<FHold> Out = FirstFrames(Combo(), 136);
		Out.push_back({100, {}});
		Out.push_back({30, {Right}});
		Out.push_back({40, {}});
		return Out;
	}

	/** The combo's kill, then R1 held. */
	std::vector<FHold> AbsorbAfterKill()
	{
		std::vector<FHold> Out = FirstFrames(Combo(), 80);
		Out.push_back({50, R1Held});
		Out.push_back({40, {}});
		return Out;
	}

	constexpr int32 Knight = FElfKnight::Type, Hunter = FElfHunter::Type, Caster = FElfCaster::Type;
	constexpr int32 Elemental = FElemental::Type, Goblin = FGoblin::Type, Valkyrie = FValkyrie::Type;
	constexpr int32 Warrior = FWarrior::Type, Salamander = FSalamander::Type, TrollKid = FTrollKid::Type;
	constexpr int32 Grizzly = FGrizzly::Type;
	constexpr int32 Haunt = FHaunt::Type;
	constexpr int32 Beehive = FBeehive::Type, Bee = FBee::Type;
	constexpr int32 Geist = FGeist::Type, GeistLady = FGeistLady::Type;
	constexpr int32 Troll = FTroll::Type;
	constexpr int32 Dwarf = FDwarf::Type;
	constexpr int32 SteelArmor = FSteelArmor::Type;
	constexpr int32 GhoulDog = FGhoul::DogType, GhoulFish = FGhoul::FishType, GhoulBird = FGhoul::BirdType;
	constexpr int32 Frog = FFrog::Type;
	/** The bodies' key for the giant toad, whose body is its own (the other frogs share theirs). */
	constexpr int32 GiantToadBody = 1000 + FFrog::Type;
	constexpr int32 WizardEye = FWizardEye::Type;
	/** The bodies' key for the beholder, whose body is its own. */
	constexpr int32 BeholderBody = 1000 + FWizardEye::Type;
	constexpr int32 Mage = FMage::Type;
	/** The bodies' key for the sorsal, whose body is its own. */
	constexpr int32 SorsalBody = 1000 + FMage::Type;
	constexpr int32 Volcano = FVolcano::Type;
	constexpr int32 Creeps = FCreeps::Type;
	constexpr int32 Griffon = FGriffon::Type;
	constexpr int32 Gargoyle = FGargoyle::Type;
	constexpr int32 UnicornKnight = FUnicornKnight::Type;
	constexpr int32 AxeKnight = FAxeKnight::Type;
	constexpr int32 Manticore = FManticore::Type;
	constexpr int32 Berserker = FBerserker::Type;
	constexpr int32 Bugbear = FBugbear::Type;
	constexpr int32 Wraith = FWraith::Type;
	constexpr int32 Alraune = FAlraune::Type;
	constexpr int32 AlrauneChild = FAlrauneChild::Type;
	constexpr int32 AlrauneBulb = FAlrauneBulb::Type;
	constexpr int32 AlrauneMandragora = FAlrauneMandragora::Type;
	constexpr int32 FrostGiant = FFrostGiant::Type;
	constexpr int32 Vulcan = FVulcan::Type;
	constexpr int32 PhoenixRider = FPhoenixRider::Type;
	constexpr int32 Ooze = FOoze::Type;
	constexpr int32 GyroDwarf = FGyroDwarf::Type;
	constexpr int32 Battleship = FBattleship::Type;
	constexpr int32 KingOoze = FKingOoze::Type;
	constexpr int32 Boltergeist = FBoltergeist::Type;
	constexpr int32 Myconid = FMyconid::Type;
	constexpr int32 VelvetEnemy = FVelvetEnemy::Type;
	constexpr int32 MercedesEnemy = FMercedesEnemy::Type;
	constexpr int32 Belial = FBelial::Type;
	constexpr int32 Wagner = FWagner::Type;
	constexpr int32 Skulldy = FSkulldy::Type;
	constexpr int32 Valdo = FSkulldy::ValdoType;
	constexpr int32 Brigand = FBrigand::Type;
	constexpr int32 Odette = FOdette::Type;
	constexpr int32 Odin = FOdin::Type;
	constexpr int32 Leventhan = FLeventhan::Type;
	constexpr int32 LastDragon = FLastDragon::Type;
	constexpr int32 Galon = FGalonPart::Type, SixEyedBeast = FBeastPart::Type;
	constexpr int32 Cauldron = FCauldronPart::Type, CauldronDrone = FCauldronDrone::Type;
	constexpr int32 Onyx = FOnyx::Type;
	constexpr int32 OswaldEnemy = FOswaldEnemy::Type;

	/** Her jumps beside a myconid: 20 frames, then 36 jumps 40 frames apart, then 100 frames. */
	std::vector<FHold> MyconidJumps()
	{
		std::vector<FHold> Out = {{20, {}}};
		for (int32 Index = 0; Index < 36; ++Index)
		{
			Out.push_back({6, {Cross, Jump}});
			Out.push_back({34, {}});
		}
		Out.push_back({100, {}});
		return Out;
	}

	/** Three ice elementals' touches, then a struggle out of the freeze: a button pressed every other frame. */
	std::vector<FHold> FreezeStruggle()
	{
		std::vector<FHold> Out = {{250, {}}};
		for (int32 Index = 0; Index < 60; ++Index)
		{
			Out.push_back({1, {static_cast<ELogicalInput>(0)}});
			Out.push_back({1, {}});
		}
		Out.push_back({130, {}});
		return Out;
	}

	const FScript Scripts[] = {
		{"combo", {{Knight, 0, 70.0f}}, Combo(), "5ea4522ec733f721"},
		{"slash", {{Knight, 0, 130.0f}}, {{4, {}}, {1, {Up}}, {115, {}}}, "2227ad4100da7aaf"},
		{"guarded", {{Knight, 0, 130.0f}}, {{4, {}}, {1, {Up}}, {55, {}}, {19, Attack}, {21, {Square, Guard, Charge}},
			{20, {}}}, "177c1020053df966"},
		// On Hard, struck by her combos as it guards: two guarded blows in a row, its counter's wait run out, and its
		// counter.
		OnDifficulty(EDifficulty::Hard, {"knightcounter", {{Knight, 0, 100.0f}}, Joined({Holds{{64, {}}}, Combos(2)}),
			"f58bc48b77165abb"}),
		// Her combo in accessories of attack, defence and damage; the knight's slash on her in accessories of most hit
		// points, defence and a ward; the same two blessed (strike power and fortune; toughness and her shelter).
		DressedScript("equipcombo", {{Knight, 0, 70.0f}}, Combo(), "64cb3382bfc7eb94", {255, 261, 329}),
		DressedScript("equipslash", {{Knight, 0, 130.0f}}, {{4, {}}, {1, {Up}}, {115, {}}}, "514b2da4dfb8f77c", {321, 261, 303}),
		DressedScript("buffcombo", {{Knight, 0, 70.0f}}, Combo(), "d91ffc419ef5dc3c", {},
			{{EffectKind::StrikePower, 600, {50.0f, 10.0f, 0.0f}}, {EffectKind::Fortune, 600, {20.0f, 2.0f, 10.0f}}}),
		DressedScript("buffslash", {{Knight, 0, 130.0f}}, {{4, {}}, {1, {Up}}, {115, {}}}, "544a08fccbef8bf0", {},
			{{EffectKind::Toughness, 600, {40.0f, 10.0f, 0.0f}}, {EffectKind::Shelter, 600, {30.0f, 0.0f, 10.0f}}}),
		// Her abilities learned: the one raising her damage accessory, her down upgrade, her air and behind strikes; the
		// air ability on her air combo's dive.
		[]
		{
			FScript Script = DressedScript("abilitycombo", {{Knight, 0, 70.0f}}, Combo(), "8d528eb396d078fc", {329}, {},
				{0x7A, 19, 0x73, 0x74});
			// The primary skill's shortcut has the oracle's gauge take its offence, as a save would.
			Script.Shortcuts = {{19, ShortcutInput, false}};
			return Script;
		}(),
		DressedScript("abilityair", {{Knight, 0, 150.0f}}, Joined({Slice(AirDown(), 0, 7), Holds{{80, {}}}}),
			"82e07edc38e8b40c", {}, {}, {0x73}),
		// The guarded slash with her guard's ability learned: its blessing raises the combo she mashes after it.
		DressedScript("guardstrike", {{Knight, 0, 130.0f}}, Joined({Holds{{4, {}}, {1, {Up}}, {55, {}}, {19, Attack},
			{21, {Square, Guard, Charge}}, {20, {}}, {12, {Right}}}, Slice(Combo(), 1, Combo().size() - 1)}), "d2d26192fcedbe2c",
			{}, {}, {0x72}),
		// The ice elementals' freeze on her in accessories that ward off statuses and thaw a freeze, her resistance
		// learned; the fire elemental's touch under a fire ward; her combo badly hurt with her freezing ability.
		DressedScript("statusward", {{Elemental, 2, 300.0f}, {Elemental, 2, 450.0f}, {Elemental, 2, 600.0f}},
			FreezeStruggle(), "bbacc689ad9897f5", {299, 280}, {}, {0x71}),
		DressedScript("fireward", {{Elemental, 0, 300.0f}}, {{300, {}}, {90, {Right}}, {210, {}}}, "80a379e257195c73", {},
			{{EffectKind::FireWard, 600, {30.0f, 0.0f, 0.0f}}}),
		DressedScript("skillfreeze", {{Knight, 0, 70.0f}}, Combo(), "7e2c6762e3e5c7a3", {}, {}, {0x70}, 10),
		// Her ice blitz with her freeze upgrade under her ice power; Velvet's combo badly hurt with her burning ability.
		[]
		{
			FScript Script = SpellScript("iceupgrade", {{Knight, 0, 400.0f}}, 6, 200, "8a9394c4cf7a89bf");
			Script.Skills = {6, 20};
			Script.Shortcuts.push_back({20, ShortcutInput + 1, false});
			Script.Effects = {{EffectKind::IcePower, 600, {0.0f, 50.0f, 10.0f}}};
			return Script;
		}(),
		[]
		{
			FScript Script = DressedScript("velvetburn", {{Knight, 0, 70.0f}}, Combo(), "1e5ba25f6ed5d2bf", {}, {}, {0xB0}, 10);
			Script.Character = PlayerCharacter::Velvet;
			return Script;
		}(),
		// The squad about her in an accessory that pulls; her dive in a heavy one; the kill and the draw in one that
		// spends her stock for damage.
		DressedScript("pullsquad", {{Knight, 0, 200.0f}, {Knight, 0, 340.0f}, {Knight, 0, -260.0f}}, {{240, {}}},
			"ae8a1689867680ee", {304}),
		DressedScript("heavydive", {{Knight, 0, 120.0f}}, {{4, {}}, {6, {Cross, Jump}}, {10, {}}, {3, CrouchHeld},
			{2, {Square, Guard, DownSquare, Down, DownOnly}}, {1, {Tap, Down, DownOnly}}, {2, CrouchHeld}, {90, {}}},
			"091b7137feaec5cb", {354}),
		[]
		{
			std::vector<FHold> Holds = AbsorbAfterKill();
			Holds.back().Frames = 240;
			return DressedScript("stockspend", {{Knight, 0, 70.0f}}, Holds, "b674cb9dad195f4f", {361});
		}(),
		// The knight's slash on her after potions (hit points, toughness, an ice ward) from a third of her hit points;
		// her combo after potions of strike power and fortune.
		[]
		{
			FScript Script = DressedScript("potionslash", {{Knight, 0, 130.0f}}, {{4, {}}, {1, {Up}}, {115, {}}},
				"a0397818681fa572", {}, {}, {}, 40);
			Script.Drinks = {{382, 2}, {390, 0}, {401, 0}};
			return Script;
		}(),
		[]
		{
			FScript Script = DressedScript("potioncombo", {{Knight, 0, 70.0f}}, Combo(), "ef103b676fd865e9", {});
			Script.Drinks = {{389, 1}, {386, 0}};
			return Script;
		}(),
		// Her combo from forty hit points in the ring that gives her back a share of the damage she deals.
		DressedScript("equipheal", {{Knight, 0, 70.0f}}, Combo(), "ef1c57860814e41f", {310}, {}, {}, 40),
		// Her combo after the gold potion at its best grade: now and then a strike knocks a coin out of the knight.
		[]
		{
			FScript Script = DressedScript("richescombo", {{Knight, 0, 70.0f}}, Combo(), "0a620674c8a3be32", {});
			Script.Drinks = {{381, 8}};
			return Script;
		}(),
		// Items used ahead of her, a knight beyond: a fire on the ground; a freezing mist; a bottle's drain (its phozons
		// and her hit points back); a killing cloud; a burst and its glow; two rows of smoke; a row of stones; three
		// killing clouds; a whirlwind at her feet that draws the knight in.
		ItemScript("itemfire", {{Knight, 0, 200.0f}}, 200, "545dd1b50b94503d", {376, 4, 180.0f}),
		ItemScript("itemmist", {{Knight, 0, 200.0f}}, 200, "e3bd0782f7aed195", {377, 4, 180.0f}),
		ItemScript("itemdrain", {{Knight, 0, 200.0f}}, 200, "0bdbf1f6f0e652c1", {378, 4, 180.0f}),
		ItemScript("itemcloud", {{Knight, 0, 200.0f}}, 240, "c533b17e1b817ad5", {385, 4, 180.0f}),
		ItemScript("itemburst", {{Knight, 0, 200.0f}}, 200, "430cb7485e287dc4", {393, 4, 180.0f}),
		ItemScript("itemsmoke", {{Knight, 0, 200.0f}}, 200, "6b6f378f9bd01f19", {394, 4, 60.0f}),
		ItemScript("itemstones", {{Knight, 0, 200.0f}}, 200, "2fd8a5fd9904853b", {396, 4, 60.0f}),
		ItemScript("itemclouds", {{Knight, 0, 200.0f}}, 240, "751c3f5ac90be3c2", {404, 4, 180.0f}),
		ItemScript("itemwind", {{Knight, 0, 200.0f}}, 240, "ba105018cb96d5fc", {397, 4, 0.0f}),
		// The circles of sparks, an elemental far behind her: three for a while; a store of them as long as they last.
		ItemScript("itemcircle", {{Knight, 0, 120.0f}, {Elemental, 0, -900.0f}}, 240, "fe6bec604cd60394", {380, 4}, -1),
		ItemScript("itemstore", {{Knight, 0, 120.0f}, {Elemental, 0, -900.0f}}, 240, "50c04a15ddc6c9fb", {383, 4}, -1),
		// A meal and a mandragora's fruit eaten from a third of her hit points (her growth taken each frame); the phozon
		// points a potion gives.
		[]
		{
			FScript Script = ItemScript("itemmeal", {}, 60, "94abf6f0568b9734", {30, 0});
			Script.StartExperience = 0;
			return Script;
		}(),
		[]
		{
			FScript Script = ItemScript("itemfruit", {}, 60, "5f65292095bb5cfd", {245, 0});
			Script.StartExperience = 0;
			return Script;
		}(),
		ItemScript("itempoints", {}, 60, "b06fc899eee52c0c", {392, 4}, -1),
		// A cursing cloud on its own: it goes and leaves its curse where it was, which strikes her (anyone) and changes
		// her into a frog. Over a knight: its curse takes hold and changes the knight into a frog, which it follows until
		// the curse wears off; and then her too.
		ItemScript("itemcurse", {}, 320, "5125ab5ad3298bb1", {387, 4, 180.0f}, -1),
		ItemScript("itemcursed", {{Knight, 0, 200.0f}}, 320, "bdb638c66415af9f", {387, 4, 180.0f}),
		// Changed into a frog, her moves as one: its tongue's combo at a knight behind her, its lift up and its tongue in
		// the air; its ways about (no glide, dive nor absorbing) and its leap charged to its last level and its first; its
		// dash at a knight behind it, struck, another after it, and one the other way.
		CursedScript("cursedcombo", {{Knight, 0, -160.0f}}, CursedCombo(), "14cbae3bda96e127"),
		CursedScript("cursedmoves", {}, CursedMoves(), "e613d0564d5c086a"),
		CursedScript("curseddash", {{Knight, 0, -260.0f}}, {{88, {}}, {4, {Left}}, {4, {}}, {14, {Square, Guard, Left}},
			{1, {Tap}}, {12, {}}, {14, {Square, Guard, Left}}, {1, {Tap}}, {60, {}}, {14, {Square, Guard, Right}}, {1, {Tap}},
			{90, {}}}, "2681c393d69840fe"),
		// Items of her bag handed to her as the item ring hands one over: a meal eaten; one eaten on with her button
		// held and its seed dropped; a fruit's seed dropped; a potion drunk; potions held up; thrown, thrown apart; a seed
		// thrown; a meal in her hand as a knight's slash strikes her; a seed planted.
		BagScript("useeat", {}, {{200, {}}}, "22c2b74325059be1", {{8, 0, 10}}, 40, 100.0f),
		BagScript("useeatmore", {}, {{10, {}}, {410, {KeepEating}}}, "0afc85bf63a56af0", {{9, 0, 10}}, 40, 100.0f),
		BagScript("useeatseed", {}, {{220, {}}}, "3151b6aa5a742ad1", {{10, 0, 10}}, 40),
		BagScript("usedrink", {}, {{200, {}}}, "6680816e8b5d8b1d", {{375, 0, 10}}, 40),
		BagScript("useholdup", {}, {{200, {}}}, "c21d344af6bbf1e0", {{392, 0, 10}}),
		BagScript("usewind", {{Knight, 0, 200.0f}}, {{240, {}}}, "0b6be75808a04b9a", {{397, 0, 10}}),
		BagScript("usethrow", {{Knight, 0, 250.0f}}, {{200, {}}}, "952a611f175f854d", {{376, 4, 10}}),
		BagScript("usethrowapart", {{Knight, 0, 250.0f}}, {{200, {}}}, "4dc13985128855da", {{377, 4, 10}}),
		BagScript("usethrowseed", {}, {{200, {}}}, "df0604dc714d193a", {{229, 0, 10}}),
		BagScript("usestruck", {{Knight, 0, 130.0f}}, {{300, {}}}, "bffc688754c06902", {{8, 0, 60}}, 200),
		BagScript("useplant", {}, {{200, {}}}, "156a0af188930b17", {{1, 0, 10}}),
		PlantScript("plantmulberry", Then({{{60, {}}, {60, {Right}}}, Standing(640), {{24, {Left}}, {6, {}}, {2, Attack},
			{1, {Tap}}, {5, {}}, {2, Attack}, {1, {Tap}}, {80, {}}, {17, {Left}}, {6, {}}, {2, Attack}, {1, {Tap}}, {5, {}},
			{2, Attack}, {1, {Tap}}, {60, {}}, {20, {Right}}, {100, {}}}}), "494253194d4e25a0", 1, 3),
		PlantScript("plantnapple", Then({{{60, {}}, {60, {Right}}}, Standing(1580)}), "92aea9a79c3c0b2b", 4, 10, 3),
		PlantScript("plantbaromett", Then({{{60, {}}, {60, {Right}}}, Standing(1180)}), "80945f434f81bbaf", 5, 12, 3),
		PlantScript("plantruewort", Then({{{60, {}}, {60, {Right}}}, Standing(780)}), "9445f38080c1c178", 6, 10, 4),
		PlantScript("plantgrape", Then({{{60, {}}, {60, {Right}}}, Standing(980)}), "16bd880735a2066d", 3, 7),
		PlantScript("plantrosemile", Then({{{60, {}}, {60, {Right}}}, Standing(580)}), "ea6cd6bd09d37ecf", 7, 0),
		// An egg planted and six seeds left lying by the muggles she eats (stored first and eaten from the bag's end,
		// so that no place moves): the chick pecks three up and grows into a hen, who pecks three more and lays.
		BagScript("plantchick", {}, {{1600, {}}}, "4c0e1ad74438c879", {{10, 0, 900}, {10, 0, 740}, {10, 0, 580},
			{10, 0, 420}, {10, 0, 260}, {10, 0, 100}, {212, 0, 10}}),
		PlantScript("plantegg", Then({{{60, {}}, {60, {Right}}}, Standing(980)}), "2982725228fd89f0", 212, 0),
		[]
		{
			// A wild rose beside a seed she plants: once the seed lies within its reach it gives its phozons off, for
			// the seeds first (the seed takes its whole need, the rest come to her).
			FScript Script = ThingScript("wildrose", Then({{{60, {}}, {60, {Right}}}, Standing(480)}), "66fcdcdac9b5e00e",
				FWildRose::Type, 0, 200.0f);
			Script.BagUses = {{1, 0, 10}};
			return Script;
		}(),
		// The item ring: triangle opens it (the stage held but for her), the ring turned to its second item, which circle
		// takes: a muggle eaten.
		RingScript("ringeat", {}, {{10, {}}, {2, {Triangle}}, {70, {}}, {2, {MenuRight}}, {30, {}},
			{2, {MenuConfirm, Talk}}, {200, {}}}, "20b9d83a235eaaa4", RingBag, 40),
		// The ring turned both ways (left past its first item, right held for its repeats, up and down held), its
		// categories changed on and back, then let go with the cancel; she walks after.
		RingScript("ringcancel", {}, {{10, {}}, {2, {Triangle}}, {60, {}}, {2, {MenuLeft}}, {14, {}}, {2, {MenuLeft}},
			{14, {}}, {40, {MenuRight}}, {14, {}}, {12, {MenuUp}}, {14, {}}, {12, {MenuDown}}, {14, {}}, {2, {MenuNext}},
			{16, {}}, {2, {MenuNext}}, {16, {}}, {2, {MenuBack}}, {16, {}}, {2, {MenuCancel}}, {40, {}}, {30, {Right}},
			{30, {}}}, "2c9e6268b71c0935", RingFullBag),
		// A knight walking up as the ring opens stands held while she chooses: the next category's potion, drunk.
		RingScript("ringdrink", {{Knight, 0, 320.0f}}, {{30, {}}, {2, {Triangle}}, {60, {}}, {2, {MenuNext}}, {30, {}},
			{2, {MenuConfirm, Talk}}, {220, {}}}, "f0e19d03dda58860", RingBag, 40),
		// The ring's first item thrown away (triangle held and the discard pressed): the ring stays up, and the cancel
		// lets it go.
		RingScript("ringdiscard", {}, {{10, {}}, {2, {Triangle}}, {70, {}}, {6, {MenuTriangle}},
			{2, {MenuTriangle, MenuDiscard}}, {60, {}}, {2, {MenuCancel}}, {100, {}}}, "614d93cb1a54ae6b", RingBag),
		// A mandragora she has none of is not taken (the third category's first); the next category's seed is, and
		// planted.
		RingScript("ringplant", {}, {{10, {}}, {2, {Triangle}}, {70, {}}, {2, {MenuNext}}, {20, {}}, {2, {MenuNext}},
			{20, {}}, {2, {MenuConfirm, Talk}}, {20, {}}, {2, {MenuNext}}, {20, {}}, {2, {MenuConfirm, Talk}}, {200, {}}},
			"a209eec25e7450d7", RingBag),
		// The seeds laid on their pallet (the last of one, two kinds; the last taken back and laid again), then planted in
		// a row.
		MenuScript("menuseeds", {{{MenuBack}, 12}, {{MenuSquare}, 46}, {{MenuSquare}, 34}, {{MenuRight}, 12},
			{{MenuSquare}, 34}, {{MenuCancel}, 34}, {{MenuSquare}, 34}, {{MenuConfirm, Talk}, 170}}, "e9b4750aa41677a2", MenuSeeds),
		// Food laid on its pallet and eaten in turn, the last laid first; then with a knight about, whose strike has what
		// is left put back.
		[]
		{
			FScript Script = MenuScript("menufood", {{{MenuSquare}, 46}, {{MenuRight}, 12}, {{MenuSquare}, 34},
				{{MenuRight}, 12}, {{MenuSquare}, 34}, {{MenuConfirm, Talk}, 420}}, "6e4f220a2402e130", MenuFood);
			Script.StartHitPoints = 40;
			return Script;
		}(),
		MenuScript("menustruck", {{{MenuSquare}, 46}, {{MenuRight}, 12}, {{MenuSquare}, 34}, {{MenuRight}, 12},
			{{MenuSquare}, 34}, {{MenuConfirm, Talk}, 320}}, "b9de8318c6e59db9", MenuFood, {{Knight, 0, 250.0f}}, 30),
		// The same with a blessing that holds through her next strike: its time stands still until the last is eaten.
		[]
		{
			FScript Script = MenuScript("menublessed", {{{MenuSquare}, 46}, {{MenuRight}, 12}, {{MenuSquare}, 34},
				{{MenuConfirm, Talk}, 330}}, "720bff7800dd397d", MenuFood);
			Script.StartHitPoints = 40;
			Script.Effects = {{0x2A, 600, {50.0f, 0.0f, 0.0f}}};
			Script.Blessing = 0x2A;
			return Script;
		}(),
		// Four accessories worn from the menu: the fourth takes the third's place; taken off again.
		MenuScript("menuwear", {{{MenuNext}, 12}, {{MenuConfirm}, 60}, {{MenuRight}, 12}, {{MenuConfirm}, 60},
			{{MenuRight}, 12}, {{MenuConfirm}, 60}, {{MenuRight}, 12}, {{MenuConfirm}, 80}, {{MenuConfirm}, 60},
			{{MenuCancel}, 50}}, "bfa5b5efe48b9b7e", MenuWear),
		// The equipment screen: two accessories tried on and worn, one let go of; two places changed over; one worn in
		// another place chosen, which changes over; one taken off; a change let go of.
		MenuScript("menuequip", {{{MenuNext}, 12}, {{MenuEquip}, 40}, {{MenuConfirm}, 8}, {{MenuDown}, 8},
			{{MenuConfirm}, 8}, {{MenuDown}, 8}, {{MenuConfirm}, 8}, {{MenuDown}, 8}, {{MenuConfirm}, 8},
			{{MenuOther}, 8}, {{MenuUp}, 8}, {{MenuOther}, 8}, {{MenuConfirm}, 8}, {{MenuUp}, 8}, {{MenuConfirm}, 8},
			{{MenuDown}, 8}, {{MenuConfirm}, 8}, {{MenuUp}, 8}, {{MenuCancel}, 8}, {{MenuSquare}, 8}, {{MenuUp}, 8},
			{{MenuOther}, 8}, {{MenuUp}, 8}, {{MenuCancel}, 8}, {{MenuCancel}, 60}, {{MenuCancel}, 60}}, "a9d0ca568ac1a07c", MenuWear),
		// Her whole bag shown in the ring's stead, its cursor taken round, back to the ring.
		MenuScript("menubag", {{{MenuView}, 40}, {{MenuRight}, 6}, {{MenuDown}, 6}, {{MenuDown}, 6}, {{MenuDown}, 6},
			{{MenuDown}, 6}, {{MenuDown}, 6}, {{MenuUp}, 6}, {{MenuLeft}, 6}, {{MenuLeft}, 6}, {{MenuSquare}, 70},
			{{MenuView}, 40}, {{MenuCancel}, 60}}, "f9110d9f4ec26597", MenuMixed),
		// A potion mixed into the material, after others laid and taken back.
		MenuScript("menumix", {{{MenuNext}, 12}, {{MenuNext}, 12}, {{MenuConfirm}, 100}, {{MenuNext}, 12},
			{{MenuNext}, 12}, {{MenuNext}, 12}, {{MenuSquare}, 34}, {{MenuRight}, 12}, {{MenuRight}, 12},
			{{MenuSquare}, 34}, {{MenuSquare}, 34}, {{MenuCancel}, 34}, {{MenuConfirm}, 420}, {{MenuCancel}, 60}}, "6d120edf7aefb775",
			MenuMixed),
		// Five mandragoras mixed into a potion, which rises a grade.
		MenuScript("menuraise", {{{MenuNext}, 12}, {{MenuSquare}, 100}, {{MenuSquare}, 34}, {{MenuRight}, 12},
			{{MenuSquare}, 34}, {{MenuSquare}, 34}, {{MenuSquare}, 34}, {{MenuSquare}, 34}, {{MenuConfirm}, 460},
			{{MenuCancel}, 60}}, "d527b00976ced6fc", MenuRaised),
		// The same from the whole bag's view: the material mixed into, two mandragoras from their row.
		MenuScript("menubagmix", {{{MenuView}, 40}, {{MenuRight}, 6}, {{MenuRight}, 6}, {{MenuRight}, 6},
			{{MenuConfirm}, 120}, {{MenuUp}, 8}, {{MenuLeft}, 8}, {{MenuSquare}, 34}, {{MenuLeft}, 8}, {{MenuLeft}, 8},
			{{MenuSquare}, 34}, {{MenuConfirm}, 400}, {{MenuCancel}, 60}}, "336f3008ba6422f2", MenuMixed),
		// The recipes: one she has not found, then the heal's: its second refused for what she lacks, its first mixed.
		[]
		{
			FScript Script = MenuScript("menurecipe", {{{MenuNext}, 12}, {{MenuNext}, 12}, {{MenuConfirm}, 30},
				{{MenuTriangle}, 14}, {{MenuRight}, 8}, {{MenuConfirm}, 120}, {{MenuLeft}, 8}, {{MenuConfirm}, 14},
				{{MenuDown}, 8}, {{MenuRight}, 8}, {{MenuRight}, 8}, {{MenuConfirm}, 60}, {{MenuConfirm}, 24},
				{{MenuUp}, 8}, {{MenuConfirm}, 50}, {{MenuUp}, 30}, {{MenuConfirm}, 330}, {{MenuCancel}, 60}}, "f1af062c35918d18",
				MenuMixed);
			Script.Recipes = {0};
			return Script;
		}(),
		// Nothing to mix refused by a message, which a button closes; let go of with the cancel.
		MenuScript("menurefuse", {{{MenuNext}, 12}, {{MenuNext}, 12}, {{MenuConfirm}, 30}, {{MenuConfirm}, 24},
			{{MenuConfirm}, 40}, {{MenuCancel}, 40}, {{MenuCancel}, 60}}, "f84bb18d15eda527", {{0xF4, 0}, {375, 0}, {8, 0}}),
		// Shrunk, triangle asks whether to grow back, the stage all standing meanwhile (a knight walking up to her): let
		// go of the first time, yes the second.
		[]
		{
			FScript Script = MenuScript("menushrunk", {{{MenuCancel}, 60}, {{Triangle}, 50}, {{MenuDown}, 10},
				{{MenuUp}, 10}, {{MenuConfirm}, 160}}, "a39387d4647d0d8a", RingBag, {{Knight, 0, 400.0f}});
			Script.Effects = {{EffectKind::Small, 900, {}}};
			return Script;
		}(),
		// A door that asks for its key: a chest's, taken first, does not fit; its own is held up, and the door told.
		DoorScript("doorkey", {{Ask, 70}, {{MenuConfirm, Talk}, 90}, {{Interact}, 30}, {Ask, 70}, {{MenuRight}, 24},
			{{MenuConfirm, Talk}, 200}}, "2bb1f437336c02da"),
		// A door that asks for two of a key: one is too few; of three, two are taken.
		DoorScript("doorfew", {{Ask, 70}, {{MenuConfirm, Talk}, 90}, {{Interact}, 60}}, "dede74783ad42652",
			{{7, -60.0f, 0.0f, DoorKey, 2}}, {{DoorKey, 0}}),
		DoorScript("doortwo", {{Ask, 70}, {{MenuConfirm, Talk}, 220}}, "ec96036dd96ecfd2", {{7, -60.0f, 0.0f, DoorKey, 2}},
			{{DoorKey, 0}, {DoorKey, 0}, {DoorKey, 0}}),
		// No key at all: she is told, and the window goes.
		DoorScript("doornone", {{Ask, 90}, {{Interact}, 60}}, "595661afefc76a9c", {{7, 60.0f, 0.0f, DoorKey, 0}},
			{{8, 0}, {1, 0}}),
		// The keys' window let go of: the view's button does nothing, nor the cancel beside it, then the cancel alone; the
		// item menu opens after as ever. A door or a switch too far away answers nothing.
		DoorScript("doorcancel", {{Ask, 70}, {{MenuView}, 20}, {{MenuView, MenuCancel}, 20}, {{MenuCancel}, 60},
			{{Triangle}, 60}, {{MenuCancel}, 60}}, "a3944ef2d0b6a861"),
		DoorScript("doorfar", {{Ask, 40}, {{Interact}, 20}}, "96b71d807fdda914", {{7, 151.0f, 0.0f, DoorKey, 0},
			{8, 0.0f, 101.0f, 0, 0}}),
		// The locked chest: a door's key does not fit it; its own opens it, and goes as it gives what it holds.
		[]
		{
			FScript Script = DoorScript("chestkey", {{Ask, 70}, {{MenuRight}, 24}, {{MenuConfirm, Talk}, 90}, {{Interact}, 60},
				{Ask, 70}, {{MenuConfirm, Talk}, 260}}, "593fe20bcc3ebf57", {{8, 5000.0f, 0.0f, 0, 0}});
			FArrangedItem Chest;
			Chest.Type = 7;
			Chest.Variant = 3;
			Chest.At = std::array<float, 2>{80.0f, 0.0f};
			Chest.Table = 0;
			Script.Arranged = {Chest};
			return Script;
		}(),
		// A switch: pressed with the jump's button held from before, which jumps only once let go; up alone does nothing.
		DoorScript("switchpress", {{{Up}, 20}, {{Up, Interact, Jump, Cross}, 0}, {{Jump, Cross}, 4}, {{Jump, Cross}, 80},
			{Ask, 40}}, "fd4f2a695ca4f7f8", {{8, -20.0f, 0.0f, 0, 0}}),
		// Mercedes as a frog: the tongue, the lift (hers ends at once otherwise), the dash through her own gate, no flight
		// with jump held, the plain evade. Velvet as a frog: the plain evade, with down held too (no trap), and the leap
		// by the frog's charge times.
		CursedScript("cursedmercedes", {{Knight, 0, -200.0f}}, {{88, {}}, {4, {Left}}, {4, {}}, {2, Attack}, {1, {Tap}},
			{20, {}}, {3, {Up}}, {2, {Square, Guard, Up}}, {1, {Tap, Up}}, {2, {Up}}, {40, {}}, {14, {Square, Guard, Left}},
			{1, {Tap}}, {40, {}}, {6, {Cross, Jump}}, {8, {}}, {30, {Cross, Jump}}, {30, {}}, {2, R1Held}, {1, {DashTap}},
			{30, {}}, {40, {}}}, "c84744f2ba189728", PlayerCharacter::Mercedes),
		CursedScript("cursedvelvet", {}, {{88, {}}, {2, R1Held}, {1, {DashTap}}, {30, {}}, {2, {Dash, Absorb, Down, DownOnly}},
			{1, {DashTap, Down, DownOnly}}, {30, {}}, {6, CrouchHeld}, {19, {Square, Guard, DownSquare, Down, DownOnly}},
			{41, {Square, Guard, Charge, DownSquare, Down, DownOnly}}, {3, CrouchHeld}, {60, {}}}, "34d9ca4e7627fb37",
			PlayerCharacter::Velvet),
		// A seed planted ahead of her, hopping on to the wall.
		ItemScript("itemseed", {}, 200, "6885a539719ce5db", {229, 0, 100.0f}, -1),
		// The combo's kill with her experience well past her first level: seven levels at once. At her tenth level, a
		// knight of the twelfth left 30 hit points: its plain score; its class's once the battle has started (her next
		// level); that raised by her experience blessing and her ability for it.
		GrowthScript("levelup", {Knight, 0, 70.0f}, "dac12502ccb7083e", 0, 1000),
		GrowthScript("levelscore", {Knight, 0, 70.0f, 12, 30}, "734a0b65c37eb9ce", 10, 2505),
		GrowthScript("levelbattle", {Knight, 0, 70.0f, 12, 30}, "261c570b4baa5293", 10, 2505, true),
		[]
		{
			FScript Script = GrowthScript("levelblessed", {Knight, 0, 70.0f, 12, 30}, "ccbb579b913c7aa4", 10, 2505, true);
			Script.Skills = {0x7B};
			Script.Effects = {{EffectKind::Experience, 600, {50.0f, 10.0f, 0.0f}}};
			return Script;
		}(),
		// The knight's slash fells her at one hit point; her accessory's rise lifts her, used up.
		DressedScript("revive", {{Knight, 0, 130.0f}}, {{4, {}}, {1, {Up}}, {115, {}}}, "6c92be6adad9da88", {348}, {}, {}, 1),
		{"squad", {{Knight, 0, 200.0f}, {Knight, 0, 340.0f}, {Knight, 0, -260.0f}}, {{240, {}}}, "626c2562f8dff04a"},
		{"hunter", {{Hunter, 0, 400.0f}}, {{360, {}}}, "ebc482d4898e5d5e"},
		// Her guard held against them with her ability learned: an arrow guarded is turned back.
		DressedScript("arrowguard", {{Hunter, 0, 400.0f}}, {{4, {}}, {19, Attack}, {337, {Square, Guard, Charge}}}, "32ea54428cd30f8d",
			{}, {}, {0x76}),
		DressedScript("boltguard", {{Caster, 0, 400.0f}}, {{4, {}}, {19, Attack}, {377, {Square, Guard, Charge}}}, "a690e5d39d274bbe",
			{}, {}, {0x76}),
		{"hunterpower", {{Hunter, 0, 600.0f}}, {{480, {}}}, "d6f6b53aec666d16", ~std::size_t{0}, 5},
		{"hunterclose", {{Hunter, 0, 160.0f}}, {{480, {}}}, "60c5c6d279dc4283", ~std::size_t{0}, 5},
		// Held until she is thrown up into the floating hunter, whose push the port does not yet follow.
		{"huntersomersault", {{Hunter, 0, 100.0f}}, {{340, {}}}, "aeab2b91042274fc", ~std::size_t{0}, 5},
		{"hunterwalk", {{Hunter, 0, 650.0f}}, {{900, {}}}, "f86254566c15c773", ~std::size_t{0}, 5},
		{"caster", {{Caster, 0, 400.0f}}, {{400, {}}}, "ee2a48b0e1210f60", ~std::size_t{0}, 0},
		{"casterice", {{Caster, 0, 400.0f}}, {{600, {}}}, "bd909b1679ad46e0", ~std::size_t{0}, 5},
		{"casterheal", {{Caster, 1, 400.0f}, {Knight, 0, 650.0f}}, {{600, {}}}, "5edf8febe68183e7", ~std::size_t{0}, 0},
		{"casterspark", {{Caster, 0, 450.0f}}, {{1000, {}}}, "f625bac4d00cb2f0", ~std::size_t{0}, 4},
		{"casterwhirl", {{Caster, 2, 450.0f}, {Knight, 0, 650.0f}}, {{700, {}}}, "f66e8aaab7d7ea45", ~std::size_t{0}, 0},
		{"goblin", {{Goblin, 0, 450.0f}}, {{360, {}}}, "bf14298daa15f59e"},
		{"goblinclose", {{Goblin, 0, 150.0f}}, {{360, {}}}, "6ace0b4e1e005b0d"},
		{"goblinfar", {{Goblin, 0, 900.0f}}, {{420, {}}}, "28bb8013097eb2d8"},
		[]
		{
			// Her combo into a goblin close by, which fells it.
			std::vector<FHold> Holds = Combo();
			Holds.push_back({120, {}});
			return FScript{"goblincombo", {{Goblin, 0, 70.0f}}, Holds, "2dbd898fe5a9c670"};
		}(),
		[]
		{
			// A sturdier goblin, which her combo knocks down: it drops its dagger.
			std::vector<FHold> Holds = Combo();
			Holds.push_back({160, {}});
			return FScript{"goblindown", {{Goblin, 0, 70.0f, 10}}, Holds, "ff8d335fad09de29"};
		}(),
		// On a stage of the third level, past its first part: its leap with daggers.
		{"goblinleap", {{Goblin, 0, 450.0f}}, {{600, {}}}, "7e88295e380361be", ~std::size_t{0}, 3},
		// The red goblin on a stage with a character lane: at the middle of its ranges, close, far and behind her; a
		// sturdier one struck by her combos.
		LaneScript("redgoblin", {{Goblin, 1, 450.0f}}, {{1500, {}}}, "6e016312b3238543"),
		LaneScript("redgoblinclose", {{Goblin, 1, 150.0f}}, {{1500, {}}}, "3fa76cdaadb6a83e"),
		LaneScript("redgoblinfar", {{Goblin, 1, 900.0f}}, {{1500, {}}}, "b0069ee082a30e53"),
		LaneScript("redgoblinbehind", {{Goblin, 1, -250.0f}}, {{1500, {}}}, "f96b8cbccfbaed90"),
		[]
		{
			// Long enough for its item's wait to run out: it takes up a potion and throws it.
			FScript Script = LaneScript("redgoblinitem", {{Goblin, 1, 600.0f}}, {{2800, {}}}, "3c2b33247d4084d6");
			Script.StartLevel = 20;
			return Script;
		}(),
		[]
		{
			FScript Script = LaneScript("redgoblinstruck", {{Goblin, 1, 150.0f, 20}},
				Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}},
					Holds{{600, {}}}}),
				"b5564bae6678e3c6");
			Script.StartLevel = 20;
			return Script;
		}(),
		// The gyro dwarf at a distance, close, far and behind her; a sturdier one struck by her combos; one her first
		// strike fells, its pilot thrown out of it.
		LaneScript("gyrodwarf", {{GyroDwarf, 0, 450.0f}}, {{1500, {}}}, "f05d9003d2a25cb3"),
		LaneScript("gyrodwarfclose", {{GyroDwarf, 0, 150.0f}}, {{1500, {}}}, "349d24e88d0d3cb3"),
		LaneScript("gyrodwarffar", {{GyroDwarf, 0, 900.0f}}, {{1500, {}}}, "08be7e11b29525f7"),
		LaneScript("gyrodwarfbehind", {{GyroDwarf, 0, -250.0f}}, {{1500, {}}}, "806bf0f0e9dc9297"),
		LaneScript("gyrodwarfstruck", {{GyroDwarf, 0, 70.0f, 10}},
			Joined({Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Holds{{500, {}}}}),
			"d1ac47f861309937"),
		LaneScript("gyrodwarffelled", {{GyroDwarf, 0, 70.0f, 0, 5}}, Joined({Combo(), Holds{{400, {}}}}),
			"0d43820f0766a89f"),
		// The battleship, a middle boss: at a distance, close, far and behind her, she at a high level to stand its fire.
		AtLevel(50, MiddleBossScript("battleship", {{Battleship, 0, 450.0f}}, {{1500, {}}}, "6d91f01c354d2998")),
		AtLevel(50, MiddleBossScript("battleshipclose", {{Battleship, 0, 150.0f}}, {{1500, {}}}, "c52a8008616c817b")),
		AtLevel(50, MiddleBossScript("battleshipfar", {{Battleship, 0, 1000.0f}}, {{1500, {}}}, "f007bb2730bad2fd")),
		AtLevel(50, MiddleBossScript("battleshipbehind", {{Battleship, 0, -250.0f}}, {{1500, {}}}, "5e1f77ce4be27dab")),
		[]
		{
			// Mercedes's homing bolts break its gauge, bar after bar: its berserker and its shield; its crew; its fall.
			FScript Script = AtLevel(40, MiddleBossScript("battleshipstruck", {{Battleship, 0, 450.0f}},
				HomingVolleys(8), "50684d2116d35dcb"));
			Script.Character = PlayerCharacter::Mercedes;
			return Script;
		}(),
		// The King Ooze, a middle boss: at a distance, close, far and behind her, she at a high level to stand it; its two
		// smaller sizes.
		AtLevel(50, MiddleBossScript("kingooze", {{KingOoze, 0, 450.0f}}, {{1500, {}}}, "16d4d0c6b85868c1")),
		AtLevel(50, MiddleBossScript("kingoozeclose", {{KingOoze, 0, 120.0f}}, {{1500, {}}}, "4b646ef98a387e91")),
		AtLevel(50, MiddleBossScript("kingoozefar", {{KingOoze, 0, 1000.0f}}, {{1500, {}}}, "9331bb4a6194e2b7")),
		AtLevel(50, MiddleBossScript("kingoozebehind", {{KingOoze, 0, -250.0f}}, {{1500, {}}}, "621fbe435a274b5d")),
		AtLevel(50, MiddleBossScript("kingoozesecond", {{KingOoze, 1, 350.0f}}, {{1500, {}}}, "5fa8d5e5415f10e4")),
		AtLevel(50, MiddleBossScript("kingoozethird", {{KingOoze, 2, 350.0f}}, {{1500, {}}}, "d1c1eb855d2ab4d6")),
		// Her combos break its gauge, bar after bar: it splashes oozes out, divides, draws them back into itself and sends
		// them rushing; its second size divides into its third, which struck as it leaps bounces about the view.
		AtLevel(50, MiddleBossScript("kingoozestruck", {{KingOoze, 0, 150.0f}},
			Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(),
				Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Holds{{500, {}}}}),
			"7a0abfef72abad0d")),
		AtLevel(98, MiddleBossScript("kingoozedivide", {{KingOoze, 1, 70.0f}},
			Joined({Holds{{20, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(),
				Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(),
				Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Holds{{500, {}}}}),
			"9f0e877cc89dff26")),
		AtLevel(50, MiddleBossScript("kingoozerebound", {{KingOoze, 2, 100.0f}},
			Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(),
				Holds{{40, {}}}, Combo(), Holds{{500, {}}}}),
			"e27bd2b419735d4b")),
		// The boltergeist, a middle boss: at a distance, close, far and behind her; struck by her combos.
		AtLevel(50, MiddleBossScript("boltergeist", {{Boltergeist, 0, 450.0f}}, {{1500, {}}}, "5200de0e5237dad4")),
		AtLevel(50, MiddleBossScript("boltergeistclose", {{Boltergeist, 0, 150.0f}}, {{1500, {}}}, "165d26c4961b6ab3")),
		AtLevel(50, MiddleBossScript("boltergeistfar", {{Boltergeist, 0, 1000.0f}}, {{1500, {}}}, "3060affc37b05b0e")),
		AtLevel(50, MiddleBossScript("boltergeistbehind", {{Boltergeist, 0, -250.0f}}, {{1500, {}}}, "49a816c444d744a2")),
		AtLevel(50, MiddleBossScript("boltergeiststruck", {{Boltergeist, 0, 150.0f}},
			Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(),
				Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Holds{{500, {}}}}),
			"03679d7d8e56f5e4")),
		// The myconid, a middle boss, in its three forms (floating unless said): at a distance, close, far and behind
		// her; plain, at a distance and behind her (its leap); a giant, at a distance, behind her and beside her as
		// she jumps (its upper, stamps, roll and mushroom stamp); floating beside her as she jumps (its somersault);
		// struck by her combos; worn to its changes of form (not a middle boss: its share its own), from each form, to
		// a half and to three quarters of its hit points.
		AtLevel(50, MiddleBossScript("myconid", {{Myconid, 1, 450.0f}}, {{1500, {}}}, "5d0e009b60773ff5")),
		AtLevel(50, MiddleBossScript("myconidclose", {{Myconid, 1, 150.0f}}, {{1500, {}}}, "4ed1d80f94198156")),
		AtLevel(50, MiddleBossScript("myconidfar", {{Myconid, 1, 1000.0f}}, {{1500, {}}}, "0246a1a61f48d4b1")),
		AtLevel(50, MiddleBossScript("myconidbehind", {{Myconid, 1, -250.0f}}, {{1500, {}}}, "75dc35daf1dd4b4f")),
		AtLevel(50, MiddleBossScript("myconidfirst", {{Myconid, 0, 450.0f}}, {{1500, {}}}, "5ee367f148129092")),
		AtLevel(50, MiddleBossScript("myconidfirstbehind", {{Myconid, 0, -150.0f}}, {{2000, {}}}, "345724ffaeb96790")),
		AtLevel(50, MiddleBossScript("myconidthird", {{Myconid, 2, 450.0f}}, {{1500, {}}}, "0c709b62e8c9cdec")),
		AtLevel(50, MiddleBossScript("myconidthirdbehind", {{Myconid, 2, -250.0f}}, {{1500, {}}}, "9c49237aa325c93c")),
		AtLevel(50, MiddleBossScript("myconidthirdjump", {{Myconid, 2, 300.0f}}, MyconidJumps(), "ed5a29cc1fe8f42d")),
		AtLevel(50, MiddleBossScript("myconidjumps", {{Myconid, 1, 150.0f}}, MyconidJumps(), "80b681cc6c497161")),
		AtLevel(50, MiddleBossScript("myconidstruck", {{Myconid, 1, 150.0f}},
			Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(),
				Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Holds{{500, {}}}}),
			"0d37a21417b3cb92")),
		AtLevel(50, LaneScript("myconidworn", {{Myconid, 0, 450.0f, 0, 200}}, {{2750, {}}}, "18df5d7e3c8b0c52")),
		AtLevel(50, LaneScript("myconidhalf", {{Myconid, 0, 450.0f, 0, 300}}, {{3000, {}}}, "b92e32dbd56b5b6a")),
		AtLevel(50, LaneScript("myconidwornfloat", {{Myconid, 1, 450.0f, 0, 200}}, {{3000, {}}}, "8f25e94dd581de6e")),
		AtLevel(50, LaneScript("myconidhalffloat", {{Myconid, 1, 450.0f, 0, 300}}, {{3000, {}}}, "e335c1b10d8745bb")),
		AtLevel(50, LaneScript("myconidthirdworn", {{Myconid, 2, 450.0f, 0, 200}}, {{3000, {}}}, "6060db8724dbe246")),
		AtLevel(50, LaneScript("myconidthirdhalf", {{Myconid, 2, 450.0f, 0, 300}}, {{3000, {}}}, "4f67e07939234484")),
		// Mercedes fought as an enemy, a middle boss: at a distance, close, far and behind her; struck by her combos.
		AtLevel(50, MiddleBossScript("mercedesenemy", {{MercedesEnemy, 0, 450.0f}}, {{1500, {}}}, "408753a52b9a77fb")),
		AtLevel(50, MiddleBossScript("mercedesenemyclose", {{MercedesEnemy, 0, 150.0f}}, {{1500, {}}},
			"41a96f0e76496b38")),
		AtLevel(50, MiddleBossScript("mercedesenemyfar", {{MercedesEnemy, 0, 1000.0f}}, {{1500, {}}},
			"d4abbdbe00d45ed7")),
		AtLevel(50, MiddleBossScript("mercedesenemybehind", {{MercedesEnemy, 0, -250.0f}}, {{1500, {}}},
			"3b97096169bdd959")),
		AtLevel(50, MiddleBossScript("mercedesenemystruck", {{MercedesEnemy, 0, 150.0f}},
			Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(),
				Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Holds{{500, {}}}}),
			"5058f82cc5d3fd6f")),
		// Her own hit points low under a full boss gauge (whose share her choice reads), long enough for her item's wait
		// to run out: an item thrown.
		AtLevel(50, MiddleBossScript("mercedesenemyhurt", {{MercedesEnemy, 0, 450.0f, 0, 40}}, {{2400, {}}},
			"2a140f3ff361e6d1")),
		// A plain enemy (no boss gauge: her own hit points count), hurt: a heal eaten bite by bite.
		AtLevel(50, LaneScript("mercedesenemyeat", {{MercedesEnemy, 0, 150.0f, 0, 20}}, {{2400, {}}},
			"2af0a594deadea57")),
		// Belial, a middle boss in Valentine's round: at a distance, close, far, behind it (the player carried past the
		// grid's edge) and struck by her combos; a plain enemy at a third of its hit points, for its vacuum (its dust drawn
		// off the ground) and bites; the same nearer in Elrit's round, diving with its other poses (the player turning now
		// and then, short of her long idle); and a middle boss in
		// Titania's round, smashing with the falling blocks.
		InRound(1, AtLevel(50, MiddleBossScript("belial", {{Belial, 0, 450.0f}}, {{1500, {}}}, "3f8a37bb8cfcdfc3"))),
		InRound(1, AtLevel(50, MiddleBossScript("belialclose", {{Belial, 0, 150.0f}}, {{1500, {}}}, "4e67b61c87b969d9"))),
		InRound(1, AtLevel(50, MiddleBossScript("belialfar", {{Belial, 0, 1000.0f}}, {{1500, {}}}, "cc5e23fdaa06c908"))),
		InRound(1, AtLevel(50, MiddleBossScript("belialbehind", {{Belial, 0, -250.0f}}, {{1500, {}}}, "1ab1be8932196b1e"))),
		InRound(1, AtLevel(50, MiddleBossScript("belialstruck", {{Belial, 0, 150.0f}},
			Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(),
				Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Holds{{500, {}}}}),
			"53598fd2c43f6f0c"))),
		// Its dust thrown about the stage, struck by her combos before it and farther off: grains loosed back as struck ones.
		InRound(1, AtLevel(50, MiddleBossScript("belialdust", {{Belial, 0, 450.0f}},
			Joined({Holds{{100, {}}}, Combos(16, 10), Holds{{100, {}}}}), "0314e2a4c60f6b2b"))),
		InRound(1, AtLevel(50, MiddleBossScript("belialdustfar", {{Belial, 0, 700.0f}},
			Joined({Holds{{100, {}}}, Combos(16, 10), Holds{{100, {}}}}), "a4d86a9022904f8c"))),
		InRound(1, AtLevel(50, LaneScript("belialhurt", {{Belial, 0, 450.0f, 0, 130}}, {{2000, {}}}, "8687b4b2b1aa79f0"))),
		InRound(2, AtLevel(50, LaneScript("belialelrit", {{Belial, 0, 250.0f, 0, 130}},
			{{1500, {}}, {2, {Left}}, {548, {}}, {2, {Left}}, {348, {}}}, "6c09cac2ca3f7113"))),
		InRound(8, AtLevel(50, MiddleBossScript("belialtitania", {{Belial, 0, 320.0f}}, {{2000, {}}}, "2bf4c591065d70a9"))),
		// Wagner, a middle boss: at a distance, close, far (cut short of the player's long idle), behind it and struck
		// by her combos; farther, for its tornadoes and the elementals they send out; in the boss rush, for its row.
		AtLevel(50, MiddleBossScript("wagner", {{Wagner, 0, 450.0f}}, {{1500, {}}}, "701b52bae5f2b177")),
		AtLevel(50, MiddleBossScript("wagnerclose", {{Wagner, 0, 150.0f}}, {{1500, {}}}, "750f970798b07038")),
		AtLevel(50, MiddleBossScript("wagnerfar", {{Wagner, 0, 1000.0f}}, {{1480, {}}}, "bc25a97a5b493816")),
		AtLevel(50, MiddleBossScript("wagnerbehind", {{Wagner, 0, -250.0f}}, {{1500, {}}}, "beae85d25edf8a9b")),
		AtLevel(50, MiddleBossScript("wagnerstruck", {{Wagner, 0, 150.0f}},
			Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(),
				Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Holds{{500, {}}}}),
			"93353864a1e669b4")),
		// Wagner, the round's boss in Oswald's story at its fifth level, struck by her combos: its gauge's entry by the
		// story and the level; and in Mercedes's at its second, the one entry that story keeps apart.
		[]
		{
			FScript Script = AtLevel(50, LaneScript("wagnerround", {{Wagner, 0, 150.0f}},
				Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}},
					Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Holds{{500, {}}}}),
				"605b4c6dee240ca0"));
			Script.RoundBosses = {0};
			Script.StageMode = 3;
			Script.StageLevel = 4;
			return Script;
		}(),
		[]
		{
			FScript Script = AtLevel(50, LaneScript("wagnerroundmercedes", {{Wagner, 0, 450.0f}}, {{900, {}}},
				"a29e6ca29e7232f0"));
			Script.RoundBosses = {0};
			Script.StageMode = 2;
			Script.StageLevel = 1;
			return Script;
		}(),
		AtLevel(50, MiddleBossScript("wagnertornado", {{Wagner, 0, 900.0f}}, {{1500, {}}}, "d1e6a0803e85601b")),
		InRound(10, AtLevel(50, MiddleBossScript("wagnerrush", {{Wagner, 0, 900.0f}}, {{3400, {}}}, "fbb3fd48e2d18890"))),
		// The brigand, a middle boss: at a distance, close, far, behind it and struck by her combos (its shields'
		// damage); and long enough at a distance for its pot and shields to be called and brought, and for it to drink;
		// and longer, for it to drink again, be drunk and dash off.
		AtLevel(50, MiddleBossScript("brigand", {{Brigand, 0, 450.0f}}, {{1500, {}}}, "151a3c980e433ae4")),
		AtLevel(50, MiddleBossScript("brigandclose", {{Brigand, 0, 150.0f}}, {{1500, {}}}, "ddd555ce4f1f26b5")),
		AtLevel(50, MiddleBossScript("brigandfar", {{Brigand, 0, 1000.0f}}, {{1500, {}}}, "4e41dd978481a4a1")),
		AtLevel(50, MiddleBossScript("brigandbehind", {{Brigand, 0, -250.0f}}, {{1500, {}}}, "8076a8057d1fc598")),
		AtLevel(50, MiddleBossScript("brigandstruck", {{Brigand, 0, 150.0f}},
			Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(),
				Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Holds{{500, {}}}}),
			"7c7892cdfa5d65ef")),
		AtLevel(50, MiddleBossScript("brigandlong", {{Brigand, 0, 600.0f}}, {{3000, {}}}, "9740ec6746940cd6")),
		AtLevel(50, MiddleBossScript("briganddrunk", {{Brigand, 0, 600.0f}}, {{4700, {}}}, "7e6375c654675209")),
		// Odette, a middle boss on a stage of level 5 (her whole part): at a distance, close, far, behind her and struck
		// by her combos; on a stage of level 0 (her lesser part); and the round's boss of Cornelius's story there.
		OnStageLevel(5, AtLevel(50, MiddleBossScript("odette", {{Odette, 0, 450.0f}}, {{1500, {}}}, "8147b86ea9154d1c"))),
		OnStageLevel(5,
			AtLevel(50, MiddleBossScript("odetteclose", {{Odette, 0, 150.0f}}, {{1500, {}}}, "0be7601640dc8566"))),
		OnStageLevel(5,
			AtLevel(50, MiddleBossScript("odettefar", {{Odette, 0, 1000.0f}}, {{1500, {}}}, "a27902df59fe191f"))),
		OnStageLevel(5,
			AtLevel(50, MiddleBossScript("odettebehind", {{Odette, 0, -250.0f}}, {{1500, {}}}, "eb04935067def814"))),
		OnStageLevel(5, AtLevel(50, MiddleBossScript("odettestruck", {{Odette, 0, 150.0f}},
			Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(),
				Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Holds{{500, {}}}}),
			"5a938ac2be9ce75d"))),
		AtLevel(50, MiddleBossScript("odetteeasy", {{Odette, 0, 450.0f}}, {{1500, {}}}, "31ad79a14c8268cc")),
		[]
		{
			FScript Script = AtLevel(50, LaneScript("odetteround", {{Odette, 0, 450.0f}}, {{1500, {}}},
				"f61b4142d64ab772"));
			Script.RoundBosses = {0};
			Script.StageMode = 1;
			return Script;
		}(),
		// Odette weakened, a plain enemy of level 0: at 200 hit points her shadow moon, somersault, mist and spider moves
		// and her phozons drawn in; at 120 her bone hands and geist ladies besides; and long in her spider's form.
		OnStageLevel(5,
			AtLevel(50, LaneScript("odettehurt", {{Odette, 0, 450.0f, 0, 200}}, {{2000, {}}}, "05a551e0cdd841cf"))),
		OnStageLevel(5,
			AtLevel(50, LaneScript("odettelow", {{Odette, 0, 450.0f, 0, 120}}, {{2000, {}}}, "299bd053373e8f60"))),
		OnStageLevel(5,
			AtLevel(50, LaneScript("odettespider", {{Odette, 0, 300.0f, 0, 200}}, {{3000, {}}}, "f29b3b0c0a6cf8ee"))),
		// Odin, a middle boss on a stage of level 5 (his first part): at a distance, close, far, behind him and struck by
		// her combos; his third part (variant 1); against Oswald (his ghouls, and Oswald's own knock-down) and Velvet (his
		// frogs); and the round's boss of Oswald's story.
		OnStageLevel(5, AtLevel(50, MiddleBossScript("odin", {{Odin, 0, 450.0f}}, {{1500, {}}}, "22a8378a6e144ff8"))),
		OnStageLevel(5, AtLevel(50, MiddleBossScript("odinclose", {{Odin, 0, 150.0f}}, {{1500, {}}}, "9f99842cdca70b9a"))),
		OnStageLevel(5, AtLevel(50, MiddleBossScript("odinfar", {{Odin, 0, 1000.0f}}, {{1500, {}}}, "d856c3187600e37e"))),
		OnStageLevel(5, AtLevel(50, MiddleBossScript("odinbehind", {{Odin, 0, -250.0f}}, {{1500, {}}}, "9f5c4a79115d7c9b"))),
		OnStageLevel(5, AtLevel(50, MiddleBossScript("odinstruck", {{Odin, 0, 150.0f}},
			Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(),
				Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Holds{{500, {}}}}),
			"5df1522ccd6dfe4c"))),
		OnStageLevel(5, AtLevel(50, MiddleBossScript("odinthird", {{Odin, 1, 450.0f}}, {{1500, {}}}, "f0dce1ece155d4b7"))),
		[]
		{
			FScript Script = OnStageLevel(5,
				AtLevel(50, MiddleBossScript("odinoswald", {{Odin, 0, 450.0f}}, {{1500, {}}}, "ae671b2e98f71c5c")));
			Script.Character = PlayerCharacter::Oswald;
			return Script;
		}(),
		[]
		{
			FScript Script = OnStageLevel(5,
				AtLevel(50, MiddleBossScript("odinvelvet", {{Odin, 0, 450.0f}}, {{1500, {}}}, "4cd219897cc34296")));
			Script.Character = PlayerCharacter::Velvet;
			return Script;
		}(),
		[]
		{
			FScript Script = OnStageLevel(5, AtLevel(50, LaneScript("odinround", {{Odin, 0, 450.0f}}, {{1500, {}}},
				"65fc6dc47294f364")));
			Script.Character = PlayerCharacter::Oswald;
			Script.RoundBosses = {0};
			Script.StageMode = 3;
			return Script;
		}(),
		// Odin weakened, a plain enemy of level 0 (447 hit points; 426 in his third part): at 330 his jump punch and
		// beams; at 200 the Balor taken up, far (its swing, throw, keep and ball) and close (its smash, and his item); at
		// 120 his double smashes; his third part at 150 (his soul bullets and summons); his second part (a stage of level
		// 7) at 330, with his warriors.
		OnStageLevel(5, AtLevel(50, LaneScript("odinhurt", {{Odin, 0, 450.0f, 0, 330}}, {{2000, {}}}, "d01907dfc56aadbb"))),
		OnStageLevel(5, AtLevel(50, LaneScript("odinbalor", {{Odin, 0, 600.0f, 0, 200}}, {{3000, {}}}, "6d2f1a9d7e4f39f6"))),
		OnStageLevel(5,
			AtLevel(50, LaneScript("odinbalorclose", {{Odin, 0, 150.0f, 0, 200}}, {{3000, {}}}, "e8a3dbf08409db45"))),
		OnStageLevel(5, AtLevel(50, LaneScript("odinlow", {{Odin, 0, 450.0f, 0, 120}}, {{2000, {}}}, "3e5d3b192664861c"))),
		OnStageLevel(5,
			AtLevel(50, LaneScript("odinthirdlow", {{Odin, 1, 300.0f, 0, 150}}, {{2000, {}}}, "789f0086e0cd942d"))),
		OnStageLevel(7,
			AtLevel(50, LaneScript("odinwarriors", {{Odin, 0, 450.0f, 0, 330}}, {{2000, {}}}, "c5589dbe73a0b76a"))),
		// Leventhan, a round's boss (447 hit points at level 0): at a distance, close, far, behind it and struck by her
		// combos; and as the round's boss in her story, its first combo knocking it down to drop its egg.
		AtLevel(50, LaneScript("leventhan", {{Leventhan, 0, 450.0f}}, {{3000, {}}}, "2fbd31c01a2728df")),
		AtLevel(50, LaneScript("leventhanclose", {{Leventhan, 0, 150.0f}}, {{3000, {}}}, "ca19f3718c89f296")),
		AtLevel(50, LaneScript("leventhanfar", {{Leventhan, 0, 1000.0f}}, {{3000, {}}}, "02992138ed5774aa")),
		AtLevel(50, LaneScript("leventhanbehind", {{Leventhan, 0, -250.0f}}, {{3000, {}}}, "e022d273e9f473fe")),
		AtLevel(50, LaneScript("leventhanstruck", {{Leventhan, 0, 150.0f}},
			Joined({Holds{{100, {}}}, Combos(12), Holds{{1500, {}}}}), "611caa765d41ce1a")),
		[]
		{
			// Held until just before its berserk lasers fell her (frame 4508): her death asks for the round's map, which
			// the original's test stage lacks.
			FScript Script = AtLevel(50, LaneScript("leventhanround", {{Leventhan, 0, 150.0f}},
				Joined({Holds{{100, {}}}, Combos(20)}), "e198404f52ee3460", 4500));
			Script.RoundBosses = {0};
			Script.StageMode = 0;
			return Script;
		}(),
		// Galon left to itself: before her, far off, with her behind it; its heads struck by her combos until they are lost
		// and come back; and the round's boss, its gauge broken, its necks under the ground.
		AtLevel(50, LaneScript("galon", {{Galon, 0, 700.0f}}, {{3000, {}}}, "bcfbb3161461337a")),
		AtLevel(50, LaneScript("galonfar", {{Galon, 0, 1400.0f}}, {{3000, {}}}, "3818959135839737")),
		AtLevel(50, LaneScript("galonbehind", {{Galon, 0, -300.0f}}, {{2000, {}}}, "70a4e6437df72b8c")),
		AtLevel(50, LaneScript("galonstruck", {{Galon, 0, 350.0f}}, Joined({Holds{{100, {}}}, Combos(20)}), "a25dda69e86bd541")),
		[]
		{
			FScript Script = AtLevel(50, LaneScript("galonround", {{Galon, 0, 350.0f}},
				Joined({Holds{{100, {}}}, Combos(30)}), "8a47fbdbe441790e", 4500));
			Script.RoundBosses = {0};
			Script.StageMode = 0;
			return Script;
		}(),
		// Its gauge twice broken before she strikes: its necks under the ground, beside her and far from her; and its heads
		// at their weakest, all of them lost, its chest open between its walls, and it felled.
		GaugeBroken(2, AtLevel(50, LaneScript("galonnecks", {{Galon, 0, 900.0f}}, {{3000, {}}}, "56bca8d0fa1165fe"))),
		GaugeBroken(2, AtLevel(50, LaneScript("galonnecksfar", {{Galon, 0, 1300.0f}}, {{3000, {}}}, "3f9b7567414340e7"))),
		[]
		{
			FScript Script = GaugeBroken(2, AtLevel(50, LaneScript("galonheadless", {{Galon, 0, 500.0f}},
				Joined({Holds{{100, {}}}, Combos(20)}), "45dece1909e35af4")));
			Script.MadeHitPoints = {100, 1};
			return Script;
		}(),
		// The Cauldron sunk, sending its tentacles at her; its eye put out, so that it rises; broken down with its core
		// open until it closes it, its gauge often broken: all its parts about, and what it calls in; and its last stand,
		// until its eye falls.
		AtLevel(50, LaneScript("cauldron", {{Cauldron, 0, 700.0f}}, {{2000, {}}}, "0551826a242caab2")),
		AtMade(100, 0, AtLevel(50, LaneScript("cauldronrisen", {{Cauldron, 0, 900.0f}}, {{3000, {}}}, "ebd30a846f53cc15"))),
		Asking({{60, -1, CauldronAction::BreakDown}, {2300, 0, CauldronPartAction::GreatShot}},
			GaugeBroken(3, AtLevel(50, LaneScript("cauldronopened", {{Cauldron, 0, 900.0f}}, {{3700, {}}}, "f7863231fd8d1ca8")))),
		Asking({{60, -1, CauldronAction::Close}, {1300, 0, ObjectAction::Down}},
			AtLevel(50, LaneScript("cauldronlast", {{Cauldron, 0, 900.0f, 0, 1}}, {{2400, {}}}, "8eb008c338a0c051"))),
		// A drone of its own by itself: at a distance, close, and struck.
		AtLevel(50, LaneScript("cauldrondrone", {{CauldronDrone, 0, 450.0f}}, {{2000, {}}}, "60f1003bba59f00a")),
		AtLevel(50, LaneScript("cauldrondroneclose", {{CauldronDrone, 0, 150.0f}}, {{2000, {}}}, "8132fbefbabdc74f")),
		AtLevel(50, LaneScript("cauldrondronestruck", {{CauldronDrone, 0, 150.0f}},
			Joined({Holds{{60, {}}}, Combos(6)}), "af73baa301ed3f34")),
		// The Six-Eyed Beast of the last battles left to itself: before her, far off, with her behind it; its heads struck;
		// each of its own actions, its heads changing their necks; each of its heads'; a head lost, then another; and all.
		OfStageMode(0, AtLevel(50, LaneScript("beast", {{SixEyedBeast, 1, 700.0f}}, {{2910, {}}}, "9c6a7154f8c3f221"))),
		OfStageMode(0, AtLevel(50, LaneScript("beastfar", {{SixEyedBeast, 1, 1500.0f}}, {{3000, {}}}, "b5ee9676f535ffe0"))),
		OfStageMode(0, AtLevel(50, LaneScript("beastbehind", {{SixEyedBeast, 1, -400.0f}}, {{2085, {}}}, "9e3da43ab3cc3873"))),
		OfStageMode(0, AtLevel(50, LaneScript("beaststruck", {{SixEyedBeast, 1, 350.0f}},
			Joined({Holds{{100, {}}}, Combos(20)}), "41aedef4671c1d5f"))),
		Asking({{60, -1, BeastAction::Roar}, {260, -1, BeastAction::Leap}, {700, -1, BeastAction::LeftHand},
			{1000, -1, BeastAction::RightHand}, {1300, -1, BeastAction::GreatBlow}, {1800, -1, BeastAction::Needles},
			{2200, -1, BeastAction::GreatBlow}, {2700, -1, BeastAction::RightHand}, {3000, -1, BeastAction::Leap},
			{3500, -1, BeastAction::GreatBlow}, {4000, -1, BeastAction::GreatBlow}},
			OfStageMode(0, AtLevel(50, LaneScript("beastactions", {{SixEyedBeast, 1, 800.0f}}, {{4500, {}}}, "bf47a652297e4ac9")))),
		Asking({{100, 0, BeastHeadAction::IceBlock}, {100, 1, BeastHeadAction::GreatFireball},
			{100, 2, BeastHeadAction::PoisonBreath}, {600, 0, BeastHeadAction::IcePillar},
			{600, 1, BeastHeadAction::RingOfFire}, {600, 2, BeastHeadAction::PoisonStream}, {1200, 0, BeastHeadAction::IceMines},
			{1200, 1, BeastHeadAction::Fireballs}, {1200, 2, BeastHeadAction::Bite}, {1600, 0, BeastHeadAction::IcePillar},
			{1600, 1, BeastHeadAction::RingOfFire}},
			OfStageMode(0, AtLevel(50, LaneScript("beastheads", {{SixEyedBeast, 1, 700.0f}}, {{2200, {}}}, "f622282f11027535")))),
		Asking({{200, 1, ObjectAction::Death}, {900, -1, BeastAction::GreatBlow}, {1500, 0, ObjectAction::Death}},
			OfStageMode(0, AtLevel(50, LaneScript("beastlost", {{SixEyedBeast, 1, 700.0f}}, {{3000, {}}}, "c8d9a11644c46b10")))),
		AtMade(200, 0, OfStageMode(0, AtLevel(50, LaneScript("beastfelled", {{SixEyedBeast, 1, 700.0f}}, {{900, {}}}, "99cff470d95b1725")))),
		// And the one of a story's battle, whose heads' hits are its own.
		AtLevel(50, LaneScript("beaststory", {{SixEyedBeast, 0, 350.0f}}, Joined({Holds{{600, {}}}, Combos(12)}), "eb27e2afe949ceeb")),
		// The Last Dragon over her, sending its bullets down; and with her upon its back: felled by her combos; struck,
		// then left at its weakest to its lightning, its gusts, its bites and its retreats; and the round's boss, a gauge
		// broken, carrying her off to its next place.
		AtLevel(50, LaneScript("lastdragon", {{LastDragon, 0, 450.0f}}, {{700, {}}}, "817907a5390101a6")),
		PutAt({1085.0f, -2400.0f}, AtLevel(50, LaneScript("lastdragonstruck", {{LastDragon, 0, 450.0f}},
			Joined({Holds{{100, {}}}, Combos(1), Holds{{300, {}}}}), "432e3a874b181314"))),
		PutAt({700.0f, -2400.0f}, AtLevel(50, LaneScript("lastdragongust", {{LastDragon, 0, 450.0f}},
			Joined({Holds{{100, {}}}, Combos(2), Holds{{3000, {}}}}), "eeb039a4b14a5251"))),
		PutAt({1200.0f, -2400.0f}, AtLevel(50, LaneScript("lastdragonbite", {{LastDragon, 0, 450.0f}},
			Joined({Holds{{100, {}}}, Combos(3), Holds{{3000, {}}}}), "7b15d7bfd0939410"))),
		[]
		{
			FScript Script = PutAt({1085.0f, -2400.0f}, AtLevel(50, LaneScript("lastdragonround",
				{{LastDragon, 0, 450.0f}}, Joined({Holds{{100, {}}}, Combos(6)}), "e4694c802dc497a4", 1500)));
			Script.RoundBosses = {0};
			Script.StageMode = 0;
			return Script;
		}(),
		// Onyx, a round's boss: at a distance, close, far, behind him and struck by her combos.
		AtLevel(50, LaneScript("onyx", {{Onyx, 0, 450.0f}}, {{3000, {}}}, "6670a310e2d52c73")),
		AtLevel(50, LaneScript("onyxclose", {{Onyx, 0, 150.0f}}, {{3000, {}}}, "9f43ebfe0071802c")),
		AtLevel(50, LaneScript("onyxfar", {{Onyx, 0, 1000.0f}}, {{3000, {}}}, "00184f545ee6bab4")),
		AtLevel(50, LaneScript("onyxbehind", {{Onyx, 0, -250.0f}}, {{2100, {}}}, "85f99b8bdd7abd8d")),
		AtLevel(50, LaneScript("onyxstruck", {{Onyx, 0, 150.0f}},
			Joined({Holds{{100, {}}}, Combos(12), Holds{{1500, {}}}}), "bb311c680806d74a")),
		// His rocket punch, its wait out by frame 3000: his fists' flights and waves, and his fists grown back; the same
		// struck by her combos as his fists come at her; and as the round's boss, his gauge broken by her combos.
		AtLevel(50, LaneScript("onyxrocket", {{Onyx, 0, 450.0f}}, {{4800, {}}}, "10d5766bba39a2c1")),
		AtLevel(50, LaneScript("onyxfists", {{Onyx, 0, 450.0f}},
			Joined({Holds{{2950, {}}}, Combos(8), Holds{{200, {}}}}), "1a920d8dae2c4e11")),
		[]
		{
			FScript Script = AtLevel(50, LaneScript("onyxround", {{Onyx, 0, 150.0f}},
				Joined({Holds{{100, {}}}, Combos(6), Holds{{300, {}}}}), "f6d5f53470626501"));
			Script.RoundBosses = {0};
			Script.StageMode = 0;
			return Script;
		}(),
		// Oswald, a round's boss: at a distance, close, far, behind him and struck by her combos; as the round's boss, his
		// gauge broken by her combos.
		AtLevel(50, LaneScript("oswaldenemy", {{OswaldEnemy, 0, 450.0f}}, {{3000, {}}}, "7b7ad676a6551595")),
		AtLevel(50, LaneScript("oswaldenemyclose", {{OswaldEnemy, 0, 150.0f}}, {{3000, {}}}, "a7337135ab47c463")),
		AtLevel(50, LaneScript("oswaldenemyfar", {{OswaldEnemy, 0, 1000.0f}}, {{3000, {}}}, "7edd1e906b1d326d")),
		AtLevel(50, LaneScript("oswaldenemybehind", {{OswaldEnemy, 0, -250.0f}}, {{2000, {}}}, "23561eb377b07f4e")),
		AtLevel(50, LaneScript("oswaldenemystruck", {{OswaldEnemy, 0, 150.0f}},
			Joined({Holds{{100, {}}}, Combos(12), Holds{{1500, {}}}}), "2a34f45912331306")),
		[]
		{
			FScript Script = AtLevel(50, LaneScript("oswaldenemyround", {{OswaldEnemy, 0, 150.0f}},
				Joined({Holds{{100, {}}}, Combos(8), Holds{{600, {}}}}), "7c4b9170e0ce33b9"));
			Script.RoundBosses = {0};
			Script.StageMode = 0;
			return Script;
		}(),
		// With her aloft by her glides: his spells and his rockets from the middle distance, his thrust from close; his
		// knife's throw from afar.
		AtLevel(50, LaneScript("oswaldenemyglide", {{OswaldEnemy, 0, 300.0f}}, Glides(20), "7cafdade1451419b")),
		AtLevel(50, LaneScript("oswaldenemyrocket", {{OswaldEnemy, 0, 450.0f}}, Glides(16), "9fa37fddd168c259")),
		AtLevel(50, LaneScript("oswaldenemythrust", {{OswaldEnemy, 0, 150.0f}}, Glides(40), "dbf7bcc4ba6c4d51")),
		AtLevel(50, LaneScript("oswaldenemythrow", {{OswaldEnemy, 0, 800.0f}}, {{3000, {}}}, "b79651e238d54242")),
		// On Hard, kept from falling, struck by her combos as he guards: his counter.
		OnDifficulty(EDifficulty::Hard, AtLevel(50, LaneScript("oswaldenemycounter", {{OswaldEnemy, 0, 70.0f, 0, 3000}},
			Joined({Holds{{10, {}}, {40, {Right}}}, Combos(3)}), "2f4a05e6bc40e292"))),
		// Skulldy, a middle boss: at a distance, close, far, behind it and struck by her combos; Valdo, of its class in a
		// body of his own.
		AtLevel(50, MiddleBossScript("skulldy", {{Skulldy, 0, 450.0f}}, {{1500, {}}}, "465d9a9dfa482618")),
		AtLevel(50, MiddleBossScript("skulldyclose", {{Skulldy, 0, 150.0f}}, {{1500, {}}}, "5245adac5f82c808")),
		AtLevel(50, MiddleBossScript("skulldyfar", {{Skulldy, 0, 1000.0f}}, {{1500, {}}}, "9077addc1c30e4d8")),
		AtLevel(50, MiddleBossScript("skulldybehind", {{Skulldy, 0, -250.0f}}, {{1500, {}}}, "f1001747df7fcdd6")),
		AtLevel(50, MiddleBossScript("skulldystruck", {{Skulldy, 0, 150.0f}},
			Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(),
				Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Holds{{500, {}}}}),
			"d63caf52276948cc")),
		AtLevel(50, MiddleBossScript("valdo", {{Valdo, 0, 450.0f}}, {{1500, {}}}, "465d9a9dfa482618")),
		// Skulldy with the player walking about now and then: in the air it walks after her; on the ground its wall; its
		// swords up and another wall; its firebolts and its frog curse; its swords ahead, its teleport down out of the
		// air and its poison blast; its sword circle on the ground.
		AtLevel(50, MiddleBossScript("skulldywalk", {{Skulldy, 0, 300.0f}}, WalksAbout(200, 6, 0), "03a8bcd615679130")),
		AtLevel(50, MiddleBossScript("skulldywall", {{Skulldy, 0, -350.0f}}, WalksAbout(480, 2, 230), "4971778c92ab46b9")),
		AtLevel(50, MiddleBossScript("skulldyswords", {{Skulldy, 0, -500.0f}}, WalksAbout(480, 3, 370), "de06956677930c5a")),
		AtLevel(50, MiddleBossScript("skulldycurse", {{Skulldy, 0, -200.0f}}, WalksAbout(400, 3, 160), "2731c69b1a012457")),
		AtLevel(50, MiddleBossScript("skulldyblast", {{Skulldy, 0, -450.0f}}, WalksAbout(200, 7, 0), "ec0941427633e0b9")),
		AtLevel(50, MiddleBossScript("skulldycircle", {{Skulldy, 0, 200.0f}}, WalksAbout(400, 3, 210), "2325de53a97b16d6")),
		// Velvet fought as an enemy, a middle boss: at a distance, close, far and behind her (she holds the player, whose
		// burn stands still meanwhile); struck by her combos (the phozons she gives up, drawn in slowly while she is there).
		AtLevel(50, MiddleBossScript("velvetenemy", {{VelvetEnemy, 0, 450.0f}}, {{1500, {}}}, "fceaac82b6ac1f0c")),
		AtLevel(50, MiddleBossScript("velvetenemyclose", {{VelvetEnemy, 0, 150.0f}}, {{1500, {}}}, "87c75d90fae2f868")),
		AtLevel(50, MiddleBossScript("velvetenemyfar", {{VelvetEnemy, 0, 1000.0f}}, {{1500, {}}}, "38c9f1e31c589d65")),
		AtLevel(50, MiddleBossScript("velvetenemybehind", {{VelvetEnemy, 0, -250.0f}}, {{1500, {}}}, "aec8c527bd8eadc1")),
		AtLevel(50, MiddleBossScript("velvetenemystruck", {{VelvetEnemy, 0, 150.0f}},
			FirstFrames(Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(),
				Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}},
				Holds{{500, {}}}}), 928),
			"f81be01efc807c87")),
		// A valkyrie at its middle range (its guard and guarded move), close (its slashes), far off (walks); one of the
		// tenth level, which her combo knocks down; its leader at its middle range (its roll swing and glide attack)
		// and close (its dash, slash and thrust).
		// A warrior at its middle range (its throw, then its weapon taken up), close (its slashes), at its long range
		// (its combination and jumping slash); one of the tenth level struck by her combo; at its middle range while she
		// jumps above it (its lob).
		{"warrior", {{Warrior, 0, 300.0f}}, {{600, {}}}, "7b9ccec0e114120f"},
		{"warriorclose", {{Warrior, 0, 100.0f}}, {{600, {}}}, "d278e669a69ea014"},
		{"warriorfar", {{Warrior, 0, 550.0f}}, {{600, {}}}, "ba18150fabcb81f6"},
		[]
		{
			std::vector<FHold> Holds = Combo();
			Holds.push_back({200, {}});
			return FScript{"warriorcombo", {{Warrior, 0, 70.0f, 10}}, Holds, "4505522a3f7ecb9b"};
		}(),
		[]
		{
			std::vector<FHold> Holds = {{4, {}}};
			for (int32 Round = 0; Round < 7; ++Round)
			{
				Holds.insert(Holds.end(), {{6, {Cross, Jump}}, {8, {}}, {6, {Cross, Jump}}, {60, {}}});
			}
			return FScript{"warriorhigh", {{Warrior, 0, 300.0f}}, Holds, "477efb65b84513c6"};
		}(),
		// On Hard, struck by her combos as it guards: its counter.
		OnDifficulty(EDifficulty::Hard, {"warriorcounter", {{Warrior, 0, 90.0f}},
			Joined({Holds{{20, {}}, {15, {Right}}}, Combos(2)}), "bdb3835cd4a35cf2"}),
		// On Hard, its second slash looses the expert's cut shot.
		OnDifficulty(EDifficulty::Hard, {"warriorcut", {{Warrior, 0, 120.0f}}, Joined({Holds{{90, {}}}, Combos(3)}),
			"be26f668b319a4b9"}),
		// A salamander facing away at its middle range (its turn and spit), close and closer still (its hop back), far off
		// (walks); behind her facing her, close up (its bites); one of the tenth level struck by her combo (its getting
		// up). The larger one facing away (its dive, coming up beneath her, bite and leap), behind her close (its upward
		// bite and breath), far off and at its middle range (its spit and the fire it leaves); at its middle range while
		// she jumps above it.
		{"salamander", {{Salamander, 0, 250.0f}}, {{600, {}}}, "ba5c27509b8bb739"},
		{"salamanderclose", {{Salamander, 0, 130.0f}}, {{600, {}}}, "24eef5ec95a57fd1"},
		{"salamandernear", {{Salamander, 0, 70.0f}}, {{600, {}}}, "12f8eb99c73a09c5"},
		{"salamanderfar", {{Salamander, 0, 600.0f}}, {{600, {}}}, "6fe0390999982f44"},
		{"salamanderfacing", {{Salamander, 0, -60.0f}}, {{600, {}}}, "b1e9c87fd6716dfb"},
		[]
		{
			std::vector<FHold> Holds = Combo();
			Holds.push_back({200, {}});
			return FScript{"salamandercombo", {{Salamander, 0, 70.0f, 10}}, Holds, "6e1285483d472b94"};
		}(),
		[]
		{
			// The same, she walking up to it as it lies: it gets up beside her and bites.
			std::vector<FHold> Holds = Combo();
			Holds.pop_back();
			Holds.insert(Holds.end(), {{10, {}}, {26, {Right}}, {159, {}}});
			return FScript{"salamandercomboclose", {{Salamander, 0, 70.0f, 10}}, Holds, "6b7b491eeb2fdf76"};
		}(),
		{"salamanderlarge", {{Salamander, 1, 250.0f}}, {{600, {}}}, "008c439115f53075"},
		{"salamanderlargeclose", {{Salamander, 1, -140.0f}}, {{600, {}}}, "c67805db89eda0c7"},
		{"salamanderlargefar", {{Salamander, 1, -500.0f}}, {{600, {}}}, "5195463882f82b6b"},
		{"salamanderlargebehind", {{Salamander, 1, -200.0f}}, {{600, {}}}, "cd83c98153589d06"},
		[]
		{
			std::vector<FHold> Holds = {{4, {}}};
			for (int32 Round = 0; Round < 7; ++Round)
			{
				Holds.insert(Holds.end(), {{6, {Cross, Jump}}, {8, {}}, {6, {Cross, Jump}}, {60, {}}});
			}
			return FScript{"salamanderlargehigh", {{Salamander, 1, 250.0f}}, Holds, "0f44efbba4344b9e"};
		}(),
		// A troll kid facing away at its middle range (its turn and roll), far off (walks and jumps), behind her facing
		// her; one of the tenth level struck by her combo; one whose roll she guards (turned back, it is knocked down);
		// at its middle range while she jumps above it.
		{"trollkid", {{TrollKid, 0, 250.0f}}, {{600, {}}}, "4821641c2fb32bf4"},
		{"trollkidfar", {{TrollKid, 0, 500.0f}}, {{600, {}}}, "58258b562be7264c"},
		{"trollkidbehind", {{TrollKid, 0, -150.0f}}, {{600, {}}}, "7305e5ed3605972c"},
		[]
		{
			std::vector<FHold> Holds = Combo();
			Holds.push_back({200, {}});
			return FScript{"trollkidcombo", {{TrollKid, 0, 70.0f, 10}}, Holds, "f6dc66a85d62d92b"};
		}(),
		{"trollkidguard", {{TrollKid, 0, 200.0f}}, {{4, {}}, {19, {Square, Guard}}, {377, {Square, Guard, Charge}}},
			"400f4f8f35032eb3"},
		[]
		{
			std::vector<FHold> Holds = {{4, {}}};
			for (int32 Round = 0; Round < 7; ++Round)
			{
				Holds.insert(Holds.end(), {{6, {Cross, Jump}}, {8, {}}, {6, {Cross, Jump}}, {60, {}}});
			}
			return FScript{"trollkidhigh", {{TrollKid, 0, 250.0f}}, Holds, "e4712d6e2ce3bf0b"};
		}(),
		// A grizzly facing her at its middle range, close, closer still and at its long range; one of the tenth level
		// struck by her combo; one she guards against at its middle range and close (struck as its charge sets off, it
		// falls upright); the wave-raising one close and at its middle range; one at its middle range while she jumps
		// above it.
		{"grizzly", {{Grizzly, 0, -300.0f}}, {{900, {}}}, "64f250b22ede8db8"},
		{"grizzlyclose", {{Grizzly, 0, -150.0f}}, {{900, {}}}, "621e8f225a27f28f"},
		{"grizzlynear", {{Grizzly, 0, -60.0f}}, {{900, {}}}, "bf07f19de7c68f13"},
		{"grizzlyfar", {{Grizzly, 0, -550.0f}}, {{900, {}}}, "2ef4022ca702b7f8"},
		{"grizzlywaves", {{Grizzly, 1, -150.0f}}, {{900, {}}}, "d41ba6429d4407f4"},
		{"grizzlywavesfar", {{Grizzly, 1, -300.0f}}, {{900, {}}}, "042c3f7d87dba131"},
		[]
		{
			std::vector<FHold> Holds = Combo();
			Holds.push_back({300, {}});
			return FScript{"grizzlycombo", {{Grizzly, 0, 70.0f, 10}}, Holds, "8f2b0e7ea2dd9724"};
		}(),
		{"grizzlyguard", {{Grizzly, 0, 300.0f}}, {{4, {}}, {19, {Square, Guard}}, {877, {Square, Guard, Charge}}},
			"1046dab6a3042e7b"},
		{"grizzlyguardclose", {{Grizzly, 0, 150.0f}}, {{4, {}}, {19, {Square, Guard}}, {677, {Square, Guard, Charge}}},
			"c3450e4d54b5055e"},
		[]
		{
			std::vector<FHold> Holds = {{4, {}}};
			for (int32 Round = 0; Round < 10; ++Round)
			{
				Holds.insert(Holds.end(), {{6, {Cross, Jump}}, {8, {}}, {6, {Cross, Jump}}, {60, {}}});
			}
			return FScript{"grizzlyhigh", {{Grizzly, 0, -300.0f}}, Holds, "0fa56514e5475dd0"};
		}(),
		// Longer waits for its rarer draws: its dashing scratch (from its short range behind her) and its combination
		// (from the far side).
		{"grizzlydash", {{Grizzly, 0, -200.0f}}, {{1560, {}}}, "c1eb9cffaed85dd2"},
		{"grizzlycombination", {{Grizzly, 0, 250.0f}}, {{2000, {}}}, "67d6a40b224fbab6"},
		// A haunt behind her at its short range, closer, closer still, beyond its middle range, between its short and
		// middle ranges and ahead of her (its back to her); one she guards against; one of the tenth level struck by her
		// combo; one at its short range, closer and between its ranges while she jumps above it again and again.
		{"haunt", {{Haunt, 0, -300.0f}}, {{1500, {}}}, "f98d0ca0068358fe"},
		{"hauntclose", {{Haunt, 0, -150.0f}}, {{1500, {}}}, "8e0e77522ff97a1b"},
		{"hauntnear", {{Haunt, 0, -60.0f}}, {{1500, {}}}, "010c5a263be70eba"},
		{"hauntfar", {{Haunt, 0, -700.0f}}, {{1500, {}}}, "4c3df48d211341a6"},
		{"hauntmiddle", {{Haunt, 0, -500.0f}}, {{1500, {}}}, "9a593030f55c98cf"},
		{"hauntbehind", {{Haunt, 0, 300.0f}}, {{1500, {}}}, "de7524556e7e6b78"},
		{"hauntguard", {{Haunt, 0, 300.0f}}, {{4, {}}, {19, {Square, Guard}}, {1477, {Square, Guard, Charge}}},
			"989a67a96cf99cf3"},
		[]
		{
			std::vector<FHold> Holds = Combo();
			Holds.push_back({300, {}});
			return FScript{"hauntcombo", {{Haunt, 0, 70.0f, 10}}, Holds, "c9d6029521e95a53"};
		}(),
		[]
		{
			std::vector<FHold> Holds = {{4, {}}};
			for (int32 Round = 0; Round < 16; ++Round)
			{
				Holds.insert(Holds.end(), {{6, {Cross, Jump}}, {8, {}}, {6, {Cross, Jump}}, {60, {}}});
			}
			return FScript{"haunthigh", {{Haunt, 0, -300.0f}}, Holds, "e37f43c4a2375354"};
		}(),
		[]
		{
			std::vector<FHold> Holds = {{4, {}}};
			for (int32 Round = 0; Round < 16; ++Round)
			{
				Holds.insert(Holds.end(), {{6, {Cross, Jump}}, {8, {}}, {6, {Cross, Jump}}, {60, {}}});
			}
			return FScript{"haunthighclose", {{Haunt, 0, -150.0f}}, Holds, "b5b1dee6d7414b85"};
		}(),
		[]
		{
			std::vector<FHold> Holds = {{4, {}}};
			for (int32 Round = 0; Round < 16; ++Round)
			{
				Holds.insert(Holds.end(), {{6, {Cross, Jump}}, {8, {}}, {6, {Cross, Jump}}, {60, {}}});
			}
			return FScript{"haunthighfar", {{Haunt, 0, -500.0f}}, Holds, "d59708bb9e8c1a1d"};
		}(),
		// A geist behind her at its short range, closer, close, beyond its long range, between its middle and long
		// ranges and ahead of her (its back to her); one she guards against; one of the tenth level struck by her combo;
		// one between its middle and long ranges and one at its short range while she jumps above it again and again.
		{"geist", {{Geist, 0, -300.0f}}, {{1500, {}}}, "f32219d9e831bfe7"},
		{"geistclose", {{Geist, 0, -180.0f}}, {{1500, {}}}, "8d31d7ff1922517f"},
		{"geistnear", {{Geist, 0, -60.0f}}, {{1500, {}}}, "515b1ab609b8caf4"},
		{"geistfar", {{Geist, 0, -1000.0f}}, {{1500, {}}}, "7c3c03d848acdbe5"},
		{"geistmiddle", {{Geist, 0, -550.0f}}, {{1500, {}}}, "de68355c01149bb4"},
		{"geistbehind", {{Geist, 0, 300.0f}}, {{1500, {}}}, "d516108eab224344"},
		{"geistguard", {{Geist, 0, 300.0f}}, {{4, {}}, {19, {Square, Guard}}, {1477, {Square, Guard, Charge}}},
			"0f44e77366850cd4"},
		[]
		{
			std::vector<FHold> Holds = Combo();
			Holds.push_back({300, {}});
			return FScript{"geistcombo", {{Geist, 0, 70.0f, 10}}, Holds, "8d44e84e85c5488e"};
		}(),
		[]
		{
			std::vector<FHold> Holds = {{4, {}}};
			for (int32 Round = 0; Round < 16; ++Round)
			{
				Holds.insert(Holds.end(), {{6, {Cross, Jump}}, {8, {}}, {6, {Cross, Jump}}, {60, {}}});
			}
			return FScript{"geisthigh", {{Geist, 0, -550.0f}}, Holds, "9df6fb7291ed84d8"};
		}(),
		[]
		{
			std::vector<FHold> Holds = {{4, {}}};
			for (int32 Round = 0; Round < 16; ++Round)
			{
				Holds.insert(Holds.end(), {{6, {Cross, Jump}}, {8, {}}, {6, {Cross, Jump}}, {60, {}}});
			}
			return FScript{"geisthighclose", {{Geist, 0, -300.0f}}, Holds, "9ae606e880c6790c"};
		}(),
		// A geist lady behind her between her short and long ranges, within her short range, beyond her long range and
		// ahead of her (her back to her); one she guards against; one of the tenth level struck by her combo
		// (shielded, untouched); one a burst breaks the shield of; one at her middle range while she jumps above her
		// again and again.
		{"geistlady", {{GeistLady, 0, -300.0f}}, {{1500, {}}}, "2646750ec56da63d"},
		{"geistladyclose", {{GeistLady, 0, -150.0f}}, {{1500, {}}}, "f0c7b2ab0d701454"},
		{"geistladyfar", {{GeistLady, 0, -700.0f}}, {{1500, {}}}, "ad65a841e183371b"},
		{"geistladybehind", {{GeistLady, 0, 300.0f}}, {{1500, {}}}, "d11ee5c8f2f7bd1e"},
		{"geistladyguard", {{GeistLady, 0, 300.0f}}, {{4, {}}, {19, {Square, Guard}}, {1477, {Square, Guard, Charge}}},
			"14280c0b890de3b0"},
		[]
		{
			std::vector<FHold> Holds = Combo();
			Holds.push_back({300, {}});
			return FScript{"geistladycombo", {{GeistLady, 0, 70.0f, 10}}, Holds, "e1193a3b682cf276"};
		}(),
		ItemScript("geistladyburst", {{GeistLady, 0, 200.0f}}, 600, "35a319b16724ca15", {393, 4, 180.0f}),
		[]
		{
			std::vector<FHold> Holds = {{4, {}}};
			for (int32 Round = 0; Round < 16; ++Round)
			{
				Holds.insert(Holds.end(), {{6, {Cross, Jump}}, {8, {}}, {6, {Cross, Jump}}, {60, {}}});
			}
			return FScript{"geistladyhigh", {{GeistLady, 0, -300.0f}}, Holds, "bd2a4295523e459f"};
		}(),
		// A troll behind her at its short range, close, beyond its long range, between its middle and long ranges and
		// ahead of her (its back to her); one she guards against; one of the tenth level struck by her combo; one she
		// slashes at again and again as its snowballs roll at her (one spent, one grown big enough to be knocked back
		// onto it); one at its short range while she jumps above it again and again; one right beside her while she does.
		// A dwarf behind her between its short and middle ranges (each of its three variants), close, beyond its long
		// range, between its middle and long ranges and ahead of her (its back to her); one while she jumps above it
		// again and again; one she slashes at again and again as its bombs come (one struck back hers); one of the
		// twentieth level whose mine she strikes; one struck down by her combo (its bomb scattered as it falls); two she
		// walks up to as it takes up a potion and strikes, which leaves it behind for the taking, or lets it fall and break.
		{"dwarf", {{Dwarf, 0, -300.0f}}, {{1500, {}}}, "502c4408978905e8"},
		{"dwarflob", {{Dwarf, 1, -300.0f}}, {{1500, {}}}, "fda96f9ec55e7853"},
		{"dwarfarc", {{Dwarf, 2, -300.0f}}, {{1500, {}}}, "17ebf8ba3efba7cf"},
		{"dwarfclose", {{Dwarf, 0, -80.0f}}, {{1500, {}}}, "4465fda89e20e589"},
		{"dwarffar", {{Dwarf, 0, -800.0f}}, {{1500, {}}}, "e1869b4437accd1d"},
		{"dwarfmiddle", {{Dwarf, 0, -500.0f}}, {{1500, {}}}, "2d4ce698836089bd"},
		{"dwarfbehind", {{Dwarf, 0, 300.0f}}, {{1500, {}}}, "df4e2828e6d2563e"},
		[]
		{
			std::vector<FHold> Holds = {{4, {}}};
			for (int32 Round = 0; Round < 18; ++Round)
			{
				Holds.insert(Holds.end(), {{6, {Cross, Jump}}, {8, {}}, {6, {Cross, Jump}}, {60, {}}});
			}
			return FScript{"dwarfhigh", {{Dwarf, 0, -350.0f}}, Holds, "d993f26ea2a44e76"};
		}(),
		[]
		{
			std::vector<FHold> Holds = {{4, {}}};
			for (int32 Round = 0; Round < 45; ++Round)
			{
				Holds.insert(Holds.end(), {{2, Attack}, {1, {Tap}}, {30, {}}});
			}
			return FScript{"dwarfswat", {{Dwarf, 0, 350.0f}}, Holds, "77fbd497da2eb74a"};
		}(),
		[]
		{
			std::vector<FHold> Holds = {{4, {}}};
			for (int32 Round = 0; Round < 36; ++Round)
			{
				Holds.insert(Holds.end(), {{2, Attack}, {1, {Tap}}, {30, {}}});
			}
			return FScript{"dwarfmine", {{Dwarf, 0, 260.0f, 20}}, Holds, "ccba26c9a0f3c892"};
		}(),
		[]
		{
			std::vector<FHold> Holds = Combo();
			Holds.push_back({400, {}});
			return FScript{"dwarfcombo", {{Dwarf, 0, 70.0f}}, Holds, "50e7dcc0e0e962d5"};
		}(),
		[]
		{
			std::vector<FHold> Holds = {{4, {}}};
			for (int32 Round = 0; Round < 13; ++Round)
			{
				Holds.insert(Holds.end(), {{2, Attack}, {1, {Tap}}, {40, {}}});
			}
			Holds.push_back({90, {Right}});
			for (int32 Round = 0; Round < 12; ++Round)
			{
				Holds.insert(Holds.end(), {{2, Attack}, {1, {Tap}}, {12, {}}});
			}
			Holds.push_back({200, {}});
			return FScript{"dwarfdrop", {{Dwarf, 0, 100.0f, 10}}, Holds, "590c239e7eae01d8"};
		}(),
		[]
		{
			std::vector<FHold> Holds = {{4, {}}};
			for (int32 Round = 0; Round < 13; ++Round)
			{
				Holds.insert(Holds.end(), {{2, Attack}, {1, {Tap}}, {40, {}}});
			}
			Holds.push_back({86, {Right}});
			for (int32 Round = 0; Round < 12; ++Round)
			{
				Holds.insert(Holds.end(), {{2, Attack}, {1, {Tap}}, {12, {}}});
			}
			Holds.push_back({200, {}});
			return FScript{"dwarfbreak", {{Dwarf, 0, 100.0f, 10}}, Holds, "f5531fc52ca028b8"};
		}(),
		{"armor", {{SteelArmor, 0, -300.0f}}, {{1500, {}}}, "573accd9a6decc0a"},
		{"armorclose", {{SteelArmor, 0, -100.0f}}, {{1500, {}}}, "afdb19b7beb8e90b"},
		{"armorfar", {{SteelArmor, 0, -700.0f}}, {{1500, {}}}, "071228f7badf8349"},
		{"armorbehind", {{SteelArmor, 0, 300.0f}}, {{1500, {}}}, "419b31a922c436fa"},
		{"armorsecond", {{SteelArmor, 1, -300.0f}}, {{1300, {}}}, "a8dac21e24d41aac"},
		{"armorsecondclose", {{SteelArmor, 1, -100.0f}}, {{1100, {}}}, "1f058caec3ca0db6"},
		{"armorthird", {{SteelArmor, 2, -300.0f}}, {{1500, {}}}, "e0613ca831af7f23"},
		{"armorthirdclose", {{SteelArmor, 2, -100.0f}}, {{1500, {}}}, "6f4f3bfcbccb0acc"},
		{"armorthirdbehind", {{SteelArmor, 2, 150.0f}}, {{1500, {}}}, "e784eca060a882d5"},
		{"armorthirdmiddle", {{SteelArmor, 2, -450.0f}}, {{1500, {}}}, "4b89a5f44f439549"},
		{"armorthirdfar", {{SteelArmor, 2, -800.0f}}, {{1500, {}}}, "820a9496dccf40fb"},
		[]
		{
			std::vector<FHold> Holds = {{4, {}}};
			for (int32 Round = 0; Round < 18; ++Round)
			{
				Holds.insert(Holds.end(), {{6, {Cross, Jump}}, {8, {}}, {6, {Cross, Jump}}, {60, {}}});
			}
			return FScript{"armorhigh", {{SteelArmor, 1, -150.0f}}, Holds, "98c8013d01cf055f"};
		}(),
		[]
		{
			std::vector<FHold> Holds = {{4, {}}};
			for (int32 Round = 0; Round < 18; ++Round)
			{
				Holds.insert(Holds.end(), {{6, {Cross, Jump}}, {8, {}}, {6, {Cross, Jump}}, {60, {}}});
			}
			return FScript{"armorthirdhigh", {{SteelArmor, 2, -150.0f}}, Holds, "9665143393960b43"};
		}(),
		[]
		{
			std::vector<FHold> Holds = Combo();
			Holds.push_back({400, {}});
			return FScript{"armorcombo", {{SteelArmor, 0, 70.0f}}, Holds, "6c4eea7ff3eb74ef"};
		}(),
		[]
		{
			// On a looping stage, the four it comes with losing their hit points at frame 10; held until its sonic swing
			// sends her below 0, which the looping stage takes round and the original's test stage (looping only where the
			// armour asks) does not.
			FScript Script{"armoralone", {{SteelArmor, 2, 600.0f}}, {{600, {}}}, "9ec9d41cbbe89246"};
			Script.LoopingFelledAt = 10;
			Script.Held = 155;
			return Script;
		}(),
		[]
		{
			std::vector<FHold> Holds = {{4, {}}};
			for (int32 Round = 0; Round < 45; ++Round)
			{
				Holds.insert(Holds.end(), {{2, Attack}, {1, {Tap}}, {30, {}}});
			}
			return FScript{"armorswat", {{SteelArmor, 1, 150.0f}}, Holds, "fcb924603acb5502"};
		}(),
		// On Hard, the second's counter as she strikes its guard.
		OnDifficulty(EDifficulty::Hard, {"armorsecondcounter", {{SteelArmor, 1, 120.0f}},
			Joined({Holds{{30, {}}}, Combos(2)}), "2c5a6532318adc52"}),
		// Ghosts that walk into the glow a burst leaves, whose light puts their shields down and keeps them there.
		ItemScript("ghoulshine", {{GhoulDog, 0, -500.0f}}, 600, "b8c87bd40a0982e4", {393, 4, -150.0f}, 115),
		ItemScript("fishshine", {{GhoulFish, 0, -400.0f}}, 600, "c3fdf04d515055f9", {393, 4, -250.0f}, 115),
		ItemScript("geistshine", {{GeistLady, 0, -400.0f}}, 600, "6c20cd497b2d1f53", {393, 4, -200.0f}, 115),
		{"ghouldog", {{GhoulDog, 0, -300.0f}}, {{1500, {}}}, "fb48c65eea24f82f"},
		{"ghouldogclose", {{GhoulDog, 0, -100.0f}}, {{1500, {}}}, "4c3dc67022ae0857"},
		{"ghouldogfar", {{GhoulDog, 0, -800.0f}}, {{1500, {}}}, "53fcd0a0280f8911"},
		{"ghouldogbehind", {{GhoulDog, 0, 300.0f}}, {{1500, {}}}, "8a900483bf3ca490"},
		{"ghouldoglarge", {{GhoulDog, 1, -300.0f}}, {{1500, {}}}, "fc13224cbcd34533"},
		{"ghoulfish", {{GhoulFish, 0, -300.0f}}, {{1500, {}}}, "a6e62e3a0db1133c"},
		{"ghoulfishfar", {{GhoulFish, 0, -900.0f}}, {{1500, {}}}, "6ecfffdc4f31b591"},
		{"ghoulfishbehind", {{GhoulFish, 0, 300.0f}}, {{1500, {}}}, "c3106bdcb4691ae7"},
		{"ghoulfishhigh", {{GhoulFish, 0, -400.0f, 0, -1, -200.0f}}, {{1500, {}}}, "0a0d29874714f733"},
		{"ghoulfishlarge", {{GhoulFish, 1, -300.0f}}, {{1500, {}}}, "eb2112279cb9b13e"},
		{"ghoulbird", {{GhoulBird, 0, -300.0f, 0, -1, -300.0f}}, {{1500, {}}}, "5d81ca2fcdfb0d03"},
		{"ghoulbirdfar", {{GhoulBird, 0, -800.0f, 0, -1, -300.0f}}, {{1500, {}}}, "32690669f8f51384"},
		{"ghoulbirdbehind", {{GhoulBird, 0, 300.0f, 0, -1, -300.0f}}, {{1500, {}}}, "4ba40373e82517f0"},
		{"ghoulbirdlarge", {{GhoulBird, 1, -300.0f, 0, -1, -300.0f}}, {{1500, {}}}, "015ec384931a0089"},
		ItemScript("ghoulburst", {{GhoulDog, 0, 200.0f, 20}}, 600, "16372eaec1e538fb", {393, 4, 180.0f}),
		[]
		{
			std::vector<FHold> Holds = {{4, {}}};
			for (int32 Round = 0; Round < 45; ++Round)
			{
				Holds.insert(Holds.end(), {{2, Attack}, {1, {Tap}}, {30, {}}});
			}
			return FScript{"ghoulswat", {{GhoulDog, 0, 150.0f, 20}}, Holds, "e2c4bd50e49cf330"};
		}(),
		[]
		{
			std::vector<FHold> Holds = Combo();
			Holds.push_back({400, {}});
			return FScript{"ghoulcombo", {{GhoulDog, 0, 70.0f, 10}}, Holds, "888509a0c69d5336"};
		}(),
		// The frogs: the common one near, at its middle range, far and turned away; the other near and turned away; the
		// giant toad. Then a common one close on the third stage level (its dashes back, each with its slam straight
		// after); one she guards against; one struck by her combo; the other while she glides above it (its tongue
		// leaps).
		{"frog", {{Frog, 0, -300.0f}}, {{1500, {}}}, "9a347f1e13052f26"},
		{"frogclose", {{Frog, 0, -100.0f}}, {{1500, {}}}, "1ea10757e0ceb849"},
		{"frogmiddle", {{Frog, 0, -400.0f}}, {{1500, {}}}, "c2783ddc48e76d88"},
		{"frogfar", {{Frog, 0, -800.0f}}, {{1500, {}}}, "d4110e1132fb5098"},
		{"frogbehind", {{Frog, 0, 300.0f}}, {{1500, {}}}, "9a4a11ee1f93e261"},
		{"frogother", {{Frog, 1, -300.0f}}, {{1500, {}}}, "db35d30e9fd5c90b"},
		{"frogotherclose", {{Frog, 1, -100.0f}}, {{1500, {}}}, "dfece930aee4585d"},
		{"frogotherbehind", {{Frog, 1, 100.0f}}, {{1500, {}}}, "20f2b229cbf9fae4"},
		{"frogtoad", {{Frog, 2, -300.0f}}, {{1500, {}}}, "6023491cda8f0820"},
		{"frogdash", {{Frog, 0, -100.0f}}, {{1500, {}}}, "8327dee00d371f2d", ~std::size_t{0}, 3},
		{"frogguard", {{Frog, 0, 150.0f}}, {{4, {}}, {19, {Square, Guard}}, {1477, {Square, Guard, Charge}}},
			"0abb055b783b1de8"},
		[]
		{
			std::vector<FHold> Holds = Combo();
			Holds.push_back({300, {}});
			return FScript{"frogcombo", {{Frog, 0, 70.0f, 10}}, Holds, "068783f318864021"};
		}(),
		[]
		{
			std::vector<FHold> Holds = {{4, {}}};
			for (int32 Round = 0; Round < 12; ++Round)
			{
				Holds.insert(Holds.end(), {{6, {Cross, Jump}}, {8, {}}, {6, {Cross, Jump}}, {6, {}},
					{50, {Cross, Jump}}, {40, {}}});
			}
			return FScript{"frogotherleap", {{Frog, 1, -350.0f}}, Holds, "397000b594fd1eec"};
		}(),
		// The wizard eyes, each 300 above the floor: the wizard eye near, close, at its middle range, far and turned
		// away; the beholder near and close; one on the floor's level felled by her combo, one above her by her air
		// combo.
		{"eye", {{WizardEye, 0, -300.0f, 0, -1, -300.0f}}, {{1500, {}}}, "d7142e2eb1626227"},
		{"eyeclose", {{WizardEye, 0, -100.0f, 0, -1, -300.0f}}, {{1500, {}}}, "5a991090f1b0008e"},
		{"eyemiddle", {{WizardEye, 0, -500.0f, 0, -1, -300.0f}}, {{1500, {}}}, "ac471e6beb16f154"},
		{"eyefar", {{WizardEye, 0, -1000.0f, 0, -1, -300.0f}}, {{1500, {}}}, "791961afc1be214a"},
		{"eyebehind", {{WizardEye, 0, 300.0f, 0, -1, -300.0f}}, {{1500, {}}}, "4d47eceb15e0448b"},
		{"beholder", {{WizardEye, 1, -300.0f, 0, -1, -300.0f}}, {{1500, {}}}, "8fc90b14e6762cc2"},
		{"beholderclose", {{WizardEye, 1, -100.0f, 0, -1, -300.0f}}, {{1500, {}}}, "56c56d26ab279f44"},
		[]
		{
			std::vector<FHold> Holds = Combo();
			Holds.push_back({300, {}});
			return FScript{"eyecombo", {{WizardEye, 0, 70.0f}}, Holds, "9e2f913087c4030a"};
		}(),
		{"eyeair", {{WizardEye, 0, 60.0f, 0, -1, -230.0f}}, Joined({AirCombo(), Holds{{300, {}}}}), "d20ae94c8aee1ae4"},
		// The mages: the mage near, close, far and turned away; the sorsal near, close and turned away; the sorsal
		// struck by her combo.
		{"mage", {{Mage, 0, -300.0f}}, {{1500, {}}}, "f377fbf08ea6fb27"},
		{"mageclose", {{Mage, 0, -100.0f}}, {{1500, {}}}, "afc0e03f3e98e64d"},
		{"magefar", {{Mage, 0, -800.0f}}, {{1500, {}}}, "25781beee50799d7"},
		{"magebehind", {{Mage, 0, 300.0f}}, {{1500, {}}}, "6c2e3b010c484e04"},
		{"sorsal", {{Mage, 1, -300.0f}}, {{1500, {}}}, "0b76f659cbebdc6f"},
		{"sorsalclose", {{Mage, 1, -100.0f}}, {{1500, {}}}, "69e9877edd2bfaa2"},
		{"sorsalbehind", {{Mage, 1, 300.0f}}, {{1500, {}}}, "8df7f533d699ce75"},
		[]
		{
			std::vector<FHold> Holds = Combo();
			Holds.push_back({400, {}});
			return FScript{"sorsalcombo", {{Mage, 1, 70.0f, 10}}, Holds, "aa931f244610aae7"};
		}(),
		// The volcanoes: near, close, far and turned away; one felled by her combo, its burst.
		{"volcano", {{Volcano, 0, -300.0f}}, {{1500, {}}}, "6c23c726ba8dc33f"},
		{"volcanoclose", {{Volcano, 0, -100.0f}}, {{1500, {}}}, "f7e0ed668af6c8c0"},
		{"volcanofar", {{Volcano, 0, -800.0f}}, {{1500, {}}}, "925a3c4210ec264f"},
		{"volcanobehind", {{Volcano, 0, 300.0f}}, {{1500, {}}}, "436c8e5ce4296e12"},
		[]
		{
			std::vector<FHold> Holds = Combo();
			Holds.push_back({600, {}});
			return FScript{"volcanocombo", {{Volcano, 0, 70.0f}}, Holds, "e8f800a583b61ff1"};
		}(),
		// The creeps: near, close, far and behind her; one beneath her while she jumps straight up again and again.
		{"creeps", {{Creeps, 0, -300.0f}}, {{1500, {}}}, "2c33b9333f7d9c46"},
		{"creepsclose", {{Creeps, 0, -100.0f}}, {{1500, {}}}, "615248b1821c873a"},
		{"creepsfar", {{Creeps, 1, -500.0f}}, {{1500, {}}}, "e397a55441664de9"},
		{"creepsbehind", {{Creeps, 1, 100.0f}}, {{1500, {}}}, "5eb407cd7d2834fa"},
		[]
		{
			std::vector<FHold> Holds = {{4, {}}};
			for (int32 Round = 0; Round < 16; ++Round)
			{
				Holds.insert(Holds.end(), {{6, {Cross, Jump}}, {8, {}}, {6, {Cross, Jump}}, {60, {}}});
			}
			return FScript{"creepshigh", {{Creeps, 0, 5.0f}}, Holds, "2599cb95df546b0d"};
		}(),
		// The entrances by mode: a knight walking in, a frog leaping in, a volcano's own leap, a knight dropped in,
		// the creeps by their entry pose, and creeps asked to walk in without a walk (readied at their destination).
		{"enterwalk", {{Knight, 0, -900.0f, 0, -1, 0.0f, 2, -300.0f, 0.0f}}, {{600, {}}}, "c0efaa1414eafa26"},
		{"enterleap", {{Frog, 0, -800.0f, 0, -1, -300.0f, 3, -300.0f, 0.0f}}, {{600, {}}}, "0003a1ae895a4b48"},
		{"entervolcano", {{Volcano, 0, -800.0f, 0, -1, -300.0f, 3, -300.0f, 0.0f}}, {{600, {}}}, "06c60227935b1098"},
		{"enterdrop", {{Knight, 0, -300.0f, 0, -1, -500.0f, 4, -300.0f, 0.0f}}, {{600, {}}}, "5428629ec8ae3698"},
		{"enterpose", {{Creeps, 0, -300.0f, 0, -1, 0.0f, 1, -300.0f, 0.0f}}, {{600, {}}}, "2f278ec999084301"},
		{"enterfallback", {{Creeps, 0, -900.0f, 0, -1, 0.0f, 2, -300.0f, 0.0f}}, {{600, {}}}, "03706c22264cf552"},
		// The arrangement's enemies, its items run beside the objects: a knight walking in to wait beyond the player's
		// reach until she walks near; one walking in past her, its walk cut short, turning to face her and waiting; one
		// readied beside her and felled, its defeat counted back; a wave of three at an interval, their levels the
		// round's and their row's; under the round's first flag (a battle's stage) their ordinary growth, and only the
		// item that asks waits; a hunter floating in at its height.
		ArrangedScript("arrivewait", {{260, {}}, {60, {Right}}, {280, {}}}, "fab6c9cb47550703",
			{{Knight, 0, 1, 0, 0, {{1100.0f, 0.0f}}}}),
		ArrangedScript("arriveturn", {{200, {}}, {100, {Left}}, {200, {}}}, "25afe9402a682ce9",
			{{Knight, 0, 1, 0, 2, {{-1400.0f, 0.0f}}}}),
		ArrangedScript("arrivekill", Combo(), "f8759e21b5bc9493", {{Knight, 0, 1, 1, 0, {{70.0f, 0.0f}}}}),
		ArrangedScript("arrivewave", {{400, {}}}, "f3f553c667421fc5",
			{{Knight, 0, 3, 0, 0, {{1500.0f, 0.0f}}, 30, 40, false, false, false, 2}}, 4),
		ArrangedScript("arrivebattle", {{300, {}}}, "f7be3fb4d90f6c94",
			{{Knight, 0, 1, 0, 0, {{1200.0f, 0.0f}}}, {Knight, 0, 1, 0, 0, {{-1500.0f, 0.0f}}, 0, 0, true}}, 1, true),
		ArrangedScript("arrivefloat", {{300, {}}}, "86e7b9ea00ef70db", {{Hunter, 0, 1, 0, 0, {{1200.0f, 0.0f}}}}),
		// The arrangement's things that break, before her as she combos: a pot, a bone (always knocked down, turned from
		// the blow that breaks it), a phozon crystal (half its row's hit points, its phozons given up), the salamander's
		// egg (its shell stays). Each broken throws its pieces, gives its drops and plays its breaking.
		// The stage's traps, each variant near her as she stands: they wait, strike and wait again. A hidden item
		// floating before her, holding an item, struck by her combo: it gives up the item and is gone.
		ThingScript("trap0", {{599, {}}}, "d0f519a8e14bd444", FStageTrap::Type, 0, 120.0f),
		ThingScript("trap1", {{599, {}}}, "3d2c0984b01e7c47", FStageTrap::Type, 1, 120.0f),
		ThingScript("trap2", {{599, {}}}, "7c8055cb7d0a4e25", FStageTrap::Type, 2, 120.0f),
		ThingScript("trap3", {{599, {}}}, "8ff956b35f9a9b5c", FStageTrap::Type, 3, 120.0f),
		[]
		{
			FArrangedItem Hidden;
			Hidden.Type = FHiddenItem::Type;
			Hidden.Variant = FHiddenItem::Floating;
			Hidden.At = std::array<float, 2>{90.0f, -60.0f};
			Hidden.Item = 8;
			return ArrangedScript("hiddenitem", ThenIdle(Combo(), 200), "9c6ef04fbccb9fc2", {Hidden});
		}(),
		ThingScript("proppot", ThenIdle(Combo(), 120), "e2c08bbe340e1e9a", FBreakable::Type, 6, 100.0f),
		ThingScript("propbone", ThenIdle(Combo(), 120), "fa46dd5fdccf0e8c", FBreakable::Type, 3, 100.0f),
		ThingScript("propcrystal", ThenIdle(Combo(), 150), "111d764ec805b829", FBreakable::Type, 1, 100.0f, -1, 0, {}, 7),
		ThingScript("propegg", ThenIdle(Combo(), 200), "92ade7d0c00b24c3", FBreakable::Type, 29, 100.0f),
		// A pot behind her way and a bone before it, as their rows' depths have them.
		[]
		{
			FArrangedItem Pot, Bone;
			Pot.Type = Bone.Type = FBreakable::Type;
			Pot.Variant = 6;
			Pot.At = std::array<float, 2>{100.0f, 0.0f};
			Pot.Depth = -25;
			Bone.Variant = 3;
			Bone.At = std::array<float, 2>{130.0f, 0.0f};
			Bone.Depth = 14;
			return ArrangedScript("propdepth", ThenIdle(Combo(), 120), "c24a308aeff5839c", {Pot, Bone});
		}(),
		// The arrangement's chests: one struck open, one coming in after a wait (rising from the floor in a glow), the
		// penitent (parting in its glow, it gives what it holds as it fades), the locked chest strikes pass by.
		ThingScript("chestopen", ThenIdle(FirstFrames(Combo(), 40), 200), "0bf85e599138139a", FRewardChest::Type, 0, 100.0f, 0,
			0, {1, 8, 244}, 8),
		ThingScript("chestlate", {{200, {}}}, "f2233ca890321436", FRewardChest::Type, 2, 300.0f, -1, 30),
		ThingScript("chestpenitent", ThenIdle(FirstFrames(Combo(), 40), 200), "86122a0b50b1284a", FRewardChest::Type,
			FRewardChest::Penitent, 100.0f, 0, 0, {1, 8, 244}),
		ThingScript("chestlocked", ThenIdle(FirstFrames(Combo(), 60), 60), "1fa4874670d2a6ca", FRewardChest::Type,
			FRewardChest::Locked, 100.0f),
		// A phozon butterfly beside her as she draws phozons in: one at once, then one every ten frames while she holds,
		// until its count is given, and it flies off.
		ThingScript("butterfly", {{20, {}}, {200, R1Held}, {100, {}}}, "9303e5a85af029e4", FButterfly::Type, 0, 150.0f, -1, 0, {},
			9),
		// The penitents: the wandering one to and fro through her strikes (none reaches it), turning where its floor
		// ends; the other idling. The fairy mushroom: she walks into its reach and is made small, leaves, comes back.
		ThingScript("penitentwander", ThenIdle(Combo(), 400), "64f280c93e109a4a", FPenitent::Type, FPenitent::Wandering,
			150.0f),
		ThingScript("penitentidle", {{300, {}}}, "461f7ca5a8d991cf", FPenitent::Type, 0, 300.0f),
		ThingScript("mushroom", {{4, {}}, {60, {Right}}, {60, {}}, {80, {Left}}, {60, {}}, {90, {Right}}, {60, {}}},
			"5305d775b213d53f", FFairyMushroom::Type, 0, 400.0f),
		// The mandragoras: each kind in the ground beside her, struck out of it by her combo, then left to wander, dance and
		// dig itself in again as she stands; one that looks out as she comes by, another shaken out as she lands beside it,
		// then struck down and taken; one a knight drops as it falls.
		MandragoraScript("mandragora0", 0, "b959640df180c705"),
		MandragoraScript("mandragora1", 1, "513860ec59decf39"),
		MandragoraScript("mandragora2", 2, "292b186f510be4d1"),
		MandragoraScript("mandragora3", 3, "a54df1c34e66a1ed"),
		MandragoraScript("mandragora4", 4, "1aad1bc5d6b4efd8"),
		[]
		{
			FScript Script = ArrangedScript("mandragorareach", Then({{{10, {}}, {45, {Right}}, {30, {}}, {12, {Jump}}, {70, {}},
				{30, {Right}}}, Combo(), {{40, {Right}}, {60, {}}, {60, {Left}}, {120, {}}}}), "c1eb2ce639486bc4",
				{{FMandragora::Type, 1, 1, 0, 0, {{250.0f, 0.0f}}}, {FMandragora::Type, 2, 1, 0, 0, {{480.0f, 0.0f}}}});
			Script.Counted = {245, 246};
			return Script;
		}(),
		[]
		{
			FArrangedItem Holder;
			Holder.Type = Knight;
			Holder.At = std::array<float, 2>{70.0f, 0.0f};
			Holder.Item = 245;
			FScript Script = ArrangedScript("mandragoradrop", Then({Combo(), {{20, {Right}}, {200, {}}}}), "b4adb4f01dbc598d",
				{Holder});
			Script.Counted = {245};
			return Script;
		}(),
		// The griffon before her as she stands, near, far and close: on the ground and, its thirty seconds up, aloft.
		// Leaving it while it is aloft: its tornado, and its time up with her far off, its landing. Struck on the ground
		// by four of her combos, which it takes without flinching.
		{"griffon", {{Griffon, 0, 250.0f}}, {{3000, {}}}, "889d6c34b841a9fe"},
		{"griffonfar", {{Griffon, 0, 900.0f}}, {{2400, {}}}, "7413e368d40c9304"},
		{"griffonclose", {{Griffon, 0, 120.0f}}, {{1500, {}}}, "a64e7d1b0f3e3c4f"},
		{"griffonleave", {{Griffon, 0, 250.0f}}, {{2400, {}}, {300, {Left}}, {600, {}}}, "81e4975ec9356c8a"},
		{"griffonstruck", {{Griffon, 0, 150.0f}},
			Joined({Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{600, {}}}}),
			"5ad1d260964cdea6"},
		// The ooze: it creeps up and lunges to catch her, ahead and behind; its splashed variant comes in thrown down;
		// struck by her combos as it holds her inside itself.
		{"ooze", {{Ooze, 0, 250.0f}}, {{1500, {}}}, "7d27e6eb2b1f213f"},
		{"oozesplash", {{Ooze, FOoze::Splashed, 250.0f}}, {{1200, {}}}, "36c0fefc5c535385"},
		{"oozestruck", {{Ooze, 0, 150.0f}},
			Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{600, {}}}}),
			"7d5a249181be4279"},
		{"oozebehind", {{Ooze, 0, -200.0f}}, {{1500, {}}}, "933de444ecc00423"},
		// The gargoyle, readied as a statue: near, it wakes at once and breathes fireballs, tackles and rolls round
		// through the stage's depth; far, it waits as stone until she walks up; behind her.
		{"gargoyle", {{Gargoyle, 0, 150.0f}}, {{2000, {}}}, "1e54d5b8ca24f9c8"},
		{"gargoylefar", {{Gargoyle, 0, 500.0f}}, {{60, {}}, {50, {Right}}, {1800, {}}}, "b6949279a88f4d7d"},
		{"gargoylebehind", {{Gargoyle, 0, -150.0f}}, {{2000, {}}}, "450c651e02b20494"},
		// Struck by her combos as it rolls round, on the ground and from the air: felled mid-turn.
		{"gargoylestruck", {{Gargoyle, 0, 150.0f}},
			Joined({Holds{{140, {}}}, Combo(), Holds{{30, {}}}, Combo(), Holds{{30, {}}}, Combo(), Holds{{560, {}}}}),
			"860610c443b844c7"},
		{"gargoyleair", {{Gargoyle, 0, 150.0f}},
			Joined({Holds{{290, {}}}, AirCombo(), Holds{{10, {}}}, AirCombo(), Holds{{10, {}}}, AirCombo(),
				Holds{{560, {}}}}),
			"4d0ffddb82f974d0"},
		// The unicorn knight: by the stage's level its part (the full one from the third level, the third level's, the
		// first two's), at the middle of its ranges, close, far and behind her; the tutorial's; struck by her combos.
		{"unicorn", {{UnicornKnight, 0, 300.0f}}, {{1500, {}}}, "41e52b35ac045224", ~std::size_t{0}, 3},
		{"unicornclose", {{UnicornKnight, 0, 120.0f}}, {{1500, {}}}, "e255ea2d5ed0b3d8", ~std::size_t{0}, 3},
		{"unicornfar", {{UnicornKnight, 0, 800.0f}}, {{1500, {}}}, "aeb3b95b9265df1e", ~std::size_t{0}, 3},
		{"unicornbehind", {{UnicornKnight, 0, -200.0f}}, {{1500, {}}}, "e02b516b98fb8954", ~std::size_t{0}, 3},
		{"unicornmiddle", {{UnicornKnight, 0, 300.0f}}, {{1500, {}}}, "4811d78e8b9022c9", ~std::size_t{0}, 2},
		{"unicornfirst", {{UnicornKnight, 0, 300.0f}}, {{1500, {}}}, "674ebbb755d27e27", ~std::size_t{0}, 0},
		{"unicorntutorial", {{UnicornKnight, FUnicornKnight::Tutorial, 300.0f}}, {{1500, {}}}, "8bb6e69722224a72",
			~std::size_t{0}, 0},
		{"unicornstruck", {{UnicornKnight, 0, 150.0f}},
			Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{600, {}}}}),
			"975bc053cdd8af76", ~std::size_t{0}, 3},
		// The axe knight: at the middle of its ranges, close, far and behind her; struck by her combos.
		{"axeknight", {{AxeKnight, 0, 450.0f}}, {{1500, {}}}, "9668ee28d5879b79"},
		{"axeknightclose", {{AxeKnight, 0, 150.0f}}, {{1500, {}}}, "930e7c9cce91d114"},
		// Close for long enough that its item's wait runs out and it takes one up.
		{"axeknightitem", {{AxeKnight, 0, 150.0f}}, {{2600, {}}}, "cd2f1661ee16ee4c"},
		{"axeknightfar", {{AxeKnight, 0, 900.0f}}, {{1500, {}}}, "d7b915d44c2c1fb6"},
		{"axeknightbehind", {{AxeKnight, 0, -300.0f}}, {{1500, {}}}, "84818180516ecaf1"},
		{"axeknightstruck", {{AxeKnight, 0, 200.0f}},
			Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{600, {}}}}),
			"e2f1df8f92f3d1d5"},
		// The same as the first on a stage with a character lane: its hip press rises out of the view, waits and drops.
		LaneScript("axeknightlane", {{AxeKnight, 0, 450.0f}}, {{1500, {}}}, "895d3ccc8701c891"),
		// The manticore on a stage with a character lane (it starts facing away from her): ahead of her at the middle of
		// its ranges, close (at its tail's reach) and far; behind her; worn to under half its hit points; struck by her
		// combos.
		LaneScript("manticore", {{Manticore, 0, 450.0f}}, {{1500, {}}}, "82177220b873dab9"),
		LaneScript("manticoreclose", {{Manticore, 0, 150.0f}}, {{1500, {}}}, "5e87334b39d3f8e6"),
		LaneScript("manticorefar", {{Manticore, 0, 900.0f}}, {{1500, {}}}, "5a4ea915d62719d9"),
		LaneScript("manticorebehind", {{Manticore, 0, -220.0f}}, {{1500, {}}}, "6a2b6b77bb91a089"),
		LaneScript("manticorepoison", {{Manticore, 0, 300.0f, 0, 60}}, {{1500, {}}}, "8025e2a9096a5e59"),
		// As a middle boss, struck by six of her combos: its gauge's bars break, its reserve run down.
		MiddleBossScript("manticoregauge", {{Manticore, 0, 200.0f}},
			Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(),
				Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Holds{{560, {}}}}),
			"27a32384584f2f17"),
		// The berserker, a middle boss: at the middle of its ranges, close, far and behind her; struck by her combos.
		MiddleBossScript("berserker", {{Berserker, 0, 450.0f}}, {{1500, {}}}, "5dccc174b21cb69f"),
		MiddleBossScript("berserkerclose", {{Berserker, 0, 120.0f}}, {{1500, {}}}, "0861703f565a543d"),
		MiddleBossScript("berserkerfar", {{Berserker, 0, 900.0f}}, {{1500, {}}}, "ec95eb1c1639831e"),
		MiddleBossScript("berserkerbehind", {{Berserker, 0, -200.0f}}, {{1500, {}}}, "642263f1cf52ab22"),
		MiddleBossScript("berserkerstruck", {{Berserker, 0, 150.0f}},
			Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(),
				Holds{{40, {}}}, Holds{{900, {}}}}),
			"87327e5938d69ee3"),
		// The bugbear, a middle boss: at the middle of its ranges, close, far and behind her; struck by her combos.
		MiddleBossScript("bugbear", {{Bugbear, 0, 450.0f}}, {{1500, {}}}, "24a19613666f2293"),
		MiddleBossScript("bugbearclose", {{Bugbear, 0, 120.0f}}, {{1500, {}}}, "863e1ae6672bb6ad"),
		MiddleBossScript("bugbearfar", {{Bugbear, 0, 1000.0f}}, {{1500, {}}}, "2b531c74f1d7a2cc"),
		MiddleBossScript("bugbearbehind", {{Bugbear, 0, -200.0f}}, {{1500, {}}}, "f42399fe7ec09800"),
		MiddleBossScript("bugbearstruck", {{Bugbear, 0, 150.0f}},
			Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(),
				Holds{{40, {}}}, Holds{{900, {}}}}),
			"2304141b043b3ddb"),
		// The wraith, a middle boss: at the middle of its ranges, close, far and behind her; struck by her combos. The
		// boss rush's pair, each idling the longer for the other and minding the other's slashes.
		MiddleBossScript("wraith", {{Wraith, 0, 450.0f}}, {{1500, {}}}, "ac30e1397035636c"),
		MiddleBossScript("wraithclose", {{Wraith, 0, 120.0f}}, {{1500, {}}}, "57905fcb6987e663"),
		MiddleBossScript("wraithfar", {{Wraith, 0, 1000.0f}}, {{1500, {}}}, "fadeee9f5995033e"),
		MiddleBossScript("wraithbehind", {{Wraith, 0, -200.0f}}, {{1500, {}}}, "1d021b3e6408e4c6"),
		MiddleBossScript("wraithstruck", {{Wraith, 0, 150.0f}},
			Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(),
				Holds{{40, {}}}, Holds{{900, {}}}}),
			"dfc3a013235ea882"),
		// On Hard, kept from falling, struck by her combos as it guards: its counter.
		OnDifficulty(EDifficulty::Hard, MiddleBossScript("wraithcounter", {{Wraith, 0, 160.0f, 0, 3000}},
			Joined({Holds{{10, {}}}, Combos(3)}), "356404d0ffcd0d86")),
		WraithPair(),
		// The alraune, a middle boss: at the middle of its ranges, close, far and behind her; struck by her combos. Worn
		// to a few hit points (not a middle boss), close (held to the frame a mandragora comes up beside her: it takes a
		// step of gravity there on the oracle), further and far: it calls grizzlies in and sows mandragoras, which eat
		// them; it rains spores, looses hearts. Its child alone; a bulb growing large and then into a child; a
		// mandragora coming up beside three grizzlies, eating them and turning into a bulb.
		MiddleBossScript("alraune", {{Alraune, 0, 450.0f}}, {{1500, {}}}, "bd457bf9c66d11ca"),
		MiddleBossScript("alrauneclose", {{Alraune, 0, 150.0f}}, {{1500, {}}}, "f088fb733c356aad"),
		MiddleBossScript("alraunefar", {{Alraune, 0, 1000.0f}}, {{1500, {}}}, "bd29e477f0f6598e"),
		MiddleBossScript("alraunebehind", {{Alraune, 0, -250.0f}}, {{1500, {}}}, "94d988f736136d93"),
		MiddleBossScript("alraunestruck", {{Alraune, 0, 150.0f}},
			Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(),
				Holds{{40, {}}}, Holds{{900, {}}}}),
			"12a0333aca5741f9"),
		LaneScript("alraunelow", {{Alraune, 0, 150.0f, 0, 60}}, {{2000, {}}}, "c9b22eeb80c065ca"),
		LaneScript("alraunespores", {{Alraune, 0, 800.0f, 0, 60}}, {{2000, {}}}, "f2a3f5160c518d77"),
		LaneScript("alraunelowfar", {{Alraune, 0, 1000.0f, 0, 60}}, {{2000, {}}}, "6dd35290868e009f"),
		LaneScript("alraunechild", {{AlrauneChild, 0, 300.0f}}, {{1500, {}}}, "27f6ba6411b163a9"),
		LaneScript("alraunebulb", {{AlrauneBulb, 0, 300.0f}}, {{2000, {}}}, "f2e85fa20bd75f5b"),
		LaneScript("mandragora", {{AlrauneMandragora, 0, 250.0f}, {Grizzly, 0, 450.0f}, {Grizzly, 0, 550.0f},
			{Grizzly, 0, 650.0f}}, {{2000, {}}}, "aff583f1061330ee"),
		// The frost giant, a middle boss with three caged trolls on its back: at the middle of its ranges, close, far
		// and behind her (the close one held to the frame an icicle meets a floor of its own in the port alone: open);
		// struck by her combos.
		MiddleBossScript("frostgiant", {{FrostGiant, 0, 450.0f}}, {{1500, {}}}, "301e93d2e7027edb"),
		MiddleBossScript("frostgiantclose", {{FrostGiant, 0, 150.0f}}, {{1500, {}}}, "ca66aea610f33e35"),
		MiddleBossScript("frostgiantfar", {{FrostGiant, 0, 1000.0f}}, {{1500, {}}}, "e610b5fbea652523"),
		MiddleBossScript("frostgiantbehind", {{FrostGiant, 0, -250.0f}}, {{1500, {}}}, "40c699339330d667"),
		MiddleBossScript("frostgiantstruck", {{FrostGiant, 0, 150.0f}},
			Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(),
				Holds{{40, {}}}, Holds{{900, {}}}}),
			"b7888a3ec88d7814"),
		// The vulcan, a middle boss: at the middle of its ranges, close, far and behind her; struck by her combos.
		MiddleBossScript("vulcan", {{Vulcan, 0, 450.0f}}, {{1500, {}}}, "02a119aaa8c2a61c"),
		MiddleBossScript("vulcanclose", {{Vulcan, 0, 150.0f}}, {{1500, {}}}, "2b2214640ac9b510"),
		MiddleBossScript("vulcanfar", {{Vulcan, 0, 1000.0f}}, {{1500, {}}}, "ddc46da581067e16"),
		MiddleBossScript("vulcanbehind", {{Vulcan, 0, -250.0f}}, {{1500, {}}}, "7f746d9e60882c7a"),
		MiddleBossScript("vulcanstruck", {{Vulcan, 0, 150.0f}},
			Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(),
				Holds{{40, {}}}, Holds{{900, {}}}}),
			"74f360f332d93a33"),
		// The vulcan worn below half its hit points and alone (not a middle boss, whose share is its gauge's): it calls
		// its salamanders, who run in from the view's edges.
		LaneScript("vulcanworn", {{Vulcan, 0, 450.0f, 0, 50}}, {{1500, {}}}, "7e4b3d4a608993a7"),
		LaneScript("vulcanwornclose", {{Vulcan, 0, 150.0f, 0, 50}}, {{1500, {}}}, "17ac598f06e0f5fd"),
		// The phoenix rider, a middle boss: at the middle of its ranges, close, far and behind her; struck by her combos.
		MiddleBossScript("phoenixrider", {{PhoenixRider, 0, 450.0f}}, {{1500, {}}}, "8add7013242b923e"),
		MiddleBossScript("phoenixriderclose", {{PhoenixRider, 0, 150.0f}}, {{1500, {}}}, "c80bc4321e72eba0"),
		MiddleBossScript("phoenixriderfar", {{PhoenixRider, 0, 1000.0f}}, {{1500, {}}}, "55eb0cad3775f86d"),
		MiddleBossScript("phoenixriderbehind", {{PhoenixRider, 0, -250.0f}}, {{1500, {}}}, "35a1846e0d92cb2f"),
		MiddleBossScript("phoenixriderstruck", {{PhoenixRider, 0, 150.0f}},
			Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(),
				Holds{{40, {}}}, Holds{{900, {}}}}),
			"dffea948ed89fc11"),
		// Nearer still, its elementals and rolling fire; a little further, its wing.
		MiddleBossScript("phoenixriderelementals", {{PhoenixRider, 0, 100.0f}}, {{1500, {}}}, "f5fe70f7c5bb8448"),
		MiddleBossScript("phoenixriderwing", {{PhoenixRider, 0, 200.0f}}, {{1500, {}}}, "23c321e1cc77dc9c"),
		// She at a high level, standing through its blows long enough for its timed abilities: its volcanic swing (its
		// wait 1800 frames) and its phoenix (3600).
		[]
		{
			FScript Script = MiddleBossScript("phoenixriderphoenix", {{PhoenixRider, 0, 450.0f}}, {{4400, {}}},
				"874ec040535c5c6b");
			Script.StartLevel = 50;
			return Script;
		}(),
		// Longer still: its phoenix's time runs out, it bursts out of the ground and lands.
		[]
		{
			FScript Script = MiddleBossScript("phoenixriderlanding", {{PhoenixRider, 0, 450.0f}}, {{5000, {}}},
				"5fcec1ad5487872e");
			Script.StartLevel = 50;
			return Script;
		}(),
		// On Hard, struck by her combos as it guards: its counter.
		OnDifficulty(EDifficulty::Hard, MiddleBossScript("phoenixridercounter", {{PhoenixRider, 0, 120.0f}},
			Joined({Holds{{30, {}}}, Combos(2)}), "9396286367dc1bfa")),
		// The unicorn knight as a middle boss, struck by her combos until a bar of its gauge breaks: its next scripted
		// mode summons two hunters and two knights, who walk in from beyond the view's edges.
		MiddleBossScript("unicorngauge", {{UnicornKnight, 0, 150.0f}},
			Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(),
				Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Holds{{1100, {}}}}),
			"b9ede07b32a6e24e"),
		LaneScript("manticorestruck", {{Manticore, 0, 200.0f}},
			Joined({Holds{{100, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{40, {}}}, Combo(), Holds{{600, {}}}}),
			"7d59768f1e9cc4ae"),
		{"troll", {{Troll, 0, -300.0f}}, {{1500, {}}}, "d7e6664fd118374f"},
		{"trollclose", {{Troll, 0, -80.0f}}, {{1500, {}}}, "a4ece77eb3dc8a05"},
		{"trollfar", {{Troll, 0, -700.0f}}, {{1500, {}}}, "c3f221202ea4923c"},
		{"trollmiddle", {{Troll, 0, -500.0f}}, {{1500, {}}}, "c86d0d1789d9cb4e"},
		{"trollbehind", {{Troll, 0, 300.0f}}, {{1500, {}}}, "6e3270a0c0a3606f"},
		{"trollguard", {{Troll, 0, 300.0f}}, {{4, {}}, {19, {Square, Guard}}, {1477, {Square, Guard, Charge}}}, "f11742c7690de843"},
		[]
		{
			std::vector<FHold> Holds = Combo();
			Holds.push_back({300, {}});
			return FScript{"trollcombo", {{Troll, 0, 70.0f, 10}}, Holds, "3647a3fcd081aa46"};
		}(),
		[]
		{
			std::vector<FHold> Holds = {{4, {}}};
			for (int32 Round = 0; Round < 23; ++Round)
			{
				Holds.insert(Holds.end(), {{2, Attack}, {1, {Tap}}, {30, {}}});
			}
			return FScript{"trollswat", {{Troll, 0, 580.0f}}, Holds, "d051b0c949b5d3e8"};
		}(),
		[]
		{
			std::vector<FHold> Holds = {{4, {}}};
			for (int32 Round = 0; Round < 16; ++Round)
			{
				Holds.insert(Holds.end(), {{6, {Cross, Jump}}, {8, {}}, {6, {Cross, Jump}}, {60, {}}});
			}
			return FScript{"trollhigh", {{Troll, 0, -300.0f}}, Holds, "3a10b03ec527b32c"};
		}(),
		[]
		{
			std::vector<FHold> Holds = {{4, {}}};
			for (int32 Round = 0; Round < 40; ++Round)
			{
				Holds.insert(Holds.end(), {{6, {Cross, Jump}}, {8, {}}, {6, {Cross, Jump}}, {60, {}}});
			}
			return FScript{"trollhop", {{Troll, 0, 40.0f}}, Holds, "43cb51bb6cc54036"};
		}(),
		// A bee behind her at its middle range, close, beyond its long range and ahead of her; one of the tenth level
		// struck by her combo; one she guards against. A hive behind her and ahead of her, sending out its bees. A bee
		// hanging above her; one of the fortieth level struck by her combo (it recovers in the air); a hive hung low
		// enough for her combo to strike.
		{"bee", {{Bee, 0, -300.0f}}, {{900, {}}}, "4b83a678b57b715b"},
		{"beeclose", {{Bee, 0, -120.0f}}, {{900, {}}}, "4d0e103a63cd65e1"},
		{"beefar", {{Bee, 0, -600.0f}}, {{900, {}}}, "5c4d48b35860d690"},
		{"beeahead", {{Bee, 0, 200.0f}}, {{900, {}}}, "5d61c53caabd9ca6"},
		[]
		{
			std::vector<FHold> Holds = Combo();
			Holds.push_back({300, {}});
			return FScript{"beecombo", {{Bee, 0, 70.0f, 10}}, Holds, "6294aad5388c1ebf"};
		}(),
		{"beeguard", {{Bee, 0, 150.0f}}, {{4, {}}, {19, {Square, Guard}}, {877, {Square, Guard, Charge}}},
			"d28eef0b70ef1e69"},
		{"beehive", {{Beehive, 0, -200.0f}}, {{1500, {}}}, "98f34a9fddb6de5d"},
		{"beehiveahead", {{Beehive, 0, 300.0f}}, {{1500, {}}}, "a95a1fb62266562d"},
		{"beehigh", {{Bee, 0, -150.0f, 0, -1, -300.0f}}, {{900, {}}}, "fb64fd989962f2ef"},
		[]
		{
			std::vector<FHold> Holds = Combo();
			Holds.push_back({60, {}});
			return FScript{"beestruck", {{Bee, 0, 70.0f, 40}}, Holds, "b7d09889c07c0c04"};
		}(),
		[]
		{
			std::vector<FHold> Holds = Combo();
			Holds.push_back({900, {}});
			return FScript{"beehivestruck", {{Beehive, 0, 70.0f, 10, -1, -150.0f}}, Holds, "68a8a02aa3dd65e1"};
		}(),
		{"valkyrie", {{Valkyrie, 0, 300.0f}}, {{480, {}}}, "2cfab8975f955a96"},
		{"valkyrieclose", {{Valkyrie, 0, 120.0f}}, {{480, {}}}, "e80acb1ebba628f0"},
		{"valkyriefar", {{Valkyrie, 0, 800.0f}}, {{480, {}}}, "252ba49491008b3d"},
		[]
		{
			std::vector<FHold> Holds = Combo();
			Holds.push_back({160, {}});
			return FScript{"valkyriecombo", {{Valkyrie, 0, 70.0f, 10}}, Holds, "f15cd64fa263fea3"};
		}(),
		{"valkyrieleader", {{Valkyrie, 1, 300.0f}}, {{480, {}}}, "f5ab2823718bacee"},
		{"valkyrieleaderclose", {{Valkyrie, 1, 120.0f}}, {{480, {}}}, "875cce78c78427a3"},
		[]
		{
			// Its leader while she jumps twice again and again above it: its rising and jumping slashes.
			std::vector<FHold> Holds = {{4, {}}};
			for (int32 Round = 0; Round < 7; ++Round)
			{
				Holds.insert(Holds.end(), {{6, {Cross, Jump}}, {8, {}}, {6, {Cross, Jump}}, {60, {}}});
			}
			return FScript{"valkyrieleaderhigh", {{Valkyrie, 1, 350.0f}}, Holds, "2bee0d45e40037f4"};
		}(),
		// On Hard, struck by her combos as they guard: the valkyrie's counter and her leader's.
		OnDifficulty(EDifficulty::Hard, {"valkyriecounter", {{Valkyrie, 0, 250.0f}}, Joined({Holds{{90, {}}}, Combos(2)}),
			"810d07ae7f77b5da"}),
		OnDifficulty(EDifficulty::Hard, {"valkyrieleadercounter", {{Valkyrie, 1, 250.0f}},
			Joined({Holds{{10, {}}, {20, {Right}}}, Combos(6)}), "60741e9ff1996052"}),
		{"burn", {{Elemental, 0, 300.0f}}, {{300, {}}, {90, {Right}}, {210, {}}}, "84feaf1c3e04fa98"},
		// How each bad state shows, on her and on a knight at once, to its end: the flames and their smoke; her rime, ended
		// early, and his solid ice, which gives way to rime; the stars; the poison; the bonds, hers struggled out of; and the
		// phoenix rider's own stars.
		Suffering("burnlooks", EffectKind::Burn, 60, 60, {{130, {}}}, "5cdd44950fe810da", Knight),
		Suffering("freezelooks", EffectKind::Freeze, 8, 102, {{60, {}}}, "e0ebd5f3dbcb3e3a", Knight),
		Suffering("stunlooks", EffectKind::Stun, 30, 30, {{130, {}}}, "702d1f553773983e", Knight),
		Suffering("poisonlooks", EffectKind::Poison, 8, 8, {{100, {}}}, "e548b9221d2d2fe1", Knight),
		Suffering("boundlooks", EffectKind::Bound, 30, 20, {{20, {}}, {1, {static_cast<ELogicalInput>(0)}}, {9, {}},
			{1, {static_cast<ELogicalInput>(0)}}, {39, {}}}, "ad81f5ea7d6e1685", Knight),
		Suffering("riderstunlooks", EffectKind::Stun, 8, 30, {{60, {}}}, "b36cc488c063c556", FPhoenixRider::Type),
		{"freezestruggle", {{Elemental, 2, 300.0f}, {Elemental, 2, 450.0f}, {Elemental, 2, 600.0f}}, FreezeStruggle(),
			"b4453c25e343f6bf"},
		{"recover", {{Knight, 0, 200.0f}, {Knight, 0, 340.0f}, {Knight, 0, -260.0f}}, {{170, {}}, {20, {Jump}},
			{110, {}}}, "0b08057577bc476e"},
		{"absorb", {{Knight, 0, 70.0f}}, AbsorbAfterKill(), "c86c322c9043530c"},
		// Forty phozons about Gwendolyn alone, thirty above her and ten far out of sight; R1 held draws them in.
		{"phozons", {}, {{250, {}}, {120, R1Held}, {80, {}}}, "c78e5b8e63896290", ~std::size_t{0}, 0,
			{{4, -1, 30, {250.0f, -120.0f}}, {6, -1, 10, {1000.0f, -150.0f}}}},
		// A knight whose arrangement gives it a table that always pays: its chest is thrown up, lands, strikes itself
		// open and scatters a coin and three items; she takes the coin by touch and crouches to take the item in reach,
		// and each one's icon hops up, bobs, sparkles and homes on her.
		{"drops", {{Knight, 0, 70.0f}}, TakeDrops(), "03d3f763b0caaa8d", ~std::size_t{0}, 0, {}, {0}, {1, 8, 244}},
		// Ten coins scattered by the two tables of angles, settled, and taken as she runs through them, their icons
		// homing on her as she runs.
		{"coins", {{Knight, 0, 70.0f}}, RunThroughCoins(), "4e2643656d262590", ~std::size_t{0}, 0, {}, {1}, {}},
		// Each character's attacks made again and again, with nobody about: what the ground gives back.
		{"gwendolynagain", {}, MovesAgain(), "9ffabd8a2f386afb"},
		CorneliusScript("corneliusagain", {}, MovesAgain(), "8a8676ad665b5e0a"),
		MercedesScript("mercedesagain", {}, MovesAgain(), "78babb8b9cb49691"),
		OswaldScript("oswaldagain", {}, MovesAgain(), "4471c72b9920294b"),
		VelvetScript("velvetagain", {}, MovesAgain(), "888d9e0c3e88b53c"),
		ByChance("gwendolynchance1", PlayerCharacter::Gwendolyn, 1, "4d08d8e10c5e1869"),
		ByChance("gwendolynchance2", PlayerCharacter::Gwendolyn, 2, "cd667960af257f51"),
		ByChance("corneliuschance1", PlayerCharacter::Cornelius, 1, "ff572286f0029349"),
		ByChance("corneliuschance2", PlayerCharacter::Cornelius, 2, "e3c31683b94cdaf7"),
		ByChance("mercedeschance1", PlayerCharacter::Mercedes, 1, "786f4d45f9b500da"),
		ByChance("mercedeschance2", PlayerCharacter::Mercedes, 2, "47bca816688915a7"),
		ByChance("oswaldchance1", PlayerCharacter::Oswald, 1, "55afa91d2053f2f5"),
		ByChance("oswaldchance2", PlayerCharacter::Oswald, 2, "ef639126cf59d7ba"),
		ByChance("velvetchance1", PlayerCharacter::Velvet, 1, "f362dab44ba18441"),
		ByChance("velvetchance2", PlayerCharacter::Velvet, 2, "c54e692074b29563"),
		// The plain forms: on their way about, by chance, as frogs, and left standing (the dress passes the time in its two
		// ways and breaks off, the others do not).
		PlainFormScript("dressmoves", PlayerCharacter::GwendolynInDress, PlainMoves(10), "de45432847dead58"),
		ByChance("dresschance", PlayerCharacter::GwendolynInDress, 1, "3337462df406dfd0"),
		PlainFormScript("dresscursed", PlayerCharacter::GwendolynInDress, PlainMoves(88), "2342a0d376495618", true),
		PlainFormScript("unarmedmoves", PlayerCharacter::CorneliusUnarmed, PlainMoves(10), "91188ee1b9cc7738"),
		ByChance("unarmedchance", PlayerCharacter::CorneliusUnarmed, 1, "12f12d6c8bfe36e5"),
		PlainFormScript("unarmedcursed", PlayerCharacter::CorneliusUnarmed, PlainMoves(88), "e01f9391d896cc6a", true),
		PlainFormScript("chainlessmoves", PlayerCharacter::VelvetUnarmed, PlainMoves(10), "16f3232d70c78b39"),
		ByChance("chainlesschance", PlayerCharacter::VelvetUnarmed, 1, "23a43262543c5bd2"),
		PlainFormScript("chainlesscursed", PlayerCharacter::VelvetUnarmed, PlainMoves(88), "77aebeb1f8def9ca", true),
		PlainFormScript("dressrests", PlayerCharacter::GwendolynInDress, {{2100, {}}, {40, {Right}}, {700, {}}, {30, {Left}}, {40, {}}},
			"5a18175cb273822e"),
		PlainFormScript("unarmedrests", PlayerCharacter::CorneliusUnarmed, {{760, {}}}, "b6edfd4fa0d9fdf3"),
		PlainFormScript("chainlessrests", PlayerCharacter::VelvetUnarmed, {{760, {}}}, "fe5b22fab1a4b658"),
		// Her rising slash homes on a knight before her (on Normal); her running charge chases one from afar, strikes
		// it, stops the play and shakes the camera; her dive homes on one and jolts the camera as she lands.
		{"risingslash", {{Knight, 0, 150.0f}}, {{4, {}}, {3, {Up}}, {2, {Square, Guard, Up}}, {1, {Tap, Up}}, {2, {Up}},
			{80, {}}}, "4688d45ea110fadb"},
		{"sidecharge", {{Knight, 0, 450.0f}}, {{4, {}}, {14, {Square, Guard, Right}}, {1, {Tap}}, {90, {}}},
			"aa6fb1fdb4fdf85a"},
		{"dive", {{Knight, 0, 120.0f}}, {{4, {}}, {6, {Cross, Jump}}, {10, {}}, {3, CrouchHeld},
			{2, {Square, Guard, DownSquare, Down, DownOnly}}, {1, {Tap, Down, DownOnly}}, {2, CrouchHeld}, {90, {}}},
			"0fee08bcd9ad6fc6"},
		// Her crouching thrust at its third level into a knight: her two after-images follow her and strike it too.
		{"thrust", {{Knight, 0, 300.0f}}, {{4, {}}, {6, CrouchHeld}, {19, {Square, Guard, DownSquare, Down, DownOnly}},
			{91, {Square, Guard, Charge, DownSquare, Down, DownOnly}}, {3, CrouchHeld}, {90, {}}}, "fd4347a41531c2cb"},
		// Her lucky combo: its fourth hit is the critical strike, which holds the stage still as it poses, then
		// strikes with its finish.
		{"critical", {{Knight, 0, 70.0f}}, LuckyCombo(), "3de2fb8dccd177a8", ~std::size_t{0}, 0, {}, {}, {}, 1000.0f},
		// Her guard's counter (its skill learned): the knight's slash guarded, then a direction toward it in the guard's
		// window while square is still held.
		{"counter", {{Knight, 0, 130.0f}}, {{4, {}}, {1, {Up}}, {55, {}}, {19, Attack}, {17, {Square, Guard, Charge}},
			{8, {Square, Guard, Charge, Right}}, {60, {}}}, "70fe5408cfb42b94", ~std::size_t{0}, 0, {}, {}, {}, 0.0f,
			{0x75}},
		// Her glide's dive at a knight ahead: she lands and slides on, trailing strikes along the ground.
		{"glidedive", {{Knight, 0, 260.0f}}, {{4, {}}, {6, {Cross, Jump}}, {8, {}}, {6, {Cross, Jump}}, {6, {}},
			{20, {Cross, Jump}}, {2, {Cross, Jump, Square, Guard}}, {1, {Tap}}, {80, {}}}, "3330a6f12dd502c5"},
		// Her skills from a shortcut, each spending the POW gauge: the lunge that pauses the stage as it gathers; the
		// hovering thrust held a second; the leap that hangs at its top and plunges, shaking the stage; the rising
		// crescent that falls back.
		SkillScript("frange", 300.0f, 1, 110, "4f2d8c20f019c892"),
		SkillScript("needlestrike", 200.0f, 3, 130, "8d5d751c59e1a4ab"),
		SkillScript("titanfall", 300.0f, 4, 140, "b94aa5f61908eee0"),
		SkillScript("crescentrising", 150.0f, 5, 120, "e017925d1717482e"),
		// The lunge again and again: the fourth is refused for want of power, which then waits its time and comes back.
		{"powgauge", {}, PowGaugeHolds(), "11c64cc93452cf25", ~std::size_t{0}, 0, {}, {}, {}, 0.0f, {1}, {{1, ShortcutInput, false}}},
		// The same in an accessory of POW recovery, blessed to recover faster still.
		[]
		{
			FScript Script = DressedScript("equipgauge", {}, PowGaugeHolds(), "7cd12bd5b40ab361", {321},
				{{EffectKind::PowQuicken, 2000, {50.0f, 0.0f, 40.0f}}}, {1});
			Script.Shortcuts = {{1, ShortcutInput, false}};
			return Script;
		}(),
		DodgeScript("a85e73ab87521248"),
		// Her other skills: the high thrust, rising in its strike, which stays with her as she rises; her spells, each
		// paid in phozon points (the ice blitz's homing fan, the ice wave's waves either way, the needle barrage, the
		// burst, the smash, the comet spears falling one after another, the frozen spear held its least hold, the frost
		// over the view as it follows the camera); her blessings (the pain feather's leap and its feathers, the ward under
		// which a fire elemental's touch does not burn her). The barrage, the spear and the frost are held until the
		// knight's reaction to them parts from the original's.
		SkillScript("highthrust", 150.0f, 2, 120, "b9070c3842ab15e5"),
		SpellScript("iceblitz", {{Knight, 0, 400.0f}}, 6, 200, "335b40076cc95248"),
		SpellScript("icewave", {{Knight, 0, 300.0f}}, 7, 160, "e98abafd25419255"),
		SpellScript("needlebarrage", {{Knight, 0, 250.0f}}, 8, 160, "1c5361d0fbdffbaa"),
		SpellScript("burst", {{Knight, 0, 100.0f}}, 9, 150, "29436da346f02c2f"),
		SpellScript("smash", {{Knight, 0, 200.0f}}, 10, 160, "b5a7ac6528f512aa"),
		SpellScript("cometspear", {{Knight, 0, 350.0f}}, 11, 620, "a8146ada4c6e24cc"),
		SpellScript("frozenspear", {{Knight, 0, 400.0f}}, 12, 320, "39e104d02fe1430e"),
		SpellScript("viewfrost", {{Knight, 0, 300.0f}}, 13, 300, "79885e541ceccc30"),
		SpellScript("painfeather", {{Knight, 0, -200.0f}}, 14, 140, "b466669e1024349d"),
		SpellScript("ward", {{FElemental::Type, 0, 300.0f}}, 15, 360, "66e0508f4ed812df"),
		// Cornelius's moves, each into a knight: his ground combo; his air combo; his upper slash and its fall; his
		// rolling slash held on to roll again as it strikes; his leaping slash from a jump, and from late in one, landing;
		// his charged leap and plunge at its third level; his slide; his plunge from a jump; his helicopter spin after a
		// double jump, turned once; his hop off a knight's head; his streak saber, the guard's counter (its ability
		// learned).
		CorneliusScript("corneliuscombo", {{Knight, 0, 70.0f}}, Combo(), "6a9eaccbb78edb5b"),
		CorneliusScript("corneliusair", {{Knight, 0, 90.0f}}, AirCombo(), "87d5619f92bfe9f5"),
		// His air combo's last blow at a goblin his upper slash has thrown: it bounces up off the ground it lands on.
		CorneliusScript("corneliusbounce", {{Goblin, 0, 60.0f}}, UpperAirCombo(), "707a4b2ecef3fbb2"),
		CorneliusScript("corneliusupper", {{Knight, 0, 150.0f}}, {{4, {}}, {3, {Up}}, {2, {Square, Guard, Up}},
			{1, {Tap, Up}}, {2, {Up}}, {110, {}}}, "1c90b0515adec7d7"),
		CorneliusScript("corneliusroll", {{Knight, 0, 160.0f}}, {{4, {}}, {120, {Square, Guard, Right}}, {90, {}}},
			"dcce49b9f04d9cfb"),
		CorneliusScript("corneliusleap", {{Knight, 0, 250.0f}}, {{4, {}}, {6, {Cross, Jump}}, {2, {}},
			{14, {Square, Guard, Right}}, {1, {Tap}}, {70, {}}}, "2baed4b8fdcd853e"),
		CorneliusScript("corneliuslanding", {{Knight, 0, 400.0f}}, {{4, {}}, {6, {Cross, Jump}}, {30, {}},
			{14, {Square, Guard, Right}}, {1, {Tap}}, {70, {}}}, "a34d69290c6cc777"),
		CorneliusScript("corneliuscharge", {{Knight, 0, 300.0f}}, {{4, {}}, {6, CrouchHeld},
			{19, {Square, Guard, DownSquare, Down, DownOnly}}, {91, {Square, Guard, Charge, DownSquare, Down, DownOnly}},
			{3, CrouchHeld}, {160, {}}}, "40e28b46db7ae6a0"),
		// His slide, the dust it raises held with the stage's effects through the strike's hit stop.
		CorneliusScript("corneliusslide", {{Knight, 0, 250.0f}}, {{4, {}}, {6, CrouchHeld},
			{2, {Square, Guard, DownSquare, Down, DownOnly}}, {1, {Tap, Down, DownOnly}}, {2, CrouchHeld}, {50, {}}},
			"6911253512ce5ec6"),
		CorneliusScript("corneliusplunge", {{Knight, 0, 120.0f}}, {{4, {}}, {6, {Cross, Jump}}, {10, {}},
			{3, CrouchHeld}, {2, {Square, Guard, DownSquare, Down, DownOnly}}, {1, {Tap, Down, DownOnly}},
			{2, CrouchHeld}, {70, {}}}, "e747ff28065b59a9"),
		CorneliusScript("corneliusspin", {{Knight, 0, 300.0f}}, {{4, {}}, {6, {Cross, Jump}}, {8, {}},
			{6, {Cross, Jump}}, {6, {}}, {40, {Cross, Jump}}, {3, {Cross, Jump, Left}}, {60, {Cross, Jump}}, {60, {}}},
			"ec96b75439299aa7"),
		CorneliusScript("corneliushop", {{Knight, 0, 20.0f}}, {{4, {}}, {6, {Cross, Jump}}, {4, {}},
			{120, {Cross, Jump, Down, DownOnly}}, {60, {}}}, "67fafcd0e429fc4d"),
		// The hop asked out of a jump's rise: jump held on, down added as he rises.
		CorneliusScript("corneliusjumphop", {{Knight, 0, 20.0f}}, {{4, {}}, {8, {Cross, Jump}},
			{20, {Cross, Jump, Down, DownOnly}}, {80, {}}}, "944dc1b870aa6a7c"),
		CorneliusScript("corneliuscounter", {{Knight, 0, 130.0f}}, {{4, {}}, {1, {Up}}, {55, {}}, {19, Attack},
			{17, {Square, Guard, Charge}}, {8, {Square, Guard, Charge, Right}}, {60, {}}}, "7bb411eb0ad0ff36", {0x85}),
		// Cornelius's strikes from a shortcut, each at a knight before him, spending the POW gauge: the spiral claw's
		// spinning lunge; the reverse claw's leap to the view's edge and dive back; the spiral fall's leap and plunge; the
		// arc wheel's rolling leap; the streak slash's dash and the cross slashes it leaves; the whirling blade's whirlwind
		// about him.
		CorneliusUseScript("spiralclaw", {{Knight, 0, 250.0f}}, 23, 150, "9cbdf768086a4fc6"),
		CorneliusUseScript("reverseclaw", {{Knight, 0, 300.0f}}, 24, 160, "9cdaee7ef9cd6e8d"),
		CorneliusUseScript("spiralfall", {{Knight, 0, 150.0f}}, 25, 220, "eb2845f2a6643539"),
		CorneliusUseScript("arcwheel", {{Knight, 0, 250.0f}}, 26, 160, "eb82326eee4f8381"),
		CorneliusUseScript("streakslash", {{Knight, 0, 250.0f}}, 27, 140, "37608bd030f95c56"),
		CorneliusUseScript("whirlingblade", {{Knight, 0, 200.0f}}, 28, 220, "2935b8317ddd084d"),
		// His spells and blessings, each paid in phozon points: the spark bolt; the tempest's spinning blade, loosed as it
		// ends; the plasma circle's sparks turning about him; the brave hurl's blade growing along the ground; the mega
		// spark, held its least hold, which crushes the knight's guard; the strike ray, which crushes it too and thrusts
		// him back.
		CorneliusUseScript("sparkbolt", {{Knight, 0, 400.0f}}, 29, 160, "7b5b84b7f965d67c"),
		CorneliusUseScript("tempest", {{Knight, 0, 250.0f}}, 30, 220, "aecba2c9023a2727"),
		CorneliusUseScript("plasmacircle", {{Knight, 0, 300.0f}}, 31, 620, "c4228472097eb3e5"),
		CorneliusUseScript("bravehurl", {{Knight, 0, 400.0f}}, 32, 200, "ef8f34b4aeea9b48"),
		CorneliusUseScript("strikeray", {{Knight, 0, 350.0f}}, 34, 380, "08b7fbc503029b75"),
		CorneliusUseScript("thundercloud", {{Knight, 0, 300.0f}}, 35, 360, "fe11788284ca1b51"),
		CorneliusUseScript("megaspark", {{Knight, 0, 500.0f}}, 33, 340, "a074074fa4ef5abb"),
		// His lightning saber drawn with no one about (he walks faster, square held with a direction teleports him, and
		// it is put away), and drawn as a knight comes (his combo's hits loose spark balls).
		CorneliusSkillScript("lightningsaber", {}, 36, SaberTeleport(), "0589ff0d13184eb8"),
		CorneliusSkillScript("lightningcombo", {{Knight, 0, 600.0f}}, 36, SaberCombo(), "c62ce1a438608c79"),
		// Mercedes's crossbow at a knight coming in: her bolts tapped one by one, each spending the POW gauge, then her
		// reload as she stands, which fills it again; square mashed, her rapid fire spread at random; a walk and a jump.
		MercedesScript("mercedesshot", {{Knight, 0, 400.0f}}, Joined({Holds{{4, {}}}, MercedesTaps(), Holds{{150, {}}}}),
			"ff4240486f74c4e7"),
		MercedesScript("mercedesrapid", {{Knight, 0, 450.0f}}, Combo(), "2af5affa70a3fe49"),
		// Her bolts under a meal's blessing, which goes with the first of them; and with her ability learned that has them
		// stagger more off a full gauge.
		[]
		{
			FScript Script = MercedesScript("mealshot", {{Knight, 0, 400.0f}}, Joined({Holds{{4, {}}}, MercedesTaps(),
				Holds{{150, {}}}}), "3936c7a80d50db4e");
			Script.Effects = {{EffectKind::MealStrike, 1200, {50.0f, 0.0f, 0.0f}}};
			return Script;
		}(),
		[]
		{
			FScript Script = MercedesScript("fullgaugeshot", {{Knight, 0, 400.0f}}, Joined({Holds{{4, {}}},
				MercedesTaps(), Holds{{150, {}}}}), "90223ff32f47421b");
			Script.Skills = {0x95};
			return Script;
		}(),
		MercedesScript("mercedeswalk", {}, {{4, {}}, {40, {Right}}, {10, {}}, {12, {Jump, Cross}}, {60, {}},
			{20, {Left}}, {60, {}}}, "88b1819a9762daf3"),
		// Her flight from a double jump: hovering, flown about in the eight ways, her dash in the air, landing; her bolts
		// loosed in flight; her boost along the way she flies.
		MercedesScript("mercedesfly", {}, Joined({MercedesFlight(), Holds{{30, {}}, {30, {Right}}, {20, {Right, Up}},
			{20, {Up}}, {20, {Left, Down}}, {10, {}}, {2, {Dash, Absorb}}, {1, {DashTap}}, {40, {}}, {6, {Cross, Jump}},
			{90, {}}}}), "4c809f2dd76c0a81"),
		MercedesScript("mercedesairshot", {{Knight, 0, 450.0f}}, Joined({MercedesFlight(), Holds{{10, {}}},
			MercedesTaps(), Holds{{20, {Right}}}, Slice(Combo(), 1, 11), Holds{{120, {}}}}), "24578d33d8cc6aae"),
		MercedesScript("mercedesboost", {{Knight, 0, 650.0f}}, Joined({MercedesFlight(), Holds{{6, {Right}},
			{16, {Square, Guard, Right}}, {1, {Tap, Right}}, {20, {Right}}, {3, {Right, Square, Guard}}, {20, {Right}},
			{60, {}}}}), "08e3cb55ba2d98df"),
		// Her charged shot from a crouch: its first level's crawler along the floor, its second's four homing bolts; her
		// slide and her dash on the ground.
		MercedesScript("mercedescrawler", {{Knight, 0, 450.0f}}, {{4, {}}, {6, CrouchHeld},
			{19, {Square, Guard, DownSquare, Down, DownOnly}}, {6, {Square, Guard, Charge, DownSquare, Down, DownOnly}},
			{3, CrouchHeld}, {120, {}}}, "bcc1979988b8b8de"),
		MercedesScript("mercedescharge", {{Knight, 0, 450.0f}}, {{4, {}}, {6, CrouchHeld},
			{19, {Square, Guard, DownSquare, Down, DownOnly}}, {91, {Square, Guard, Charge, DownSquare, Down, DownOnly}},
			{3, CrouchHeld}, {140, {}}}, "d33842f610f449d4"),
		MercedesScript("mercedesslide", {{Knight, 0, 450.0f}}, {{4, {}}, {6, CrouchHeld},
			{2, {Square, Guard, DownSquare, Down, DownOnly}}, {1, {Tap, Down, DownOnly}}, {2, CrouchHeld}, {50, {}},
			{2, {Dash, Absorb}}, {1, {DashTap}}, {60, {}}}, "b5af11bba2c40dfb"),
		// Her strikes, each paid in POW: the slip slide's bolts as she slides; the lunarside shot's as she flips back;
		// her crossbow's energy shot, round shot, hunter shot and flash shot, each from her gathered aim.
		MercedesUseScript("slipslide", {{Knight, 0, 300.0f}}, 45, 140, {}, "fe18671f9089aa9b"),
		MercedesUseScript("moonsault", {{Knight, 0, 300.0f}}, 46, 160, {}, "374a775e202ee6ba"),
		MercedesUseScript("abilityshot", {{Knight, 0, 400.0f}}, 47, 150, {}, "ead094473331c198"),
		MercedesUseScript("roundshot", {{Knight, 0, 400.0f}}, 49, 150, {}, "60879f328cdf8da7"),
		MercedesUseScript("homingshot", {{Knight, 0, 500.0f}}, 51, 220, {}, "438dac0935b7cef3"),
		MercedesUseScript("flashshot", {{Knight, 0, 400.0f}}, 52, 200, {}, "12599b4dc39392c6"),
		// Her spells, paid in phozon points: the phozon burst she gathers; the spread shot swept down from above; earth
		// roar's charge along the floor and its shockwaves; burst rain's sprinkler that rains bolts where it stops.
		MercedesUseScript("phozonburst", {{Knight, 0, 300.0f}}, 48, 160, {}, "d914c38f2c887d64"),
		MercedesUseScript("rotateshot", {{Knight, 0, 400.0f}}, 50, 260, {}, "d894b26ee4a8fe79"),
		MercedesUseScript("earthroar", {{Knight, 0, 400.0f}}, 53, 260, {}, "48c6aa73c57f2d25"),
		MercedesUseScript("sprinkler", {{Knight, 0, 400.0f}}, 54, 460, {}, "8bc500906fbf70d4"),
		// Her blessings: unlimited ammo, then her bolts tapped under it; the mandragora march with no mandragora about
		// (its shots fall) and with the five; the banshee's pod and the pixie's, each answering her bolts; three spirits that follow her
		// and loose bolts beside hers.
		MercedesUseScript("freeshots", {{Knight, 0, 450.0f}}, 55, 100, Joined({MercedesTaps(), Holds{{60, {}}}}),
			"a3c9ddda98994ec3"),
		[]
		{
			// The same with her POW drained to 100: her taps are refused under the blessing until it passes 200.
			FScript Script = MercedesUseScript("freeshotslow", {{Knight, 0, 450.0f}}, 55, 100,
				Joined({MercedesTaps(), Holds{{60, {}}}}), "a108d9082fc935de");
			Script.StartPower = 100.0f;
			return Script;
		}(),
		MercedesUseScript("mandragoramarch", {{Knight, 0, 400.0f}}, 56, 220, {}, "dde43dc4be900a56"),
		[]
		{
			// The march with the five mandragoras about her, in the ground: each marches on the knights as its shot lands.
			FScript Script = MercedesUseScript("mandragorasmarch", {{Knight, 0, 400.0f}, {Knight, 0, 600.0f}}, 56, 1100, {},
				"913fc6531e3b795e");
			for (int32 Variant = 0; const float X : {150.0f, 250.0f, -150.0f, -250.0f, 330.0f})
			{
				Script.Arranged.push_back({FMandragora::Type, Variant++, 1, 0, 0, {{X, 0.0f}}});
			}
			return Script;
		}(),
		MercedesUseScript("boundpod", {{Knight, 0, 450.0f}}, 57, 80, Joined({MercedesTaps(), Holds{{80, {}}}}),
			"0a246f97d692c17a"),
		MercedesUseScript("mortarpod", {{Knight, 0, 450.0f}}, 58, 80, Joined({MercedesTaps(), Holds{{80, {}}}}),
			"cff83775c1e0ced5"),
		MercedesUseScript("accompany", {{Knight, 0, 450.0f}}, 59, 80,
			Joined({Holds{{40, {Right}}}, MercedesTaps(), Holds{{60, {}}}}), "88e6c9f9614a63a8"),
		// Oswald: a walk and a jump at his speeds; his ground combo into a knight close by, each strike filling his
		// berserk's power; his air combo; his up attack; his side attack, the knife thrown ahead and followed; his
		// dive; his warp from a double jump; his charged slash, which seizes the knight, draws on it and throws it off;
		// struck as he stands, the wound filling the power.
		OswaldScript("oswaldwalk", {}, {{4, {}}, {40, {Right}}, {10, {}}, {12, {Jump, Cross}}, {60, {}}, {20, {Left}},
			{60, {}}}, "403a84d02c61bfa4"),
		OswaldScript("oswaldcombo", {{Knight, 0, 70.0f}}, Combo(), "0d77de1686f737bd"),
		OswaldScript("oswaldair", {{Knight, 0, 150.0f}}, Joined({AirCombo(), Holds{{60, {}}}}), "e6a93ac48c461407"),
		OswaldScript("oswaldupper", {{Knight, 0, 120.0f}}, Joined({UpAttack(), Holds{{40, {}}}}), "9124497e2fec512c"),
		OswaldScript("oswaldside", {{Knight, 0, 350.0f}}, Joined({SideAttack(), Holds{{60, {}}}}), "08f020a633f1ebe4"),
		OswaldScript("oswalddive", {{Knight, 0, 150.0f}}, Joined({AirDown(), Holds{{40, {}}}}), "3177f26e7db99516"),
		OswaldScript("oswaldwarp", {}, Joined({GlideHolds(), Holds{{60, {}}}}), "0c33aa1dc36285c5"),
		OswaldScript("oswaldcharge", {{Knight, 0, 200.0f}}, Joined({ThirdCharge(), Holds{{300, {}}}}),
			"a4f91c968ff68880"),
		OswaldScript("oswaldstruck", {{Knight, 0, 130.0f}}, {{4, {}}, {1, {Up}}, {140, {}}}, "30c96ca42495b9ce"),
		// His berserk called with its power full: its rise, its faster walk, its combo into a knight, its drain, and
		// called again to end it; in berserk his air combo, up attack, side attack's dash, dive and charged slash's
		// homing dash; called with its power short, it rises and fails.
		OswaldScript("oswaldberserk", {{Knight, 0, 400.0f}}, Joined({CallBerserk(), Holds{{12, {Right}}},
			Slice(Combo(), 1, Combo().size() - 1), Holds{{30, {}}, {20, {Berserk}}, {60, {}}}}), "6b8eeb98adf6b78e",
			100.0f),
		OswaldScript("oswaldberserkair", {{Knight, 0, 150.0f}}, Joined({CallBerserk(),
			Slice(AirCombo(), 1, AirCombo().size() - 1), Holds{{60, {}}}}), "82052a75a16f3510", 100.0f),
		OswaldScript("oswaldberserkupper", {{Knight, 0, 120.0f}}, Joined({CallBerserk(), Slice(UpAttack(), 1, 5),
			Holds{{40, {}}}}), "4b6924b087e604bc", 100.0f),
		OswaldScript("oswaldberserkside", {{Knight, 0, 450.0f}}, Joined({CallBerserk(), Slice(SideAttack(), 1, 3),
			Holds{{60, {}}}}), "00b37927d8f5b53d", 100.0f),
		OswaldScript("oswaldberserkdive", {{Knight, 0, 150.0f}}, Joined({CallBerserk(), Slice(AirDown(), 1, 7),
			Holds{{40, {}}}}), "f109709afe3851ca", 100.0f),
		OswaldScript("oswaldberserkcharge", {{Knight, 0, 300.0f}}, Joined({CallBerserk(), Slice(ThirdCharge(), 1, 4),
			Holds{{120, {}}}}), "2965da4407553259", 100.0f),
		OswaldScript("oswaldberserkshort", {}, Joined({CallBerserk(), Holds{{30, {}}}}), "e83a39b6f5bf5e16", 60.0f),
		// His strikes, each paid in POW: the vertical dive's leap, its dive back and its plunge; the phantom stance,
		// which catches the knight's slash and strikes from behind it, and which with nothing to catch gives up; the
		// rising slash; the evil rush's run, quickening as it goes, and its finishing lunge; the grip, which draws the
		// knight in, seizes it and slams it.
		OswaldUseScript("verticaldive", {{Knight, 0, 250.0f}}, 0x43, 140, "0e7bea038d925ef3"),
		[]
		{
			return OswaldSkillScript("phantomkiller", {{Knight, 0, 130.0f}}, 0x44, {{4, {}}, {1, {Up}},
				{47, {}}, {3, Shortcut}, {200, {}}}, "5eb44c8100774bd9");
		}(),
		OswaldUseScript("phantomkillermiss", {}, 0x44, 160, "2c4ac1c519631759"),
		OswaldUseScript("fatalslash", {{Knight, 0, 200.0f}}, 0x45, 120, "866a12b163478e83"),
		OswaldUseScript("evilrush", {{Knight, 0, 300.0f}}, 0x46, 280, "4ae22b127a7e88ae"),
		OswaldUseScript("crazygrip", {{Knight, 0, 200.0f}}, 0x47, 200, "f2bc842bb5f7b278"),
		// His spells, paid in phozon points: the wave along the floor that erupts under the knight; the rising void,
		// whose pull and pillars draw the knight in; the bound grief's bounds across the floor; the eclipse's shot, which
		// the knight guards, and the burst where it goes; the shade that flies out through the knight and back, its trail
		// behind it; the pulser shades' pair, spiralling; the gouache bane's fires, which the knight walks into.
		OswaldUseScript("oswaldwave", {{Knight, 0, 400.0f}}, 0x48, 200, "19563428917dc662"),
		OswaldUseScript("risingvoid", {{Knight, 0, 450.0f}}, 0x49, 260, "15684e4305ebeb9b"),
		OswaldUseScript("boundgrief", {{Knight, 0, 500.0f}}, 0x4A, 220, "8e2a9406d318bd66"),
		OswaldUseScript("eclipse", {{Knight, 0, 300.0f}}, 0x4B, 200, "ec774dec7c16e64e"),
		// The same with the knight where the burst goes: each strike drains it back to him, filling his berserk.
		OswaldUseScript("eclipsedrain", {{Knight, 0, 560.0f}}, 0x4B, 320, "69076cf8d3f49cf5"),
		OswaldUseScript("oswaldshade", {{Knight, 0, 400.0f}}, 0x4C, 420, "1598b71bd0ef815b"),
		OswaldUseScript("pulsershade", {{Knight, 0, 400.0f}}, 0x4D, 360, "710c45dc1c5d93b7"),
		OswaldUseScript("gouachebane", {{Knight, 0, 500.0f}}, 0x4E, 360, "1cb4a7ea7ff20c43"),
		[]
		{
			// The same in berserk: its gathering's wider pull, and its pillars, which pull and stand as the plain ones do
			// in the original.
			FScript Script = OswaldSkillScript("risingvoidberserk", {{Knight, 0, 450.0f}}, 0x49,
				Joined({CallBerserk(), Holds{{3, Shortcut}, {300, {}}}}), "e34c63bdbe6476e5");
			Script.StartBerserk = 100.0f;
			return Script;
		}(),
		// His blessings: the second berserk, called by the skill and drained by its own measure; the mark, then the
		// knight's slash.
		OswaldUseScript("secondberserk", {{Knight, 0, 600.0f}}, 0x4F, 240, "23b917cc273147fb"),
		OswaldUseScript("oswaldblessing", {{Knight, 0, 130.0f}}, 0x50, 300, "f39e7d3af6338ce4"),
		[]
		{
			// His berserk called with its skill learned (on a shortcut never pressed): the call's flash across the view.
			FScript Script = OswaldScript("oswaldcallflash", {{Knight, 0, 150.0f}},
				Joined({CallBerserk(), Holds{{60, {}}}}), "99dce65965e93a33", 100.0f);
			Script.Skills = {0x56};
			Script.Shortcuts = {{0x56, ShortcutInput, false}};
			return Script;
		}(),
		// His skills in berserk, each as its plain script.
		OswaldBerserkUseScript("verticaldiveberserk", {{Knight, 0, 250.0f}}, 0x43, 140, "30f865fa0df304a2"),
		OswaldBerserkUseScript("phantomkillermissberserk", {}, 0x44, 160, "e6798aa016a07b5c"),
		OswaldBerserkUseScript("fatalslashberserk", {{Knight, 0, 200.0f}}, 0x45, 120, "c7e8e6cd8a4678a3"),
		OswaldBerserkUseScript("evilrushberserk", {{Knight, 0, 300.0f}}, 0x46, 280, "5977d1ed6f382b26"),
		OswaldBerserkUseScript("oswaldwaveberserk", {{Knight, 0, 400.0f}}, 0x48, 200, "036c35780c7bd6d7"),
		OswaldBerserkUseScript("boundgriefberserk", {{Knight, 0, 500.0f}}, 0x4A, 220, "d0f78ad545e138ed"),
		OswaldBerserkUseScript("eclipseberserk", {{Knight, 0, 300.0f}}, 0x4B, 200, "d19e14ebd0a5c63d"),
		OswaldBerserkUseScript("oswaldblessingberserk", {{Knight, 0, 130.0f}}, 0x50, 300, "5a104e51b786dcdf"),
		OswaldBerserkUseScript("crazygripberserk", {{Knight, 0, 200.0f}}, 0x47, 200, "4114cfb507e4bb8f"),
		OswaldBerserkUseScript("oswaldshadeberserk", {{Knight, 0, 400.0f}}, 0x4C, 420, "8728f2356f121df0"),
		OswaldBerserkUseScript("pulsershadeberserk", {{Knight, 0, 400.0f}}, 0x4D, 360, "aae9705a031da8c6"),
		OswaldBerserkUseScript("gouachebaneberserk", {{Knight, 0, 500.0f}}, 0x4E, 360, "b288da29bf23aac5"),
		// Velvet: a walk and a jump at her speeds; her ground combo into a knight close by.
		VelvetScript("velvetwalk", {}, {{4, {}}, {40, {Right}}, {10, {}}, {12, {Jump, Cross}}, {60, {}}, {20, {Left}},
			{60, {}}}, "1615baa7bad37561"),
		VelvetScript("velvetcombo", {{Knight, 0, 70.0f}}, Combo(), "129c9479e49b4a77"),
		// Her air combo, whose finish floats until she lands; her up attack; her side attack's lunge; her dive along
		// the chain she throws down; her chain's pull from a double jump; her charged swing, and at its second level
		// the grand chain's row of links; her evade in the air and on the ground; her crouching slide.
		VelvetScript("velvetair", {{Knight, 0, 150.0f}}, Joined({AirCombo(), Holds{{60, {}}}}), "ff773c127d52f763"),
		VelvetScript("velvetupper", {{Knight, 0, 120.0f}}, Joined({UpAttack(), Holds{{40, {}}}}), "66030685991177bd"),
		VelvetScript("velvetside", {{Knight, 0, 350.0f}}, Joined({SideAttack(), Holds{{60, {}}}}), "872bb821ea7e9d7f"),
		VelvetScript("velvetdive", {{Knight, 0, 150.0f}}, Joined({AirDown(), Holds{{40, {}}}}), "987998ce4b7fab40"),
		// The same under her guard's blessing, which the dive's chains carry: they stagger him more.
		[]
		{
			FScript Script = VelvetScript("guarddive", {{Knight, 0, 150.0f}}, Joined({AirDown(), Holds{{40, {}}}}),
				"a06cf08657941896");
			Script.Effects = {{EffectKind::VelvetGuardStrike, 1200, {900.0f, 0.0f, 0.0f}}};
			return Script;
		}(),
		VelvetScript("velvetpull", {}, Joined({GlideHolds(), Holds{{60, {}}}}), "bdfecc7c8ce82e34"),
		VelvetScript("velvetswing", {{Knight, 0, 200.0f}}, {{4, {}}, {6, CrouchHeld},
			{19, {Square, Guard, DownSquare, Down, DownOnly}}, {6, {Square, Guard, Charge, DownSquare, Down, DownOnly}},
			{3, CrouchHeld}, {80, {}}}, "ee57986aaf79366e"),
		VelvetScript("velvetgrand", {{Knight, 0, 300.0f}}, Joined({ThirdCharge(), Holds{{90, {}}}}), "e3ea927f3f283b80"),
		VelvetScript("velvetevade", {}, {{4, {}}, {6, {Cross, Jump}}, {4, {}}, {2, {Dash, Absorb}}, {1, {DashTap}},
			{50, {}}, {2, {Dash, Absorb}}, {1, {DashTap}}, {50, {}}}, "929fbcb9f290a044"),
		VelvetScript("velvetslide", {{Knight, 0, 300.0f}}, {{4, {}}, {6, CrouchHeld},
			{2, {Square, Guard, DownSquare, Down, DownOnly}}, {1, {Tap, Down, DownOnly}}, {2, CrouchHeld}, {50, {}},
			{30, {}}}, "20d301821db5ebf0"),
		// Her strikes: the raid's leap, whose fall gives her chain's pull its struck form, from the ground and in the air;
		// the drill chain's lunge, on the ground and in the air with up held; the circle chain, on the ground and in the
		// air.
		VelvetUseScript("chainraid", {{Knight, 0, 250.0f}}, 0x59, 150, "2048a1e4b5b59663"),
		VelvetAirScript("chainraidair", {{Knight, 0, 250.0f}}, 0x59, 150, "3bb60c4de4366bb8"),
		VelvetUseScript("drillchain", {{Knight, 0, 200.0f}}, 0x5A, 110, "f260374f19249af6"),
		VelvetSkillScript("drillchainair", {{Knight, 0, 200.0f}}, 0x5A,
			{{4, {}}, {6, {Cross, Jump}}, {4, {}}, {3, Shortcut}, {30, {Up}}, {80, {}}}, "2c08e277f3f6f0fb"),
		// The lasso chain, woven out through a knight and drawn back; the homing chains, a crossing pair through each
		// of two knights, one either side of her.
		VelvetUseScript("lassochain", {{Knight, 0, 400.0f}}, 0x5E, 220, "fee83ec69cfe4fd3"),
		VelvetUseScript("homingchain", {{Knight, 0, 300.0f}, {Knight, 0, -350.0f}}, 0x5F, 200, "63a776012650a5c9"),
		VelvetUseScript("decoy", {{Knight, 0, 250.0f}}, 0x65, 400, "cfa45af9b08b4a51"),
		VelvetUseScript("swingwhip", {{Knight, 0, 160.0f}}, 0x5B, 220, "c2899f03beb6fb45"),
		VelvetUseScript("swingslam", {{Knight, 0, 160.0f}}, 0x5C, 220, "f0acd5c03933425d"),
		// The whip in the air; back held as she holds the knight (the long swing at once); circle held (the knight
		// drawn in).
		VelvetAirScript("swingwhipair", {{Knight, 0, 160.0f}}, 0x5B, 220, "1152bd480169e2ee"),
		VelvetAirScript("swingslamair", {{Knight, 0, 160.0f}}, 0x5C, 220, "4b34f85fbbf76f01"),
		VelvetSkillScript("swingwhipback", {{Knight, 0, 160.0f}}, 0x5B,
			{{4, {}}, {3, Shortcut}, {30, {}}, {60, {Left}}, {130, {}}}, "7ce67f44238f89a3"),
		VelvetSkillScript("swingwhippull", {{Knight, 0, 160.0f}}, 0x5B,
			{{4, {}}, {3, Shortcut}, {30, {}}, {40, {ELogicalInput::Talk}}, {150, {}}}, "779ab331f46110fe"),
		// Further swings: back held as she holds the knight, then the way behind her each swing.
		VelvetSkillScript("swingwhipmore", {{Knight, 0, 160.0f}}, 0x5B,
			{{4, {}}, {3, Shortcut}, {30, {}}, {8, {Left}}, {40, {Right}}, {40, {Left}}, {140, {}}}, "2e4a3b2f8444c313"),
		// The knight marked, then caught and slammed: her mark bursts under it.
		VelvetTwoSkillsScript("velvetmarkwhip", {{Knight, 0, 160.0f}}, 0x66, 0x5B,
			{{4, {}}, {3, Shortcut}, {150, {}}, {3, {static_cast<ELogicalInput>(ShortcutInput + 1)}}, {220, {}}},
			"d2d2b06160ad5ec8"),
		// A second decoy while the first stands.
		VelvetSkillScript("decoytwice", {{Knight, 0, 250.0f}}, 0x65,
			{{4, {}}, {3, Shortcut}, {150, {}}, {3, Shortcut}, {200, {}}}, "e19e41fa58bf3d98"),
		VelvetUseScript("circlechain", {{Knight, 0, 100.0f}}, 0x5D, 120, "39d3114a559ad63c"),
		VelvetAirScript("circlechainair", {{Knight, 0, 100.0f}}, 0x5D, 120, "e55910df061eb79d"),
		// Her spells: the fire, from a leap on the ground and at once in the air; the tornados, a pair each way on the
		// ground and a pair ahead in the air; the fire pillar; the flame road's fires along the floor; the chain shot.
		VelvetUseScript("velvetfire", {{Knight, 0, 250.0f}}, 0x60, 160, "21bdeafc32025392"),
		VelvetAirScript("velvetfireair", {{Knight, 0, 250.0f}}, 0x60, 160, "d99d97f67554fd11"),
		VelvetUseScript("tornado", {{Knight, 0, 350.0f}}, 0x61, 300, "d49913d3a0b0d270"),
		VelvetAirScript("tornadoair", {{Knight, 0, 350.0f}}, 0x61, 300, "2472c2831a912727"),
		VelvetUseScript("firepillar", {{Knight, 0, 250.0f}}, 0x62, 200, "26dd70ca017c55d8"),
		VelvetUseScript("flameroad", {{Knight, 0, 300.0f}}, 0x63, 220, "06ec1c7db1ca07fb"),
		VelvetUseScript("chainshot", {{Knight, 0, 300.0f}}, 0x64, 200, "597e35d4a6411288"),
		// Her blessings: the enemies in sight marked; the decoy trap's charges, then her evade with down held, which sets
		// the trap.
		VelvetUseScript("velvetmark", {{Knight, 0, 300.0f}}, 0x66, 200, "606e10b65fdea503"),
		// The knight marked, then her up attack, which it guards (her burst wants a down: none here).
		VelvetSkillScript("velvetmarkburst", {{Knight, 0, 110.0f}}, 0x66,
			Joined({Holds{{4, {}}, {3, Shortcut}, {149, {}}}, UpAttack(), Holds{{150, {}}}}), "1b2bf988ef972942"),
		VelvetSkillScript("decoytrap", {{Knight, 0, 300.0f}}, 0x68,
			{{4, {}}, {3, Shortcut}, {60, {}}, {2, {Dash, Absorb, Down}}, {1, {DashTap, Down}}, {120, {}}},
			"96a56e0e1bcdc313"),
	};

	/** The bodies' key of a placed enemy: its type's, or its variant's own. */
	int32 BodyKey(const FEnemyPlace& Place)
	{
		if (Place.Type == Frog && Place.Variant == FFrog::GiantToad)
		{
			return GiantToadBody;
		}
		if (Place.Type == WizardEye && Place.Variant == FWizardEye::Beholder)
		{
			return BeholderBody;
		}
		if (Place.Type == Mage && Place.Variant == FMage::Sorsal)
		{
			return SorsalBody;
		}
		return Place.Type;
	}

	/** The game's file of an enemy type's body. */
	std::string_view BodyFile(int32 Type)
	{
		switch (Type)
		{
		case Hunter:
			return FElfHunter::BodyFile;
		case Caster:
			return FElfCaster::BodyFile;
		case FElemental::Type:
			return FElemental::BodyFile;
		case Goblin:
			return FGoblin::BodyFile;
		case Valkyrie:
			return FValkyrie::BodyFile;
		case Warrior:
			return FWarrior::BodyFile;
		case Salamander:
			return FSalamander::BodyFile;
		case TrollKid:
			return FTrollKid::BodyFile;
		case Grizzly:
			return FGrizzly::BodyFile;
		case Haunt:
			return FHaunt::BodyFile;
		case Beehive:
		case Bee:
			return FBee::BodyFile;
		case Geist:
		case GeistLady:
			return FGeist::BodyFile;
		case Troll:
			return FTroll::BodyFile;
		case Dwarf:
			return FDwarf::BodyFile;
		case SteelArmor:
			return FSteelArmor::BodyFile;
		case GhoulDog:
		case GhoulFish:
		case GhoulBird:
			return FGhoul::BodyFile;
		case Frog:
			return FFrog::BodyFile;
		case GiantToadBody:
			return FFrog::ToadBodyFile;
		case WizardEye:
			return FWizardEye::BodyFile;
		case BeholderBody:
			return FWizardEye::BeholderBodyFile;
		case Mage:
			return FMage::BodyFile;
		case SorsalBody:
			return FMage::SorsalBodyFile;
		case Volcano:
			return FVolcano::BodyFile;
		case Creeps:
			return FCreeps::BodyFile;
		case Griffon:
			return FGriffon::BodyFile;
		case Gargoyle:
			return FGargoyle::BodyFile;
		case UnicornKnight:
			return FUnicornKnight::BodyFile;
		case AxeKnight:
			return FAxeKnight::BodyFile;
		case Manticore:
			return FManticore::BodyFile;
		case Berserker:
			return FBerserker::BodyFile;
		case Bugbear:
			return FBugbear::BodyFile;
		case Wraith:
			return FWraith::BodyFile;
		case Alraune:
		case AlrauneChild:
		case AlrauneBulb:
		case AlrauneMandragora:
			return FAlrauneBase::BodyFile;
		case FrostGiant:
			return FFrostGiant::BodyFile;
		case Vulcan:
			return FVulcan::BodyFile;
		case PhoenixRider:
			return FPhoenixRider::BodyFile;
		case FKingOoze::Type:
			return FKingOoze::BodyFile;
		case FBoltergeist::Type:
			return FBoltergeist::BodyFile;
		case Myconid:
			return FMyconid::BodyFile;
		case VelvetEnemy:
			return FVelvetEnemy::BodyFile;
		case MercedesEnemy:
			return FMercedesEnemy::BodyFile;
		case Belial:
			return FBelial::BodyFile;
		case Wagner:
			return FWagner::BodyFile;
		case Skulldy:
			return FSkulldy::BodyFile;
		case Valdo:
			return FSkulldy::ValdoBodyFile;
		case Brigand:
			return FBrigand::BodyFile;
		case Odette:
			return FOdette::BodyFile;
		case Odin:
			return FOdin::BodyFile;
		case Leventhan:
			return FLeventhan::BodyFile;
		case LastDragon:
			return FLastDragon::BodyFile;
		case SixEyedBeast:
			return FBeastPart::BodyFile;
		case Galon:
			return FGalonPart::BodyFile;
		case Cauldron:
			return FCauldronPart::BodyFile;
		case CauldronDrone:
			return FCauldronDrone::BodyFile;
		case Onyx:
			return FOnyx::BodyFile;
		case OswaldEnemy:
			return FOswaldEnemy::BodyFile;
		case Ooze:
			return FOoze::BodyFile;
		case GyroDwarf:
			return FGyroDwarf::BodyFile;
		case Battleship:
			return FBattleship::BodyFile;
		default:
			return FElfKnight::BodyFile;
		}
	}

	/** One floor across a stage that does not loop, its camera limits around it, and its walls' bank empty but for the
	 * moving walls bodies give it each frame, as the oracle's stage: nothing stops a body at the floor's ends. */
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
		// As wide as its floor, its reach half that, as the oracle's stage.
		Layout->StageWidth = 6000.0f;
		Layout->StageReach = 3000.0f;
		return std::move(*Layout);
	}

	/** A stage's doors and switches over no scenery that shows: each rule's sprite names the place it is reached from, on
	 * a floor of its own. */
	struct FRuledStage
	{
		explicit FRuledStage(const std::vector<FFixtureRule>& Rules)
			: Tree(MakeTree(Rules)), Layers(Tree), Fixtures(Layers, Layout)
		{
			std::vector<FItem> Floors;
			for (std::size_t Index = 0; Index < Rules.size(); ++Index)
			{
				const FFixtureRule& Rule = Rules[Index];
				Doors.push_back(Layers.Find("door" + std::to_string(Index)));
				FFloorFields Floor;
				Floor.Material = 3;
				Floor.Point0 = {Rule.X - 20.0f, Rule.Y};
				Floor.Point1 = {Rule.X + 20.0f, Rule.Y};
				Floor.LinkXL = Floor.LinkXR = 100000;
				Floors.push_back({EItemKind::Floor, {}, 0, Floor, {}});
				FStageFixtures::FScenery& Scenery = Fixtures.Scenery.emplace_back();
				Scenery.Sprite.Item.ItemIndex = Layers.Find("place" + std::to_string(Index));
				Scenery.Sprite.Bounds = {Rule.X - 10.0f, Rule.Y - 100.0f, Rule.X + 10.0f, Rule.Y};
			}
			FStageFields Fields;
			Fields.CamLimitMin = {-8000, -1500};
			Fields.CamLimitMax = {8000, 400};
			Fields.MasterLoopTimes = 1;
			const FItemTree Ground{{}, {EItemKind::StageTree, {}, 0, FStageTreeFields{},
				{{EItemKind::Stage, {}, 0, Fields, std::move(Floors)}}}};
			auto Built = BuildStageGeometry(Ground, {});
			REQUIRE(Built);
			Layout = std::move(*Built);
			Fixtures.Enter();
		}

		static FItemTree MakeTree(const std::vector<FFixtureRule>& Rules)
		{
			std::vector<FItem> Items;
			for (std::size_t Index = 0; Index < Rules.size(); ++Index)
			{
				const std::string Place = "place" + std::to_string(Index);
				Items.push_back({EItemKind::Sprite, Place, 0, FSpriteFields{}, {}});
				FAIFields Rule;
				Rule.Trigger = Rules[Index].Trigger;
				Rule.TriggerLabel = Place;
				Rule.TriggerParam0 = Rules[Index].Item;
				Rule.TriggerParam1 = Rules[Index].Count;
				Items.push_back({EItemKind::AI, "door" + std::to_string(Index), 0, Rule, {}});
			}
			return {{}, {EItemKind::StageTree, {}, 0, FStageTreeFields{},
				{{EItemKind::Stage, {}, 0, FStageFields{}, std::move(Items)}}}};
		}

		FItemTree Tree;
		FStageLayers Layers;
		FStageCameraLayout Layout;
		FStageFixtures Fixtures;
		/** The rules' numbers in the stage, in order. */
		std::vector<int32> Doors;
	};

	std::string Number(float Value)
	{
		char Text[32];
		std::snprintf(Text, sizeof(Text), "%.9g", Value);
		return Text;
	}

	void Record(FOutcome& Out, std::string& Line, const FRefinedObject& Object)
	{
		const auto& Steps = Object.Steps().Steps();
		const auto Velocity = Object.Velocity();
		const auto& Position = Object.Body.Motion.Position;
		for (uint16 Step : {Steps[0], Steps[1], Steps[2]})
		{
			Out.U16(Step);
		}
		for (float Value : {Position[0], Position[1], Velocity[0], Velocity[1], Object.Facing()})
		{
			Out.U32(std::bit_cast<uint32>(Value));
		}
		Out.U16(static_cast<uint16>(Object.Sprite().Animation));
		Out.U32(std::bit_cast<uint32>(Object.Sprite().Time));
		Out.U32(static_cast<uint32>(Object.HitPoints));
		Out.U32(Object.Body.Motion.ContactFlags);
		char Contact[16];
		std::snprintf(Contact, sizeof(Contact), "%08x", Object.Body.Motion.ContactFlags);
		Line += " | " + std::to_string(Steps[0]) + " " + std::to_string(Steps[1]) + " " + std::to_string(Steps[2]) + " "
			+ Number(Position[0]) + " " + Number(Position[1]) + " " + Number(Velocity[0]) + " " + Number(Velocity[1])
			+ " " + Number(Object.Facing()) + " " + std::to_string(Object.Sprite().Animation) + " "
			+ Number(Object.Sprite().Time) + " " + std::to_string(Object.HitPoints) + " " + Contact;
	}

	/** The stage's effects about, both managers' in their order: each one's kind, its sprite's animation and time, its place,
	 * turn, way and scale, its sort key and offset, its layer, its flags and its first colour. */
	void RecordLooks(FOutcome& Out, std::string& Line, FRefinedObjects& Objects)
	{
		for (const FStageEffects* Manager : {&Objects.Effects(), &Objects.HitEffects()})
		{
			for (const std::shared_ptr<FStageEffect>& Effect : Manager->All())
			{
				if (Effect->Ended())
				{
					continue;
				}
				const Simulation::FSprite& Sprite = Effect->Sprite();
				Out.U32(static_cast<uint32>(Effect->Kind()));
				Out.U16(static_cast<uint16>(Sprite.Animation));
				Line += " || look " + std::to_string(Sprite.Animation) + " " + Number(Sprite.Time);
				for (const float Value : {Sprite.Time, Effect->Place[0], Effect->Place[1], Effect->Turn, Effect->Direction[0],
					Effect->Scale[0], Effect->Scale[1]})
				{
					Out.U32(std::bit_cast<uint32>(Value));
					Line += " " + Number(Value);
				}
				constexpr uint32 Standing = 0x1FF;
				for (const int32 Value : {Effect->Depth, Effect->DepthOffset, Effect->Layer,
					static_cast<int32>(Effect->Flags & Standing)})
				{
					Out.U32(static_cast<uint32>(Value));
					Line += " " + std::to_string(Value);
				}
				// Made this frame and not yet in a pose, it is not drawn, and the oracle's sprite has no colour yet.
				const FSpriteColour Shown = Sprite.Animation < 0 ? FSpriteColour{0, 0, 0, 255} : Sprite.Colours[0];
				Out.U32(static_cast<uint32>(Shown.R | Shown.G << 8 | Shown.B << 16) | static_cast<uint32>(Shown.A) << 24);
				Line += " alpha " + std::to_string(Shown.A);
			}
		}
	}

	/** How a body is drawn: its sprite's matrix, colours, targets and fades, the parts left out of it and its flags, its
	 * animation, view, layer and sort key, and its turn. */
	void RecordBody(FOutcome& Drawn, const FRefinedObject& Object)
	{
		const Simulation::FSprite& Sprite = Object.Sprite();
		for (const std::array<float, 4>& Row : Sprite.Matrix.Rows)
		{
			for (const float Value : Row)
			{
				Drawn.U32(std::bit_cast<uint32>(Value));
			}
		}
		for (const auto* Set : {&Sprite.Colours, &Sprite.ColourTargets})
		{
			for (const FSpriteColour& Colour : *Set)
			{
				Drawn.U32(static_cast<uint32>(Colour.R | Colour.G << 8 | Colour.B << 16) | static_cast<uint32>(Colour.A) << 24);
			}
		}
		for (const int16 Fade : Sprite.ColourFades)
		{
			Drawn.U16(static_cast<uint16>(Fade));
		}
		Drawn.U16(Object.HiddenParts());
		Drawn.U32(Sprite.Flags);
		Drawn.U32(0);
		Drawn.U16(static_cast<uint16>(Sprite.Animation));
		Drawn.U16(static_cast<uint16>(Sprite.PreviousAnimation));
		Drawn.U32(static_cast<uint16>(Sprite.DisplayList));
		Drawn.U32(static_cast<uint32>(Sprite.Priority));
		Drawn.U32(static_cast<uint32>(Sprite.Depth));
		Drawn.U32(std::bit_cast<uint32>(Object.DrawnTurn()));
	}

	/** A world item's number, grade and bounces; a chest's released byte. */
	void RecordDrop(FOutcome& Out, std::string& Line, const FRefinedObject& Made)
	{
		if (Made.ObjectType == FWorldItem::Type)
		{
			const auto& Item = static_cast<const FWorldItem&>(Made);
			Out.U32(static_cast<uint32>(Item.Item()));
			Out.U8(static_cast<uint8>(Item.Grade()));
			Out.U8(Item.Bounces());
			Line += " item " + std::to_string(Item.Item()) + " grade " + std::to_string(Item.Grade()) + " bounces "
				+ std::to_string(Item.Bounces());
		}
		else if (Made.ObjectType == FRewardChest::Type)
		{
			const auto& Chest = static_cast<const FRewardChest&>(Made);
			Out.U8(Chest.Released() ? 1 : 0);
			Line += " released " + std::to_string(Chest.Released() ? 1 : 0);
		}
	}

	/** The player's money, the frames since her last pickup, and her count of each item named. */
	void RecordPockets(FOutcome& Out, std::string& Line, const FRefinedPlayer& Player, const std::vector<int32>& Items)
	{
		Out.U32(static_cast<uint32>(Player.Inventory.Gold));
		Out.U32(static_cast<uint32>(Player.PickupTimer));
		Line += " || money " + std::to_string(Player.Inventory.Gold) + " pickup " + std::to_string(Player.PickupTimer)
			+ " counts";
		for (const int32 Item : Items)
		{
			const uint32 Count = Player.Inventory.CountItem(Item);
			Out.U32(Count);
			Line += " " + std::to_string(Count);
		}
	}

	/**
	 * The pool's counts (taken in all, drawn last frame, the enemies' and the player's debts, the hold), the sparkles'
	 * (about, the wait for the next), the player's phozon points, stock and phozons taken, then each live phozon newest
	 * first: its place, speed, life, wait before it can be absorbed, its pull's growth, whether it ended, fades or is out
	 * of sight, and its alpha.
	 */
	/** The camera's confined place and zoom and its shake's offset, then the player's camera sample: its framing, side,
	 * place and zoom. */
	/** Each boss gauge: taken up or not, its bar's most and its bar, its reserve's most and its reserve, its clock and the
	 * frames since the player was struck, its screen's alpha. */
	void RecordBossGauges(FOutcome& Out, std::string& Line, const FRefinedObjects& Objects)
	{
		Line += " || gauges";
		for (const FBossGauge& Gauge : Objects.Gauges().All())
		{
			Out.U8(Gauge.bInUse ? 1u : 0u);
			for (const int32 Value : {Gauge.BarMost, Gauge.Bar, Gauge.ReserveMost, Gauge.Reserve, Gauge.Running,
				Gauge.SinceStruck})
			{
				Out.U32(static_cast<uint32>(Value));
				Line += " " + std::to_string(Value);
			}
			Out.U8(Gauge.Colour[3]);
			Line += " a" + std::to_string(Gauge.Colour[3]);
		}
	}

	void RecordCamera(FOutcome& Out, std::string& Line, const FRefinedObjects& Objects, const FRefinedPlayer& Player)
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
		Line += " || camera " + Number(Pose.X) + " " + Number(Pose.Y) + " " + Number(Pose.Zoom) + " shake "
			+ Number(Offset[0]) + " " + Number(Offset[1]) + " sample " + std::to_string(static_cast<int32>(Tracking.Framing))
			+ " " + std::to_string(static_cast<int32>(Tracking.Side)) + " " + Number(Tracking.Pose.X) + " "
			+ Number(Tracking.Pose.Y) + " " + Number(Tracking.Pose.Zoom);
	}

	/** The POW gauge's power, most and wait, the damage toward its next share and its boost's frames, then the skill her
	 * shortcut holds and the skill in use. */
	void RecordGauge(FOutcome& Out, std::string& Line, const FRefinedPlayer& Player)
	{
		const FPowGauge& Gauge = Player.Gauge;
		for (const float Value : {Gauge.Power, Gauge.MaxPower, Gauge.Wait})
		{
			Out.U32(std::bit_cast<uint32>(Value));
		}
		Out.U32(static_cast<uint32>(Gauge.DamageTaken));
		Out.U32(static_cast<uint32>(Gauge.BoostFrames));
		Out.U32(static_cast<uint32>(Player.ShortcutSkill()));
		Out.U32(static_cast<uint32>(Player.SkillInUse()));
		Line += " || gauge " + Number(Gauge.Power) + " " + Number(Gauge.Wait) + " " + std::to_string(Gauge.DamageTaken)
			+ " " + std::to_string(Gauge.BoostFrames) + " skill " + std::to_string(Player.ShortcutSkill()) + " "
			+ std::to_string(Player.SkillInUse());
	}

	/** A pallet's step, its side, the places of the items laid on it, and whether an icon of its flies. */
	void RecordPallet(FOutcome& Out, std::string& Line, const FItemPallet& Pallet)
	{
		Out.U16(Pallet.Step());
		Out.U32(std::bit_cast<uint32>(Pallet.Side));
		Out.U32(static_cast<uint32>(Pallet.Count()));
		Line += " " + std::to_string(Pallet.Step()) + (Pallet.Side < 0.0f ? "<[" : ">[");
		for (const FPalletItem& Item : Pallet.Items())
		{
			Out.U32(static_cast<uint32>(Item.Place));
			Line += std::to_string(Item.Place) + ",";
		}
		Out.U8(Pallet.Flying() ? 1u : 0u);
		Line += Pallet.Flying() ? "]~" : "]";
	}

	/** A menu's steps, state and input bytes, its ring's steps, category, place and each ring's count. */
	void RecordMenu(FOutcome& Out, std::string& Line, const FItemMenu& Menu)
	{
		const FItemRing& Ring = Menu.Ring;
		Out.U16(Menu.Sequence.Steps()[0]);
		Out.U16(Menu.Sequence.Steps()[1]);
		Out.U32(static_cast<uint32>(Menu.State));
		Out.U8(Menu.bInputsFree ? 1u : 0u);
		Out.U8(Menu.bReady ? 1u : 0u);
		Out.U16(Ring.Sequence.Steps()[0]);
		Out.U16(Ring.Sequence.Steps()[1]);
		Out.U32(static_cast<uint32>(Ring.Category));
		Out.U32(static_cast<uint32>(Ring.Place));
		Out.U32(static_cast<uint32>(Ring.Categories().size()));
		Line += " menu " + std::to_string(Menu.Sequence.Steps()[0]) + " state "
			+ std::to_string(static_cast<int32>(Menu.State)) + " free " + std::to_string(Menu.bInputsFree) + " ready "
			+ std::to_string(Menu.bReady) + " ring " + std::to_string(Ring.Sequence.Steps()[0]) + "/"
			+ std::to_string(Ring.Sequence.Steps()[1]) + " category " + std::to_string(Ring.Category) + " place "
			+ std::to_string(Ring.Place) + " rings";
		for (const FItemRingCategory& Category : Ring.Categories())
		{
			Out.U32(static_cast<uint32>(Category.Places.size()));
			Line += " " + std::to_string(Category.Places.size());
		}
	}

	/** What is asked of each door and switch, the keys she holds in their places, and the keys' window while it is up. */
	void RecordRules(FOutcome& Out, std::string& Line, const FRuledStage& Stage, const FRefinedObjects& Objects,
		const FRefinedPlayer& Player)
	{
		constexpr std::size_t FirstKey = 17, KeyEnd = 33;
		Line += " || asked";
		for (const int32 Door : Stage.Doors)
		{
			const bool bAsked = Stage.Layers.Item(Door)->InteractionRequested;
			Out.U8(bAsked ? 1u : 0u);
			Line += " " + std::to_string(bAsked);
		}
		Line += " keys";
		const auto Items = Player.Inventory.Items();
		for (std::size_t Place = FirstKey; Place < KeyEnd; ++Place)
		{
			Out.U32(static_cast<uint32>(Items[Place].Count));
			Line += " " + std::to_string(Items[Place].Count);
		}
		Out.U8(Objects.Screens.Keys ? 1u : 0u);
		if (Objects.Screens.Keys)
		{
			Line += " window";
			RecordMenu(Out, Line, *Objects.Screens.Keys);
		}
	}

	/** The menu's other screens: its third step, what it does with her bag and the view shown; the bag's view's steps,
	 * page, cursor and front item; the mixing's, its base and result; the recipes'; the pallets; the question's and the
	 * message's steps; the inputs held; the accessories worn and what is set aside of each record of her bag. */
	void RecordScreens(FOutcome& Out, std::string& Line, const FStageScreens& Screens, const FRefinedPlayer& Player)
	{
		const FItemMenu& Menu = Screens.Menu;
		const auto Value = [&Out, &Line](const char* Name, int32 Number)
		{
			Out.U32(static_cast<uint32>(Number));
			Line += std::string(Name) + std::to_string(Number);
		};
		const auto Step = [&Out, &Line](const char* Name, const FInterfaceScreen& Screen, std::size_t Level)
		{
			Out.U16(Screen.Sequence.Steps()[Level]);
			Line += std::string(Name) + std::to_string(Screen.Sequence.Steps()[Level]);
		};
		Step(" || menu .", Menu, 2);
		Value(" mode ", static_cast<int32>(Menu.Mode));
		Out.U8(Menu.ShowsBag() ? 1u : 0u);
		Step(Menu.ShowsBag() ? " BAG " : " bag ", Menu.Bag, 0);
		Step(".", Menu.Bag, 1);
		Step(".", Menu.Bag, 2);
		Value(" page ", Menu.Bag.Page);
		Value(" row ", Menu.Bag.Row);
		Value(" column ", Menu.Bag.Column());
		Value(" front ", Menu.Bag.FrontPlace());
		const FMagicMix& Mix = Screens.Mix;
		Step(" mix .", Mix, 1);
		Value(" page ", static_cast<int32>(Mix.Page));
		Value(" base ", Mix.BasePlace());
		Value(" makes ", Mix.Result().Item);
		Out.U8(static_cast<uint8>(Mix.Result().Grade));
		Out.U16(static_cast<uint16>(Mix.Result().SortDetail));
		Line += "/" + std::to_string(Mix.Result().Grade) + "/" + std::to_string(Mix.Result().SortDetail);
		Step(" list ", Mix.List, 0);
		Value(" at ", Mix.List.Potion() - Mixing::FirstPotion);
		Step(" recipe ", Mix.Recipe, 0);
		Step(".", Mix.Recipe, 1);
		Value(" at ", Mix.Recipe.Row);
		Value(" chose ", static_cast<int32>(Mix.Recipe.Choice));
		Line += " pallets";
		for (const FItemPallet* Pallet : std::initializer_list<const FItemPallet*>{&Mix, &Screens.Seeds, &Screens.Food,
			&Screens.Accessories})
		{
			RecordPallet(Out, Line, *Pallet);
		}
		Step(" question ", Screens.Question, 0);
		Step(" message ", Screens.Message, 0);
		Out.U8(Screens.bInputsHeld ? 1u : 0u);
		Line += Screens.bInputsHeld ? " HELD worn" : " worn";
		for (const uint16 Serial : Player.Inventory.Worn)
		{
			Value(" ", Serial);
		}
		Line += " records";
		for (const FInventoryItem& Item : Player.Inventory.Items())
		{
			Out.U16(static_cast<uint16>(Item.SortDetail));
			Out.U32(static_cast<uint32>(Item.WorkingCount));
			Out.U8(Item.Flags & 1u);
			Line += " " + std::to_string(Item.SortDetail) + "/" + std::to_string(Item.WorkingCount)
				+ ((Item.Flags & 1u) != 0 ? "!" : "");
		}
		// The equipment screen while it is up: its step, its two cursors and the place chosen.
		if (Screens.Equip.Step() != ScreenStep::Closed)
		{
			Step(" || equip ", Screens.Equip, 0);
			Value(" place ", Screens.Equip.Place());
			Value(" row ", Screens.Equip.Row());
			Value(" chosen ", Screens.Equip.Chosen());
		}
	}

	void RecordPhozons(FOutcome& Out, std::string& Line, const FRefinedObjects& Objects, const FRefinedPlayer& Player)
	{
		const FPhozonPool& Pool = Objects.Phozons();
		for (const uint32 Value : {Pool.TakenInAll(), static_cast<uint32>(Pool.DrawnLastFrame()),
			static_cast<uint32>(Pool.Owed(EPhozonOwner::Enemy)), static_cast<uint32>(Pool.Owed(EPhozonOwner::Player)),
			static_cast<uint32>(Pool.HoldFrames()), static_cast<uint32>(Objects.Sparkles().All().size()),
			static_cast<uint32>(Objects.Sparkles().Wait())})
		{
			Out.U32(Value);
		}
		Out.U32(std::bit_cast<uint32>(Player.PhozonPoints));
		Out.U32(static_cast<uint32>(Player.Stock));
		Out.U32(static_cast<uint32>(Player.PhozonsTaken));
		Line += " || pool " + std::to_string(Pool.TakenInAll()) + " " + std::to_string(Pool.DrawnLastFrame()) + " "
			+ std::to_string(Pool.Owed(EPhozonOwner::Enemy)) + " " + std::to_string(Pool.Owed(EPhozonOwner::Player)) + " "
			+ std::to_string(Pool.HoldFrames()) + " sparkles " + std::to_string(Objects.Sparkles().All().size()) + " "
			+ std::to_string(Objects.Sparkles().Wait()) + " pp " + Number(Player.PhozonPoints) + " stock "
			+ std::to_string(Player.Stock) + " " + std::to_string(Player.PhozonsTaken);
		for (const FPhozon* Phozon : Pool.Live())
		{
			for (const float Value : {Phozon->Place[0], Phozon->Place[1], Phozon->Speed[0], Phozon->Speed[1]})
			{
				Out.U32(std::bit_cast<uint32>(Value));
			}
			for (const int32 Value : {Phozon->Life, Phozon->AbsorbWait, Phozon->PullGrowth})
			{
				Out.U32(static_cast<uint32>(Value));
			}
			for (const bool Value : {Phozon->bEnded, Phozon->bFading, Phozon->bOutOfSight})
			{
				Out.U8(Value ? 1 : 0);
			}
			Out.U32(std::bit_cast<uint32>(Phozon->Alpha));
			Line += " | " + Number(Phozon->Place[0]) + " " + Number(Phozon->Place[1]) + " " + Number(Phozon->Speed[0])
				+ " " + Number(Phozon->Speed[1]) + " " + std::to_string(Phozon->Life) + " "
				+ std::to_string(Phozon->AbsorbWait) + " " + std::to_string(Phozon->PullGrowth) + " "
				+ std::to_string(Phozon->bEnded) + std::to_string(Phozon->bFading) + std::to_string(Phozon->bOutOfSight)
				+ " " + Number(Phozon->Alpha);
		}
	}
}

TEST_CASE("Gwendolyn and an elf knight strike, guard, flinch and fall as in the original", "[Combat][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	// The players' bodies by character and plain form (Cornelius's a Pooka's).
	std::map<int32, FSpriteAnimationSet> Players;
	for (const auto& [Character, Path] : {std::pair{PlayerCharacter::Gwendolyn, "Character/REHD_Gwendlyn.mbs"},
		std::pair{PlayerCharacter::Cornelius, "Character/REHD_Pooka01.mbs"},
		std::pair{PlayerCharacter::Mercedes, "Character/REHD_Mercedes.mbs"},
		std::pair{PlayerCharacter::Oswald, "Character/REHD_Oswald.mbs"},
		std::pair{PlayerCharacter::Velvet, "Character/REHD_Velbet.mbs"},
		std::pair{PlayerCharacter::GwendolynInDress, "Character/REHD_Gwendlyn_D.mbs"},
		std::pair{PlayerCharacter::CorneliusUnarmed, "Character/REHD_Pooka01_NoArmsPlayer.mbs"},
		std::pair{PlayerCharacter::VelvetUnarmed, "Character/REHD_Velbet_NoArmsPlayer.mbs"}})
	{
		const auto File = Files->Read(Path);
		REQUIRE(File);
		auto Body = ReadFmbs(*File);
		REQUIRE(Body);
		Players.emplace(Character, std::move(*Body));
	}
	std::map<int32, FSpriteAnimationSet> Bodies;
	for (const int32 Type : {Knight, Hunter, Caster, FElemental::Type, Goblin, Valkyrie, Warrior, Salamander, TrollKid,
		Grizzly, Haunt, Beehive, Bee, Geist, GeistLady, Troll, Dwarf, SteelArmor, GhoulDog, GhoulFish, GhoulBird, Frog,
		GiantToadBody, WizardEye, BeholderBody, Mage, SorsalBody, Volcano, Creeps, Griffon, Gargoyle, Ooze,
		UnicornKnight, AxeKnight, Manticore, Berserker, Bugbear, Wraith, Alraune, AlrauneChild, AlrauneBulb,
		AlrauneMandragora, FrostGiant, Vulcan, PhoenixRider, GyroDwarf, Battleship, KingOoze, Boltergeist, Myconid,
		VelvetEnemy, MercedesEnemy, Belial, Wagner, Skulldy, Valdo, Brigand, Odette, Odin, Leventhan, Onyx,
		OswaldEnemy, LastDragon, Galon, Cauldron, CauldronDrone, SixEyedBeast})
	{
		const auto File = Files->Read(BodyFile(Type));
		REQUIRE(File);
		auto Body = ReadFmbs(*File);
		REQUIRE(Body);
		Bodies.emplace(Type, std::move(*Body));
	}
	// The valkyries who carry the brigand's pot and shields, in a body of their own.
	const auto CarrierFile = Files->Read(FValkyrieCarrier::BodyFile);
	REQUIRE(CarrierFile);
	const auto CarrierBody = ReadFmbs(*CarrierFile);
	REQUIRE(CarrierBody);
	// What Galon's wraith is drawn out of.
	const FShotSprites& WraithSprites = RefinedShotSprites(Galon).front();
	const auto WraithFile = Files->Read(WraithSprites.Assets.Animation);
	REQUIRE(WraithFile);
	const auto WraithBody = ReadFmbs(*WraithFile);
	REQUIRE(WraithBody);
	const auto EffectFile = Files->Read("OnMemory/REHD_Effect.mbs");
	REQUIRE(EffectFile);
	const auto Effects = ReadFmbs(*EffectFile);
	REQUIRE(Effects);
	const auto OnMemoryFile = Files->Read("OnMemory/REHD_OnMemory.mbs");
	REQUIRE(OnMemoryFile);
	const auto OnMemory = ReadFmbs(*OnMemoryFile);
	REQUIRE(OnMemory);
	const auto InterfaceFile = Files->Read("GUI/REHD_Interface.mbs");
	REQUIRE(InterfaceFile);
	const auto Interface = ReadFmbs(*InterfaceFile);
	REQUIRE(Interface);
	/** The arrangements' other characters' bodies, by type and variant, loaded as their scripts first ask. */
	std::map<std::pair<int32, int32>, FSpriteAnimationSet> Characters;
	// A folder to write each script's frames to, to set beside the oracle's.
	const std::optional<std::string> DumpFolder = EnvironmentValue("PSYPHER_COMBAT_DUMP");

	for (const FScript& Script : Scripts)
	{
		DYNAMIC_SECTION(Script.Name)
		{
			FStageCameraLayout Geometry = Stage();
			if (0 <= Script.LoopingFelledAt)
			{
				Geometry.Loop = true;
				Geometry.StageWidth = 100000.0f;
				Geometry.StageReach = 50000.0f;
			}
			Simulation::FMersenneTwister Random;
			Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
			const std::unique_ptr<FRefinedPlayer> PlayerClass = MakeRefinedPlayer(Script.Character,
				Players.at(Script.Character), *Parameters, Random);
			FRefinedPlayer& Player = *PlayerClass;
			FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
			Objects.SetEffectAnimations(&*Effects);
			Objects.SetItemAnimations(&*OnMemory);
			Objects.Screens.SetAnimations(&*Interface);
			for (const auto& [Type, Body] : Bodies)
			{
				Objects.SetBodyAnimations(Type, Body);
			}
			// The boltergeist's ring: its ghouls in the ghouls' body, its other things in its own.
			for (int32 Variant = 0; Variant <= FBoltergeistRing::Spear; ++Variant)
			{
				Objects.SetBodyAnimations(FBoltergeistRing::Type, Variant,
					Bodies.at(Variant < FBoltergeistRing::Sickle ? GhoulDog : Boltergeist));
			}
			for (const int32 Variant : {FValkyrieCarrier::PotVariant, FValkyrieCarrier::ShieldVariant})
			{
				Objects.SetBodyAnimations(Valkyrie, Variant, *CarrierBody);
			}
			Objects.SetBodyAnimations(Galon, WraithSprites.Variant, *WraithBody);
			Objects.Settings.StageLevel = Script.StageLevel;
			Objects.Settings.Difficulty = Script.Difficulty;
			if (0 <= Script.Round)
			{
				Objects.Settings.Round = Script.Round;
			}
			Objects.Settings.StageMode = Script.StageMode;
			// The original's own choices where the port's fixes would differ.
			Objects.Settings.ChargeTarget = EChargeTarget::Original;
			Objects.Settings.Balance.UnlimitedAmmo = EUnlimitedAmmo::Original;
			Objects.Settings.BerserkVoid = EBerserkVoid::Original;
			Objects.Settings.FlameRoad = EFlameRoad::Original;
			Objects.Settings.HomingChains = EHomingChains::Original;
			Objects.Settings.AccessoryRise = EAccessoryRise::Original;
			Objects.Settings.ShotLuck = EShotLuck::Original;
			Objects.Settings.WarriorBarehand = EWarriorBarehand::Original;
			Objects.Settings.SalamanderLimit = ESalamanderLimit::Original;
			Objects.Settings.Balance.BeholderBeam = EBeholderBeam::Straight;
			Objects.Settings.Balance.SorsalSwords = ESorsalSwords::Circling;
			Objects.Settings.Balance.DrunkDash = EDrunkDash::Original;
			Objects.Settings.Balance.OswaldFireWave = EOswaldFireWave::Original;
			Objects.Settings.Balance.VelvetAirPillars = EVelvetAirPillars::Original;
			Objects.Settings.Balance.CurseLeftover = ECurseLeftover::Original;
			Objects.Settings.Balance.FruitTime = EFruitTime::Original;
			Objects.Settings.Balance.OdetteSummons = EOdetteSummons::Original;
	Objects.Settings.Balance.DropBonuses = EDropBonuses::Original;
			Objects.Settings.MealBlessing = EMealBlessing::Original;
			Objects.Settings.MarchTime = EMarchTime::Original;
			Objects.Settings.LeftThings = ELeftThings::Original;
			Objects.Settings.RetrySparks = ERetrySparks::Original;
			Objects.Settings.BalorBallLayer = EBalorBallLayer::Original;
			Objects.Add(Player);
			std::vector<std::unique_ptr<FRefinedEnemy>> Enemies;
			for (const FEnemyPlace& Place : Script.Enemies)
			{
				Enemies.push_back(MakeRefinedEnemy(Place.Type, Place.Variant, Bodies.at(BodyKey(Place)), *Parameters,
					Random));
				REQUIRE(Enemies.back());
				Objects.Add(*Enemies.back());
			}
			// The save she is made with: the skills learned and her shortcuts.
			for (const int32 Skill : Script.Skills)
			{
				Player.Progress.Acquired.Indexed[static_cast<std::size_t>(Skill)] = 1;
			}
			for (std::size_t Index = 0; Index < Script.Shortcuts.size(); ++Index)
			{
				Player.Progress.Shortcuts[static_cast<std::size_t>(Script.Character)][Index] = Script.Shortcuts[Index];
			}
			for (const std::size_t Tutorial : Script.Tutorials)
			{
				Player.Progress.TutorialsDone.set(Tutorial);
			}
			for (const std::size_t Recipe : Script.Recipes)
			{
				Player.Progress.Acquired.Counts[FirstRecipe + Recipe] = 1;
			}
			Player.Enter(0, 0, 1, Script.StartLevel);
			Player.Luck += Script.LuckBonus;
			const bool bGrowing = 0 <= Script.StartExperience;
			Player.Experience = std::max(0, Script.StartExperience);
			Objects.BattleDelayed = Script.bBattle;
			if (Script.bLane)
			{
				Objects.MeasureLane = [](const FStageCameraViews& Views)
				{
					return std::optional<FStageCameraBounds>(HarnessLane(Views.Pose));
				};
			}
			const bool bGauged = !Script.Shortcuts.empty() || 0.0f <= Script.StartPower;
			// The places in her bag of the items she uses, as they are stored.
			std::vector<std::size_t> BagSlots;
			// The stage's start enters the camera at her place.
			Player.EnterCamera(Objects.Camera());
			Objects.CameraMoved();
			// Its bosses ranked before they enter, which takes their hit points' share.
			for (const std::size_t Index : Script.MiddleBosses)
			{
				Enemies[Index]->SetBossRank(EBossRank::Middle);
			}
			for (const std::size_t Index : Script.RoundBosses)
			{
				Enemies[Index]->SetBossRank(EBossRank::Round);
			}
			for (std::size_t Index = 0; Index < Script.Enemies.size(); ++Index)
			{
				const FEnemyPlace& Place = Script.Enemies[Index];
				Enemies[Index]->Enter(Place.X, Place.Y, 1, Place.Level, Script.Difficulty,
					FEnemyEntrance{Place.Mode, {Place.ToX, Place.ToY}});
				if (Index < Script.Tables.size())
				{
					Enemies[Index]->Body.Drops.Table = Script.Tables[Index];
				}
			}
			// The stage's arrangement, its items prepared as the stage's start prepares them, entered once she is on it.
			std::unique_ptr<FStageEncounter> Encounter;
			if (!Script.Arranged.empty())
			{
				const FItemTree Tree = ArrangementTree(Script.Arranged);
				FStageProgress Progress;
				FArrangementPreparation Preparation;
				Preparation.RoundFlag0 = Script.bRoundFlag0;
				Objects.Settings.bRoundFlag0 = Script.bRoundFlag0;
				FStageEncounterSetting Setting;
				Setting.StageLevel = Script.ArrangedLevel;
				Setting.bRoundFlag0 = Script.bRoundFlag0;
				// The stage's other characters (its chests, things that break, butterflies) by the actor catalog's row.
				for (const FArrangedItem& Item : Script.Arranged)
				{
					if (Bodies.contains(Item.Type) || Characters.contains({Item.Type, Item.Variant}))
					{
						continue;
					}
					FCharacterFields Row;
					Row.ObjType = Item.Type;
					Row.VariType = Item.Variant;
					const FRefinedActorAssets* Assets = RefinedActorAssets(Row);
					REQUIRE(Assets != nullptr);
					const auto File = Files->Read(Assets->Animation);
					REQUIRE(File);
					auto Body = ReadFmbs(*File);
					REQUIRE(Body);
					Characters.emplace(std::pair{Item.Type, Item.Variant}, std::move(*Body));
				}
				Encounter = std::make_unique<FStageEncounter>(Objects,
					FArrangementEncounter::Prepare(Tree, Preparation, Progress, *Parameters,
						OriginalBelialScoreTime(EReleaseId::PlayStation4Europe)),
					std::move(Setting), [&Bodies, &Characters](int32 Type, int32 Variant) -> const FSpriteAnimationSet*
					{
						if (const auto Character = Characters.find({Type, Variant}); Character != Characters.end())
						{
							return &Character->second;
						}
						const auto Found = Bodies.find(Type);
						return Found != Bodies.end() ? &Found->second : nullptr;
					});
				Objects.Encounter = Encounter.get();
				Encounter->Enter();
			}
			std::unique_ptr<FRuledStage> Ruled;
			if (!Script.Rules.empty())
			{
				Ruled = std::make_unique<FRuledStage>(Script.Rules);
				Objects.Fixtures = &Ruled->Fixtures;
				Objects.Settings.RoundKeys = RoundKeys;
			}
			const auto Placed = [&](const FRefinedObject* Object)
			{
				return Object == &Player
					|| std::any_of(Enemies.begin(), Enemies.end(),
						[Object](const std::unique_ptr<FRefinedEnemy>& Enemy) { return Enemy.get() == Object; })
					|| (Encounter && std::any_of(Encounter->Issued().begin(), Encounter->Issued().end(),
						[Object](const std::unique_ptr<FRefinedObject>& Made) { return Made.get() == Object; }));
			};
			FLogicalInputs Inputs;
			FPadBindings Bindings(*Parameters);
			if (!Script.RingBag.empty())
			{
				Objects.MenuInputs = &Inputs;
			}
			FILE* Dump = nullptr;
			if (DumpFolder)
			{
				const std::string Path = *DumpFolder + "/" + Script.Name + ".txt";
				Dump = OpenStepLog(Path);
				REQUIRE(Dump != nullptr);
			}
			FOutcome Out, Shown;
			std::size_t Frame = 0;
			for (const FHold& Hold : Script.Holds)
			{
				FLogicalInputs::FHeld Held;
				for (ELogicalInput Input : Hold.Held)
				{
					Held.set(static_cast<std::size_t>(Input));
				}
				for (int32 Count = 0; Count < Hold.Frames && Frame < Script.Held; ++Count, ++Frame)
				{
					// A mixing under way leaves the inputs as they were.
					if (!Script.Pads.empty())
					{
						Bindings.Advance(Script.Pads[Frame], Inputs);
					}
					else if (!Objects.Screens.bInputsHeld)
					{
						Inputs.Advance(Held);
					}
					Player.SetFrame({&Inputs, true});
					Simulation::FMersenneTwister Before = Random;
					// The gauge's power set before the second frame (the original's entrance, in the first, fills it).
					if (Frame == 1 && 0.0f <= Script.StartPower)
					{
						Player.Gauge.Power = Script.StartPower;
					}
					if (Frame == 1 && 0.0f <= Script.StartPoints)
					{
						Player.PhozonPoints = Script.StartPoints;
					}
					if (Frame == 1 && 0.0f <= Script.StartBerserk)
					{
						Player.SetPowerUpPower(Script.StartBerserk);
					}
					if (Frame == 1)
					{
						Dress(Player, Script);
						for (const auto& [Enemy, Kind, Frames] : Script.Suffers)
						{
							Enemies[static_cast<std::size_t>(Enemy)]->MakeEffect(Kind, Frames);
						}
						for (const auto& [Item, Grade] : Script.RingBag)
						{
							REQUIRE(0 <= Player.StoreItem(Item, static_cast<int8>(Grade)));
						}
						// The items she will use, each at its place in her bag (a stack's own, else the last).
						for (const FBagUse& Use : Script.BagUses)
						{
							const int32 Slot = Player.StoreItem(Use.Item, static_cast<int8>(Use.Grade));
							REQUIRE(0 <= Slot);
							BagSlots.push_back(static_cast<std::size_t>(Slot));
						}
						for (std::size_t Index = 0; Index < Script.Enemies.size(); ++Index)
						{
							if (0 <= Script.Enemies[Index].HitPoints)
							{
								Enemies[Index]->HitPoints = Script.Enemies[Index].HitPoints;
							}
							Enemies[Index]->GaugeBreaks = Script.GaugeBreaks.value_or(Enemies[Index]->GaugeBreaks);
						}
					}
					if (Script.MadeHitPoints && Frame == static_cast<std::size_t>((*Script.MadeHitPoints)[0]))
					{
						for (FRefinedObject* Object : Objects.Objects())
						{
							if (!Placed(Object) && Object->AsShot() == nullptr)
							{
								Object->HitPoints = (*Script.MadeHitPoints)[1];
							}
						}
					}
					for (const auto& [AskedAt, Which, Asked] : Script.Asks)
					{
						if (Frame != static_cast<std::size_t>(AskedAt))
						{
							continue;
						}
						FRefinedEnemy* Body = Which < 0 ? Enemies.front().get() : nullptr;
						int32 Left = Which;
						for (FRefinedObject* Object : Objects.Objects())
						{
							if (Body == nullptr && !Placed(Object) && Object->AsShot() == nullptr && Left-- == 0)
							{
								Body = Object->AsEnemy();
							}
						}
						REQUIRE(Body != nullptr);
						Body->SendInto(static_cast<uint16>(Asked), Body->Body.Motion.Position);
					}
					if (Frame == static_cast<std::size_t>(Script.LoopingFelledAt))
					{
						for (FRefinedObject* Object : Objects.Objects())
						{
							if (!Placed(Object) && Object->AsShot() == nullptr)
							{
								Object->HitPoints = 0;
							}
						}
					}
					for (std::size_t Index = 0; Index < BagSlots.size(); ++Index)
					{
						if (static_cast<std::size_t>(Script.BagUses[Index].Frame) == Frame)
						{
							Player.HandItem(static_cast<int32>(BagSlots[Index]));
						}
					}
					for (const FRelease& Release : Script.Releases)
					{
						if (Release.Frame == Frame)
						{
							FRefinedObject& Source = Release.Source < 0 ? static_cast<FRefinedObject&>(Player)
								: *Enemies[static_cast<std::size_t>(Release.Source)];
							Source.ReleasePhozons(1.0f, Release.Count, Release.Count, &Release.Place, true);
						}
					}
					Objects.Frame();
					uint32 Draws = 0;
					while (!(Before == Random))
					{
						Before.Next();
						++Draws;
					}
					std::string Line;
					const std::size_t FrameStart = Out.Size();
					Record(Out, Line, Player);
					for (const auto& Enemy : Enemies)
					{
						Record(Out, Line, *Enemy);
					}
					if (Encounter)
					{
						for (const auto& Enemy : Encounter->Issued())
						{
							Record(Out, Line, *Enemy);
						}
					}
					Out.U32(Draws);
					Out.U32(static_cast<uint32>(Player.Attack()));
					// Then each object made during play still about (a shot by its kind, a summon by its type negated), in
					// the order they were made.
					for (const FRefinedObject* Object : Objects.Objects())
					{
						if (Placed(Object))
						{
							continue;
						}
						const FRefinedObject& Made = *Object;
						char Mark[32];
						if (const FRefinedShot* Shot = Made.AsShot())
						{
							Out.U32(static_cast<uint32>(Shot->Kind()));
							std::snprintf(Mark, sizeof(Mark), " || shot %#x", static_cast<uint32>(Shot->Kind()));
						}
						else
						{
							Out.U32(static_cast<uint32>(-Made.ObjectType));
							std::snprintf(Mark, sizeof(Mark), " || made %d/%d", Made.ObjectType, Made.Variant);
						}
						Line += Mark;
						Record(Out, Line, Made);
						RecordDrop(Out, Line, Made);
					}
					RecordPhozons(Out, Line, Objects, Player);
					if (!Script.Counted.empty())
					{
						RecordPockets(Out, Line, Player, Script.Counted);
					}
					RecordCamera(Out, Line, Objects, Player);
					if (bGauged)
					{
						RecordGauge(Out, Line, Player);
					}
					if (Script.Character == PlayerCharacter::Oswald)
					{
						const FRefinedPlayer::FPowerUps PowerUps = Player.PowerUps();
						Out.U32(PowerUps.bFirst ? 1u : 0u);
						Out.U32(std::bit_cast<uint32>(PowerUps.First));
						Out.U32(PowerUps.bSecond ? 1u : 0u);
						Out.U32(std::bit_cast<uint32>(PowerUps.Second));
						Line += " || berserk " + std::to_string(PowerUps.bFirst) + " " + Number(PowerUps.First);
					}
					// Galon's heads take gauges up themselves, and the Six-Eyed Beast's, and the Cauldron's eye.
					if (!Script.MiddleBosses.empty() || !Script.RoundBosses.empty() || (!Script.Enemies.empty()
						&& (Script.Enemies.front().Type == Galon || Script.Enemies.front().Type == SixEyedBeast
							|| Script.Enemies.front().Type == Cauldron)))
					{
						RecordBossGauges(Out, Line, Objects);
					}
					if (bGrowing)
					{
						Out.U32(static_cast<uint32>(Player.Level()));
						Out.U32(static_cast<uint32>(Player.Experience));
						Out.U32(static_cast<uint32>(Player.SkillPoints));
						Line += " || growth " + std::to_string(Player.Level()) + " " + std::to_string(Player.Experience)
							+ " " + std::to_string(Player.SkillPoints);
					}
					if (Encounter)
					{
						// Each wave's step, issued and outstanding, the scroll's remaining and enemies, the encounter's.
						const FArrangementEncounter& State = Encounter->State();
						Line += " || arranged";
						for (const FArrangementWave& Wave : State.Waves)
						{
							for (const uint32 Value : {Wave.Step, Wave.Issued, Wave.Outstanding})
							{
								Out.U32(Value);
								Line += " " + std::to_string(Value);
							}
						}
						for (const uint32 Value : {State.Scrolls[0].Remaining, State.Scrolls[0].Enemies, State.Enemies})
						{
							Out.U32(Value);
							Line += " " + std::to_string(Value);
						}
					}
					if (!BagSlots.empty())
					{
						// The bag's records at the places of the items she uses: item, uses and count.
						Line += " || bag";
						const auto Items = Player.Inventory.Items();
						for (const std::size_t Slot : BagSlots)
						{
							const bool bIn = Slot < Items.size();
							for (const int32 Value : {bIn ? Items[Slot].Item : -1, bIn ? Items[Slot].Uses : -1,
								bIn ? Items[Slot].Count : -1})
							{
								Out.U32(static_cast<uint32>(Value));
								Line += " " + std::to_string(Value);
							}
						}
					}
					if (!Script.RingBag.empty())
					{
						// The stage manager's steps and hold, the menu's steps, state and input bytes, the ring's steps,
						// category, place and each ring's count; then her chosen place and her bag's loose records.
						const auto& Stage = Objects.StageSteps().Steps();
						Out.U16(Stage[0]);
						Out.U16(Stage[1]);
						Out.U32(Objects.HeldWhole() ? 4u : Objects.HeldForMenu() ? 3u : 0u);
						Line += " || stage " + std::to_string(Stage[0]) + "/" + std::to_string(Stage[1]) + " held "
							+ std::to_string(Objects.HeldForMenu());
						RecordMenu(Out, Line, Objects.ItemMenu());
						const auto Items = Player.Inventory.Items();
						Out.U32(static_cast<uint32>(Player.Inventory.Chosen));
						Out.U32(static_cast<uint32>(Items.size()));
						Line += " chosen " + std::to_string(Player.Inventory.Chosen) + " bag " + std::to_string(Items.size());
						for (std::size_t Place = 34; Place < Items.size(); ++Place)
						{
							for (const int32 Value : {Items[Place].Item, Items[Place].Uses, Items[Place].Count})
							{
								Out.U32(static_cast<uint32>(Value));
								Line += " " + std::to_string(Value);
							}
						}
					}
					if (Script.bScreens)
					{
						RecordScreens(Out, Line, Objects.Screens, Player);
					}
					if (Ruled)
					{
						RecordRules(Out, Line, *Ruled, Objects, Player);
					}
					if (0 <= Script.Blessing)
					{
						const FAttachedEffect* Blessing = Player.FindEffect(Script.Blessing);
						const float Time = Blessing != nullptr ? Blessing->Time() : -2.0f;
						Out.U32(std::bit_cast<uint32>(Time));
						Line += " || blessing " + Number(Time);
					}
					if (Script.bLooks)
					{
						RecordLooks(Out, Line, Objects);
					}
					// What the frame shows: the stage's effects, then the bodies, hers first, the enemies', the stage's and
					// those made.
					const std::size_t FrameShown = Shown.Size();
					std::string Told, Drawn;
					RecordLooks(Shown, Told, Objects);
					const std::string Raised = Dump != nullptr ? Shown.HexFrom(FrameShown) : std::string();
					const auto Draw = [&](const FRefinedObject& Object)
					{
						const FRefinedShot* Shot = Object.AsShot();
						const int32 Kind = Shot != nullptr ? -Shot->Kind() : Object.ObjectType;
						Shown.U32(static_cast<uint32>(Kind));
						const std::size_t BodyShown = Shown.Size();
						RecordBody(Shown, Object);
						if (Dump != nullptr)
						{
							Drawn += " " + std::to_string(Kind) + ":" + Shown.HexFrom(BodyShown);
						}
					};
					Draw(Player);
					const std::vector<FRefinedObject*>& Live = Objects.Objects();
					for (const auto& Enemy : Enemies)
					{
						if (std::ranges::find(Live, Enemy.get()) != Live.end())
						{
							Draw(*Enemy);
						}
					}
					for (const bool bPlaced : {true, false})
					{
						for (const FRefinedObject* Object : Live)
						{
							const bool bListed = Object == &Player || std::ranges::any_of(Enemies,
								[Object](const std::unique_ptr<FRefinedEnemy>& Enemy) { return Enemy.get() == Object; });
							if (!bListed && Placed(Object) == bPlaced)
							{
								Draw(*Object);
							}
						}
					}
					if (Dump != nullptr)
					{
						std::fprintf(Dump, "%zu %u %d%s # %s @ %s |%s\n", Frame, Draws, Player.Attack(), Line.c_str(),
							Out.HexFrom(FrameStart).c_str(), Raised.c_str(), Drawn.c_str());
					}
					// The dead knight's fall raises its dust as an effect of the stage's manager: made in the frame's
					// draw pass, it takes one of its pair of looks (a draw) in the next frame's third pass.
					if (std::string_view(Script.Name) == "combo" && Frame == 129)
					{
						const auto& Made = Objects.Effects().All();
						const bool bDust = std::any_of(Made.begin(), Made.end(),
							[](const std::shared_ptr<FStageEffect>& Effect)
							{
								const int32 Look = Effect->Sprite().Animation;
								return Effect->Step() == 1 && (Look == 268 || Look == 269);
							});
						CHECK(bDust);
					}
				}
			}
			if (Dump != nullptr)
			{
				std::fprintf(Dump, "looks %s\n", Shown.Digest().c_str());
				std::fclose(Dump);
			}
			CHECK(Out.Digest() == Script.Digest);
			// What it shows is held to what it showed when it was set beside the original's.
			const auto Looks = std::ranges::lower_bound(CombatLooks, std::string_view(Script.Name), {}, &FCombatLooks::Script);
			if (Looks != std::end(CombatLooks) && Looks->Script == Script.Name)
			{
				CHECK(Shown.Digest() == Looks->Digest);
			}
			// A found treasure has raised its row's save flag.
			for (const FArrangedItem& Item : Script.Arranged)
			{
				if (Item.SaveFlag != 0xffff)
				{
					CHECK(Encounter->Progress().Flags.test(Item.SaveFlag));
				}
			}
		}
	}
}

TEST_CASE("The actor query lists allies the healthiest first as the original, the most hurt first with the fix",
	"[Combat][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto GwendolynFile = Files->Read("Character/REHD_Gwendlyn.mbs");
	REQUIRE(GwendolynFile);
	const auto Gwendolyn = ReadFmbs(*GwendolynFile);
	REQUIRE(Gwendolyn);
	std::map<int32, FSpriteAnimationSet> Bodies;
	for (const int32 Type : {Knight, Caster})
	{
		const auto File = Files->Read(BodyFile(Type));
		REQUIRE(File);
		auto Body = ReadFmbs(*File);
		REQUIRE(Body);
		Bodies.emplace(Type, std::move(*Body));
	}
	FStageCameraLayout Geometry = Stage();
	Simulation::FMersenneTwister Random;
	Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
	const std::unique_ptr<FRefinedPlayer> PlayerClass = MakeRefinedPlayer(PlayerCharacter::Gwendolyn, *Gwendolyn,
		*Parameters, Random);
	FRefinedPlayer& Player = *PlayerClass;
	FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
	Objects.Add(Player);
	const FEnemyPlace Places[] = {{Caster, 1, 400.0f}, {Knight, 0, 600.0f}, {Knight, 0, 800.0f}};
	std::vector<std::unique_ptr<FRefinedEnemy>> Enemies;
	for (const FEnemyPlace& Place : Places)
	{
		Enemies.push_back(MakeRefinedEnemy(Place.Type, Place.Variant, Bodies.at(Place.Type), *Parameters, Random));
		REQUIRE(Enemies.back());
		Objects.Add(*Enemies.back());
	}
	Player.Enter(0, 0, 1);
	for (std::size_t Index = 0; Index < Enemies.size(); ++Index)
	{
		Enemies[Index]->Enter(Places[Index].X, 0, 1);
	}
	FLogicalInputs Inputs;
	for (int32 Frame = 0; Frame < 2; ++Frame)
	{
		Inputs.Advance({});
		Player.SetFrame({&Inputs, true});
		Objects.Frame();
	}
	FRefinedEnemy& Whole = *Enemies[1];
	FRefinedEnemy& Hurt = *Enemies[2];
	Hurt.HitPoints = Hurt.Status().MaxHitPoints / 2;

	// The caster's question for its healing lights.
	FActorQuery Query;
	Query.Source = Enemies[0].get();
	Query.Side = EQuerySide::Friendly;
	Query.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::OffView | FActorQuery::Status5
		| FActorQuery::Attached | FActorQuery::Status3;
	Query.Order = EQueryOrder::MostHurt;
	std::vector<FRefinedObject*> Allies;
	CHECK(Objects.Query(Query, &Allies) == &Hurt);
	REQUIRE(Allies.size() == 2);
	CHECK(Allies[0] == &Whole);
	CHECK(Allies[1] == &Hurt);

	Query.bMostHurtFirst = true;
	CHECK(Objects.Query(Query, &Allies) == &Hurt);
	REQUIRE(Allies.size() == 2);
	CHECK(Allies[0] == &Hurt);
	CHECK(Allies[1] == &Whole);
}

TEST_CASE("Mercedes's bolts under Unlimited Ammo are refused short of a bolt's POW as the original, loosed with the fix",
	"[Combat][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto MercedesFile = Files->Read("Character/REHD_Mercedes.mbs");
	REQUIRE(MercedesFile);
	const auto Mercedes = ReadFmbs(*MercedesFile);
	REQUIRE(Mercedes);
	const auto EffectFile = Files->Read("OnMemory/REHD_Effect.mbs");
	REQUIRE(EffectFile);
	const auto Effects = ReadFmbs(*EffectFile);
	REQUIRE(Effects);

	// The blessing from her shortcut, her POW drained to 100 as it begins, then her taps: the bolts that leave while
	// the blessing holds and her POW is short of a bolt's 200.
	const auto BoltsWhileShort = [&](EUnlimitedAmmo Setting)
	{
		FStageCameraLayout Geometry = Stage();
		Simulation::FMersenneTwister Random;
		Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
		const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(PlayerCharacter::Mercedes, *Mercedes,
			*Parameters, Random);
		FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
		Objects.SetEffectAnimations(&*Effects);
		Objects.Settings.Balance.UnlimitedAmmo = Setting;
		Objects.Add(*Player);
		constexpr int32 UnlimitedAmmo = 55, BoltKind = 0x10B;
		Player->Progress.Acquired.Indexed[UnlimitedAmmo] = 1;
		Player->Progress.Shortcuts[PlayerCharacter::Mercedes][0] = {UnlimitedAmmo, ShortcutInput, false};
		Player->Enter(0, 0, 1);
		Player->EnterCamera(Objects.Camera());
		Objects.CameraMoved();
		FLogicalInputs Inputs;
		std::set<const FRefinedObject*> Seen;
		int32 Short = 0;
		int32 Frame = 0;
		for (const FHold& Hold : Joined({Holds{{4, {}}, {3, Shortcut}, {100, {}}}, MercedesTaps()}))
		{
			FLogicalInputs::FHeld Held;
			for (ELogicalInput Input : Hold.Held)
			{
				Held.set(static_cast<std::size_t>(Input));
			}
			for (int32 Count = 0; Count < Hold.Frames; ++Count, ++Frame)
			{
				Inputs.Advance(Held);
				Player->SetFrame({&Inputs, true});
				if (Frame == 1)
				{
					Player->Gauge.Power = 100.0f;
					Player->PhozonPoints = 30.0f;
				}
				const bool bShort = Player->HasEffect(EffectKind::UnlimitedAmmo) && Player->Gauge.Power < 200.0f;
				Objects.Frame();
				for (const FRefinedObject* Object : Objects.Objects())
				{
					const FRefinedShot* Shot = Object->AsShot();
					if (Shot != nullptr && Shot->Kind() == BoltKind && Seen.insert(Object).second && bShort)
					{
						++Short;
					}
				}
			}
		}
		return Short;
	};
	CHECK(BoltsWhileShort(EUnlimitedAmmo::Original) == 0);
	CHECK(0 < BoltsWhileShort(EUnlimitedAmmo::AnyPower));
}

TEST_CASE("Oswald's berserk void pillars pull and stand as the plain ones in the original, as their own with the fix",
	"[Combat][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto Read = [&](std::string_view Path)
	{
		const auto File = Files->Read(Path);
		REQUIRE(File);
		auto Set = ReadFmbs(*File);
		REQUIRE(Set);
		return std::move(*Set);
	};
	const FSpriteAnimationSet Oswald = Read("Character/REHD_Oswald.mbs");
	const FSpriteAnimationSet KnightBody = Read(FElfKnight::BodyFile);
	const FSpriteAnimationSet Effects = Read("OnMemory/REHD_Effect.mbs");

	// The berserk called, then the rising void from the shortcut: the frames the berserk's front pillar is about with no
	// enemy (a strike's hit stop would hold its count), or with a knight, where it stands 30 frames after the pillars
	// rise.
	struct FVoid
	{
		int32 PillarFrames = 0;
		std::optional<float> KnightX;
	};
	const auto Void = [&](EBerserkVoid Setting, bool bKnight)
	{
		FStageCameraLayout Geometry = Stage();
		Simulation::FMersenneTwister Random;
		Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
		const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(PlayerCharacter::Oswald, Oswald, *Parameters,
			Random);
		FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
		Objects.SetEffectAnimations(&Effects);
		Objects.Settings.BerserkVoid = Setting;
		Objects.Add(*Player);
		const std::unique_ptr<FRefinedEnemy> Enemy = MakeRefinedEnemy(Knight, 0, KnightBody, *Parameters, Random);
		REQUIRE(Enemy);
		if (bKnight)
		{
			Objects.Add(*Enemy);
		}
		constexpr int32 RisingVoid = 0x49, BerserkPillar = 0x197;
		Player->Progress.Acquired.Indexed[RisingVoid] = 1;
		Player->Progress.Shortcuts[PlayerCharacter::Oswald][0] = {RisingVoid, ShortcutInput, false};
		Player->Enter(0, 0, 1);
		Player->EnterCamera(Objects.Camera());
		Objects.CameraMoved();
		if (bKnight)
		{
			Enemy->Enter(450.0f, 0, 1);
		}
		FLogicalInputs Inputs;
		FVoid Out;
		int32 Risen = 0;
		int32 Frame = 0;
		for (const FHold& Hold : Joined({CallBerserk(), Holds{{3, Shortcut}, {300, {}}}}))
		{
			FLogicalInputs::FHeld Held;
			for (ELogicalInput Input : Hold.Held)
			{
				Held.set(static_cast<std::size_t>(Input));
			}
			for (int32 Count = 0; Count < Hold.Frames; ++Count, ++Frame)
			{
				Inputs.Advance(Held);
				Player->SetFrame({&Inputs, true});
				if (Frame == 1)
				{
					Player->SetPowerUpPower(100.0f);
					Player->PhozonPoints = 30.0f;
				}
				Objects.Frame();
				const bool bPillar = std::any_of(Objects.Objects().begin(), Objects.Objects().end(),
					[](const FRefinedObject* Object)
					{
						const FRefinedShot* Shot = Object->AsShot();
						return Shot != nullptr && Shot->Kind() == BerserkPillar;
					});
				Out.PillarFrames += bPillar ? 1 : 0;
				Risen = bPillar || 0 < Risen ? Risen + 1 : 0;
				if (Risen == 30)
				{
					Out.KnightX = Enemy->Body.Motion.Position[0];
				}
			}
		}
		return Out;
	};
	// The original's stand the plain 120 frames, the fix's the berserk's 180 (each then plays its vanishing out), and
	// the fix's draw the knight in differently.
	CHECK(Void(EBerserkVoid::Stronger, false).PillarFrames - Void(EBerserkVoid::Original, false).PillarFrames == 60);
	const std::optional<float> OriginalX = Void(EBerserkVoid::Original, true).KnightX;
	const std::optional<float> StrongerX = Void(EBerserkVoid::Stronger, true).KnightX;
	REQUIRE(OriginalX);
	REQUIRE(StrongerX);
	CHECK(*OriginalX != *StrongerX);
}

TEST_CASE("Velvet's Flame Road at its last level rises at its usual size as the original, larger with the fix",
	"[Combat][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto Read = [&](std::string_view Path)
	{
		const auto File = Files->Read(Path);
		REQUIRE(File);
		auto Set = ReadFmbs(*File);
		REQUIRE(Set);
		return std::move(*Set);
	};
	const FSpriteAnimationSet Velvet = Read("Character/REHD_Velbet.mbs");
	const FSpriteAnimationSet Effects = Read("OnMemory/REHD_Effect.mbs");

	// The spell at its fifth level from the shortcut: the largest of its fires' sizes.
	const auto Largest = [&](EFlameRoad Setting)
	{
		FStageCameraLayout Geometry = Stage();
		Simulation::FMersenneTwister Random;
		Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
		const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(PlayerCharacter::Velvet, Velvet, *Parameters,
			Random);
		FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
		Objects.SetEffectAnimations(&Effects);
		Objects.Settings.FlameRoad = Setting;
		Objects.Add(*Player);
		constexpr int32 FlameRoad = 0x63, RoadFire = 0x1FF;
		Player->Progress.Acquired.Indexed[FlameRoad] = 5;
		Player->Progress.Shortcuts[PlayerCharacter::Velvet][0] = {FlameRoad, ShortcutInput, false};
		Player->Enter(0, 0, 1);
		Player->EnterCamera(Objects.Camera());
		Objects.CameraMoved();
		FLogicalInputs Inputs;
		float Most = 0.0f;
		int32 Frame = 0;
		for (const FHold& Hold : Holds{{4, {}}, {3, Shortcut}, {120, {}}})
		{
			FLogicalInputs::FHeld Held;
			for (ELogicalInput Input : Hold.Held)
			{
				Held.set(static_cast<std::size_t>(Input));
			}
			for (int32 Count = 0; Count < Hold.Frames; ++Count, ++Frame)
			{
				Inputs.Advance(Held);
				Player->SetFrame({&Inputs, true});
				if (Frame == 1)
				{
					Player->PhozonPoints = 40.0f;
				}
				Objects.Frame();
				for (const FRefinedObject* Object : Objects.Objects())
				{
					const FRefinedShot* Shot = Object->AsShot();
					if (Shot != nullptr && Shot->Kind() == RoadFire)
					{
						Most = std::max(Most, Shot->BodyScale()[0]);
					}
				}
			}
		}
		return Most;
	};
	// The skill's fifth level's share is 60: the original's fires stand at 1, the fix's at 1.6 (as the game reckons it).
	const float Share = 60.0f;
	CHECK(Largest(EFlameRoad::Original) == 1.0f);
	CHECK(Largest(EFlameRoad::Larger) == Share * 0.01f + 1.0f);
}

TEST_CASE("Velvet's homing chains' second pair starts on the floor as the original, under it as aimed with the fix",
	"[Combat][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto Read = [&](std::string_view Path)
	{
		const auto File = Files->Read(Path);
		REQUIRE(File);
		auto Set = ReadFmbs(*File);
		REQUIRE(Set);
		return std::move(*Set);
	};
	const FSpriteAnimationSet Velvet = Read("Character/REHD_Velbet.mbs");
	const FSpriteAnimationSet Effects = Read("OnMemory/REHD_Effect.mbs");
	const FSpriteAnimationSet KnightBody = Read(BodyFile(Knight));

	// The skill from its shortcut with a knight either side: the lowest any chain stands as it is first seen.
	const auto Lowest = [&](EHomingChains Setting)
	{
		FStageCameraLayout Geometry = Stage();
		Simulation::FMersenneTwister Random;
		Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
		const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(PlayerCharacter::Velvet, Velvet, *Parameters,
			Random);
		FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
		Objects.SetEffectAnimations(&Effects);
		Objects.Settings.HomingChains = Setting;
		Objects.Add(*Player);
		std::vector<std::unique_ptr<FRefinedEnemy>> Enemies;
		for (int32 Index = 0; Index < 2; ++Index)
		{
			Enemies.push_back(MakeRefinedEnemy(Knight, 0, KnightBody, *Parameters, Random));
			REQUIRE(Enemies.back());
			Objects.Add(*Enemies.back());
		}
		constexpr int32 HomingChain = 0x5F, ChainShot = 0x1F3;
		Player->Progress.Acquired.Indexed[HomingChain] = 1;
		Player->Progress.Shortcuts[PlayerCharacter::Velvet][0] = {HomingChain, ShortcutInput, false};
		Player->Enter(0, 0, 1);
		Player->EnterCamera(Objects.Camera());
		Objects.CameraMoved();
		Enemies[0]->Enter(300.0f, 0, 1);
		Enemies[1]->Enter(-350.0f, 0, 1);
		FLogicalInputs Inputs;
		float Low = -100000.0f;
		std::set<const FRefinedObject*> Seen;
		int32 Frame = 0;
		for (const FHold& Hold : Holds{{4, {}}, {3, Shortcut}, {120, {}}})
		{
			FLogicalInputs::FHeld Held;
			for (ELogicalInput Input : Hold.Held)
			{
				Held.set(static_cast<std::size_t>(Input));
			}
			for (int32 Count = 0; Count < Hold.Frames; ++Count, ++Frame)
			{
				Inputs.Advance(Held);
				Player->SetFrame({&Inputs, true});
				Objects.Frame();
				for (const FRefinedObject* Object : Objects.Objects())
				{
					const FRefinedShot* Shot = Object->AsShot();
					if (Shot != nullptr && Shot->Kind() == ChainShot && Seen.insert(Object).second)
					{
						Low = std::max(Low, Object->Body.Motion.Position[1]);
					}
				}
			}
		}
		REQUIRE(Seen.size() == 4);
		return Low;
	};
	// Down is positive: the original's second pair is lifted onto the floor (0), the fix's starts under it.
	CHECK(Lowest(EHomingChains::Original) == 0.0f);
	CHECK(Lowest(EHomingChains::AsAimed) > 100.0f);
}

TEST_CASE("An accessory used up by a rise from a fall still counts as the original, is counted out with the fix",
	"[Combat][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto File = Files->Read("Character/REHD_Gwendlyn.mbs");
	REQUIRE(File);
	const auto Gwendolyn = ReadFmbs(*File);
	REQUIRE(Gwendolyn);

	// She wears the rise (100 hit points, resistance 7) and is felled: what she has worn counts afterwards.
	const auto AfterRise = [&](EAccessoryRise Setting)
	{
		FStageCameraLayout Geometry = Stage();
		Simulation::FMersenneTwister Random;
		Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
		const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(PlayerCharacter::Gwendolyn, *Gwendolyn,
			*Parameters, Random);
		FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
		Objects.Settings.AccessoryRise = Setting;
		Objects.Add(*Player);
		Player->Enter(0, 0, 1);
		constexpr int32 Rise = 348;
		REQUIRE(Player->PutOn(Rise, 0));
		REQUIRE(Player->WornResistance() == 7.0f);
		Player->HitPoints = 0;
		Player->RiseFromFall();
		CHECK(Player->HitPoints == 100);
		CHECK(Player->Inventory.CountItem(Rise) == 0);
		CHECK(Player->Invincible() == Parameters->Int(372));
		return Player->WornResistance();
	};
	CHECK(AfterRise(EAccessoryRise::Original) == 7.0f);
	CHECK(AfterRise(EAccessoryRise::Recount) == 0.0f);
}

TEST_CASE("A warrior's barehanded count runs on as the original, starts afresh as it is armed again with the fix",
	"[Combat][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto GwendolynFile = Files->Read("Character/REHD_Gwendlyn.mbs");
	REQUIRE(GwendolynFile);
	const auto Gwendolyn = ReadFmbs(*GwendolynFile);
	REQUIRE(Gwendolyn);
	const auto WarriorFile = Files->Read(BodyFile(Warrior));
	REQUIRE(WarriorFile);
	const auto WarriorBody = ReadFmbs(*WarriorFile);
	REQUIRE(WarriorBody);
	const auto EffectFile = Files->Read("OnMemory/REHD_Effect.mbs");
	REQUIRE(EffectFile);
	const auto Effects = ReadFmbs(*EffectFile);
	REQUIRE(Effects);

	// A warrior 300 away throws its weapon and takes it up again (the `warrior` script): its count once armed again.
	const auto CountWhenArmed = [&](EWarriorBarehand Setting)
	{
		FStageCameraLayout Geometry = Stage();
		Simulation::FMersenneTwister Random;
		Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
		const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(PlayerCharacter::Gwendolyn, *Gwendolyn,
			*Parameters, Random);
		FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
		Objects.SetEffectAnimations(&*Effects);
		Objects.Settings.WarriorBarehand = Setting;
		Objects.Add(*Player);
		const std::unique_ptr<FRefinedEnemy> Enemy = MakeRefinedEnemy(Warrior, 0, *WarriorBody, *Parameters, Random);
		REQUIRE(Enemy);
		const auto& Fighter = static_cast<const FWarrior&>(*Enemy);
		Objects.Add(*Enemy);
		Player->Enter(0, 0, 1);
		Enemy->Enter(300.0f, 0, 1);
		Player->EnterCamera(Objects.Camera());
		Objects.CameraMoved();
		FLogicalInputs Inputs;
		bool bWasBarehanded = false;
		for (int32 Frame = 0; Frame < 600; ++Frame)
		{
			Inputs.Advance({});
			Player->SetFrame({&Inputs, true});
			Objects.Frame();
			if (Fighter.Barehanded())
			{
				bWasBarehanded = true;
			}
			else if (bWasBarehanded)
			{
				return static_cast<int64>(Fighter.FramesBarehanded());
			}
		}
		return int64{-1};
	};
	CHECK(0 < CountWhenArmed(EWarriorBarehand::Original));
	CHECK(CountWhenArmed(EWarriorBarehand::Afresh) == 0);
}

TEST_CASE("The larger salamander takes a target 300 above it for beyond its limit as the original, reads its limit with the fix",
	"[Combat][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto GwendolynFile = Files->Read("Character/REHD_Gwendlyn.mbs");
	REQUIRE(GwendolynFile);
	const auto Gwendolyn = ReadFmbs(*GwendolynFile);
	REQUIRE(Gwendolyn);
	const auto SalamanderFile = Files->Read(BodyFile(Salamander));
	REQUIRE(SalamanderFile);
	const auto SalamanderBody = ReadFmbs(*SalamanderFile);
	REQUIRE(SalamanderBody);
	const auto EffectFile = Files->Read("OnMemory/REHD_Effect.mbs");
	REQUIRE(EffectFile);
	const auto Effects = ReadFmbs(*EffectFile);
	REQUIRE(Effects);

	// The larger salamander 250 behind her, facing her, while she is held 300 above the floor (between its far height,
	// 200, and its limit, 400): whether it ever spits at her.
	const auto Spits = [&](ESalamanderLimit Setting)
	{
		FStageCameraLayout Geometry = Stage();
		Simulation::FMersenneTwister Random;
		Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
		const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(PlayerCharacter::Gwendolyn, *Gwendolyn,
			*Parameters, Random);
		FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
		Objects.SetEffectAnimations(&*Effects);
		Objects.Settings.SalamanderLimit = Setting;
		Objects.Add(*Player);
		const std::unique_ptr<FRefinedEnemy> Enemy = MakeRefinedEnemy(Salamander, FSalamander::Larger, *SalamanderBody,
			*Parameters, Random);
		REQUIRE(Enemy);
		Objects.Add(*Enemy);
		Player->Enter(0, 0, 1);
		Enemy->Enter(-250.0f, 0, 1);
		Player->EnterCamera(Objects.Camera());
		Objects.CameraMoved();
		FLogicalInputs Inputs;
		for (int32 Frame = 0; Frame < 300; ++Frame)
		{
			Player->Body.Motion.Position = {0.0f, -300.0f};
			Player->Body.Motion.Previous = Player->Body.Motion.Position;
			Player->Body.Ground.VerticalVelocity = 0.0f;
			Inputs.Advance({});
			Player->SetFrame({&Inputs, true});
			Objects.Frame();
			if (Enemy->Action() == SalamanderAction::Spit)
			{
				return true;
			}
		}
		return false;
	};
	CHECK_FALSE(Spits(ESalamanderLimit::Original));
	CHECK(Spits(ESalamanderLimit::Limit));
}

namespace
{
	/** Velvet fought as an enemy, asked an action from outside her think. */
	class FVelvetEnemyProbe final : public FVelvetEnemy
	{
	public:
		using FVelvetEnemy::FVelvetEnemy;
		void Ask(uint16 Action) { Request(Action); }
	};
}

TEST_CASE("Velvet's flame pillars cast aloft rise 40 apart at 60 times their size as the original, as meant with the fix",
	"[Combat][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto Read = [&](std::string_view Path)
	{
		const auto File = Files->Read(Path);
		REQUIRE(File);
		auto Set = ReadFmbs(*File);
		REQUIRE(Set);
		return std::move(*Set);
	};
	const FSpriteAnimationSet Gwendolyn = Read("Character/REHD_Gwendlyn.mbs");
	const FSpriteAnimationSet VelvetBody = Read(FVelvetEnemy::BodyFile);
	const FSpriteAnimationSet Effects = Read("OnMemory/REHD_Effect.mbs");

	// Velvet lifted 200 above the floor and asked her flame pillars, Gwendolyn far off: the largest of her pillars and
	// the farthest any stands from the first (the one under her hand).
	struct FPillars
	{
		float Largest = 0.0f, Farthest = 0.0f;
	};
	const auto Cast = [&](EVelvetAirPillars Setting)
	{
		FStageCameraLayout Geometry = Stage();
		Simulation::FMersenneTwister Random;
		Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
		const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(PlayerCharacter::Gwendolyn, Gwendolyn,
			*Parameters, Random);
		FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
		Objects.SetEffectAnimations(&Effects);
		Objects.Settings.Balance.VelvetAirPillars = Setting;
		Objects.Add(*Player);
		FVelvetEnemyProbe Velvet(VelvetBody, *Parameters, Random);
		Objects.Add(Velvet);
		Player->Enter(1500.0f, 0, -1);
		Velvet.Enter(0, 0, 1);
		Player->EnterCamera(Objects.Camera());
		Objects.CameraMoved();
		FLogicalInputs Inputs;
		FPillars Out;
		std::optional<float> First;
		for (int32 Frame = 0; Frame < 300; ++Frame)
		{
			if (Frame == 20)
			{
				Velvet.Body.Motion.Position = {0.0f, -200.0f};
				Velvet.Body.Motion.Previous = Velvet.Body.Motion.Position;
				Velvet.Body.Ground.VerticalVelocity = 0.0f;
			}
			else if (Frame == 21)
			{
				Velvet.Ask(VelvetEnemyAction::FlamePillars);
			}
			Inputs.Advance({});
			Player->SetFrame({&Inputs, true});
			Objects.Frame();
			for (const FRefinedObject* Object : Objects.Objects())
			{
				const FRefinedShot* Shot = Object->AsShot();
				if (Shot == nullptr || Shot->Kind() != VelvetEnemyShot::FlamePillar)
				{
					continue;
				}
				const float X = Shot->Body.Motion.Position[0];
				if (!First)
				{
					First = X;
				}
				Out.Largest = std::max(Out.Largest, Shot->BodyScale()[0]);
				Out.Farthest = std::max(Out.Farthest, std::fabs(X - *First));
			}
		}
		return Out;
	};
	// Two a side: 40 apart at the pillars' floor step (60) as their scale in the original; 400 apart at their own size
	// with the fix.
	const FPillars Original = Cast(EVelvetAirPillars::Original);
	CHECK(Original.Largest == 60.0f);
	CHECK(Original.Farthest == 80.0f);
	const FPillars Meant = Cast(EVelvetAirPillars::AsMeant);
	CHECK(Meant.Largest == 1.0f);
	CHECK(Meant.Farthest == 800.0f);
}

namespace
{
	/** What shows of a body well into its dying: how much of its shadow, and what lies over its colours. */
	struct FDying
	{
		int32 Shadow = 0;
		FBodyFlashes::FShade Shade;
	};

	FDying FellOne(int32 Type, std::string_view BodyFile, EBossRank Rank = EBossRank::None)
	{
		PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
		auto Files = FGameFiles::Open(Found, ELanguage::English);
		REQUIRE(Files);
		REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
		const auto Data = Files->Read("DbReg/DbReg.drg");
		REQUIRE(Data);
		const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
		REQUIRE(Parameters);
		const auto Read = [&](std::string_view Path)
		{
			const auto File = Files->Read(Path);
			REQUIRE(File);
			auto Set = ReadFmbs(*File);
			REQUIRE(Set);
			return std::move(*Set);
		};
		const FSpriteAnimationSet Gwendolyn = Read("Character/REHD_Gwendlyn.mbs");
		const FSpriteAnimationSet Effects = Read("OnMemory/REHD_Effect.mbs");
		const FSpriteAnimationSet Set = Read(BodyFile);
		FStageCameraLayout Geometry = Stage();
		Simulation::FMersenneTwister Random;
		Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
		const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(PlayerCharacter::Gwendolyn, Gwendolyn,
			*Parameters, Random);
		FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
		Objects.SetEffectAnimations(&Effects);
		Objects.Add(*Player);
		const std::unique_ptr<FRefinedEnemy> Foe = MakeRefinedEnemy(Type, 0, Set, *Parameters, Random);
		REQUIRE(Foe);
		Foe->SetBossRank(Rank);
		Objects.Add(*Foe);
		Player->Enter(0.0f, 0, 1);
		Foe->Enter(900.0f, 0, -1);
		Player->EnterCamera(Objects.Camera());
		Objects.CameraMoved();
		FLogicalInputs Inputs;
		const auto Run = [&](int32 Frames)
		{
			for (int32 Frame = 0; Frame < Frames; ++Frame)
			{
				Inputs.Advance({});
				Player->HitPoints = Player->MostHitPoints();
				Player->SetFrame({&Inputs, true});
				Objects.Frame();
			}
			const std::optional<FCastShadow> Cast = Foe->CastShadow();
			return Cast ? static_cast<int32>(Cast->Alpha) : -1;
		};
		CHECK(Run(60) == 255);
		constexpr int32 Blow = 0x5D8;
		const auto Fallen = [&]
		{
			return Foe->HitPoints == 0 && (Rank != EBossRank::None || Foe->Action() == ObjectAction::Death);
		};
		for (int32 Frame = 0; Frame < 400 && !Fallen(); ++Frame)
		{
			// Until one is neither guarded nor evaded.
			if (Foe->HitPoints != 0)
			{
				Foe->HitPoints = 1;
				FHitRecord Hit;
				Hit.Attack = Blow;
				Hit.Attacker = Player.get();
				Foe->TakeHit(Hit);
			}
			Run(1);
		}
		REQUIRE(Fallen());
		const int32 Shadow = Run(36);
		return {Shadow, Foe->ShadeOver(Foe->Sprite())};
	}
}

TEST_CASE("A ghost's shadow goes while it dies, as no other body's does", "[Combat][Geist][GameData]")
{
	CHECK(FellOne(FGeist::Type, FGeist::BodyFile).Shadow == 0);
	// She is gone with the first frame of it.
	CHECK(FellOne(FGeistLady::Type, FGeistLady::BodyFile).Shadow < 255);
	CHECK(FellOne(FGoblin::Type, FGoblin::BodyFile).Shadow == 255);
}

TEST_CASE("A fallen body is darkened, but a round's boss keeps its colours", "[Combat][GameData]")
{
	const FDying Plain = FellOne(FGoblin::Type, FGoblin::BodyFile);
	CHECK(Plain.Shade.Cover == 0x80);
	CHECK(Plain.Shade.Colour[2] == 0x20);
	CHECK(FellOne(FGoblin::Type, FGoblin::BodyFile, EBossRank::Round).Shade.Cover == 0);
}

TEST_CASE("No ceiling stops a leaping attack on a looping stage", "[Combat][Troll][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto Read = [&](std::string_view Path)
	{
		const auto File = Files->Read(Path);
		REQUIRE(File);
		auto Set = ReadFmbs(*File);
		REQUIRE(Set);
		return std::move(*Set);
	};
	const FSpriteAnimationSet Gwendolyn = Read("Character/REHD_Gwendlyn.mbs");
	const FSpriteAnimationSet TrollBody = Read(FTroll::BodyFile);
	const FSpriteAnimationSet Effects = Read("OnMemory/REHD_Effect.mbs");
	struct FRisen
	{
		int32 Aloft = 0, Passing = 0;
	};
	const auto Play = [&](bool bLoop)
	{
		FStageCameraLayout Geometry = Stage();
		Geometry.Loop = bLoop;
		if (bLoop)
		{
			Geometry.StageWidth = 100000.0f;
			Geometry.StageReach = 50000.0f;
		}
		Simulation::FMersenneTwister Random;
		Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
		const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(PlayerCharacter::Gwendolyn, Gwendolyn,
			*Parameters, Random);
		FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
		Objects.SetEffectAnimations(&Effects);
		Objects.Add(*Player);
		const std::unique_ptr<FRefinedEnemy> Leaper = MakeRefinedEnemy(FTroll::Type, 0, TrollBody, *Parameters, Random);
		REQUIRE(Leaper);
		Objects.Add(*Leaper);
		Player->Enter(0.0f, 0, 1);
		Leaper->Enter(500.0f, 0, -1);
		Player->EnterCamera(Objects.Camera());
		Objects.CameraMoved();
		FLogicalInputs Inputs;
		FRisen Out;
		for (int32 Frame = 0; Frame < 400; ++Frame)
		{
			Inputs.Advance({});
			Player->HitPoints = Player->MostHitPoints();
			Player->SetFrame({&Inputs, true});
			if (Frame == 200)
			{
				Leaper->SendInto(TrollAction::Stamp, Player->Body.Motion.Position);
			}
			Objects.Frame();
			if (Leaper->Action() == TrollAction::Stamp && Leaper->Body.Motion.Position[1] < -40.0f)
			{
				++Out.Aloft;
				Out.Passing += Leaper->Body.MotionRules.IgnoreCeilings ? 1 : 0;
			}
		}
		return Out;
	};
	const FRisen Plain = Play(false), Looping = Play(true);
	CHECK(0 < Plain.Aloft);
	CHECK(Plain.Passing == 0);
	CHECK(0 < Looping.Aloft);
	CHECK(Looping.Passing == Looping.Aloft);
}

TEST_CASE("The cursing potion leaves its curse behind, hers or an enemy's; it curses its user into a frog as the original",
	"[Combat][Curse][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto Read = [&](std::string_view Path)
	{
		const auto File = Files->Read(Path);
		REQUIRE(File);
		auto Set = ReadFmbs(*File);
		REQUIRE(Set);
		return std::move(*Set);
	};
	const FSpriteAnimationSet Gwendolyn = Read("Character/REHD_Gwendlyn.mbs");
	const FSpriteAnimationSet KnightBody = Read(FElfKnight::BodyFile);
	const FSpriteAnimationSet FrogBody = Read(FFrog::BodyFile);
	const FSpriteAnimationSet Effects = Read("OnMemory/REHD_Effect.mbs");
	const FSpriteAnimationSet OnMemory = Read("OnMemory/REHD_OnMemory.mbs");

	// Gwendolyn uses the potion 180 ahead of her as the second frame begins, a knight just beyond, or the knight does
	// toward her: whether she and the knight are changed within 200 frames, and the clouds loosed.
	struct FChanged
	{
		bool bPlayer = false, bKnight = false;
		std::set<int32> Clouds;
	};
	const auto Use = [&](ECurseLeftover Setting, bool bByKnight = false)
	{
		FStageCameraLayout Geometry = Stage();
		Simulation::FMersenneTwister Random;
		Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
		const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(PlayerCharacter::Gwendolyn, Gwendolyn,
			*Parameters, Random);
		FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
		Objects.SetEffectAnimations(&Effects);
		Objects.SetItemAnimations(&OnMemory);
		Objects.SetBodyAnimations(FFrog::Type, FrogBody);
		Objects.Settings.Balance.CurseLeftover = Setting;
		Objects.Add(*Player);
		const std::unique_ptr<FRefinedEnemy> Struck = MakeRefinedEnemy(FElfKnight::Type, 0, KnightBody, *Parameters,
			Random);
		REQUIRE(Struck);
		Objects.Add(*Struck);
		Player->Enter(0.0f, 0, 1);
		Struck->Enter(200.0f, 0, -1);
		Player->EnterCamera(Objects.Camera());
		Objects.CameraMoved();
		FLogicalInputs Inputs;
		FChanged Out;
		for (int32 Frame = 0; Frame < 200; ++Frame)
		{
			if (Frame == 1)
			{
				FRefinedObject& User = bByKnight ? static_cast<FRefinedObject&>(*Struck) : *Player;
				FUsedItem Used{387, 4};
				Used.Place = {User.Body.Motion.Position[0] + 180.0f * User.Facing(), User.Body.Motion.Position[1]};
				Used.Facing = User.Facing();
				User.UseItem(Used);
			}
			Inputs.Advance({});
			Player->SetFrame({&Inputs, true});
			Objects.Frame();
			Out.bPlayer = Out.bPlayer || Player->InFrogForm();
			Out.bKnight = Out.bKnight || Struck->Action() == ObjectAction::Cursed;
			for (const FRefinedObject* Object : Objects.Objects())
			{
				if (const FRefinedShot* Shot = Object->AsShot())
				{
					Out.Clouds.insert(Shot->Kind());
				}
			}
		}
		return Out;
	};
	const FChanged Original = Use(ECurseLeftover::Original);
	CHECK(Original.bPlayer);
	CHECK(Original.bKnight);
	CHECK(Original.Clouds == std::set<int32>{0x62, 0x64});
	const FChanged Thrown = Use(ECurseLeftover::Original, true);
	CHECK(Thrown.bPlayer);
	CHECK(Thrown.Clouds == std::set<int32>{0x63, 0x65});
	const FChanged Fixed = Use(ECurseLeftover::CuresOnly);
	CHECK_FALSE(Fixed.bPlayer);
	CHECK(Fixed.bKnight);
}

TEST_CASE("A plant holds its fruit by the difficulty, on Hardest as long as on Normal in the original and as on Hard with the fix",
	"[Combat]")
{
	CHECK(FruitFrames(EDifficulty::Easy, EFruitTime::Original) == 3600u);
	CHECK(FruitFrames(EDifficulty::Normal, EFruitTime::Original) == 1800u);
	CHECK(FruitFrames(EDifficulty::Hard, EFruitTime::Original) == 1200u);
	CHECK(FruitFrames(EDifficulty::Hardest, EFruitTime::Original) == 1800u);
	CHECK(FruitFrames(EDifficulty::Hardest, EFruitTime::HardOnHardest) == 1200u);
	CHECK(FruitFrames(EDifficulty::Normal, EFruitTime::HardOnHardest) == 1800u);
}

TEST_CASE("Odette's summons count her own shots as the original, only the creatures she has called with the fix",
	"[Combat][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto Read = [&](std::string_view Path)
	{
		const auto File = Files->Read(Path);
		REQUIRE(File);
		auto Set = ReadFmbs(*File);
		REQUIRE(Set);
		return std::move(*Set);
	};
	const FSpriteAnimationSet Gwendolyn = Read("Character/REHD_Gwendlyn.mbs");
	const FSpriteAnimationSet OdetteBody = Read(FOdette::BodyFile);
	const FSpriteAnimationSet Effects = Read("OnMemory/REHD_Effect.mbs");

	// Odette 600 from Gwendolyn, ten soul bullets of hers kept high above the stage, her most of ten about: the frames
	// she spends casting summons.
	const auto Casting = [&](EOdetteSummons Setting)
	{
		FStageCameraLayout Geometry = Stage();
		Simulation::FMersenneTwister Random;
		Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
		const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(PlayerCharacter::Gwendolyn, Gwendolyn,
			*Parameters, Random);
		FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
		Objects.SetEffectAnimations(&Effects);
		Objects.Settings.Balance.OdetteSummons = Setting;
		Objects.Add(*Player);
		FOdette Summoner(OdetteBody, *Parameters, Random);
		Objects.Add(Summoner);
		Player->Enter(600.0f, 0, -1);
		Summoner.Enter(0, 0, 1);
		Player->EnterCamera(Objects.Camera());
		Objects.CameraMoved();
		FShotLook Look;
		Look.Animations = &Effects;
		Look.Frames = 100000;
		FLogicalInputs Inputs;
		int32 Frames = 0;
		for (int32 Frame = 0; Frame < 1800; ++Frame)
		{
			int32 Shots = 0;
			for (const FRefinedObject* Object : Objects.Objects())
			{
				if (Object->AsShot() != nullptr && Object->OwnedBy() == &Summoner && Object->HitPoints != 0)
				{
					++Shots;
				}
			}
			for (; Shots < 10; ++Shots)
			{
				Objects.Adopt(MakeShot(OdetteShot::SoulBullet, Summoner, Look, {0.0f, -3000.0f}, {0.0f, -1.0f}, 0));
			}
			Inputs.Advance({});
			Player->SetFrame({&Inputs, true});
			Objects.Frame();
			if (Summoner.Action() == OdetteAction::Summon)
			{
				++Frames;
			}
		}
		return Frames;
	};
	CHECK(Casting(EOdetteSummons::Original) == 0);
	CHECK(0 < Casting(EOdetteSummons::CreaturesOnly));
}

TEST_CASE("The Balor's ball's last layer is drawn solid as the original, half clear with the fix", "[Combat][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto Read = [&](std::string_view Path)
	{
		const auto File = Files->Read(Path);
		REQUIRE(File);
		auto Set = ReadFmbs(*File);
		REQUIRE(Set);
		return std::move(*Set);
	};
	const FSpriteAnimationSet OdinBody = Read(FOdin::BodyFile);
	const FSpriteAnimationSet Effects = Read("OnMemory/REHD_Effect.mbs");

	// A ball of Odin's in the air, one frame on: its last sprite's opacity once the sprites are synced.
	const auto LayerAlpha = [&](EBalorBallLayer Setting) -> int32
	{
		FStageCameraLayout Geometry = Stage();
		Simulation::FMersenneTwister Random;
		Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
		FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
		Objects.SetEffectAnimations(&Effects);
		Objects.Settings.BalorBallLayer = Setting;
		FOdin Thrower(OdinBody, *Parameters, Random);
		Objects.Add(Thrower);
		Thrower.Enter(0, 0, 1);
		FShotLook Look;
		Look.Animations = &OdinBody;
		Look.Poses = {0x9D, 0x9D, 0x9D, 0x9D, -1, -1, -1, -1, -1};
		Look.Bounce.Bounces = 10;
		Look.Bounce.Across = 6.0f;
		Look.Bounce.Up = 25.0f;
		Look.Bounce.bLands = true;
		Objects.Adopt(MakeShot(OdinShot::Ball, Thrower, Look, {0.0f, -400.0f}, {1.0f, -1.0f}, 0));
		Objects.Frame();
		for (const FRefinedObject* Object : Objects.Objects())
		{
			if (Object->AsShot() != nullptr && Object->AsShot()->Kind() == OdinShot::Ball)
			{
				const Simulation::FSprite* const Layer = Object->SpriteAt(3);
				return Layer != nullptr ? Layer->Colours[0].A : -1;
			}
		}
		return -1;
	};
	CHECK(LayerAlpha(EBalorBallLayer::Original) == 0xFF);
	CHECK(LayerAlpha(EBalorBallLayer::SeeThrough) == 0x80);
}

TEST_CASE("A fist of Onyx's punched to the left turns about to fly back facing the way it flies", "[Combat][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto Read = [&](std::string_view Path)
	{
		const auto File = Files->Read(Path);
		REQUIRE(File);
		auto Set = ReadFmbs(*File);
		REQUIRE(Set);
		return std::move(*Set);
	};
	const FSpriteAnimationSet Gwendolyn = Read("Character/REHD_Gwendlyn.mbs");
	const FSpriteAnimationSet OnyxBody = Read(FOnyx::BodyFile);
	const FSpriteAnimationSet Effects = Read("OnMemory/REHD_Effect.mbs");

	// Onyx facing Gwendolyn 700 to his left, a fist of his punched at her, which passes her and turns about at its first
	// choice. Its turn sets it facing left outright, but a shot faces the way it heads each step: past its turn's braking
	// it never flies one way facing the other.
	FStageCameraLayout Geometry = Stage();
	Simulation::FMersenneTwister Random;
	Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
	const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(PlayerCharacter::Gwendolyn, Gwendolyn, *Parameters,
		Random);
	FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
	Objects.SetEffectAnimations(&Effects);
	// The lane's view, which tells the fist when it has risen out of sight.
	Objects.MeasureLane = [](const FStageCameraViews& Views)
	{
		return std::optional<FStageCameraBounds>(HarnessLane(Views.Pose));
	};
	Objects.Add(*Player);
	FOnyx Puncher(OnyxBody, *Parameters, Random);
	Objects.Add(Puncher);
	Player->Enter(-700.0f, 0, 1);
	Puncher.Enter(0, 0, -1);
	Player->EnterCamera(Objects.Camera());
	Objects.CameraMoved();
	FShotLook Look;
	Look.Animations = &OnyxBody;
	Look.Poses[3] = 0x91;
	Look.Poses[2] = 0x9C;
	std::unique_ptr<FRefinedShot> Fist = MakeShot(OnyxShot::FirstFist, Puncher, Look, {0.0f, -50.0f}, {-1.0f, 0.0f}, 0);
	REQUIRE(Fist);
	static_cast<FOnyxFist&>(*Fist).Aim(Player.get());
	Objects.Adopt(std::move(Fist));
	const int32 Whole = Player->HitPoints;
	FLogicalInputs Inputs;
	int32 TurnedFromTheLeft = 0, Back = 0, Against = 0;
	for (int32 Frame = 0; Frame < 600; ++Frame)
	{
		Inputs.Advance({});
		Player->SetFrame({&Inputs, true});
		Objects.Frame();
		Player->HitPoints = Whole;
		for (const FRefinedObject* Object : Objects.Objects())
		{
			if (Object->AsShot() == nullptr || Object->AsShot()->Kind() != OnyxShot::FirstFist)
			{
				continue;
			}
			const float Across = Object->Velocity()[0];
			if (Object->Steps().Steps()[1] == 1)
			{
				// Its turn: braking the way it flew, facing the way it will fly.
				TurnedFromTheLeft += Across < -1.0f && 0.0f < Object->Facing() ? 1 : 0;
				continue;
			}
			Back += 1.0f < Across ? 1 : 0;
			Against += Across * Object->Facing() < -1.0f ? 1 : 0;
		}
	}
	CHECK(0 < TurnedFromTheLeft);
	CHECK(0 < Back);
	CHECK(Against == 0);
}

TEST_CASE("The drunk brigand's dash runs on past her as the original, stops past her after its time limit with the fix",
	"[Combat][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto Read = [&](std::string_view Path)
	{
		const auto File = Files->Read(Path);
		REQUIRE(File);
		auto Set = ReadFmbs(*File);
		REQUIRE(Set);
		return std::move(*Set);
	};
	const FSpriteAnimationSet Gwendolyn = Read("Character/REHD_Gwendlyn.mbs");
	const FSpriteAnimationSet BrigandBody = Read(FBrigand::BodyFile);
	const FSpriteAnimationSet CarrierBody = Read(FValkyrieCarrier::BodyFile);
	const FSpriteAnimationSet Effects = Read("OnMemory/REHD_Effect.mbs");

	// The brigand, a middle boss, 600 from Gwendolyn at level 50 as she stands: the most frames its dash ends in running
	// on from its point a view's reach beyond her (on this stage, which does not loop, she stays behind it), and whether
	// that run then slowed to a stop.
	struct FDash
	{
		int32 Longest = 0;
		bool bSlowed = false;
	};
	const auto Dash = [&](EDrunkDash Setting)
	{
		FStageCameraLayout Geometry = Stage();
		Simulation::FMersenneTwister Random;
		Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
		const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(PlayerCharacter::Gwendolyn, Gwendolyn,
			*Parameters, Random);
		FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
		Objects.SetEffectAnimations(&Effects);
		for (const int32 Variant : {FValkyrieCarrier::PotVariant, FValkyrieCarrier::ShieldVariant})
		{
			Objects.SetBodyAnimations(Valkyrie, Variant, CarrierBody);
		}
		Objects.Settings.Balance.DrunkDash = Setting;
		Objects.Add(*Player);
		FBrigand Drinker(BrigandBody, *Parameters, Random);
		Objects.Add(Drinker);
		Player->Enter(0, 0, 1, 50);
		Drinker.Enter(600.0f, 0, 1);
		Drinker.SetBossRank(EBossRank::Middle);
		Player->EnterCamera(Objects.Camera());
		Objects.CameraMoved();
		FLogicalInputs Inputs;
		FDash Seen;
		int32 Run = 0;
		for (int32 Frame = 0; Frame < 6000 && Seen.Longest < 600; ++Frame)
		{
			Inputs.Advance({});
			Player->SetFrame({&Inputs, true});
			Objects.Frame();
			const bool bDashing = Drinker.Action() == BrigandAction::Tackle;
			const uint16 Step = Drinker.Steps().Steps()[1];
			if (bDashing && Step == 2)
			{
				if (Seen.Longest < ++Run)
				{
					Seen = {Run, false};
				}
				continue;
			}
			if (0 < Run && Run == Seen.Longest)
			{
				Seen.bSlowed = bDashing && Step == 3;
			}
			Run = 0;
		}
		return Seen;
	};
	const FDash Original = Dash(EDrunkDash::Original);
	const FDash Limited = Dash(EDrunkDash::Limited);
	INFO("original " << Original.Longest << " " << Original.bSlowed << ", limited " << Limited.Longest << " "
		<< Limited.bSlowed);
	CHECK(Original.Longest == 600);
	CHECK_FALSE(Original.bSlowed);
	// Its 90th frame with her behind it turns it to its slowing.
	CHECK(Limited.Longest == 89);
	CHECK(Limited.bSlowed);
}

TEST_CASE("Oswald's fire wave follows another at once as the original, waits six seconds after each with the fix",
	"[Combat][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto Read = [&](std::string_view Path)
	{
		const auto File = Files->Read(Path);
		REQUIRE(File);
		auto Set = ReadFmbs(*File);
		REQUIRE(Set);
		return std::move(*Set);
	};
	const FSpriteAnimationSet Gwendolyn = Read("Character/REHD_Gwendlyn.mbs");
	const FSpriteAnimationSet OswaldBody = Read(FOswaldEnemy::BodyFile);
	const FSpriteAnimationSet Effects = Read("OnMemory/REHD_Effect.mbs");

	// Oswald 200 from Gwendolyn at level 50 as she stands, kept from falling: the frames each of his fire waves begins.
	const auto Waves = [&](EOswaldFireWave Setting)
	{
		FStageCameraLayout Geometry = Stage();
		Simulation::FMersenneTwister Random;
		Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
		const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(PlayerCharacter::Gwendolyn, Gwendolyn,
			*Parameters, Random);
		FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
		Objects.SetEffectAnimations(&Effects);
		Objects.Settings.Balance.OswaldFireWave = Setting;
		Objects.Add(*Player);
		FOswaldEnemy Oswald(OswaldBody, *Parameters, Random);
		Objects.Add(Oswald);
		Player->Enter(0, 0, 1, 50);
		Oswald.Enter(200.0f, 0, -1);
		Player->EnterCamera(Objects.Camera());
		Objects.CameraMoved();
		const int32 Whole = Player->HitPoints;
		FLogicalInputs Inputs;
		std::vector<int32> Begun;
		uint16 Was = 0;
		for (int32 Frame = 0; Frame < 20000; ++Frame)
		{
			Inputs.Advance({});
			Player->SetFrame({&Inputs, true});
			Objects.Frame();
			Player->HitPoints = Whole;
			if (Oswald.Action() == OswaldEnemyAction::FireWave && Was != OswaldEnemyAction::FireWave)
			{
				Begun.push_back(Frame);
			}
			Was = Oswald.Action();
		}
		return Begun;
	};
	const auto Shortest = [](const std::vector<int32>& Begun)
	{
		int32 Least = 1 << 30;
		for (std::size_t Index = 1; Index < Begun.size(); ++Index)
		{
			Least = std::min(Least, Begun[Index] - Begun[Index - 1]);
		}
		return Least;
	};
	const std::vector<int32> Original = Waves(EOswaldFireWave::Original);
	const std::vector<int32> Waits = Waves(EOswaldFireWave::Waits);
	std::string Seen = "waves";
	for (const int32 Frame : Original)
	{
		Seen += ' ' + std::to_string(Frame);
	}
	Seen += " |";
	for (const int32 Frame : Waits)
	{
		Seen += ' ' + std::to_string(Frame);
	}
	INFO(Seen);
	// In the original his second wave follows his first 108 frames on; with the fix the first is the same, and none
	// follows within six seconds.
	REQUIRE(1 < Original.size());
	CHECK(Original[1] - Original[0] == 108);
	REQUIRE_FALSE(Waits.empty());
	CHECK(Waits[0] == Original[0]);
	CHECK(360 <= Shortest(Waits));
	CHECK(1 < Waits.size());
}

TEST_CASE("A strike blessing's time runs on through a meal as the original, stands still while she eats with the fix",
	"[Combat][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto Sprite = [&Files](const char* Path)
	{
		const auto File = Files->Read(Path);
		REQUIRE(File);
		auto Read = ReadFmbs(*File);
		REQUIRE(Read);
		return std::move(*Read);
	};
	const FSpriteAnimationSet Gwendolyn = Sprite("Character/REHD_Gwendlyn.mbs");
	const FSpriteAnimationSet Items = Sprite("OnMemory/REHD_OnMemory.mbs");

	// Blessed for 600 frames, she eats a mulberry from her bag: the blessing's time after, and the frames she ate for.
	struct FMeal
	{
		float Time = 0.0f;
		int32 Eating = 0;
	};
	constexpr int32 Blessing = 0x2A, Frames = 200;
	const auto Eat = [&](EMealBlessing Setting)
	{
		FStageCameraLayout Geometry = Stage();
		Simulation::FMersenneTwister Random;
		Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
		const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(PlayerCharacter::Gwendolyn, Gwendolyn,
			*Parameters, Random);
		FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
		Objects.Settings.MealBlessing = Setting;
		Objects.SetItemAnimations(&Items);
		Objects.Add(*Player);
		Player->Enter(0, 0, 1);
		Player->EnterCamera(Objects.Camera());
		Objects.CameraMoved();
		constexpr int32 Mulberry = 8;
		const int32 Place = Player->StoreItem(Mulberry, 0);
		REQUIRE(0 <= Place);
		FLogicalInputs Inputs;
		FMeal Out;
		bool bAte = false;
		for (int32 Frame = 0; Frame < 10 + Frames; ++Frame)
		{
			if (Frame == 10)
			{
				Player->MakeEffect(Blessing, 600, {50.0f, 0.0f, 0.0f});
				Player->HandItem(Place);
			}
			Inputs.Advance({});
			Player->SetFrame({&Inputs, true});
			Objects.Frame();
			// Her meal: the item action's eating as the frame leaves it, and the frame that ends it.
			constexpr uint16 Eats = 1;
			const bool bEats = Player->Action() == PlayerAction::ItemAction && Player->Steps().Steps()[1] == Eats;
			Out.Eating += bEats || bAte ? 1 : 0;
			bAte = bEats;
		}
		REQUIRE(Player->FindEffect(Blessing) != nullptr);
		Out.Time = Player->FindEffect(Blessing)->Time();
		return Out;
	};
	const FMeal Original = Eat(EMealBlessing::Original);
	CHECK(Original.Time == static_cast<float>(600 - Frames));
	const FMeal Fixed = Eat(EMealBlessing::Waits);
	CHECK(0 < Fixed.Eating);
	CHECK(Fixed.Time == static_cast<float>(600 - Frames + Fixed.Eating));
}

TEST_CASE("The mandragoras march ten seconds at every level as the original, longer with each level with the fix",
	"[Combat][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto Sprite = [&Files](const char* Path)
	{
		const auto File = Files->Read(Path);
		REQUIRE(File);
		auto Read = ReadFmbs(*File);
		REQUIRE(Read);
		return std::move(*Read);
	};
	const FSpriteAnimationSet Mercedes = Sprite("Character/REHD_Mercedes.mbs");
	const FSpriteAnimationSet Items = Sprite("OnMemory/REHD_OnMemory.mbs");
	const FSpriteAnimationSet Effects = Sprite("OnMemory/REHD_Effect.mbs");

	// The march called from the shortcut at a level, a mandragora in the ground ahead: the time it is first held for.
	const auto March = [&](EMarchTime Setting, uint8 Level)
	{
		FStageCameraLayout Geometry = Stage();
		Simulation::FMersenneTwister Random;
		Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
		const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(PlayerCharacter::Mercedes, Mercedes, *Parameters,
			Random);
		FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
		Objects.SetEffectAnimations(&Effects);
		Objects.SetItemAnimations(&Items);
		Objects.Settings.MarchTime = Setting;
		Objects.Add(*Player);
		FMandragora Mandragora(Items, *Parameters, Random, 0);
		Objects.Add(Mandragora);
		constexpr int32 Skill = 56;
		Player->Progress.Acquired.Indexed[Skill] = Level;
		Player->Progress.Shortcuts[PlayerCharacter::Mercedes][0] = {Skill, ShortcutInput, false};
		Player->Enter(0, 0, 1);
		Mandragora.Enter({150.0f, 0.0f}, {});
		Player->EnterCamera(Objects.Camera());
		Objects.CameraMoved();
		FLogicalInputs Inputs;
		for (int32 Frame = 0; Frame < 220; ++Frame)
		{
			FLogicalInputs::FHeld Held;
			Held.set(static_cast<std::size_t>(ShortcutInput), 4 <= Frame && Frame < 7);
			Inputs.Advance(Held);
			Player->SetFrame({&Inputs, true});
			if (Frame == 1)
			{
				Player->PhozonPoints = 30.0f;
			}
			Objects.Frame();
			if (const FAttachedEffect* Marching = Mandragora.FindEffect(EffectKind::March))
			{
				return Marching->Time();
			}
		}
		return 0.0f;
	};
	CHECK(March(EMarchTime::Original, 1) == 600.0f);
	CHECK(March(EMarchTime::Original, 5) == 600.0f);
	CHECK(March(EMarchTime::ByLevel, 1) == 900.0f);
	CHECK(March(EMarchTime::ByLevel, 5) == 1500.0f);
}

TEST_CASE("The beholder's beam flies straight and the sorsal's swords circle as the original, as their options make them",
	"[Combat][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto GwendolynFile = Files->Read("Character/REHD_Gwendlyn.mbs");
	REQUIRE(GwendolynFile);
	const auto Gwendolyn = ReadFmbs(*GwendolynFile);
	REQUIRE(Gwendolyn);
	const auto EffectFile = Files->Read("OnMemory/REHD_Effect.mbs");
	REQUIRE(EffectFile);
	const auto Effects = ReadFmbs(*EffectFile);
	REQUIRE(Effects);
	const auto BeholderFile = Files->Read(BodyFile(BeholderBody));
	REQUIRE(BeholderFile);
	const auto BeholderAnimations = ReadFmbs(*BeholderFile);
	REQUIRE(BeholderAnimations);
	const auto SorsalFile = Files->Read(BodyFile(SorsalBody));
	REQUIRE(SorsalFile);
	const auto SorsalAnimations = ReadFmbs(*SorsalFile);
	REQUIRE(SorsalAnimations);

	// An enemy 300 ahead of her (up in the air or on the floor) under a setting, each frame's shots of a kind shown to
	// a watch, which says when it has seen enough.
	const auto Run = [&](int32 Type, int32 Variant, const FSpriteAnimationSet& Body, float Y,
		const std::function<void(FCombatSettings&)>& Configure, int32 Kind,
		const std::function<bool(const FRefinedShot&)>& Watch)
	{
		FStageCameraLayout Geometry = Stage();
		Simulation::FMersenneTwister Random;
		Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
		const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(PlayerCharacter::Gwendolyn, *Gwendolyn,
			*Parameters, Random);
		FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
		Objects.SetEffectAnimations(&*Effects);
		Configure(Objects.Settings);
		Objects.Add(*Player);
		const std::unique_ptr<FRefinedEnemy> Enemy = MakeRefinedEnemy(Type, Variant, Body, *Parameters, Random);
		REQUIRE(Enemy);
		Objects.Add(*Enemy);
		Player->Enter(0, 0, 1);
		Enemy->Enter(-300.0f, Y, 1);
		Player->EnterCamera(Objects.Camera());
		Objects.CameraMoved();
		FLogicalInputs Inputs;
		for (int32 Frame = 0; Frame < 1500; ++Frame)
		{
			Inputs.Advance({});
			Player->SetFrame({&Inputs, true});
			Objects.Frame();
			for (const FRefinedObject* Object : Objects.Objects())
			{
				const FRefinedShot* Shot = Object->AsShot();
				if (Shot != nullptr && Shot->Kind() == Kind && Watch(*Shot))
				{
					return true;
				}
			}
		}
		return false;
	};

	// Whether a beholder's beam ever turns from the way it set off along.
	const auto BeamTurns = [&](EBeholderBeam Setting)
	{
		// Each beam's last place, the way it first moved, and its action's age (a beam made where a gone one was is
		// known by its age starting again).
		struct FTrack
		{
			std::array<float, 2> Last{}, First{};
			uint32 Age = 0;
		};
		std::map<const FRefinedShot*, FTrack> Seen;
		return Run(WizardEye, FWizardEye::Beholder, *BeholderAnimations, -300.0f,
			[Setting](FCombatSettings& Settings) { Settings.Balance.BeholderBeam = Setting; }, WizardEyeShot::BeholderBeam,
			[&Seen](const FRefinedShot& Beam)
			{
				const auto Place = Beam.Body.Motion.Position;
				const uint32 Age = Beam.Steps().Ages()[0];
				auto Found = Seen.find(&Beam);
				if (Found == Seen.end() || Age <= Found->second.Age)
				{
					Seen[&Beam] = FTrack{Place, {}, Age};
					return false;
				}
				Found->second.Age = Age;
				auto& Last = Found->second.Last;
				auto& First = Found->second.First;
				const std::array<float, 2> Step{Place[0] - Last[0], Place[1] - Last[1]};
				Last = Place;
				if (Step[0] * Step[0] + Step[1] * Step[1] < 1.0f)
				{
					return false;
				}
				if (First[0] == 0.0f && First[1] == 0.0f)
				{
					First = Step;
					return false;
				}
				const float Cross = First[0] * Step[1] - First[1] * Step[0];
				const float Lengths = std::sqrt((First[0] * First[0] + First[1] * First[1])
					* (Step[0] * Step[0] + Step[1] * Step[1]));
				return 0.01f < std::fabs(Cross) / Lengths;
			});
	};
	CHECK_FALSE(BeamTurns(EBeholderBeam::Straight));
	CHECK(BeamTurns(EBeholderBeam::Homing));

	// Whether a sorsal's sword ever has it loose a blade at a target.
	const auto BladeLoosed = [&](ESorsalSwords Setting)
	{
		return Run(Mage, FMage::Sorsal, *SorsalAnimations, 0.0f,
			[Setting](FCombatSettings& Settings) { Settings.Balance.SorsalSwords = Setting; }, MageShot::Blade,
			[](const FRefinedShot&) { return true; });
	};
	CHECK_FALSE(BladeLoosed(ESorsalSwords::Circling));
	CHECK(BladeLoosed(ESorsalSwords::Seeking));
}

TEST_CASE("A player's shot rolls its critical on its own luck as the original, on her full luck with the fix",
	"[Combat][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto MercedesFile = Files->Read("Character/REHD_Mercedes.mbs");
	REQUIRE(MercedesFile);
	const auto Mercedes = ReadFmbs(*MercedesFile);
	REQUIRE(Mercedes);
	const auto KnightFile = Files->Read(BodyFile(Knight));
	REQUIRE(KnightFile);
	const auto KnightBody = ReadFmbs(*KnightFile);
	REQUIRE(KnightBody);
	const auto EffectFile = Files->Read("OnMemory/REHD_Effect.mbs");
	REQUIRE(EffectFile);
	const auto Effects = ReadFmbs(*EffectFile);
	REQUIRE(Effects);

	// No luck of her own, all of it the fortune blessing's (enough for a sure critical): what her bolts' first strike
	// takes from a knight.
	const auto FirstDamage = [&](EShotLuck Setting)
	{
		FStageCameraLayout Geometry = Stage();
		Simulation::FMersenneTwister Random;
		Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
		const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(PlayerCharacter::Mercedes, *Mercedes,
			*Parameters, Random);
		FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
		Objects.SetEffectAnimations(&*Effects);
		Objects.Settings.ShotLuck = Setting;
		Objects.Add(*Player);
		const std::unique_ptr<FRefinedEnemy> Target = MakeRefinedEnemy(Knight, 0, *KnightBody, *Parameters, Random);
		REQUIRE(Target);
		Objects.Add(*Target);
		Player->Enter(0, 0, 1);
		Target->Enter(250.0f, 0, 1);
		Player->EnterCamera(Objects.Camera());
		Objects.CameraMoved();
		FLogicalInputs Inputs;
		int32 Frame = 0;
		int32 Whole = -1;
		for (const FHold& Hold : Joined({Holds{{4, {}}}, MercedesTaps()}))
		{
			FLogicalInputs::FHeld Held;
			for (ELogicalInput Input : Hold.Held)
			{
				Held.set(static_cast<std::size_t>(Input));
			}
			for (int32 Count = 0; Count < Hold.Frames; ++Count, ++Frame)
			{
				Inputs.Advance(Held);
				Player->SetFrame({&Inputs, true});
				// Set as the second frame begins (her entrance, in the first, fills her status).
				if (Frame == 1)
				{
					Player->Luck = 0.0f;
					// Its luck, the drop rate unchanged, and its seconds (its time is its third value's).
					Player->MakeEffect(EffectKind::Fortune, 600, {5000.0f, 1.0f, 60.0f});
				}
				Objects.Frame();
				if (Whole < 0)
				{
					Whole = Target->HitPoints;
				}
				else if (Target->HitPoints < Whole)
				{
					return Whole - Target->HitPoints;
				}
			}
		}
		return 0;
	};
	const int32 Plain = FirstDamage(EShotLuck::Original);
	CHECK(0 < Plain);
	CHECK(Plain < FirstDamage(EShotLuck::Full));
}

TEST_CASE("A kill scores the player by her level, its own and its class; none in a lesson or in the tenth area",
	"[Combat][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto Read = [&](std::string_view Path)
	{
		const auto File = Files->Read(Path);
		REQUIRE(File);
		auto Set = ReadFmbs(*File);
		REQUIRE(Set);
		return std::move(*Set);
	};
	const FSpriteAnimationSet Gwendolyn = Read("Character/REHD_Gwendlyn.mbs");
	const FSpriteAnimationSet KnightBody = Read(FElfKnight::BodyFile);

	// Her experience, level and skill points after a knight of the twelfth level is defeated at her tenth, four short
	// of her eleventh, as the stage stands.
	struct FScored
	{
		int32 Experience = 0, Level = 0, SkillPoints = 0;
	};
	const auto Score = [&](const auto& Prepare)
	{
		FStageCameraLayout Geometry = Stage();
		Simulation::FMersenneTwister Random;
		Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
		const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(PlayerCharacter::Gwendolyn, Gwendolyn,
			*Parameters, Random);
		FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
		Objects.Add(*Player);
		const std::unique_ptr<FRefinedEnemy> Enemy = MakeRefinedEnemy(Knight, 0, KnightBody, *Parameters, Random);
		REQUIRE(Enemy);
		Objects.Add(*Enemy);
		Player->Enter(0, 0, 1, 10);
		Enemy->Enter(70, 0, 1, 12);
		Player->Experience = 2505;
		Prepare(Objects);
		Player->ScoreDefeat(*Enemy);
		return FScored{Player->Experience, Player->Level(), Player->SkillPoints};
	};
	const auto Plain = Score([](FRefinedObjects&) {});
	CHECK(Plain.Experience == 2509);
	CHECK(Plain.Level == 10);
	// Once the battle has started, the knight's class's shares: her eleventh level and its skill point.
	const auto Battle = Score([](FRefinedObjects& Objects) { Objects.BattleDelayed = true; });
	CHECK(Battle.Experience == 2512);
	CHECK(Battle.Level == 11);
	CHECK(Battle.SkillPoints == 1);
	// The round's second flag keeps the plain shares; a lesson or the tenth round scores nothing.
	CHECK(Score([](FRefinedObjects& Objects) { Objects.BattleDelayed = Objects.Settings.bRoundFlag1 = true; })
		.Experience == 2509);
	CHECK(Score([](FRefinedObjects& Objects) { REQUIRE(Objects.Lessons.Start(Objects, 3) != nullptr); }).Experience == 2505);
	CHECK(Score([](FRefinedObjects& Objects) { Objects.Settings.Round = 10; }).Experience == 2505);

	// The last level is the most: experience past it is kept, the level is not raised. A level below none is none.
	FStageCameraLayout Geometry = Stage();
	Simulation::FMersenneTwister Random;
	Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
	const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(PlayerCharacter::Gwendolyn, Gwendolyn, *Parameters,
		Random);
	FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
	Objects.Add(*Player);
	Player->Enter(0, 0, 1, 98);
	Player->Experience = 2500000;
	Player->GainExperience(100);
	CHECK(Player->Level() == 98);
	CHECK(Player->Experience == 2500100);
	Player->SetLevel(-3);
	CHECK(Player->Level() == 0);
	// No hit points: no experience.
	Player->HitPoints = 0;
	Player->GainExperience(100);
	CHECK(Player->Experience == 2500100);
}

TEST_CASE("A meal's heal past her most is kept by her accessory, meals add to 9999, and an enemy heals by its share",
	"[Combat][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto Read = [&](std::string_view Path)
	{
		const auto File = Files->Read(Path);
		REQUIRE(File);
		auto Set = ReadFmbs(*File);
		REQUIRE(Set);
		return std::move(*Set);
	};
	const FSpriteAnimationSet Gwendolyn = Read("Character/REHD_Gwendlyn.mbs");
	const FSpriteAnimationSet KnightBody = Read(FElfKnight::BodyFile);
	FStageCameraLayout Geometry = Stage();
	Simulation::FMersenneTwister Random;
	Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
	const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(PlayerCharacter::Gwendolyn, Gwendolyn, *Parameters,
		Random);
	FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
	Objects.Add(*Player);
	Player->Enter(0, 0, 1, 10);

	// A meal (experience 2250, eight more most hit points, 1250 healed) ten short of her most, in an accessory that keeps
	// what her most cannot hold: all but those ten kept, within her new most.
	constexpr int32 Meal = 30, KeepingAccessory = 360;
	REQUIRE(Player->PutOn(KeepingAccessory, 0));
	REQUIRE(Player->HasWornBonus(EquipmentBonus::Overheal));
	Player->HitPoints = Player->MostHitPoints() - 10;
	const int32 Before = Player->MostHitPoints();
	Player->UseItem({Meal});
	CHECK(Player->EatenHitPoints == 8);
	CHECK(Player->MostHitPoints() > Before);
	CHECK(Player->HitPoints == Player->MostHitPoints());
	CHECK(Player->KeptHeal == std::min(Player->MostHitPoints(), Before - 10 + 1250 - Player->MostHitPoints()));
	CHECK(Player->Experience == 2250);
	// So many times as much of it as the player chose, without a change to the rest.
	Objects.Settings.Options.Port.Rewards.Set(EReward::MostHitPoints, ERewardRate::Triple);
	Player->UseItem({Meal});
	CHECK(Player->EatenHitPoints == 8 + 24);
	CHECK(Player->Experience == 2 * 2250);
	// The half of an odd one comes with the next: a tart's three.
	constexpr int32 Tart = 27;
	Objects.Settings.Options.Port.Rewards.Set(EReward::MostHitPoints, ERewardRate::OneAndAHalf);
	Player->UseItem({Tart});
	CHECK(Player->EatenHitPoints == 32 + 4);
	Player->UseItem({Tart});
	CHECK(Player->EatenHitPoints == 32 + 9);
	// What meals add stops at 9999.
	Player->EatenHitPoints = 9995;
	Player->UseItem({Meal});
	CHECK(Player->EatenHitPoints == 9999);

	// An enemy drinking a healing potion heals a share of its most, not the potion's: a knight (its growth class) all of
	// it, even as a middle boss, whatever the difficulty.
	const std::unique_ptr<FRefinedEnemy> Enemy = MakeRefinedEnemy(Knight, 0, KnightBody, *Parameters, Random);
	REQUIRE(Enemy);
	Objects.Add(*Enemy);
	Enemy->Enter(70, 0, 1, 12);
	Enemy->SetBossRank(EBossRank::Middle);
	constexpr int32 Healing = 382;
	for (const EDifficulty Difficulty : {EDifficulty::Easy, EDifficulty::Hardest})
	{
		Objects.Settings.Difficulty = Difficulty;
		Enemy->HitPoints = 1;
		Enemy->UseItem({Healing, 2});
		CHECK(Enemy->HitPoints == Enemy->MostHitPoints());
	}
}

TEST_CASE("An enemy guards by its stance only on the hard difficulties, once it has flinched or lain long enough",
	"[Combat][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto File = Files->Read(FElfKnight::BodyFile);
	REQUIRE(File);
	auto Body = ReadFmbs(*File);
	REQUIRE(Body);
	FStageCameraLayout Geometry = Stage();
	Simulation::FMersenneTwister Random;
	Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
	FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
	// Its wait from its first frame: never on Easy and Normal, 600 frames on Hard and Hardest (400 in the game's mode 1,
	// never in mode 2).
	std::vector<std::unique_ptr<FRefinedEnemy>> Made;
	const auto WaitOn = [&](EDifficulty Difficulty, int32 Mode)
	{
		Objects.Settings.Difficulty = Difficulty;
		Objects.Settings.GameMode = Mode;
		Made.push_back(MakeRefinedEnemy(FElfKnight::Type, 0, *Body, *Parameters, Random));
		REQUIRE(Made.back());
		Objects.Add(*Made.back());
		Made.back()->Enter(0, 0, 1);
		return Made.back()->StanceGuardWait;
	};
	CHECK(WaitOn(EDifficulty::Easy, 0) == -1);
	CHECK(WaitOn(EDifficulty::Normal, 0) == -1);
	CHECK(WaitOn(EDifficulty::Hard, 0) == 600);
	CHECK(WaitOn(EDifficulty::Hardest, 0) == 600);
	CHECK(WaitOn(EDifficulty::Hard, 1) == 400);
	CHECK(WaitOn(EDifficulty::Hardest, 2) == -1);
}

TEST_CASE("An enemy counters after its difficulty's count of guarded blows in a row, its counter's wait run out",
	"[Combat][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto File = Files->Read(FElfKnight::BodyFile);
	REQUIRE(File);
	auto Body = ReadFmbs(*File);
	REQUIRE(Body);
	FStageCameraLayout Geometry = Stage();
	Simulation::FMersenneTwister Random;
	Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
	FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
	// Its counter's wait from its first frame (its own, not its stance guard's): 300, 240, 45 and 45 frames by
	// difficulty, never in the game's mode 2.
	std::vector<std::unique_ptr<FRefinedEnemy>> Made;
	const auto WaitOn = [&](EDifficulty Difficulty, int32 Mode)
	{
		Objects.Settings.Difficulty = Difficulty;
		Objects.Settings.GameMode = Mode;
		Made.push_back(MakeRefinedEnemy(FElfKnight::Type, 0, *Body, *Parameters, Random));
		REQUIRE(Made.back());
		Objects.Add(*Made.back());
		Made.back()->Enter(0, 0, 1);
		return Made.back()->CounterWait;
	};
	CHECK(WaitOn(EDifficulty::Easy, 0) == 300);
	CHECK(WaitOn(EDifficulty::Normal, 0) == 240);
	CHECK(WaitOn(EDifficulty::Hard, 0) == 45);
	CHECK(WaitOn(EDifficulty::Hardest, 0) == 45);
	CHECK(WaitOn(EDifficulty::Hard, 1) == 45);
	CHECK(WaitOn(EDifficulty::Hardest, 2) == -1);
	// The guarded blows in a row it counters after: never on Easy, five on Normal, two on the hard difficulties; a boss
	// six, three, two and two; none in mode 2.
	using CombatDifficulty::CounterGuardCount;
	CHECK(CounterGuardCount(EDifficulty::Easy, 0, false) == -1);
	CHECK(CounterGuardCount(EDifficulty::Normal, 0, false) == 5);
	CHECK(CounterGuardCount(EDifficulty::Hard, 0, false) == 2);
	CHECK(CounterGuardCount(EDifficulty::Hardest, 1, false) == 2);
	CHECK(CounterGuardCount(EDifficulty::Easy, 0, true) == 6);
	CHECK(CounterGuardCount(EDifficulty::Normal, 1, true) == 3);
	CHECK(CounterGuardCount(EDifficulty::Hard, 0, true) == 2);
	CHECK(CounterGuardCount(EDifficulty::Hardest, 0, true) == 2);
	CHECK(CounterGuardCount(EDifficulty::Normal, 2, false) == -1);
	CHECK(CounterGuardCount(EDifficulty::Hard, 2, true) == -1);
}

TEST_CASE("A phozon taken from a place given back while a lesson runs does not run out", "[Combat][Phozons][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const FStageCameraLayout Geometry = Stage();
	Simulation::FMersenneTwister Random;
	Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
	FPhozonPool Pool(Geometry, *Parameters, LibraryRandom, Random);
	// Its life after a hundred frames; the next is taken from the place it gives back.
	const auto LifeLeft = [&]
	{
		FPhozon* Phozon = Pool.Take(EPhozonOwner::Enemy, false);
		REQUIRE(Phozon != nullptr);
		for (int32 Frame = 0; Frame < 100; ++Frame)
		{
			Pool.LogicPass();
		}
		const int32 Life = Phozon->Life;
		Pool.Clear();
		return Life;
	};
	CHECK(LifeLeft() == FPhozon::LifeFrames - 100);
	Pool.SetInLesson(true);
	CHECK(LifeLeft() == FPhozon::LifeFrames - 100);
	CHECK(LifeLeft() == FPhozon::LifeFrames);
	Pool.SetInLesson(false);
	CHECK(LifeLeft() == FPhozon::LifeFrames);
	CHECK(LifeLeft() == FPhozon::LifeFrames - 100);
}

TEST_CASE("A draining circle glows and a rolling snowball keeps its face, by sprites of their own", "[Combat][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Parameters = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
	REQUIRE(Parameters);
	const auto Read = [&](std::string_view Path)
	{
		const auto File = Files->Read(Path);
		REQUIRE(File);
		auto Set = ReadFmbs(*File);
		REQUIRE(Set);
		return std::move(*Set);
	};
	const FSpriteAnimationSet Gwendolyn = Read("Character/REHD_Gwendlyn.mbs"), Body = Read("Character/REHD_Troll.mbs"), Effects = Read("OnMemory/REHD_Effect.mbs");

	struct FOther
	{
		int32 Kind, Flying, Index, Animation, Count, Before;
	};
	for (const FOther& Other : {FOther{BugbearShot::DrainCircle, 0xE7, 2, 0xE6, 3, 2}, FOther{TrollShot::RollingSnowball, 0x50, 1, 0x51, 2, 0}})
	{
		INFO("shot " << Other.Kind);
		const FSpriteAnimationSet& Set = Other.Kind == TrollShot::RollingSnowball ? Body : Effects;
		FStageCameraLayout Geometry = Stage();
		Simulation::FMersenneTwister Random;
		Simulation::FLibraryRand LibraryRandom(Simulation::ELibraryRand::Wide);
		const std::unique_ptr<FRefinedPlayer> Player = MakeRefinedPlayer(PlayerCharacter::Gwendolyn, Gwendolyn, *Parameters, Random);
		FRefinedObjects Objects(Geometry, *Parameters, Random, LibraryRandom);
		Objects.SetEffectAnimations(&Effects);
		Objects.MeasureLane = [](const FStageCameraViews& Views) { return std::optional<FStageCameraBounds>(HarnessLane(Views.Pose)); };
		Objects.Add(*Player);
		FTroll Maker(Body, *Parameters, Random);
		Objects.Add(Maker);
		Tests::TellEveryTip(*Player);
		Player->Enter(-700.0f, 0, 1);
		Maker.Enter(0, 0, 1);
		Player->EnterCamera(Objects.Camera());
		Objects.CameraMoved();
		FLogicalInputs Inputs;
		FShotLook Look;
		Look.Animations = &Set;
		Look.Poses[3] = Other.Flying;
		Objects.Adopt(MakeShot(Other.Kind, Maker, Look, {0.0f, -400.0f}, {1.0f, 0.0f}, 0));
		FRefinedObject* Shot = nullptr;
		for (int32 Frame = 0; Frame < 10 && (Shot == nullptr || Shot->Sprite().Animation != Other.Flying); ++Frame)
		{
			Inputs.Advance({});
			Player->SetFrame({&Inputs, true});
			Objects.Frame();
			Shot = nullptr;
			for (FRefinedObject* Object : Objects.Objects())
			{
				Shot = Object->AsShot() != nullptr && Object->AsShot()->Kind() == Other.Kind ? Object : Shot;
			}
			REQUIRE(Shot != nullptr);
		}
		const Simulation::FSprite* const Extra = Shot->SpriteAt(Other.Index);
		REQUIRE(Extra != nullptr);
		CHECK(Shot->SpriteAt(Other.Count) == nullptr);
		CHECK(Shot->Sprite().Animation == Other.Flying);
		CHECK(Extra->Animation == Other.Animation);
		CHECK(Extra->Matrix.Rows == Shot->Sprite().Matrix.Rows);
		// Drawn with its body: the glow behind it, the face over it.
		const std::vector<Simulation::FSprite*> Drawn = Shot->SpritesForDrawing();
		const auto Place = [&Drawn](const Simulation::FSprite* Each) { return std::ranges::find(Drawn, Each) - Drawn.begin(); };
		CHECK(Place(&Shot->Sprite()) == Other.Before);
		CHECK((Place(Extra) < Place(&Shot->Sprite())) == (0 < Other.Before));
	}
}
