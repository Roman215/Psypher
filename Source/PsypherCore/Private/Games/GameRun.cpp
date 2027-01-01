#include "Games/GameRun.h"

#include "Games/ClassicGame.h"
#include "Games/GameSaves.h"
#include "Games/PlayersMods.h"
#include "Games/RefinedStageScene.h"
#include "Input/PlayersPad.h"
#include "Presentation/HiddenParts.h"

#include <algorithm>
#include <chrono>
#include <utility>

namespace Psypher
{
	FGameRun::FGameRun(FGameFiles&& InFiles, std::unique_ptr<IPlayedGame> InPlayed, IPictureShelf& InShelf)
		: Files(std::move(InFiles)), Played(std::move(InPlayed)), Shelf(InShelf), Heard(std::make_shared<FSoundQueue>(SoundLead))
	{
		Files.WhileReading = [this](bool bReads) { LetMix(bReads); };
		Played->WhileReading = [this](bool bReads)
		{
			bHasRead = true;
			LetMix(bReads);
		};
		KeepsUp = std::thread([this] { KeepSoundUp(); });
	}

	FGameRun::~FGameRun()
	{
		bEnds = true;
		KeepsUp.join();
	}

	void FGameRun::LetMix(bool bReads)
	{
		if (!bInStep) { return; }
		if (bReads && Readings++ == 0) { Sounding.unlock(); }
		if (!bReads && --Readings == 0) { Sounding.lock(); }
	}

	bool FGameRun::WantsSound() const
	{
		// What is left to do after a reading takes a while too.
		return bGoesOn && Heard->Waiting() < (0 < Readings ? 2 * Heard->Lead() : Heard->Lead() / 2);
	}

	void FGameRun::KeepSoundUp()
	{
		constexpr std::chrono::milliseconds BetweenLooks(3);
		while (!bEnds)
		{
			if (WantsSound())
			{
				const std::scoped_lock Lock(Sounding);
				// A step may have come first.
				if (WantsSound() && (0 < Readings || MixedOn < MostMixedOn))
				{
					Heard->Put(Played->MixOn());
					MixedOn += StepFrames;
					MixedAhead = std::min(MixedAhead + StepFrames, MostMixedOn);
					continue;
				}
			}
			std::this_thread::sleep_for(BetweenLooks);
		}
	}

	void FGameRun::Stand(bool bMusic)
	{
		const std::scoped_lock Lock(Sounding);
		bGoesOn = bMusic;
		MixedOn = 0;
		while (bMusic && Heard->Waiting() < Heard->Lead())
		{
			Heard->Put(Played->MixOn());
		}
	}

	TResult<std::unique_ptr<FGameRun>> FGameRun::Begin(const FFoundRelease& Release, EArchiveSet Mode, FGameSaves& Saves, FPlayersMods& Mods,
		IPictureShelf& Shelf, std::string_view ComputersLanguage)
	{
		const FPortOptions Port = Saves.Options().Port;
		const ELanguage Language = LanguageToPlay(Release, Port.Language, ComputersLanguage);
		auto Files = FGameFiles::Open(Release, Language, Mods.Open(Release, Language, Port));
		if (!Files)
		{
			return Files.Error();
		}
		FGameOptions Options = Saves.Options();
		Options.Port.Keys.LetEnterTake(Options.Port.TakesByCross(WaysOf(Release)));
		// What cannot be written is kept for as long as the game runs.
		if (Options != Saves.Options()) { (void)Saves.KeepOptions(Options); }
		// The Classic game borrows from the Refined one's files, and finds its own.
		if (auto Failed = Files->BindMode(EArchiveSet::Refined))
		{
			return *Failed;
		}
		if (Mode == EArchiveSet::Classic)
		{
			auto Classic = FClassicGame::Load(*Files, Saves, true);
			if (!Classic)
			{
				return Classic.Error();
			}
			(*Classic)->OpenTitle();
			const FClassicGame* const Game = Classic->get();
			std::unique_ptr<FGameRun> Made(new FGameRun(std::move(*Files), std::move(*Classic), Shelf));
			Made->ClassicGame = Game;
			return Made;
		}
		auto Refined = FRefinedStageScene::LoadTitle(*Files, Files->Platform(), {}, Saves, true);
		if (!Refined)
		{
			return Refined.Error();
		}
		(*Refined)->SetGameMods(&Mods);
		const FRefinedStageScene* const Game = Refined->get();
		std::unique_ptr<FGameRun> Made(new FGameRun(std::move(*Files), std::move(*Refined), Shelf));
		Made->RefinedGame = Game;
		return Made;
	}

	bool FGameRun::Uses(EPadButton Button) const { return ClassicGame != nullptr || Options().Uses(Button); }

	std::optional<FError> FGameRun::Step(FPlayersPad& Pad, bool& bLoaded)
	{
		// Where the player goes next is loaded between two steps; no time passes for the game meanwhile.
		std::unique_lock Lock(Sounding);
		const uint32 Before = Played->Entries();
		bHasRead = false;
		bInStep = true;
		if (auto Failed = Played->GoOn(Files))
		{
			bInStep = false;
			return Failed;
		}
		const bool bElsewhere = Played->Entries() != Before;
		bLoaded = bElsewhere || bHasRead;
		Pad.SetBindings(Played->Options().Port.Keys, Played->Options().Port.PadButtons);
		Played->bMixes = MixedAhead < StepFrames || Heard->Waiting() < Heard->Lead() + StepFrames;
		Presentation::FDisplayFrame Drawn = Played->Step(Pad.Take());
		if (Played->bMixes) { Heard->Put(Played->Mixed()); }
		else { MixedAhead -= StepFrames; }
		MixedOn = 0;
		bGoesOn = true;
		bInStep = false;
		Lock.unlock();
		// Nothing moves on from another stage's frame, nor from one drawn with pictures that are gone.
		if (Shelf.Upload(Played->Pictures()) || bElsewhere)
		{
			Motion.Restart();
		}
		Motion.Take(std::move(Drawn));
		return std::nullopt;
	}

	std::optional<FError> FGameRun::Advance(double Seconds, FPlayersPad& Pad)
	{
		const int32 Steps = Clock.Pass(Seconds) + std::exchange(Owed, 0);
		for (int32 Each = 0; Each < Steps; ++Each)
		{
			bool bLoaded = false;
			if (auto Failed = Step(Pad, bLoaded))
			{
				return Failed;
			}
			if (bLoaded)
			{
				Clock.Restart();
				break;
			}
			if (Motion.Newest().KeepsPicture())
			{
				Owed = Steps - Each - 1;
				break;
			}
		}
		const bool bBetween = Clock.IsOutpaced() && Played->Options().Port.bSmoothMotion;
		if (0 < Steps || (bBetween && Plan != nullptr))
		{
			const Presentation::FTextureSizes Sizes = [this](const Presentation::FTextureReference& Reference) { return Shelf.Size(Reference); };
			auto Made = std::make_shared<Presentation::FFramePlan>(bBetween ? Presentation::FFramePlan::Of(Motion.At(Clock.Part()), Sizes)
				: Presentation::FFramePlan::Of(Motion.Newest(), Sizes));
			Presentation::LeaveOutHidden(*Made, [this](const Presentation::FTextureReference& Reference) { return Opacities.Of(Played->Pictures(), Reference); });
			Plan = std::move(Made);
		}
		return std::nullopt;
	}
}
