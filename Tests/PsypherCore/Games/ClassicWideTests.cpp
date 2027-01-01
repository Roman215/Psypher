#include "Support/ClassicBook.h"

#include "Presentation/Classic/ClassicRadar.h"
#include "Presentation/RefinedViews.h"
#include "Simulation/Classic/ClassicCamera.h"
#include "Support/Outcome.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <optional>

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Tests;

namespace
{
	constexpr float Usual = FScreenSpan::Usual, Original = 16.0f / 9.0f, UltraWide = 21.0f / 9.0f, TwiceWide = 32.0f / 9.0f;
	constexpr std::string_view Battle = "A1_3S.ZLD";

	/** All that stands in the area, as play leaves it, what the camera is at, and the next draw of its generators. */
	std::string PlayNow(const FClassicWorld& World)
	{
		FOutcome Out;
		for (const auto& Actor : World.Actors())
		{
			Out.U32(static_cast<uint32>(Actor->State()));
			Out.U32(static_cast<uint32>(Actor->Picture.Sprite.Animation));
			for (const float Value : {Actor->Place[0], Actor->Place[1], Actor->Side, Actor->Picture.Sprite.Time}) { Out.U32(std::bit_cast<uint32>(Value)); }
			if (const FClassicCharacter* const Of = Actor->AsCharacter()) { Out.U32(static_cast<uint32>(Of->Life())); }
		}
		for (const float Value : {World.View[0], World.View[1], World.Camera[0], World.Camera[1], World.Zoom}) { Out.U32(std::bit_cast<uint32>(Value)); }
		FLibraryRand Random = World.Random;
		FMersenneTwister Luck = World.Luck;
		Out.U32(static_cast<uint32>(Random.Next()));
		Out.U32(Luck.Next());
		return Out.Digest();
	}

	/** Gwendolyn in a stage of hers, seen in a window of a shape, once the battle has begun. */
	struct FFight : FBook
	{
		explicit FFight(float Window, const FPortOptions& Port = {}) : FBook(Port)
		{
			Game->SetWindow(Window);
			Keep(GwendolynsBook, Battle, 2, Strong(), 1, 1);
			CHECK(Frame.Screen() == FScreenSpan{});
			Game->OpenBook(GwendolynsBook);
			REQUIRE(0 < Until([this] { return Game->Plays() != nullptr && Her() != nullptr && !Game->Stage().TellsStory() && Drawn != 0; }));
			for (int32 Steps = 0; Steps < 120; ++Steps) { (void)(ReadsTip() || (Step(), true)); }
		}
		const FClassicWorld& Area() const { return *Game->Stage().World(); }
	};

	/** The sprites of the area's views that something of can be seen. */
	std::size_t SpritesIn(const FDisplayFrame& Frame)
	{
		std::size_t Count = 0;
		for (std::size_t View = 0; View < ClassicViews::Cockpit; ++View)
		{
			const FDisplayView& Shown = Frame.Views()[View];
			const FDrawView Through = DrawViewOf(Shown.Settings, Frame.Screen().Width, RefinedScreenHeight);
			Count += static_cast<std::size_t>(std::ranges::count_if(Shown.Items, [&Through](const FDisplayItem& Item)
			{
				const FSpriteDrawItem* const Sprite = std::get_if<FSpriteDrawItem>(&Item);
				return Sprite != nullptr
					&& DrawSprite(*Sprite, Through, Sprite->Animation->Parts, [](const FTextureReference&) { return FTextureSize{256, 256}; }).Visible;
			}));
		}
		return Count;
	}

	/** The places farthest out at both sides of what stands in a view, in pixels from the picture's middle. */
	std::array<float, 2> ReachIn(const FDisplayFrame& Frame, uint32 View)
	{
		const FDisplayView& Gauges = Frame.Views()[View];
		std::array<float, 2> Reach{};
		for (const FDisplayItem& Item : Gauges.Items)
		{
			const FSpriteDrawItem* const Sprite = std::get_if<FSpriteDrawItem>(&Item);
			if (Sprite == nullptr) { continue; }
			const float At = TransformPoint(Gauges.Settings.Pixels, Sprite->World.Rows[3][0], Sprite->World.Rows[3][1])[0] - Frame.Screen().Width * 0.5f;
			Reach = {std::min(Reach[0], At), std::max(Reach[1], At)};
		}
		return Reach;
	}
}

TEST_CASE("A wider picture shows more of a Classic area about the same place, and no more than there is", "[Simulation][ClassicCamera][Wide]")
{
	constexpr float Across = 1600.0f, Full = FClassicSight::Usual;
	FClassicWorld World;
	FClassicCamera Camera(World);
	World.Width = 3000.0f;
	World.View = {500.0f, 0.0f};
	World.Camera = World.View;
	const auto Is = [&Camera](float Wanted, float X, float Shown)
	{
		const FClassicSight Sight = Camera.SightOf(Wanted);
		CHECK(Sight.X == Catch::Approx(X));
		CHECK(Sight.Across == Catch::Approx(Shown));
	};
	// Where it goes round it is seen once round at the most.
	World.bGoesRound = true;
	Is(Across, 500.0f, Across);
	Is(Full, 500.0f, Full);
	Camera.Zoom = 0.5f;
	Is(Across, 500.0f, 1500.0f);
	Camera.Zoom = 1.0f;

	// At its ends the wide picture stands as much farther in as it is wider; its shaking goes on there.
	World.bGoesRound = false;
	Camera.Bounds = {{0.0f, -500.0f, 3000.0f, 500.0f}};
	Is(Across, 800.0f, Across);
	World.View[0] = 503.0f;
	Is(Across, 803.0f, Across);
	World.View[0] = World.Camera[0] = 1500.0f;
	Is(Across, 1500.0f, Across);
	World.View[0] = World.Camera[0] = 2600.0f;
	Is(Across, 2200.0f, Across);
	Camera.Zoom = 0.8f;
	Is(Across, 2000.0f, Across);
	Camera.Zoom = 1.0f;
	// One narrower than the picture is seen whole; one as narrow as the original's view, as that shows it.
	Camera.Bounds = {{0.0f, -500.0f, 1000.0f, 500.0f}};
	World.View[0] = World.Camera[0] = 450.0f;
	Is(Across, 500.0f, 1000.0f);
	Camera.Bounds = {{0.0f, -500.0f, 700.0f, 500.0f}};
	Is(Across, 450.0f, Full);
	// While it is free, or has no ends, nothing holds it.
	Camera.bFree = true;
	Is(Across, 450.0f, Across);
	Camera.bFree = false;
	Camera.Bounds.reset();
	Is(Across, 450.0f, Across);

	// On its way to the view it is beside it, but no farther than there is to be seen: at an end, or who stands half a round off.
	const auto IsBeside = [&Camera](float Beside, float X, float Shown = 800.0f)
	{
		const FClassicSight Sight = Camera.SightOf(Shown, Beside);
		CHECK(Sight.X == Catch::Approx(X));
		CHECK(Sight.Across == Catch::Approx(Shown));
	};
	IsBeside(-200.0f, 250.0f);
	Camera.Bounds = {{0.0f, -500.0f, 3000.0f, 500.0f}};
	IsBeside(-200.0f, 400.0f);
	IsBeside(200.0f, 650.0f);
	World.View[0] = World.Camera[0] = 1500.0f;
	IsBeside(-200.0f, 1300.0f, Across);
	Camera.Bounds = {{0.0f, -500.0f, 700.0f, 500.0f}};
	World.View[0] = World.Camera[0] = 300.0f;
	IsBeside(-200.0f, 300.0f);
	World.bGoesRound = true;
	IsBeside(-200.0f, 100.0f);
	World.Width = 1000.0f;
	IsBeside(-200.0f, 200.0f);
	IsBeside(200.0f, 400.0f);
}

TEST_CASE("Where the view jumps the picture glides, and else it is where the view is", "[Simulation][ClassicCamera][Wide]")
{
	constexpr float Lap = 6000.0f, Leaves = 230.0f, Runs = 10.0f;
	FClassicGlide Glide;
	float Place = 5900.0f;
	const auto Go = [&](float By, bool bGlides = true, float Zoom = 1.0f)
	{
		Place = std::fmod(Place + By + Lap, Lap);
		Glide.Step(Place, Lap, Zoom, bGlides);
		return Glide.Aside();
	};
	// As she runs, all the way round, and as she stops and sets off again.
	for (int32 Steps = 0; Steps < 40; ++Steps) { CHECK(Go(Steps < 10 ? static_cast<float>(Steps) : Runs) == 0.0f); }
	CHECK(Go(0.0f) == 0.0f);
	for (const float By : {Runs * 0.5f, Runs, Runs}) { CHECK(Go(By) == 0.0f); }

	// A jump in the run: the picture goes on as it went, faster and then slower, never past the view, and is there within half a second.
	float Was = 0.0f, Seen = 0.0f, Fastest = 0.0f;
	int32 Steps = 0;
	Was = Go(Leaves + Runs);
	CHECK(-Leaves < Was);
	CHECK(Was < -Leaves * 0.95f);
	for (; Steps < 60 && Was != 0.0f; ++Steps)
	{
		Seen = Go(Runs);
		CHECK(Seen <= 0.0f);
		CHECK(Was <= Seen);
		Fastest = std::max(Fastest, Seen - Was);
		Was = Seen;
	}
	CHECK(20 < Steps);
	CHECK(Steps < 50);
	CHECK(Fastest < 24.0f);

	// Ahead for one step and back in the next, it is as if nothing had been.
	(void)Go(0.0f);
	CHECK(Go(12.0f) != 0.0f);
	CHECK(std::fabs(Go(-12.0f)) < 1.0f);
	for (Steps = 0; Steps < 60; ++Steps) { (void)Go(0.0f); }
	CHECK(Glide.Aside() == 0.0f);
	// Seen from farther off a jump is less of one.
	CHECK(Go(14.0f, true, 0.5f) == 0.0f);

	// Another place is cut to, and so is all where nothing is to glide, with what was still under way.
	(void)Go(0.0f);
	CHECK(Go(500.0f) == 0.0f);
	(void)Go(0.0f);
	CHECK(Go(Leaves) != 0.0f);
	CHECK(Go(-Leaves * 0.5f, false) == 0.0f);
	(void)Go(0.0f);
	CHECK(Go(Leaves) != 0.0f);
	CHECK(Go(0.0f, false) != 0.0f);
	Glide.Rest();
	CHECK(Glide.Aside() == 0.0f);
	CHECK(Go(Leaves) == 0.0f);
}

TEST_CASE("A smooth camera glides to Classic's results, and the battle is the same in every step", "[Games][GameData][ClassicGame][Wide][Options]")
{
	struct FSeen
	{
		std::vector<std::string> Play;
		/** The most the picture went across in a step, on the screen, while it was seen. */
		float Most = 0.0f;
	};
	const auto Fought = [](float Window, bool bSmooth)
	{
		FPortOptions Port;
		Port.bSmoothCamera = bSmooth;
		FBook Book(Port);
		Book.Game->SetWindow(Window);
		Book.Keep(GwendolynsBook, Battle, 1, Strong(), 1, 1);
		Book.Game->OpenBook(GwendolynsBook);
		REQUIRE(0 < Book.Until([&Book] { return Book.Game->Plays() != nullptr && Book.Her() != nullptr && !Book.Game->Stage().TellsStory(); }));
		FSeen Seen;
		std::optional<float> Was;
		Book.Watches = [&]
		{
			const FClassicWorld& World = *Book.Game->Stage().World();
			const float Middle = World.View[0] + World.PictureAside;
			// Its shaking is as it was.
			const float Now = Middle - (World.View[0] - World.Camera[0]);
			if (Was) { Seen.Most = std::max(Seen.Most, std::fabs(std::remainder(Now - *Was, World.Width)) * World.Zoom); }
			Was = World.bCovered ? std::nullopt : std::optional(Now);
			Seen.Play.push_back(PlayNow(World));
		};
		Book.Fight();
		CHECK(Book.bTold);
		return Seen;
	};
	const FSeen Original16 = Fought(Original, false);
	CHECK(60.0f < Original16.Most);
	for (const float Window : {Original, UltraWide})
	{
		CAPTURE(Window);
		const FSeen Smooth = Fought(Window, true);
		CHECK(Smooth.Most < 30.0f);
		CHECK(Smooth.Play == Original16.Play);
	}
}

TEST_CASE("An area opens where Classic's view is, and a cook's room in the original's picture alone", "[Games][GameData][ClassicGame][Wide]")
{
	struct FCase
	{
		std::string_view Zone;
		int32 Stage, Chapter;
		bool bCooks;
	};
	// Where it is fought, at home, and with both cooks.
	for (const FCase& Case : {FCase{Battle, 1, 1, false}, FCase{"A1_1H.ZLD", 1, 1, false}, FCase{"A5_1H.ZLD", 4, 5, true}, FCase{"A5_1H.ZLD", 5, 5, true}})
	{
		for (const float Window : {Original, TwiceWide})
		{
			CAPTURE(Case.Zone, Case.Stage, Window);
			FBook Book;
			Book.Game->SetWindow(Window);
			Book.Keep(GwendolynsBook, Case.Zone, Case.Stage, Strong(), Case.Chapter, 1);
			Book.Game->OpenBook(GwendolynsBook);
			REQUIRE(0 < Book.Until([&Book] { return Book.Game->Plays() != nullptr && Book.Her() != nullptr; }));
			float Most = 0.0f;
			bool bCovered = false;
			int32 Seen = 0;
			for (int32 Steps = 0; Steps < 600 && Seen < 60; ++Steps)
			{
				const FClassicWorld& World = *Book.Game->Stage().World();
				bCovered |= World.bCovered;
				Seen += World.bCovered ? 0 : 1;
				if (Window == Original || Case.bCooks) { Most = std::max(Most, std::fabs(World.PictureAside)); }
				Book.Step();
			}
			CHECK(bCovered);
			CHECK(Seen == 60);
			CHECK(Most == 0.0f);
			CHECK(Book.Frame.Screen().Shown == (Case.bCooks || Window == Original ? Usual : 2.0f * Usual));
		}
	}
}

TEST_CASE("A Classic battle is the same in every step, however wide the window", "[Games][GameData][ClassicGame][Wide]")
{
	struct FSeen
	{
		std::vector<std::string> Play;
		std::vector<std::size_t> Sprites;
		std::vector<float> Width, Shown;
	};
	constexpr int32 Steps = 700, Turns = 240, Every = 40, Holds = 4;
	const auto Played = [](float Window)
	{
		FFight Fight(Window);
		FSeen Seen;
		for (int32 Tick = 0; Tick < Steps; ++Tick)
		{
			const bool bRight = Tick / Turns % 2 == 0;
			Fight.Pad.Hold(EPadButton::Right, bRight);
			Fight.Pad.Hold(EPadButton::Left, !bRight);
			Fight.Pad.Hold(EPadButton::Square, Tick % Every < Holds);
			Fight.Pad.Hold(EPadButton::Cross, Tick % Every == Every / 2);
			Fight.Step();
			Seen.Play.push_back(PlayNow(Fight.Area()));
			Seen.Sprites.push_back(SpritesIn(Fight.Frame));
			Seen.Width.push_back(Fight.Frame.Screen().Width);
			Seen.Shown.push_back(Fight.Frame.Screen().Shown);
		}
		return Seen;
	};
	const FSeen Was = Played(Original);
	CHECK(std::ranges::all_of(Was.Width, [](float Width) { return Width == Usual; }));
	for (const auto& [Window, Width] : {std::pair{UltraWide, 2520.0f}, {TwiceWide, 3840.0f}})
	{
		CAPTURE(Window);
		const FSeen Now = Played(Window);
		REQUIRE(Now.Play.size() == Was.Play.size());
		CHECK(std::ranges::mismatch(Now.Play, Was.Play).in1 == Now.Play.end());
		CHECK(std::ranges::all_of(Now.Width, [Width](float Each) { return Each == Width; }));
		CHECK(std::ranges::all_of(Now.Shown, [Width](float Each) { return Each == Width; }));
		std::size_t More = 0, Fewer = 0;
		for (std::size_t Tick = 0; Tick < Now.Sprites.size(); ++Tick)
		{
			More += Was.Sprites[Tick] < Now.Sprites[Tick] ? 1 : 0;
			Fewer += Now.Sprites[Tick] < Was.Sprites[Tick] ? 1 : 0;
		}
		CHECK(Now.Sprites.size() / 2 < More);
		CHECK(Fewer == 0);
	}
}

TEST_CASE("Classic fills a wider window with what is played, where that is chosen", "[Games][GameData][ClassicGame][Wide][Options]")
{
	{
		FPortOptions Port;
		Port.bWideView = false;
		CHECK(FFight(TwiceWide, Port).Frame.Screen() == FScreenSpan{});
	}
	// The window may be drawn out as it is played.
	FFight Fight(Original);
	CHECK(Fight.Frame.Screen() == FScreenSpan{});
	Fight.Game->SetWindow(TwiceWide);
	Fight.Step();
	CHECK(Fight.Frame.Screen() == FScreenSpan{2.0f * Usual, 2.0f * Usual});
}

TEST_CASE("Classic tells its story in the original's picture, and the sides come as it is played", "[Games][GameData][ClassicGame][Wide]")
{
	FBook Book;
	Book.Game->SetWindow(TwiceWide);
	// A boss she meets in a scene of the story.
	Book.Keep(GwendolynsBook, Battle, 12, Strong(), 1, 1);
	Book.Game->OpenBook(GwendolynsBook);
	const auto bTells = [&Book] { return Book.Game->Plays() != nullptr && Book.Game->Stage().World() != nullptr && Book.Game->Stage().TellsStory(); };
	REQUIRE(0 < Book.Until(bTells));
	float Most = 0.0f;
	int32 Told = 0;
	for (; Told < 12000 && bTells(); ++Told)
	{
		Book.Pad.Hold(EPadButton::Cross, Told % 8 < 2);
		Book.Step();
		if (bTells()) { Most = std::max(Most, Book.Frame.Screen().Shown); }
	}
	Book.Pad = {};
	CHECK(100 < Told);
	CHECK(Most == Usual);
	REQUIRE(0 <= Book.Until([&Book] { return Book.Game->Plays()->Her() != nullptr && Usual < Book.Frame.Screen().Shown; }));
	float Shown = Book.Frame.Screen().Shown;
	for (int32 Steps = 0; Steps < 30; ++Steps)
	{
		Book.Step();
		CHECK(Shown <= Book.Frame.Screen().Shown);
		Shown = Book.Frame.Screen().Shown;
	}
	CHECK(Shown == 2.0f * Usual);
}

TEST_CASE("Classic's gauges keep their places on a wider picture until they are sent to its sides", "[Games][GameData][ClassicCockpit][Wide][Options]")
{
	std::optional<std::array<float, 2>> Was;
	struct FCase
	{
		float Window;
		EHudArea Area;
		float Width;
	};
	for (const FCase& Case : {FCase{Original, EHudArea::Screen, 1920.0f}, FCase{TwiceWide, EHudArea::Usual, 1920.0f}, FCase{TwiceWide, EHudArea::Ultrawide, 2560.0f},
		FCase{TwiceWide, EHudArea::Screen, 3840.0f}, FCase{UltraWide, EHudArea::Screen, 2520.0f}})
	{
		CAPTURE(Case.Window, Case.Width);
		FPortOptions Port;
		Port.HudArea = Case.Area;
		FFight Fight(Case.Window, Port);
		REQUIRE(0 <= Fight.Until([&Fight] { return Fight.IsFighting() && !Fight.Plays().Cockpit()->BattleClock().Text().empty(); }));
		Fight.Step();
		const std::array<float, 2> Now = ReachIn(Fight.Frame, ClassicViews::Gauge);
		// Her gauge at the left, the battle's clock at the right.
		if (!Was)
		{
			Was = Now;
			CHECK(Now[0] < -600.0f);
			CHECK(600.0f < Now[1]);
		}
		const float Out = (Case.Width - Usual) * 0.5f;
		CHECK(Now[0] == Catch::Approx((*Was)[0] - Out).margin(0.5));
		CHECK(Now[1] == Catch::Approx((*Was)[1] + Out).margin(0.5));
		// And what a lesson marks of it goes along.
		constexpr float PixelsAUnit = Usual / 800.0f;
		CHECK(Fight.Plays().Cockpit()->MarksOff(1)[0] == Catch::Approx(-Out / PixelsAUnit).margin(0.1));

		// The radar's ground goes on to the edge the gauges keep to, and is gone a little past it.
		const FDisplayView& Radar = Fight.Frame.Views()[ClassicViews::Cockpit];
		const auto Ground = std::ranges::find_if(Radar.Items, [](const FDisplayItem& Item)
		{
			const FShapeDrawItem* const Shape = std::get_if<FShapeDrawItem>(&Item);
			return Shape != nullptr && Shape->Kind == static_cast<uint32>(EShapeKind::Quads) && Shape->Mask;
		});
		REQUIRE(Ground != Radar.Items.end());
		if (Case.Window == Original) { continue; }
		constexpr float Fades = 80.0f;
		const float Edge = 400.0f * Case.Width / Usual;
		float Reached = 0.0f;
		for (const FShapeVertex& Corner : std::get<FShapeDrawItem>(*Ground).Vertices)
		{
			Reached = std::max(Reached, Corner.Position[0]);
			CHECK(Corner.Colour[3] == Catch::Approx(127.0f * std::clamp((Edge + Fades - Corner.Position[0]) / Fades, 0.0f, 1.0f)).margin(1.0));
		}
		CHECK(Reached == Catch::Approx(Edge + Fades).margin(1.0));
	}
}

TEST_CASE("Classic's pause menu stands at the picture's edge, however wide", "[Games][GameData][ClassicGame][Wide]")
{
	std::vector<float> Beside;
	for (const float Window : {Original, UltraWide, TwiceWide})
	{
		FFight Fight(Window);
		REQUIRE(0 <= Fight.Until([&Fight] { return Fight.IsClear(); }));
		Fight.Press(EPadButton::Options);
		REQUIRE(Fight.Game->Paused() != nullptr);
		REQUIRE(0 <= Fight.Until([&Fight] { return Fight.Game->Paused()->CanChoose(); }, 200));
		Fight.Step();
		Beside.push_back(ReachIn(Fight.Frame, ClassicViews::Archive)[0] + Fight.Frame.Screen().Width * 0.5f);
	}
	CHECK(Beside[1] == Catch::Approx(Beside[0]).margin(0.5));
	CHECK(Beside[2] == Catch::Approx(Beside[0]).margin(0.5));
}
