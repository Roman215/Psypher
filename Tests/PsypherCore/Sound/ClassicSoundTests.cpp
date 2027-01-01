#include "Sound/ClassicSound.h"

#include "Formats/RefinedParameters.h"
#include "Games/GameFiles.h"
#include "Games/RefinedStageSound.h"
#include "Simulation/Classic/ClassicActor.h"
#include "Sound/ClassicSoundNumbers.h"
#include "Support/GameFiles.h"

#include <catch_amalgamated.hpp>

#include <set>

using namespace Psypher;
using namespace Psypher::Simulation;

namespace
{
	/** A loop that each has for itself, one anybody may have beside another's (neither kept to one voice by the bank), and
	 *  one that is heard alike from everywhere. */
	constexpr int32 LoopOfOnes = 0xC1, Loop = 0x40, Everywhere = 0x122;
	/** The blades that swing: any of the two is drawn. */
	constexpr int32 Swing = 0x4F;
	/** In so many steps a loop that is ended has died away. */
	constexpr int32 TwoSeconds = 120;

	/** An area with nothing in it but who sounds, and the game's own banks. */
	struct FEar
	{
		explicit FEar(const FFoundRelease& Release)
		{
			TResult<FGameFiles> Files = FGameFiles::Open(Release, ELanguage::English);
			REQUIRE(Files);
			REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
			const auto Tuning = Files->Read("DbReg/DbReg.drg");
			REQUIRE(Tuning);
			auto Read = ReadRefinedParameters(*Tuning, Files->Platform());
			REQUIRE(Read);
			Parameters = std::move(*Read);
			auto Made = FRefinedStageSound::Load(*Files, Parameters, Views, EStageHearing::Whole);
			REQUIRE(Made);
			Stage = std::move(*Made);
			Sound.emplace(Stage->Manager());
			World.Sounds = &*Sound;
			Sound->Enter(World, World.Random, 0);
			// Nothing has a voice to sound with before the mixer's first step.
			Step();
		}
		FClassicActor& Someone() { return World.Add(std::make_unique<FClassicActor>(World)); }

		/** The steps of what is heard and of who mixes it. */
		void Step(int32 Times = 1)
		{
			for (int32 Time = 0; Time < Times; ++Time)
			{
				World.Step(false);
				Sound->Step();
				Stage->Step({});
				Stage->Mix();
			}
		}
		const FSoundEffects& Effects() const { return Stage->Manager().Effects(); }
		/** The slots a number sounds in. */
		std::vector<FSoundEffects::FSlot> Of(int32 Number) const
		{
			std::vector<FSoundEffects::FSlot> Found;
			for (const uint8 Index : Effects().PlayingSlots())
			{
				if (Effects().Slot(Index).Number == Number) { Found.push_back(Effects().Slot(Index)); }
			}
			return Found;
		}

		FRefinedParameters Parameters;
		Presentation::FDisplayList Views;
		std::unique_ptr<FRefinedStageSound> Stage;
		FClassicWorld World;
		std::optional<FClassicSound> Sound;
	};
}

TEST_CASE("A Classic sound is played once for whose it is, or beside itself", "[Sound][ClassicSound][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	FEar Ear(Release);
	FClassicActor& One = Ear.Someone();
	FClassicActor& Other = Ear.Someone();
	// A cue begun so soon again is damped away whoever asks for it.
	constexpr int32 LongEnough = 40;

	One.Sounds(LoopOfOnes);
	Ear.Step(LongEnough);
	REQUIRE(Ear.Of(LoopOfOnes).size() == 1);
	One.Sounds(LoopOfOnes);
	Ear.Step(LongEnough);
	CHECK(Ear.Of(LoopOfOnes).size() == 1);
	Other.Sounds(LoopOfOnes);
	Ear.Step(LongEnough);
	CHECK(Ear.Of(LoopOfOnes).size() == 2);
	// Nobody's it is not at all.
	CHECK(Ear.Sound->Start(LoopOfOnes) == 0);

	One.Sounds(Loop);
	Ear.Step(LongEnough);
	One.Sounds(Loop);
	Ear.Step(LongEnough);
	CHECK(Ear.Of(Loop).size() == 2);

	// The other one's goes on as hers is over.
	One.EndsSound(LoopOfOnes);
	Ear.Step(TwoSeconds);
	REQUIRE(Ear.Of(LoopOfOnes).size() == 1);
	CHECK(Ear.Of(LoopOfOnes).front().Owner == Other.Picture.Voice);

	// In a scene nobody is heard, and nothing is drawn for it.
	Ear.Sound->bSilent = true;
	const std::size_t Playing = Ear.Effects().PlayingSlots().size();
	FLibraryRand Next = Ear.World.Random;
	One.Sounds(Swing);
	CHECK(Ear.Effects().PlayingSlots().size() == Playing);
	CHECK(Ear.World.Random.Next() == Next.Next());
}

TEST_CASE("What an actor of Classic's sounds with goes where it goes, and ends with it", "[Sound][ClassicSound][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	FEar Ear(Release);
	Ear.World.Camera = {500.0f, -200.0f};
	FClassicActor& One = Ear.Someone();
	One.bBody = false;
	One.Place = {500.0f, -200.0f};

	One.Sounds(LoopOfOnes);
	One.Sounds(Everywhere);
	Ear.Step();
	REQUIRE(Ear.Of(LoopOfOnes).size() == 1);
	REQUIRE(Ear.Of(Everywhere).size() == 1);
	const FSoundEffects::FSlot Near = Ear.Of(LoopOfOnes).front();
	const float Plain = Ear.Of(Everywhere).front().Volume;
	CHECK(Near.Volume == Near.Level);
	CHECK(Near.Owner == One.Picture.Voice);

	One.Place = {1500.0f, -200.0f};
	Ear.Step();
	const FSoundEffects::FSlot Far = Ear.Of(LoopOfOnes).front();
	CHECK(Far.Level == Near.Level);
	CHECK(Far.Volume < Near.Volume * 0.75f);
	CHECK(Ear.Of(Everywhere).front().Volume == Plain);

	// Another animation lets a loop of the second kind die away, and only that.
	One.Sounds(Loop);
	Ear.Step();
	REQUIRE(Ear.Of(Loop).size() == 1);
	Ear.Sound->EndLoops(One.Picture.Voice);
	Ear.Step(TwoSeconds);
	CHECK(Ear.Of(Loop).size() == 0);
	CHECK(Ear.Of(LoopOfOnes).size() == 1);

	// Who is gone is heard no longer.
	One.bGone = true;
	Ear.Step(2);
	CHECK(Ear.World.PlaceOf(One.Picture.Voice) == std::nullopt);
	Ear.Step(TwoSeconds);
	CHECK(Ear.Of(LoopOfOnes).empty());
}

TEST_CASE("Classic's sounds are drawn and their levels rolled by the game's numbers", "[Sound][ClassicSound][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	FEar Ear(Release);
	FClassicActor& One = Ear.Someone();
	std::set<int64> Drawn;
	std::set<float> Levels;
	constexpr int32 Apart = 4;
	for (int32 Time = 0; Time < 40; ++Time)
	{
		One.Sounds(Swing);
		Ear.Step(Apart);
		for (const uint8 Index : Ear.Effects().PlayingSlots())
		{
			Drawn.insert(Ear.Effects().Slot(Index).Number);
			Levels.insert(Ear.Effects().Slot(Index).Level);
		}
	}
	CHECK(Drawn == std::set<int64>{Swing, Swing + 1});
	const int32 Kind = SoundNumbers::FindRecord(Swing)->Level;
	CHECK((Kind == 0 || Kind == 4 || 1 < Levels.size()));

	CHECK(SoundNumbers::ClassicSnapshot(17) == "Snapshot_TYPE4");
	CHECK(SoundNumbers::ClassicSnapshot(-1) == "Snapshot_DEFAULT");
	CHECK(SoundNumbers::ClassicStepThere(0) == 0x1F);
	CHECK(SoundNumbers::ClassicStepThere(0x1F) == 0x1F);
}
