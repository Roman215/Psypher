#include "Games/SceneResources.h"
#include "Games/RefinedSpriteResource.h"
#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Interface/MenuSounds.h"
#include "Sound/SoundNumbers.h"
#include "Sound/TrophyChime.h"
#include "Support/RoundWalk.h"

#include <cmath>
#include <set>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	constexpr int32 Elrit = 2;
	/** That round's music on the way and in a battle; the victory's. */
	constexpr int32 OnTheWay = 0x2C, InBattle = 0x08, Victory = 0x11;
	constexpr float FramesASecond = 59.94f;

	const FRefinedStageSound& SoundOf(const FRoundWalk& Walk)
	{
		REQUIRE(Walk.Scene->StageSound() != nullptr);
		return *Walk.Scene->StageSound();
	}

	float PeakOf(std::span<const float> Mixture)
	{
		float Peak = 0.0f;
		for (const float Each : Mixture)
		{
			REQUIRE(std::isfinite(Each));
			Peak = std::max(Peak, std::abs(Each));
		}
		return Peak;
	}

	/** The stage listened to a frame at a time: the cues of the effects begun since the last asking. */
	class FListener
	{
	public:
		explicit FListener(FRoundWalk& InWalk) : Walk(InWalk) { Listen(); }

		void Run(int32 Frames, std::initializer_list<ELogicalInput> Inputs = {})
		{
			for (int32 Tick = 0; Tick < Frames; ++Tick)
			{
				Walk.Run(1, Inputs);
				Listen();
			}
		}
		bool Until(const std::function<bool()>& Come, int32 Most, std::initializer_list<ELogicalInput> Inputs = {})
		{
			for (int32 Tick = 0; Tick < Most && !Come(); ++Tick)
			{
				Run(1, Inputs);
			}
			return Come();
		}
		/** A press and what it has led to a few frames on. */
		std::multiset<int32> After(ELogicalInput Press, int32 Frames = 4)
		{
			Cues.clear();
			Run(1, {Press});
			Run(Frames);
			return std::exchange(Cues, {});
		}
		std::multiset<int32> Take() { return std::exchange(Cues, {}); }

	private:
		void Listen()
		{
			const FSoundEffects& Effects = SoundOf(Walk).Manager().Effects();
			for (const uint8 Index : Effects.PlayingSlots())
			{
				const FSoundEffects::FSlot& Slot = Effects.Slot(Index);
				if (Known.insert(Slot.Handle).second)
				{
					Cues.insert(Slot.Cue);
				}
			}
		}

		FRoundWalk& Walk;
		std::set<uint32> Known;
		std::multiset<int32> Cues;
	};

	int32 CueOf(int32 Number) { return SoundNumbers::RefinedCue(Number, -1, -1, 0, -1); }
}

TEST_CASE("The music of a round goes on from stage to stage, and gives way to a battle's", "[Games][Sound][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE03", {}, 0, true);
	const FRefinedSound& Sound = SoundOf(Walk).Owner();

	// It begins a moment after she comes in. A step mixes its length in frames, on average.
	std::size_t Mixed = 0;
	float Peak = 0.0f;
	constexpr int32 Frames = 300;
	for (int32 Tick = 0; Tick < Frames; ++Tick)
	{
		Walk.Run(1);
		CHECK((Sound.MusicCue() == OnTheWay) == (11 <= Tick));
		Mixed += Walk.Scene->Mixed().size() / 2;
		Peak = std::max(Peak, PeakOf(Walk.Scene->Mixed()));
	}
	CHECK(std::abs(static_cast<float>(Mixed) - static_cast<float>(Frames * FRefinedStageScene::MixRate) / FramesASecond) <= 64.0f);
	CHECK(0.02f < Peak);
	CHECK(Peak < 2.0f);

	// Into a battle: its own from the start.
	const uint32 Left = Sound.MusicTime();
	CHECK(4000 < Left);
	const FStageExit& ToBattle = Walk.Exit("PORTAL00");
	REQUIRE(Walk.GoOut(ToBattle));
	REQUIRE(Walk.Label() == "MAPSTAGE08");
	Walk.Run(30);
	CHECK(Sound.MusicCue() == InBattle);
	CHECK(Sound.MusicTime() < 1000);

	Walk.Win();
	REQUIRE(Walk.Until([&] { return Sound.MusicCue() == Victory; }, 600));
	REQUIRE(Walk.CloseResults());
	REQUIRE(Walk.Until([&] { return !Walk.Scene->Objects()->Arrangement()->State().HoldsDoors(); }, 600));
	Walk.Run(300);

	// Back on the way, its music goes on from where the battle cut into it.
	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL00")));
	REQUIRE(Walk.Label() == "MAPSTAGE03");
	REQUIRE(Walk.Until([&] { return Sound.MusicCue() == OnTheWay && Sound.MusicTime() != 0; }, 60));
	CHECK(Left <= Sound.MusicTime());

	// The battle won, its stage has the round's own too: it plays on through the door, unbroken.
	const FSoundEffects& Effects = SoundOf(Walk).Manager().Effects();
	const uint32 Before = Sound.MusicTime();
	const int32 From = Effects.Frame();
	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL00")));
	REQUIRE(Walk.Label() == "MAPSTAGE08");
	Walk.Run(60);
	CHECK(Sound.MusicCue() == OnTheWay);
	const float Passed = static_cast<float>(Effects.Frame() - From) * 1000.0f / FramesASecond;
	CHECK(std::abs(static_cast<float>(Sound.MusicTime() - Before) - Passed) <= 50.0f);
}

TEST_CASE("The music of the style chosen plays at once, Classic's unbroken from the way into a battle", "[Games][Sound][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE03", {}, 0, true);
	const FRefinedSound& Sound = SoundOf(Walk).Owner();
	const auto Take = [&Walk](EStyle Style)
	{
		Walk.Scene->Objects()->Settings().Options.Port.CustomMusic = Style;
		Walk.Scene->Objects()->Settings().Options.Port.Style = EStylePreset::Custom;
		Walk.Run(1);
	};
	Walk.Run(200);
	REQUIRE(Sound.MusicCue() == OnTheWay);
	const uint32 Left = Sound.MusicTime();
	Take(EStyle::Classic);
	CHECK(Sound.MusicCue() == InBattle);
	Walk.Run(100);
	// Back to Refined's, which goes on from where it was.
	Take(EStyle::Refined);
	CHECK(Sound.MusicCue() == OnTheWay);
	Walk.Run(30);
	CHECK(Left <= Sound.MusicTime());
	CHECK(Sound.MusicTime() < Left + 1500);

	Take(EStyle::Classic);
	Walk.Run(200);
	const uint32 Before = Sound.MusicTime();
	CHECK(2000 < Before);
	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL00")));
	REQUIRE(Walk.Label() == "MAPSTAGE08");
	Walk.Run(30);
	CHECK(Sound.MusicCue() == InBattle);
	CHECK(Before < Sound.MusicTime());
	Walk.Win();
	REQUIRE(Walk.Until([&] { return Sound.MusicCue() == Victory; }, 600));
	REQUIRE(Walk.CloseResults());
	REQUIRE(Walk.Until([&] { return !Walk.Scene->Objects()->Arrangement()->State().HoldsDoors(); }, 600));
	Take(EStyle::Refined);
	CHECK(Sound.MusicCue() == Victory);
	Take(EStyle::Classic);
	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL00")));
	REQUIRE(Walk.Until([&] { return Sound.MusicCue() == InBattle; }, 60));
	Walk.Run(10);
	CHECK(Sound.MusicTime() < 1000);
}

TEST_CASE("A trophy is heard without the PS3's files as well", "[Games][Sound][Trophies][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE03", {}, 0, true);
	Walk.Scene->Objects()->Settings().Options.Music = 0;
	Walk.Scene->Objects()->Settings().Options.Effects = FGameOptions::Loudest;
	Walk.Run(60);
	Walk.Scene->TellTrophy(3);
	Walk.Run(1);
	// The bell is what is heard over the stage, from the notice's first frame to the bell's end.
	const std::shared_ptr<const PlayStation3::FSystemSound> Chime = PlainTrophyChime();
	CHECK(Chime->Rate == FRefinedStageSound::MixRate);
	CHECK(PeakOf(Chime->Samples) == Catch::Approx(0.5f).margin(0.01f));
	CHECK(std::abs(Chime->Samples.back()) < 0.001f);
	double Alike = 0.0, Own = 0.0;
	for (std::size_t At = 0; At < Chime->Samples.size();)
	{
		Walk.Run(1);
		const std::span<const float> Mixed = SoundOf(Walk).Mixed();
		for (std::size_t Frame = 0; Frame < Mixed.size() / 2 && At < Chime->Samples.size(); ++Frame, ++At)
		{
			Alike += static_cast<double>(Mixed[Frame * 2]) * static_cast<double>(Chime->Samples[At]);
			Own += static_cast<double>(Chime->Samples[At]) * static_cast<double>(Chime->Samples[At]);
		}
	}
	CHECK(Alike / Own == Catch::Approx(1.0).margin(0.1));
}

TEST_CASE("The music plays on through her death and the stage begun again", "[Games][Sound][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE09", {}, 0, true);
	const FRefinedSound& Sound = SoundOf(Walk).Owner();
	Walk.Run(400);
	REQUIRE(Sound.MusicCue() == OnTheWay);
	const uint32 Before = Sound.MusicTime();
	const FSoundEffects& Effects = SoundOf(Walk).Manager().Effects();
	const int32 From = Effects.Frame();

	constexpr int32 Blow = 1;
	Walk.Player().TakeStatusHurt(Walk.Player().MostHitPoints(), Blow);
	REQUIRE(Walk.Until([&] { return Walk.Screens().Fade.Opacity() == 0xFF; }, 1200));
	CHECK(Sound.MusicCue() == OnTheWay);
	REQUIRE(Walk.Until([&] { return Walk.Player().HitPoints != 0; }, 10));
	Walk.Run(60);
	CHECK(Sound.MusicCue() == OnTheWay);
	const float Passed = static_cast<float>(Effects.Frame() - From) * 1000.0f / FramesASecond;
	CHECK(std::abs(static_cast<float>(Sound.MusicTime() - Before) - Passed) <= 50.0f);
}

TEST_CASE("Her blows, her ring and what it refuses are heard", "[Games][Sound][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE09", {}, 0, true);
	constexpr int32 PowerStone = 252, Seed = 244, Mandragora = 246;
	FRefinedPlayer& Player = Walk.Player();
	for (const int32 Item : {PowerStone, Seed, Mandragora})
	{
		REQUIRE(0 <= Player.StoreItem(Item, 1));
	}
	FListener Heard(Walk);
	Heard.Run(90);
	Heard.Take();

	// Standing still she makes no sound of her own; running and striking she does.
	const FSpriteAnimationSet* Hers = Player.Sprite().Set;
	REQUIRE(Hers->Sounds != nullptr);
	Heard.Run(60);
	const std::multiset<int32> Still = Heard.Take();
	Heard.Run(60, {ELogicalInput::Right});
	const std::multiset<int32> Running = Heard.Take();
	CHECK(Still.size() < Running.size());
	Heard.Run(30);
	Heard.Take();
	Heard.Run(1, {ELogicalInput::Square, ELogicalInput::Guard, ELogicalInput::Tap});
	Heard.Run(20);
	CHECK_FALSE(Heard.Take().empty());

	// The ring asked for, opened, turned, and shut again.
	const FStageScreens& Screens = Walk.Screens();
	Heard.Run(90);
	Heard.Take();
	Heard.Run(1, {ELogicalInput::Triangle});
	REQUIRE(Heard.Until([&] { return Screens.Menu.Running(); }, 120));
	Heard.Run(5);
	std::multiset<int32> Opened = Heard.Take();
	CHECK(Opened.count(CueOf(MenuSound::Decided)) == 1);
	CHECK(Opened.count(CueOf(MenuSound::RingChanges)) == 1);
	CHECK(Heard.After(ELogicalInput::MenuNext, 20).count(CueOf(MenuSound::RingChanges)) == 1);
	REQUIRE(Heard.Until([&] { return Player.Inventory.RecordAt(Screens.Menu.View().FrontPlace())->Item == PowerStone; }, 200,
		{ELogicalInput::MenuNext}));
	Heard.Run(20);
	Heard.Take();
	// Nothing is mixed or planted with an accessory, and its place among one is turned to itself.
	CHECK(Heard.After(ELogicalInput::MenuTriangle).empty());
	REQUIRE(Heard.Until([&] { return Player.Inventory.RecordAt(Screens.Menu.View().FrontPlace())->Item != PowerStone; }, 200,
		{ELogicalInput::MenuNext}));
	Heard.Run(20);
	Heard.Take();
	CHECK(Heard.After(ELogicalInput::MenuRight, 20).count(CueOf(MenuSound::RingTurns)) == 1);
	const std::multiset<int32> Left = Heard.After(ELogicalInput::MenuCancel);
	CHECK(Left.count(CueOf(MenuSound::Cancelled)) == 1);
	REQUIRE(Heard.Until([&] { return Screens.Menu.Closed(); }, 120));
}

TEST_CASE("The fewer her hit points, the sooner the alarm sounds again", "[Games][Sound][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE00", {}, 1, true);
	FRefinedPlayer& Player = Walk.Player();
	FListener Heard(Walk);
	Heard.Run(90);
	const auto Alarms = [&](int32 Points)
	{
		Player.HitPoints = Points;
		Heard.Take();
		Heard.Run(240);
		REQUIRE(Player.HitPoints == Points);
		return Heard.Take().count(CueOf(MenuSound::FewHitPoints));
	};
	const int32 Most = Player.MostHitPoints();
	CHECK(Alarms(Most) == 0);
	CHECK(Alarms(Most * 3 / 10 + 1) == 0);
	CHECK(Alarms(Most * 3 / 10) == 2);
	CHECK(Alarms(Most / 10) == 4);
}

TEST_CASE("A stage plays the same whether it is heard or not", "[Games][Sound][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Heard = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE08", "PORTAL00", 0, true);
	FRoundWalk Unheard = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Elrit, "MAPSTAGE08", "PORTAL00");
	CHECK(Unheard.Scene->Mixed().empty());
	for (int32 Tick = 0; Tick < 900; ++Tick)
	{
		const std::initializer_list<ELogicalInput> Strikes{ELogicalInput::Square, ELogicalInput::Guard, ELogicalInput::Tap},
			Goes{Tick % 240 < 120 ? ELogicalInput::Right : ELogicalInput::Left};
		for (FRoundWalk* Walk : {&Heard, &Unheard})
		{
			Walk->Player().HitPoints = std::max(Walk->Player().HitPoints, 100);
			Walk->Run(1, Tick % 40 < 3 ? Strikes : Goes);
		}
		const auto &One = Heard.Objects().Objects(), &Other = Unheard.Objects().Objects();
		REQUIRE(One.size() == Other.size());
		for (std::size_t Index = 0; Index < One.size(); ++Index)
		{
			INFO("frame " << Tick << ", object " << Index << " of type " << One[Index]->ObjectType);
			REQUIRE(One[Index]->Body.Motion.Position == Other[Index]->Body.Motion.Position);
			REQUIRE(One[Index]->HitPoints == Other[Index]->HitPoints);
		}
	}
	CHECK(Heard.Objects().Random().Next() == Unheard.Objects().Random().Next());
}

TEST_CASE("Characters that share an animation file keep their own pictures and sounds", "[Games][Sound][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	FSceneAnimations Animations;
	FCharacterFields Chara;
	Chara.ObjType = 78;
	std::set<const FSpriteAnimationSet*> Sets;
	std::set<const FSoundTimeline*> Timelines;
	constexpr int32 Looks = 3;
	for (int32 Look = 0; Look < Looks; ++Look)
	{
		Chara.VariType = Look;
		const FRefinedActorAssets* Assets = RefinedActorAssets(Chara);
		REQUIRE(Assets);
		const auto Set = Animations.Load(*Files, *Assets);
		REQUIRE(Set);
		REQUIRE((*Set)->Sounds != nullptr);
		Sets.insert(*Set);
		Timelines.insert((*Set)->Sounds.get());
		// Asked for again, it is the same.
		const auto Again = Animations.Load(*Files, *Assets);
		REQUIRE(Again);
		CHECK(*Again == *Set);
	}
	CHECK(Sets.size() == static_cast<std::size_t>(Looks));
	CHECK(Timelines.size() == static_cast<std::size_t>(Looks));
	CHECK(Animations.Sets().size() == static_cast<std::size_t>(Looks));
}
