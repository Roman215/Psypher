#include "Games/RefinedSpriteResource.h"
#include "Simulation/Enemies/ElfHunter.h"
#include "Simulation/Enemies/ElfKnight.h"
#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Interface/Lessons.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Items/RewardChest.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/PlayerInventory.h"
#include "Simulation/Props/Mandragora.h"
#include "Simulation/Props/RestaurantBell.h"
#include "Simulation/StageCameraTask.h"
#include "Support/RoundWalk.h"

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	using enum ELogicalInput;
	using FHolds = std::vector<std::pair<int32, std::vector<ELogicalInput>>>;

	/** Each book's character, the round its story begins on, and its first lesson. */
	struct FBook
	{
		int32 Character, Round, Lesson;
	};
	constexpr FBook Books[]{{PlayerCharacter::Gwendolyn, 1, Lesson::FirstStage},
		{PlayerCharacter::Cornelius, 7, Lesson::Cornelius}, {PlayerCharacter::Mercedes, 2, Lesson::Mercedes},
		{PlayerCharacter::Oswald, 4, Lesson::Oswald}, {PlayerCharacter::Velvet, 7, Lesson::Velvet}};

	/** A book begun on a save (none: a new one), as the game begins it. */
	FRoundWalk Booked(const FFoundRelease& Found, const FBook& Book, const FInventoryProgress* Save = nullptr)
	{
		auto Opened = FGameFiles::Open(Found, ELanguage::English);
		REQUIRE(Opened);
		FRoundWalk Walk{std::make_unique<FGameFiles>(std::move(*Opened)), ReleasePlatform(Found.Release), {}, {}};
		REQUIRE_FALSE(Walk.Files->BindMode(EArchiveSet::Refined));
		FStageRound Round;
		Round.Character = Book.Character;
		Round.Number = Book.Round;
		auto Loaded = FRefinedStageScene::LoadBook(*Walk.Files, Walk.Platform, Round, Save);
		INFO((Loaded ? std::string() : Loaded.Error().Message));
		REQUIRE(Loaded);
		Walk.Scene = std::move(*Loaded);
		const auto Failed = Walk.Scene->AddPlayerAt(*Walk.Files, Walk.Platform, Book.Character, {}, Save);
		INFO((Failed ? Failed->Message : std::string()));
		REQUIRE_FALSE(Failed);
		return Walk;
	}

	const FLesson* Running(const FRoundWalk& Walk) { return Walk.Objects().Lessons.Running(); }
	int32 Help(const FRoundWalk& Walk) { return Walk.Objects().Lessons.Help().Message; }
	bool Shows(const FRoundWalk& Walk, int32 Message) { return Walk.Screens().Message.Message() == Message; }

	void Play(FRoundWalk& Walk, const FHolds& Holds)
	{
		for (const auto& [Frames, Inputs] : Holds)
		{
			FLogicalInputs::FHeld Held;
			for (const ELogicalInput Input : Inputs)
			{
				Held.set(static_cast<std::size_t>(Input));
			}
			Walk.Play(Frames, Held);
		}
	}

	/** The foes about fall at the first blow, and she is put before the first of them. */
	void FacingFoe(FRoundWalk& Walk)
	{
		for (FRefinedObject* Object : Walk.Objects().Objects())
		{
			if ((Object->ObjectType == FElfKnight::Type || Object->ObjectType == FElfHunter::Type) && 0 < Object->HitPoints)
			{
				Object->HitPoints = 1;
				const std::array<float, 2> Place = Object->Body.Motion.Position;
				Walk.Player().ComeOut({Place[0] - 60.0f, Walk.Player().Body.Motion.Position[1]}, 1.0f, false);
				return;
			}
		}
	}

	/** Her ground combo struck through, a press in each of its windows. */
	FHolds Combo()
	{
		FHolds Out{{4, {}}, {2, {Square, Guard}}, {1, {Tap}}, {5, {}}};
		for (int32 Index = 0; Index < 14; ++Index)
		{
			Out.push_back({2, {Square, Guard, Tap}});
			Out.push_back({6, {Tap}});
		}
		Out.push_back({2, {Square, Guard, Tap}});
		Out.push_back({10, {Tap}});
		Out.push_back({56, {}});
		return Out;
	}

	/** A move made again and again, foes felled meanwhile, until the help the lesson asks for is the next. */
	bool Taught(FRoundWalk& Walk, const FHolds& Move, int32 Next, bool bAtFoe)
	{
		for (int32 Tries = 0; Tries < 30 && Help(Walk) != Next; ++Tries)
		{
			if (bAtFoe)
			{
				FacingFoe(Walk);
			}
			Play(Walk, Move);
			// What the move left standing is felled.
			for (int32 Blows = 0; Blows < 4 && Help(Walk) != Next; ++Blows)
			{
				FacingFoe(Walk);
				Play(Walk, Combo());
			}
		}
		return Help(Walk) == Next;
	}
}

TEST_CASE("Lessons: each book's first is played on the lessons' round, marked done as it begins",
	"[Games][GameData][Lessons]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	for (const FBook& Book : Books)
	{
		INFO("character " << Book.Character);
		FRoundWalk Walk = Booked(Found, Book);
		CHECK(Walk.Scene->PlayedRound().Number == Lesson::Round);
		CHECK(Walk.Label() == Lesson::StageOf(Book.Lesson));
		REQUIRE(Running(Walk) != nullptr);
		CHECK(Running(Walk)->Number() == Book.Lesson);
		CHECK(FLessons::Done(Walk.Player(), Book.Lesson));

		// A save that has it done begins the story at once.
		FInventoryProgress Save;
		Save.TutorialsDone.set(static_cast<std::size_t>(Book.Lesson));
		FRoundWalk Story = Booked(Found, Book, &Save);
		CHECK(Story.Scene->PlayedRound().Number == Book.Round);
		CHECK(Running(Story) == nullptr);
	}
}

TEST_CASE("Lessons: each book's first says its first words", "[Games][GameData][Lessons]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	{
		FRoundWalk Walk = Booked(Found, Books[1]);
		REQUIRE(Walk.Until([&] { return Shows(Walk, 0x11B); }, 200));
		CHECK(Walk.Screens().Message.Aside());
		CHECK(Walk.Screens().Message.AsideUp() == -100.0f);
	}
	{
		// Mercedes's first stage: her flight's words, then its help at the foot.
		FRoundWalk Walk = Booked(Found, Books[2]);
		REQUIRE(Walk.Until([&] { return Shows(Walk, 0x11D); }, 200));
		REQUIRE(Walk.Until([&] { return Help(Walk) == 0x11E; }, 1200));
	}
	{
		// Oswald's: his gauge emptied, under the lesson's title.
		FRoundWalk Walk = Booked(Found, Books[3]);
		REQUIRE(Walk.Until([&] { return Shows(Walk, 0x126); }, 200));
		CHECK(Walk.Screens().Message.Titled());
		CHECK_FALSE(Walk.Screens().Message.HoldsStage());
		CHECK(Walk.Player().PowerUps().First == 0.0f);
	}
	{
		FRoundWalk Walk = Booked(Found, Books[4]);
		REQUIRE(Walk.Until([&] { return Shows(Walk, 0x137); }, 200));
	}
}

TEST_CASE("Lessons: his berserk drains in Oswald's as the player's release has it, or as they choose", "[Games][GameData][Lessons]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = Booked(Found, Books[3]);
	REQUIRE(Walk.Until([&] { return Shows(Walk, 0x126); }, 200));
	const auto Drained = [&Walk]
	{
		constexpr float Before = 80.0f;
		Walk.Player().SetPowerUps({true, Before, false, 0.0f});
		Walk.Run(1);
		return Before - Walk.Player().PowerUps().First;
	};
	FRefinedObjects& Objects = Walk.Scene->Objects()->Objects();
	FCombatSettings& Settings = Objects.Settings;
	std::optional<ELessonBerserk>& Chosen = Settings.Options.Port.LessonBerserk;
	CHECK(Settings.OwnWays.LessonBerserk == ELessonBerserk::Full);
	const float Full = Drained(), Slow = Full * 0.45f;
	REQUIRE(0.0f < Full);
	Chosen = ELessonBerserk::Slowed;
	CHECK(Drained() == Catch::Approx(Slow).margin(0.0001));
	Chosen.reset();
	Settings.OwnWays.LessonBerserk = ELessonBerserk::Slowed;
	CHECK(Drained() == Catch::Approx(Slow).margin(0.0001));
	Chosen = ELessonBerserk::Full;
	CHECK(Drained() == Full);

	// Out of a lesson there is one pace.
	Chosen = ELessonBerserk::Slowed;
	Objects.Lessons.Stop();
	CHECK(Drained() == Full);
}

TEST_CASE("Lessons: Gwendolyn's first teaches her moves stage by stage", "[Games][GameData][Lessons]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = Booked(Found, Books[0]);
	TellEveryTip(Walk.Player());
	CHECK(Walk.Label() == "FIRST_STAGE");
	REQUIRE(Walk.Until([&] { return Shows(Walk, 0x139); }, 200));
	REQUIRE(Walk.Until([&] { return Help(Walk) == 0x13A; }, 1200));
	// Her item ring is refused her meanwhile.
	Play(Walk, {{1, {Triangle}}, {20, {}}});
	CHECK(Walk.Player().Action() != PlayerAction::ItemRing);

	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL01")));
	CHECK(Walk.Label() == "FIRST_STAGE_02");
	REQUIRE(Walk.Until([&] { return Help(Walk) == 0x13D; }, 1200));
	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL01")));
	CHECK(Walk.Label() == "FIRST_STAGE_03");
	REQUIRE(Walk.Until([&] { return Shows(Walk, 0x13E); }, 200));
	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL03")));
	CHECK(Walk.Label() == "FIRST_STAGE_04");

	// The fight's stage: its way out shut, its title, then a knight to strike in a combo.
	CHECK(Walk.Objects().Lessons.ShutsExits());
	REQUIRE(Walk.Until([&] { return Shows(Walk, 0x138); }, 900));
	CHECK(Walk.Screens().Message.Titled());
	REQUIRE(Walk.Until([&] { return Help(Walk) == 0x144; }, 1200));
	REQUIRE(Walk.Until([&]
	{
		return std::ranges::any_of(Walk.Objects().Objects(), [](const FRefinedObject* Object)
		{
			return Object->ObjectType == FElfKnight::Type;
		});
	}, 200));
	Walk.StandAt(Walk.Exit("PORTAL01"));
	CHECK(Walk.Player().ExitInReach() == nullptr);

	const std::vector<ELogicalInput> Crouch{Down, DownOnly}, CrouchAttack{Square, Guard, DownSquare, Down, DownOnly};
	CHECK(Taught(Walk, Combo(), 0x146, true));
	CHECK(Taught(Walk, {{6, Crouch}, {2, CrouchAttack}, {1, {Tap, Down, DownOnly}}, {40, {}}}, 0x147, true));
	CHECK(Taught(Walk, {{45, {Square, Guard}}, {20, {}}}, 0x148, false));
	CHECK(Taught(Walk, {{2, {Dash, Absorb}}, {1, {DashTap}}, {40, {}}}, 0x149, false));
	std::vector<ELogicalInput> Charged = CrouchAttack;
	Charged.push_back(Charge);
	CHECK(Taught(Walk, {{6, Crouch}, {19, CrouchAttack}, {91, Charged}, {3, Crouch}, {60, {}}}, 0x14A, true));
	CHECK(Taught(Walk, {{14, {Square, Guard, Right}}, {1, {Tap}}, {60, {}}}, 0x14B, true));
	CHECK(Taught(Walk, {{3, {Up}}, {2, {Square, Guard, Up}}, {1, {Tap, Up}}, {2, {Up}}, {60, {}}}, 0x14C, true));
	CHECK(Taught(Walk, {{6, {Cross, Jump}}, {10, {}}, {3, Crouch}, {2, CrouchAttack}, {1, {Tap, Down, DownOnly}},
		{2, Crouch}, {60, {}}}, 0x14D, true));

	// The glide's dive taught, the battle is told of and begun.
	const auto Told = [&] { return Shows(Walk, 0x14E); };
	for (int32 Tries = 0; Tries < 30 && !Told(); ++Tries)
	{
		FacingFoe(Walk);
		Play(Walk, {{6, {Cross, Jump}}, {8, {}}, {6, {Cross, Jump}}, {6, {}}, {20, {Cross, Jump}},
			{2, {Cross, Jump, Square, Guard}}, {1, {Tap}}, {80, {}}});
		// No foe may be left standing.
		FacingFoe(Walk);
		Play(Walk, Combo());
		Walk.Until(Told, 300);
	}
	REQUIRE(Told());
	// The stage's own foes have waited for that: let in before it, they would leave it nothing to end by.
	const FStageEncounter& Battle = *Walk.Scene->Objects()->Arrangement();
	CHECK(Battle.Issued().empty());
	REQUIRE(Walk.Until([&] { return Battle.State().Step == 1; }, 900));
	CHECK(Walk.Objects().Lessons.ShutsExits());

	// Won (what it says meanwhile answered), it has its results, and leaves her the seed the lesson goes on by.
	const auto Press = [&Walk]
	{
		if (Walk.Screens().Message.Waits())
		{
			Walk.Run(1, {MenuConfirm});
			Walk.Run(1);
		}
	};
	Walk.Win(Press);
	REQUIRE(Walk.CloseResults());
	constexpr int32 Seed = 1, Fruit = 8;
	FRefinedObjects& Objects = *Walk.Player().Objects;
	FRefinedPlayer& Her = Walk.Player();
	const auto Lies = [&]() -> const FWorldItem*
	{
		for (const FRefinedObject* Object : Objects.Objects())
		{
			if (const auto* Item = static_cast<const FWorldItem*>(Object);
				Object->ObjectType == FWorldItem::Type && Item->Item() == Seed)
			{
				return Item;
			}
		}
		return nullptr;
	};
	for (int32 Blows = 0; Blows < 20 && Lies() == nullptr; ++Blows)
	{
		for (const FRefinedObject* Object : Objects.Objects())
		{
			if (Object->ObjectType == FRewardChest::Type)
			{
				Her.ComeOut({Object->Body.Motion.Position[0] - 60.0f, Her.Body.Motion.Position[1]}, 1.0f, false);
			}
		}
		Play(Walk, Combo());
	}
	REQUIRE(Lies() != nullptr);
	const std::array<float, 2> Place = Lies()->Body.Motion.Position;
	REQUIRE(Her.ReceiveItem(Seed, 0, Place));

	// Told of seeds, she plants it; its fruit eaten, the lesson is over, and her way on leads out of
	// it to how hard the story is to be.
	REQUIRE(Walk.Until([&] { return Shows(Walk, 0xC5); }, 900));
	Her.PhozonPoints = 100.0f;
	REQUIRE(Walk.Until([&] { return Help(Walk) == 0xCD; }, 3000));
	FWorldItem* Plant = Objects.LeaveItem(*Objects.MakeWorldItem(Seed, 0, Place, {0.0f, 0.0f}));
	REQUIRE(Plant != nullptr);
	Plant->ReadiedAction = FWorldItem::Planted;
	REQUIRE(Walk.Until([&] { return Shows(Walk, 0xCE); }, 200));
	REQUIRE(Walk.CloseMessages(200));
	REQUIRE(Walk.Until([&] { return Help(Walk) == 0x153; }, 60));
	Plant->EndTask();
	REQUIRE(Walk.Until([&] { return Shows(Walk, 0xD0); }, 200));
	REQUIRE(Walk.CloseMessages(200));
	REQUIRE(Walk.Until([&] { return Help(Walk) == 0xD1; }, 60));
	REQUIRE(Her.ReceiveItem(Fruit, 0, Place));
	Her.HitPoints = 10;
	Her.HandItem(Her.Inventory.PlaceOf(Fruit));
	REQUIRE(Walk.Until([&] { return Shows(Walk, 0x154); }, 2000));
	CHECK(Objects.Lessons.ShutsExits());
	REQUIRE(Walk.CloseMessages(200));
	REQUIRE(Walk.Until([&] { return !Objects.Lessons.ShutsExits(); }, 900));
	CHECK_FALSE(Battle.State().HoldsDoors());
	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL01")));
	CHECK(Walk.Scene->IsAway());
	CHECK(Running(Walk) == nullptr);
}

TEST_CASE("Lessons: a story's stage turns her aside to its lesson first, and the round goes on as she left it",
	"[Games][GameData][Lessons]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr int32 Elrit = 2, Mulberry = 47;
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE21");
	Walk.Player().Progress.TutorialsDone.reset(static_cast<std::size_t>(Lesson::FirstMixing));
	Walk.Run(60);
	const std::size_t Before = Walk.Scene->MapStage();
	const std::array<float, 2> Place = Walk.Player().Body.Motion.Position;
	REQUIRE(Walk.Player().Objects->MakeWorldItem(Mulberry, 0, {Place[0] + 400.0f, Place[1] - 100.0f}, {0.0f, 0.0f}));
	Walk.Run(120);

	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL02")));
	CHECK(Walk.Scene->PlayedRound().Number == Lesson::Round);
	CHECK(Walk.Label() == "MAGIC_MIX_01");
	REQUIRE(Running(Walk) != nullptr);
	CHECK(Running(Walk)->Number() == Lesson::FirstMixing);
	CHECK(FLessons::Done(Walk.Player(), Lesson::FirstMixing));
	REQUIRE(Walk.Until([&] { return Shows(Walk, 0xE8); }, 200));
	CHECK(Walk.Screens().Message.Titled());
	CHECK(Walk.Objects().Lessons.OnOwnRound());

	// Through it, told as the game tells it (the mandragora gone, the finds taken, the potion mixed), she is on into
	// the stage it turned her aside from, the mulberry kept where she left it.
	FLessons& Lessons = Walk.Player().Objects->Lessons;
	REQUIRE(Walk.Until([&] { return Help(Walk) == 0xEC; }, 1500));
	for (FRefinedObject* Object : Walk.Player().Objects->Objects())
	{
		if (Object->ObjectType == FMandragora::Type)
		{
			Object->EndTask();
		}
	}
	REQUIRE(Walk.Until([&] { return Help(Walk) == 0xED; }, 60));
	const auto Took = [&](int32 Item)
	{
		FInventoryItem Record;
		Record.Item = Item;
		Lessons.TookItem(Record);
	};
	Took(0xF5);
	Took(0xF4);
	Took(0x2C7);
	REQUIRE(Walk.Until([&] { return Shows(Walk, 0xEF); }, 200));
	REQUIRE(Walk.CloseMessages(200));
	REQUIRE(Walk.Until([&] { return Help(Walk) == 0xF0; }, 200));
	Lessons.Mixed(0x17E);
	REQUIRE(Walk.Until([&] { return Shows(Walk, 0xF2); }, 200));
	CHECK(Lessons.ShutsMenuKeys());
	REQUIRE(Walk.CloseMessages(200));
	REQUIRE(Walk.Until([&] { return Walk.Scene->PlayedRound().Number != Lesson::Round; }, 300));
	CHECK(Walk.Scene->PlayedRound().Number == Elrit);
	CHECK(Walk.Label() == "MAPSTAGE08");
	CHECK(Running(Walk) == nullptr);
	CHECK(std::ranges::any_of(Walk.Scene->Memory().Left(), [&](const FLeftThing& Thing)
	{
		return Thing.Stage == Before && Thing.Item == Mulberry;
	}));

	// Done, it turns her aside no more.
	FRoundWalk Again = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE21");
	REQUIRE(FLessons::Done(Again.Player(), Lesson::FirstMixing));
	REQUIRE(Again.GoOut(Again.Exit("PORTAL02")));
	CHECK(Again.Scene->PlayedRound().Number == Elrit);
	CHECK(Again.Label() == "MAPSTAGE08");
	CHECK(Running(Again) == nullptr);
}

TEST_CASE("Lessons: Maury's waits for his bell, then teaches where his recipes are found", "[Games][GameData][Lessons]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr int32 Winterhorn = 3;
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Winterhorn, "MAPSTAGE07");
	Walk.Player().Progress.TutorialsDone.reset(static_cast<std::size_t>(Lesson::Cooking));
	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL01")));
	CHECK(Walk.Scene->PlayedRound().Number == Lesson::Round);
	CHECK(Walk.Label() == "MAURY_COOKING");
	REQUIRE(Running(Walk) != nullptr);
	CHECK(Running(Walk)->Number() == Lesson::Cooking);

	// Nothing is said till the bell has brought him.
	Walk.Run(300);
	CHECK(Walk.Screens().Message.Message() != 0xB4);
	const auto Bell = std::ranges::find(Walk.Objects().Objects(), FRestaurantBell::Type, &FRefinedObject::ObjectType);
	REQUIRE(Bell != Walk.Objects().Objects().end());
	const std::array<float, 2> At = (*Bell)->Body.Motion.Position;
	// It hangs above her: her upward slash rings it.
	Walk.Player().ComeOut({At[0], Walk.Player().Body.Motion.Position[1]}, 1.0f, false);
	Walk.Run(20);
	const auto Answered = [&] { return static_cast<const FRestaurantBell*>(*Bell)->Answered(); };
	for (int32 Tries = 0; Tries < 10 && !Answered(); ++Tries)
	{
		Play(Walk, {{3, {Up}}, {2, {Square, Guard, Up}}, {1, {Tap, Up}}, {2, {Up}}, {60, {}}});
	}
	REQUIRE(Answered());
	REQUIRE(Walk.Until([&] { return Shows(Walk, 0xB4); }, 600));
	CHECK(Walk.Screens().Message.Titled());
	CHECK(Walk.Objects().Lessons.ShutsTalk());
	REQUIRE(Walk.Until([&] { return Shows(Walk, 0xB7); }, 900));
	CHECK_FALSE(Walk.Objects().Lessons.MayLay(nullptr));
	CHECK(Walk.Objects().Lessons.KeepsLying(0xD4));
	CHECK_FALSE(Walk.Objects().Lessons.KeepsLying(47));

	// The recipe and its ingredient found (told as the game tells it), she may talk to him; the ingredient is hers to
	// keep.
	REQUIRE(Walk.CloseMessages(200));
	FLessons& Lessons = Walk.Player().Objects->Lessons;
	FInventoryItem Record;
	Record.Item = 0xD4;
	Lessons.TookItem(Record);
	CHECK_FALSE(Lessons.MayDiscard(Record));
	Record.Item = 0x2B5;
	Lessons.TookItem(Record);
	REQUIRE(Walk.Until([&] { return !Lessons.ShutsTalk(); }, 120));
	CHECK(Lessons.MayDiscard(Record));
}

TEST_CASE("Lessons: the foes of each other book's first wait for their battle to be begun, which then is won",
	"[Games][GameData][Lessons]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	for (const std::size_t Index : {std::size_t{1}, std::size_t{2}, std::size_t{3}, std::size_t{4}})
	{
		INFO("character " << Books[Index].Character);
		FRoundWalk Walk = Booked(Found, Books[Index]);
		TellEveryTip(Walk.Player());
		if (Walk.Label() == "MERCEDES")
		{
			REQUIRE(Walk.GoOut(Walk.Exit("PORTAL01")));
			REQUIRE(Walk.Label() == "MERCEDES2");
		}
		const FStageEncounter& Battle = *Walk.Scene->Objects()->Arrangement();
		// Longer than the first of them takes to come in.
		for (int32 Frames = 0; Frames < 300; ++Frames)
		{
			Walk.Run(1);
			REQUIRE(Battle.Issued().empty());
		}
		Walk.Player().Objects->Encounter->StartBattle();
		REQUIRE(Battle.State().Step == 1);
		Walk.Win();
		REQUIRE(Walk.CloseResults());
	}
}

TEST_CASE("Lessons: Cornelius's ends at its exit, and his story begins", "[Games][GameData][Lessons]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = Booked(Found, Books[1]);
	TellEveryTip(Walk.Player());
	REQUIRE(Walk.Until([&] { return Shows(Walk, 0x11B); }, 200));
	REQUIRE(Walk.Until([&] { return Shows(Walk, 0x119); }, 900));
	REQUIRE(Walk.Until([&] { return Walk.Scene->Objects()->Arrangement()->State().Step == 1; }, 900));
	Walk.Win();
	REQUIRE(Walk.CloseResults());
	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL00")));
	CHECK(Walk.Scene->PlayedRound().Number == Books[1].Round);
	CHECK(Running(Walk) == nullptr);
	CHECK(FLessons::Done(Walk.Player(), Lesson::Cornelius));
}

TEST_CASE("Lessons: Valentine's psypher stage turns her aside to the psypher's: its chest's prism, a skill learned on her tree, one used from the skill menu",
	"[Games][GameData][Lessons]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr int32 Valentine = 1, Prism = 0x266;
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Valentine, "MAPSTAGE07");
	FRefinedPlayer& Her = Walk.Player();
	Her.Progress.TutorialsDone.reset(static_cast<std::size_t>(Lesson::Psypher));
	Walk.Run(60);
	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL02")));
	CHECK(Walk.Scene->PlayedRound().Number == Lesson::Round);
	CHECK(Walk.Label() == "PSYPHER");
	REQUIRE(Running(Walk) != nullptr);
	CHECK(Running(Walk)->Number() == Lesson::Psypher);
	const FStageScreens& Screens = Walk.Screens();
	const FLessons& Lessons = Walk.Objects().Lessons;

	// Until its chest is wholly in view she may only walk; then she is told of prisms under a title.
	Walk.Run(30);
	CHECK(Running(Walk)->RefusedInputs().test(static_cast<std::size_t>(Square)));
	CHECK(Running(Walk)->RefusedInputs().test(static_cast<std::size_t>(Pause)));
	CHECK(Help(Walk) == -1);
	REQUIRE(Walk.Until([&] { return Shows(Walk, 0xD4); }, 600, {Right}));
	CHECK(Screens.Message.Titled());
	FRefinedObject* Chest = nullptr;
	for (FRefinedObject* Object : Walk.Objects().Objects())
	{
		Chest = Object->ObjectType == FRewardChest::Type ? Object : Chest;
	}
	REQUIRE(Chest != nullptr);
	const FStageCameraTask& Camera = Walk.Objects().Camera();
	CHECK(Camera.Left() <= Chest->Body.Motion.Position[0] - 60.0f);
	CHECK(Chest->Body.Motion.Position[0] + 60.0f <= Camera.Right());

	// Asked to take its prism; a blow opens it, and a moment after she has taken the prism (a skill to be learned) she
	// is told of it as she holds it up; then the prism's own window.
	REQUIRE(Walk.Until([&] { return Help(Walk) == 0xD6; }, 900));
	Walk.Run(1);
	CHECK_FALSE(Running(Walk)->RefusedInputs().test(static_cast<std::size_t>(Square)));
	const auto Pending = Her.Progress.Pending;
	Her.ComeOut({Chest->Body.Motion.Position[0] - 60.0f, Her.Body.Motion.Position[1]}, 1.0f, false);
	REQUIRE(Walk.Until([&] { return static_cast<const FRewardChest*>(Chest)->Released(); }, 120,
		{Square, Guard, Tap}));
	REQUIRE(Walk.Until([&] { return Her.Progress.Pending != Pending; }, 300));
	REQUIRE(Walk.Until([&] { return Help(Walk) == -1; }, 60));
	Walk.Run(140);
	CHECK(Screens.Message.Closed());
	REQUIRE(Walk.Until([&] { return Shows(Walk, 0xD7); }, 30));
	CHECK(Her.Action() == PlayerAction::HoldingUpReward);
	REQUIRE(Walk.CloseMessages(200));

	// Let to the pause, it opens by itself on her skills once the prism's window is read; on her tree, led to the skill
	// the prism gave, she learns it and is told of skills with the screens' keys held.
	CHECK_FALSE(Lessons.ShutsPause());
	// A skill's first level asks for a prism in her bag, which the chest does not give; a skill found is not charged it.
	Her.Inventory.SetCount(Prism, 1);
	REQUIRE(Walk.Until([&] { return Screens.Skills != nullptr; }, 300));
	CHECK(Screens.Pause.Item(FPauseMenu::Skills).bTaken);
	const auto Learned = [&]
	{
		return std::ranges::count_if(Her.Progress.Acquired.Indexed, [](auto Level) { return 0 < Level; });
	};
	const auto Before = Learned();
	REQUIRE(Screens.Skills->Chosen() != nullptr);
	const int32 Given = Her.Progress.NextPendingSkill(PlayerCharacter::Gwendolyn);
	CHECK(Screens.Skills->Chosen()->Skill == Given);
	for (int32 Presses = 0; Presses < 40 && Learned() == Before; ++Presses)
	{
		Walk.Run(1, {MenuConfirm});
		Walk.Run(20);
	}
	REQUIRE(Before < Learned());
	CHECK(0 < Her.Progress.Acquired.Indexed[static_cast<std::size_t>(Given)]);
	CHECK(Her.Inventory.CountItem(Prism) == 1);
	REQUIRE(Walk.Until([&] { return Shows(Walk, 0xD9); }, 200));
	CHECK(Lessons.ShutsMenuKeys());
	REQUIRE(Walk.CloseMessages(200));
	CHECK_FALSE(Lessons.ShutsMenuKeys());

	// Once the pause has gone, her phozon points are filled and she is told of the skill menu, then asked to bring it
	// up; once it runs she is told of it, the screens' keys held meanwhile and the asked screens from then on.
	Her.PhozonPoints = 0.0f;
	for (int32 Presses = 0; Presses < 20 && !Screens.Pause.Closed(); ++Presses)
	{
		Walk.Run(1, {MenuCancel});
		Walk.Run(30);
	}
	REQUIRE(Screens.Pause.Closed());
	REQUIRE(Walk.Until([&] { return Shows(Walk, 0xDC); }, 200));
	CHECK(Screens.Message.Titled());
	CHECK(Her.PhozonPoints == Her.MostOfPhozonPoints());
	REQUIRE(Walk.Until([&] { return Help(Walk) == 0xDE; }, 900));
	Walk.Run(1);
	Walk.Run(1, {L1Held});
	REQUIRE(Walk.Until([&] { return Screens.SkillMenu.Running(); }, 60));
	REQUIRE(Walk.Until([&] { return Shows(Walk, 0xDF); }, 200));
	CHECK(Lessons.ShutsMenuKeys());
	CHECK(Lessons.ShutsScreens());
	REQUIRE(Walk.CloseMessages(200));
	CHECK_FALSE(Lessons.ShutsMenuKeys());
	CHECK(Lessons.ShutsScreens());

	// The menu is not put away under it: a skill is used from it, and once it is through, told so with the pause
	// shut, her points filled again; then the lesson is through and she is back on her way.
	Walk.Run(1, {MenuCancel});
	Walk.Run(30);
	CHECK(Screens.SkillMenu.Running());
	Walk.Run(1, {MenuConfirm});
	REQUIRE(Walk.Until([&] { return Her.Action() == PlayerAction::Skill; }, 120));
	REQUIRE(Walk.Until([&] { return Running(Walk) != nullptr && Running(Walk)->ShutsPause(); }, 600));
	CHECK(Screens.SkillMenu.Closed());
	Her.PhozonPoints = 0.0f;
	REQUIRE(Walk.Until([&] { return Running(Walk) == nullptr; }, 900));
	CHECK(Her.PhozonPoints == Her.MostOfPhozonPoints());
	CHECK(FLessons::Done(Her, Lesson::Psypher));
	REQUIRE(Walk.Until([&] { return Walk.Scene->PlayedRound().Number != Lesson::Round; }, 300));
	CHECK(Walk.Scene->PlayedRound().Number == Valentine);
	CHECK(Walk.Label() == "PSYPHER");
}
