#include "Games/RefinedStageSound.h"

#include "Formats/RefinedParameters.h"
#include "Games/GameFiles.h"

namespace Psypher
{
	namespace
	{
		constexpr uint32 OutputSpeakers = 8;
		/** The speakers of the mix, in its order. */
		enum ESpeaker : std::size_t { Left, Right, Centre, Low, SurroundLeft, SurroundRight, BackLeft, BackRight };
		/** A speaker beside the front pair as the pair takes it up: at half its power on each side it stands on. */
		constexpr float Shared = 0.70710678f;

		int32 ContinueFadeIn(const FRefinedParameters& Parameters)
		{
			constexpr std::size_t Milliseconds = 0x19D2;
			return static_cast<int32>(Parameters.Float(Milliseconds));
		}
	}

	TResult<std::unique_ptr<FRefinedStageSound::FBank>> FRefinedStageSound::ReadBank(const FGameFiles& Files,
		std::string_view Name)
	{
		const std::string Path = "Sound/" + std::string(Name);
		auto Bytes = Files.Read(Path + ".acb");
		if (!Bytes) { return Bytes.Error(); }
		auto Cues = Cri::FCueSheet::Parse(*Bytes);
		if (!Cues) { return MakeError(Path + ".acb: " + Cues.Error().Message); }
		FByteSourcePtr Stream;
		if (Files.Has(Path + ".awb"))
		{
			auto Opened = Files.OpenStored(Path + ".awb");
			if (!Opened) { return Opened.Error(); }
			Stream = std::move(*Opened);
		}
		auto Bank = std::make_unique<FBank>(std::move(*Cues), std::move(Stream));
		for (auto& [Number, Recording] : Files.Recordings(Path + ".acb"))
		{
			Bank->Sheet.Replace(Number, std::move(Recording));
		}
		return Bank;
	}

	TResult<std::unique_ptr<FRefinedStageSound>> FRefinedStageSound::Load(const FGameFiles& Files,
		const FRefinedParameters& Parameters, const Presentation::FDisplayList& Views, EStageHearing Hearing)
	{
		auto Bytes = Files.Read("Sound/os_sound.acf");
		if (!Bytes) { return Bytes.Error(); }
		auto Configuration = Cri::FSoundConfiguration::Parse(*Bytes);
		if (!Configuration) { return Configuration.Error(); }
		// In the order the game registers them, in which a cue is looked for.
		std::vector<std::string_view> Names{"event", "event_us", "npc_re"};
		if (Hearing == EStageHearing::Whole)
		{
			Names = {"bgm", "event", "event_us", "all_re", "npc_re"};
		}
		const bool bHasEnglish = Files.HasEnglishVoices();
		if (!bHasEnglish) { std::erase(Names, "event_us"); }
		std::vector<std::unique_ptr<FBank>> Banks;
		for (const std::string_view Name : Names)
		{
			auto Bank = ReadBank(Files, Name);
			if (!Bank) { return Bank.Error(); }
			Banks.push_back(std::move(*Bank));
		}
		std::unique_ptr<FRefinedStageSound> Made(new FRefinedStageSound(std::move(*Configuration), std::move(Banks),
			Parameters, Views, Hearing));
		Made->bHasEnglish = bHasEnglish;
		if (!bHasEnglish) { Made->Refined.HasNoEnglish(); }
		return Made;
	}

	FRefinedStageSound::FRefinedStageSound(Cri::FSoundConfiguration InConfiguration,
		std::vector<std::unique_ptr<FBank>> InBanks, const FRefinedParameters& Parameters,
		const Presentation::FDisplayList& Views, EStageHearing Hearing)
		: Configuration(std::move(InConfiguration)), Banks(std::move(InBanks)), Rack(Cri::AtomSpeakers, MixRate, OutputSpeakers),
		  Library(Rack, Configuration, "FX_DEFAULT"), Sounds(Library), Refined(Sounds, ContinueFadeIn(Parameters))
	{
		for (const std::unique_ptr<FBank>& Bank : Banks)
		{
			Sounds.RegisterSheet(Bank->Sheet);
		}
		if (Hearing == EStageHearing::Whole)
		{
			Heard = std::make_unique<FStageSounds>(Sounds, Refined, Views);
			Played = std::make_unique<FStageMusic>(Refined, Parameters);
		}
	}

	void FRefinedStageSound::ReadOptions(const FGameOptions& Options)
	{
		Refined.ReadOptions({Options.Music, Options.Effects, Options.Voices, Options.SceneVoices, Options.bMono});
		RungLevel = static_cast<float>(Options.Effects) / static_cast<float>(FGameOptions::Loudest);
		if (Heard)
		{
			Heard->bEnglishVoices = Options.bEnglishVoices && bHasEnglish;
		}
		if (Played)
		{
			Played->TakeStyle(IsOfClassic(Options.Port.MusicStyle(), false) ? EMusicStyle::Classic : EMusicStyle::Refined);
		}
	}

	void FRefinedStageSound::Ring(std::shared_ptr<const PlayStation3::FSystemSound> Chime)
	{
		Rung = Chime->Rate == MixRate ? std::move(Chime) : nullptr;
		RungUpTo = 0;
	}

	void FRefinedStageSound::Step(const FRefinedView& View)
	{
		Refined.Step(View);
		Sounds.Step();
	}

	void FRefinedStageSound::Mix()
	{
		constexpr int64 StepShare = int64{MixRate} * Cri::FAtomExLibrary::FrameMicroseconds / 1000000;
		static_assert(int64{MixRate} * Cri::FAtomExLibrary::FrameMicroseconds % 1000000 == 0);
		constexpr int64 Block = 32;
		Owed += StepShare;
		const int64 Frames = Owed / static_cast<int64>(Cri::FAtomExLibrary::FramesASecond) / Block * Block;
		Owed -= Frames * static_cast<int64>(Cri::FAtomExLibrary::FramesASecond);
		Mixture.clear();
		Mixture.reserve(static_cast<std::size_t>(Frames) * 2);
		Library.Run(static_cast<uint32>(Frames), [this](uint32 Count, std::span<float* const> Speakers)
		{
			for (uint32 Frame = 0; Frame < Count; ++Frame)
			{
				const auto At = [&Speakers, Frame](ESpeaker Speaker) { return Speakers[Speaker][Frame]; };
				const float Middle = At(Centre) * Shared;
				Mixture.push_back(At(Left) + Middle + (At(SurroundLeft) + At(BackLeft)) * Shared);
				Mixture.push_back(At(Right) + Middle + (At(SurroundRight) + At(BackRight)) * Shared);
			}
		});
		for (std::size_t Frame = 0; Rung != nullptr && Frame < Mixture.size() / 2; ++Frame)
		{
			if (RungUpTo == Rung->Samples.size())
			{
				Rung.reset();
				break;
			}
			const float Sample = Rung->Samples[RungUpTo++] * RungLevel;
			Mixture[Frame * 2] += Sample;
			Mixture[Frame * 2 + 1] += Sample;
		}
	}
}
