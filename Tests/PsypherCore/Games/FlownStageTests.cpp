#include "Simulation/Combat/BossGauge.h"
#include "Simulation/Combat/HitRecord.h"
#include "Simulation/Enemies/Battleship.h"
#include "Simulation/Enemies/Dwarf.h"
#include "Simulation/Enemies/Elemental.h"
#include "Simulation/Enemies/GyroDwarf.h"
#include "Simulation/Enemies/Salamander.h"
#include "Simulation/Enemies/Warrior.h"
#include "Simulation/Enemies/StageDevice.h"
#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Enemies/Valkyrie.h"
#include "Simulation/Enemies/Vulcan.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Support/RoundWalk.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	/** Mercedes's round that ends in a flight, and its stage flown through. */
	constexpr int32 Valentine = 1;
	constexpr std::string_view Flight = "MAPSTAGE53";
	/** Her actions on it: her ride in, her ride off its end, her landing. */
	constexpr uint16 RideIn = 114, FlyOut = 115, Land = 116;

	/** The same stage begun with the round's second flag raised (its battle won before). */
	FRoundWalk BegunWonBefore(const FFoundRelease& Found)
	{
		auto Opened = FGameFiles::Open(Found, ELanguage::English);
		REQUIRE(Opened);
		FRoundWalk Walk{std::make_unique<FGameFiles>(std::move(*Opened)), ReleasePlatform(Found.Release), {}, {}};
		REQUIRE_FALSE(Walk.Files->BindMode(EArchiveSet::Refined));
		FStageRound Round;
		Round.Character = PlayerCharacter::Mercedes;
		Round.Number = Valentine;
		Round.bFlag1 = true;
		auto Loaded = FRefinedStageScene::LoadMapStage(*Walk.Files, Walk.Platform, RoundFile(Round.Character, Valentine),
			Flight, Round);
		REQUIRE(Loaded);
		Walk.Scene = std::move(*Loaded);
		REQUIRE_FALSE(Walk.Scene->AddPlayerAt(*Walk.Files, Walk.Platform, Round.Character, {}));
		return Walk;
	}

	/** She has ridden in: flying the stage. */
	void RiddenIn(FRoundWalk& Walk)
	{
		REQUIRE(Walk.Until([&] { return Walk.Player().Action() != RideIn; }, 300));
		Walk.Run(2);
		REQUIRE(Walk.Player().Action() == PlayerAction::Walk);
	}

	/** Whether a body is still among the stage's objects, as the type it was, and not ended: a body dropped leaves its
	 * memory to whatever is made next. */
	bool Listed(FRefinedObjects& Objects, const FRefinedObject* Body, int32 Type)
	{
		bool bListed = false;
		Objects.ForEach([&](FRefinedObject& Object)
		{
			bListed = bListed || (&Object == Body && Object.ObjectType == Type && !Object.Ended());
		});
		return bListed;
	}

	/** Frames run, her hit points kept full, until something has come; false when it does not in the frames given. */
	bool Unhurt(FRoundWalk& Walk, const std::function<bool()>& Come, int32 Most)
	{
		return Walk.Until([&]
		{
			Walk.Player().HitPoints = Walk.Player().MostHitPoints();
			return Come();
		}, Most);
	}
}

TEST_CASE("Mercedes rides onto a stage flown through, which scrolls her round its laps", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Mercedes, Valentine, Flight);
	const FRefinedObjects& Objects = Walk.Objects();
	const FStageCameraTask& Camera = Objects.Camera();
	FRefinedPlayer& Player = Walk.Player();
	REQUIRE(Player.Action() == RideIn);
	CHECK(Player.FliesThrough());
	CHECK(Camera.Sequence.Mode() == EStageCameraMode::Scroll);
	CHECK(Camera.Sequence.ScrollSpeed == 6.0f);
	// She is put far behind where she comes out, round the stage's end should that be behind its start, the scroll
	// carrying her already; her ride carries her in.
	const float Entered = Player.Body.Motion.Position[0];
	Walk.Run(1);
	CHECK(std::remainder(Player.Body.Motion.Position[0] - (Entered - 1600.0f + 6.0f), Walk.Scene->Layout().StageWidth) ==
		Catch::Approx(0.0f).margin(0.01f));
	RiddenIn(Walk);

	// Flying it, her move is a speed of its own, set outright, the scroll carrying her besides.
	Walk.Run(10, {ELogicalInput::Right});
	CHECK(Player.Velocity()[0] == Catch::Approx(9.8f));
	// Neither stunned nor made small there, though slowed.
	FHitRecord Blow;
	CHECK(Player.AddStatus(StatusNumber::Stun, 1000.0f, 60.0f, 0.0f, Blow) == nullptr);
	CHECK(Player.AddStatus(StatusNumber::Small, 1000.0f, 60.0f, 0.0f, Blow) == nullptr);
	CHECK(Player.AddStatus(StatusNumber::Slow, 1000.0f, 1.0f, 0.0f, Blow) != nullptr);
	Walk.Run(3);
	REQUIRE_FALSE(Player.HasEffect(EffectKind::Slow));
	// The battle holds her within the view as it stood before its scroll, however she flies back.
	REQUIRE(Objects.Encounter->State().HoldsDoors());
	Walk.Run(120, {ELogicalInput::Left});
	// The radar tells in its window that it is jammed; the round's map has none there.
	constexpr std::size_t SmallMapView = 47, RadarView = 48;
	CHECK_FALSE(Walk.Frame.Views()[RadarView].Items.empty());
	CHECK(Walk.Frame.Views()[SmallMapView].Items.empty());
	CHECK(Objects.NearerTheView(Player.Body.Motion.Position[0]) ==
		Catch::Approx(Camera.Left() - Camera.Sequence.ScrollSpeed).margin(0.01f));

	// Round a lap the camera keeps her in its view as she flies (a blow's shove, which comes after the hold, may carry
	// her past it for the frame it lands); once its opening is past, the stage's first lap is left behind.
	float Farthest = 0.0f;
	REQUIRE(Unhurt(Walk, [&]
	{
		if (Player.Action() != ObjectAction::Flinch && Player.Action() != ObjectAction::Down)
		{
			Farthest = std::max(Farthest,
				std::fabs(Objects.NearerTheView(Player.Body.Motion.Position[0]) - Camera.Pose().X));
		}
		return Camera.Sequence.ShootingLapOffset != 0.0f;
	}, 2600));
	CHECK(Farthest <= Catch::Approx(400.0f / Camera.Pose().Zoom + Camera.Sequence.ScrollSpeed).margin(0.01f));
	CHECK(Camera.Sequence.ShootingLapOffset == Walk.Scene->Layout().StageWidth);
	const FStageLayers& Layers = Walk.Scene->StageLayers();
	for (const std::string_view Label : {"SHOOTING_LOOP0", "SHOOTING_LOOP1", "SHOOTING_LOOP2"})
	{
		INFO(Label);
		CHECK(Layers.Item(Layers.Find(Label))->State == 1);
	}
}

TEST_CASE("On a stage flown through, a foe left far behind the view is gone", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Mercedes, Valentine, Flight);
	RiddenIn(Walk);
	const FStageEncounter& Arrangement = *Walk.Scene->Objects()->Arrangement();
	const auto Foe = std::ranges::find_if(Arrangement.Issued(),
		[](const std::unique_ptr<FRefinedObject>& Made) { return Made->Group == 0 && !Made->Ended(); });
	REQUIRE(Foe != Arrangement.Issued().end());
	FRefinedObject* Left = Foe->get();
	const FStageCameraTask& Camera = Walk.Objects().Camera();
	const auto Put = [&](float X)
	{
		Left->Body.Motion.Position = {X, Camera.Pose().Y};
		Left->Body.Motion.Previous = Left->Body.Motion.Position;
	};
	const auto Issued = [&]
	{
		return std::ranges::any_of(Arrangement.Issued(),
			[&](const std::unique_ptr<FRefinedObject>& Made) { return Made.get() == Left; });
	};
	// Not yet seen in the view, it stays however far behind; seen, it goes once more than 500 behind.
	Put(Camera.Left() - 700.0f);
	Walk.Run(2);
	REQUIRE(Issued());
	Put(Camera.Pose().X);
	Walk.Run(1);
	Put(Camera.Left() - 450.0f);
	Walk.Run(1);
	REQUIRE(Issued());
	Put(Camera.Left() - 700.0f);
	Walk.Run(2);
	CHECK_FALSE(Issued());
}

TEST_CASE("Its battle won before, she rides off the stage flown through and goes on by its end", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = BegunWonBefore(Found);
	const std::optional<std::size_t> End = Walk.Round().DoorOf(Walk.Scene->MapStage(), "PORTAL_CLEAR");
	REQUIRE(End);
	// Its ways out are shut: she leaves only by flying off.
	CHECK_FALSE(Walk.Exits().Leads(Walk.Exit("PORTAL_CLEAR")));
	REQUIRE(Walk.Until([&] { return Walk.Player().Action() == FlyOut; }, 300));
	const std::size_t From = Walk.Scene->MapStage();
	float Fastest = 0.0f;
	REQUIRE(Walk.Until([&]
	{
		Fastest = std::max(Fastest, Walk.Objects().Camera().Sequence.ScrollSpeed);
		return Walk.Scene->MapStage() != From;
	}, 600));
	CHECK(Fastest == 20.0f);
	CHECK(Walk.Scene->MapStage() == *Walk.Round().StageBehind(*End));
	CHECK_FALSE(Walk.Player().FliesThrough());
}

TEST_CASE("Its battle won, the stage flown through runs out beneath her and she lands at its end", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const bool bAfterALap = GENERATE(false, true);
	INFO((bAfterALap ? "won after a lap" : "won on the first lap"));
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Mercedes, Valentine, Flight);
	FRefinedObjects& Objects = Walk.Scene->Objects()->Objects();
	const FStageCameraTask& Camera = Objects.Camera();
	FRefinedPlayer& Player = Walk.Player();
	RiddenIn(Walk);
	if (bAfterALap)
	{
		REQUIRE(Unhurt(Walk, [&] { return Camera.Sequence.ShootingLapOffset != 0.0f; }, 2600));
	}
	Walk.Run(60);
	// The battle won: its foes fall, its results come up and the stage starts to run out. She is kept out of the play
	// of what is still about.
	Objects.bWonHere = true;
	Player.Shelter(3600);
	REQUIRE(Walk.Until([&] { return Player.Action() == Land; }, 600));
	float Fastest = 0.0f;
	bool bLandedFirst = false;
	REQUIRE(Unhurt(Walk, [&]
	{
		Fastest = std::max(Fastest, Camera.Sequence.ScrollSpeed);
		bLandedFirst = bLandedFirst || (Objects.Landed() && !Objects.RunOutDone());
		return Objects.RunOutDone();
	}, 3000));
	CHECK(bLandedFirst);
	CHECK(Camera.Sequence.ScrollSpeed == 0.0f);
	// Won on the first lap, the scroll hurries round to the stage's start, where its end stands; after a lap, the end
	// is brought to just past the view, the scroll going on at the speed the stage's device last set.
	CHECK((bAfterALap ? Fastest == 8.0f : 8.0f < Fastest && Fastest <= 24.0f));
	const FStageLayers& Layers = Walk.Scene->StageLayers();
	const FStageExit& Exit = Walk.Exit("PORTAL_CLEAR");
	const float Moved = Layers.Item(Exit.Item)->Offset[0];
	CHECK((bAfterALap ? 0.0f < Moved : Moved == 0.0f));
	const auto* Authored = std::get_if<FPortalFields>(&Layers.Definition(Exit.Item)->Fields);
	REQUIRE(Authored != nullptr);
	CHECK(Exit.Portal->Pos[0] == Authored->Pos[0] + Moved);
	CHECK(Layers.Item(Layers.Find("ST_CLEAR0"))->State == 1);
	// The view is held over the end's ground, walled at its sides though the stage loops, and follows her again once
	// the results, up since the battle was won, are closed.
	CHECK(Camera.HorizontalWall);
	CHECK(Walk.Scene->Layout().Bounds.Left == Moved + 320.0f);
	CHECK(Walk.Scene->Layout().Bounds.Right == Moved + 1920.0f);
	REQUIRE(Walk.CloseResults());
	REQUIRE(Walk.Until([&] { return Camera.Sequence.Mode() == EStageCameraMode::Follow; }, 300));
	CHECK(Moved + 320.0f <= Camera.Left());
	CHECK(Camera.Right() <= Moved + 1920.0f);
	// She lands on it, on foot, by its end's door, which leads on.
	REQUIRE(Walk.Until([&] { return Player.Action() != Land; }, 300));
	CHECK_FALSE(Player.FliesThrough());
	REQUIRE(Walk.Until([&] { return Player.Grounded(); }, 300));
	CHECK(Walk.Exits().Open(Exit));
}

TEST_CASE("On a stage flown through, the battleship keeps to the view's far side until its flamethrower is down, then "
	"goes its own ways", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Mercedes, Valentine, Flight);
	RiddenIn(Walk);
	FRefinedObjects& Objects = Walk.Scene->Objects()->Objects();
	const FStageCameraTask& Camera = Objects.Camera();
	const auto Find = [&](int32 Variant)
	{
		FRefinedEnemy* Made = nullptr;
		Objects.ForEach([&](FRefinedObject& Object)
		{
			if (Made == nullptr && Object.ObjectType == FBattleship::FlownType && Object.Variant == Variant
				&& !Object.Ended())
			{
				Made = Object.AsEnemy();
			}
		});
		return Made;
	};
	const auto Shots = [&](int32 Kind)
	{
		std::vector<const FRefinedShot*> Loosed;
		Objects.ForEach([&](FRefinedObject& Object)
		{
			const FRefinedShot* Shot = Object.AsShot();
			if (Shot != nullptr && Shot->Kind() == Kind && !Object.Ended())
			{
				Loosed.push_back(Shot);
			}
		});
		return Loosed;
	};
	// Off by less than a margin from a share of the view across, round the stage's loop.
	const auto Near = [&](const FRefinedObject& Object, float Across, float Margin)
	{
		const float Toward = Camera.Left() + (Camera.Right() - Camera.Left()) * Across;
		return std::fabs(std::remainder(Object.Body.Motion.Position[0] - Toward, Walk.Scene->Layout().StageWidth))
			< Margin;
	};

	// It comes out as the view reaches it, its own flamethrower aboard.
	FRefinedEnemy* Ship = nullptr;
	REQUIRE(Unhurt(Walk, [&] { return (Ship = Find(0)) != nullptr; }, 3000));
	auto* Flamethrower = static_cast<FBattleshipFlamethrower*>(Find(FBattleshipFlamethrower::FlownVariant));
	REQUIRE(Flamethrower != nullptr);

	// Its flamethrower is gone until it first comes up, which the ship takes for its being down: it goes its own ways at
	// once, its thunder first (a missile, should it have chosen before its flamethrower was gone), its shield's round,
	// four missiles, then its thunder from the view's edge.
	// Its missiles set off backward and pass through floors; its flamethrower looses three flames at a time, each
	// turning with its flight.
	std::vector<uint16> Chosen;
	uint16 Was = ObjectAction::Idle;
	bool bBackward = false, bThroughFloors = false, bShielded = false, bThreeFlames = false, bFlamesTurn = true;
	bool bKnockedDown = false, bThunderFromEdge = false;
	const bool bThundered = Unhurt(Walk, [&]
	{
		const uint16 Doing = Ship->Action();
		if (Doing != ObjectAction::Idle && Doing != Was)
		{
			Chosen.push_back(Doing);
		}
		Was = Doing;
		for (const FRefinedShot* Missile : Shots(BattleshipShot::Missile))
		{
			bThroughFloors = (Missile->KindFlags() & ShotFlag::PassesFloors) != 0;
			bBackward = bBackward || Missile->Way()[0] * Ship->Facing() < 0.0f;
		}
		bShielded = bShielded || (Doing == BattleshipAction::ShieldRound && !Shots(BattleshipShot::Shield).empty());
		const std::vector<const FRefinedShot*> Flames = Shots(BattleshipShot::FlameShot);
		bThreeFlames = bThreeFlames || Flames.size() == 3;
		for (const FRefinedShot* Flame : Flames)
		{
			bFlamesTurn = bFlamesTurn && Flame->TurnsAlongFlight();
		}
		bKnockedDown = bKnockedDown || Flamethrower->Action() == BattleshipFlamethrowerAction::KnockedDown;
		bThunderFromEdge = bThunderFromEdge
			|| (Doing == BattleshipAction::ThunderShots && !Shots(BattleshipShot::ThunderShot).empty()
				&& Near(*Ship, 0.95f, 80.0f));
		return Chosen.size() == 7 && Doing != BattleshipAction::ThunderShots;
	}, 4000);
	using namespace BattleshipAction;
	REQUIRE(!Chosen.empty());
	CHECK((Chosen.front() == Missile || Chosen.front() == ThunderShots));
	Chosen.erase(Chosen.begin());
	CHECK(Chosen == std::vector<uint16>{ShieldRound, Missile, Missile, Missile, Missile, ThunderShots});
	REQUIRE(bThundered);
	CHECK_FALSE(bKnockedDown);
	CHECK(bBackward);
	CHECK(bThroughFloors);
	CHECK(bShielded);
	CHECK(bThreeFlames);
	CHECK(bFlamesTurn);
	CHECK(bThunderFromEdge);

	// Felled, it falls away out of the view, bursting, and is gone.
	Ship->MarkToBeFelled();
	CHECK(Unhurt(Walk, [&] { return Find(0) == nullptr; }, 1800));
}

TEST_CASE("On a stage flown through, a gyro dwarf makes as many attacks as its arrangement gives it, then leaves up "
	"and ahead", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Mercedes, Valentine, Flight);
	RiddenIn(Walk);
	FRefinedObjects& Objects = Walk.Scene->Objects()->Objects();
	const auto Find = [&](int32 Variant)
	{
		FRefinedEnemy* Made = nullptr;
		Objects.ForEach([&](FRefinedObject& Object)
		{
			if (Made == nullptr && Object.ObjectType == FFlownGyroDwarf::Type && Object.Variant == Variant
				&& !Object.Ended())
			{
				Made = Object.AsEnemy();
			}
		});
		return Made;
	};
	const auto Shots = [&](int32 Kind)
	{
		std::vector<const FRefinedShot*> Loosed;
		Objects.ForEach([&](FRefinedObject& Object)
		{
			const FRefinedShot* Shot = Object.AsShot();
			if (Shot != nullptr && Shot->Kind() == Kind && !Object.Ended())
			{
				Loosed.push_back(Shot);
			}
		});
		return Loosed;
	};
	// What one gyro dwarf chooses until it is gone, and its shots of a kind seen meanwhile.
	const auto Follow = [&](FRefinedEnemy& Gyro, int32 Kind, std::vector<uint16>& Chosen,
		std::vector<std::array<float, 2>>& Ways, std::size_t& MostAtOnce, const std::function<void()>& Besides = {})
	{
		uint16 Was = ObjectAction::Idle;
		std::vector<uint16> Seen;
		return Unhurt(Walk, [&]
		{
			if (!Listed(Objects, &Gyro, FFlownGyroDwarf::Type))
			{
				return true;
			}
			if (Besides)
			{
				Besides();
			}
			const uint16 Doing = Gyro.Action();
			if (Doing != ObjectAction::Idle && Doing != Was)
			{
				Chosen.push_back(Doing);
			}
			Was = Doing;
			std::vector<const FRefinedShot*> Loosed = Shots(Kind);
			std::erase_if(Loosed, [&](const FRefinedShot* Shot) { return Shot->Owner() != &Gyro; });
			MostAtOnce = std::max(MostAtOnce, Loosed.size());
			for (const FRefinedShot* Shot : Loosed)
			{
				if (std::ranges::find(Seen, Shot->KindSerial()) == Seen.end())
				{
					Seen.push_back(Shot->KindSerial());
					Ways.push_back({Shot->Way()[0] * Gyro.Facing(), Shot->Way()[1]});
				}
			}
			return false;
		}, 1500);
	};

	// The first, walked in from ahead and given one attack, fires its cannon along one of its heights' ways, then
	// leaves.
	FRefinedEnemy* Gyro = nullptr;
	REQUIRE(Unhurt(Walk, [&] { return (Gyro = Find(0)) != nullptr; }, 3000));
	std::vector<uint16> Chosen;
	std::vector<std::array<float, 2>> Ways;
	std::size_t MostAtOnce = 0;
	REQUIRE(Follow(*Gyro, FlownGyroDwarfShot::Shell, Chosen, Ways, MostAtOnce));
	using EnemyAction::WalkIn;
	CHECK(Chosen == std::vector<uint16>{WalkIn, FlownGyroDwarfAction::Cannon, FlownGyroDwarfAction::Leave});
	REQUIRE(Ways.size() == 1);
	const std::array<float, 2> Fired = Ways.front();
	CHECK(std::ranges::any_of(std::array<std::array<float, 2>, 3>{{{1.0f, 0.0f}, {0.731359f, 0.681885f},
		{0.325558f, 0.945442f}}}, [&](const std::array<float, 2>& Way)
		{
			return std::fabs(Way[0] - Fired[0]) < 0.001f && std::fabs(Way[1] - Fired[1]) < 0.001f;
		}));

	// The bomber, given three, lobs three bombs up ahead of it each time, one lob straight after another. Over a stage
	// flown through the bombs are on its side: neither its own nor the other bomber's beside it knock it out of a lob. They
	// are gone once below the view.
	FRefinedEnemy* Bomber = nullptr;
	REQUIRE(Unhurt(Walk, [&] { return (Bomber = Find(FFlownGyroDwarf::BomberVariant)) != nullptr; }, 3000));
	Chosen.clear();
	Ways.clear();
	MostAtOnce = 0;
	bool bItsSide = true, bGoneBelow = true;
	std::set<const FRefinedObject*> Below;
	const auto Bombs = [&]
	{
		std::set<const FRefinedObject*> Now;
		for (const FRefinedShot* Bomb : Shots(DwarfShot::StruckBomb))
		{
			bItsSide = bItsSide && Bomb->Group == Bomber->Group;
			constexpr uint32 BelowView = 1u << 15;
			if ((Bomb->Body.Motion.ContactFlags & BelowView) != 0)
			{
				Now.insert(Bomb);
			}
		}
		bGoneBelow = bGoneBelow && std::ranges::none_of(Now, [&](const FRefinedObject* Bomb) { return Below.contains(Bomb); });
		Below = std::move(Now);
	};
	REQUIRE(Follow(*Bomber, DwarfShot::StruckBomb, Chosen, Ways, MostAtOnce, Bombs));
	CHECK(Chosen == std::vector<uint16>{WalkIn, FlownGyroDwarfAction::Bombs, FlownGyroDwarfAction::Leave});
	CHECK(bItsSide);
	CHECK(bGoneBelow);
	CHECK(Ways.size() == 9);
	CHECK(MostAtOnce >= 3);
	CHECK(std::ranges::all_of(Ways, [](const std::array<float, 2>& Way) { return 0.0f < Way[0] && Way[1] < 0.0f; }));
}

TEST_CASE("On a stage flown through, a warrior keeps its place as the stage scrolls, throws its weapon once it is in "
	"the view, then only idles until left behind", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Mercedes, Valentine, Flight);
	RiddenIn(Walk);
	FRefinedObjects& Objects = Walk.Scene->Objects()->Objects();
	FRefinedEnemy* Warrior = nullptr;
	const auto Find = [&]
	{
		Objects.ForEach([&](FRefinedObject& Object)
		{
			if (Warrior == nullptr && Object.ObjectType == FFlownWarrior::Type && !Object.Ended())
			{
				Warrior = Object.AsEnemy();
			}
		});
		return Warrior != nullptr;
	};
	REQUIRE(Unhurt(Walk, Find, 3000));
	const float Standing = Warrior->Body.Motion.Position[0];
	std::vector<uint16> Chosen;
	uint16 Was = ObjectAction::Idle;
	int32 Thrown = 0;
	uint32 LongestRest = 0;
	bool bInView = false, bKept = true;
	std::array<float, 2> Way{};
	REQUIRE(Unhurt(Walk, [&]
	{
		if (!Listed(Objects, Warrior, FFlownWarrior::Type))
		{
			return true;
		}
		const uint16 Doing = Warrior->Action();
		if (Doing != ObjectAction::Idle && Doing != Was)
		{
			Chosen.push_back(Doing);
			// Its contacts for lying left of, right of, above and below the view.
			constexpr uint32 OutOfView = 0xFu << 12;
			bInView = (Warrior->Body.Motion.ContactFlags & OutOfView) == 0;
		}
		if (Doing == ObjectAction::Idle && !Chosen.empty() && Chosen.back() == FlownWarriorAction::Throw)
		{
			LongestRest = std::max(LongestRest, Warrior->Steps().Ages()[0]);
		}
		Was = Doing;
		bKept = bKept && std::fabs(Warrior->Body.Motion.Position[0] - Standing) < 1.0f;
		Objects.ForEach([&](FRefinedObject& Object)
		{
			const FRefinedShot* Shot = Object.AsShot();
			if (Shot != nullptr && Shot->Kind() == WarriorShot::Weapon && Shot->Owner() == Warrior && Thrown == 0)
			{
				++Thrown;
				Way = {Shot->Way()[0] * Warrior->Facing(), Shot->Way()[1]};
			}
		});
		return false;
	}, 3000));
	CHECK(Chosen.back() == FlownWarriorAction::Throw);
	CHECK(std::ranges::count(Chosen, FlownWarriorAction::Throw) == 1);
	CHECK(bInView);
	CHECK(bKept);
	CHECK(LongestRest == 30);
	REQUIRE(Thrown == 1);
	CHECK(0.0f < Way[0]);
	CHECK(Way[1] / Way[0] == Catch::Approx(-0.8f));
}

TEST_CASE("On a stage flown through, a valkyrie runs back, glides out of the view behind and hides, then swoops in "
	"from behind high in the view and dives away below it; the leader calls as it comes into the view and turns about to "
	"dive back", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Mercedes, Valentine, Flight);
	RiddenIn(Walk);
	FRefinedObjects& Objects = Walk.Scene->Objects()->Objects();
	const FStageCameraTask& Camera = Objects.Camera();
	struct FFollowed
	{
		const FRefinedEnemy* Valkyrie = nullptr;
		int32 Variant = 0;
		std::vector<uint16> Chosen;
		bool bLeftOfView = false, bGone = false;
		float BelowTop = 0.0f, ComingIn = 0.0f, Leaving = 0.0f, Falling = 0.0f;
		bool bLow = false, bHigh = false;
	};
	std::vector<FFollowed> Followed;
	// Its contact for lying left of the view.
	constexpr uint32 LeftOfView = 1u << 12;
	const auto Step = [&]
	{
		Objects.ForEach([&](FRefinedObject& Object)
		{
			if (Object.ObjectType == FFlownValkyrie::Type && !Object.Ended()
				&& std::ranges::none_of(Followed, [&](const FFollowed& Was) { return !Was.bGone && Was.Valkyrie == &Object; }))
			{
				Followed.push_back({Object.AsEnemy(), Object.Variant});
			}
		});
		for (FFollowed& Valkyrie : Followed)
		{
			if (Valkyrie.bGone)
			{
				continue;
			}
			if (!Listed(Objects, Valkyrie.Valkyrie, FFlownValkyrie::Type))
			{
				Valkyrie.bGone = true;
				continue;
			}
			const uint16 Doing = Valkyrie.Valkyrie->Action();
			const bool bNew = Doing != ObjectAction::Idle && (Valkyrie.Chosen.empty() || Valkyrie.Chosen.back() != Doing);
			if (bNew)
			{
				Valkyrie.Chosen.push_back(Doing);
			}
			const auto& Motion = Valkyrie.Valkyrie->Body.Motion;
			if (Doing == FlownValkyrieAction::Pass)
			{
				Valkyrie.bLeftOfView = Valkyrie.bLeftOfView || (Motion.ContactFlags & LeftOfView) != 0;
			}
			if (Doing == FlownValkyrieAction::Swoop)
			{
				if (bNew)
				{
					Valkyrie.BelowTop = Motion.Position[1] - Camera.Top();
					Valkyrie.ComingIn = Valkyrie.Valkyrie->Facing();
				}
				Valkyrie.Leaving = Valkyrie.Valkyrie->Facing();
				// Diving, how fast it falls, and its pose near the view's foot.
				constexpr int32 Diving = 0x58, DivingLow = 0x59;
				const int32 Pose = Valkyrie.Valkyrie->Sprite().Animation;
				const bool bNearFoot = Camera.Bottom() - 140.0f < Motion.Position[1];
				Valkyrie.bLow = Valkyrie.bLow || (Pose == DivingLow && bNearFoot);
				Valkyrie.bHigh = Valkyrie.bHigh || (Pose == DivingLow && !bNearFoot);
				if (Pose == Diving || Pose == DivingLow)
				{
					Valkyrie.Falling = std::max(Valkyrie.Falling, Valkyrie.Valkyrie->Velocity()[1]);
				}
			}
		}
		return Followed.size() == 3 && std::ranges::all_of(Followed, &FFollowed::bGone);
	};
	REQUIRE(Unhurt(Walk, Step, 6000));
	CHECK(std::ranges::count(Followed, FValkyrie::Leader, &FFollowed::Variant) == 1);
	for (const FFollowed& Valkyrie : Followed)
	{
		const bool bLeads = Valkyrie.Variant == FValkyrie::Leader;
		INFO((bLeads ? "the leader" : "a plain valkyrie"));
		const std::vector<uint16> Course = bLeads
			? std::vector<uint16>{FlownValkyrieAction::Call, FlownValkyrieAction::Pass, FlownValkyrieAction::Swoop}
			: std::vector<uint16>{FlownValkyrieAction::Pass, FlownValkyrieAction::Swoop};
		CHECK(Valkyrie.Chosen == Course);
		CHECK(Valkyrie.bLeftOfView);
		CHECK(Valkyrie.BelowTop == Catch::Approx(bLeads ? 200.0f : 240.0f).margin(2.0f));
		CHECK(Valkyrie.ComingIn == 1.0f);
		CHECK(Valkyrie.Leaving == (bLeads ? -1.0f : 1.0f));
		constexpr std::size_t FlownFallSpeed = 0x1428;
		CHECK(Valkyrie.Falling == Catch::Approx(Objects.Parameters().Float(FlownFallSpeed) * 0.86f / std::sqrt(1.7396f)));
		CHECK(Valkyrie.bLow);
		CHECK_FALSE(Valkyrie.bHigh);
	}
}

TEST_CASE("Valentine's battle flown through is won once its foes are felled as they come into the view, each of its "
	"kinds among them", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Mercedes, Valentine, Flight);
	RiddenIn(Walk);
	FRefinedObjects& Objects = Walk.Scene->Objects()->Objects();
	// Its contacts for lying out of the view at any side; a blow of an attack the tables hold.
	constexpr uint32 OutOfView = 0xFu << 12;
	constexpr int32 Blow = 0x5D8;
	std::set<int32> Felled;
	REQUIRE(Unhurt(Walk, [&]
	{
		Objects.ForEach([&](FRefinedObject& Object)
		{
			if (Object.IsEnemy() && !Object.Ended() && Object.Appeared() && Object.CanBeTargeted()
				&& (Object.Body.Motion.ContactFlags & OutOfView) == 0)
			{
				// Each foe in the view she may strike is struck down by a blow from her.
				Object.HitPoints = 1;
				FHitRecord Hit;
				Hit.Attack = Blow;
				Hit.Attacker = &Walk.Player();
				Object.TakeHit(Hit);
				if (Object.HitPoints == 0)
				{
					Felled.insert(Object.ObjectType);
				}
			}
		});
		return Objects.bWonHere;
	}, 4000));
	CHECK(Felled == std::set<int32>{FBattleship::FlownType, FFlownGyroDwarf::Type, FFlownWarrior::Type,
		FFlownValkyrie::Type});
}

TEST_CASE("On a stage flown through, a device the arrangement places changes the scroll's speed over its frames, then "
	"is gone", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Mercedes, Valentine, Flight);
	RiddenIn(Walk);
	FRefinedObjects& Objects = Walk.Scene->Objects()->Objects();
	const FStageCameraSequence& Scroll = Objects.Camera().Sequence;
	const auto Device = [&]
	{
		FRefinedObject* Made = nullptr;
		Objects.ForEach([&](FRefinedObject& Object)
		{
			if (Made == nullptr && Object.ObjectType == FStageDevice::Type && !Object.Ended())
			{
				Made = &Object;
			}
		});
		return Made;
	};
	// Valentine's two: down to 2 over 60 frames, then up to 8 over 60.
	for (const float Target : {2.0f, 8.0f})
	{
		FRefinedObject* Placed = nullptr;
		REQUIRE(Unhurt(Walk, [&] { return (Placed = Device()) != nullptr; }, 3000));
		const float From = Scroll.ScrollSpeed;
		REQUIRE(Unhurt(Walk, [&] { return Scroll.ScrollSpeed != From; }, 300));
		int32 Frames = 1;
		bool bSteady = true;
		float Was = Scroll.ScrollSpeed;
		REQUIRE(Unhurt(Walk, [&]
		{
			const float Now = Scroll.ScrollSpeed;
			bSteady = bSteady && (Target < From ? Now <= Was : Was <= Now);
			Was = Now;
			if (Now == Target)
			{
				return true;
			}
			++Frames;
			return false;
		}, 300));
		CHECK(bSteady);
		CHECK(std::abs(Frames - 60) <= 1);
		CHECK(Unhurt(Walk, [&] { return Device() == nullptr; }, 10));
		CHECK(Scroll.ScrollSpeed == Target);
	}
}

TEST_CASE("On Volkenon's stage flown through, its elementals keep to their arranged modes: the wafting ones drift ahead "
	"bobbing on a wave until they leave the view; the rushing ones back off until near the view's middle, then rush "
	"ahead ever faster", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr int32 Volkenon = 5;
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Mercedes, Volkenon, "MAPSTAGE21");
	RiddenIn(Walk);
	FRefinedObjects& Objects = Walk.Scene->Objects()->Objects();
	const FStageCameraTask& Camera = Objects.Camera();
	struct FFollowed
	{
		const FRefinedObject* Elemental = nullptr;
		uint16 Mode = 0;
		bool bGone = false, bRushing = false;
		float Fastest = 0.0f, Highest = 0.0f, Lowest = 0.0f, RushedFrom = 0.0f;
	};
	std::vector<FFollowed> Followed;
	// Ten waft and twenty rush.
	constexpr std::size_t Arranged = 30;
	REQUIRE(Unhurt(Walk, [&]
	{
		Objects.ForEach([&](FRefinedObject& Object)
		{
			if (Object.ObjectType == FFlownElemental::Type && !Object.Ended()
				&& std::ranges::none_of(Followed, [&](const FFollowed& Was) { return !Was.bGone && Was.Elemental == &Object; }))
			{
				Followed.push_back({&Object});
			}
		});
		for (FFollowed& Elemental : Followed)
		{
			if (Elemental.bGone || !Listed(Objects, Elemental.Elemental, FFlownElemental::Type))
			{
				Elemental.bGone = true;
				continue;
			}
			const uint16 Doing = Elemental.Elemental->Action();
			if (Doing != FlownElementalAction::Waft && Doing != FlownElementalAction::Rush)
			{
				continue;
			}
			Elemental.Mode = Doing;
			const auto [Across, Down] = Elemental.Elemental->Velocity();
			// The rush begins as it is first sent back fast; how far across from the view's middle it stood then.
			if (Doing == FlownElementalAction::Rush && !Elemental.bRushing && 1.0f < Across)
			{
				Elemental.bRushing = true;
				Elemental.RushedFrom = std::fabs(Camera.Pose().X
					- Objects.NearerTheView(Elemental.Elemental->Body.Motion.Position[0]));
			}
			Elemental.Fastest = std::min(Elemental.Fastest, Across);
			Elemental.Highest = std::max(Elemental.Highest, Down);
			Elemental.Lowest = std::min(Elemental.Lowest, Down);
		}
		return Followed.size() == Arranged && std::ranges::all_of(Followed, &FFollowed::bGone);
	}, 4000));
	CHECK(std::ranges::count(Followed, FlownElementalAction::Waft, &FFollowed::Mode) == 10);
	CHECK(std::ranges::count(Followed, FlownElementalAction::Rush, &FFollowed::Mode) == 20);
	for (const FFollowed& Elemental : Followed)
	{
		if (Elemental.Mode == FlownElementalAction::Waft)
		{
			// Ahead at its waft's speed, up and down by its reach.
			CHECK(Elemental.Fastest == -2.0f);
			CHECK(Elemental.Highest == Catch::Approx(3.0f).margin(0.01f));
			CHECK(Elemental.Lowest == Catch::Approx(-3.0f).margin(0.01f));
			continue;
		}
		// Sent off near the view's middle, it rushes to its top, toward her height at no less than its least.
		CHECK(Elemental.bRushing);
		CHECK(Elemental.RushedFrom < 350.0f);
		CHECK(300.0f < Elemental.RushedFrom);
		CHECK(Elemental.Fastest == -22.0f);
		CHECK(1.5f <= std::max(Elemental.Highest, -Elemental.Lowest));
	}
}

TEST_CASE("On Volkenon's stage flown through, its salamanders keep to their arranged parts: the spitting ones spit once "
	"where they stand and go down; the running ones run far ahead first; the breathing ones breathe fire", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr int32 Volkenon = 5;
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Mercedes, Volkenon, "MAPSTAGE21");
	RiddenIn(Walk);
	FRefinedObjects& Objects = Walk.Scene->Objects()->Objects();
	struct FFollowed
	{
		const FRefinedObject* Salamander = nullptr;
		float From = 0.0f, To = 0.0f;
		std::vector<uint16> Chosen;
		int32 Spat = 0;
		bool bGone = false;
	};
	std::vector<FFollowed> Followed;
	std::set<std::pair<int32, uint32>> Spits;
	// Three spit, three run, four breathe.
	constexpr std::size_t Arranged = 10;
	REQUIRE(Unhurt(Walk, [&]
	{
		Objects.ForEach([&](FRefinedObject& Object)
		{
			if (Object.ObjectType == FArrangedSalamander::Type && !Object.Ended()
				&& std::ranges::none_of(Followed, [&](const FFollowed& Was) { return !Was.bGone && Was.Salamander == &Object; }))
			{
				Followed.push_back({&Object, Object.Body.Motion.Position[0]});
			}
			const FRefinedShot* Shot = Object.AsShot();
			if (Shot != nullptr && (Shot->Kind() == SalamanderShot::Spit || Shot->Kind() == SalamanderShot::LargeSpit)
				&& Spits.insert({Shot->Kind(), Shot->KindSerial()}).second)
			{
				for (FFollowed& Salamander : Followed)
				{
					Salamander.Spat += !Salamander.bGone && Shot->Owner() == Salamander.Salamander ? 1 : 0;
				}
			}
		});
		for (FFollowed& Salamander : Followed)
		{
			if (Salamander.bGone || !Listed(Objects, Salamander.Salamander, FArrangedSalamander::Type))
			{
				Salamander.bGone = true;
				continue;
			}
			const uint16 Doing = Salamander.Salamander->Action();
			if (Doing != ObjectAction::Idle && Doing != ObjectAction::Turn
				&& (Salamander.Chosen.empty() || Salamander.Chosen.back() != Doing))
			{
				Salamander.Chosen.push_back(Doing);
			}
			Salamander.To = Salamander.Salamander->Body.Motion.Position[0];
		}
		return Followed.size() == Arranged && std::ranges::all_of(Followed, &FFollowed::bGone);
	}, 4000));
	int32 Spitting = 0, Running = 0, Breathing = 0;
	for (const FFollowed& Salamander : Followed)
	{
		const std::vector<uint16>& Chosen = Salamander.Chosen;
		if (std::ranges::count(Chosen, ArrangedSalamanderAction::FireBreath) != 0)
		{
			// Breathing where it stands, it never spits.
			++Breathing;
			CHECK(Salamander.Spat == 0);
			CHECK(Salamander.To == Salamander.From);
			continue;
		}
		// It spits once and goes down for good, having run far ahead first or kept its place.
		const bool bRan = std::ranges::count(Chosen, ObjectAction::Walk) != 0;
		(bRan ? Running : Spitting) += 1;
		const std::vector<uint16> Part{ArrangedSalamanderAction::Spit, ArrangedSalamanderAction::Gone};
		CHECK(std::vector<uint16>(Chosen.end() - std::min<std::ptrdiff_t>(2, std::ssize(Chosen)), Chosen.end()) == Part);
		CHECK(Salamander.Spat == 1);
		if (bRan)
		{
			CHECK(1000.0f < Salamander.To - Salamander.From);
			CHECK(Salamander.To - Salamander.From <= 1370.0f);
		}
		else
		{
			CHECK(Salamander.To == Salamander.From);
		}
	}
	CHECK(Spitting == 3);
	CHECK(Running == 3);
	CHECK(Breathing == 4);
}

TEST_CASE("On Volkenon's stage flown through, a device fires lava straight up at its two intervals, the lava kept where "
	"it is as the stage scrolls, until the device is left behind", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr int32 Volkenon = 5;
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Mercedes, Volkenon, "MAPSTAGE21");
	RiddenIn(Walk);
	FRefinedObjects& Objects = Walk.Scene->Objects()->Objects();
	FRefinedObject* Device = nullptr;
	REQUIRE(Unhurt(Walk, [&]
	{
		Objects.ForEach([&](FRefinedObject& Object)
		{
			if (Device == nullptr && Object.ObjectType == FStageDevice::Type && !Object.Ended()
				&& Object.Action() == StageDeviceAction::Lava)
			{
				Device = &Object;
			}
		});
		return Device != nullptr;
	}, 6000));
	// Each kind's shots by the frame they were first seen, their ways, and whether each kept its place, until the
	// device is gone.
	std::vector<std::pair<int32, int32>> Seen;
	std::vector<std::pair<int32, uint16>> Serials;
	bool bUp = true, bKept = true;
	std::vector<std::pair<const FRefinedShot*, float>> Flying;
	int32 Frame = 0;
	REQUIRE(Unhurt(Walk, [&]
	{
		if (!Listed(Objects, Device, FStageDevice::Type))
		{
			return true;
		}
		++Frame;
		std::vector<std::pair<const FRefinedShot*, float>> Now;
		Objects.ForEach([&](FRefinedObject& Object)
		{
			const FRefinedShot* Shot = Object.AsShot();
			if (Shot == nullptr || Shot->Owner() != Device || Object.Ended()
				|| (Shot->Kind() != StageDeviceShot::Lava && Shot->Kind() != StageDeviceShot::LateLava))
			{
				return;
			}
			const std::pair<int32, uint16> Serial{Shot->Kind(), Shot->KindSerial()};
			if (std::ranges::find(Serials, Serial) == Serials.end())
			{
				Serials.push_back(Serial);
				Seen.emplace_back(Shot->Kind(), Frame);
				bUp = bUp && Shot->Way()[0] == 0.0f && Shot->Way()[1] < 0.0f;
			}
			Now.emplace_back(Shot, Object.Body.Motion.Position[0]);
		});
		for (const auto& [Shot, X] : Now)
		{
			const auto Before = std::ranges::find(Flying, Shot, &std::pair<const FRefinedShot*, float>::first);
			bKept = bKept && (Before == Flying.end() || Before->second == X);
		}
		Flying = std::move(Now);
		return false;
	}, 3000));
	CHECK(bUp);
	CHECK(bKept);
	const auto Gaps = [&](int32 Kind)
	{
		std::vector<int32> Between;
		int32 Last = -1;
		for (const auto& [Of, At] : Seen)
		{
			if (Of == Kind)
			{
				if (0 <= Last)
				{
					Between.push_back(At - Last);
				}
				Last = At;
			}
		}
		return Between;
	};
	const std::vector<int32> Lava = Gaps(StageDeviceShot::Lava), LateLava = Gaps(StageDeviceShot::LateLava);
	REQUIRE(!Lava.empty());
	REQUIRE(!LateLava.empty());
	CHECK(std::ranges::all_of(Lava, [](int32 Gap) { return Gap == 130; }));
	CHECK(std::ranges::all_of(LateLava, [](int32 Gap) { return Gap == 190; }));
}

TEST_CASE("On Volkenon's stage flown through, the Vulcan charges as it appears and leaves; the devices send it past with "
	"fans of lava, then with a roar, then into its battle, where it drifts, rains lava, lunges and charges, calling fire "
	"elementals in, all quicker as it weakens", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr int32 Volkenon = 5;
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Mercedes, Volkenon, "MAPSTAGE21");
	RiddenIn(Walk);
	FRefinedObjects& Objects = Walk.Scene->Objects()->Objects();
	FRefinedObject* Vulcan = nullptr;
	REQUIRE(Unhurt(Walk, [&]
	{
		Objects.ForEach([&](FRefinedObject& Object)
		{
			if (Vulcan == nullptr && Object.ObjectType == FFlownVulcan::Type && !Object.Ended())
			{
				Vulcan = &Object;
			}
		});
		return Vulcan != nullptr;
	}, 600));
	// Its course of actions; the shots it looses in each; each lava rain's downward lava and raining lava, and the
	// frames between the elementals it calls in, at full strength and at a fifth of its hit points.
	struct FRain
	{
		bool bWeak = false;
		int32 Down = 0, Raining = 0;
	};
	std::vector<uint16> Course;
	std::map<uint16, std::set<int32>> KindsIn;
	std::set<std::pair<int32, uint16>> Serials;
	std::vector<FRain> Rains;
	std::vector<std::pair<bool, int32>> CallGaps;
	std::set<const FRefinedObject*> Elementals, Rushing;
	std::vector<const FRefinedObject*> Called;
	bool bUnseenAway = true, bWeak = false;
	int32 BattleFrames = 0, SinceCall = -1;
	float WeakShare = 1.0f;
	uint16 Last = ObjectAction::Entrance;
	REQUIRE(Unhurt(Walk, [&]
	{
		const uint16 Doing = Vulcan->Action();
		if (Doing != Last)
		{
			Last = Doing;
			if (100 <= Doing)
			{
				Course.push_back(Doing);
			}
			if (Doing == FlownVulcanAction::LavaRain)
			{
				Rains.push_back({bWeak});
			}
		}
		std::set<const FRefinedObject*> Now;
		Objects.ForEach([&](FRefinedObject& Object)
		{
			if (Object.Ended())
			{
				return;
			}
			if (Object.ObjectType == FFlownElemental::Type)
			{
				Now.insert(&Object);
				if (Object.Action() == FlownElementalAction::Rush)
				{
					Rushing.insert(&Object);
				}
			}
			const FRefinedShot* Shot = Object.AsShot();
			if (Shot == nullptr || Shot->Owner() != Vulcan || !Serials.insert({Shot->Kind(), Shot->KindSerial()}).second)
			{
				return;
			}
			KindsIn[Doing].insert(Shot->Kind());
			if (Doing == FlownVulcanAction::LavaRain)
			{
				(Shot->Kind() == FlownVulcanShot::DownLava ? Rains.back().Down : Rains.back().Raining) += 1;
			}
		});
		bUnseenAway = bUnseenAway && (Doing != FlownVulcanAction::Away || Vulcan->Alpha() == 0);
		if (std::ranges::find(Course, FlownVulcanAction::Arrive) != Course.end())
		{
			++BattleFrames;
			SinceCall += 0 <= SinceCall ? 1 : 0;
			for (const FRefinedObject* Elemental : Now)
			{
				if (!Elementals.contains(Elemental))
				{
					Called.push_back(Elemental);
					if (0 <= SinceCall)
					{
						CallGaps.emplace_back(bWeak, SinceCall);
					}
					SinceCall = 0;
				}
			}
			// Worn to a fifth once it has fought a while, between its rains.
			if (!bWeak && 3000 < BattleFrames && Doing != FlownVulcanAction::LavaRain)
			{
				bWeak = true;
				if (FBossGauge* Gauge = Objects.Gauges().StandingFor(*Vulcan))
				{
					Gauge->Reserve = Gauge->ReserveMost / 5;
				}
				Vulcan->KeepHitPointShare(0.2f);
				WeakShare = Vulcan->HitPointShare();
				SinceCall = -1;
			}
		}
		Elementals = std::move(Now);
		return 6000 < BattleFrames;
	}, 9000));
	CHECK(bUnseenAway);
	CHECK(WeakShare <= 0.25f);
	// Its passes until its battle, unseen away between them (the last leaving cut short by the battle's device).
	std::vector<uint16> Passes;
	std::ranges::copy_if(Course, std::back_inserter(Passes), [](uint16 Action) { return Action != FlownVulcanAction::Away; });
	const auto Battle = std::ranges::find(Passes, FlownVulcanAction::Arrive);
	REQUIRE(Battle != Passes.end());
	CHECK(std::vector<uint16>(Passes.begin(), Battle) == std::vector<uint16>{FlownVulcanAction::ChargePass,
		FlownVulcanAction::Leave, FlownVulcanAction::LavaPass, FlownVulcanAction::Leave, FlownVulcanAction::RoarPass,
		FlownVulcanAction::Leave});
	// In its battle it only drifts, rains lava, lunges and charges, each of them.
	const std::set<uint16> Fought(std::next(Battle), Passes.end());
	CHECK(Fought == std::set<uint16>{FlownVulcanAction::Drift, FlownVulcanAction::LavaRain, FlownVulcanAction::Lunge,
		FlownVulcanAction::Charge});
	// Its lava pass's four fans of four and three ahead; its rains' fans downward, each raining lava above the view.
	CHECK(KindsIn[FlownVulcanAction::LavaPass] == std::set<int32>{FlownVulcanShot::Lava});
	CHECK(KindsIn[FlownVulcanAction::LavaRain] == std::set<int32>{FlownVulcanShot::DownLava, FlownVulcanShot::RainingLava});
	CHECK(KindsIn.size() == 2);
	CHECK(std::ranges::count(Course, FlownVulcanAction::LavaPass) == 1);
	// Three salvos of six at full strength, five at a fifth; up to six columns of each pattern's eight rain.
	REQUIRE(2 <= Rains.size());
	Rains.pop_back();
	CHECK(std::ranges::any_of(Rains, &FRain::bWeak));
	for (const FRain& Rain : Rains)
	{
		const int32 Salvos = Rain.bWeak ? 5 : 3;
		CHECK(Rain.Down == 6 * Salvos);
		CHECK(4 * Salvos <= Rain.Raining);
		CHECK(Rain.Raining <= 6 * Salvos);
	}
	// An elemental called in every 242 frames, every 152 weak (sooner by the frames its step runs again as its actions
	// change), each rushing at her.
	REQUIRE(4 <= CallGaps.size());
	for (const auto& [bCalledWeak, Gap] : CallGaps)
	{
		const int32 Every = bCalledWeak ? 152 : 242;
		CHECK(Gap <= Every);
		CHECK(Every - 30 <= Gap);
	}
	CHECK(std::ranges::any_of(CallGaps, &std::pair<bool, int32>::first));
	CHECK(std::ranges::all_of(Called, [&](const FRefinedObject* Elemental) { return Rushing.contains(Elemental); }));

	// A bar of its gauge broken, it lets no item go, as it would over the ground.
	FBossGauge* Gauge = Objects.Gauges().StandingFor(*Vulcan);
	REQUIRE(Gauge != nullptr);
	REQUIRE(Objects.Gauges().Damage(*Gauge, Gauge->Bar));
	bool bItem = false;
	for (int32 Frame = 0; Frame < 30; ++Frame)
	{
		Walk.Run(1);
		Objects.ForEach([&](FRefinedObject& Object) { bItem = bItem || Object.IsWorldItem(); });
	}
	CHECK_FALSE(bItem);
}

TEST_CASE("On a stage flown through, what is loosed stays where it lands, the scroll leaving it behind", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Mercedes, Valentine, Flight);
	RiddenIn(Walk);
	FRefinedObjects& Objects = Walk.Scene->Objects()->Objects();
	const float Width = Walk.Scene->Layout().StageWidth;
	struct FLying
	{
		int32 Kind = 0;
		uint16 Serial = 0;
		float X = 0.0f;
	};
	std::map<const FRefinedObject*, FLying> Lying;
	int32 Kept = 0, Carried = 0;
	REQUIRE(Unhurt(Walk, [&]
	{
		std::map<const FRefinedObject*, FLying> Now;
		Objects.ForEach([&](FRefinedObject& Object)
		{
			const FRefinedShot* Shot = Object.AsShot();
			if (Shot == nullptr || Object.Ended() || !Object.Grounded() || Object.Velocity()[0] != 0.0f)
			{
				return;
			}
			const FLying Lies{Shot->Kind(), Shot->KindSerial(), Object.Body.Motion.Position[0]};
			Now[&Object] = Lies;
			const auto Was = Lying.find(&Object);
			if (Was != Lying.end() && Was->second.Kind == Lies.Kind && Was->second.Serial == Lies.Serial)
			{
				(std::fabs(std::remainder(Lies.X - Was->second.X, Width)) < 0.01f ? Kept : Carried) += 1;
			}
		});
		Lying = std::move(Now);
		return 100 < Kept + Carried;
	}, 6000));
	CHECK(Carried == 0);
}

TEST_CASE("On a stage flown through, a find is told of in a window that goes by itself, not held up", "[Games][GameData]")
{
	// A prism that gives a skill to be learned, and the window that tells of a thing got.
	constexpr int32 FoundPrism = 421, ThingGot = 117;
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Mercedes, Valentine, Flight);
	RiddenIn(Walk);
	FRefinedPlayer& Player = Walk.Player();
	const FMessageDialog& Message = Walk.Scene->Objects()->Objects().Screens.Message;
	REQUIRE(Player.ReceiveItem(FoundPrism, 0, Player.Body.Motion.Position));
	bool bHeldUp = false, bStood = false;
	const auto Watched = [&](const std::function<bool()>& Come, int32 Most)
	{
		return Unhurt(Walk, [&]
		{
			bHeldUp = bHeldUp || Player.Action() == PlayerAction::HoldingUpReward;
			bStood = bStood || Message.HoldsStage();
			return Come();
		}, Most);
	};
	REQUIRE(Watched([&] { return Message.Message() == ThingGot && !Message.Closed(); }, 300));
	CHECK_FALSE(Message.Waits());
	REQUIRE(Watched([&] { return Message.Gone(); }, 120));
	CHECK_FALSE(bHeldUp);
	CHECK_FALSE(bStood);
}

TEST_CASE("Volkenon's battle flown through is won once its foes are felled as they come into the view, each of its kinds "
	"among them; then the stage runs out beneath her and she lands at its end", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr int32 Volkenon = 5;
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Mercedes, Volkenon, "MAPSTAGE21");
	RiddenIn(Walk);
	FRefinedObjects& Objects = Walk.Scene->Objects()->Objects();
	// Its contacts for lying out of the view at any side; a blow of an attack the tables hold.
	constexpr uint32 OutOfView = 0xFu << 12;
	constexpr int32 Blow = 0x5D8;
	std::set<int32> Felled;
	REQUIRE(Unhurt(Walk, [&]
	{
		Objects.ForEach([&](FRefinedObject& Object)
		{
			if (Object.IsEnemy() && !Object.Ended() && Object.Appeared() && Object.CanBeTargeted()
				&& (Object.Body.Motion.ContactFlags & OutOfView) == 0)
			{
				// Each foe in the view she may strike is struck down by a blow from her.
				Object.HitPoints = 1;
				FHitRecord Hit;
				Hit.Attack = Blow;
				Hit.Attacker = &Walk.Player();
				Object.TakeHit(Hit);
				if (Object.HitPoints == 0)
				{
					Felled.insert(Object.ObjectType);
				}
			}
		});
		return Objects.bWonHere;
	}, 4000));
	CHECK(Felled == std::set<int32>{FFlownElemental::Type, FArrangedSalamander::Type, FFlownVulcan::Type});
	// Its results come up as the stage runs out beneath her; she lands at its end, on foot, by its door, which leads on.
	bool bLandedFirst = false;
	REQUIRE(Unhurt(Walk, [&]
	{
		bLandedFirst = bLandedFirst || (Objects.Landed() && !Objects.RunOutDone());
		return Objects.RunOutDone();
	}, 1000));
	CHECK(bLandedFirst);
	CHECK(Objects.Camera().Sequence.ScrollSpeed == 0.0f);
	REQUIRE(Walk.Until([&] { return Walk.Player().Action() != Land; }, 300));
	CHECK_FALSE(Walk.Player().FliesThrough());
	REQUIRE(Walk.Until([&] { return Walk.Player().Grounded(); }, 300));
	CHECK(Walk.Exits().Open(Walk.Exit("PORTAL_CLEAR")));
}
