#include "Simulation/Interface/ModsScreen.h"

#include "Simulation/Interface/GameWindow.h"
#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Text/PortLines.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		constexpr int32 ListRows = 7, Exports = static_cast<int32>(EExport::Count);

		/** Its steps as it runs. */
		enum : uint16 { Choosing, Picks, AsksToDelete, Tells };

		/** A mod's name as an item's row holds it: not too long for it, and nothing in it that the texts take for a command. */
		std::string Shown(std::string Name)
		{
			constexpr std::size_t Most = 28;
			std::erase(Name, '@');
			const auto Begins = [](char Byte) { return (static_cast<unsigned char>(Byte) & 0xC0) != 0x80; };
			std::size_t Letters = 0;
			for (std::size_t At = 0; At < Name.size(); ++At)
			{
				if (Begins(Name[At]) && ++Letters == Most) { return Name.substr(0, At) + "..."; }
			}
			return Name;
		}
	}

	FModsScreen::FModsScreen() : FListScreen(ListRows, PortLine::Mods) {}

	int32 FModsScreen::Above() const { return std::max(static_cast<int32>(Names.size()), Files != nullptr ? 0 : 1); }

	void FModsScreen::SetUp(const FScreenFrame& Frame)
	{
		Mods = Frame.Screens.Mods;
		Files = Frame.Screens.Window != nullptr ? Frame.Screens.Window->Files() : nullptr;
		Mods->Look();
		List(Gather(Frame));
	}

	int32 FModsScreen::Gather(const FScreenFrame& Frame)
	{
		Names = Mods->Names();
		Lines.clear();
		On.clear();
		const std::vector<std::string>& Off = Frame.Objects.Settings.Options.Port.ModsOff;
		for (const std::string& Name : Names)
		{
			Lines.push_back(GivenLine::Of(Shown(Name)));
			On.push_back(std::ranges::find(Off, Name) == Off.end());
		}
		return Above() + (Files != nullptr ? 1 : Exports);
	}

	std::optional<EExport> FModsScreen::ExportAt(int32 Place) const
	{
		return Files == nullptr && Above() <= Place ? std::optional(static_cast<EExport>(Place - Above())) : std::nullopt;
	}

	int32 FModsScreen::LineOf(int32 Place) const
	{
		return Above() <= Place ? (Files != nullptr ? static_cast<int32>(PortLine::AddMod) : PortLine::FirstExport + Place - Above()) : Names.empty() ? static_cast<int32>(PortLine::NoMods) : Lines[static_cast<std::size_t>(Place)];
	}

	int32 FModsScreen::Help() const
	{
		if (const std::optional<EExport> Export = ExportAt(Choice()))
		{
			switch (Mods->State(*Export).Stage)
			{
			case FExportState::EStage::Runs: return PortLine::ExportRunsHelp;
			case FExportState::EStage::Done: return PortLine::ExportDoneHelp;
			case FExportState::EStage::Failed: return PortLine::ExportFailedHelp;
			default: return PortLine::ExportHelp;
			}
		}
		if (Files != nullptr) { return Adds(Choice()) ? PortLine::AddModHelp : PortLine::AddedModHelp; }
		return Names.empty() ? PortLine::NoModsHelp : PortLine::ModHelp;
	}

	FListValue FModsScreen::Value(int32 Place) const
	{
		if (const std::optional<EExport> Export = ExportAt(Place))
		{
			const FExportState State = Mods->State(*Export);
			const auto Told = [](int32 Line) { return FListValue{.Shown = FListValue::EShown::Told, .Line = Line}; };
			switch (State.Stage)
			{
			case FExportState::EStage::Runs: return Told(GivenLine::Of(std::to_string(State.Share) + "%"));
			case FExportState::EStage::Done: return Told(PortLine::ExportDone);
			case FExportState::EStage::Failed: return Told(PortLine::ExportFailed);
			default: return {};
			}
		}
		if (Names.empty() || Adds(Place)) { return {}; }
		const bool bOn = On[static_cast<std::size_t>(Place)];
		return {.Shown = FListValue::EShown::Words, .Value = bOn ? 1 : 0, .Count = 2, .Line = bOn ? PortLine::On : PortLine::Off};
	}

	void FModsScreen::Change(FScreenFrame& Frame, int32 By)
	{
		if (!Value(Choice()).HasOn(By)) { return; }
		Frame.PlaySound(MenuSound::Cursor);
		const auto Place = static_cast<std::size_t>(Choice());
		On[Place] = 0 < By;
		std::vector<std::string>& Off = Frame.Objects.Settings.Options.Port.ModsOff;
		std::erase(Off, Names[Place]);
		if (!On[Place]) { Off.push_back(Names[Place]); }
	}

	void FModsScreen::Take()
	{
		if (Files != nullptr) { return Sequence.SetStep(1, Adds(Choice()) ? Picks : AsksToDelete); }
		const EExport What = *ExportAt(Choice());
		if (Mods->State(What).Stage == FExportState::EStage::Runs) { Mods->StopExport(); }
		else { (void)Mods->Export(What); }
	}

	void FModsScreen::Tell(FScreenFrame& Frame, int32 Line)
	{
		Frame.Screens.Message.Show(Line);
		Sequence.SetStep(1, Tells);
	}

	void FModsScreen::WhileRunning(FScreenFrame& Frame)
	{
		switch (Sequence.Steps()[1])
		{
		case Choosing: (void)RunList(Frame); break;
		case Picks:
			if (Sequence.OnEntry(1, true)) { Files->Pick(); }
			else if (const auto Picked = Files->TakePicked())
			{
				Sequence.SetStep(1, Choosing);
				for (const FGivenFile& Zip : *Picked)
				{
					if (const EAddedMod Added = Mods->Add(Zip); Added != EAddedMod::Done) { Tell(Frame, Added == EAddedMod::NoMod ? PortLine::NoModPicked : PortLine::AddModFailed); }
				}
				Relist(Gather(Frame), Choice());
				Select(Picked->empty() ? Choice() : Above());
			}
			break;
		case AsksToDelete:
		{
			FQuestionDialog& Question = Frame.Screens.Question;
			if (Sequence.OnEntry(1, true)) { Question.Ask(PortLine::AsksToDeleteMod, true); }
			else if (Question.Closed())
			{
				Sequence.SetStep(1, Choosing);
				if (Question.Answer() == FQuestionDialog::EAnswer::Yes)
				{
					(void)Mods->Delete(Names[static_cast<std::size_t>(Choice())]);
					const int32 Now = Gather(Frame);
					Relist(Now, std::min(Choice(), Now - 1));
				}
			}
			break;
		}
		default:
			if (Frame.Screens.Message.Gone()) { Sequence.SetStep(1, Choosing); }
			break;
		}
	}
}
