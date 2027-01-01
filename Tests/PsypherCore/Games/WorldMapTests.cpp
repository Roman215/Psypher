#include "Simulation/Interface/SkillScreen.h"
#include "Simulation/Interface/WorldMapScreen.h"
#include "Simulation/Items/ItemUse.h"
#include "Simulation/Items/WorldItem.h"
#include "Support/RoundWalk.h"

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	using enum ELogicalInput;
	using EAct = FStory::EAct;
	using EAnswer = FQuestionDialog::EAnswer;

	constexpr int32 Valentine = 1, Elrit = 2, Winterhorn = 3, Nebulapolis = 4, Volkenon = 5, Ringford = 6,
		Titania = 8;
	/** Its messages: the chapters may be gone back to, the village is open; a chapter chosen; back to the base, to the
	 * village. */
	constexpr int32 ChaptersWords = 0x19D, VillageWords = 0x19E, ChapterWords = 0x95, BaseQuestion = 0x7D, VillageQuestion = 0x87;

	const FWorldMapScreen& World(const FRoundWalk& Walk)
	{
		REQUIRE(Walk.Scene->WorldMap() != nullptr);
		return *Walk.Scene->WorldMap();
	}
	int32 Area(const FRoundWalk& Walk) { return World(Walk).Choice() + 1; }

	/** A button pressed and let go. */
	void Press(FRoundWalk& Walk, ELogicalInput Input)
	{
		Walk.Run(1, {Input});
		Walk.Run(1);
	}
	/** The map come to where a place is chosen, what it tells first read. */
	void Choosing(FRoundWalk& Walk)
	{
		REQUIRE(Walk.CloseMessages(20));
		Walk.Run(5);
	}
	/** Her skills, shown as a chapter turns, gone through and closed. */
	bool CloseSkills(FRoundWalk& Walk)
	{
		for (int32 Presses = 0; Presses < 100 && Walk.Screens().Skills != nullptr; ++Presses)
		{
			Walk.Run(1, {Walk.Screens().Message.Waits() ? MenuConfirm : MenuCancel});
			Walk.Run(40);
		}
		return Walk.Screens().Skills == nullptr;
	}
	bool Arrives(FRoundWalk& Walk) { return Walk.Until([&] { return !Walk.Scene->IsAway(); }, 200); }

	/** The boss of the round has fallen, and all that closes its battle is over. */
	void WinRound(FRoundWalk& Walk) { Walk.Scene->Objects()->Objects().LeaveRound(); }
}

TEST_CASE("A round left for the world brings up its map on the story's area, and a word of it once",
	"[Games][Interface][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, {}, {}, 2);
	const uint32 Entries = Walk.Scene->Entries();
	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL01")));
	REQUIRE(Walk.Scene->WorldMap() != nullptr);
	CHECK(Walk.Scene->Entries() == Entries + 1);
	Walk.Run(2);
	CHECK(Walk.Screens().Message.Message() == ChaptersWords);
	CHECK(Area(Walk) == Elrit);
	const FWorldMapScreen::FTold& Told = World(Walk).Told();
	CHECK(Told.Chapter == 2);
	CHECK(Told.Reached == 2);
	CHECK_FALSE(Told.bVillageOpen);
	CHECK(Told.Name == 0x57);
	CHECK(Told.bStoryHere);
	CHECK(Told.Level == Walk.Scene->StoryNow().Round(Elrit)->First);

	// It is drawn: the map, the frame, the open areas' marks, her marker, and what is told.
	CHECK_FALSE(Walk.Frame.Views()[0x39].Items.empty());
	CHECK_FALSE(Walk.Frame.Views()[0x3A].Items.empty());
	CHECK(World(Walk).Marks()[Elrit - 1].Animation == 0x13);
	CHECK(World(Walk).Marks()[Titania - 1].Animation == -1);
	CHECK(World(Walk).Marks()[FWorldMapScreen::Village].Animation == -1);

	// The word is up until a button, not at once; and it is not told again.
	Press(Walk, MenuConfirm);
	CHECK_FALSE(Walk.Screens().Message.Gone());
	Choosing(Walk);
	CHECK(Walk.Player().Progress.TutorialsDone.test(0x17));
	CHECK_FALSE(Walk.Player().Progress.TutorialsDone.test(0x18));
	Press(Walk, MenuConfirm);
	REQUIRE(Arrives(Walk));
	Walk.LeaveForWorld();
	Walk.Run(10);
	CHECK(Walk.Screens().Message.Gone());
}

TEST_CASE("The directions go over the map from area to area, and a closed one is refused", "[Games][Interface][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, {}, {}, 2);
	Walk.LeaveForWorld();
	Choosing(Walk);
	struct FStep
	{
		ELogicalInput Way;
		int32 To;
	};
	// From Elrit nothing is above nor to the right. The village, between Valentine and Winterhorn, is passed over, and so is
	// the place no chapter opens, between Valentine and Nebulapolis.
	for (const FStep& Step : {FStep{MenuUp, Elrit}, FStep{MenuRight, Elrit}, FStep{MenuDown, Titania}, FStep{MenuDown, Volkenon},
		FStep{MenuLeft, Ringford}, FStep{MenuLeft, Valentine}, FStep{MenuLeft, Winterhorn}, FStep{MenuRight, Valentine},
		FStep{MenuUp, Nebulapolis}, FStep{MenuDown, Valentine}, FStep{MenuDown, Ringford}, FStep{MenuUp, Titania}})
	{
		INFO("to " << Step.To);
		Press(Walk, Step.Way);
		CHECK(Area(Walk) == Step.To);
	}
	CHECK_FALSE(World(Walk).Told().Level);
	Press(Walk, MenuConfirm);
	Walk.Run(60);
	REQUIRE(Walk.Scene->IsAway());
	CHECK(Area(Walk) == Titania);
	CHECK_FALSE(World(Walk).Closing());
}

TEST_CASE("The story's area is entered from the world where its round first begins, any other as it usually does",
	"[Games][Interface][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const int32 Character = GENERATE(PlayerCharacter::Gwendolyn, PlayerCharacter::Oswald, PlayerCharacter::Velvet);
	INFO("character " << Character);
	constexpr uint32 Chapter = 3;
	// From another of the chapter's rounds.
	const int32 Story = Character == PlayerCharacter::Gwendolyn ? Winterhorn : Character == PlayerCharacter::Oswald ? Elrit : Valentine;
	FRoundWalk Walk = FRoundWalk::Begun(Found, Character, Story, {}, {}, Chapter);
	CHECK(Walk.Scene->StoryNow().Act() == EAct::Entered);
	Walk.LeaveForWorld();
	Choosing(Walk);
	REQUIRE(Area(Walk) == Story);
	const float Near = World(Walk).Zoom();
	Press(Walk, MenuConfirm);
	Walk.Run(38);
	CHECK(Near < World(Walk).Zoom());
	REQUIRE(Arrives(Walk));
	CHECK(Walk.Scene->PlayedRound().Number == Story);
	CHECK(Walk.Scene->StoryNow().Act() == EAct::InArea);
	CHECK(Walk.Scene->MapStage() == Walk.Round().FirstBeginning().value_or(*Walk.Round().Beginning()));

	// Once she has been in it, it is begun as ever.
	Walk.Run(30);
	Walk.LeaveForWorld();
	Choosing(Walk);
	Press(Walk, MenuConfirm);
	REQUIRE(Arrives(Walk));
	CHECK(Walk.Scene->PlayedRound().Number == Story);
	CHECK(Walk.Scene->MapStage() == *Walk.Round().Beginning());
	CHECK(Walk.Scene->StoryNow().Act() == EAct::InArea);
}

TEST_CASE("A round keeps its chest keys till she is in it again, and her blessings end as she leaves it",
	"[Games][Interface][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr int32 Antidote = 375;
	const bool bFromHome = GENERATE(false, true);
	INFO((bFromHome ? "from its home" : "from afield"));
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE09", {}, 2);
	if (bFromHome)
	{
		const std::string Home = Walk.Round().Stages()[Walk.Round().Home().value()].Item->Label;
		Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, Home, {}, 2);
	}
	Walk.WinAll();
	Walk.Run(60);
	REQUIRE(Walk.Exits().MapStage().bJoinsHome == bFromHome);
	FRefinedPlayer& Her = Walk.Player();
	const auto Keys = [&] { return Walk.Player().Inventory.CountItem(ItemNumber::ChestKey); };
	REQUIRE(0 <= Her.StoreItem(ItemNumber::ChestKey, 0));
	REQUIRE(0 <= Her.StoreItem(ItemNumber::ChestKey, 0));
	REQUIRE(Keys() == 2);
	Her.UseItem({Antidote, 0, Her.Body.Motion.Position, 1.0f, &Her});
	REQUIRE(Her.HasEffect(EffectKind::Antidote));

	Walk.LeaveForWorld();
	CHECK_FALSE(Walk.Player().HasEffect(EffectKind::Antidote));
	// Out by the home they go along with her.
	CHECK(Keys() == (bFromHome ? 2u : 0u));
	CHECK(Walk.Player().Progress.ChestKeysOf(Elrit) == (bFromHome ? 0 : 2));
	Choosing(Walk);
	Press(Walk, MenuConfirm);
	REQUIRE(Arrives(Walk));
	REQUIRE(Walk.Scene->PlayedRound().Number == Elrit);
	REQUIRE_FALSE(Walk.Exits().MapStage().bJoinsHome);
	CHECK(Keys() == (bFromHome ? 0u : 2u));
}

TEST_CASE("A chapter gone through is chosen on the map and played in again", "[Games][Interface][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Winterhorn, {}, {}, 3);
	Walk.LeaveForWorld();
	Choosing(Walk);
	const FStory& Story = Walk.Scene->StoryNow();
	const FMessageDialog& Message = Walk.Screens().Message;

	// On from the chapter reached is the first, back from that the one reached: round and round.
	Press(Walk, MenuOther);
	CHECK(Story.Chapter() == 1);
	CHECK(Message.Message() == ChapterWords);
	Choosing(Walk);
	Press(Walk, MenuOption);
	CHECK(Story.Chapter() == 3);
	Choosing(Walk);
	Press(Walk, MenuOption);
	CHECK(Story.Chapter() == 2);
	Choosing(Walk);
	Press(Walk, MenuOption);
	CHECK(Story.Chapter() == 1);
	CHECK(Story.Reached() == 3);
	Choosing(Walk);

	// The choice stays on an area this chapter closes, and is refused there; another is gone to at the chapter's levels.
	REQUIRE(Area(Walk) == Winterhorn);
	REQUIRE(Story.Area(Winterhorn) == EAreaStands::Closed);
	Press(Walk, MenuConfirm);
	Walk.Run(50);
	REQUIRE(Walk.Scene->IsAway());
	Press(Walk, MenuDown);
	REQUIRE(Area(Walk) == Valentine);
	CHECK(World(Walk).Told().bStoryHere);
	Press(Walk, MenuConfirm);
	REQUIRE(Arrives(Walk));
	CHECK(Walk.Scene->PlayedRound().Number == Valentine);
	CHECK(Walk.Scene->MapStage() == *Walk.Round().Beginning());
	CHECK(Walk.Objects().Settings.StageLevel == 1);
	CHECK(Story.Chapter() == 1);
	CHECK(Story.Reached() == 3);
	CHECK(Story.Act() == EAct::Entered);

	// Its boss won over again, the next chapter's round, with the story where it was and no skills shown on the way.
	WinRound(Walk);
	REQUIRE(Walk.Until([&] { return Walk.Scene->PlayedRound().Number == Elrit; }, 200));
	CHECK(Walk.Scene->MapStage() == *Walk.Round().Home());
	CHECK(Story.Chapter() == 2);
	CHECK(Story.Reached() == 3);
}

TEST_CASE("Her base and the village are asked for by buttons of their own", "[Games][Interface][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const auto Ask = [](FRoundWalk& Walk, ELogicalInput Button, int32 Message, EAnswer Answer)
	{
		Press(Walk, Button);
		REQUIRE(Walk.Until([&] { return Walk.AsksByQuestion(); }, 10));
		CHECK(Walk.Screens().Question.Message() == Message);
		Walk.Answer(Answer);
	};
	SECTION("the base of the story's round, by its door to the world")
	{
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, {}, {}, 3);
		Walk.LeaveForWorld();
		Choosing(Walk);
		// The village is closed at this chapter.
		Press(Walk, MenuTriangle);
		Walk.Run(10);
		CHECK_FALSE(Walk.AsksByQuestion());
		Ask(Walk, MenuCancel, BaseQuestion, EAnswer::No);
		Walk.Run(60);
		REQUIRE(Walk.Scene->IsAway());
		Ask(Walk, MenuCancel, BaseQuestion, EAnswer::Yes);
		REQUIRE(Arrives(Walk));
		CHECK(Walk.Scene->PlayedRound().Number == Winterhorn);
		CHECK(Walk.Scene->MapStage() == *Walk.Round().Home());
	}
	SECTION("the village, told of once it is open")
	{
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, 4, {}, {}, 4);
		Walk.Player().Progress.TutorialsDone.set(0x17);
		Walk.LeaveForWorld();
		Walk.Run(3);
		CHECK(Walk.Screens().Message.Message() == VillageWords);
		Choosing(Walk);
		CHECK(Walk.Player().Progress.TutorialsDone.test(0x18));
		Ask(Walk, MenuTriangle, VillageQuestion, EAnswer::Yes);
		REQUIRE(Arrives(Walk));
		CHECK(Walk.Scene->PlayedRound().Number == FRoundMemory::Town);
		CHECK(Walk.Scene->StoryNow().Act() == EAct::Entered);
	}
	SECTION("Velvet's base is in the village")
	{
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Velvet, 7, {}, {}, 1);
		Walk.LeaveForWorld();
		Choosing(Walk);
		CHECK(World(Walk).Marker() == 17);
		Ask(Walk, MenuTriangle, VillageQuestion, EAnswer::Yes);
		REQUIRE(Arrives(Walk));
		CHECK(Walk.Scene->PlayedRound().Number == 7);
		CHECK(Walk.Scene->MapStage() == *Walk.Round().Home());
	}
}

TEST_CASE("The round's boss won over, the story goes on to the next chapter, what she has found shown first",
	"[Games][Interface][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, {}, {}, 2);
	Walk.Run(30);
	Walk.Player().HitPoints = 5;
	const bool bFound = GENERATE(false, true);
	if (bFound)
	{
		Walk.Player().Progress.Pending[0] = 1;
	}
	const FStory& Story = Walk.Scene->StoryNow();
	WinRound(Walk);
	REQUIRE(Walk.Until([&] { return Story.Chapter() == 3; }, 200));
	CHECK(Story.Reached() == 3);
	CHECK(Walk.Player().HitPoints == Walk.Player().MostHitPoints());
	if (Walk.Scene->IsAway())
	{
		CHECK(Walk.Screens().Skills != nullptr);
		CHECK(Walk.Scene->WorldMap() == nullptr);
		REQUIRE(CloseSkills(Walk));
		REQUIRE(Arrives(Walk));
	}
	CHECK(Walk.Scene->PlayedRound().Number == Winterhorn);
	CHECK(Walk.Scene->MapStage() == *Walk.Round().Home());
	CHECK(Story.Act() == EAct::Entered);
	CHECK(Walk.Objects().Settings.StageLevel == 3);
	CHECK(Walk.Screens().Skills == nullptr);
	CHECK(Walk.Until([&] { return Walk.Screens().Wipe.Idle(); }, 200));
}

TEST_CASE("The round won while she still holds up a find, nothing of that stands over the next chapter", "[Games][Interface][GameData]")
{
	constexpr int32 FoundPrism = 421;
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, {}, {}, 2);
	const FStageScreens& Screens = Walk.Screens();
	Walk.Run(30);
	REQUIRE(Walk.Player().ReceiveItem(FoundPrism, 0, Walk.Player().Body.Motion.Position));
	REQUIRE(Walk.Until([&] { return Screens.Message.Waits(); }, 900));
	REQUIRE(Walk.Player().Action() == PlayerAction::HoldingUpReward);
	REQUIRE(Screens.CockpitAway());

	// The last of its boss is over before she has let it be.
	WinRound(Walk);
	REQUIRE(Walk.Until([&] { return Walk.Scene->StoryNow().Chapter() == 3; }, 200));
	CHECK_FALSE(Screens.CockpitAway());
	REQUIRE(CloseSkills(Walk));
	REQUIRE(Arrives(Walk));
	Walk.Run(60);
	CHECK(Walk.Scene->PlayedRound().Number == Winterhorn);
	CHECK_FALSE(Screens.CockpitAway());
	CHECK(Screens.Message.Closed());
	CHECK_FALSE(Walk.Player().HoldsUpReward());
	CHECK(Walk.Player().Action() == PlayerAction::Idle);
}

TEST_CASE("The last chapter's end leads out to the world; Velvet's tells of the item boxes that will open", "[Games][Interface][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const bool bVelvet = GENERATE(false, true);
	FRoundWalk Walk = FRoundWalk::Begun(Found, bVelvet ? PlayerCharacter::Velvet : PlayerCharacter::Gwendolyn, bVelvet ? 4 : 7, {}, {},
		FStory::LastChapter);
	Walk.Run(30);
	WinRound(Walk);
	REQUIRE(Walk.Until([&] { return Walk.Scene->IsAway(); }, 200));
	if (bVelvet)
	{
		// Her last event leaves her two prophecies to read.
		constexpr int32 TextGot = 118;
		REQUIRE(Walk.Until([&] { return Walk.Screens().Message.Waits(); }, 60));
		CHECK(Walk.Screens().Message.Message() == TextGot);
		REQUIRE(Walk.CloseMessages(10));
		CHECK(Walk.Player().Progress.TextFound[4] == 1);
		CHECK(Walk.Player().Progress.TextFound[5] == 1);
	}
	CHECK(Walk.Scene->StoryNow().Act() == EAct::Over);
	REQUIRE(CloseSkills(Walk));
	if (bVelvet)
	{
		REQUIRE(Walk.Until([&] { return !Walk.Screens().Message.Gone(); }, 60));
		CHECK(Walk.Screens().Message.Message() == 0x199);
		CHECK(Walk.Scene->WorldMap() == nullptr);
		REQUIRE(Walk.ReadMessage(600));
	}
	REQUIRE(Walk.Until([&] { return Walk.Scene->WorldMap() != nullptr; }, 60));
	// They do once the last battles' book is seen in the attic.
	CHECK_FALSE(Walk.Player().Progress.bAllBoxesOpen);
	Choosing(Walk);
	// What the book's end brings her is given on the next stage she comes to, to be learned on her tree.
	Press(Walk, MenuConfirm);
	REQUIRE(Arrives(Walk));
	const FInventoryProgress& Progress = Walk.Player().Progress;
	CHECK(Progress.NextPendingSkill(Walk.Player().Character) == EncounterAcquisitionSlot(bVelvet ? 0x20F : 0x1AF));
}

TEST_CASE("The story's scenes play between the world and the round they lead to", "[Games][Interface][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr uint32 Chapter = 3;
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Winterhorn, {}, {}, Chapter, true);
	Walk.LeaveForWorld();
	Choosing(Walk);
	Walk.bWatchesScenes = true;
	CHECK_FALSE(Walk.Scene->TellsStory());
	Press(Walk, MenuConfirm);
	REQUIRE(Walk.Until([&] { return Walk.Scene->StoryScenes() != nullptr; }, 120));
	CHECK(Walk.Scene->IsAway());
	CHECK(Walk.Scene->TellsStory());
	// What the event brings is for after its scenes.
	CHECK(Walk.Scene->StoryNow().Act() == EAct::Entered);
	const auto Plays = [&] { return Walk.Scene->StoryScenes()->Playing() != nullptr && 100 <= Walk.Scene->StoryScenes()->Playing()->Clock(); };
	REQUIRE(Walk.Until(Plays, 2000));
	CHECK(Walk.Scene->StageSound()->Owner().IsVoicePlaying());

	// Ended by the player, it is the round's turn.
	Press(Walk, Pause);
	const FClassicScenes& Scenes = *Walk.Scene->StoryScenes();
	REQUIRE(Walk.Until([&] { return Scenes.Question() != nullptr && Scenes.Question()->IsOpen(); }, 120));
	CHECK_FALSE(Walk.Scene->TellsStory());
	Press(Walk, MenuUp);
	Press(Walk, MenuConfirm);
	REQUIRE(Walk.Until([&] { return Walk.Scene->StoryScenes() == nullptr; }, 300));
	CHECK(Walk.Scene->PlayedRound().Number == Winterhorn);
	// Its card comes first.
	CHECK(Walk.Scene->ShowsCard());
	REQUIRE(Walk.Until([&] { return !Walk.Scene->IsAway(); }, 600));
	CHECK(Walk.Scene->StoryNow().Act() == EAct::InArea);
	CHECK_FALSE(Walk.Scene->StageSound()->Owner().IsVoicePlaying());
	Walk.Run(120);
	CHECK(0 < Walk.Scene->StageSound()->Owner().MusicCue());
}

TEST_CASE("An event's scenes may be played on a round's stage, which is come to anew after them", "[Games][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit);
	Walk.Run(10);
	const std::size_t Stage = Walk.Scene->MapStage();
	Walk.bWatchesScenes = true;
	constexpr int32 BossOfTheFirst = 3;
	REQUIRE_FALSE(Walk.Scene->PlayStory(*Walk.Files, Walk.Platform, BossOfTheFirst));
	CHECK(Walk.Scene->IsAway());
	REQUIRE(Walk.Until([&] { return !Walk.Scene->IsAway(); }, 30000));
	CHECK(Walk.Scene->MapStage() == Stage);
	Walk.Run(60);
	CHECK(Walk.Screens().Wipe.Idle());
}
