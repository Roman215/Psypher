#include "Sound/SpriteSounds.h"

#include "Formats/Cri/SoundConfiguration.h"
#include "Games/RefinedSpriteResource.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/RefinedStagePause.h"
#include "Sound/Cri/AtomExCueSheet.h"
#include "Sound/Cri/AtomExLibrary.h"
#include "Sound/Cri/AtomRack.h"
#include "Sound/SoundManager.h"
#include "Support/Outcome.h"
#include "Support/SoundBanks.h"
#include "Support/SoundEffectState.h"

using namespace Psypher;
using namespace Psypher::Cri;
using namespace Psypher::Tests;

namespace
{
	constexpr Simulation::FMatrix44 Clip{{{{1.0f/512,1.0f/4096,0,0},{0,-1.0f/256,0,0},{0,0,1,0},{-0.25f,0.125f,0,1}}}};

	void Record(FOutcome& Out, const FSpriteSound& Sound)
	{
		Out.U32(Sound.Handle);
		Out.U32(Sound.Cue);
		Out.U16(Sound.Animation);
		Out.U16(static_cast<uint32>(Sound.Loop) | (Sound.EndsWithAnimation << 1) | (Sound.Unplaced << 2));
		Out.U16(Sound.OffsetX);
		Out.U16(Sound.OffsetY);
	}

	class FEffectStage final : public ITaskDispatch
	{
	public:
		FEffectStage(FSpriteSounds& InSounds, Simulation::FSprite& InSprite, const FSoundTimeline& InTimeline)
			: Sounds(InSounds), Sprite(InSprite), Timeline(InTimeline) {}

		FTaskTree Tree;
		FStagePauseBranches Branches{Tree.Create(Tree.Root()), Tree.Create(Tree.Root()), Tree.Create(Tree.Root())};
		FTaskId Child = Tree.Create(Branches.Effects), Timer = Tree.Create(Tree.Root());
		FRefinedStagePause Pause;
		FSpriteSoundFrame Frame;

		void OnTaskEvent(FTaskTree&, FTaskId Task, ETaskEvent Event) override
		{
			if (Task == Tree.Root() && Event == ETaskEvent::First)
			{
				Pause.Apply(Tree, Branches, {}, FStagePausePlayer{92,true,false}, [&](FTaskId Id) {
					REQUIRE(Id == Child);
					return &Sounds;
				});
			}
			if (Task == Child && Event == ETaskEvent::Logic) { Sounds.Step(Sprite, nullptr, &Timeline, Frame); }
			if (Task == Timer && Event == ETaskEvent::Logic) { Pause.Tick(); }
		}
	private:
		FSpriteSounds& Sounds;
		Simulation::FSprite& Sprite;
		const FSoundTimeline& Timeline;
	};

	std::string SoundTrace(EReleaseId Id, bool Egg)
	{
		PSYPHER_REQUIRE_RELEASE(Release, Id);
		auto Files = FGameFiles::Open(Release, ELanguage::English);
		REQUIRE(Files);
		const auto Read = [&](const std::string& Path) {
			auto Bytes = Files->Read(Path);
			REQUIRE(Bytes);
			return std::move(*Bytes);
		};
		auto Configuration = FSoundConfiguration::Parse(Read("Sound/os_sound.acf"));
		REQUIRE(Configuration);
		auto Bank = OpenTestBank(Release, "all_re");
		REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
		const std::string Name = Egg ? "LeavanthanEgg" : "Gwendlyn";
		auto Resource = LoadRefinedSprite(*Files, "Character/REHD_" + Name + ".mbs");
		REQUIRE(Resource);
		REQUIRE(Resource->Sounds);
		FAtomRack Rack(AtomSpeakers, 48000, 8);
		FAtomExLibrary Library(Rack, *Configuration, "FX_NONE");
		FAtomExCueSheet Sheet(Bank.Sheet, Bank.Stream);
		FSoundManager Manager(Library);
		Manager.Step();
		Library.Run(864, [](uint32, std::span<float* const>) {});
		Manager.RegisterSheet(Sheet);
		Simulation::FSprite Sprite;
		Sprite.Set = &*Resource;
		Sprite.Flags = Simulation::SpriteFlags::Playing;
		FSpriteSounds Sounds(Manager);
		FEffectStage Stage(Sounds, Sprite, *Resource->Sounds);
		Stage.Frame.Clip = &Clip;
		Stage.Frame.PlaceSounds = true;
		if (Egg) { Stage.Frame.Owner = {ESpriteSoundOwner::LeavanthanEgg, 0, 0, 0}; }
		FOutcome Out;
		bool Heard = false;
		for (int Tick = 0; Tick < 44; ++Tick)
		{
			int Animation = -1;
			if (Egg)
			{
				switch (Tick) { case 0: case 25: Animation = 26; break; case 15: Animation = 31; break; case 39: Animation = 17; break; }
			}
			else
			{
				switch (Tick) { case 0: Animation = 17; break; case 14: Animation = 12; break; case 28: Animation = 25; break; case 33: Animation = 59; break; }
			}
			if (Animation >= 0) { REQUIRE(Sprite.SetAnimation(Animation, 0, nullptr)); }
			Sprite.Speed = Tick%5 == 0 ? 500 : 2750;
			Sprite.Matrix.Rows[3] = {Tick*6.25f - 125, 36.5f - Tick*0.75f, 0, 1};
			Sprite.Colours[0].A = 7 <= Tick && Tick < 12 ? 0 : 255;
			Stage.Frame.DisableStarts = Tick == 38;
			Stage.Frame.SkipTimeline = Tick == 34;
			Stage.Frame.Owner.EnglishVoices = Tick >= 22;
			Stage.Frame.Owner.EggState = 12 <= Tick && Tick < 30 ? 1 : 0;
			if (Tick == 9) { Sounds.AllowHiddenSoundOnce(); }
			if (Tick == 18) { Stage.Pause.RequestHitStop(3, 0); }
			Stage.Tree.Update(Stage);
			Out.U8(Tick);
			Out.U32(static_cast<uint32>(Sounds.Sounds().size()));
			for (const auto& Sound : Sounds.Sounds()) { Record(Out, Sound); }
			Manager.Step();
			Library.Run(864, [&](uint32 Frames, std::span<float* const> Speakers) {
				Out.U32(Frames);
				for (const float* Speaker : Speakers)
				{
					for (uint32 I = 0; I < Frames; ++I)
					{
						Heard |= Speaker[I] != 0.0f;
						Out.U32(Simulation::FloatBits(Speaker[I]));
					}
				}
			});
		}
		REQUIRE(Heard);
		return Out.Digest();
	}
}

TEST_CASE("Refined sounding sprites follow animation, visibility and stage pauses into the mixer", "[Sound][SpriteSounds][GameData]")
{
	for (auto Release : {EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe})
	{
		CAPTURE(Release);
		// The original's handles and eight output channels at each server call.
		CHECK(SoundTrace(Release, false) == "9c2ca64a29f2ad4b");
		CHECK(SoundTrace(Release, true) == "1b8c53ce079b6bbb");
	}
}

TEST_CASE("A sprite retains matching loops, stops the first matching cue and releases its bound sounds", "[Sound][SpriteSounds][GameData]")
{
	const auto Release = RequireSoundRelease();
	auto Files = FGameFiles::Open(Release, ELanguage::English);
	REQUIRE(Files);
	auto Bytes = Files->Read("Sound/os_sound.acf");
	REQUIRE(Bytes);
	auto Configuration = FSoundConfiguration::Parse(*Bytes);
	REQUIRE(Configuration);
	auto Bank = OpenTestBank(Release, "all_re");
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Resource = LoadRefinedSprite(*Files, "Character/REHD_Gwendlyn.mbs");
	REQUIRE(Resource);
	FAtomRack Rack(AtomSpeakers, 48000, 8);
	FAtomExLibrary Library(Rack, *Configuration, "FX_NONE");
	FAtomExCueSheet Sheet(Bank.Sheet, Bank.Stream);
	FSoundManager Manager(Library);
	const auto Serve = [&] {
		Manager.Step();
		Library.Run(864, [](uint32, std::span<float* const>) {});
	};
	Serve();
	Manager.RegisterSheet(Sheet);
	FSoundTimeline Timeline;
	Timeline.Animations = {{{0, {{0,0,0,1000,2,-90,30},{0,0,80,100508,0,0,0},{0,0,150,100508,1,8,-12},
		{2,1,0,100508,0,0,0},{3,3,0,1015,0,0,0},{4,0,60,1015,4,12,19},{6,1,0,1000,0,0,0}}}},
		{{0, {{0,0,127,1000,0,0,0},{1,0,85,1015,0,1,2}}}}};
	Simulation::FSprite Sprite;
	Sprite.Set = &*Resource;
	FSpriteSoundFrame Frame;
	Frame.Clip = &Clip;
	Frame.PlaceSounds = Frame.Undamped = true;
	FOutcome Out;
	{
		FSpriteSounds Sounds(Manager);
		struct FSeek { int16 Animation; float Before, After; };
		constexpr FSeek Seeks[] = {{0,0,1},{0,0,1},{0,1,3},{0,3,5},{1,0,1},{1,1,2},{1,2,3},{1,3,4},
			{0,0,1},{0,1,3},{0,4,5},{0,6,7}};
		constexpr int Speeds[] = {0,500,725,1000,1350,1800,2000,2500};
		int Tick = 0;
		for (const auto& [Animation, Before, After] : Seeks)
		{
			Sprite.Animation = Animation;
			Sprite.TimeSinceSet = Before;
			Sprite.Speed = Speeds[Tick % 8];
			Sprite.Matrix.Rows[3] = {-32.5f + Tick*3.25f, 12.75f-Tick, 0, 1};
			Sprite.Colours[0].A = Tick == 5 || Tick == 6 ? 0 : 255;
			Sprite.Flags = Tick == 7 ? 0 : Simulation::SpriteFlags::Playing;
			if (Tick == 6) { Sounds.AllowHiddenSoundOnce(); }
			Sounds.BeforeStep(Sprite);
			Sprite.TimeSinceSet = After;
			Sounds.AfterStep(Sprite, &Timeline, Frame);
			if (Tick == 9)
			{
				Manager.Effects().StopAll();
				Serve();
				Sounds.Mute();
			}
			Out.U8(static_cast<uint32>(Sounds.Sounds().size()));
			for (const auto& Sound : Sounds.Sounds())
			{
				Record(Out, Sound);
				const auto& Slot = Manager.Effects().Slot(Sound.Handle & 63);
				Out.U32(Simulation::FloatBits(Slot.Volume));
				Out.U32(Simulation::FloatBits(Slot.Pitch));
			}
			++Tick;
		}
	}
	Serve();
	WriteEffects(Out, Manager.Effects());
	CHECK(Out.Digest() == "7990b1a1151fa408");
}
