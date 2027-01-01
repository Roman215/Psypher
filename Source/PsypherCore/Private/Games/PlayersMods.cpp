#include "Games/PlayersMods.h"

#include "Formats/ZipArchive.h"
#include "Foundation/PathText.h"
#include "Games/GameExport.h"
#include "Simulation/PortOptions.h"

#include <algorithm>
#include <fstream>
#include <string_view>
#include <system_error>
#include <utility>

namespace Psypher
{
	using EStage = FExportState::EStage;

	FPlayersMods::FPlayersMods(std::filesystem::path InMods, std::filesystem::path InExports, FModFiles::FReport InReport)
		: ModsFolder(std::move(InMods)), ExportsFolder(std::move(InExports)), Report(std::move(InReport)), There(FindMods(ModsFolder)) {}

	FPlayersMods::~FPlayersMods() { StopExport(); }

	std::vector<FMod> FPlayersMods::On(const FPortOptions& Options) const
	{
		std::vector<FMod> Wanted;
		std::ranges::copy_if(There, std::back_inserter(Wanted), [&Options](const FMod& Mod)
		{ return std::ranges::find(Options.ModsOff, Mod.Name) == Options.ModsOff.end(); });
		return Wanted;
	}

	std::shared_ptr<const FModFiles> FPlayersMods::Open(const FFoundRelease& Of, ELanguage Language, const FPortOptions& Options)
	{
		if (!Release || Release->Release != Of.Release)
		{
			StopExport();
			Release = Of;
			for (FWork& Work : Works) { Work.Stage = EStage::Idle; }
		}
		There = FindMods(ModsFolder);
		Opened = On(Options);
		return Opened.empty() ? nullptr : FModFiles::Open(Opened, Of.Release, Language, Report);
	}

	void FPlayersMods::Look()
	{
		// It is there to be found by whoever looks where to put one.
		std::error_code Unknown;
		std::filesystem::create_directories(ModsFolder, Unknown);
		There = FindMods(ModsFolder);
	}

	std::vector<std::string> FPlayersMods::Names() const
	{
		std::vector<std::string> All;
		std::ranges::transform(There, std::back_inserter(All), &FMod::Name);
		return All;
	}

	bool FPlayersMods::Changes(const FPortOptions& Options) const
	{
		return !std::ranges::equal(On(Options), Opened, [](const FMod& Now, const FMod& Then) { return Now.Name == Then.Name && Now.Stamp == Then.Stamp; });
	}

	EAddedMod FPlayersMods::Add(const FGivenFile& Zip)
	{
		constexpr std::string_view Ending = ".zip", NotInNames = "\\/:*?\"<>|";
		constexpr uint64 Piece = uint64{1} << 20;
		if (Zip.Bytes == nullptr || !FZipArchive::Open(Zip.Bytes)) { return EAddedMod::NoMod; }
		std::string Name = Zip.Name;
		std::ranges::replace_if(Name, [NotInNames](char Each) { return static_cast<unsigned char>(Each) < ' ' || NotInNames.find(Each) != std::string_view::npos; }, '_');
		// One whose name begins with a point is not looked at: this one until it is whole.
		if (Name.starts_with('.')) { Name.front() = '_'; }
		// Written one way: where a file's name tells ZIP from zip, there would be two of one mod.
		if (FoldedPath(Name).ends_with(FoldedPath(Ending))) { Name.resize(Name.size() - Ending.size()); }
		Name += Ending;
		const std::filesystem::path Adding = ModsFolder / ".Adding";
		std::error_code Error;
		std::filesystem::create_directories(ModsFolder, Error);
		{
			std::ofstream Into(Adding, std::ios::binary | std::ios::trunc);
			for (uint64 At = 0; Into && At < Zip.Bytes->Size(); At += Piece)
			{
				const auto Bytes = ReadBytes(*Zip.Bytes, At, std::min(Piece, Zip.Bytes->Size() - At));
				if (!Bytes) { Into.setstate(std::ios::failbit); }
				else { Into.write(reinterpret_cast<const char*>(Bytes->data()), static_cast<std::streamsize>(Bytes->size())); }
			}
			Into.close();
			if (!Into) { Error = std::make_error_code(std::errc::io_error); }
		}
		if (!Error) { std::filesystem::rename(Adding, ModsFolder / TextPath(Name), Error); }
		if (Error)
		{
			std::error_code Unknown;
			std::filesystem::remove(Adding, Unknown);
			return EAddedMod::Failed;
		}
		There = FindMods(ModsFolder);
		return EAddedMod::Done;
	}

	bool FPlayersMods::Delete(const std::string& Name)
	{
		const auto Found = std::ranges::find(There, Name, &FMod::Name);
		std::error_code Error;
		if (Found != There.end()) { std::filesystem::remove_all(Found->Path, Error); }
		There = FindMods(ModsFolder);
		return !Error;
	}

	bool FPlayersMods::Export(EExport What)
	{
		if (!Release || std::ranges::any_of(Works, [](const FWork& Work) { return Work.Stage == EStage::Runs; }))
		{
			return false;
		}
		StopExport();
		FWork& Work = Works[static_cast<std::size_t>(What)];
		Work.Share = 0;
		Work.Stage = EStage::Runs;
		bStops = false;
		Worker = std::thread([this, &Work, What, Of = *Release]
		{
			const auto Written = ExportGame(Of, What, ExportsFolder, [this, &Work](std::size_t Done, std::size_t All)
			{
				Work.Share = All == 0 ? 100 : static_cast<int32>(Done * 100 / All);
				return !bStops;
			});
			if (!Written && Report) { Report("the export: " + Written.Error().Message); }
			Work.Stage = !Written ? EStage::Failed : bStops ? EStage::Idle : EStage::Done;
		});
		return true;
	}

	void FPlayersMods::StopExport()
	{
		bStops = true;
		if (Worker.joinable()) { Worker.join(); }
	}

	FExportState FPlayersMods::State(EExport What) const
	{
		const FWork& Work = Works[static_cast<std::size_t>(What)];
		return {Work.Stage, Work.Share};
	}
}
