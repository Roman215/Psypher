#include "Presentation/Classic/ClassicDrama.h"

#include "Simulation/Classic/ClassicFlags.h"
#include "Simulation/Classic/ClassicPhozon.h"
#include "Support/ClassicFixture.h"

#include <catch_amalgamated.hpp>

#include <bit>
#include <cmath>

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Simulation;

namespace
{
	struct FHost final : IClassicSceneHost
	{
		int32 Voice = -1;
		bool bPreparing = false;
		int32 Resumed = 0;
		int32 Stopped = 0;
		int32 Closed = 0;
		int32 Music = 0;
		int32 Roll = -1;
		std::vector<std::pair<std::string, int32>> Balloons;
		std::vector<std::pair<int32, bool>> Musics;

		void PlayVoice(int32 Sound) override { Voice = Sound; }
		bool VoicePreparing() const override { return bPreparing; }
		void ResumeVoice() override { ++Resumed; }
		void StopVoice() override { ++Stopped; }
		void OpenBalloon(FClassicActor& Speaker, const FSceneKey& Key) override { Balloons.emplace_back(Speaker.Name, Key.Message); }
		void CloseBalloons() override { ++Closed; }
		void PlayMusic(int32 Number, bool bPaused) override { Musics.emplace_back(Number, bPaused); }
		void ResumeMusic() override { ++Music; }
		void EndStaffRoll(int32 Steps) override { Roll = Steps; }
		bool IsPeaceful() const override { return bPeaceful; }
		bool PutsLineOn() const override { return bPutsOn; }
		bool ShowLineWhole() override { return !std::exchange(bWhole, true); }
		void PlayVoiceFrom(int32 Sound, uint32 Milliseconds) override { VoicesFrom.emplace_back(Sound, Milliseconds); }

		bool bPeaceful = false, bPutsOn = false, bWhole = false;
		std::vector<std::pair<int32, uint32>> VoicesFrom;
	};

	FSceneKey KeyAt(uint16 Start, ESceneKeyKind Kind, uint16 Length = 0)
	{
		FSceneKey Key;
		Key.Start = Start;
		Key.Kind = Kind;
		Key.Length = Length;
		return Key;
	}

	FSceneKey CommandAt(uint16 Start, const char* Name, uint16 Length = 0)
	{
		FSceneKey Key = KeyAt(Start, ESceneKeyKind::Command, Length);
		Key.Command = Name;
		return Key;
	}

	/** A scene of Gwendlyn, its camera and its own effects, and all that it plays on. */
	struct FScenePlay
	{
		static constexpr std::size_t GwendlynTrack = 0, CameraTrack = 1, EffectsTrack = 2;

		Tests::FClassicFixture Fixture;
		FClassicArea Area = Tests::TwoFloors();
		FClassicStage Stage{Area, {}, {}};
		FClassicFade Screen;
		FHost Host;
		FClassicFlags Flags;
		FClassicCamera& Camera = static_cast<FClassicCamera&>(Fixture.World.Add(std::make_unique<FClassicCamera>(Fixture.World)));
		FClassicDirector& Director = static_cast<FClassicDirector&>(
			Fixture.World.Add(std::make_unique<FClassicDirector>(Fixture.World, Flags, Camera, Stage, Screen, Host)));
		FClassicActor& Gwendlyn = Fixture.Make("gwendlyn_event02");
		FScenePage Page;
		std::unique_ptr<FClassicDrama> Drama;

		FScenePlay()
		{
			Gwendlyn.Story = nullptr;
			Gwendlyn.Layer = Fixture.World.GroundLayer + 1;
			Camera.Place = {1000.0f, -100.0f};
			Page.Flags = 1;
			Page.Zoom = 1.0f;
			Page.Length = 1000;
			Page.Tracks.resize(3);
			for (FSceneTrack& Track : Page.Tracks)
			{
				Track.X = 1000.0f;
				Track.Colour = {255, 255, 255, 255};
			}
			Page.Tracks[GwendlynTrack].Actor = "GWENDLYN_event02";
			Page.Tracks[CameraTrack].Actor = "camera";
			Page.Tracks[CameraTrack].Y = -100.0f;
			Page.Tracks[EffectsTrack].Actor = "dramaman";
		}

		void Start()
		{
			Drama = std::make_unique<FClassicDrama>(Page, "", Fixture.World, Camera, Director, Stage, Screen, Host);
			Drama->Start();
		}

		void Frame(int32 Times = 1)
		{
			for (; 0 < Times; --Times)
			{
				Stage.Step(false);
				Fixture.World.Step(false);
				Fixture.World.Settle(false);
				Director.Follow(false);
				Screen.Step(false);
				Fixture.World.Show(false);
				Drama->Step();
			}
		}

		/** Frames until the clock has passed a step of the scene. */
		void PlayTo(uint32 Clock)
		{
			while (Drama->IsPlaying() && Drama->Clock() <= Clock) { Frame(); }
		}
	};
}

TEST_CASE("A colour over the screen goes to another in whole numbers", "[Presentation][ClassicDrama]")
{
	FClassicFade Fade;
	Fade.Step(false);
	Fade.To({10, 20, 30, 200}, 4);
	std::vector<int32> Alphas;
	for (int32 Step = 0; Step < 6; ++Step)
	{
		Fade.Step(false);
		Alphas.push_back(Fade.Colour()[3]);
		if (Step == 1) { CHECK(Fade.Colour() == std::array<uint8, 4>{2, 5, 7, 50}); }
	}
	CHECK(Alphas == std::vector<int32>{0, 50, 100, 150, 200, 200});
	CHECK(Fade.Over());

	// Another begins from what it has come to; while all is held it stays.
	Fade.To({10, 20, 30, 0}, 2);
	Fade.Step(false);
	Fade.Step(true);
	CHECK(Fade.Colour()[3] == 100);
	Fade.Step(true);
	CHECK(Fade.Colour()[3] == 100);
	Fade.Step(false);
	Fade.Step(false);
	CHECK(Fade.Colour()[3] == 0);

	// From nothing seen to nothing seen there is no way to go.
	Fade.To({255, 255, 255, 0}, 60);
	CHECK(Fade.Over());
	CHECK(Fade.Colour() == std::array<uint8, 4>{255, 255, 255, 0});
}

TEST_CASE("The camera goes to its goal in a step more than its key's length", "[Presentation][ClassicDrama]")
{
	FScenePlay Play;
	FSceneKey Move = CommandAt(0, "MOVE", 4);
	Move.Values = {1100.0f, -200.0f, 0.0f, 0.0f};
	Play.Page.Tracks[FScenePlay::CameraTrack].Keys = {Move};
	Play.Start();
	Play.PlayTo(0);
	for (int32 Step = 1; Step <= 5; ++Step)
	{
		Play.Frame();
		CHECK(Play.Camera.Place == std::array<float, 2>{1000.0f + 20.0f * static_cast<float>(Step), -100.0f - 20.0f * static_cast<float>(Step)});
		CHECK(Play.Fixture.World.View == Play.Camera.Place);
	}
	Play.Frame(3);
	CHECK(Play.Camera.Place == std::array<float, 2>{1100.0f, -200.0f});
	CHECK(Play.Camera.State() == FClassicActor::InScene);
}

TEST_CASE("The camera's easing move goes on under its zoom, and both end on their goals", "[Presentation][ClassicDrama]")
{
	FScenePlay Play;
	FSceneKey Move = CommandAt(0, "MOVE2", 30);
	Move.Values = {1300.0f, -50.0f, 0.0f, 0.0f};
	Move.Integers = {8, 8, 0, 0};
	FSceneKey Zoom = CommandAt(5, "SCALE2", 20);
	Zoom.Integers = {150, 4, 4, 0};
	Play.Page.Tracks[FScenePlay::CameraTrack].Keys = {Move, Zoom};
	Play.Start();
	Play.PlayTo(0);
	float Last = Play.Camera.Place[0];
	for (int32 Step = 1; Step <= 100; ++Step)
	{
		Play.Frame();
		CHECK(Last <= Play.Camera.Place[0]);
		CHECK(Play.Camera.Place[0] <= 1300.0f);
		Last = Play.Camera.Place[0];
		if (Step == 5) { CHECK(Play.Camera.Zoom == 1.0f); }
		if (Step == 6) { CHECK(1.0f < Play.Camera.Zoom); }
		if (Step == 30) { CHECK(Last < 1300.0f); }
	}
	CHECK(Play.Camera.Place == std::array<float, 2>{1300.0f, -50.0f});
	// A quarter of the last two units of the number is nothing: a zoom slowed so never quite arrives.
	CHECK(Play.Camera.Zoom == std::nextafter(std::nextafter(1.5f, 0.0f), 0.0f));
	CHECK(Play.Camera.State() != FClassicActor::InScene);
}

TEST_CASE("The camera's drift takes everyone with it until it is told to stop", "[Presentation][ClassicDrama]")
{
	FScenePlay Play;
	FSceneKey Drift = CommandAt(0, "FIXROT");
	Drift.Integers = {std::bit_cast<int32>(-8.0f), 0, 0, 0};
	FSceneKey Rest = CommandAt(10, "FIXROT");
	Play.Page.Tracks[FScenePlay::CameraTrack].Keys = {Drift, Rest};
	Play.Start();
	Play.PlayTo(0);
	Play.Frame(3);
	CHECK(Play.Camera.Place[0] == 976.0f);
	CHECK(Play.Gwendlyn.Place[0] == 976.0f);
	Play.PlayTo(10);
	const float There = Play.Camera.Place[0];
	Play.Frame(5);
	CHECK(Play.Camera.Place[0] == There);
	CHECK(Play.Gwendlyn.Place[0] == There);
}

TEST_CASE("A scene puts its actors in their places and waits for its voice", "[Presentation][ClassicDrama]")
{
	FScenePlay Play;
	Play.Page.Sound = 137;
	Play.Page.Flags = 3;
	Play.Page.Zoom = 1.25f;
	Play.Page.Tint = {1, 2, 3, 128};
	FSceneTrack& Track = Play.Page.Tracks[FScenePlay::GwendlynTrack];
	Track.X = 4900.0f;
	Track.Y = -30.0f;
	Track.Flags = 0x01 | 0x08 | 0x10 | 0x20;
	Track.Layer = 8;
	Track.Colour = {255, 51, 0, 255};
	Play.Host.bPreparing = true;
	Play.Start();
	CHECK(Play.Host.Voice == 137);
	CHECK(Play.Camera.Zoom == 1.25f);
	CHECK(Play.Screen.Colour() == std::array<uint8, 4>{1, 2, 3, 255});
	// Places go round the area, near to what is seen.
	CHECK(Play.Gwendlyn.Place == std::array<float, 2>{900.0f, -30.0f});
	CHECK(Play.Gwendlyn.Side == -1.0f);
	CHECK(Play.Gwendlyn.Layer == 0x26);
	CHECK(Play.Gwendlyn.bFloats);
	CHECK(Play.Gwendlyn.bHidden);
	CHECK(Play.Gwendlyn.bUnlit);
	CHECK_FALSE(Play.Gwendlyn.bNoShadow);
	CHECK(Play.Gwendlyn.Tint()[1] == 51.0f * 0.003921569f);
	CHECK(Play.Drama->TrackActor(0) == &Play.Gwendlyn);
	CHECK(Play.Drama->TrackActor(3) == nullptr);

	Play.Frame(5);
	CHECK(Play.Drama->Clock() == 0);
	CHECK(Play.Host.Resumed == 0);
	Play.Host.bPreparing = false;
	Play.Frame();
	CHECK(Play.Drama->Clock() == 1);
	CHECK(Play.Host.Resumed == 1);
}

TEST_CASE("A scene's end puts right whatever it did", "[Presentation][ClassicDrama]")
{
	FScenePlay Play;
	const uint8 Layer = Play.Gwendlyn.Layer;
	Play.Page.Length = 20;
	FSceneKey Pale = KeyAt(0, ESceneKeyKind::Fade);
	Pale.Integers[0] = std::bit_cast<int32>(0.25f);
	FSceneKey Forward = KeyAt(1, ESceneKeyKind::Animate);
	Forward.Options = 0x10;
	Forward.Animation = "a3";
	FSceneKey Light = KeyAt(2, ESceneKeyKind::Effect, 500);
	Play.Page.Tracks[FScenePlay::GwendlynTrack].Keys = {Pale, Forward, Light};
	FSceneKey Shake = CommandAt(0, "SHAKE", 500);
	Shake.Integers = {std::bit_cast<int32>(8.0f), std::bit_cast<int32>(8.0f), std::bit_cast<int32>(4.0f), std::bit_cast<int32>(1.0f)};
	FSceneKey Dim = CommandAt(1, "SPOTLIGHT2", 500);
	Play.Page.Tracks[FScenePlay::EffectsTrack].Keys = {Shake, Dim};
	Play.Start();
	Play.PlayTo(10);
	CHECK(Play.Gwendlyn.Layer == Play.Fixture.World.GroundLayer + 6);
	CHECK(Play.Gwendlyn.Animation() == 3);
	CHECK(Play.Fixture.World.Effects.size() == 1);
	CHECK(Play.Camera.Shaken[1] != 0.0f);
	CHECK(Play.Fixture.World.View[1] == Play.Camera.Place[1] + Play.Camera.Shaken[1]);
	CHECK_FALSE(Play.Director.Spot.bHidden);
	CHECK(Play.Director.Spot.Place == Play.Gwendlyn.Place);
	CHECK(Play.Gwendlyn.Cover.bOn);

	Play.PlayTo(100);
	CHECK_FALSE(Play.Drama->IsPlaying());
	CHECK(Play.Drama->Clock() == 21);
	CHECK(Play.Gwendlyn.Layer == Layer);
	CHECK(Play.Gwendlyn.State() == FClassicActor::Idle);
	CHECK(Play.Gwendlyn.Story == nullptr);
	CHECK_FALSE(Play.Gwendlyn.Cover.bOn);
	CHECK(Play.Fixture.World.Effects.empty());
	CHECK(Play.Director.Spot.bHidden);
	CHECK(Play.Host.Stopped == 1);
	// Those left open as it began, and its own.
	CHECK(Play.Host.Closed == 2);
	Play.Fixture.Step();
	CHECK(Play.Camera.Shaken == std::array<float, 2>{});
}

TEST_CASE("Where nobody fights a press shows a line whole, and the next goes on to the one after it with its voice", "[Presentation][ClassicDrama]")
{
	FScenePlay Play;
	Play.Host.bPeaceful = true;
	Play.Page.Sound = 40;
	const auto Says = [](uint16 Start, int32 Message)
	{
		FSceneKey Key = KeyAt(Start, ESceneKeyKind::Balloon, 80);
		Key.Message = static_cast<int16>(Message);
		return Key;
	};
	FSceneKey Turns = KeyAt(120, ESceneKeyKind::Animate, 1);
	Turns.Animation = "a3";
	Play.Page.Tracks[FScenePlay::GwendlynTrack].Keys = {Says(1, 0), Turns, Says(200, 1)};
	// A command is no line: nobody is put on to one.
	Play.Page.Tracks[FScenePlay::EffectsTrack].Keys = {CommandAt(150, "BLUR_ON", 1)};
	Play.Start();
	Play.PlayTo(20);
	const auto Press = [&Play]
	{
		Play.Host.bPutsOn = true;
		Play.Frame();
		Play.Host.bPutsOn = false;
	};
	const uint32 Before = Play.Drama->Clock();
	Press();
	CHECK(Play.Drama->Clock() == Before + 1);
	CHECK(Play.Host.Stopped == 0);
	// All that lies between has been done, but nothing was seen of it.
	Press();
	CHECK(Play.Drama->Clock() == 200);
	CHECK(Play.Host.Stopped == 1);
	CHECK(Play.Host.Closed == 2);
	CHECK(Play.Gwendlyn.Animation() == 3);
	CHECK(Play.Host.Balloons.size() == 1);
	CHECK(Play.Host.VoicesFrom.empty());
	Play.Frame();
	CHECK(Play.Host.Balloons.size() == 2);
	CHECK(Play.Host.VoicesFrom == std::vector<std::pair<int32, uint32>>{{40, 3336}});
	REQUIRE(Play.Drama->IsPlaying());
	// After the last one it is over.
	Press();
	CHECK_FALSE(Play.Drama->IsPlaying());
}

TEST_CASE("A scene without one of its actors is over", "[Presentation][ClassicDrama]")
{
	FScenePlay Play;
	Play.Page.Tracks.emplace_back().Actor = "nobody";
	Play.Start();
	Play.Frame(2);
	CHECK_FALSE(Play.Drama->IsPlaying());
	CHECK(Play.Gwendlyn.Story == nullptr);
}

TEST_CASE("A key's end shows its next animation, or hides its actor when there is none of the name", "[Presentation][ClassicDrama]")
{
	FScenePlay Play;
	FSceneKey First = KeyAt(0, ESceneKeyKind::Animate, 10);
	First.Animation = "a2";
	First.NextAnimation = "a5";
	FSceneKey Second = KeyAt(20, ESceneKeyKind::Animate, 10);
	Second.Animation = "a6";
	Second.NextAnimation = "HIDE";
	FSceneKey Third = KeyAt(40, ESceneKeyKind::Balloon, 10);
	Third.Message = 12;
	FSceneKey Fourth = KeyAt(50, ESceneKeyKind::Hide);
	Play.Page.Tracks[FScenePlay::GwendlynTrack].Keys = {First, Second, Third, Fourth};
	Play.Start();
	Play.PlayTo(9);
	CHECK(Play.Gwendlyn.Animation() == 2);
	Play.PlayTo(10);
	CHECK(Play.Gwendlyn.Animation() == 5);
	Play.PlayTo(29);
	CHECK(Play.Gwendlyn.Animation() == 6);
	CHECK_FALSE(Play.Gwendlyn.bHidden);
	Play.PlayTo(30);
	CHECK(Play.Gwendlyn.bHidden);
	// Any key but a hiding one shows them again.
	Play.PlayTo(40);
	CHECK_FALSE(Play.Gwendlyn.bHidden);
	CHECK(Play.Host.Balloons == std::vector<std::pair<std::string, int32>>{{"gwendlyn_event02", 12}});
	Play.PlayTo(50);
	CHECK(Play.Gwendlyn.bHidden);
}

TEST_CASE("A scene's move runs up to its goal and slows down past it", "[Presentation][ClassicDrama]")
{
	FScenePlay Play;
	FSceneKey Move = KeyAt(0, ESceneKeyKind::Move, 20);
	Move.Values = {1200.0f, 0.0f, 0.0f, 0.0f};
	Move.Animation = "a7";
	Play.Page.Tracks[FScenePlay::GwendlynTrack].Keys = {Move};
	Play.Start();
	// The speed comes a quarter nearer to ten a step: 2.5, 4.375, 5.78125.
	Play.PlayTo(0);
	CHECK(Play.Gwendlyn.Place[0] == 1002.5f);
	Play.Frame();
	CHECK(Play.Gwendlyn.Place[0] == 1006.875f);
	Play.Frame();
	CHECK(Play.Gwendlyn.Place[0] == 1012.65625f);
	CHECK(Play.Gwendlyn.Animation() == 7);
	Play.PlayTo(80);
	const float There = Play.Gwendlyn.Place[0];
	CHECK(1200.0f < There);
	CHECK(There < 1245.0f);
	Play.PlayTo(90);
	CHECK(Play.Gwendlyn.Place[0] == There);
}

TEST_CASE("A scene's walk comes to stand on its goal the short way round", "[Presentation][ClassicDrama]")
{
	FScenePlay Play;
	FSceneKey Walk = KeyAt(0, ESceneKeyKind::Approach, 30);
	Walk.Values = {4700.0f, 0.0f, 0.0f, 0.0f};
	Walk.Integers = {6, 6, 0, 0};
	Walk.Fields = 0x1000;
	Walk.Options = 1;
	Play.Page.Tracks[FScenePlay::GwendlynTrack].Keys = {Walk};
	Play.Start();
	Play.PlayTo(20);
	CHECK(Play.Gwendlyn.Side == -1.0f);
	CHECK(Play.Gwendlyn.Place[0] < 1000.0f);
	Play.PlayTo(150);
	CHECK(Play.Gwendlyn.Place[0] == 700.0f);
	CHECK(Play.Gwendlyn.Speed == std::array<float, 2>{});
}

TEST_CASE("A command ends a move, and one the actor has not does nothing else", "[Presentation][ClassicDrama]")
{
	FScenePlay Play;
	FSceneKey Move = KeyAt(0, ESceneKeyKind::Move, 100);
	Move.Values = {1500.0f, 0.0f, 0.0f, 0.0f};
	Play.Page.Tracks[FScenePlay::GwendlynTrack].Keys = {Move, CommandAt(20, "NO_SUCH")};
	Play.Start();
	Play.PlayTo(20);
	const float There = Play.Gwendlyn.Place[0];
	CHECK(1000.0f < There);
	CHECK(Play.Gwendlyn.State() == FClassicActor::InScene);
	Play.Frame(10);
	CHECK(Play.Gwendlyn.Place[0] == There);
}

TEST_CASE("An effect's key lets one go that stays with its actor for its time", "[Presentation][ClassicDrama]")
{
	FScenePlay Play;
	FSceneKey Effect = KeyAt(0, ESceneKeyKind::Effect, 10);
	Effect.Integers = {6, 90, 0, 0};
	Effect.Options = 1;
	Effect.Flags = 1;
	Effect.Values = {0.0f, 0.0f, 20.0f, -60.0f};
	FSceneKey Unknown = KeyAt(1, ESceneKeyKind::Effect, 10);
	Unknown.Integers[0] = 21;
	FSceneKey Away = KeyAt(5, ESceneKeyKind::Place);
	Away.Values = {1400.0f, -10.0f, 0.0f, 0.0f};
	Play.Page.Tracks[FScenePlay::GwendlynTrack].Keys = {Effect, Unknown, Away};
	Play.Start();
	Play.PlayTo(1);
	REQUIRE(Play.Fixture.World.Effects.size() == 1);
	const FClassicEffect& Made = Play.Fixture.World.Effects.front();
	CHECK(Made.Picture.Sprite.Animation == 0x47);
	CHECK(Made.bMirrored);
	CHECK(Made.Turn == Catch::Approx(-1.5707963f));
	Play.PlayTo(6);
	CHECK(Made.Place == std::array<float, 2>{Play.Gwendlyn.Place[0] + 20.0f, Play.Gwendlyn.Place[1] - 60.0f});
	CHECK(1300.0f < Made.Place[0]);
	Play.PlayTo(14);
	CHECK(Play.Fixture.World.Effects.empty());
}

TEST_CASE("The scene's own effects take their numbers from their keys", "[Presentation][ClassicDrama]")
{
	FScenePlay Play;
	FSceneKey Fade = CommandAt(0, "FADE", 0);
	Fade.Integers = {255, 0, 10, 128};
	FSceneKey Behind = CommandAt(1, "FADE2", 10);
	Behind.Integers = {0, 0, 0, 64};
	FSceneKey Cross = CommandAt(2, "CROSSFADE", 4);
	FSceneKey Wave = CommandAt(10, "SHOCKWAVE", 4);
	Wave.Integers = {128, std::bit_cast<int32>(2.0f), 0, 0};
	FSceneKey Music = CommandAt(19, "BGM");
	Music.Integers = {45, 1, 0, 0};
	Play.Page.Tracks[FScenePlay::EffectsTrack].Keys = {Fade, Behind, Cross, Wave, Music, CommandAt(20, "BGM_CONTINUE"),
		CommandAt(21, "STAFF_ROLL_EXIT", 90)};
	Play.Start();
	Play.PlayTo(0);
	Play.Frame();
	CHECK(Play.Screen.Colour() == std::array<uint8, 4>{255, 0, 10, 255});

	// What is seen is kept first, then lies over all and pales away.
	Play.Frame(2);
	REQUIRE(Play.Director.WantsPicture());
	CHECK(Play.Director.KeptOpacity() == 0);
	Play.Director.PictureKept();
	std::vector<int32> Kept;
	for (int32 Step = 0; Step < 5; ++Step)
	{
		Play.Frame();
		Kept.push_back(Play.Director.KeptOpacity());
	}
	CHECK(Kept == std::vector<int32>{192, 128, 64, 0, 0});
	CHECK_FALSE(Play.Director.WantsPicture());

	Play.PlayTo(10);
	std::vector<int32> Waves;
	std::vector<float> Sizes;
	for (int32 Step = 0; Step < 4; ++Step)
	{
		Play.Frame();
		Waves.push_back(Play.Director.WaveOpacity());
		Sizes.push_back(Play.Director.WaveScale());
	}
	// A command's end begins the step anew, so the first is two of its steps.
	CHECK(Waves == std::vector<int32>{127, 63, 0, 0});
	CHECK(Sizes == std::vector<float>{1.5f, 1.75f, 2.0f, 2.0f});
	CHECK(Play.Director.Behind.Colour()[3] == 127);
	Play.PlayTo(30);
	CHECK(Play.Host.Musics == std::vector<std::pair<int32, bool>>{{45, true}});
	CHECK(Play.Host.Music == 1);
	CHECK(Play.Host.Roll == 90);
}

TEST_CASE("A fast camera leaves what it saw behind it", "[Presentation][ClassicDrama]")
{
	FScenePlay Play;
	FSceneKey Blur = CommandAt(0, "BLUR_ON");
	Blur.Integers = {10, 50, 0, 0};
	Play.Page.Tracks[FScenePlay::EffectsTrack].Keys = {Blur, CommandAt(20, "BLUR_OFF")};
	FSceneKey Move = CommandAt(5, "MOVE", 9);
	Move.Values = {1300.0f, -100.0f, 0.0f, 0.0f};
	Play.Page.Tracks[FScenePlay::CameraTrack].Keys = {Move};
	Play.Start();
	Play.PlayTo(0);
	Play.Frame();
	REQUIRE(Play.Director.WantsPicture());
	Play.Director.PictureKept();
	Play.Frame();
	// Standing still it is there and not seen; at thirty a step it is halfway to its deepest.
	CHECK(Play.Director.WantsPicture());
	CHECK(Play.Director.KeptOpacity() == 0);
	Play.PlayTo(8);
	CHECK(Play.Director.KeptOpacity() == 32);
	Play.PlayTo(22);
	Play.Director.PictureKept();
	Play.Frame();
	CHECK_FALSE(Play.Director.WantsPicture());
	CHECK(Play.Director.KeptOpacity() == 0);
}

TEST_CASE("Phozons are let go so many a step, and are drawn to one who takes them", "[Presentation][ClassicDrama]")
{
	FScenePlay Play;
	FSceneKey Phozons = CommandAt(0, "PHOZON");
	Phozons.Integers = {7, 40, 20, 3};
	Phozons.Values = {1050.0f, -60.0f, 0.0f, 0.0f};
	Play.Page.Tracks[FScenePlay::EffectsTrack].Keys = {Phozons};
	Play.Start();
	Play.PlayTo(0);
	const auto Motes = [&Play]
	{
		return std::ranges::count_if(Play.Fixture.World.Actors(), [](const auto& Actor) { return Actor->Mote.has_value(); });
	};
	std::vector<std::ptrdiff_t> Counts;
	for (int32 Step = 0; Step < 4; ++Step)
	{
		Play.Frame();
		Counts.push_back(Motes());
	}
	CHECK(Counts == std::vector<std::ptrdiff_t>{3, 6, 7, 7});
	// With no one to take them they wander.
	Play.Frame(300);
	CHECK(Motes() == 7);
	Play.Gwendlyn.bDrawsPhozons = true;
	Play.Frame(400);
	CHECK(Motes() == 0);
}

TEST_CASE("The light on one of a scene's goes as it came", "[Presentation][ClassicDrama]")
{
	FScenePlay Play;
	FSceneKey Spot = CommandAt(0, "SPOTLIGHT", 200);
	Spot.Integers = {0, 20, 1, 0};
	Play.Page.Tracks[FScenePlay::EffectsTrack].Keys = {Spot};
	Play.Start();
	Play.PlayTo(0);
	Play.Frame(45);
	CHECK(Play.Director.Spot.bHidden);
	CHECK(Play.Gwendlyn.Tint()[0] == Catch::Approx(0.588235319f));
	Play.Frame(25);
	CHECK_FALSE(Play.Director.Spot.bHidden);
	CHECK(Play.Director.Spot.Animation() == 0x18);
	CHECK(Play.Director.Spot.Place == Play.Gwendlyn.Place);
	Play.Frame(60);
	CHECK(Play.Gwendlyn.Cover.Left == 230.0f);
	CHECK(Play.Gwendlyn.Tint()[0] == 1.0f);
	Play.Frame(200);
	CHECK(Play.Director.Spot.bHidden);
	CHECK_FALSE(Play.Gwendlyn.Cover.bOn);
	CHECK(Play.Gwendlyn.Tint()[0] == 1.0f);
}
