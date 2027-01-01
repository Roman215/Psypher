#include "Simulation/Classic/ClassicCharacter.h"
#include "Simulation/Classic/ClassicFlags.h"
#include "Support/ClassicFixture.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Simulation;

namespace
{
	constexpr uint8 Stands = 0, Staggers = 0xA1, Thrown = 0xA2;

	/** A body that strikes with a blow while it is given one, and takes what strikes it. */
	struct FBody final : FClassicCharacter
	{
		using FClassicCharacter::FClassicCharacter;

		const FClassicSkill* Blow = nullptr;
		bool bOnGuard = false;
		int32 TimesStruck = 0, TimesMet = 0, Turns = 0;

		using FClassicCharacter::PictureSteps;
		using FClassicCharacter::DrawnFast;
		using FClassicCharacter::HasStriker;
		using FClassicCharacter::WasStopped;
		using FClassicCharacter::BlowTaken;
		using FClassicCharacter::StrikeAtOnce;

	private:
		void Do() override
		{
			++Turns;
			bGuards = bOnGuard;
			// Its drawing shows a blow all the time, as one of the game's does only while it strikes.
			Stance.bHarmless = Blow == nullptr;
			if (Blow != nullptr) { StrikeWith(*Blow); }
		}
		void Struck(FClassicCharacter* By) override
		{
			++TimesStruck;
			Hurt(By, Staggers, Thrown);
		}
		void HasMet(FClassicCharacter&) override { ++TimesMet; }
	};

	/** A player and a foe, each with a box to be struck in and one to strike with, sixty apart. */
	struct FFight : Tests::FClassicFixture
	{
		FClassicFlags Flags;
		FClassicKind Kind;
		FBody* Player = nullptr;
		FBody* Foe = nullptr;

		explicit FFight(uint8 Nature = 0)
		{
			const auto Box = [this](float Left, float Right, uint32 What)
			{
				FSpriteBoxShape& Shape = Set.BoxShapes.emplace_back();
				Shape.Corners = {{{Left, -100.0f}, {Right, -100.0f}, {Right, 0.0f}, {Left, 0.0f}}};
				Shape.Edges = {{{0.0f, 1.0f, 0.0f}, {-1.0f, 0.0f, 0.0f}, {0.0f, -1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}}};
				FSpriteBox& Made = Set.Boxes.emplace_back();
				Made.Shape = static_cast<uint16>(Set.BoxShapes.size() - 1);
				Made.Kind = What;
			};
			Box(-20.0f, 20.0f, ClassicBox::Body);
			Box(-70.0f, 70.0f, ClassicBox::Blow);
			Set.MostBoxes = 2;
			Set.MostTracks = 1;
			Set.Frames[0].Boxes = 2;
			// Nobody here changes their animation: it stands for as long as a fight goes.
			constexpr uint16 Long = 30000;
			for (FSpriteKey& Key : Set.Keys) { Key.Duration = Long; }
			for (FSpriteSequence& Path : Set.Sequences) { Path.Duration = Long * Path.Keys; }
			World.Strikes.SetWidth(World.Width);
			Kind.Life = 1000;
			Kind.Nature = Nature;
			Player = &Body(EClassicTeam::Player, 1000.0f);
			Foe = &Body(EClassicTeam::Foe, 1060.0f);
			World.Played = Player;
		}

		FBody& Body(EClassicTeam Team, float X)
		{
			FBody& Made = static_cast<FBody&>(World.Add(std::make_unique<FBody>(World, Flags, Kind)));
			Made.UseArt({&Set, 1});
			Made.SetAnimation(0);
			Made.SetTeam(Team);
			Made.Place = Made.LastPlace = {X, 0.0f};
			return Made;
		}
	};

	FClassicSkill Blow(int16 Rate, uint16 Ways = 0)
	{
		FClassicSkill Skill;
		Skill.Rate = Rate;
		Skill.Ways = Ways;
		Skill.Shock = 10;
		Skill.Calm = 5;
		return Skill;
	}

	/** A box ten wide and ten high, its top at nought. */
	FClassicOutline Square(float X)
	{
		FClassicOutline Box;
		Box.Corners = {{{X, 0.0f}, {X + 10.0f, 0.0f}, {X + 10.0f, 10.0f}, {X, 10.0f}}};
		Box.Normals = {{{0.0f, -1.0f}, {1.0f, 0.0f}, {0.0f, 1.0f}, {-1.0f, 0.0f}}};
		Box.Span = {X, 0.0f, X + 10.0f, 10.0f};
		return Box;
	}
}

TEST_CASE("What Classic's bodies lay out is found in the next step, by its kind and by whom it may strike", "[Simulation][ClassicFight]")
{
	FFight Two;
	const auto Anyone = [](FClassicCharacter&) { return true; };
	FClassicStrikes Strikes;
	Strikes.SetWidth(4000.0f);
	Strikes.Lay(Square(100.0f), *Two.Player, ClassicBox::Blow);
	CHECK(Strikes.Find(Square(105.0f), ClassicBox::Blow, Anyone) == nullptr);
	Strikes.TurnOver();
	const FClassicStrikes::FLaid* Met = Strikes.Find(Square(105.0f), ClassicBox::Blow, Anyone);
	REQUIRE(Met != nullptr);
	CHECK(Met->Of == Two.Player);
	CHECK(Strikes.Find(Square(105.0f), ClassicBox::Body, Anyone) == nullptr);
	CHECK(Strikes.Find(Square(111.0f), ClassicBox::Blow, Anyone) == nullptr);
	CHECK(Strikes.Find(Square(105.0f), ClassicBox::Blow, [](FClassicCharacter&) { return false; }) == nullptr);
	// One that lies whole within the other meets it as well.
	FClassicOutline Small = Square(100.0f);
	Small.Corners = {{{103.0f, 3.0f}, {106.0f, 3.0f}, {106.0f, 6.0f}, {103.0f, 6.0f}}};
	Small.Span = {103.0f, 3.0f, 106.0f, 6.0f};
	CHECK(Strikes.Find(Small, ClassicBox::Blow, Anyone) != nullptr);
	Strikes.Forget(*Two.Player);
	CHECK(Strikes.Find(Square(105.0f), ClassicBox::Blow, Anyone) == nullptr);
	Strikes.TurnOver();
	Strikes.TurnOver();
	CHECK(Strikes.Find(Square(105.0f), ClassicBox::Blow, Anyone) == nullptr);
}

TEST_CASE("A wall that one of Classic's bodies is stops a way from without and puts out whoever is in it", "[Simulation][ClassicFight]")
{
	using FPoint = FClassicOutline::FPoint;
	FFight Two;
	FClassicStrikes Solids;
	Solids.SetWidth(4000.0f);
	Solids.Lay(Square(100.0f), *Two.Foe, ClassicBox::Wall);
	Solids.Lay(Square(300.0f), *Two.Foe, ClassicBox::Platform);
	Solids.TurnOver();
	constexpr uint32 Any = ClassicBox::Wall | ClassicBox::Platform;
	const FPoint Above{105.0f, -20.0f}, Below{105.0f, 30.0f};
	CHECK(Solids.Crossed(Below, Above, Any, Two.Player) == FPoint{105.0f, 10.0f});
	CHECK(Solids.Crossed(Above, Below, Any, Two.Player) == FPoint{105.0f, 0.0f});
	CHECK_FALSE(Solids.Crossed(Above, Below, ClassicBox::Platform, Two.Player));
	CHECK_FALSE(Solids.Crossed(Above, Below, Any, Two.Foe));
	// Nobody is stopped on the way out, nor from below by what is only stood on.
	CHECK_FALSE(Solids.Crossed({105.0f, 5.0f}, Below, Any, Two.Player));
	CHECK_FALSE(Solids.Crossed({305.0f, 30.0f}, {305.0f, -20.0f}, Any, Two.Player));
	CHECK(Solids.Crossed({305.0f, -20.0f}, {305.0f, 30.0f}, Any, Two.Player) == FPoint{305.0f, 0.0f});

	CHECK(Solids.Outside({90.0f, -5.0f, 102.5f, 8.0f}, 96.0f, ClassicBox::Wall, Two.Player) == 93.0f);
	CHECK(Solids.Outside({108.0f, -5.0f, 120.0f, 8.0f}, 114.0f, ClassicBox::Wall, Two.Player) == 117.0f);
	CHECK_FALSE(Solids.Outside({111.0f, -5.0f, 120.0f, 8.0f}, 115.0f, ClassicBox::Wall, Two.Player));
	CHECK_FALSE(Solids.Outside({90.0f, -5.0f, 102.5f, 8.0f}, 96.0f, ClassicBox::Wall, Two.Foe));
}

TEST_CASE("What one of Classic's bodies holds up is the highest top over a floor, and the lowest underside is a ceiling", "[Simulation][ClassicFight]")
{
	FFight Two;
	FClassicStrikes Solids;
	Solids.SetWidth(4000.0f);
	constexpr uint32 Platform = ClassicBox::Platform, Animation = 7 << 16;
	Solids.Lay(Square(100.0f), *Two.Foe, Platform, Animation);
	FClassicOutline Higher = Square(105.0f);
	for (auto& Corner : Higher.Corners) { Corner[1] -= 50.0f; }
	Higher.Span[1] -= 50.0f;
	Higher.Span[3] -= 50.0f;
	Solids.Lay(Higher, *Two.Foe, Platform);
	Solids.TurnOver();
	const auto Under = [&](float X, float Highest, float Feet, std::optional<float> Floor)
	{
		return Solids.Beneath(X, Highest, Feet, Platform, Two.Player, Floor);
	};
	const auto Top = Under(102.5f, -1000.0f, -5.0f, 200.0f);
	REQUIRE(Top);
	CHECK(Top->Height == 0.0f);
	CHECK(Top->Share == 0.25f);
	CHECK(Top->Line == Animation);
	CHECK(Top->Of == Two.Foe);
	CHECK(Under(107.0f, -1000.0f, -60.0f, 200.0f)->Height == -50.0f);
	// Under a ceiling the one below it counts, and the area's own floor where it is the higher.
	CHECK(Under(107.0f, -40.0f, -60.0f, 200.0f)->Height == 0.0f);
	CHECK_FALSE(Under(102.5f, -1000.0f, -5.0f, -2.0f));
	CHECK_FALSE(Under(99.0f, -1000.0f, -5.0f, 200.0f));
	CHECK_FALSE(Solids.Beneath(102.5f, -1000.0f, -5.0f, ClassicBox::Solid, Two.Player, 200.0f));
	CHECK_FALSE(Solids.Beneath(102.5f, -1000.0f, -5.0f, Platform, Two.Foe, 200.0f));

	const auto Ceiling = Solids.Over(107.0f, 100.0f, Platform, Two.Player);
	REQUIRE(Ceiling);
	CHECK(Ceiling->Height == 10.0f);
	CHECK(Ceiling->Kind == Platform);
	CHECK(Solids.Over(107.0f, 5.0f, Platform, Two.Player)->Height == -40.0f);
	CHECK_FALSE(Solids.Over(107.0f, -45.0f, Platform, Two.Player));
	CHECK_FALSE(Solids.Over(107.0f, 100.0f, Platform, Two.Foe));
}

TEST_CASE("A floor laid without a line of its own has the line that was last given to its place among the laid", "[Simulation][ClassicFight]")
{
	FFight Two;
	FClassicStrikes Solids;
	Solids.SetWidth(4000.0f);
	constexpr uint32 Platform = ClassicBox::Platform;
	const auto LineOver = [&](float Left, std::optional<uint32> Line)
	{
		Solids.Lay(Square(Left), *Two.Foe, Platform, Line);
		Solids.TurnOver();
		const auto Top = Solids.Beneath(Left + 2.5f, -1000.0f, -5.0f, Platform, Two.Player, 200.0f);
		REQUIRE(Top);
		return Top->Line;
	};
	CHECK(LineOver(100.0f, std::nullopt) == 0);
	// What is laid in one step and in the next has places of its own.
	CHECK(LineOver(100.0f, 7 << 16) == 7 << 16);
	CHECK(LineOver(100.0f, 9 << 16) == 9 << 16);
	CHECK(LineOver(300.0f, std::nullopt) == 7 << 16);
	CHECK(LineOver(300.0f, std::nullopt) == 9 << 16);
}

TEST_CASE("Classic's player stands on a foe's back and is borne along with it", "[Simulation][ClassicFight]")
{
	FFight Two;
	Two.Set.Boxes[1].Kind = ClassicBox::Platform;
	Two.Player->Place = Two.Player->LastPlace = {1000.0f, -108.0f};
	Two.Step();
	CHECK(Two.Player->Bearer == nullptr);
	Two.Player->Place[1] = -108.0f;
	Two.Step();
	REQUIRE(Two.Player->Bearer == Two.Foe);
	CHECK(Two.Player->bStands);
	CHECK(Two.Player->Place == std::array{1000.0f, -100.0f});
	CHECK(Two.Foe->Bearer == nullptr);
	// What holds her up is what was seen of it a step before.
	Two.Foe->Speed[0] = 5.0f;
	Two.Step();
	CHECK(Two.Player->Place[0] == Catch::Approx(1000.0f));
	Two.Step();
	CHECK(Two.Player->Place[0] == Catch::Approx(1005.0f));
	Two.Step();
	CHECK(Two.Player->Place[0] == Catch::Approx(1010.0f));
	CHECK(Two.Player->Place[1] == -100.0f);
	CHECK(Two.Player->bStands);
	// Gone, it bears nobody.
	Two.Foe->bGone = true;
	Two.Step();
	Two.Step();
	CHECK(Two.Player->Bearer == nullptr);
}

TEST_CASE("Who stands on a body still stands on it after a pause", "[Simulation][ClassicFight]")
{
	FFight Two;
	Two.Set.Boxes[1].Kind = ClassicBox::Platform;
	Two.Player->Place = Two.Player->LastPlace = {1000.0f, -108.0f};
	Two.Step();
	Two.Player->Place[1] = -108.0f;
	Two.Step();
	REQUIRE(Two.Player->Bearer == Two.Foe);
	for (int32 Each = 0; Each < 3; ++Each)
	{
		Two.World.Step(true);
		Two.World.Settle(true);
		Two.World.Show(true);
	}
	Two.Step();
	CHECK(Two.Player->Bearer == Two.Foe);
	CHECK(Two.Player->bStands);
	CHECK(Two.Player->Place == std::array{1000.0f, -100.0f});
}

TEST_CASE("Classic's actors stand in some steps as the game goes slower than at half its pace", "[Simulation][ClassicFight]")
{
	FFight Two;
	const auto TurnsIn = [&Two](float Pace, int32 Steps)
	{
		const int32 Before = Two.Player->Turns;
		Two.World.Pace = Pace;
		Two.Step(Steps);
		return Two.Player->Turns - Before;
	};
	CHECK(TurnsIn(1.0f, 8) == 8);
	CHECK(TurnsIn(0.5f, 8) == 8);
	CHECK(TurnsIn(0.25f, 8) == 4);
	CHECK(TurnsIn(1.0f, 8) == 8);
}

TEST_CASE("The game goes slower for a while as one of Classic's players falls", "[Simulation][ClassicFight]")
{
	FFight Two;
	Two.World.SlowDown();
	std::vector<float> Paces;
	for (int32 Each = 0; Each < 100; ++Each)
	{
		// Another who falls meanwhile does not begin it anew.
		if (Each == 30) { Two.World.SlowDown(); }
		Two.Step();
		Paces.push_back(Two.World.Pace);
	}
	CHECK(Paces[0] == 1.0f);
	CHECK(Paces[1] == 0.2f);
	CHECK(Paces[61] == 0.2f);
	CHECK(Paces[76] == Catch::Approx(0.6f));
	CHECK(Paces[90] < 1.0f);
	CHECK(Paces[91] == 1.0f);
	CHECK(Paces[99] == 1.0f);
}

TEST_CASE("Classic's player is kept under what is solid over her head", "[Simulation][ClassicFight]")
{
	FFight Two;
	Two.Set.Boxes[1].Kind = ClassicBox::Solid;
	Two.Foe->bFloats = true;
	Two.Foe->Place = Two.Foe->LastPlace = {1060.0f, -150.0f};
	Two.Player->Place = Two.Player->LastPlace = {1000.0f, -45.0f};
	Two.Step();
	Two.Player->Place[1] = -45.0f;
	Two.Player->Speed[1] = -10.0f;
	Two.Step();
	CHECK(Two.Player->Place[1] == -49.0f);
	CHECK(Two.Player->Speed[1] == 0.0f);
	CHECK(Two.Player->Place[0] == 1000.0f);
}

TEST_CASE("One of Classic's who is calm knows of a blow struck at once only if told of it", "[Simulation][ClassicFight]")
{
	FFight Two;
	const FClassicSkill First = Blow(100), Second = Blow(100);
	Two.Foe->StrikeAtOnce(First, *Two.Player);
	REQUIRE(Two.Player->BlowTaken() == &First);
	Two.Foe->StrikeAtOnce(Second, *Two.Player, false);
	CHECK(Two.Player->TimesStruck == 2);
	CHECK(Two.Player->BlowTaken() == &First);
	Two.Foe->StrikeAtOnce(Second, *Two.Player);
	CHECK(Two.Player->BlowTaken() == &Second);
}

TEST_CASE("Classic's player is put out of a foe that is a wall, and what is seen goes along", "[Simulation][ClassicFight]")
{
	FFight Two;
	Two.Set.Boxes[1].Kind = ClassicBox::Wall;
	Two.Step();
	const std::array<float, 2> Seen = Two.World.View;
	CHECK(Two.Player->Place[0] == 1000.0f);
	Two.Step();
	CHECK(Two.Player->Place[0] == 969.0f);
	CHECK(Two.Foe->Place[0] == 1060.0f);
	CHECK(Two.World.View[0] == Seen[0] - 31.0f);
	CHECK(Two.Player->WasStopped());
	Two.Step();
	CHECK(Two.Player->Place[0] == 969.0f);
	CHECK_FALSE(Two.Player->WasStopped());
}

TEST_CASE("The ends of a Classic area stop who comes to them, and the left one is known to have", "[Simulation][ClassicFight]")
{
	FFight Two;
	Two.World.LetGoRound(false);
	Two.World.Bounds = {900.0f, -1000.0f, 1500.0f, 1000.0f};
	const auto Goes = [&Two](float From, float Speed)
	{
		Two.Player->Place[0] = From;
		Two.Player->Speed[0] = Speed;
		Two.Step();
		return std::pair(Two.Player->Place[0], Two.Player->WasStopped());
	};
	CHECK(Goes(1000.0f, -20.0f) == std::pair(980.0f, false));
	CHECK(Goes(910.0f, -20.0f) == std::pair(900.0f, true));
	CHECK(Two.Player->Speed[0] == 0.0f);
	CHECK(Goes(920.0f, -20.0f) == std::pair(900.0f, true));
	CHECK(Goes(1490.0f, 20.0f) == std::pair(1500.0f, false));
	CHECK(Two.Player->Speed[0] == 0.0f);
	Two.Player->bFloats = true;
	CHECK(Goes(910.0f, -20.0f) == std::pair(900.0f, false));
	Two.Player->bLeavesArea = true;
	CHECK(Goes(910.0f, -20.0f) == std::pair(890.0f, false));
}

TEST_CASE("A blow of Classic's strikes again after its calm, unless it is one that strikes nobody twice", "[Simulation][ClassicFight]")
{
	FFight Two;
	const FClassicSkill Strike = Blow(1, FClassicSkill::StrikesOnce), Goes = Blow(1);
	Two.Step(2);
	CHECK(Two.Foe->TimesStruck == 0);
	const int32 Whole = Two.Foe->Life();
	Two.Player->Blow = &Strike;
	Two.Step(4);
	CHECK(Two.Foe->TimesStruck == 1);
	CHECK(Two.Player->TimesMet == 1);
	CHECK(Two.Player->TimesStruck == 0);
	CHECK(Two.Foe->Life() < Whole);
	const int32 After = Two.Foe->Life();
	Two.Step(30);
	CHECK(Two.Foe->TimesStruck == 1);
	CHECK(Two.Foe->Life() == After);
	// Begun anew it does.
	Two.Player->Blow = nullptr;
	Two.Step(2);
	Two.Player->Blow = &Strike;
	Two.Step(4);
	CHECK(Two.Foe->TimesStruck == 2);
	// Another strikes at each end of the calm it gives.
	Two.Step(10);
	Two.Player->Blow = &Goes;
	Two.Step(4);
	CHECK(Two.Foe->TimesStruck == 3);
	Two.Step(5 * (Goes.Calm + 1));
	CHECK(Two.Foe->TimesStruck == 8);
}

TEST_CASE("What one of Classic's bodies struck with as last seen still strikes in the step it goes in", "[Simulation][ClassicFight]")
{
	FFight Two;
	FBody& Stone = Two.Body(EClassicTeam::Player, Two.Foe->Place[0]);
	Two.Step(2);
	const FClassicSkill Strike = Blow(1);
	Stone.Blow = &Strike;
	Two.Step(1);
	CHECK(Two.Foe->TimesStruck == 0);
	Stone.bGone = true;
	Two.Step(1);
	CHECK(Two.Foe->TimesStruck == 1);
	CHECK(Two.Foe->HasStriker());
	Two.Step(1);
	CHECK_FALSE(Two.Foe->HasStriker());
	Two.Step(10);
	CHECK(Two.Foe->TimesStruck == 1);
}

TEST_CASE("On guard a third of a Classic blow is taken, and one that breaks guards whole", "[Simulation][ClassicFight]")
{
	const auto Lost = [](uint16 Ways, bool bOnGuard)
	{
		FFight Two;
		const FClassicSkill Strike = Blow(300, Ways);
		Two.Foe->bOnGuard = bOnGuard;
		Two.Player->Blow = &Strike;
		const int32 Whole = Two.Foe->Life();
		Two.Step(5);
		REQUIRE(Two.Foe->TimesStruck == 1);
		return Whole - Two.Foe->Life();
	};
	const int32 Open = Lost(0, false), Guarded = Lost(0, true), Broken = Lost(FClassicSkill::BreaksGuards, true);
	CHECK(0 < Guarded);
	CHECK(Guarded * 5 < Open * 2);
	CHECK(Open * 2 < Broken * 3);
}

TEST_CASE("A blow that throws throws, and one that takes the last of a life kills", "[Simulation][ClassicFight]")
{
	FFight Two;
	const FClassicSkill Throws = Blow(1, FClassicSkill::Throws), Kills = Blow(30000);
	Two.Player->Blow = &Throws;
	Two.Step(4);
	CHECK(Two.Foe->State() == Thrown);
	CHECK_FALSE(Two.Foe->IsDead());
	Two.Foe->SetState(Stands);
	Two.Step(10);
	Two.Player->Blow = &Kills;
	Two.Step(10);
	CHECK(Two.Foe->IsDead());
	CHECK(Two.Foe->State() == Thrown);
	CHECK_FALSE(Two.Foe->CanBeAimedAt());
}

TEST_CASE("What ails a Classic body is held off by its nature, and fire and ice undo each other", "[Simulation][ClassicFight]")
{
	using enum EClassicAilment;
	constexpr uint8 TakesAll = 0, HoldsAllOff = 13, NoPoison = 8;
	FFight Open(TakesAll), Closed(HoldsAllOff), Clean(NoPoison);
	for (const EClassicAilment Which : {Poison, Freeze, Flame, Frog, Curse})
	{
		Open.Foe->SetAilment(Which, 2);
		Closed.Foe->SetAilment(Which, 2);
		CHECK(Open.Foe->Ailment(Which) == 2);
		CHECK(Closed.Foe->Ailment(Which) == 0);
		Open.Foe->SetAilment(Which, 0);
	}
	Clean.Foe->SetAilment(Poison, 1);
	Clean.Foe->SetAilment(Flame, 1);
	CHECK(Clean.Foe->Ailment(Poison) == 0);
	CHECK(Clean.Foe->Ailment(Flame) == 1);

	Open.Foe->SetAilment(Freeze, 2);
	Open.Foe->Worsen(Flame, 1);
	CHECK(Open.Foe->Ailment(Freeze) == 1);
	CHECK(Open.Foe->Ailment(Flame) == 0);
	Open.Foe->Worsen(Flame, 3);
	CHECK(Open.Foe->Ailment(Freeze) == 0);
	CHECK(Open.Foe->Ailment(Flame) == 2);
	Open.Foe->Worsen(Flame, 5);
	CHECK(Open.Foe->Ailment(Flame) == 3);
}

TEST_CASE("Poison takes a hundredth of a Classic life at a time, sooner the deeper, and never the last of it", "[Simulation][ClassicFight]")
{
	const auto StepsToHurt = [](int32 Degree)
	{
		FFight Two;
		const int32 Whole = Two.Foe->Life();
		Two.Foe->SetAilment(EClassicAilment::Poison, Degree);
		int32 Steps = 0;
		for (; Two.Foe->Life() == Whole && Steps < 400; ++Steps) { Two.Step(); }
		CHECK(Whole - Two.Foe->Life() == Two.Foe->MostLife() / 100);
		return Steps;
	};
	CHECK(StepsToHurt(1) == 181);
	CHECK(StepsToHurt(2) == 121);
	CHECK(StepsToHurt(3) == 61);

	FFight Two;
	Two.Foe->SetAilment(EClassicAilment::Poison, 3);
	Two.Step(20000);
	CHECK(Two.Foe->Ailment(EClassicAilment::Poison) == 0);
	CHECK(Two.Foe->Life() == 1);
}

TEST_CASE("A small frog of Classic's has a tenth of its life, and paralysis takes a step in four", "[Simulation][ClassicFight]")
{
	FFight Two;
	const int32 Whole = Two.Foe->MostLife();
	Two.Foe->SetAilment(EClassicAilment::Frog, 1);
	CHECK(Two.Foe->MostLife() == Whole);
	Two.Foe->SetAilment(EClassicAilment::Frog, 2);
	CHECK(Two.Foe->MostLife() == Two.Kind.Life / 10);
	CHECK(Two.Foe->Life() == Two.Foe->MostLife());
	Two.Foe->SetAilment(EClassicAilment::Frog, 0);
	CHECK(Two.Foe->MostLife() == Whole);
	CHECK(Two.Foe->Life() == Two.Kind.Life / 10);

	const auto Paces = [&Two](int32 Steps)
	{
		int32 Went = 0;
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			++Two.World.Frame;
			Went += Two.Player->PictureSteps();
		}
		return Went;
	};
	CHECK(Paces(40) == 40);
	Two.Player->DrawnFast = 0.5f;
	CHECK(Paces(40) == 20);
	Two.Player->DrawnFast = 2.0f;
	CHECK(Paces(40) == 80);
	Two.Player->DrawnFast = 1.0f;
	Two.Player->SetAilment(EClassicAilment::Paralysis, 1);
	CHECK(Paces(40) == 30);
}
