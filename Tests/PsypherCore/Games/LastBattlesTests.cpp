#include "Simulation/Enemies/Cauldron.h"
#include "Simulation/Enemies/Galon.h"
#include "Simulation/Enemies/LastDragon.h"
#include "Simulation/Enemies/SixEyedBeast.h"
#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Interface/FighterScreen.h"
#include "Simulation/Objects/Attic.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Support/TitleWalk.h"

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	using enum ELogicalInput;
	using FOrder = std::array<int32, 5>;
	constexpr FOrder Nobody{-1, -1, -1, -1, -1};

	/** A game whose five stories have been read through. */
	std::unique_ptr<FGameSave> StoriesRead()
	{
		auto Game = std::make_unique<FGameSave>();
		Game->Flags.set(GameFlag::BookPickedUp);
		// Every lesson and tip told, none holds the stage.
		Game->Progress.TutorialsDone.set();
		for (std::size_t Book = 0; Book < FGameSave::BookCount; ++Book)
		{
			Game->Books[Book].bPlayed = true;
			Game->Books[Book].Story = {FStory::LastChapter, FStory::LastChapter, FStory::EAct::Over};
			Game->Books[Book].Player.Level = static_cast<int32>(40 + Book);
			Game->Books[Book].Player.HitPoints = 900;
			Game->Books[Book].Player.Stock = 100;
			// What their stories bring is learned.
			FStory Story(static_cast<int32>(Book), 0, {});
			Story.GoToLastBattle(1, 0);
			auto& Learned = Game->Progress.Acquired;
			while (const std::optional<int32> Skill = Story.BringsSkill(Learned))
			{
				Learned.Indexed[static_cast<std::size_t>(EncounterAcquisitionSlot(*Skill))] = 1;
			}
			for (const std::size_t First : {GameFlag::BookLies, GameFlag::BookSeen, GameFlag::PlateShown, GameFlag::FirstPart})
			{
				Game->Flags.set(First + Book);
			}
		}
		Game->Flags.set(GameFlag::BookLies + AtticBooks::LastBattles);
		return Game;
	}

	FRoundWalk WithGame(const FFoundRelease& Found, std::unique_ptr<FGameSave> Game, FGameSaves& Saves)
	{
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, 1);
		Walk.Scene->Play(std::move(Game), &Saves);
		return Walk;
	}

	const FGameSave& Game(const FRoundWalk& Walk) { return *Walk.Scene->PlayedGame(); }

	/** A foe that fell as the battle was won, a shot of one that goes; or no part of the battle. */
	bool FellWithTheBattle(const FRefinedObject& Left)
	{
		return !Left.bArranged || Left.HitPoints == 0 || (Left.AsShot() != nullptr && Left.Action() != ShotAction::Flight);
	}
	bool Plays(const FRoundWalk& Walk) { return !Walk.Scene->IsAway(); }

	void Open(FRoundWalk& Walk, int32 Book)
	{
		const auto Failed = Walk.Scene->OpenBook(*Walk.Files, Walk.Platform, Book);
		INFO("book " << Book << ": " << (Failed ? Failed->Message : std::string()));
		REQUIRE_FALSE(Failed);
	}

	/** Who fights is asked, what comes before that passed over. */
	const FFighterScreen& ToFighters(FRoundWalk& Walk)
	{
		REQUIRE(Walk.Until([&] { return Walk.Screens().Fighter != nullptr && Walk.Screens().Fighter->Choosing(); }, 900));
		return *Walk.Screens().Fighter;
	}

	void Choose(FRoundWalk& Walk, int32 Character)
	{
		const FFighterScreen& Fighters = ToFighters(Walk);
		for (int32 Presses = 0; Presses < 8 && Fighters.Choice() != Character; ++Presses)
		{
			Walk.Run(1, {Fighters.Choice() < Character ? MenuDown : MenuUp});
			Walk.Run(50);
		}
		REQUIRE(Fighters.Choice() == Character);
	}

	/** One of the five sent: the question with their name answered, the scene and the card passed over. */
	void Send(FRoundWalk& Walk, int32 Character)
	{
		constexpr int32 AsksFighter = 0x3CB;
		Choose(Walk, Character);
		Walk.Run(1, {MenuConfirm});
		REQUIRE(Walk.Until([&] { return Walk.AsksByQuestion(); }, 30));
		CHECK(Walk.Screens().Question.Message() == AsksFighter);
		Walk.Answer(FQuestionDialog::EAnswer::Yes);
		REQUIRE(Walk.Until([&] { return Plays(Walk); }, 900));
		CHECK(Walk.Player().Character == Character);
		CHECK(Walk.Scene->PlayedRound().Number == FStory::LastBattles);
	}

	/** It is asked whether to save, and not wanted. */
	void SavesNothing(FRoundWalk& Walk)
	{
		constexpr int32 AsksToSave = 0x7F;
		REQUIRE(Walk.Until([&] { return Walk.Screens().Saves != nullptr && Walk.AsksByQuestion(); }, 900));
		CHECK(Walk.Screens().Question.Message() == AsksToSave);
		Walk.Answer(FQuestionDialog::EAnswer::No);
	}

	/** The battle over as its foe has fallen. */
	void WinAtOnce(FRoundWalk& Walk)
	{
		Walk.Run(30);
		Walk.Scene->Objects()->Objects().LeaveRound();
		REQUIRE(Walk.Until([&] { return !Plays(Walk); }, 300));
	}

	/** A message comes up over no stage, and is read. */
	void Reads(FRoundWalk& Walk, int32 Message)
	{
		REQUIRE(Walk.Until([&] { return Walk.Screens().Message.Waits(); }, 900));
		CHECK(Walk.Screens().Message.Message() == Message);
		CHECK_FALSE(Plays(Walk));
		REQUIRE(Walk.CloseMessages(1));
	}
}

TEST_CASE("The last battles are fought one after another by whom each is sent to, and the right order brings the ending",
	"[Games][GameData][LastBattles]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("LastBattles");
	FGameSaves Saves(Folder.Path);
	std::unique_ptr<FGameSave> Stories = StoriesRead();
	Stories->Books[PlayerCharacter::Cornelius].Player.Effects.push_back({EffectKind::StrikePower, 6000.0f, 6000.0f, {30.0f, 60.0f}});
	FRoundWalk Walk = WithGame(Found, std::move(Stories), Saves);
	Open(Walk, AtticBooks::LastBattles);

	// Its plate and its first scenes behind it, the first battle asks who is sent.
	CHECK(Walk.Scene->ShowsCard());
	const FFighterScreen& First = ToFighters(Walk);
	CHECK(First.Battle() == 1);
	CHECK(First.Choice() == 0);
	CHECK(Game(Walk).LastBattles.Battle == 1);
	CHECK(Game(Walk).Flags.test(GameFlag::PlateShown + AtticBooks::LastBattles));
	CHECK(Game(Walk).Flags.test(GameFlag::LastScenes));
	CHECK(Game(Walk).Flags.test(GameFlag::LastScenes + 4));
	CHECK_FALSE(Game(Walk).Flags.test(GameFlag::LastScenes + 5));

	// The list goes round from either end, the books sliding by.
	Walk.Run(1, {MenuUp});
	CHECK(First.Choice() == 4);
	CHECK(First.Books() == std::array{4, 0});
	Walk.Run(50);
	CHECK(First.Slide() == 0.0f);
	CHECK(First.CursorDown() == 4 * FFighterScreen::MarksApart);
	Walk.Run(1, {MenuDown});
	CHECK(First.Choice() == 0);
	CHECK(First.Books() == std::array{4, 0});
	Walk.Run(50);
	CHECK(First.Slide() == -FFighterScreen::BooksApart);

	// The game is saved from there as it stands.
	Walk.Run(1, {MenuView});
	CHECK(ToSaves(Walk).Kind() == FSavesScreen::EKind::Save);
	Walk.Run(1, {MenuConfirm});
	REQUIRE(Walk.Until([&] { return Saves.At(0) != nullptr; }, 30));
	CHECK(Saves.At(0)->LastBattles.Battle == 1);
	CHECK(Saves.At(0)->LastBook == AtticBooks::LastBattles);
	REQUIRE(Walk.Until([&] { return Walk.Screens().Message.Gone() && ToSaves(Walk).Chooses(); }, 300));
	Walk.Run(2);
	Walk.Run(1, {MenuCancel});
	REQUIRE(Walk.Until([&] { return Walk.Screens().Saves == nullptr; }, 60));

	// The one sent fights there as the book left them but for their blessings, the battle counting as the chapter.
	Send(Walk, PlayerCharacter::Cornelius);
	CHECK_FALSE(Walk.Player().HasEffect(EffectKind::StrikePower));
	CHECK(Walk.Scene->MapStage() == 0);
	CHECK(Walk.Player().Level() == 41);
	CHECK(Walk.Objects().Settings.StageMode == AtticBooks::LastBattles);
	CHECK(Walk.Objects().Settings.StageLevel == 1);
	CHECK(Game(Walk).LastBattles.Sent == FOrder{1, -1, -1, -1, -1});
	const uint64 Counted = Game(Walk).LastBattles.Frames, Elsewhere = Game(Walk).Books[1].Frames;
	Walk.Run(120);
	CHECK(Game(Walk).LastBattles.Frames == Counted + 120);
	CHECK(Game(Walk).Books[1].Frames == Elsewhere);

	// Another is sent instead, by the pause menu.
	constexpr int32 AsksFighters = 0x7B, OtherFighter = 1;
	Walk.Player().Inventory.Gold = 4321;
	Walk.OpenFromPause(FPauseMenu::Retry, Walk.Screens().Retry);
	CHECK(Walk.Screens().Retry.ItemsShown() == 2);
	Walk.TakeAnswered(Walk.Screens().Retry, OtherFighter, AsksFighters);
	(void)ToFighters(Walk);
	CHECK(Game(Walk).LastBattles.Sent == Nobody);
	CHECK(Game(Walk).Books[1].Player.Inventory.Gold == 0);

	// Won by each in turn, nothing of it stays with them; one sent is not to be had again.
	Send(Walk, PlayerCharacter::Cornelius);
	CHECK(Walk.Player().Inventory.Gold == 0);
	Walk.Player().Inventory.Gold = 99;
	WinAtOnce(Walk);
	SavesNothing(Walk);
	const FFighterScreen& Second = ToFighters(Walk);
	CHECK(Second.Battle() == 2);
	CHECK(Second.WasSent(PlayerCharacter::Cornelius));
	CHECK(Game(Walk).Books[1].Player.Inventory.Gold == 0);
	Choose(Walk, PlayerCharacter::Cornelius);
	Walk.Run(1, {MenuConfirm});
	Walk.Run(30);
	CHECK_FALSE(Walk.AsksByQuestion());
	CHECK(Second.Choosing());

	Send(Walk, PlayerCharacter::Oswald);
	CHECK(Walk.Scene->MapStage() == 1);
	WinAtOnce(Walk);
	SavesNothing(Walk);

	Send(Walk, PlayerCharacter::Mercedes);
	CHECK(Walk.Scene->MapStage() == 2);
	WinAtOnce(Walk);
	SavesNothing(Walk);

	Send(Walk, PlayerCharacter::Velvet);
	CHECK(Walk.Scene->MapStage() == 3);
	WinAtOnce(Walk);
	SavesNothing(Walk);
	Send(Walk, PlayerCharacter::Gwendolyn);
	CHECK(Walk.Scene->MapStage() == 4);
	CHECK(Game(Walk).LastBattles.InRightOrder());
	CHECK_FALSE(Game(Walk).bCleared());
	WinAtOnce(Walk);

	// The ending, then the game is whole: that is told, and the battles' book is closed.
	constexpr int32 PlayedThrough = 0x91;
	Reads(Walk, PlayedThrough);
	CHECK(Game(Walk).bCleared());
	CHECK(Game(Walk).Flags.test(GameFlag::EndingScenes + 1));
	CHECK_FALSE(Game(Walk).Flags.test(GameFlag::EndingScenes + 2));
	CHECK_FALSE(Game(Walk).Flags.test(GameFlag::EndingScenes + 3));
	CHECK(Game(Walk).Parts() == 6);
	SavesNothing(Walk);
	REQUIRE(Walk.Until([&] { return Walk.Objects().Attic != nullptr; }, 900));
	Walk.ToAttic();
	const FAttic& Attic = *Walk.Objects().Attic;
	CHECK(Attic.Lying == AtticBooks::Count);
	CHECK(Attic.ComesOutOf == AtticBooks::LastBattles);
	CHECK(Attic.Order == Nobody);
	CHECK(Attic.Standing[AtticBooks::LastBattles].Played == 0);
	CHECK(Attic.Standing[AtticBooks::LastBattles].Act == 1);
	CHECK(60 < Attic.Standing[AtticBooks::LastBattles].Frames);
	// The artworks lie on the shelf.
	CHECK(Walk.Player().Progress.TextFound[FInventoryProgress::Artworks] == 1);
	CHECK_FALSE(Attic.bAsksEnding);
	CHECK(Saves.Trophies().When(Trophy::Armageddon));
	CHECK(Saves.Trophies().When(Trophy::Rebirth));
	CHECK_FALSE(Saves.Trophies().When(Trophy::Future));
	// No save tells of it, but the games' record does.
	CHECK(FGameSaves(Folder.Path).HasCleared());
}

TEST_CASE("A last battle is fought until its foe falls, and the next is asked for", "[Games][GameData][LastBattles]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("LastBattlesFought");
	FGameSaves Saves(Folder.Path);
	auto Begun = StoriesRead();
	Begun->LastBattles = {3, {0, 1, -1, -1, -1}, 1, 100};
	FRoundWalk Walk = WithGame(Found, std::move(Begun), Saves);
	Open(Walk, AtticBooks::LastBattles);
	Send(Walk, PlayerCharacter::Velvet);
	CHECK(Walk.Scene->MapStage() == 2);
	REQUIRE(Walk.Scene->Objects()->Arrangement() != nullptr);
	constexpr int32 Onyx = 27;
	CHECK(Walk.Scene->Objects()->Arrangement()->State().BossType == Onyx);
	CHECK(Walk.Objects().Settings.RoundLevel > 1);

	// Its gauge broken, it falls at the first blow.
	Walk.Win([&]
	{
		for (const std::unique_ptr<FRefinedObject>& Made : Walk.Scene->Objects()->Arrangement()->Issued())
		{
			if (FBossGauge* Gauge = Walk.Player().Objects->Gauges().StandingFor(*Made))
			{
				Gauge->Reserve = 0;
				Gauge->bActive = false;
			}
		}
	});
	REQUIRE(Walk.Until([&] { return !Plays(Walk); }, 3000));
	SavesNothing(Walk);
	CHECK(ToFighters(Walk).Battle() == 4);
	CHECK(Game(Walk).LastBattles.Sent == FOrder{0, 1, 4, -1, -1});
}

TEST_CASE("The Last Dragon goes by its gauges, part after part, until it falls", "[Games][GameData][LastBattles]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("LastBattlesDragon");
	FGameSaves Saves(Folder.Path);
	auto Begun = StoriesRead();
	Begun->LastBattles = {5, {0, 1, 4, 3, -1}, 1, 100};
	FRoundWalk Walk = WithGame(Found, std::move(Begun), Saves);
	Open(Walk, AtticBooks::LastBattles);
	Send(Walk, PlayerCharacter::Mercedes);
	CHECK(Walk.Scene->MapStage() == 4);
	REQUIRE(Walk.Scene->Objects()->Arrangement() != nullptr);
	CHECK(Walk.Scene->Objects()->Arrangement()->State().AgainstLastDragon());
	FRefinedObjects& Objects = *Walk.Player().Objects;
	const auto Dragon = [&]() -> FLastDragon*
	{
		for (const std::unique_ptr<FRefinedObject>& Made : Walk.Scene->Objects()->Arrangement()->Issued())
		{
			if (Made->ObjectType == FLastDragon::Type)
			{
				return static_cast<FLastDragon*>(Made.get());
			}
		}
		return nullptr;
	};
	const auto Gauge = [&] { return Dragon() != nullptr ? Objects.Gauges().StandingFor(*Dragon()) : nullptr; };
	REQUIRE(Walk.Until([&] { return Gauge() != nullptr; }, 600));
	// A last battle's gauge is the battle's own: five bars, none of them empty.
	CHECK(0 < Gauge()->Bar);
	CHECK(Gauge()->ReserveMost == 5 * Gauge()->BarMost);
	CHECK(0 < Gauge()->Reserve);
	CHECK(Objects.AgainstLastDragon());

	const auto Run = [&](int32 Frames, std::initializer_list<ELogicalInput> Held = {})
	{
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			Walk.Player().HitPoints = std::max(Walk.Player().HitPoints, 500);
			Walk.Run(1, Held);
		}
	};
	// The coil under her is drawn over and over along its lane, and bears her wherever it shows: to either end.
	const FStageCameraBounds Bounds = Objects.Stage().Bounds;
	constexpr float BesideWall = 60.0f;
	for (const auto& [Way, End] : {std::pair{Right, Bounds.Right - BesideWall}, std::pair{Left, Bounds.Left + BesideWall}})
	{
		const auto AtEnd = [&, End = End] { return std::fabs(Walk.Player().Body.Motion.Position[0] - End) < 0.5f; };
		for (int32 Frames = 0; Frames < 900 && !AtEnd(); ++Frames)
		{
			Run(1, {Way});
			REQUIRE(Walk.Player().Body.Motion.Position[1] < Bounds.Bottom);
		}
		CHECK(AtEnd());
		Run(30);
		CHECK(Walk.Player().Grounded());
	}
	// The round's map has no window there, and does not come up.
	constexpr std::size_t SmallMapView = 47;
	CHECK(Walk.Frame.Views()[SmallMapView].Items.empty());
	Run(1, {ELogicalInput::Map});
	Run(20);
	CHECK(Walk.Screens().Map.Closed());

	const auto BreaksBar = [&]
	{
		REQUIRE(Gauge() != nullptr);
		Objects.Gauges().Damage(*Gauge(), Gauge()->Bar);
	};
	// The first two parts drive it out of the view, to come back by its other side; its phase is on once the part shows.
	for (const auto& [Phase, X] : {std::pair{1, 3577.0f}, std::pair{2, 0.0f}})
	{
		BreaksBar();
		Run(20);
		CHECK(Dragon()->Phase() == Phase - 1);
		Run(40);
		CHECK(Dragon()->Phase() == Phase);
		const float Faced = Dragon()->Facing();
		const auto Retreats = [&] { return Dragon()->Action() == LastDragonAction::Retreat; };
		REQUIRE(Walk.Until(Retreats, 600));
		REQUIRE(Walk.Until([&] { return !Retreats(); }, 600));
		CHECK(Dragon()->Facing() == -Faced);
		if (Phase == 1)
		{
			// Its second place is its own; from then on it goes by her.
			Run(900);
			CHECK(std::fabs(Dragon()->Body.Motion.Position[0] - X) < 2.0f);
		}
	}
	// The next are gone at once.
	for (const int32 Phase : {3, 4})
	{
		BreaksBar();
		Run(2);
		CHECK(Dragon()->Phase() == Phase);
	}
	BreaksBar();
	Run(2);
	CHECK(Gauge() == nullptr);

	// The last blow: it falls, and the view whitens before the battle is over.
	bool bWhitened = false;
	const auto SeesWhite = [&]
	{
		const FScreenFade& Fade = Objects.Screens.Fade;
		bWhitened = bWhitened || (Fade.Shade() == FScreenFade::EShade::White && 0 < Fade.Opacity());
	};
	Walk.Win(SeesWhite);
	REQUIRE(Dragon() != nullptr);
	CHECK(Dragon()->Phase() == FLastDragon::LastPhase);
	REQUIRE(Walk.Until([&] { SeesWhite(); return !Plays(Walk); }, 3000));
	CHECK(bWhitened);
}

TEST_CASE("The Six-Eyed Beast's heads come in on its necks, each struck on its own, and it falls with the last",
	"[Games][GameData][LastBattles]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("LastBattlesBeast");
	FGameSaves Saves(Folder.Path);
	auto Begun = StoriesRead();
	Begun->LastBattles = {1, {-1, -1, -1, -1, -1}, 1, 100};
	FRoundWalk Walk = WithGame(Found, std::move(Begun), Saves);
	Open(Walk, AtticBooks::LastBattles);
	Send(Walk, PlayerCharacter::Gwendolyn);
	CHECK(Walk.Scene->MapStage() == 0);
	REQUIRE(Walk.Scene->Objects()->Arrangement() != nullptr);
	CHECK(Walk.Scene->Objects()->Arrangement()->State().BossType == FBeastPart::Type);
	FRefinedObjects& Objects = *Walk.Player().Objects;
	const auto Beast = [&]() -> FSixEyedBeast*
	{
		for (const std::unique_ptr<FRefinedObject>& Made : Walk.Scene->Objects()->Arrangement()->Issued())
		{
			if (Made->ObjectType == FBeastPart::Type && Made->Variant == FBeastPart::LastVariant)
			{
				return static_cast<FSixEyedBeast*>(Made.get());
			}
		}
		return nullptr;
	};
	REQUIRE(Walk.Until([&] { return Beast() != nullptr && Beast()->HeadsLeft() == FBeastPart::HeadCount; }, 600));
	const auto Gauge = [&](const FRefinedObject& Of) { return Objects.Gauges().StandingFor(Of); };
	REQUIRE(Walk.Until([&] { return Gauge(*Beast()->Head(0)) != nullptr; }, 600));
	// Each head its own gauge, and the body none.
	std::set<FBeastHead::EElement> Elements;
	for (int32 Neck = 0; Neck < FBeastPart::HeadCount; ++Neck)
	{
		CHECK(Gauge(*Beast()->Head(Neck)) != nullptr);
		Elements.insert(Beast()->Head(Neck)->Element());
	}
	CHECK(Elements.size() == static_cast<std::size_t>(FBeastPart::HeadCount));
	CHECK(Gauge(*Beast()) == nullptr);

	// Left to itself it strikes with its hands and with both, which brings spikes out of the ground, and its heads breathe
	// fire, ice and poison. It leaps once a head's gauge has broken.
	std::set<uint16> Seen, Breathed;
	bool bSpikes = false, bPillar = false;
	const auto Lives = [&] { Walk.Player().HitPoints = std::max(Walk.Player().HitPoints, 500); };
	const auto SawAll = [&]
	{
		Lives();
		Seen.insert(Beast()->Action());
		for (int32 Neck = 0; Neck < FBeastPart::HeadCount; ++Neck)
		{
			Breathed.insert(Beast()->Head(Neck)->Action());
		}
		Objects.ForEach([&](const FRefinedObject& Part)
		{
			bSpikes = bSpikes || (Part.ObjectType == FBeastPart::Type && Part.Variant == FBeastPart::SpikeVariant);
			bPillar = bPillar || (Part.ObjectType == FBeastPart::Type && Part.Variant == FBeastPart::PillarTopVariant);
		});
		const auto Any = [&](std::initializer_list<uint16> Of)
		{
			return std::any_of(Of.begin(), Of.end(), [&](uint16 Action) { return Breathed.contains(Action); });
		};
		return Seen.contains(BeastAction::GreatBlow) && bSpikes && bPillar
			&& Any({BeastHeadAction::Fireballs, BeastHeadAction::GreatFireball, BeastHeadAction::RingOfFire})
			&& Any({BeastHeadAction::PoisonStream, BeastHeadAction::PoisonBreath});
	};
	CHECK(Walk.Until(SawAll, 20000));
	CHECK_FALSE(Seen.contains(BeastAction::Leap));

	// Its heads' gauges broken and their hit points all but out, she strikes them one after another.
	const int32 Battle = Walk.Exits().MapStage().Battle;
	std::set<int32> Left;
	for (int32 Frames = 0; Frames < 12000 && !Walk.Scene->Memory().HasWon(Battle); ++Frames)
	{
		Lives();
		if (FSixEyedBeast* Foe = Beast())
		{
			Left.insert(Foe->HeadsLeft());
			Seen.insert(Foe->Action());
			const FRefinedObject* Next = nullptr;
			Objects.ForEach([&](FRefinedObject& Part)
			{
				if (Part.ObjectType != FBeastPart::Type || Part.Variant < FBeastPart::FireHeadVariant
					|| FBeastPart::PoisonHeadVariant < Part.Variant || Part.HitPoints <= 0)
				{
					return;
				}
				Part.HitPoints = 1;
				if (FBossGauge* Of = Gauge(Part))
				{
					Of->Reserve = 0;
					Of->bActive = false;
				}
				Next = &Part;
			});
			if (Frames % 60 == 0 && Next != nullptr)
			{
				const FStrikeBox Throat = Next->Boxes().Kinds[StrikeKind::Body].At(Next->Body.Motion.Position[0],
					Next->Body.Motion.Position[1]);
				if (!Throat.Empty())
				{
					constexpr float Beside = 60.0f;
					Walk.Player().ComeOut({(0.0f < Foe->Facing() ? Throat.X1 : Throat.X0) + Foe->Facing() * Beside, Throat.Y1},
						-Foe->Facing(), false);
				}
			}
		}
		Walk.Run(1, Frames % 8 < 2 ? std::initializer_list<ELogicalInput>{ELogicalInput::Square, ELogicalInput::Guard,
			ELogicalInput::Tap} : std::initializer_list<ELogicalInput>{});
	}
	// One falls before another, though a blow may take two at once.
	CHECK(Left.contains(0));
	CHECK(3 <= Left.size());
	REQUIRE(Walk.Scene->Memory().HasWon(Battle));
	REQUIRE(Walk.Until([&] { return !Plays(Walk); }, 3000));
	CHECK(Game(Walk).LastBattles.Sent == FOrder{0, -1, -1, -1, -1});
}

TEST_CASE("Galon's heads come in with it, each struck on its own, and fall with it", "[Games][GameData][LastBattles]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("LastBattlesGalon");
	FGameSaves Saves(Folder.Path);
	auto Begun = StoriesRead();
	Begun->LastBattles = {2, {0, -1, -1, -1, -1}, 1, 100};
	FRoundWalk Walk = WithGame(Found, std::move(Begun), Saves);
	Open(Walk, AtticBooks::LastBattles);
	Send(Walk, PlayerCharacter::Oswald);
	CHECK(Walk.Scene->MapStage() == 1);
	REQUIRE(Walk.Scene->Objects()->Arrangement() != nullptr);
	CHECK(Walk.Scene->Objects()->Arrangement()->State().BossType == FGalon::Type);
	FRefinedObjects& Objects = *Walk.Player().Objects;
	// Its wraith is drawn out of a file of its own.
	CHECK(Objects.BodyAnimations(FGalon::Type, FGalon::WraithSprites) != nullptr);
	const auto Galon = [&]() -> FGalon*
	{
		for (const std::unique_ptr<FRefinedObject>& Made : Walk.Scene->Objects()->Arrangement()->Issued())
		{
			if (Made->ObjectType == FGalon::Type && Made->Variant == FGalon::BodyVariant)
			{
				return static_cast<FGalon*>(Made.get());
			}
		}
		return nullptr;
	};
	REQUIRE(Walk.Until([&] { return Galon() != nullptr && Galon()->HeadsLeft() == FGalon::HeadCount; }, 600));
	const auto Gauge = [&](const FRefinedObject& Of) { return Objects.Gauges().StandingFor(Of); };
	REQUIRE(Walk.Until([&] { return Gauge(*Galon()) != nullptr; }, 600));
	for (int32 Number = 0; Number < FGalon::HeadCount; ++Number)
	{
		REQUIRE(Galon()->Head(Number) != nullptr);
		CHECK(Galon()->Head(Number)->Body.Motion.Position == Galon()->Body.Motion.Position);
		CHECK(0 < Galon()->Head(Number)->HitPoints);
		// Their gauges stand after its own, each new one next to it.
		const std::size_t Place = static_cast<std::size_t>(FGalon::HeadCount - Number);
		CHECK(Objects.Gauges().All()[Place].Body == Galon()->Head(Number));
	}
	CHECK(Objects.Gauges().All()[0].Body == Galon());

	// Left to itself it comes to its tongue, its breath, its wraith, its long walk and its necks underground.
	std::set<uint16> Seen;
	const auto Lives = [&] { Walk.Player().HitPoints = std::max(Walk.Player().HitPoints, 500); };
	const auto SawAll = [&]
	{
		Lives();
		Seen.insert(Galon()->Action());
		return Seen.contains(GalonAction::Tongue) && Seen.contains(GalonAction::Breathe) && Seen.contains(GalonAction::CallWraith);
	};
	CHECK(Walk.Until(SawAll, 20000));

	// Its gauges broken and its hit points all but out, she strikes its heads, and its chest as it opens without them.
	const int32 Battle = Walk.Exits().MapStage().Battle;
	bool bHeadless = false;
	for (int32 Frames = 0; Frames < 12000 && !Walk.Scene->Memory().HasWon(Battle); ++Frames)
	{
		Lives();
		Objects.ForEach([&](FRefinedObject& Part)
		{
			if (Part.ObjectType != FGalon::Type || FGalon::HeadVariant < Part.Variant)
			{
				return;
			}
			Part.HitPoints = std::min(Part.HitPoints, 1);
			if (FBossGauge* Of = Gauge(Part))
			{
				Of->Reserve = 0;
				Of->bActive = false;
			}
		});
		if (FGalon* Foe = Galon())
		{
			bHeadless = bHeadless || Foe->HeadsLeft() == 0;
			if (Frames % 60 == 0 && 0 < Foe->HitPoints)
			{
				// Its heads come down to her, its chest is above her reach from the ground.
				constexpr float Before[] = {250.0f, 350.0f, 450.0f}, BesideChest = 100.0f;
				std::array<float, 2> Place = Foe->Body.Motion.Position;
				Place[0] += Foe->Facing() * Before[Frames / 60 % 3];
				const FStrikeBox Chest = Foe->Boxes().Kinds[StrikeKind::Body].At(Foe->Body.Motion.Position[0],
					Foe->Body.Motion.Position[1]);
				if (Foe->Action() == GalonAction::OpenChest && !Chest.Empty())
				{
					Place = {(0.0f < Foe->Facing() ? Chest.X1 : Chest.X0) + Foe->Facing() * BesideChest, Chest.Y1};
				}
				Walk.Player().ComeOut(Place, -Foe->Facing(), false);
			}
		}
		Walk.Run(1, Frames % 8 < 2 ? std::initializer_list<ELogicalInput>{ELogicalInput::Square, ELogicalInput::Guard,
			ELogicalInput::Tap} : std::initializer_list<ELogicalInput>{});
	}
	CHECK(bHeadless);
	REQUIRE(Walk.Scene->Memory().HasWon(Battle));
	// What it called to its side falls after it: none of them fells her as it lies. Its lost heads are out of play.
	Walk.Run(2);
	Objects.ForEach([&](const FRefinedObject& Left)
	{
		INFO("type " << Left.ObjectType << ", variant " << Left.Variant << ", action " << Left.Action());
		CHECK((Left.ObjectType == FGalon::Type || FellWithTheBattle(Left)));
	});
	REQUIRE(Walk.Until([&] { return !Plays(Walk); }, 3000));
	CHECK(Game(Walk).LastBattles.Sent == FOrder{0, 3, -1, -1, -1});
}

TEST_CASE("The Cauldron rises, breaks down with its core open and falls as its eye does", "[Games][GameData][LastBattles]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("LastBattlesCauldron");
	FGameSaves Saves(Folder.Path);
	auto Begun = StoriesRead();
	Begun->LastBattles = {4, {0, 3, 4, -1, -1}, 1, 100};
	FRoundWalk Walk = WithGame(Found, std::move(Begun), Saves);
	Open(Walk, AtticBooks::LastBattles);
	Send(Walk, PlayerCharacter::Cornelius);
	CHECK(Walk.Scene->MapStage() == 3);
	REQUIRE(Walk.Scene->Objects()->Arrangement() != nullptr);
	CHECK(Walk.Scene->Objects()->Arrangement()->State().BossType == FCauldron::Type);
	constexpr int32 DroneType = 37;
	FRefinedObjects& Objects = *Walk.Player().Objects;
	const auto Count = [&](int32 Type, int32 Variant)
	{
		int32 Counted = 0;
		Objects.ForEach([&](const FRefinedObject& Made) { Counted += Made.ObjectType == Type && Made.Variant == Variant; });
		return Counted;
	};
	const auto Part = [&](int32 Variant) -> FRefinedObject*
	{
		FRefinedObject* Of = nullptr;
		Objects.ForEach([&](FRefinedObject& Made)
		{
			Of = Of == nullptr && Made.ObjectType == FCauldron::Type && Made.Variant == Variant ? &Made : Of;
		});
		return Of;
	};
	const auto Body = [&] { return Part(FCauldron::BodyVariant); };
	const auto Eye = [&] { return Part(FCauldron::EyeVariant); };
	const auto Does = [&](uint16 Action) { return [&, Action] { return Body() != nullptr && Body()->Action() == Action; }; };
	const auto Lives = [&] { Walk.Player().HitPoints = std::max(Walk.Player().HitPoints, 500); };
	const auto Comes = [&](auto Come, int32 Most) { return Walk.Until([&] { Lives(); return Come(); }, Most); };

	// It rises out of the ground with all that is fastened to it, its eye with a gauge of its own.
	REQUIRE(Comes([&] { return Eye() != nullptr; }, 600));
	CHECK(Count(FCauldron::Type, FCauldron::EyeVariant) == 1);
	CHECK(Count(FCauldron::Type, FCauldron::ArmVariant) == FCauldron::ArmCount);
	CHECK(Count(FCauldron::Type, FCauldron::TentacleVariant) == FCauldron::TentacleCount);
	CHECK(Count(FCauldron::Type, FCauldron::EngineVariant) == FCauldron::EngineCount);
	REQUIRE(Comes([&] { return Objects.Gauges().StandingFor(*Body()) != nullptr && Objects.Gauges().Of(*Eye()) != nullptr; }, 900));

	// She is put beside one of its bodies now and then, and strikes at it; its eye, and it too at the last, at their last
	// hit points.
	int32 Struck = 0;
	const auto StrikesAt = [&](FRefinedObject* Of)
	{
		Lives();
		if (Struck++ % 60 == 0 && Of != nullptr && 0 < Of->HitPoints)
		{
			const std::array<float, 2>& At = Of->Body.Motion.Position;
			if (const FStrikeBox Box = Of->Boxes().Kinds[StrikeKind::Body].At(At[0], At[1]); !Box.Empty())
			{
				Walk.Player().ComeOut({Box.X0 - 40.0f, (Box.Y0 + Box.Y1) * 0.5f + 40.0f}, 1.0f, false);
			}
		}
		Walk.Run(1, Struck % 8 < 2 ? std::initializer_list<ELogicalInput>{ELogicalInput::Square, ELogicalInput::Guard,
			ELogicalInput::Tap} : std::initializer_list<ELogicalInput>{});
	};
	const auto AllButOut = [&](FRefinedObject* Of)
	{
		if (Of != nullptr)
		{
			Of->HitPoints = std::min(Of->HitPoints, 1);
			if (FBossGauge* Gauge = Objects.Gauges().StandingFor(*Of))
			{
				Gauge->Reserve = 0;
				Gauge->bActive = false;
			}
		}
	};
	const auto Until = [&](auto Come, auto Body, auto Weaken)
	{
		for (int32 Frames = 0; Frames < 6000 && !Come(); ++Frames)
		{
			Weaken();
			StrikesAt(Body());
		}
		return Come();
	};

	// Its eye out of hit points, it breaks down and calls drones to its side; its core open, it can be struck itself. A
	// bar of its gauge broken, it stands up again.
	REQUIRE(Until(Does(CauldronAction::BreakDown), Eye, [&] { AllButOut(Eye()); }));
	REQUIRE(Until(Does(CauldronAction::Close), Body, [&]
	{
		if (FBossGauge* Gauge = Objects.Gauges().StandingFor(*Body()))
		{
			Gauge->Bar = std::min(Gauge->Bar, 1);
		}
	}));
	CHECK(0 < Count(DroneType, 0));
	REQUIRE(Comes([&] { return !Does(CauldronAction::Close)(); }, 1200));
	CHECK(0 < Eye()->HitPoints);

	// Left alone, it stands up by itself once its core has been open for its time.
	REQUIRE(Until(Does(CauldronAction::BreakDown), Eye, [&] { AllButOut(Eye()); }));
	REQUIRE(Comes(Does(CauldronAction::Close), 3000));
	REQUIRE(Comes([&] { return !Does(CauldronAction::Close)(); }, 1200));

	// All but out of hit points itself it makes its last stand, until its eye is struck out of it.
	REQUIRE(Until(Does(CauldronAction::BreakDown), Eye, [&] { AllButOut(Eye()); }));
	REQUIRE(Until(Does(CauldronAction::Close), Body, [&] { AllButOut(Body()); }));
	REQUIRE(Comes([&] { return !Does(CauldronAction::Close)(); }, 1200));
	const int32 Battle = Walk.Exits().MapStage().Battle;
	REQUIRE(Until([&] { return Walk.Scene->Memory().HasWon(Battle); }, Eye, [&] { AllButOut(Eye()); }));
	Walk.Run(2);
	Objects.ForEach([&](const FRefinedObject& Left)
	{
		INFO("type " << Left.ObjectType << ", variant " << Left.Variant << ", action " << Left.Action());
		CHECK((Left.ObjectType == FCauldron::Type || FellWithTheBattle(Left)));
	});
	// The eye drops to the ground, and lies there.
	const auto DeadEye = [&] { return static_cast<FCauldronDeadEye*>(Part(FCauldron::DeadEyeVariant)); };
	REQUIRE(Comes([&] { return DeadEye() != nullptr; }, 300));
	CHECK_FALSE(DeadEye()->HasFallen());
	REQUIRE(Comes([&] { return DeadEye()->HasFallen(); }, 600));
	CHECK(DeadEye()->Grounded());
	REQUIRE(Comes([&] { return !Plays(Walk); }, 3000));
	CHECK(Game(Walk).LastBattles.Sent == FOrder{0, 3, 4, 1, -1});
}

TEST_CASE("Another order than the prophecy's is told of, and the battles begin anew", "[Games][GameData][LastBattles]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("LastBattlesWrong");
	FGameSaves Saves(Folder.Path);
	auto Begun = StoriesRead();
	Begun->LastBattles = {5, {0, 1, 2, 3, -1}, 1, 100};
	for (const std::size_t Prophecy : {2u, 3u, 4u, 5u})
	{
		Begun->Progress.TextFound[Prophecy] = Begun->Progress.TextCopies[Prophecy] = 1;
	}
	FRoundWalk Walk = WithGame(Found, std::move(Begun), Saves);

	// Left for the attic, the battles wait as they were; the books of those who have fought ask before they are opened.
	Open(Walk, AtticBooks::LastBattles);
	CHECK(ToFighters(Walk).Battle() == 5);
	const auto Shelf = [&] { return Walk.Screens().Shelf.get(); };
	// The prophecies may be read up again before one is sent.
	Walk.Run(1, {MenuEquip});
	REQUIRE(Walk.Until([&] { return Shelf() != nullptr && Shelf()->Running(); }, 300));
	CHECK(Shelf()->Chosen() == 2);
	Walk.CloseShelf();
	ToFighters(Walk);
	Walk.Run(40);
	Walk.Run(1, {MenuCancel});
	constexpr int32 AsksAttic = 0x80, AnotherOrder = 0xA1;
	REQUIRE(Walk.Until([&] { return Walk.AsksByQuestion(); }, 30));
	CHECK(Walk.Screens().Question.Message() == AsksAttic);
	Walk.Answer(FQuestionDialog::EAnswer::Yes);
	REQUIRE(Walk.Until([&] { return Walk.Objects().Attic != nullptr; }, 900));
	Walk.ToAttic();
	CHECK(Walk.Objects().Attic->ComesOutOf == AtticBooks::LastBattles);
	CHECK(Walk.Objects().Attic->InOrder(PlayerCharacter::Oswald));
	CHECK_FALSE(Walk.Objects().Attic->InOrder(PlayerCharacter::Velvet));
	CHECK(Walk.Objects().Attic->Lying == AtticBooks::Endings);
	CHECK(Walk.Objects().Attic->Standing[AtticBooks::LastBattles].Played == 5);

	Open(Walk, AtticBooks::LastBattles);
	Send(Walk, PlayerCharacter::Velvet);
	WinAtOnce(Walk);
	Reads(Walk, AnotherOrder);
	// The shelf is opened to her at the prophecy that tells the order.
	REQUIRE(Walk.Until([&] { return Shelf() != nullptr && Shelf()->Running(); }, 300));
	CHECK(Shelf()->Chosen() == 3);
	Walk.CloseShelf();
	CHECK(Game(Walk).LastBattles.Sent == Nobody);
	CHECK(Game(Walk).LastBattles.Battle == 0);
	SavesNothing(Walk);
	REQUIRE(Walk.Until([&] { return Walk.Objects().Attic != nullptr; }, 900));
	Walk.ToAttic();
	CHECK(Walk.Objects().Attic->Lying == AtticBooks::Endings);
	CHECK_FALSE(Game(Walk).bCleared());
	CHECK_FALSE(Saves.HasCleared());
}

TEST_CASE("The endings' book shows the one the game has come to, and empties the battles' order", "[Games][GameData][LastBattles]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const FSavesFolder Folder("Endings");
	FGameSaves Saves(Folder.Path);
	for (const bool bSawAll : {false, true})
	{
		auto Begun = StoriesRead();
		Begun->LastBattles = {2, {1, -1, -1, -1, -1}, 1, 100};
		Begun->Flags.set(GameFlag::BookLies + AtticBooks::Endings);
		Begun->Flags.set(GameFlag::Cleared);
		for (std::size_t Scene = 0; bSawAll && Scene < GameFlag::LastScenesAsked; ++Scene)
		{
			Begun->Flags.set(GameFlag::LastScenes + Scene);
		}
		FRoundWalk Walk = WithGame(Found, std::move(Begun), Saves);
		Open(Walk, AtticBooks::Endings);
		CHECK(Game(Walk).LastBattles.Sent == Nobody);
		const uint64 Counted = Game(Walk).LastBattles.Frames;
		SavesNothing(Walk);
		REQUIRE(Walk.Until([&] { return Walk.Objects().Attic != nullptr; }, 900));
		Walk.ToAttic();
		CHECK_FALSE(Walk.Objects().Attic->ComesOutOf);
		CHECK(Walk.Objects().Attic->Lying == AtticBooks::Count);
		CHECK(Walk.Objects().Attic->bAsksEnding == bSawAll);
		CHECK(Game(Walk).LastBattles.Frames == Counted);
		CHECK(Game(Walk).Flags.test(GameFlag::EndingScenes + 2) == bSawAll);
		// The last scene of each comes after its roll alone.
		CHECK_FALSE(Game(Walk).Flags.test(GameFlag::LastPart));
		CHECK_FALSE(Game(Walk).Flags.test(GameFlag::WholeRollSeen));
	}

	// Its battles begin anew too once the book of one who has fought there is opened.
	auto Begun = StoriesRead();
	Begun->LastBattles = {2, {1, -1, -1, -1, -1}, 1, 100};
	FRoundWalk Walk = WithGame(Found, std::move(Begun), Saves);
	Open(Walk, PlayerCharacter::Velvet);
	CHECK(Game(Walk).LastBattles.Battle == 2);
	Open(Walk, PlayerCharacter::Cornelius);
	CHECK(Game(Walk).LastBattles.Battle == 0);
}
