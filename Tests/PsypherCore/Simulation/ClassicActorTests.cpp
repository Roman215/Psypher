#include "Games/ClassicArt.h"
#include "Games/GameFiles.h"
#include "Simulation/Classic/ClassicCamera.h"
#include "Support/ClassicFixture.h"
#include "Support/GameFiles.h"

#include <catch_amalgamated.hpp>

#include <cmath>
#include <set>

using namespace Psypher;
using namespace Psypher::Simulation;

namespace
{
	using FFixture = Tests::FClassicFixture;

	/** An actor that tells in which steps its parts run. */
	class FCounting final : public FClassicActor
	{
	public:
		using FClassicActor::FClassicActor;

		std::vector<std::pair<uint8, uint16>> Ran;

	private:
		void Act() override
		{
			if (State() != 1) { return; }
			if (Part() == 0)
			{
				Ran.emplace_back(Part(), Steps());
				if (Steps() < 2) { return; }
				Next();
			}
			if (Part() == 1)
			{
				CHECK(Begins());
				CHECK_FALSE(Begins());
				Ran.emplace_back(Part(), Steps());
				SetState(InScene);
			}
		}
	};

	/** One that walks by a table of its animation's keys. */
	class FWalking final : public FClassicActor
	{
	public:
		using FClassicActor::FClassicActor;

	private:
		void Act() override
		{
			static constexpr FClassicStride Table[] = {{8, 4, 2}, {10, 0, 0}, {12, 4, 4}};
			if (State() == 1) { Stride(Table); }
		}
	};
}

TEST_CASE("A state's next part runs in the step the last one ends", "[Simulation][ClassicActor]")
{
	FFixture Fixture;
	FCounting& Actor = static_cast<FCounting&>(Fixture.World.Add(std::make_unique<FCounting>(Fixture.World)));
	Actor.SetState(1);
	Fixture.Step(4);
	CHECK(Actor.Ran == std::vector<std::pair<uint8, uint16>>{{uint8{0}, uint16{0}}, {uint8{0}, uint16{1}}, {uint8{0}, uint16{2}}, {uint8{1}, uint16{0}}});
	CHECK(Actor.State() == FClassicActor::InScene);
}

TEST_CASE("A walk by its animation's keys goes by their steps and their ends", "[Simulation][ClassicActor]")
{
	FFixture Fixture;
	FClassicActor& Actor = Fixture.World.Add(std::make_unique<FWalking>(Fixture.World));
	Actor.UseArt({&Fixture.Set, 1});
	Actor.Place = {1000.0f, 0.0f};
	Actor.SetAnimation(0);
	Actor.SetState(1);
	std::vector<float> Places;
	for (int32 Index = 0; Index < 13; ++Index)
	{
		Fixture.Step();
		Places.push_back(Actor.Place[0] - 1000.0f);
	}
	// Its drawing shows its start in its first step. The first key: four of its eight every two steps, the rest as it ends; the
	// second whole as it ends; then the third.
	CHECK(Places == std::vector<float>{0.0f, 0.0f, 4.0f, 4.0f, 8.0f, 8.0f, 8.0f, 8.0f, 18.0f, 18.0f, 18.0f, 18.0f, 30.0f});
	Actor.Face(-1.0f);
	Actor.SetAnimation(0);
	Fixture.Step(2);
	CHECK(Actor.Place[0] == 1026.0f);
}

TEST_CASE("An actor is put on the ground beneath it and goes round the area", "[Simulation][ClassicActor]")
{
	FFixture Fixture;
	FClassicActor& Actor = Fixture.World.Add(std::make_unique<FClassicActor>(Fixture.World));
	Actor.Place = {1990.0f, -6.0f};
	Fixture.Step();
	CHECK(Actor.bStands);
	CHECK(Actor.Place[1] == 0.0f);
	// Past the edge it is a hundred above the ground, and nothing draws it down.
	Actor.Speed = {20.0f, 0.0f};
	Fixture.Step();
	CHECK_FALSE(Actor.bStands);
	CHECK(Actor.Place == FClassicActor::FPoint{2010.0f, 0.0f});
	CHECK(Actor.Ground == 100.0f);
	Actor.Speed = {0.0f, 95.0f};
	Fixture.Step();
	CHECK(Actor.Place[1] == 100.0f);
	// Rising it does not stand.
	Actor.Speed = {0.0f, -1.0f};
	Fixture.Step();
	CHECK_FALSE(Actor.bStands);

	Actor.Place = {3500.0f, 100.0f};
	Actor.Speed = {};
	Fixture.Step();
	CHECK(Actor.Place[0] == -500.0f);
	CHECK(Actor.LastPlace[0] == -500.0f);
	CHECK(Actor.Place[1] == 100.0f);
}

TEST_CASE("An actor's shadow lies on every floor under it and pales with its height", "[Simulation][ClassicActor]")
{
	FFixture Fixture;
	FClassicActor& Actor = Fixture.World.Add(std::make_unique<FClassicActor>(Fixture.World));
	Actor.UseArt({&Fixture.Set, 1});
	Actor.SetAnimation(0);
	Actor.Place = {1990.0f, 0.0f};
	Fixture.Step();
	REQUIRE(Actor.Shadow);
	CHECK(Actor.Shadow->Opacity == 0x9F);
	CHECK(Actor.Shadow->Up == 16.0f);
	CHECK(Actor.Shadow->Down == 32.0f);
	REQUIRE(Actor.Shadow->Stretches.size() == 2);
	const FClassicFloors::FStretch& Near = Actor.Shadow->Stretches[0];
	const FClassicFloors::FStretch& Far = Actor.Shadow->Stretches[1];
	CHECK(Near.From == std::array{1970.0f, 0.0f});
	CHECK(Near.To == std::array{1999.0f, 0.0f});
	CHECK(Near.Across[0] == 0.0f);
	CHECK(Near.Across[1] == 29.0f / 40.0f);
	CHECK(Far.From == std::array{2000.0f, 100.0f});
	CHECK(Far.To == std::array{2010.0f, 100.0f});
	CHECK(Far.Across == std::array{30.0f / 40.0f, 1.0f});

	Actor.bFloats = true;
	Actor.Place = {1000.0f, -75.0f};
	Fixture.Step();
	REQUIRE(Actor.Shadow);
	CHECK(Actor.Shadow->Opacity == static_cast<uint8>(0x9F * 0.75f));
	Actor.bNoShadow = true;
	Fixture.Step();
	CHECK_FALSE(Actor.Shadow);
}

TEST_CASE("A steadied shadow follows the drawings' sides little by little, and turns and comes back at once", "[Simulation][ClassicActor]")
{
	// Drawings of another width each, four steps long, over and over: a cape in the wind.
	FFixture Fixture;
	FSpriteAnimationSet Set = Tests::Animations(1, 90);
	for (const float Right : {60.0f, 30.0f})
	{
		FSpriteFrame Wider = Set.Frames[0];
		Wider.Bounds[2] = Right;
		Set.Frames.push_back(Wider);
	}
	for (std::size_t I = 0; I < Set.Keys.size(); ++I) { Set.Keys[I].Frame = static_cast<uint16>(I % Set.Frames.size()); }
	FClassicActor& Actor = Fixture.World.Add(std::make_unique<FClassicActor>(Fixture.World));
	Actor.UseArt({&Set, 1});
	Actor.SetAnimation(0);
	Actor.Place = {1000.0f, 0.0f};
	const auto Span = [&Actor]
	{
		REQUIRE(Actor.Shadow);
		const FClassicFloors::FStretch& Only = Actor.Shadow->Stretches[0];
		return (Only.To[0] - Only.From[0]) / (Only.Across[1] - Only.Across[0]);
	};
	const auto Largest = [&](int32 Steps)
	{
		float Most = 0.0f, Last = Span();
		for (; 0 < Steps; --Steps)
		{
			Fixture.Step();
			Most = std::max(Most, std::fabs(Span() - Last));
			Last = Span();
		}
		return Most;
	};

	// As wide as each drawing, it jumps with them.
	Fixture.Step();
	CHECK(Largest(48) == Catch::Approx(40.0f).margin(0.01));
	Fixture.World.Mends.bSteadiesShadows = true;
	Fixture.Step(120);
	CHECK(Largest(48) < 1.6f);
	CHECK(Span() == Catch::Approx(20.0f + (20.0f + 60.0f + 30.0f) / 3.0f).margin(4.0));

	// It goes wherever its actor does, and turns with it.
	const float Side = Actor.Shadow->Stretches[0].From[0];
	Actor.Place[0] += 300.0f;
	Fixture.Step();
	CHECK(Actor.Shadow->Stretches[0].From[0] == Catch::Approx(Side + 300.0f).margin(1.6));
	CHECK(Side == Catch::Approx(980.0f).margin(0.01));
	Actor.Face(-Actor.Side);
	Fixture.Step();
	CHECK(Actor.Shadow->Stretches[0].From[0] < 1275.0f);

	// Hidden for a while, it is as wide as its first drawing again; and held still, so is its shadow.
	Actor.bHidden = true;
	Fixture.Step();
	CHECK_FALSE(Actor.Shadow);
	Actor.bHidden = false;
	Actor.SetAnimation(0);
	Fixture.Step();
	CHECK(Span() == Catch::Approx(40.0f).margin(0.01));
	Fixture.Step(6);
	const float Held = Span();
	Fixture.World.Show(true);
	CHECK(Span() == Held);
}

TEST_CASE("A key's animation is set anew, from a time, or hides its actor when there is none", "[Simulation][ClassicActor]")
{
	FFixture Fixture;
	FClassicActor& Actor = Fixture.World.Add(std::make_unique<FClassicActor>(Fixture.World));
	Actor.UseArt({&Fixture.Set, 1});
	FSceneKey Key;
	CHECK_FALSE(Actor.TakeAnimation(Key));
	CHECK_FALSE(Actor.bHidden);
	Key.Kind = ESceneKeyKind::Animate;
	Key.Animation = "a2";
	Key.Integers[0] = 5;
	CHECK(Actor.TakeAnimation(Key));
	CHECK(Actor.Animation() == 2);
	CHECK(Actor.Picture.Sprite.Time == 5.0f);
	// Kept when it is the one it is in.
	Key.Options = 2;
	Key.Integers[0] = 0;
	CHECK(Actor.TakeAnimation(Key));
	CHECK(Actor.Picture.Sprite.Time == 5.0f);
	Key.Animation = "none";
	CHECK_FALSE(Actor.TakeAnimation(Key));
	CHECK(Actor.bHidden);
}

TEST_CASE("The cast are found by name whatever their case, each with its ways", "[Simulation][ClassicActor]")
{
	CHECK(FindClassicCast("nobody") == nullptr);
	const FClassicCastEntry* Knight = FindClassicCast("ELFKNIGHT_EV");
	REQUIRE(Knight != nullptr);
	CHECK(Knight->Part == EClassicPart::ElfKnight);
	CHECK(ClassicCastArt(*Knight, 0).Picture == "ELFKNIGHT_EVENT01.FTP");
	CHECK(ClassicCastArt(*Knight, 1).Picture == "PALADIN_EVENT01.FTP");
	const FClassicCastEntry* Light = FindClassicCast("mercedes_light01");
	REQUIRE(Light != nullptr);
	CHECK(ClassicCastArts(*Light, 0).size() == 3);

	FFixture Fixture;
	CHECK(Fixture.Make("ordyne_ev").Layer == 0x22);
	CHECK(Fixture.Make("goblin_event01").bOtherWay);
	CHECK(Fixture.Make("filter").Layer == 0x28);
	CHECK(Fixture.Make("hindel_ev").Commands().empty());
	CHECK(Fixture.Make("hindel_ev", 1).Commands().size() == 6);
	CHECK_FALSE(Fixture.Make("drama_dummy").bBody);
}

TEST_CASE("One thrown off its feet comes down and ends its command", "[Simulation][ClassicActor]")
{
	FFixture Fixture;
	FClassicActor& Cornelius = Fixture.Make("cornelius_event01");
	Fixture.Step();
	Cornelius.Key.Integers = {3, 4, 0, 0};
	REQUIRE(FFixture::Ask(Cornelius, "BLOWDOWN"));
	Fixture.Step();
	CHECK(Cornelius.Animation() == 0xEA);
	CHECK(Cornelius.Speed[0] == -6.0f);
	CHECK(Cornelius.Place == FClassicActor::FPoint{994.0f, -8.0f});
	int32 Steps = 1;
	std::vector<int16> Shown;
	while (Cornelius.State() != FClassicActor::InScene && Steps < 400)
	{
		if (Shown.empty() || Shown.back() != Cornelius.Animation()) { Shown.push_back(Cornelius.Animation()); }
		Fixture.Step();
		++Steps;
	}
	CHECK(Shown == std::vector<int16>{0xEA, 0xEB, 0xEC, 0xED});
	CHECK(Cornelius.bStands);
	CHECK(Cornelius.Speed == FClassicActor::FPoint{});
	CHECK(Steps < 60);
}

TEST_CASE("The ring leaps until its fall is slow, and leaves a band of light", "[Simulation][ClassicActor]")
{
	FFixture Fixture;
	FClassicActor& Ring = Fixture.Make("ring");
	Ring.Key.Integers = {10, 20, 30, 2};
	REQUIRE(FFixture::Ask(Ring, "ZANZOU_ON"));
	Fixture.Step();
	REQUIRE(Ring.Trail);
	CHECK(Ring.Trail->bShown);
	CHECK(Ring.Trail->Colour == std::array<uint8, 3>{10, 20, 30});
	CHECK(Ring.Trail->Interval == 2);

	Ring.Key.Integers = {2, 12, 0x3F000000, 0x40400000};
	REQUIRE(FFixture::Ask(Ring, "BLOWDOWN"));
	int32 Leaps = 0, Steps = 0;
	float Was = 0.0f;
	for (; Ring.State() != FClassicActor::InScene && Steps < 400; ++Steps)
	{
		Was = Ring.Speed[1];
		Fixture.Step();
		Leaps += Was >= 0.0f && Ring.Speed[1] < 0.0f ? 1 : 0;
	}
	// Up at 12, then at about 6 and 3, and at rest under 3.
	CHECK(Leaps == 3);
	CHECK(Steps < 100);
	CHECK(Ring.Trail->Points[0] == Ring.Place);
}

TEST_CASE("What an actor lets go comes after it and goes with it", "[Simulation][ClassicActor]")
{
	FFixture Fixture;
	FClassicActor& Egg = Fixture.Make("leavanthan_egg_ev");
	FClassicActor& Other = Fixture.Make("robin");
	Egg.Key.Integers = {4, 6, 0, 0};
	REQUIRE(FFixture::Ask(Egg, "BLOWDOWN"));
	Fixture.Step();
	REQUIRE(Fixture.World.Actors().size() == 3);
	const FClassicActor& Shell = *Fixture.World.Actors()[1];
	CHECK(Shell.Parent == &Egg);
	CHECK(Fixture.World.Actors()[2].get() == &Other);
	CHECK(Shell.Place[0] == Egg.Place[0] - 45.0f);
	Fixture.Step(200);
	CHECK(Fixture.World.Actors().size() == 2);
	CHECK(Egg.Animation() == 0x3D);

	FClassicActor& Mercedes = Fixture.Make("mercedes_event01");
	Mercedes.Key.Values = {0.0f, 0.0f, 300.0f, -100.0f};
	Mercedes.Key.Length = 20;
	REQUIRE(FFixture::Ask(Mercedes, "SHOT"));
	Fixture.Step();
	CHECK(Fixture.World.Effects.size() == 1);
	CHECK(Fixture.World.Actors().size() == 4);
	Mercedes.bGone = true;
	Fixture.Step();
	CHECK(Fixture.World.Effects.empty());
	// What hangs on her ends where her next turn would have been.
	CHECK(Fixture.World.Actors().size() == 3);
	Fixture.Step();
	CHECK(Fixture.World.Actors().size() == 2);
}

TEST_CASE("The story's cast plays every command from the release's own art", "[Simulation][ClassicActor][GameData]")
{
	const std::optional<FFoundRelease> Release = Tests::FindTestRelease(EReleaseId::PlayStation4Europe);
	if (!Release) { Tests::SkipTest("release not found in Games/"); }
	TResult<FGameFiles> Files = FGameFiles::Open(*Release, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Classic));
	// Commands that stay in force until the scene's next key.
	const std::set<std::string_view> Lasting = {"SP_DOWN_A", "SP_DOWN_B", "SP_DOWN_C", "ARROW",
		"BLOWDOWN_A", "BLOWDOWN_B", "FOLLOWCAMERA", "ANCHOR_ON", "ANCHOR_OFF"};
	for (const char* Name : {"robin", "ordyne_ev", "gwendlyn_event02", "oswald_event01", "elfknight_ev", "paladin_ev", "valkyrie_ev",
		"dwarf_event03", "berserker_ev", "gwendlyn_dress", "unicornknight_ev", "velbet_event01", "leavanthan_egg_ev", "elfaria01",
		"onyx_event01", "onyx_event02", "onyx_gw", "warrior_ev", "valentineking01", "milis01", "meril01", "cornelius_event01",
		"cauldron_event01", "mercedes_event01", "mercedes_light01", "wagner_ev", "frogger_y", "vulcan_event01", "verdo_event01",
		"hindel_ev", "odet_event01", "bugbear_ev", "effect_ev", "blom_f", "pooka01_vel", "dragon_g_event01", "ring", "oswald_event03",
		"elfhunter_event01", "geist_ev", "goblin_event01", "galon_event01", "gwendlyn_event04", "vender_a_event01", "drama_dummy"})
	{
		INFO(Name);
		const FClassicCastEntry* Entry = FindClassicCast(Name);
		REQUIRE(Entry != nullptr);
		FScenePictures Pictures;
		FSceneAnimations Sets;
		FFixture Fixture;
		for (const FClassicArtFiles& Art : ClassicCastArts(*Entry, 1))
		{
			INFO(Art.Animations);
			REQUIRE(Sets.Load(*Files, ClassicArtFile(Art.Animations)));
			REQUIRE(Pictures.Load(*Files, ClassicArtFile(Art.Picture)));
		}
		Fixture.World.FindArt = [&](const FClassicArtFiles& Art)
		{
			return FClassicArt{*Sets.Load(*Files, ClassicArtFile(Art.Animations)), *Pictures.Load(*Files, ClassicArtFile(Art.Picture))};
		};
		FClassicActor& Actor = Fixture.Make(Name, 1);
		Fixture.Scene.Tracks = {&Actor};
		for (const FClassicCommand& Command : Actor.Commands())
		{
			INFO(Command.Name);
			Actor.Place = {1000.0f, 0.0f};
			Actor.Speed = {};
			Actor.Key = {};
			Actor.Key.Length = 30;
			Actor.Key.Values = {1200.0f, 0.0f, 100.0f, -50.0f};
			Actor.Key.Integers = {4, 6, 3, 5};
			if (Entry->Part == EClassicPart::Ring) { Actor.Key.Integers = {4, 6, 0x3F000000, 0x40400000}; }
			REQUIRE(FFixture::Ask(Actor, Command.Name));
			int32 Steps = 0;
			while (Actor.State() != FClassicActor::InScene && Steps < 2000)
			{
				Fixture.Step();
				++Steps;
				REQUIRE(std::isfinite(Actor.Place[0]));
				REQUIRE(std::isfinite(Actor.Place[1]));
			}
			// The egg goes on lying, and the other Mercedes has no shot in her art.
			const bool bLasts = Lasting.contains(Command.Name) || Entry->Part == EClassicPart::Egg || Entry->Name == "mercedes_light01";
			if (!bLasts) { CHECK(Steps < 2000); }
		}
	}
}

TEST_CASE("The area's fog is seen on an actor only through a colour that lies over it", "[Simulation][ClassicActor]")
{
	FFixture Fixture;
	Fixture.World.Light = [](float, float) { return FClassicLight{{0.5f, 0.5f, 0.5f, 1.0f}, 40, {1, 2, 3, 255}}; };
	FClassicActor& Actor = Fixture.Make("ordyne_ev");
	const Presentation::FSpriteLook& Look = Actor.Picture.Look;
	Fixture.Step();
	CHECK(Look.FogSwitch == 0);

	Actor.Cover.bOn = true;
	Actor.Cover.Colour = {9, 8, 7, 255};
	Actor.Cover.FadeTo(155.0f, 0);
	Fixture.Step();
	CHECK(Look.FogSwitch == 1);
	CHECK(Look.FogAmount == 100);
	CHECK(Look.FogBlend == 40);
	CHECK(Look.FogColours[0] == std::array<uint8, 4>{9, 8, 7, 255});
	CHECK(Look.FogColours[1] == std::array<uint8, 4>{1, 2, 3, 255});

	// A flash is white, and shows once the cover is off.
	Actor.Cover.bOn = false;
	Actor.Flash(8);
	Fixture.Step();
	CHECK(Look.FogSwitch == 1);
	CHECK(Look.FogColours[1] == std::array<uint8, 4>{255, 255, 255, 255});
	const uint8 First = Look.FogBlend;
	Fixture.Step();
	CHECK(Look.FogBlend < First);
	Fixture.Step(8);
	CHECK(Look.FogSwitch == 0);
}

TEST_CASE("Quakes shake the Classic view beside each other, and the last of them that lasts is seen", "[Simulation][ClassicActor]")
{
	FFixture Fixture;
	FClassicCamera& Camera = static_cast<FClassicCamera&>(Fixture.World.Add(std::make_unique<FClassicCamera>(Fixture.World)));
	Camera.ShakeToo({0.0f, 8.0f, 8.0f, 1.0f, 60});
	Camera.ShakeToo({0.0f, 2.0f, 2.0f, 1.0f, 4});
	Fixture.Step();
	CHECK(Camera.Shaken == std::array{0.0f, 2.0f});
	for (int32 Each = 0; Each < 3; ++Each) { Fixture.Step(); }
	// The second has had its steps: the first goes on where it is by now.
	CHECK(Camera.Shaken == std::array{0.0f, -8.0f});
	Camera.Steady();
	Fixture.Step();
	CHECK(Camera.Shaken == std::array<float, 2>{});
	// What has no end is not seen, and leaves its place to the next.
	Camera.ShakeToo({0.0f, 1.5f, 2.0f, 1.0f, -1});
	Fixture.Step();
	CHECK(Camera.Shaken == std::array<float, 2>{});
}

TEST_CASE("Only an area that places do not go round stops who is in it at its sides, and the view", "[Simulation][ClassicActor]")
{
	for (const bool bGoesRound : {true, false})
	{
		INFO(bGoesRound);
		FFixture Fixture;
		FClassicWorld& World = Fixture.World;
		World.LetGoRound(bGoesRound);
		World.Bounds = {500.0f, -1000.0f, 1500.0f, 2000.0f};
		FClassicCamera& Camera = static_cast<FClassicCamera&>(World.Add(std::make_unique<FClassicCamera>(World)));
		Camera.Bounds = World.Bounds;
		Camera.Place = {300.0f, -100.0f};
		FClassicActor& Actor = Fixture.Make("gwendlyn_event02");
		Actor.bBody = true;
		Actor.Place = {300.0f, 0.0f};
		Fixture.Step();
		CHECK(Actor.Place[0] == (bGoesRound ? 300.0f : 500.0f));
		CHECK(Camera.Place[0] == (bGoesRound ? 300.0f : 900.0f));
		// While a scene of the story is played nobody is stopped anywhere; and a view that is let free lies where it will.
		Actor.Place = {300.0f, -1500.0f};
		World.bTellsStory = Camera.bFree = true;
		Camera.Place = {300.0f, -5000.0f};
		Fixture.Step();
		CHECK(Actor.Place[1] < -1400.0f);
		CHECK(Camera.Place == std::array{300.0f, -5000.0f});
	}
}

TEST_CASE("The Classic camera looks aside while all stands, and goes back to where it was", "[Simulation][ClassicActor]")
{
	FFixture Fixture;
	FClassicCamera& Camera = static_cast<FClassicCamera&>(Fixture.World.Add(std::make_unique<FClassicCamera>(Fixture.World)));
	Camera.Place = {1000.0f, -100.0f};
	Fixture.Step();
	Camera.LookAside({1200.0f, -100.0f});
	Camera.StepAside();
	CHECK(Camera.Place[0] == Catch::Approx(1140.0f));
	CHECK(Fixture.World.View[0] == Catch::Approx(1140.0f));
	for (int32 Each = 0; Each < 20; ++Each) { Camera.StepAside(); }
	CHECK(Camera.Place[0] == Catch::Approx(1200.0f));
	Camera.LookBack();
	Camera.StepAside();
	CHECK(Camera.Place[0] == Catch::Approx(1060.0f));
	Camera.EndAside();
	CHECK(Camera.Place == std::array{1000.0f, -100.0f});

	// The short way round, over the area's end.
	Camera.Place = {3950.0f, -100.0f};
	Fixture.Step();
	Camera.LookAside({50.0f, -100.0f});
	Camera.StepAside();
	CHECK(Camera.Place[0] == Catch::Approx(20.0f));
	Camera.EndAside();
	CHECK(Camera.Place[0] == 3950.0f);
}
