#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Player/Skills.h"
#include "Support/RoundWalk.h"

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	/** The rounds by their areas of the world. */
	constexpr int32 Elrit = 2;
	constexpr int32 Mulberry = 47, Grade = 2;
	/** The frames she is out of play after a retry. */
	constexpr int32 Sheltered = 150;
	/** An attack that may fell her (a bad state's hurt leaves her one hit point). */
	constexpr int32 Blow = 1;

	/** Struck for more than she has, and her death played out until the stage has changed under her. */
	void Fell(FRoundWalk& Walk)
	{
		Walk.Player().TakeStatusHurt(Walk.Player().MostHitPoints(), Blow);
		REQUIRE(Walk.Player().HitPoints == 0);
		REQUIRE(Walk.Until([&] { return Walk.Player().Action() == ObjectAction::Death; }, 600));
		CHECK(Walk.Screens().Fade.Opacity() == 0);
		REQUIRE(Walk.Until([&] { return Walk.Screens().Fade.Opacity() == 0xFF; }, 600));
		// The screen goes dark with no wipe, and opens with the wipe of the door she comes out of.
		CHECK(Walk.Screens().Wipe.Idle());
		REQUIRE(Walk.Until([&] { return Walk.Player().HitPoints != 0; }, 10));
		CHECK(Walk.Screens().Fade.Opacity() == 0);
		CHECK_FALSE(Walk.Screens().Wipe.Idle());
		CHECK(Walk.Player().Invincible() <= Sheltered);
		CHECK(Sheltered - 3 <= Walk.Player().Invincible());
	}

	/** She stands where the exit of a label lets her in. */
	void CheckCameBy(const FRoundWalk& Walk, std::string_view Portal)
	{
		const FStageExit& Exit = Walk.Exit(Portal);
		CHECK(std::abs(Walk.Player().Body.Motion.Position[0] - Exit.Portal->CheckPos[0]) <= 60.0f);
	}

	std::size_t ItemsLying(const FRoundWalk& Walk)
	{
		return static_cast<std::size_t>(std::ranges::count_if(Walk.Objects().Objects(), [](const FRefinedObject* Object)
		{
			return Object->ObjectType == FWorldItem::Type && !Object->Ended();
		}));
	}
}

TEST_CASE("She blinks as she goes and as she is back, drawn on every other pair of frames", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE09");
	Walk.Run(60);
	const auto Seen = [&]
	{
		const FSpriteAnimationSet* Hers = Walk.Player().Sprite().Set;
		return std::ranges::any_of(Walk.Frame.Views(), [Hers](const Presentation::FDisplayView& View)
		{
			return std::ranges::any_of(View.Items, [Hers](const Presentation::FDisplayItem& Item)
			{
				const auto* Sprite = std::get_if<Presentation::FSpriteDrawItem>(&Item);
				return Sprite != nullptr && Sprite->Animation == Hers;
			});
		});
	};
	const auto UnseenIn = [&](const std::function<bool()>& Over)
	{
		int32 Unseen = 0;
		REQUIRE(Walk.Until([&]
		{
			Unseen += Seen() ? 0 : 1;
			return Over();
		}, 600));
		return Unseen;
	};
	REQUIRE(Seen());
	Walk.Player().TakeStatusHurt(Walk.Player().MostHitPoints(), Blow);
	CHECK(UnseenIn([&] { return Walk.Player().Action() == ObjectAction::Death; }) == 0);
	const int32 Going = UnseenIn([&] { return Walk.Screens().Fade.Opacity() != 0; });
	CHECK(14 <= Going);
	CHECK(Going <= 16);
	REQUIRE(Walk.Until([&] { return Walk.Player().HitPoints != 0; }, 60));
	const int32 Back = UnseenIn([&] { return Walk.Player().Invincible() == 0; });
	CHECK(Sheltered / 2 - 2 <= Back);
	CHECK(Back <= Sheltered / 2 + 2);
	Walk.Run(1);
	CHECK(Seen());
}

TEST_CASE("Felled on a quiet stage, she is on it again as she came onto it", "[Games][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE09");
	Walk.Run(60);
	Walk.Player().ReceiveItem(Mulberry, Grade, {});
	Walk.Player().Inventory.Gold = 120;
	Walk.Player().Stock = 40;
	Walk.Player().PhozonPoints = 1.75f;
	Walk.Player().HitPoints = 60;
	Walk.Player().MakeEffect(EffectKind::StrikePower, 0, {30.0f, 60.0f});
	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL01")));
	REQUIRE(Walk.Label() == "MAPSTAGE02");
	const std::size_t Stage = Walk.Scene->MapStage(), Lying = ItemsLying(Walk);
	const float StrikeTime = Walk.Player().FindEffect(EffectKind::StrikePower)->Time();
	const uint32 Berries = Walk.Player().Inventory.CountItem(Mulberry);
	const int32 Experience = Walk.Player().Experience, Level = Walk.Player().Level();
	CHECK(1 <= Berries);
	Walk.Run(30);

	// What she gains, learns and loses on the stage, and what happens to it.
	constexpr std::size_t Lesson = 30;
	Walk.Player().ReceiveItem(Mulberry, Grade, {});
	Walk.Player().Inventory.Gold += 500;
	Walk.Player().GainExperience(5000);
	Walk.Player().Progress.TutorialsDone.set(Lesson);
	Walk.Player().FindEffect(EffectKind::StrikePower)->End();
	Walk.Player().MakeEffect(EffectKind::Poison, 300);
	Walk.Exits().Memory.Win(PlayerCharacter::Gwendolyn, Elrit, 3, {});
	const std::array<float, 2> Place = Walk.Player().Body.Motion.Position;
	REQUIRE(Walk.Player().Objects->MakeWorldItem(Mulberry, Grade, {Place[0] + 400.0f, Place[1] - 100.0f}, {0.0f, 0.0f}));
	REQUIRE(Level < Walk.Player().Level());

	for (int32 Time = 0; Time < 2; ++Time)
	{
		Fell(Walk);
		CHECK(Walk.Scene->MapStage() == Stage);
		CheckCameBy(Walk, "PORTAL00");
		const FRefinedPlayer& Player = Walk.Player();
		CHECK(Player.Action() == PlayerAction::Idle);
		CHECK(Player.HitPoints == 60);
		CHECK(Player.Level() == Level);
		CHECK(Player.Experience == Experience);
		CHECK(Player.Inventory.Gold == 120);
		CHECK(Player.Inventory.CountItem(Mulberry) == Berries);
		CHECK(Player.Stock == 40);
		CHECK(Player.PhozonPoints == 1.0f);
		CHECK(Player.Gauge.Power == Player.Gauge.MaxPower);
		CHECK_FALSE(Player.HasEffect(EffectKind::Poison));
		REQUIRE(Player.HasEffect(EffectKind::StrikePower));
		CHECK(Player.FindEffect(EffectKind::StrikePower)->Values[0] == 30.0f);
		CHECK(std::abs(Player.FindEffect(EffectKind::StrikePower)->Time() - StrikeTime) <= 3.0f);
		CHECK(Player.Progress.TutorialsDone.test(Lesson));
		CHECK_FALSE(Walk.Scene->Memory().HasWon(3));
		CHECK(ItemsLying(Walk) == Lying);
		Walk.Run(120);
		CHECK(Walk.Screens().Wipe.Idle());
		CHECK(Walk.Player().HitPoints == 60);
	}

	// Its exits let her on as ever, with nothing of the retry left.
	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL00")));
	CHECK(Walk.Label() == "MAPSTAGE09");
	CHECK(Walk.Player().HitPoints == 60);
}

TEST_CASE("Felled the first time, she is told of knockouts once she is back in play, and only then", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE03");
	ForgetTip(Walk.Player(), Tip::Knockouts);
	Walk.Run(60);
	Fell(Walk);
	// Asked in the dark, it waits for the stage to be in play.
	CHECK(Walk.Screens().Message.Gone());
	REQUIRE(Walk.Until([&] { return !Walk.Screens().Message.Gone(); }, 120));
	CHECK(Walk.Objects().Tips.Current() == Tip::Knockouts);
	CHECK(ToldTip(Walk.Player(), Tip::Knockouts));
	REQUIRE(Walk.ReadMessage(600));
	Walk.Run(60);

	Fell(Walk);
	CHECK_FALSE(Walk.Until([&] { return !Walk.Screens().Message.Gone(); }, 120));
}

TEST_CASE("Felled in a battle, she is back on the stage she came from", "[Games][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE03");
	const auto Held = [&] { return Walk.Scene->Objects()->Arrangement()->State().HoldsDoors(); };
	Walk.Run(60);
	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL00")));
	REQUIRE(Walk.Label() == "MAPSTAGE08");
	const std::size_t Battle = Walk.Scene->MapStage();
	REQUIRE(Walk.Until(Held, 300));
	Walk.Run(120);
	Fell(Walk);
	CHECK(Walk.Label() == "MAPSTAGE03");
	CheckCameBy(Walk, "PORTAL00");
	CHECK(Walk.Scene->Memory().Progress.HasVisited(PlayerCharacter::Gwendolyn, Elrit, Battle));
	Walk.Run(120);

	// Back from it there is no stage before: felled again, she is where she is.
	Fell(Walk);
	CHECK(Walk.Label() == "MAPSTAGE03");
	CheckCameBy(Walk, "PORTAL00");
	Walk.Run(60);

	// The battle is to be fought again.
	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL00")));
	REQUIRE(Walk.Label() == "MAPSTAGE08");
	CHECK(Walk.Until(Held, 300));
}

TEST_CASE("Felled in the battle a round is begun on, she fights it again", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE08", "PORTAL00");
	const auto Held = [&] { return Walk.Scene->Objects()->Arrangement()->State().HoldsDoors(); };
	REQUIRE(Walk.Until(Held, 300));
	Walk.Run(240);
	REQUIRE_FALSE(Walk.Scene->Objects()->Arrangement()->Issued().empty());
	Fell(Walk);
	CHECK(Walk.Label() == "MAPSTAGE08");
	CheckCameBy(Walk, "PORTAL00");
	CHECK(Walk.Until(Held, 300));
	CHECK(Walk.Until([&] { return !Walk.Scene->Objects()->Arrangement()->Issued().empty(); }, 600));
}

TEST_CASE("A middle boss's gauge goes with its battle, lost or won", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const bool bWon = GENERATE(false, true);
	constexpr uint32 SecondChapter = 2;
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE00", {}, SecondChapter);
	Walk.Run(60);
	const auto Way = std::ranges::find_if(Walk.Exits().All(), [&](const FStageExit& Exit)
	{
		return Exit.Portal->PortalType == PortalKind::RightEdge;
	});
	REQUIRE(Way != Walk.Exits().All().end());
	REQUIRE(Walk.GoOut(*Way));
	const auto Gauges = [&](bool FBossGauge::* What)
	{
		return std::ranges::count_if(Walk.Objects().Gauges().All(), [What](const FBossGauge& Gauge) { return Gauge.*What; });
	};
	const auto Shown = [&]
	{
		return std::ranges::any_of(Walk.Objects().Gauges().All(), [](const FBossGauge& Gauge) { return Gauge.Shown(); });
	};
	REQUIRE(Walk.Until(Shown, 600));
	REQUIRE(Gauges(&FBossGauge::bInUse) == 1);
	if (!bWon)
	{
		Fell(Walk);
		CHECK(Walk.Label() == "MAPSTAGE00");
		CHECK_FALSE(Shown());
	}
	else
	{
		// Its gauge broken, it falls at the first blow.
		const int32 Battle = Walk.Exits().MapStage().Battle;
		for (int32 Frames = 0; Frames < 9000 && !Walk.Scene->Memory().HasWon(Battle); ++Frames)
		{
			for (const std::unique_ptr<FRefinedObject>& Made : Walk.Scene->Objects()->Arrangement()->Issued())
			{
				if (FBossGauge* Gauge = Walk.Player().Objects->Gauges().StandingFor(*Made))
				{
					Gauge->Reserve = 0;
					Gauge->bActive = false;
				}
				Made->HitPoints = std::min(Made->HitPoints, 1);
				if (Frames % 60 == 0 && 0 < Made->HitPoints)
				{
					const std::array<float, 2> Place = Made->Body.Motion.Position;
					Walk.Player().ComeOut({Place[0] - 60.0f, Place[1]}, 1.0f, false);
				}
			}
			Walk.Player().HitPoints = std::max(Walk.Player().HitPoints, 100);
			Walk.Run(1, Frames % 8 < 2 ? std::initializer_list<ELogicalInput>{ELogicalInput::Square, ELogicalInput::Guard,
				ELogicalInput::Tap} : std::initializer_list<ELogicalInput>{});
		}
		REQUIRE(Walk.Scene->Memory().HasWon(Battle));
	}
	CHECK(Gauges(&FBossGauge::bInUse) == 0);
	Walk.Run(30);
	CHECK_FALSE(Shown());
}

TEST_CASE("Fallen into a pit with no hit points left, she is on the stage again", "[Games][GameData]")
{
	constexpr int32 Volkenon = 5;
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Cornelius, Volkenon, "MAPSTAGE04", "PORTAL00");
	Walk.Run(60);
	const FStageExit& Pit = Walk.Exit("PORTAL01");
	REQUIRE(Pit.Portal->PortalType == PortalKind::Pit);
	// Alive, she falls through onto the stage below.
	Walk.StandAt(Pit);
	REQUIRE(Walk.Until([&] { return Walk.Label() != "MAPSTAGE04"; }, 200));

	Walk = FRoundWalk::Begun(Found, PlayerCharacter::Cornelius, Volkenon, "MAPSTAGE04", "PORTAL00");
	Walk.Run(60);
	const int32 HitPoints = Walk.Player().HitPoints;
	Walk.Player().HitPoints = 0;
	Walk.StandAt(Walk.Exit("PORTAL01"));
	REQUIRE(Walk.Until([&] { return Walk.Player().HitPoints != 0; }, 60));
	CHECK(Walk.Label() == "MAPSTAGE04");
	CheckCameBy(Walk, "PORTAL00");
	CHECK(Walk.Player().HitPoints == HitPoints);
}

TEST_CASE("Shot down in flight, she goes on by the way the flight ends in", "[Games][GameData]")
{
	constexpr int32 Valentine = 1;
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Mercedes, Valentine, "MAPSTAGE53");
	const std::optional<std::size_t> End = Walk.Round().DoorOf(Walk.Scene->MapStage(), "PORTAL_CLEAR");
	REQUIRE(End);
	Walk.Run(240);
	const int32 Stock = Walk.Player().Stock = 25;
	Walk.Player().TakeStatusHurt(Walk.Player().MostHitPoints(), Blow);
	const std::size_t Flight = Walk.Scene->MapStage();
	REQUIRE(Walk.Until([&] { return Walk.Scene->MapStage() != Flight; }, 600));
	CHECK(Walk.Scene->MapStage() == *Walk.Round().StageBehind(*End));
	CHECK(Walk.Player().HitPoints == 1);
	CHECK(Walk.Player().Stock == Stock);
	CHECK(Walk.Player().Invincible() == 0);
}

TEST_CASE("Spared for a capture, she keeps one hit point through a felling blow and plays on", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE09");
	Walk.Run(60);
	Walk.Player().bAlwaysSpared = true;
	Walk.Run(1);
	Walk.Player().TakeStatusHurt(Walk.Player().MostHitPoints(), Blow);
	CHECK(Walk.Player().HitPoints == 1);
	Walk.Player().TakeStatusHurt(Walk.Player().MostHitPoints(), Blow);
	CHECK(Walk.Player().HitPoints == 1);
	CHECK_FALSE(Walk.Until([&] { return Walk.Player().Action() == ObjectAction::Death; }, 600));
	CHECK(Walk.Screens().Fade.Opacity() == 0);
	CHECK(Walk.Label() == "MAPSTAGE09");
}

TEST_CASE("A retry gives back his berserk and his sparks, and lets him off a curse", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Oswald, Elrit);
	Walk.Run(60);
	const FPlayerRecord Plain = Walk.Player().Record();
	CHECK(Plain.Effects.empty());
	Walk.Player().SetPowerUpPower(57.8f);
	constexpr float Sparks = 12.0f;
	Walk.Player().MakeEffect(EffectKind::SparkStore, -1, {100.0f, Sparks});
	Walk.Player().MakeEffect(EffectKind::Slow, 250);
	Walk.Player().MakeEffect(EffectKind::Curse, 250);
	Walk.Run(90);
	const auto Share = [&] { return Walk.Player().FindEffect(EffectKind::SparkStore)->ShareLeft(); };
	REQUIRE(Share() == 1.0f);
	const FPlayerRecord Had = Walk.Player().Record();
	REQUIRE(Had.Effects.size() == 3);
	CHECK(Had.PowerUps.First == 57.0f);

	Walk.Player().TakeBack(Plain, true);
	CHECK(Walk.Player().Record().Effects.empty());
	CHECK(Walk.Player().PowerUps().First == 0.0f);
	Walk.Run(90);
	Walk.Player().TakeBack(Had, true);
	CHECK(Walk.Player().PowerUps().First == 57.0f);
	CHECK_FALSE(Walk.Player().HasEffect(EffectKind::Curse));
	REQUIRE(Walk.Player().HasEffect(EffectKind::Slow));
	REQUIRE(Walk.Player().HasEffect(EffectKind::SparkStore));
	CHECK(Share() == 1.0f);
	REQUIRE(Walk.Until([&] { return Walk.Player().Action() == PlayerAction::Idle; }, 600));
	Walk.Run(90);
	CHECK(Share() == 1.0f);

	// Fewer than stand about him now.
	FPlayerRecord Spent = Had;
	std::ranges::find(Spent.Effects, EffectKind::SparkStore, &FPlayerRecord::FEffect::Kind)->Sparks = 1;
	Walk.Player().TakeBack(Spent, true);
	CHECK(Share() == 1.0f / Sparks);
}

TEST_CASE("The rise Oswald has learned is his anew on each stage, and once for each", "[Games][Skills][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr int32 Rise = 0xA0;
	REQUIRE(Skills::MaxLevel(Rise) == 1);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Oswald, Elrit);
	Walk.Run(60);
	FRefinedPlayer& Oswald = Walk.Player();
	CHECK_FALSE(Oswald.HasEffect(EffectKind::Rescue));
	Oswald.Progress.IncreaseSkillLevel(Rise);
	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL01")));
	REQUIRE(Oswald.HasEffect(EffectKind::Rescue));
	const float Share = static_cast<float>(Skills::LevelRecord(Rise, 1)->Values[0]) * 0.01f;
	CHECK(Oswald.FindEffect(EffectKind::Rescue)->Values[0] == Share);

	const auto Fall = [&]
	{
		Oswald.HitPoints = 0;
		Oswald.RiseFromFall();
	};
	Fall();
	CHECK(Oswald.HitPoints == static_cast<int32>(static_cast<float>(Oswald.MostHitPoints()) * Share));
	CHECK(0 < Oswald.Invincible());
	CHECK_FALSE(Oswald.HasEffect(EffectKind::Rescue));
	Fall();
	CHECK(Oswald.HitPoints == 0);

	// The round left, his blessings end; the stage emptied, he has it again, and nothing keeps him unhurt.
	Oswald.HitPoints = Oswald.MostHitPoints();
	Oswald.LeaveRound(Elrit, false);
	CHECK_FALSE(Oswald.HasEffect(EffectKind::Rescue));
	Oswald.LeaveStage();
	CHECK(Oswald.HasEffect(EffectKind::Rescue));
	CHECK(Oswald.Invincible() == 0);
}

TEST_CASE("A circle's sparks go with her through a door and a retry", "[Games][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	// No elemental is on these stages: its body, which the sparks are dressed in, is every stage's.
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE09");
	Walk.Run(60);
	const auto Standing = [&](int32 Kind)
	{
		std::vector<FRefinedObject*> Sparks;
		std::ranges::copy_if(Walk.Objects().Objects(), std::back_inserter(Sparks), [&](const FRefinedObject* Object)
		{
			const FRefinedShot* Shot = Object->AsShot();
			return Shot != nullptr && Shot->Kind() == Kind && Shot->Owner() == &Walk.Player();
		});
		return Sparks;
	};

	SECTION("A circle's three go with her, and are given back once, or besides as the original does")
	{
		const auto Setting = GENERATE(ERetrySparks::Original, ERetrySparks::AsTheyWere);
		FCombatSettings& Settings = Walk.Player().Objects->Settings;
		CHECK(Settings.RetrySparks == ERetrySparks::AsTheyWere);
		Settings.RetrySparks = Setting;
		constexpr int32 CircleSpark = 0x57;
		Walk.Player().MakeEffect(EffectKind::SparkCircle, -1, {100.0f, 600.0f});
		Walk.Run(30);
		CHECK(Standing(CircleSpark).size() == 3);
		REQUIRE(Walk.GoOut(Walk.Exit("PORTAL01")));
		CHECK(Standing(CircleSpark).size() == 3);
		Walk.Run(30);
		Fell(Walk);
		std::vector<std::size_t> Rounds = {3, 3, 0};
		if (Setting == ERetrySparks::AsTheyWere)
		{
			Rounds = {3, 0};
		}
		for (const std::size_t Left : Rounds)
		{
			Walk.Run(2);
			const std::vector<FRefinedObject*> Sparks = Standing(CircleSpark);
			CHECK(Sparks.size() == Left);
			std::ranges::for_each(Sparks, &FRefinedObject::EndTask);
		}
	}
	SECTION("A store she had spent is full again")
	{
		constexpr int32 StoreSpark = 0x58;
		Walk.Player().MakeEffect(EffectKind::SparkStore, -1, {100.0f, 12.0f});
		Walk.Run(30);
		REQUIRE(Walk.GoOut(Walk.Exit("PORTAL01")));
		CHECK(Standing(StoreSpark).size() == 3);
		Walk.Run(30);
		// While it lasts no strike reaches her.
		const int32 HitPoints = Walk.Player().HitPoints;
		Walk.Player().TakeStatusHurt(Walk.Player().MostHitPoints(), Blow);
		CHECK(Walk.Player().HitPoints == HitPoints);
		Walk.Player().FindEffect(EffectKind::SparkStore)->End();
		REQUIRE(Walk.Until([&] { return Standing(StoreSpark).empty(); }, 120));
		Fell(Walk);
		Walk.Run(30);
		REQUIRE(Walk.Player().HasEffect(EffectKind::SparkStore));
		CHECK(Walk.Player().FindEffect(EffectKind::SparkStore)->ShareLeft() == 1.0f);
		CHECK(Standing(StoreSpark).size() == 3);
	}
}

TEST_CASE("Retried from the pause menu, she is on the stage again or the one before as she came onto it, by the wipe and with no time unhurt", "[Games][Interface][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	// The story at this round's boss, whose battle begins in its delayed way.
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE01", {}, 2);
	const FStageScreens& Screens = Walk.Screens();
	const FSimpleMenu& Retry = Screens.Retry;
	Walk.Run(60);
	Walk.Player().Inventory.Gold = 120;
	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL02")));
	REQUIRE(Walk.Label() == "MAPSTAGE33");
	REQUIRE(Walk.Objects().BattleDelayed);
	const std::size_t Boss = Walk.Scene->MapStage();
	Walk.Run(30);
	Walk.Player().Inventory.Gold = 900;
	Walk.Player().HitPoints = 10;

	// Asked of the retry, the stage again: the menus close, and the stage by its wipe, not the death's fade.
	Walk.OpenFromPause(FPauseMenu::Retry, Retry);
	CHECK(Retry.ItemsShown() == 2);
	Walk.TakeAnswered(Retry, 0, 0x79);
	bool bFaded = false, bWiped = false;
	const auto Back = [&]
	{
		bFaded |= Screens.Fade.Opacity() != 0;
		bWiped |= !Screens.Wipe.Idle();
		return Walk.Player().Inventory.Gold == 120;
	};
	REQUIRE(Walk.Until(Back, 900));
	CHECK(Retry.Closed());
	CHECK(Screens.Pause.Closed());
	CHECK(bWiped);
	CHECK_FALSE(bFaded);
	CHECK(Walk.Scene->MapStage() == Boss);
	CheckCameBy(Walk, "PORTAL00");
	CHECK(Walk.Player().HitPoints != 10);
	CHECK(Walk.Player().Invincible() == 0);
	Walk.Run(120);
	CHECK(Screens.Wipe.Idle());

	// Asked of it again, the stage she came from, out by the door she came in by.
	Walk.OpenFromPause(FPauseMenu::Retry, Retry);
	Walk.TakeAnswered(Retry, 1, 0x7A);
	REQUIRE(Walk.Until([&] { return Walk.Label() == "MAPSTAGE01"; }, 900));
	CheckCameBy(Walk, "PORTAL02");
	CHECK(Walk.Player().Invincible() == 0);
	Walk.Run(120);

	// Back from it there is no stage before: the stage again alone.
	Walk.Scene->Objects()->Objects().BattleDelayed = true;
	Walk.OpenFromPause(FPauseMenu::Retry, Retry);
	CHECK(Retry.ItemsShown() == 1);
	Walk.Run(1, {ELogicalInput::MenuCancel});
	REQUIRE(Walk.Until([&] { return Retry.Closed() && Screens.Pause.Running(); }, 120));
	Walk.Run(1, {ELogicalInput::MenuCancel});
	REQUIRE(Walk.Until([&] { return Screens.Pause.Closed(); }, 120));
	Walk.Run(60);
	CHECK(Walk.Label() == "MAPSTAGE01");
}

TEST_CASE("The pause menu's way back leaves the round for the world map, or for the base the story has come to", "[Games][Interface][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	SECTION("the world map")
	{
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE09");
		Walk.Run(60);
		Walk.OpenFromPause(FPauseMenu::WayBack, Walk.Screens().WayBack);
		Walk.TakeAnswered(Walk.Screens().WayBack, 0, 0x7C);
		CHECK(Walk.Until([&] { return Walk.Scene->IsAway(); }, 900));
	}
	SECTION("the base")
	{
		// In the first chapter the story has come to Valentine.
		constexpr int32 StoryRound = 1;
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE09", {}, 1);
		Walk.Run(60);
		Walk.OpenFromPause(FPauseMenu::WayBack, Walk.Screens().WayBack);
		Walk.TakeAnswered(Walk.Screens().WayBack, 1, 0x7D);
		REQUIRE(Walk.Until([&] { return Walk.Scene->PlayedRound().Number == StoryRound; }, 900));
		CHECK_FALSE(Walk.Scene->IsAway());
		Walk.Run(120);
		CHECK(Walk.Screens().Wipe.Idle());
	}
}
