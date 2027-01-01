#include "Simulation/Enemies/ElfKnight.h"
#include "Simulation/Enemies/Ooze.h"
#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Items/ItemUse.h"
#include "Simulation/Items/RewardChest.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/LeftThing.h"
#include "Simulation/Props/Livestock.h"
#include "Support/RoundWalk.h"

#include <map>
#include <set>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	/** The rounds by their areas of the world. */
	constexpr int32 Valentine = 1, Elrit = 2, Winterhorn = 3, Nebulapolis = 4, Ringford = 6, Endelphia = 7;

	/** The things of a kind lying about. */
	std::vector<const FRefinedObject*> Lying(const FRoundWalk& Walk, int32 Type)
	{
		std::vector<const FRefinedObject*> Found;
		for (const FRefinedObject* Object : Walk.Objects().Objects())
		{
			if (Object->ObjectType == Type && !Object->Ended())
			{
				Found.push_back(Object);
			}
		}
		return Found;
	}
}

TEST_CASE("A potion turns every other item lying about into drops, or into phozons", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr int32 IntoDrops = 384, IntoPhozons = 388, Turned = 6, Mulberry = 47;
	for (const int32 Potion : {IntoDrops, IntoPhozons})
	{
		INFO("potion " << Potion);
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE09");
		Walk.Run(60);
		const std::array<float, 2> Place = Walk.Player().Body.Motion.Position;
		REQUIRE(Walk.Player().Objects->MakeWorldItem(Turned, 4, {Place[0] + 300.0f, Place[1] - 100.0f}, {0.0f, 0.0f}));
		REQUIRE(Walk.Player().Objects->MakeWorldItem(Mulberry, 0, {Place[0] + 400.0f, Place[1] - 100.0f}, {0.0f, 0.0f}));
		Walk.Run(120);
		const auto Count = [&](int32 Item)
		{
			return std::ranges::count_if(Lying(Walk, FWorldItem::Type), [Item](const FRefinedObject* Object)
			{
				return static_cast<const FWorldItem*>(Object)->Item() == Item;
			});
		};
		REQUIRE(Count(Turned) == 1);
		const std::size_t Before = Lying(Walk, FWorldItem::Type).size();
		const uint32 Phozons = Walk.Objects().Phozons().TakenInAll();

		constexpr int8 Grade = 4;
		Walk.Player().UseItem({Potion, Grade});
		Walk.Run(2);
		CHECK(Count(Turned) == 0);
		// An item of no table of its own stays as it was.
		CHECK(Count(Mulberry) == 1);
		if (Potion == IntoPhozons)
		{
			CHECK(Walk.Objects().Phozons().TakenInAll() > Phozons);
			CHECK(Lying(Walk, FWorldItem::Type).size() == Before - 1);
		}
	}
}

TEST_CASE("A potion's oozes fight on her side, eight at a time", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr int32 Ooze = 403, Most = 8;
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE09");
	Walk.Run(60);
	FRefinedPlayer& Her = Walk.Player();
	const std::array<float, 2> Place = Her.Body.Motion.Position;
	const auto About = [&]
	{
		std::vector<const FRefinedObject*> Oozes = Lying(Walk, FOoze::Type);
		std::erase_if(Oozes, [](const FRefinedObject* Each) { return Each->HitPoints == 0; });
		return Oozes;
	};
	const auto Pour = [&] { Her.UseItem({Ooze, 4, {Place[0] + 200.0f, Place[1]}, 1.0f, &Her}); };
	Pour();
	Walk.Run(30);
	REQUIRE(About().size() == 1);
	CHECK(About().front()->Group == Her.Group);
	CHECK(About().front()->Variant == FOoze::Poured);

	// A foe beside it, and she does nothing herself: they set upon each other.
	REQUIRE_FALSE(Walk.Scene->AddEnemy(*Walk.Files, Walk.Platform, FElfKnight::Type, 0, Place[0] - 600.0f, Place[1], 1.0f));
	const std::vector<const FRefinedObject*> Knights = Lying(Walk, FElfKnight::Type);
	REQUIRE(Knights.size() == 1);
	const auto Holds = [&]
	{
		return std::ranges::any_of(About(), [](const FRefinedObject* Each) { return Each->HeldBody() != nullptr; });
	};
	CHECK(Walk.Until(Holds, 2400));

	for (int32 Count = 0; Count < Most + 3; ++Count)
	{
		Pour();
		Walk.Run(20);
		CHECK(About().size() <= static_cast<std::size_t>(Most));
	}
	CHECK(static_cast<std::size_t>(Most) - 2 < About().size());
}

TEST_CASE("A round is walked from stage to stage by its exits", "[Games][GameData]")
{
	struct FWalked
	{
		EReleaseId Release;
		int32 Character, Number;
	};
	const FWalked Case = GENERATE(
		FWalked{EReleaseId::PlayStation4Europe, PlayerCharacter::Gwendolyn, Elrit},
		FWalked{EReleaseId::PlayStation4Europe, PlayerCharacter::Cornelius, Nebulapolis},
		FWalked{EReleaseId::PlayStation4Europe, PlayerCharacter::Mercedes, Winterhorn},
		FWalked{EReleaseId::PlayStation4Europe, PlayerCharacter::Oswald, Elrit},
		FWalked{EReleaseId::PlayStation4Europe, PlayerCharacter::Velvet, Endelphia},
		FWalked{EReleaseId::PlayStation3America, PlayerCharacter::Gwendolyn, Elrit});
	PSYPHER_REQUIRE_RELEASE(Found, Case.Release);
	FRoundWalk Walk = FRoundWalk::Begun(Found, Case.Character, Case.Number);
	REQUIRE(Walk.Scene->MapStage() == Walk.Round().Beginning());

	std::map<std::size_t, int32> Visits{{Walk.Scene->MapStage(), 1}};
	for (int32 Crossing = 0; Crossing < 12; ++Crossing)
	{
		Walk.WinAll();
		Walk.Run(60);
		// Toward the stage she has been on least.
		const FStageExit* Next = nullptr;
		const auto Been = [&](const FStageExit& Exit) { return Visits[*Walk.Round().StageBehind(*Exit.Door)]; };
		for (const FStageExit& Exit : Walk.Exits().All())
		{
			const FMapPortalFields* Door = Walk.Exits().Door(Exit);
			if (Door != nullptr && Door->PortalDst == PortalLeads::Stage && Walk.Exits().Behind(Exit) != nullptr
				&& Exit.Portal->PortalType != PortalKind::Point && Walk.Exits().Open(Exit)
				&& (Next == nullptr || Been(Exit) < Been(*Next)))
			{
				Next = &Exit;
			}
		}
		REQUIRE(Next);
		const std::size_t Door = *Next->Door, Peer = *Walk.Round().Doors()[Door].Peer;
		INFO(RoundFile(Case.Character, Case.Number) << " from " << Walk.Label() << " by " << Walk.Round().Doors()[Door].Fields->PortalLabel);
		REQUIRE(Walk.GoOut(*Next));
		REQUIRE(Walk.Scene->MapStage() == Walk.Round().Doors()[Peer].Stage);
		++Visits[Walk.Scene->MapStage()];

		// She comes out by the door at the other end of the way, on the stage's ground.
		const FStageExit* CameOut = Walk.Exits().Of(Peer);
		REQUIRE(CameOut);
		const std::array<float, 2> Place = Walk.Player().Body.Motion.Position;
		if (CameOut->Portal->PortalType != PortalKind::Pit)
		{
			CHECK(std::abs(Place[0] - CameOut->Portal->CheckPos[0]) <= 60.0f);
		}
		const FStageCameraBounds& Bounds = Walk.Scene->Layout().Bounds;
		Walk.Run(60);
		CHECK(Walk.Player().Body.Motion.Position[1] <= Bounds.Bottom + 200.0f);
	}
	CHECK(6 <= Visits.size());
}

TEST_CASE("An edge of the stage is walked through, the screen wiped the way she goes", "[Games][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE09", "PORTAL00");
	const FScreenWipe& Wipe = Walk.Screens().Wipe;
	CHECK(Walk.Player().Facing() < 0.0f);
	Walk.Run(30);
	// A dropped picture leaves its place to the next: those that hold one count.
	const auto Kept = [&Walk] { return std::ranges::count_if(Walk.Scene->Pictures().Sets, [](const auto& Set) { return !Set.empty(); }); };
	const std::size_t Objects = Walk.Objects().Objects().size();
	const std::ptrdiff_t Pictures = Kept();

	// Standing at it is not enough.
	Walk.StandAt(Walk.Exit("PORTAL01"));
	Walk.Run(60);
	CHECK(Walk.Player().ExitInReach() == nullptr);
	CHECK(Wipe.Idle());

	REQUIRE(Walk.Until([&] { return Wipe.Playing() != -1; }, 60, {ELogicalInput::Left}));
	CHECK_FALSE(Wipe.Mirrored());
	const int32 ClosingByEdge = Wipe.Playing();
	// The stage goes on under it, and neither question nor map comes up.
	CHECK_FALSE(Walk.AsksByQuestion());
	CHECK_FALSE(Walk.AsksByMap());
	const std::array<float, 2> Before = Walk.Player().Body.Motion.Position;
	Walk.Run(5, {ELogicalInput::Left});
	CHECK(Walk.Player().Body.Motion.Position[0] <= Before[0]);

	// She comes in by the right edge of the next, going the same way.
	REQUIRE(Walk.Until([&] { return Walk.Label() == "MAPSTAGE02"; }, 120, {ELogicalInput::Left}));
	CHECK(Walk.Player().Facing() < 0.0f);
	CHECK(Walk.Player().Body.Motion.Position[0] == Walk.Exit("PORTAL00").Portal->CheckPos[0] - 50.0f);
	REQUIRE(Walk.Until([&] { return Wipe.Playing() != ClosingByEdge; }, 5));
	CHECK(Wipe.Mirrored());
	REQUIRE(Walk.Until([&] { return Wipe.Idle(); }, 120));

	// Back, and no more is kept of either stage than was there at first.
	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL00")));
	REQUIRE(Walk.Label() == "MAPSTAGE09");
	CHECK(0.0f < Walk.Player().Facing());
	Walk.Run(60);
	CHECK(Walk.Objects().Objects().size() == Objects);
	CHECK(Kept() == Pictures);
}

TEST_CASE("A door is looked at on the round's map before she goes through it", "[Games][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE22");
	Walk.StandAt(Walk.Exit("PORTAL01"));
	REQUIRE(Walk.Until([&] { return Walk.Player().ExitInReach() != nullptr; }, 60));
	const FRoundMapScreen& Map = Walk.Screens().Map;

	// Held up, the map stays, and the stage waits behind it; let go, it goes.
	const std::initializer_list<ELogicalInput> Up{ELogicalInput::Up, ELogicalInput::MenuUp};
	REQUIRE(Walk.Until([&] { return Walk.AsksByMap(); }, 30, Up));
	Walk.Run(60, Up);
	CHECK(Walk.AsksByMap());
	CHECK(Map.ExitKind() == PortalKind::Door);
	CHECK(Map.Middle() == Walk.Exits().MapStage().Fields->Pos);
	REQUIRE(Walk.Until([&] { return !Walk.AsksByMap(); }, 60));
	Walk.Run(60);
	CHECK(Walk.Label() == "MAPSTAGE22");
	CHECK(Walk.Player().Action() == PlayerAction::Idle);

	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL01")));
	CHECK(Walk.Label() == "MAPSTAGE23");
}

TEST_CASE("The round's map is called up and sent away over the stage", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const auto Shows = [](const FRoundWalk& Walk) { return Walk.Screens().Map.Use() == FRoundMapScreen::EUse::Shown; };
	{
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE22");
		Walk.Run(30);
		Walk.Run(1, {ELogicalInput::Map});
		REQUIRE(Walk.Until([&] { return Shows(Walk); }, 10));
		// She goes on walking under it.
		const float Before = Walk.Player().Body.Motion.Position[0];
		Walk.Run(30, {ELogicalInput::Left});
		CHECK(Walk.Player().Body.Motion.Position[0] < Before);
		CHECK(Shows(Walk));
		Walk.Run(1, {ELogicalInput::Map});
		CHECK(Walk.Until([&] { return Walk.Screens().Map.Use() == FRoundMapScreen::EUse::None; }, 40));
	}
	// On a stage joined to the round's home it does not come up.
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE17");
	REQUIRE(Walk.Exits().MapStage().bJoinsHome);
	Walk.Run(30);
	for (const ELogicalInput Button : {ELogicalInput::Map, ELogicalInput::MapGlance})
	{
		Walk.Run(1, {Button});
		Walk.Run(20);
		CHECK(Walk.Screens().Map.Closed());
	}
}

TEST_CASE("The round's map goes with the stage it was called up on", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	// An edge of the stage is gone out by with it up: nothing is asked there.
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Valentine, "MAPSTAGE08");
	REQUIRE_FALSE(Walk.Exits().MapStage().bJoinsHome);
	Walk.Run(30);
	Walk.Run(1, {ELogicalInput::Map});
	REQUIRE(Walk.Until([&] { return Walk.Screens().Map.Use() == FRoundMapScreen::EUse::Shown; }, 10));
	const auto Way = std::ranges::find_if(Walk.Exits().All(), [&Walk](const FStageExit& Exit)
	{
		const int32 Kind = Exit.Portal->PortalType;
		return (Kind == PortalKind::LeftEdge || Kind == PortalKind::RightEdge) && Walk.Exits().Open(Exit)
			&& Walk.Exits().Behind(Exit) != nullptr;
	});
	REQUIRE(Way != Walk.Exits().All().end());
	REQUIRE(Walk.GoOut(*Way));
	CHECK(Walk.Label() != "MAPSTAGE08");
	Walk.Run(2);
	CHECK(Walk.Screens().Map.Closed());
}

TEST_CASE("The right stick brings up the round's map at a glance, which fades once she has moved a while", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	using EUse = FRoundMapScreen::EUse;
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE22");
	const FRoundMapScreen& Map = Walk.Screens().Map;
	Walk.Run(30);
	Walk.Run(1, {ELogicalInput::MapGlance});
	REQUIRE(Walk.Until([&] { return Map.Use() == EUse::Glanced; }, 10));

	// While she stands it stays whole.
	Walk.Run(90);
	CHECK(Map.Use() == EUse::Glanced);
	CHECK(Map.Opacity() == 1.0f);

	// Walking, it fades from her 26th frame on and goes 14 frames later.
	int32 Frames = 0;
	float Least = 1.0f;
	for (; Frames < 120 && Map.Use() == EUse::Glanced; ++Frames)
	{
		Walk.Run(1, {ELogicalInput::Left});
		Least = std::min(Least, Map.Opacity());
	}
	CHECK(Map.Use() == EUse::None);
	CHECK(Least < 0.1f);
	CHECK(26 + 13 <= Frames);
	CHECK(Frames <= 26 + 18);
}

TEST_CASE("A door is taken with the round's map up already", "[Games][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	using EUse = FRoundMapScreen::EUse;
	const auto [CalledUp, Use] = GENERATE(std::pair{ELogicalInput::Map, EUse::Shown}, std::pair{ELogicalInput::MapGlance, EUse::Glanced});
	const auto CallUp = [CalledUp, Use](FRoundWalk& Walk)
	{
		Walk.Run(30);
		Walk.Run(1, {CalledUp});
		REQUIRE(Walk.Until([&] { return Walk.Screens().Map.Use() == Use; }, 10));
	};
	SECTION("A door of the round asks by it, and lets her go again")
	{
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE22");
		CallUp(Walk);
		Walk.StandAt(Walk.Exit("PORTAL01"));
		REQUIRE(Walk.Until([&] { return Walk.Player().ExitInReach() != nullptr; }, 60));
		REQUIRE(Walk.Until([&] { return Walk.AsksByMap(); }, 30, {ELogicalInput::Up, ELogicalInput::MenuUp}));
		CHECK(Walk.Screens().Map.Middle() == Walk.Exits().MapStage().Fields->Pos);
		REQUIRE(Walk.Until([&] { return Walk.Screens().Map.Closed() && !Walk.Player().bHeldForMenu; }, 60));
		CHECK(Walk.Label() == "MAPSTAGE22");
		REQUIRE(Walk.GoOut(Walk.Exit("PORTAL01")));
		CHECK(Walk.Label() == "MAPSTAGE23");
	}
	SECTION("Beside the round's home, where it does not come up, the village's door opens at once")
	{
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Nebulapolis, "MAPSTAGE03");
		REQUIRE(Walk.Exits().MapStage().bJoinsHome);
		Walk.Run(30);
		Walk.Run(1, {CalledUp});
		REQUIRE(Walk.GoOut(Walk.Exit("PORTAL02")));
		CHECK(Walk.Scene->PlayedRound().Number == FRoundMemory::Town);
	}
}

TEST_CASE("The view over the round's map goes the way the right stick is pushed", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE22");
	const FRoundMapScreen& Map = Walk.Screens().Map;
	Walk.Run(30);
	Walk.Run(1, {ELogicalInput::Map});
	REQUIRE(Walk.Until([&] { return Map.Running() && Map.Use() == FRoundMapScreen::EUse::Shown; }, 60));
	/** How far the middle goes as the stick is pushed once. */
	const auto Pushed = [&](float Right, float Down)
	{
		const std::array<float, 2> Before = Map.Middle();
		FPadState Pad;
		Pad.Push(EPadAxis::RightX, Right);
		Pad.Push(EPadAxis::RightY, Down);
		Walk.Play(1, Pad);
		return std::array{Map.Middle()[0] - Before[0], Map.Middle()[1] - Before[1]};
	};
	CHECK(Pushed(0.0f, -1.0f) == std::array{0.0f, -9.0f});
	CHECK(Pushed(0.0f, 1.0f) == std::array{0.0f, 9.0f});
	CHECK(Pushed(1.0f, 0.0f) == std::array{9.0f, 0.0f});
}

TEST_CASE("The light at an exit stands on the lane of the floor below it, from the first frame on", "[Games][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	int32 Lights = 0;
	for (const auto& [Number, Stage] : {std::pair{Elrit, "MAPSTAGE01"}, {Winterhorn, "MAPSTAGE06"}, {Nebulapolis, "MAPSTAGE37"}, {Nebulapolis, "MAPSTAGE03"}})
	{
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Number, Stage);
		Walk.Run(40);
		const FStageCameraLayout& Layout = Walk.Objects().Stage();
		for (const FStageExit& Exit : Walk.Exits().All())
		{
			if (!Exit.Door || !Walk.Exits().Lit(Exit) || !Walk.Exits().Open(Exit) || !Walk.Exits().Told(Exit))
			{
				continue;
			}
			FStageFloorContact Ground;
			REQUIRE(Layout.Floors);
			Layout.Floors->HeightAt(Exit.Portal->CheckPos[0], Exit.Portal->CheckPos[1], {}, &Ground);
			INFO(Number << " " << Stage << " " << Exit.Portal->CheckPos[0] << " floor's " << Ground.FloorView << " hers " << Layout.CharacterView.value_or(0));
			std::set<std::size_t> In;
			for (std::size_t View = 0; View < Walk.Frame.Views().size(); ++View)
			{
				for (const Presentation::FDisplayItem& Item : Walk.Frame.Views()[View].Items)
				{
					const auto* const Sprite = std::get_if<Presentation::FSpriteDrawItem>(&Item);
					if (Sprite != nullptr && Sprite->World.Rows[3][0] == Exit.Portal->CheckPos[0]
						&& Sprite->World.Rows[3][1] == Exit.Portal->CheckPos[1])
					{
						In.insert(View);
					}
				}
			}
			CHECK(In == std::set{static_cast<std::size_t>(Ground.FloorView)});
			CHECK(Ground.FloorView == static_cast<int16>(Layout.CharacterView.value_or(0)));
			++Lights;
		}
	}
	CHECK(4 <= Lights);
}

TEST_CASE("Before the round's boss, and before the round is left, she is asked", "[Games][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	using EAnswer = FQuestionDialog::EAnswer;
	SECTION("the boss")
	{
		// The story has come to this round's boss, in its second chapter.
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE01", {}, 2);
		REQUIRE(Walk.Objects().Settings.BossRound == Elrit);
		REQUIRE(Walk.Until([&] { return Walk.Screens().Banner.Playing() != -1; }, 120));
		Walk.StandAt(Walk.Exit("PORTAL02"));
		REQUIRE(Walk.Until([&] { return Walk.AsksByQuestion(); }, 60, {ELogicalInput::Right}));
		CHECK(Walk.Screens().Banner.Playing() == -1);
		CHECK(Walk.Screens().Question.Message() == 0x83);
		Walk.Answer(EAnswer::No);
		REQUIRE(Walk.Until([&] { return !Walk.AsksByQuestion(); }, 60));
		Walk.Run(60);
		CHECK(Walk.Label() == "MAPSTAGE01");

		REQUIRE(Walk.GoOut(Walk.Exit("PORTAL02")));
		CHECK(Walk.Label() == "MAPSTAGE33");
		CHECK(Walk.Objects().BattleDelayed);
	}
	SECTION("the boss, on a save that has not been told of saving")
	{
		// The tip comes first, the stage held under it, and the question once it is read.
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE01", {}, 2);
		ForgetTip(Walk.Player(), Tip::SaveFirst);
		REQUIRE(Walk.Until([&] { return Walk.Screens().Banner.Playing() != -1; }, 120));
		Walk.StandAt(Walk.Exit("PORTAL02"));
		REQUIRE(Walk.Until([&] { return !Walk.Screens().Message.Gone(); }, 60, {ELogicalInput::Right}));
		CHECK(Walk.Objects().Tips.Current() == Tip::SaveFirst);
		CHECK(ToldTip(Walk.Player(), Tip::SaveFirst));
		const std::array<float, 2> Held = Walk.Player().Body.Motion.Position;
		Walk.Run(20, {ELogicalInput::Right});
		CHECK(Walk.Player().Body.Motion.Position == Held);
		CHECK_FALSE(Walk.AsksByQuestion());
		REQUIRE(Walk.ReadMessage(600));
		REQUIRE(Walk.Until([&] { return Walk.AsksByQuestion(); }, 60));
		CHECK(Walk.Screens().Question.Message() == 0x83);
	}
	SECTION("the base")
	{
		// The first chapter's boss is Valentine's: the way to this round's leads to the base there.
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE01", {}, 1);
		REQUIRE(Walk.Objects().Settings.BossRound == Valentine);
		Walk.StandAt(Walk.Exit("PORTAL02"));
		REQUIRE(Walk.Until([&] { return Walk.AsksByQuestion(); }, 60, {ELogicalInput::Right}));
		CHECK(Walk.Screens().Question.Message() == 0x84);
		Walk.Answer(EAnswer::Yes);
		REQUIRE(Walk.Until([&] { return Walk.Scene->PlayedRound().Number == Valentine; }, 120));
		CHECK(Walk.Scene->MapStage() == Walk.Round().Home());
		CHECK(Walk.Exits().MapStage().Fields->HomePoint);
		Walk.Run(2);
		const FStageExit* At = nullptr;
		for (const FStageExit& Exit : Walk.Exits().All())
		{
			const FMapPortalFields* Door = Walk.Exits().Door(Exit);
			At = Door != nullptr && Door->PortalDst == PortalLeads::World ? &Exit : At;
		}
		REQUIRE(At);
		CHECK(std::abs(Walk.Player().Body.Motion.Position[0] - At->Portal->CheckPos[0]) <= 60.0f);
	}
	SECTION("the world")
	{
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit);
		Walk.StandAt(Walk.Exit("PORTAL01"));
		REQUIRE(Walk.Until([&] { return Walk.AsksByQuestion(); }, 60, {ELogicalInput::Left}));
		CHECK(Walk.Screens().Question.Message() == 0x82);
		// It begins on the answer that keeps her there.
		Walk.Run(40);
		Walk.Run(1, {ELogicalInput::MenuConfirm});
		REQUIRE(Walk.Until([&] { return !Walk.AsksByQuestion(); }, 60));
		CHECK(Walk.Screens().Question.Answer() == EAnswer::No);
		CHECK_FALSE(Walk.Scene->IsAway());

		REQUIRE(Walk.GoOut(Walk.Exit("PORTAL01")));
		CHECK(Walk.Scene->IsAway());
	}
}

TEST_CASE("A check point is known from when she first stands at it", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE00", "PORTAL00");
	const FRoundMemory& Memory = Walk.Scene->Memory();
	Walk.Run(60);
	CHECK_FALSE(Memory.HasCheckPoint(PlayerCharacter::Gwendolyn, Elrit, 1));
	const std::size_t Effects = Walk.Player().Objects->Effects().All().size();
	Walk.StandAt(Walk.Exit("PORTAL02"));
	Walk.Run(5);
	CHECK(Memory.HasCheckPoint(PlayerCharacter::Gwendolyn, Elrit, 1));
	CHECK(Memory.HasCheckPoint(PlayerCharacter::Gwendolyn, Elrit, 0));
	CHECK_FALSE(Memory.HasCheckPoint(PlayerCharacter::Gwendolyn, Elrit, 2));
	CHECK(Effects < Walk.Player().Objects->Effects().All().size());
}

TEST_CASE("The button that confirms works a check point, and is no jump there", "[Games][GameData]")
{
	const bool bCrossTakes = GENERATE(false, true);
	CAPTURE(bCrossTakes);
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE00", "PORTAL00");
	Walk.Scene->Objects()->Settings().Options.Port.CrossTakes = bCrossTakes;
	Walk.Run(60);
	Walk.StandAt(Walk.Exit("PORTAL02"));
	Walk.Run(5);
	const float Floor = Walk.Player().Body.Motion.Position[1];
	FPadState Pad;
	Pad.Hold(EPadButton::Up);
	Pad.Hold(bCrossTakes ? EPadButton::Cross : EPadButton::Circle);
	bool bCame = false;
	for (int32 Frame = 0; Frame < 30; ++Frame)
	{
		Walk.Play(1, Pad);
		bCame |= Walk.Screens().CheckPoints.Running();
		CHECK(Walk.Player().Body.Motion.Position[1] == Floor);
	}
	CHECK(bCame);
	// The signs on the way name the button that takes, whichever it is; the results are closed by circle itself.
	const auto Lines = Walk.Scene->Objects()->Artwork().Lines;
	for (const std::size_t Line : {719, 720, 721, 722, 723, 740, 742, 750, 752}) { CHECK(Lines[Line].find("@#(100)") != std::string::npos); }
	for (const std::size_t Line : {800, 801}) { CHECK(Lines[Line].find("@#(0)") != std::string::npos); }
}

TEST_CASE("She travels to a check point she knows from another or from the round's map", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE00", "PORTAL00");
	const FCheckPointScreen& Travel = Walk.Screens().CheckPoints;
	const FRoundMapScreen& Map = Walk.Screens().Map;
	const auto StageOf = [&Walk](std::size_t Stage) { return Walk.Round().Stages()[Stage].Item->Label; };
	const auto ShowMap = [&Walk, &Map]
	{
		Walk.Run(2);
		Walk.Run(1, {ELogicalInput::Map});
		return Walk.Until([&] { return Map.Use() == FRoundMapScreen::EUse::Shown; }, 10);
	};
	const auto HideMap = [&Walk, &Map]
	{
		Walk.Run(2);
		Walk.Run(1, {ELogicalInput::Map});
		return Walk.Until([&] { return Map.Use() == FRoundMapScreen::EUse::None; }, 40);
	};
	REQUIRE_FALSE(Walk.Exits().MapStage().bJoinsHome);
	CHECK(Walk.Round().CheckPoint(1) == Walk.Round().DoorOf(Walk.Scene->MapStage(), "PORTAL02"));
	Walk.Run(60);

	// Only a check point she knew as she came onto the stage puts the way to them on its map.
	REQUIRE(ShowMap());
	CHECK_FALSE(Map.OffersCheckPoints());
	REQUIRE(HideMap());
	Walk.StandAt(Walk.Exit("PORTAL02"));
	Walk.Run(5);
	REQUIRE(Walk.Scene->Memory().HasCheckPoint(PlayerCharacter::Gwendolyn, Elrit, 1));
	REQUIRE(ShowMap());
	CHECK_FALSE(Map.OffersCheckPoints());
	REQUIRE(HideMap());

	// Up with the button at one: the cursor begins on her own stage's, which may not be taken.
	Walk.Run(1, {ELogicalInput::Up, ELogicalInput::Interact});
	REQUIRE(Walk.Until([&] { return Travel.Running(); }, 10));
	Walk.Run(5);
	CHECK(Walk.Player().bHeldForMenu);
	CHECK(StageOf(Travel.Here()) == "MAPSTAGE00");
	CHECK(Travel.Cursor() == Travel.Here());
	Walk.Run(1, {ELogicalInput::MenuConfirm});
	Walk.Run(5);
	CHECK(Travel.Running());
	CHECK_FALSE(Travel.Offered());

	// Left on the map, the only other she knows: the round's beginning; taken, she comes out of it.
	Walk.Run(1, {ELogicalInput::MenuLeft});
	Walk.Run(2);
	CHECK(StageOf(Travel.Cursor()) == "MAPSTAGE21");
	CHECK(Travel.Offered());
	Walk.Run(1, {ELogicalInput::MenuConfirm});
	REQUIRE(Walk.Until([&] { return Walk.Label() == "MAPSTAGE21"; }, 200));
	CHECK(Travel.Chosen() == 0);
	CHECK(Walk.Player().Body.Motion.Position[0] == Walk.Exit("PORTAL00").Portal->CheckPos[0]);
	Walk.Run(60);

	// From the map over the stage, now that she knew them as she came: right, back to the other, and sent away.
	REQUIRE(ShowMap());
	CHECK(Map.OffersCheckPoints());
	Walk.Run(1, {ELogicalInput::MenuEquip});
	REQUIRE(Walk.Until([&] { return Travel.Running(); }, 10));
	CHECK(Map.WentToCheckPoints());
	CHECK(Map.Use() == FRoundMapScreen::EUse::None);
	Walk.Run(5);
	Walk.Run(1, {ELogicalInput::MenuRight});
	Walk.Run(2);
	CHECK(StageOf(Travel.Cursor()) == "MAPSTAGE00");
	Walk.Run(1, {ELogicalInput::MenuCancel});
	REQUIRE(Walk.Until([&] { return Travel.Closed(); }, 10));
	CHECK_FALSE(Travel.Chosen());
	Walk.Run(60);
	CHECK(Walk.Label() == "MAPSTAGE21");
	CHECK_FALSE(Walk.Player().bHeldForMenu);

	// While the map is up its button goes for the check points; put away in whichever way, it is the pause menu's again.
	const auto Pauses = [&Walk]
	{
		Walk.Run(2);
		Walk.Run(1, {ELogicalInput::Pause, ELogicalInput::MenuEquip});
		const FPauseMenu& Pause = Walk.Screens().Pause;
		const bool bOpened = Walk.Until([&] { return Pause.Running() && Pause.Sequence.Steps()[1] == 1; }, 120);
		Walk.Run(2);
		Walk.Run(1, {ELogicalInput::Pause});
		return bOpened && Walk.Until([&] { return Pause.Closed() && !Walk.Player().bHeldForMenu; }, 120);
	};
	CHECK(Pauses());
	REQUIRE(ShowMap());
	REQUIRE(Map.OffersCheckPoints());
	REQUIRE(HideMap());
	CHECK(Pauses());
	Walk.Run(1, {ELogicalInput::MapGlance});
	REQUIRE(Walk.Until([&] { return Map.Use() == FRoundMapScreen::EUse::Glanced && Map.OffersCheckPoints(); }, 10));
	REQUIRE(Walk.Until([&] { return Map.Use() == FRoundMapScreen::EUse::None; }, 120, {ELogicalInput::Right}));
	CHECK(Pauses());
}

TEST_CASE("What she leaves on a stage lies there when she comes back", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE09");
	Walk.Run(60);
	const std::size_t Before = Lying(Walk, FWorldItem::Type).size();
	constexpr int32 Mulberry = 47;
	constexpr int8 Grade = 3;
	const std::array<float, 2> Place = Walk.Player().Body.Motion.Position;
	REQUIRE(Walk.Player().Objects->MakeWorldItem(Mulberry, Grade, {Place[0] + 400.0f, Place[1] - 100.0f}, {0.0f, 0.0f}));
	Walk.Run(120);
	const auto Left = Lying(Walk, FWorldItem::Type);
	REQUIRE(Left.size() == Before + 1);
	const std::array<float, 2> Lay = Left.back()->Body.Motion.Position;

	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL01")));
	REQUIRE(Walk.Label() == "MAPSTAGE02");
	for (const FRefinedObject* Object : Lying(Walk, FWorldItem::Type))
	{
		CHECK(static_cast<const FWorldItem*>(Object)->Item() != Mulberry);
	}
	Walk.Run(30);
	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL00")));
	REQUIRE(Walk.Label() == "MAPSTAGE09");
	Walk.Run(30);
	const auto Back = Lying(Walk, FWorldItem::Type);
	REQUIRE(Back.size() == Before + 1);
	const auto Again = std::ranges::find_if(Back, [](const FRefinedObject* Object)
	{
		return static_cast<const FWorldItem*>(Object)->Item() == Mulberry;
	});
	REQUIRE(Again != Back.end());
	CHECK(static_cast<const FWorldItem*>(*Again)->Grade() == Grade);
	CHECK(std::abs((*Again)->Body.Motion.Position[0] - Lay[0]) < 1.0f);
	CHECK(std::abs((*Again)->Body.Motion.Position[1] - Lay[1]) < 2.0f);
}

TEST_CASE("The round remembers all she leaves, or the original's last 64 things", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const auto Setting = GENERATE(ELeftThings::Original, ELeftThings::All);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE09");
	FRefinedObjects& Objects = *Walk.Player().Objects;
	CHECK(Objects.Settings.LeftThings == ELeftThings::All);
	Objects.Settings.LeftThings = Setting;
	constexpr int32 Mulberry = 47;
	constexpr std::ptrdiff_t Laid = 20;
	const auto LayOut = [&]
	{
		const std::array<float, 2> Place = Walk.Player().Body.Motion.Position;
		for (std::ptrdiff_t Each = 0; Each < Laid; ++Each)
		{
			REQUIRE(Walk.Player().Objects->MakeWorldItem(Mulberry, 0, {Place[0] + 10.0f * static_cast<float>(Each), Place[1] - 100.0f}, {0.0f, 0.0f}));
		}
		Walk.Run(120);
	};
	const auto Mulberries = [&]
	{
		return std::ranges::count_if(Lying(Walk, FWorldItem::Type), [](const FRefinedObject* Object)
		{
			return static_cast<const FWorldItem*>(Object)->Item() == Mulberry;
		});
	};
	LayOut();
	REQUIRE(Mulberries() == Laid);
	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL01")));
	REQUIRE(Mulberries() == 0);

	// As much again left on four other stages since.
	LayOut();
	constexpr std::size_t Others = 4, Elsewhere = 1000;
	FRoundMemory& Memory = Walk.Exits().Memory;
	const std::size_t First = Memory.Left().size();
	std::size_t Each = 0;
	for (std::size_t Other = 0; Other < Others; ++Other)
	{
		Memory.Keep(Walk.Objects(), Elsewhere + Other);
		Each = Other == 0 ? Memory.Left().size() - First : Each;
	}
	REQUIRE(static_cast<std::size_t>(Laid) <= Each);
	const bool bAll = Setting == ELeftThings::All;
	CHECK(Memory.Left().size() == (bAll ? First + Others * Each : FRoundMemory::MostLeft));

	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL00")));
	REQUIRE(Walk.Label() == "MAPSTAGE09");
	CHECK(Mulberries() == (bAll ? Laid : 0));
}

TEST_CASE("A battle won is over for as long as she stays in the round", "[Games][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	constexpr int32 BattleBegun = 305;
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE08", "PORTAL00");
	const auto Held = [&] { return Walk.Scene->Objects()->Arrangement()->State().HoldsDoors(); };
	REQUIRE(Walk.Until([&] { return Walk.Screens().Banner.Playing() != -1; }, 120));
	CHECK(Walk.Screens().Banner.Playing() == BattleBegun);
	CHECK(Walk.Objects().BattleDelayed);
	REQUIRE(Held());
	Walk.StandAt(Walk.Exit("PORTAL00"));
	CHECK(Walk.Player().ExitInReach() == nullptr);

	// Each falls at the first blow; its results are hurried away.
	Walk.Win();
	REQUIRE(Walk.CloseResults());
	REQUIRE(Walk.Until([&] { return !Held(); }, 600));
	Walk.Run(300);

	// She may leave, and finds it quiet when she comes back.
	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL00")));
	REQUIRE(Walk.Label() == "MAPSTAGE03");
	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL00")));
	REQUIRE(Walk.Label() == "MAPSTAGE08");
	Walk.Run(120);
	CHECK(Walk.Screens().Banner.Playing() == -1);
	CHECK_FALSE(Walk.Objects().BattleDelayed);
	CHECK_FALSE(Held());
}

TEST_CASE("The travellers' town is gone to from a round and come back from", "[Games][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	constexpr uint32 ThirdChapter = 3;
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Ringford, "MAPSTAGE05", {}, ThirdChapter);
	Walk.WinAll();
	FStageGrades& Grades = Walk.Exits().Memory.Grades;
	for (int32 Battle = 0; Battle < 25; ++Battle)
	{
		Grades.Improve(PlayerCharacter::Gwendolyn, Ringford, Battle, 1);
	}
	REQUIRE(Walk.Scene->Memory().HasWon(0));
	Walk.Player().Inventory.Gold = 777;
	Walk.StandAt(Walk.Exit("PORTAL03"));

	// The way to the town is asked for by the button; pushing up alone shows nothing.
	REQUIRE(Walk.Until([&] { return Walk.Player().ExitInReach() != nullptr; }, 60));
	Walk.Run(30, {ELogicalInput::Up, ELogicalInput::MenuUp});
	CHECK_FALSE(Walk.AsksByMap());
	CHECK_FALSE(Walk.AsksByQuestion());
	Walk.Run(1, {ELogicalInput::Up, ELogicalInput::MenuUp, ELogicalInput::Interact});
	REQUIRE(Walk.Until([&] { return Walk.AsksByQuestion(); }, 30));
	CHECK(Walk.Screens().Question.Message() == 0x85);
	Walk.Answer(FQuestionDialog::EAnswer::Yes);
	REQUIRE(Walk.Until([&] { return Walk.Scene->PlayedRound().Number == FRoundMemory::Town; }, 120));
	CHECK(Walk.Label() == "MAPSTAGE03");
	REQUIRE(Walk.Scene->Memory().CameFrom);
	CHECK(Walk.Scene->Memory().CameFrom->Round == Ringford);
	Walk.Run(60);
	CHECK(Walk.Player().Inventory.Gold == 777);

	// Its way out leads back to the door she came by, unasked; the round's battles are to be fought again.
	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL01")));
	CHECK(Walk.Scene->PlayedRound().Number == Ringford);
	CHECK(Walk.Label() == "MAPSTAGE05");
	CHECK(Walk.Player().Body.Motion.Position[0] == Walk.Exit("PORTAL03").Portal->CheckPos[0]);
	CHECK_FALSE(Walk.Scene->Memory().CameFrom);
	CHECK_FALSE(Walk.Scene->Memory().HasWon(0));
	Walk.Run(60);
	CHECK(Walk.Player().Inventory.Gold == 777);

	// What a battle graded before gives but once, it gives now from the list of the story's progress.
	const auto Bytes = Walk.Files->Read("Other/ExchangeItem.bin");
	REQUIRE(Bytes);
	const auto Exchange = ReadExchangeTable(*Bytes, Walk.Platform);
	REQUIRE(Exchange);
	const std::vector<FExchangeEntry>& Given = Exchange->Levels[ThirdChapter - 1];
	int32 Exchanged = 0;
	for (const FRoundRewardMap& Reward : Walk.Scene->Rewards())
	{
		if (Reward.Treasure.FirstExchanged)
		{
			const auto Slot = std::ranges::find(Reward.Map.Treasures, 0, &FMapStageTreasure::TrItemID);
			const FMapStageTreasure& Last = *std::prev(Slot);
			CHECK(std::ranges::any_of(Given, [&](const FExchangeEntry& Entry)
			{
				return static_cast<int32>(Entry.Item) == Last.TrItemID && Entry.Grade == Last.TrItemGrade && Entry.Count == Last.TrItemNum;
			}));
			++Exchanged;
		}
	}
	CHECK(Exchanged != 0);
}

TEST_CASE("The livestock, the hidden things and a chest's contents are found again", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE09");
	Walk.Run(60);
	const std::size_t Items = Lying(Walk, FWorldItem::Type).size(), Chests = Lying(Walk, FRewardChest::Type).size();
	const std::array<float, 2> Place = Walk.Player().Body.Motion.Position;
	const auto Beside = [&](float Aside) { return std::array<float, 2>{Place[0] + Aside, Place[1]}; };
	FRefinedObjects& Objects = *Walk.Player().Objects;
	REQUIRE(Objects.MakeLivestock(FSheep::Type, nullptr, Beside(300.0f), -1.0f));
	FLivestock* Chick = Objects.MakeLivestock(FChicken::Type, nullptr, Beside(400.0f), 1.0f, true);
	REQUIRE(Chick);
	static_cast<FChicken*>(Chick)->SetEaten(3);
	FRewardChest* Chest = Objects.MakeChest(0, Beside(500.0f), {0.0f, 0.0f});
	REQUIRE(Chest);
	constexpr int32 Coin = 250;
	Chest->Body.Drops.Items = {{Coin, 0, 2}, {Coin + 2, 1, 1}};
	Walk.Run(60);

	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL01")));
	const std::deque<FLeftThing>& Left = Walk.Scene->Memory().Left();
	CHECK(std::ranges::count(Left, FSheep::Type, &FLeftThing::Type) == 1);
	const auto Young = std::ranges::find(Left, FChicken::Type, &FLeftThing::Type);
	REQUIRE(Young != Left.end());
	CHECK(Young->bYoung);
	CHECK(3 <= Young->Amount);
	CHECK(std::ranges::count(Left, Coin, &FLeftThing::Item) == 2);
	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL00")));
	REQUIRE(Walk.Label() == "MAPSTAGE09");
	CHECK(std::ranges::count(Walk.Scene->Memory().Left(), Walk.Scene->MapStage(), &FLeftThing::Stage) == 0);
	Walk.Run(30);
	CHECK(Lying(Walk, FSheep::Type).size() == 1);
	CHECK(Lying(Walk, FChicken::Type).size() == 1);
	CHECK(Lying(Walk, FRewardChest::Type).size() == Chests);
	CHECK(Lying(Walk, FWorldItem::Type).size() == Items + 3);
}

TEST_CASE("A pad plays a stage as the inputs it stands for do", "[Games][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	const bool bStick = GENERATE(false, true);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FRoundWalk ByPad = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE22");
	FRoundWalk ByInputs = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE22");
	const auto Pad = [bStick](int32 Way, std::initializer_list<EPadButton> Buttons = {})
	{
		FPadState State;
		if (bStick)
		{
			State.Push(EPadAxis::LeftX, static_cast<float>(Way));
		}
		else if (Way != 0)
		{
			State.Hold(Way < 0 ? EPadButton::Left : EPadButton::Right);
		}
		for (const EPadButton Button : Buttons)
		{
			State.Hold(Button);
		}
		return State;
	};
	const auto Both = [&](int32 Frames, const FPadState& State, std::initializer_list<ELogicalInput> Inputs)
	{
		for (int32 Tick = 0; Tick < Frames; ++Tick)
		{
			ByPad.Play(1, State);
			ByInputs.Run(1, Inputs);
			INFO("action " << ByPad.Player().Action() << " and " << ByInputs.Player().Action());
			REQUIRE(ByPad.Player().Body.Motion.Position == ByInputs.Player().Body.Motion.Position);
			REQUIRE(ByPad.Player().Action() == ByInputs.Player().Action());
		}
	};
	Both(30, Pad(0), {});
	const float From = ByPad.Player().Body.Motion.Position[0];
	Both(60, Pad(1), {ELogicalInput::Right});
	CHECK(From + 100.0f < ByPad.Player().Body.Motion.Position[0]);
	Both(6, Pad(1, {EPadButton::Cross}), {ELogicalInput::Right, ELogicalInput::Jump, ELogicalInput::Cross});
	CHECK(ByPad.Player().Action() == PlayerAction::Jump);
	Both(60, Pad(1), {ELogicalInput::Right});
	Both(90, Pad(-1), {ELogicalInput::Left});
	Both(60, Pad(0), {});
}

TEST_CASE("A door is taken by a pad pushed up, not by a push short of it", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE22");
	const auto Push = [](float X, float Y)
	{
		FPadState Pad;
		Pad.Push(EPadAxis::LeftX, X);
		Pad.Push(EPadAxis::LeftY, Y);
		return Pad;
	};
	const auto Asks = [&](const FPadState& Pad)
	{
		Walk.StandAt(Walk.Exit("PORTAL01"));
		Walk.Run(60);
		for (int32 Tick = 0; Tick < 30 && !Walk.AsksByMap(); ++Tick)
		{
			Walk.Play(1, Pad);
		}
		const bool bAsked = Walk.AsksByMap();
		Walk.Run(60);
		return bAsked;
	};
	CHECK(Asks(Push(0.0f, -1.0f)));
	CHECK(Asks(Push(0.3f, -0.95f)));
	CHECK_FALSE(Asks(Push(0.8f, -0.8f)));
	CHECK_FALSE(Asks(Push(0.0f, -0.2f)));
	FPadState Up;
	Up.Hold(EPadButton::Up);
	CHECK(Asks(Up));
}
