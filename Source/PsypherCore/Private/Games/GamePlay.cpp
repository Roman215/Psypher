#include "Games/GamePlay.h"

#include "Foundation/PathText.h"
#include "Input/PlayersPad.h"
#include "Platforms/PlayStation3/SystemFiles.h"
#include "Presentation/Interface/TrophyNotice.h"

#include <algorithm>
#include <utility>

namespace Psypher
{
	namespace
	{
		using ETold = IGameProgram::ETold;

		/** Of what is no game that plays, as many are told of. */
		constexpr std::size_t MostRemarks = 6;
	}

	FGamePlay::FGamePlay(FPlayersFolders InFolders, IGameProgram& InProgram)
		: Folders(std::move(InFolders)), Program(InProgram), Saves(Folders.Saves),
		Mods(Folders.Mods, Folders.Exports, [this](const std::string& What) { Program.Tell(ETold::Warning, "Mods: " + What); }),
		Updates(Program.IsKeptUpToDate() ? nullptr : Program.Web(), Program.Version(), [this](const std::string& Line) { Program.Tell(ETold::Note, Line); })
	{
		if (IWebPages* const Web = Program.Web(); Web != nullptr && Program.Typing() != nullptr)
		{
			Achievements = std::make_unique<FAchievements>(*Web, Program.Version(), Folders.Saves / "RetroAchievements",
				[this](const std::string& Line) { Program.Tell(ETold::Note, Line); });
		}
		Saves.LookIn(Folders.Games);
		if (Saves.Options().Port.bAsksForUpdates)
		{
			Updates.Ask();
		}
	}

	FGamePlay::~FGamePlay()
	{
		Leave();
		if (DressComing.joinable()) { DressComing.join(); }
	}

	bool FGamePlay::Begin()
	{
		// What is played was begun from those found before.
		Leave();
		Chosen = nullptr;
		const auto Picked = Program.PickedFiles();
		bPicked = Picked.has_value();
		FGameSearch Search = SearchGames(Folders.Games, bPicked ? std::span<const FGivenFile>(*Picked) : std::span<const FGivenFile>());
		Releases = std::move(Search.Releases);
		Remarks = std::move(Search.Remarks);
		for (const std::string& Each : Remarks) { Program.Tell(IGameProgram::ETold::Note, "Games: " + Each); }
		bClassic = Saves.Options().Port.bPlaysClassic;
		BeginAgain();
		return Run != nullptr;
	}

	std::string FGamePlay::Notice() const
	{
		if (!Trouble.empty())
		{
			return "Psypher found your copy of Odin Sphere Leifthrasir but could not begin it.\n\n" + Trouble;
		}
		std::string Text = "Psypher plays your own copy of Odin Sphere Leifthrasir, but didn't find one it can play yet.\n\n";
		if (bPicked)
		{
			Text += "It plays the PlayStation 4 releases of Europe, the Americas and Japan (their .pkg files, the game's and its update's) and the "
				"PlayStation 3 release of the Americas (its disc's .iso file, or the .cpk files of its game folder).\n\nCopy the files to this device, for example into its "
				"Download folder from a computer. Then tap \"Choose files\" and pick all of them together. Psypher reads them where they are, so leave "
				"them there.";
		}
		else
		{
			Text += "It plays the PlayStation 3 release of the Americas (its game folder or its disc's image) and the PlayStation 4 releases of Europe, "
				"the Americas and Japan (their packages, or their unpacked folders).\n\nPut your copy in the Games folder (folders within it work too):\n" + PathText(Folders.Games);
		}
		if (!Remarks.empty())
		{
			Text += bPicked ? "\n\nWhat you chose:\n" : "\n\nWhat is there now:\n";
			for (std::size_t Each = 0; Each < std::min(Remarks.size(), MostRemarks); ++Each) { Text += Remarks[Each] + "\n"; }
			if (MostRemarks < Remarks.size()) { Text += "and " + std::to_string(Remarks.size() - MostRemarks) + " more.\n"; }
		}
		return Text;
	}

	void FGamePlay::LookForDress()
	{
		if (DressComing.joinable()) { DressComing.join(); }
		DressLanguage = Run->Language();
		bDressCame = false;
		DressComing = std::thread([this, Language = Run->Language()]
		{
			ComingDress = nullptr;
			if (auto Found = PlayStation3::FindSystemFiles(Folders.Games))
			{
				auto Dress = Presentation::FNoticeDress::Read(std::move(*Found), Language);
				if (Dress) { ComingDress = std::make_shared<const Presentation::FNoticeDress>(std::move(*Dress)); }
				else { Program.Tell(ETold::Warning, "The PS3's system files: " + Dress.Error().Message); }
			}
			bDressCame = true;
		});
	}

	void FGamePlay::DressNotices()
	{
		if (DressComing.joinable() && bDressCame)
		{
			DressComing.join();
			NoticeDress = std::move(ComingDress);
			Run->DressNotices(NoticeDress);
		}
	}

	void FGamePlay::Leave()
	{
		if (Run != nullptr)
		{
			Program.Hear(nullptr);
			Run->KeepOptions();
			Run.reset();
		}
	}

	std::optional<FError> FGamePlay::BeginGame(const FFoundRelease& Release, EArchiveSet Mode)
	{
		// Before the game takes the options for its own. What cannot be written is kept for as long as the game runs.
		if (FGameOptions Kept = Saves.Options(); Kept.Port.bPlaysClassic != (Mode == EArchiveSet::Classic))
		{
			Kept.Port.bPlaysClassic = Mode == EArchiveSet::Classic;
			(void)Saves.KeepOptions(Kept);
		}
		auto Begun = FGameRun::Begin(Release, Mode, Saves, Mods, Program.NewShelf(), Program.ComputersLanguage());
		if (!Begun)
		{
			return Begun.Error();
		}
		Run = std::move(*Begun);
		Run->DressNotices(NoticeDress);
		if (DressLanguage != Run->Language())
		{
			LookForDress();
		}
		Run->SetGameWindow(Program.Window());
		Run->SetGameUpdates(&Updates);
		Run->SetGameAchievements(Achievements.get(), Program.Typing());
		Chosen = &Release;
		bClassic = Mode == EArchiveSet::Classic;
		Trouble.clear();
		Program.Hear(Run->Sound());
		Program.Tell(ETold::Note, "Playing " + std::string(ReleaseName(Release.Release)) + (bClassic ? ", Classic" : ""));
		return std::nullopt;
	}

	std::string FGamePlay::BeginFirst(EArchiveSet Mode)
	{
		Leave();
		std::string Problems;
		const ELanguage Wanted = WantedLanguage(Saves.Options().Port.Language, Program.ComputersLanguage());
		for (const FFoundRelease* const Each : OrderToPlay(Releases, Wanted))
		{
			const auto Failed = BeginGame(*Each, Mode);
			if (!Failed)
			{
				return {};
			}
			Problems += std::string(ReleaseName(Each->Release)) + ": " + Failed->Message + "\n";
		}
		return Problems;
	}

	void FGamePlay::BeginTitle()
	{
		const std::string Problems = BeginFirst(EArchiveSet::Refined);
		if (Run != nullptr)
		{
			return;
		}
		// The folder is looked through again and again: the same trouble is told once.
		if (Problems != Trouble && !Problems.empty())
		{
			Program.Tell(ETold::Trouble, Problems);
		}
		Trouble = Problems;
	}

	void FGamePlay::BeginClassic()
	{
		const std::string Problems = BeginFirst(EArchiveSet::Classic);
		if (Run != nullptr)
		{
			return;
		}
		if (!Problems.empty())
		{
			Program.Tell(ETold::Trouble, "Classic: " + Problems);
		}
		BeginTitle();
	}

	void FGamePlay::BeginAgain()
	{
		if (bClassic)
		{
			BeginClassic();
		}
		else
		{
			BeginTitle();
		}
	}

	bool FGamePlay::IsHeard() const { return !bInBackground || Run == nullptr || Run->Options().Port.bSoundInBackground; }

	uint8 FGamePlay::Shakes() const { return Run != nullptr && !bInBackground ? Run->Game().Shakes() : uint8{0}; }

	void FGamePlay::Advance(double Seconds, FPlayersPad& Pad, float WindowShape)
	{
		Updates.Follow();
		if (Achievements != nullptr) { Achievements->Update(Seconds); }
		if (std::exchange(bResets, false))
		{
			const bool bWasClassic = bClassic;
			BeginAgain();
			if (std::exchange(bToQuickSave, false) && Run != nullptr && bClassic == bWasClassic)
			{
				Run->GoToQuickSave();
			}
		}
		if (Run == nullptr)
		{
			return;
		}
		if (bInBackground && Run->Options().Port.bPausesInBackground)
		{
			Run->Stand(Run->Options().Port.bSoundInBackground);
			return;
		}
		DressNotices();
		if (0.0f < WindowShape)
		{
			Run->SetWindow(WindowShape);
		}
		if (const auto Failed = Run->Advance(Seconds, Pad))
		{
			Program.Tell(ETold::Trouble, Failed->Message);
			BeginAgain();
		}
		else if (Pad.TakeReset())
		{
			Leave();
			bResets = true;
		}
		else if (const std::optional<FPlayersPad::EQuickKey> Quick = Pad.TakeQuick())
		{
			if (*Quick == FPlayersPad::EQuickKey::Save)
			{
				Run->QuickSave();
			}
			else if (Run->MayQuickLoad())
			{
				Leave();
				bResets = bToQuickSave = true;
			}
		}
		else if (const std::optional<ELeftFor> Left = Run->Game().LeftFor())
		{
			switch (*Left)
			{
			case ELeftFor::Refined: BeginTitle(); break;
			case ELeftFor::Classic: BeginClassic(); break;
			case ELeftFor::Nowhere: Program.Quit(); break;
			}
		}
	}
}
