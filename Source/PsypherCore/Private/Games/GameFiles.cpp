#include "Games/GameFiles.h"

#include "Formats/Ftex.h"
#include "Formats/MessageText.h"
#include "Formats/Png.h"
#include "Games/Mods.h"
#include "Games/ReleaseSheets.h"
#include "Reading.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** The game's priorities: the shared archives lowest, a mode's over them, its update's highest; a language's one above the release's first. */
		constexpr int32 SharedPriority = 0;
		constexpr int32 ModePriority = 2;
		constexpr int32 UpdatePriority = 4;

		std::vector<const FFoundArchive*> FindFound(const FFoundRelease& Release, EArchiveSet Set, ELanguage Language, uint8 Update)
		{
			std::vector<const FFoundArchive*> Parts;
			for (const FFoundArchive& Archive : Release.Archives)
			{
				if (Archive.Role.Set == Set && Archive.Role.Language == Language && Archive.Role.Update == Update) { Parts.push_back(&Archive); }
			}
			return Parts;
		}
	}

	TResult<FGameFiles> FGameFiles::Open(const FFoundRelease& Release, ELanguage Language, std::shared_ptr<const FModFiles> Mods)
	{
		const std::span<const ELanguage> Languages = ReleaseLanguages(Release.Release);
		if (std::find(Languages.begin(), Languages.end(), Language) == Languages.end())
		{
			return MakeError("the release has no text in that language");
		}
		FGameFiles Files(Release, Language, std::move(Mods));
		if (std::optional<FError> Error = Files.BindSet(EArchiveSet::Shared, 0, SharedPriority, Files.Shared))
		{
			return *Error;
		}
		Files.Index();
		return Files;
	}

	std::optional<FError> FGameFiles::BindMode(EArchiveSet Mode)
	{
		if (Mode == EArchiveSet::Shared)
		{
			return MakeError("the shared archives are no mode");
		}
		// The game leaves the other mode's language and update archives bound. The two modes' archives share no path but
		// their data registers, which the mode bound last serves, so a lookup finds the same file without them.
		std::vector<FBound> Bound;
		if (std::optional<FError> Error = BindSet(Mode, 0, ModePriority, Bound))
		{
			return Error;
		}
		if (!FindFound(Release, Mode, FirstLanguage(ReleaseId()), 1).empty())
		{
			if (std::optional<FError> Error = BindSet(Mode, 1, UpdatePriority, Bound))
			{
				return Error;
			}
		}
		ModeArchives = std::move(Bound);
		BoundMode = Mode;
		Index();
		return std::nullopt;
	}

	TResult<std::vector<FTrophy>> FGameFiles::ReadTrophies() const
	{
		if (Release.Trophies == nullptr)
		{
			return MakeError("the game's trophy pack is not there");
		}
		const auto Pack = ReadBytes(*Release.Trophies, 0, Release.Trophies->Size());
		return Pack ? ReadTrophyPack(*Pack, BoundLanguage) : TResult<std::vector<FTrophy>>(Pack.Error());
	}

	TResult<FGameFiles> FGameFiles::OfMode(EArchiveSet Mode) const
	{
		TResult<FGameFiles> Beside = Open(Release, BoundLanguage, Mods);
		if (!Beside) { return Beside.Error(); }
		if (std::optional<FError> Error = Beside->BindMode(Mode)) { return *Error; }
		Beside->WhileReading = WhileReading;
		return Beside;
	}

	std::optional<FError> FGameFiles::BindSet(EArchiveSet Set, uint8 Update, int32 Priority, std::vector<FBound>& Into) const
	{
		std::vector<ELanguage> Layers{FirstLanguage(ReleaseId())};
		if (BoundLanguage != Layers.front())
		{
			Layers.push_back(BoundLanguage);
		}
		for (std::size_t Layer = 0; Layer < Layers.size(); ++Layer)
		{
			const std::vector<const FFoundArchive*> Parts = FindFound(Release, Set, Layers[Layer], Update);
			if (Parts.empty())
			{
				return MakeError("an archive of the release is missing");
			}
			for (const FFoundArchive* const Found : Parts)
			{
				TResult<Cri::FCpkArchive> Archive = OpenArchive(*Found);
				if (!Archive)
				{
					return Archive.Error();
				}
				Into.push_back(FBound{Priority + static_cast<int32>(Layer), std::make_unique<Cri::FCpkArchive>(std::move(*Archive))});
			}
		}
		return std::nullopt;
	}

	void FGameFiles::Index()
	{
		std::vector<const FBound*> Order;
		for (const std::vector<FBound>* Group : {&Shared, &ModeArchives})
		{
			for (const FBound& Bound : *Group)
			{
				Order.push_back(&Bound);
			}
		}
		std::stable_sort(Order.begin(), Order.end(), [](const FBound* A, const FBound* B) { return A->Priority > B->Priority; });
		Files.clear();
		for (const FBound* Bound : Order)
		{
			for (const Cri::FCpkEntry& Entry : Bound->Archive->Entries())
			{
				Files.try_emplace(FoldedPath(Entry.Path), FGameFile{Bound->Archive.get(), &Entry});
			}
		}
	}

	std::optional<FGameFile> FGameFiles::Find(std::string_view Path) const
	{
		const auto Found = Files.find(FoldedPath(Path));
		if (Found == Files.end())
		{
			return std::nullopt;
		}
		return Found->second;
	}

	FTextLanguages FGameFiles::Languages() const
	{
		FTextLanguages All{FoundLanguages(Release), BoundLanguage};
		All.Offered.insert(All.Offered.end(), Release.Elsewhere.begin(), Release.Elsewhere.end());
		std::ranges::sort(All.Offered);
		return All;
	}

	bool FGameFiles::Has(std::string_view Path) const { return Files.contains(FoldedPath(Path)) || (Mods != nullptr && Mods->Has(Path)); }

	TResult<std::vector<uint8>> FGameFiles::Read(std::string_view Path) const
	{
		const FReading Reading(WhileReading);
		if (const FByteSourcePtr Own = Mods != nullptr ? Mods->Find(Path) : nullptr)
		{
			return ReadBytes(*Own, 0, Own->Size());
		}
		const std::optional<FGameFile> File = Find(Path);
		if (!File)
		{
			return MakeError(std::string(Path) + " is in none of the game's archives");
		}
		return File->Archive->Read(*File->Entry);
	}

	TResult<FByteSourcePtr> FGameFiles::OpenStored(std::string_view Path) const
	{
		if (FByteSourcePtr Own = Mods != nullptr ? Mods->Find(Path) : nullptr)
		{
			return Own;
		}
		const std::optional<FGameFile> File = Find(Path);
		if (!File)
		{
			return MakeError(std::string(Path) + " is in none of the game's archives");
		}
		return File->Archive->OpenStored(*File->Entry);
	}

	TResult<std::vector<FTexture>> FGameFiles::ReadPictures(std::string_view Path) const
	{
		const FReading Reading(WhileReading);
		const auto Bytes = Read(Path);
		if (!Bytes)
		{
			return Bytes.Error();
		}
		auto Pictures = ReadFtex(*Bytes);
		if (!Pictures)
		{
			return MakeError(std::string(Path) + ": " + Pictures.Error().Message);
		}
		for (const auto& [Number, File] : Mods != nullptr ? Mods->PartsOf(Path, ".png") : FModFiles::FParts())
		{
			const auto Own = ReadBytes(*File, 0, File->Size());
			auto Picture = Own ? ReadPng(*Own) : TResult<FTexture>(Own.Error());
			if (!Picture || Pictures->size() <= Number)
			{
				Mods->Tell(std::string(Path) + "/" + std::to_string(Number) + ".png: " + (Picture ? "the game has no picture of that number there" : Picture.Error().Message));
				continue;
			}
			FTexture& Drawn = (*Pictures)[Number];
			Drawn.Levels.clear();
			Drawn.Instead = std::make_shared<const FTexture>(std::move(*Picture));
		}
		return Pictures;
	}

	TResult<std::vector<std::string>> FGameFiles::ReadMessages(std::string_view Path) const
	{
		const auto Bytes = Read(Path);
		if (!Bytes)
		{
			return Bytes.Error();
		}
		auto Lines = ReadSheetLines(ReleaseId(), Path, *Bytes);
		if (!Lines)
		{
			return MakeError(std::string(Path) + ": " + Lines.Error().Message);
		}
		if (const std::optional<std::string> Text = Mods != nullptr ? Mods->TextOf(Path) : std::nullopt)
		{
			if (const std::optional<FError> Failed = ReadMessageText(*Text, *Lines))
			{
				Mods->Tell(std::string(Path) + "/text.txt: " + Failed->Message);
			}
		}
		GiveLaterNumbers(ReleaseId(), Path, *Lines);
		return Lines;
	}

	FGameFiles::FRecordings FGameFiles::Recordings(std::string_view Path) const
	{
		FRecordings Found;
		for (auto& [Number, File] : Mods != nullptr ? Mods->PartsOf(Path, ".wav") : FModFiles::FParts())
		{
			Found.emplace_back(Number, [Told = Mods, File, Name = std::string(Path) + "/" + std::to_string(Number) + ".wav"]() -> std::optional<FWaveFile>
			{
				const auto Bytes = ReadBytes(*File, 0, File->Size());
				auto Wave = Bytes ? ReadWaveFile(*Bytes) : TResult<FWaveFile>(Bytes.Error());
				if (Wave)
				{
					return std::move(*Wave);
				}
				Told->Tell(Name + ": " + Wave.Error().Message);
				return std::nullopt;
			});
		}
		return Found;
	}
}
