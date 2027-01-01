#include "Games/GameLibrary.h"

#include "Formats/DiscImage.h"
#include "Formats/TrophyPack.h"
#include "Foundation/PathText.h"
#include "Foundation/Sha1.h"
#include "Games/ProgramLetters.h"
#include "Platforms/PlayStation4/Package.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <iterator>
#include <optional>
#include <string>
#include <system_error>
#include <utility>

namespace Psypher
{
	namespace
	{
		struct FKnownArchive
		{
			FArchiveRole Role;
			/** The SHA-1 of the archive's table of contents as stored. */
			std::string_view TableOfContents;
		};

		using enum EReleaseId;
		using enum EArchiveSet;
		using enum ELanguage;

		constexpr std::array KnownArchives{
			FKnownArchive{{PlayStation3America, Shared, English, 0}, "2f809d417be5e135eb95c3398ff721ba0061d3cd"},
			FKnownArchive{{PlayStation3America, Classic, English, 0}, "22646ad56a4b250b6a84e0ff94e72c00612aa2f9"},
			FKnownArchive{{PlayStation3America, Refined, English, 0}, "5a73344e01e128b80db7ba271a6b549133ca3b07"},
			FKnownArchive{{PlayStation4Europe, Shared, English, 0}, "03bcbf9cc0b1fa581ef0bf48563cc2066a41dd95"},
			FKnownArchive{{PlayStation4Europe, Classic, English, 0}, "c973f0821f996dc1248a8df74b4cefc9d72a3c76"},
			FKnownArchive{{PlayStation4Europe, Refined, English, 0}, "b6818a547e08b5b3f9482b1bb4516f048bfcea35"},
			FKnownArchive{{PlayStation4Europe, Shared, German, 0}, "b9a1e8a9c4421439467ce14247d3c873d79dcc0e"},
			FKnownArchive{{PlayStation4Europe, Classic, German, 0}, "a8a198ec414e4a6d8cbbb146eb23701fc944e5fe"},
			FKnownArchive{{PlayStation4Europe, Refined, German, 0}, "c5954b0da744d660ce83818b65fc2327356b2deb"},
			FKnownArchive{{PlayStation4Europe, Shared, Spanish, 0}, "e9df44d7c43131abf51eb5e815ea4e1096e89e92"},
			FKnownArchive{{PlayStation4Europe, Classic, Spanish, 0}, "54aef0afae72fc953db30f5f2a46f4a154c8a79f"},
			FKnownArchive{{PlayStation4Europe, Refined, Spanish, 0}, "1c5be177ba1dd1829db9fc4f69682515c0406261"},
			FKnownArchive{{PlayStation4Europe, Shared, French, 0}, "0639ce26487436b457f81c4d5a849af286962d3a"},
			FKnownArchive{{PlayStation4Europe, Classic, French, 0}, "c50c0ae5fecdcc53eaa58b07262fa858e5e0cfd1"},
			FKnownArchive{{PlayStation4Europe, Refined, French, 0}, "13136653fb0185081e31695466910e7f8a7523ef"},
			FKnownArchive{{PlayStation4Europe, Shared, Italian, 0}, "33172072bca7f37c9d075f0cd13ab3798746d65c"},
			FKnownArchive{{PlayStation4Europe, Classic, Italian, 0}, "34d2ba1f48e52cf91feaecb90b4438e1c648f25c"},
			FKnownArchive{{PlayStation4Europe, Refined, Italian, 0}, "53cb7ce956ce595088cceb575439c2fdf3307bb9"},
			FKnownArchive{{PlayStation4Europe, Classic, English, 1}, "01f460b0c8e8054c04ec9f95b0d11a01d773d836"},
			FKnownArchive{{PlayStation4Europe, Refined, English, 1}, "e6b908ecd417d4880d03ce5ad98c34bcfe8e67c0"},
			FKnownArchive{{PlayStation4Europe, Classic, German, 1}, "c94e4b58115244d40f288f44ee11fb78d5d47025"},
			FKnownArchive{{PlayStation4Europe, Refined, German, 1}, "2aaa96b94f4eb4fffb4b6c32190ce10a2c07ff56"},
			FKnownArchive{{PlayStation4Europe, Classic, Spanish, 1}, "ed3c24443edccb347f3e574ffdd7aba79e1b4e1a"},
			FKnownArchive{{PlayStation4Europe, Refined, Spanish, 1}, "1a7c3194bcedeacdc9fccb5a1e9b0ea14ecae409"},
			FKnownArchive{{PlayStation4Europe, Classic, French, 1}, "d965136dae5c3f015abff0cc28a48dfee1fbf994"},
			FKnownArchive{{PlayStation4Europe, Refined, French, 1}, "c0f98e3ff2005f125b722b7e711b79515853489b"},
			FKnownArchive{{PlayStation4Europe, Classic, Italian, 1}, "fbe10c4261b75f43a4f251477b414dfe71ec65e7"},
			FKnownArchive{{PlayStation4Europe, Refined, Italian, 1}, "59bbac8eb5b27166cc3515f907b3e328c7e84daa"},
			FKnownArchive{{PlayStation4Japan, Shared, Japanese, 0}, "a93c7ea315204f5b5fdbaaade377d1360d8cb193"},
			FKnownArchive{{PlayStation4Japan, Classic, Japanese, 0}, "8e995fc88de9e28da34adb0cf03094898289727d"},
			FKnownArchive{{PlayStation4Japan, Classic, Japanese, 0, 1}, "04373527bedb9385a633a60e8cca066eaed4349c"},
			FKnownArchive{{PlayStation4Japan, Refined, Japanese, 0}, "b02ecc80c54b25bf6d2152446c137aff3355f3c1"},
			FKnownArchive{{PlayStation4Japan, Classic, Japanese, 1}, "4e6f0ec403522f7ad5c5e3675a6a575881f77e98"},
			FKnownArchive{{PlayStation4Japan, Refined, Japanese, 1}, "bb8ff94613a868ee53a3b9a74871144ee57cbcac"},
			FKnownArchive{{PlayStation4America, Shared, English, 0}, "06aad5599a41bead0db42b5db49a35a0a9987919"},
			FKnownArchive{{PlayStation4America, Classic, English, 0}, "9e042c9b4177f93bc5c74db59e526755a5171d0e"},
			FKnownArchive{{PlayStation4America, Refined, English, 0}, "6f29c6a8ced35d2cf783a8518308cabcc5451f17"},
			FKnownArchive{{PlayStation4America, Refined, English, 1}, "50520e99d920b760dd625fcf998c32d62de5888d"},
		};

		/** An archive of a release no copy of which was at hand: it is known by its name alone. */
		struct FNamedArchive
		{
			std::string_view Name;
			FArchiveRole Role;
		};
		constexpr std::array NamedArchives{FNamedArchive{"odin2_bt_cn.cpk", {PlayStation4HongKong, Shared, Chinese, 0}},
			FNamedArchive{"odin2_or_cn.cpk", {PlayStation4HongKong, Classic, Chinese, 0}},
			FNamedArchive{"odin2_re_cn.cpk", {PlayStation4HongKong, Refined, Chinese, 0}}};
		/** What a copy sold in Asia has beside those. */
		constexpr std::array<std::string_view, 3> KoreanArchives{"odin2_bt_ko.cpk", "odin2_or_ko.cpk", "odin2_re_ko.cpk"};

		constexpr std::array AmericanLanguages{English};
		constexpr std::array EuropeanLanguages{English, French, German, Italian, Spanish};
		constexpr std::array JapaneseLanguages{Japanese};
		constexpr std::array ChineseLanguages{Chinese};

		/** A file that may be one of the archives, as the folder's walk finds it. */
		struct FCandidate
		{
			std::filesystem::path Path;
			std::string PathInPackage;
			FByteSourcePtr Bytes;
		};

		bool HasExtension(std::string_view Name, std::string_view Extension)
		{
			return Name.size() >= Extension.size()
				&& std::equal(Extension.begin(), Extension.end(), Name.end() - static_cast<std::ptrdiff_t>(Extension.size()),
					[](char Wanted, char Found) { return Wanted == std::tolower(static_cast<unsigned char>(Found)); });
		}

		/** A file that may be the pack of the game's trophies. */
		struct FTrophyCandidate
		{
			std::filesystem::path Path;
			FByteSourcePtr Bytes;
		};

		/** A PS4 game's program, and the package or the folder it lies in, its archives beside it. */
		struct FProgramCandidate
		{
			std::filesystem::path In;
			FByteSourcePtr Bytes;
		};
		constexpr std::string_view ProgramFile = "eboot.bin";

		/** The archives a PS4 package holds, its trophies and its program; a remark when the file is no package this can open. */
		void AddPackage(const std::filesystem::path& Path, FByteSourcePtr Bytes, std::vector<FCandidate>& Candidates, std::vector<FTrophyCandidate>& Trophies,
			std::vector<FProgramCandidate>& Programs, std::vector<std::string>& Remarks)
		{
			const TResult<PlayStation4::FPackage> Package = PlayStation4::FPackage::Open(std::move(Bytes), NameText(Path));
			if (!Package)
			{
				Remarks.push_back(Package.Error().Message + ".");
				return;
			}
			for (const PlayStation4::FPfsFile& File : Package->Files())
			{
				if (HasExtension(File.Path, ".cpk"))
				{
					Candidates.push_back(FCandidate{Path, File.Path, Package->OpenFile(File)});
				}
			}
			if (const PlayStation4::FPfsFile* const Program = Package->Find(ProgramFile))
			{
				Programs.push_back({Path, Package->OpenFile(*Program)});
			}
			if (Package->TrophyPack() != nullptr)
			{
				Trophies.push_back({Path, Package->TrophyPack()});
			}
		}

		/** The archives a disc's image holds, and its trophies; a remark when it is none this can read, or has none. */
		void AddDiscImage(const std::filesystem::path& Path, FByteSourcePtr Bytes, std::vector<FCandidate>& Candidates,
			std::vector<FTrophyCandidate>& Trophies, std::vector<std::string>& Remarks)
		{
			constexpr std::string_view ArchiveMark = "CPK ";
			const std::string Name = NameText(Path);
			const TResult<FDiscImage> Image = FDiscImage::Open(std::move(Bytes), Name);
			if (!Image)
			{
				Remarks.push_back(Image.Error().Message + ".");
				return;
			}
			bool bAny = false;
			for (const FDiscFile& File : Image->Files())
			{
				const bool bArchive = HasExtension(File.Path, ".cpk");
				if (!bArchive && !HasExtension(File.Path, ".trp"))
				{
					continue;
				}
				FByteSourcePtr Found = Image->OpenFile(File);
				if (!bArchive)
				{
					Trophies.push_back({Path, std::move(Found)});
					continue;
				}
				// A PS3 disc's files are encrypted, its folders are not: a copy made sector by sector lists files nobody can read.
				const auto Mark = ReadBytes(*Found, 0, ArchiveMark.size());
				if (!Mark || !std::equal(ArchiveMark.begin(), ArchiveMark.end(), Mark->begin()))
				{
					Remarks.push_back(Name + " is still encrypted. Psypher needs the disc image decrypted.");
					return;
				}
				Candidates.push_back(FCandidate{Path, File.Path, std::move(Found)});
				bAny = true;
			}
			if (!bAny)
			{
				Remarks.push_back(Name + " is not from a release Psypher plays.");
			}
		}

		/** How many folders, and at last the file, two paths have in common from the first on. */
		std::ptrdiff_t SharedParts(const std::filesystem::path& A, const std::filesystem::path& B)
		{
			return std::distance(A.begin(), std::mismatch(A.begin(), A.end(), B.begin(), B.end()).first);
		}

		/** Of the packs found that are this game's, a release's: of its console's before the other's, and of those the one that
		 * came the closest to its archives, as every release has one with texts of its own. */
		FByteSourcePtr FindTrophies(std::span<const FTrophyCandidate> Candidates, EPlatform Platform, std::span<const FFoundArchive> Archives)
		{
			FByteSourcePtr Best;
			std::pair<bool, std::ptrdiff_t> BestIs;
			for (const FTrophyCandidate& Candidate : Candidates)
			{
				const auto Pack = ReadBytes(*Candidate.Bytes, 0, Candidate.Bytes->Size());
				if (!Pack || !ReadTrophyPack(*Pack, English))
				{
					continue;
				}
				std::pair<bool, std::ptrdiff_t> Is{TrophyPackPlatform(*Pack) == Platform, 0};
				for (const FFoundArchive& Archive : Archives) { Is.second = std::max(Is.second, SharedParts(Candidate.Path, Archive.Path)); }
				if (Best == nullptr || BestIs < Is)
				{
					Best = Candidate.Bytes;
					BestIs = Is;
				}
			}
			return Best;
		}

		std::string ArchiveName(const std::filesystem::path& Path, const std::string& PathInPackage)
		{
			return PathInPackage.empty() ? NameText(Path) : NameText(Path) + ": " + PathInPackage;
		}

		std::optional<FArchiveRole> Recognize(const FCandidate& Candidate, std::vector<std::string>& Remarks)
		{
			TResult<Cri::FCpkArchive> Archive = Cri::FCpkArchive::Open(Candidate.Bytes, ArchiveName(Candidate.Path, Candidate.PathInPackage));
			if (!Archive)
			{
				Remarks.push_back(Archive.Error().Message + ".");
				return std::nullopt;
			}
			const std::string Digest = FSha1::ToHex(FSha1::Hash(Archive->StoredTableOfContents()));
			for (const FKnownArchive& Known : KnownArchives)
			{
				if (Known.TableOfContents == Digest)
				{
					return Known.Role;
				}
			}
			const std::string Name = Candidate.PathInPackage.empty() ? NameText(Candidate.Path) : NameText(TextPath(Candidate.PathInPackage).filename());
			for (const FNamedArchive& Named : NamedArchives)
			{
				if (Name.size() == Named.Name.size() && HasExtension(Name, Named.Name)) { return Named.Role; }
			}
			if (std::ranges::any_of(KoreanArchives, [&Name](std::string_view Each) { return Name.size() == Each.size() && HasExtension(Name, Each); }))
			{
				const std::string Told = "The game's Korean version is not played yet, only the Chinese one beside it.";
				if (std::ranges::find(Remarks, Told) == Remarks.end()) { Remarks.push_back(Told); }
				return std::nullopt;
			}
			Remarks.push_back(ArchiveName(Candidate.Path, Candidate.PathInPackage) + " is not from a release Psypher plays.");
			return std::nullopt;
		}

		/** The sets a release cannot play without that are not among its archives. */
		std::vector<EArchiveSet> Missing(EReleaseId Release, const std::vector<FFoundArchive>& Archives)
		{
			std::vector<EArchiveSet> Sets;
			const auto Look = [&](const FArchiveRole& Needed)
			{
				if (Needed.Release == Release && Needed.Language == FirstLanguage(Release) && Needed.Update == 0
					&& std::ranges::find(Archives, Needed, &FFoundArchive::Role) == Archives.end() && std::ranges::find(Sets, Needed.Set) == Sets.end())
				{
					Sets.push_back(Needed.Set);
				}
			};
			for (const FKnownArchive& Known : KnownArchives) { Look(Known.Role); }
			for (const FNamedArchive& Named : NamedArchives) { Look(Named.Role); }
			return Sets;
		}

		std::string WhatLacks(EReleaseId Release, const std::vector<FFoundArchive>& Archives, std::span<const EArchiveSet> Sets)
		{
			const std::string Name(ReleaseName(Release));
			if (std::ranges::all_of(Archives, [](const FFoundArchive& Found) { return Found.Role.Update != 0; }))
			{
				return Name + ": only its update is here. The game itself is needed too.";
			}
			std::string Lacking;
			for (const EArchiveSet Set : Sets)
			{
				Lacking += Lacking.empty() ? "" : ", ";
				Lacking += Set == Shared ? "the files both modes share" : Set == Classic ? "Classic mode's files" : "Refined mode's files";
			}
			const char* const End = ReleaseLanguages(Release).size() == 1 ? "." : " (the English ones).";
			return Name + ": not all of it is here. Missing: " + Lacking + End;
		}

		/** The letters a release draws with, and the button that takes in it: the port's own knowledge of them, or what the program
		 * beside its archives has, the latest update's first. */
		std::optional<FError> ReadProgram(FFoundRelease& Entry, std::span<const FProgramCandidate> Programs)
		{
			if (FLettering::Carries(Entry.Release))
			{
				Entry.Letters = FLettering(Entry.Release);
				return std::nullopt;
			}
			std::vector<const FFoundArchive*> Order;
			for (const FFoundArchive& Found : Entry.Archives) { Order.push_back(&Found); }
			std::ranges::stable_sort(Order, std::ranges::greater(), [](const FFoundArchive* Found) { return Found->Role.Update; });
			FError Failed{"its program (" + std::string(ProgramFile) + ") is not beside its archives"};
			for (const FFoundArchive* const Found : Order)
			{
				const std::filesystem::path In = Found->PathInPackage.empty() ? Found->Path.parent_path() : Found->Path;
				const auto Beside = std::ranges::find(Programs, In, &FProgramCandidate::In);
				if (Beside == Programs.end()) { continue; }
				const auto Bytes = ReadBytes(*Beside->Bytes, 0, Beside->Bytes->Size());
				auto Letters = Bytes ? ReadProgramLetters(*Bytes, Entry.Release) : TResult<FLettering>(Bytes.Error());
				if (Letters)
				{
					Entry.Letters = std::move(*Letters);
					Entry.bCrossTakes = ProgramTakesByCross(*Bytes);
					return std::nullopt;
				}
				Failed = Letters.Error();
			}
			return Failed;
		}
	}

	EPlatform ReleasePlatform(EReleaseId Release)
	{
		return Release == PlayStation3America ? EPlatform::PlayStation3 : EPlatform::PlayStation4;
	}

	std::string_view ReleaseName(EReleaseId Release)
	{
		switch (Release)
		{
		case PlayStation3America: return "PlayStation 3 (Americas)";
		case PlayStation4Japan: return "PlayStation 4 (Japan)";
		case PlayStation4America: return "PlayStation 4 (Americas)";
		case PlayStation4HongKong: return "PlayStation 4 (Hong Kong)";
		default: return "PlayStation 4 (Europe)";
		}
	}

	const FFoundRelease* FindNamed(std::span<const FFoundRelease> Releases, std::string_view Name)
	{
		constexpr std::array<std::string_view, ReleaseCount> Names{"ps3", "ps4", "ps4jp", "ps4us", "ps4hk"};
		const auto Found = std::ranges::find_if(Releases, [&](const FFoundRelease& Each)
		{ return Name.empty() || Names[static_cast<std::size_t>(Each.Release)] == Name; });
		return Found != Releases.end() ? &*Found : nullptr;
	}

	std::span<const ELanguage> ReleaseLanguages(EReleaseId Release)
	{
		switch (Release)
		{
		case PlayStation3America:
		case PlayStation4America: return AmericanLanguages;
		case PlayStation4Japan: return JapaneseLanguages;
		case PlayStation4HongKong: return ChineseLanguages;
		default: return EuropeanLanguages;
		}
	}

	std::vector<ELanguage> FoundLanguages(const FFoundRelease& Release)
	{
		std::vector<ELanguage> Whole;
		for (const ELanguage Language : ReleaseLanguages(Release.Release))
		{
			const bool bWhole = std::ranges::all_of(Release.Archives, [&](const FFoundArchive& Each)
			{
				FArchiveRole Twin = Each.Role;
				Twin.Language = Language;
				return Each.Role.Language != FirstLanguage(Release.Release)
					|| std::ranges::find(Release.Archives, Twin, &FFoundArchive::Role) != Release.Archives.end();
			});
			if (bWhole)
			{
				Whole.push_back(Language);
			}
		}
		return Whole;
	}

	ELanguage WantedLanguage(std::optional<ELanguage> Chosen, std::string_view Computers)
	{
		if (Chosen)
		{
			return *Chosen;
		}
		constexpr std::array<std::string_view, LanguageCount> Codes{"en", "fr", "de", "it", "es", "ja", "zh"};
		const auto Own = std::ranges::find(Codes, Computers.substr(0, Computers.find_first_of("-_")));
		return Own != Codes.end() ? static_cast<ELanguage>(Own - Codes.begin()) : English;
	}

	ELanguage LanguageToPlay(const FFoundRelease& Release, std::optional<ELanguage> Chosen, std::string_view Computers)
	{
		return FTextLanguages{FoundLanguages(Release), FirstLanguage(Release.Release)}.Of(WantedLanguage(Chosen, Computers));
	}

	std::vector<const FFoundRelease*> OrderToPlay(std::span<const FFoundRelease> Releases, ELanguage Wanted)
	{
		std::vector<const FFoundRelease*> Order;
		for (const FFoundRelease& Release : Releases) { Order.push_back(&Release); }
		std::ranges::stable_sort(Order, {}, [Wanted](const FFoundRelease* Release)
		{
			const std::vector<ELanguage> Has = FoundLanguages(*Release);
			return std::pair(std::ranges::find(Has, Wanted) == Has.end(), ReleasePlatform(Release->Release) != EPlatform::PlayStation4);
		});
		return Order;
	}

	std::vector<FFoundRelease> FindReleases(const std::filesystem::path& GamesFolder)
	{
		return SearchGames(GamesFolder).Releases;
	}

	FGameSearch SearchGames(const std::filesystem::path& GamesFolder, std::span<const FGivenFile> Given)
	{
		FGameSearch Search;
		std::error_code Error;
		std::vector<FCandidate> Candidates;
		std::vector<FTrophyCandidate> Trophies;
		std::vector<FProgramCandidate> Programs;
		const auto Wanted = [](std::string_view Name)
		{
			return Name == ProgramFile || std::ranges::any_of(std::array<std::string_view, 4>{".cpk", ".pkg", ".iso", ".trp"},
				[Name](std::string_view Each) { return HasExtension(Name, Each); });
		};
		const auto Take = [&](const std::filesystem::path& Path, FByteSourcePtr Bytes)
		{
			const std::string Name = NameText(Path);
			if (HasExtension(Name, ".cpk")) { Candidates.push_back({Path, "", std::move(Bytes)}); }
			else if (HasExtension(Name, ".pkg")) { AddPackage(Path, std::move(Bytes), Candidates, Trophies, Programs, Search.Remarks); }
			else if (HasExtension(Name, ".iso")) { AddDiscImage(Path, std::move(Bytes), Candidates, Trophies, Search.Remarks); }
			else if (HasExtension(Name, ".trp")) { Trophies.push_back({Path, std::move(Bytes)}); }
			else { Programs.push_back({Path.parent_path(), std::move(Bytes)}); }
		};
		for (const FGivenFile& Each : Given)
		{
			if (!Wanted(Each.Name)) { Search.Remarks.push_back(Each.Name + " is no file of the game."); }
			else if (Each.Bytes == nullptr) { Search.Remarks.push_back(Each.Name + " cannot be opened: it has been moved or deleted."); }
			else { Take(TextPath(Each.Name), Each.Bytes); }
		}
		for (auto It = std::filesystem::recursive_directory_iterator(GamesFolder, std::filesystem::directory_options::skip_permission_denied, Error);
			!Error && It != std::filesystem::recursive_directory_iterator(); It.increment(Error))
		{
			if (!It->is_regular_file(Error))
			{
				continue;
			}
			if (!Wanted(NameText(It->path())))
			{
				continue;
			}
			if (TResult<FByteSourcePtr> Bytes = OpenFileSource(It->path()))
			{
				Take(It->path(), std::move(*Bytes));
			}
			else { Search.Remarks.push_back(Bytes.Error().Message + "."); }
		}
		std::ranges::sort(Trophies, {}, &FTrophyCandidate::Path);
		std::sort(Candidates.begin(), Candidates.end(), [](const FCandidate& A, const FCandidate& B) {
			return A.Path != B.Path ? A.Path < B.Path : A.PathInPackage < B.PathInPackage;
		});

		std::vector<FFoundArchive> Archives;
		for (FCandidate& Candidate : Candidates)
		{
			const std::optional<FArchiveRole> Role = Recognize(Candidate, Search.Remarks);
			if (Role && std::ranges::find(Archives, *Role, &FFoundArchive::Role) == Archives.end())
			{
				Archives.push_back(FFoundArchive{*Role, std::move(Candidate.Path), std::move(Candidate.PathInPackage), std::move(Candidate.Bytes)});
			}
		}

		for (const EReleaseId Release : {PlayStation3America, PlayStation4Europe, PlayStation4Japan, PlayStation4America, PlayStation4HongKong})
		{
			FFoundRelease Entry;
			Entry.Release = Release;
			Entry.Letters = Release;
			std::copy_if(Archives.begin(), Archives.end(), std::back_inserter(Entry.Archives), [Release](const FFoundArchive& Archive) { return Archive.Role.Release == Release; });
			if (Entry.Archives.empty())
			{
				continue;
			}
			if (const std::vector<EArchiveSet> Sets = Missing(Release, Entry.Archives); !Sets.empty())
			{
				Search.Remarks.push_back(WhatLacks(Release, Entry.Archives, Sets));
				continue;
			}
			if (const auto Unread = ReadProgram(Entry, Programs))
			{
				Search.Remarks.push_back(std::string(ReleaseName(Release)) + ": " + Unread->Message + ".");
				continue;
			}
			Entry.Trophies = FindTrophies(Trophies, ReleasePlatform(Release), Entry.Archives);
			Search.Releases.push_back(std::move(Entry));
		}
		for (FFoundRelease& Release : Search.Releases)
		{
			const std::vector<ELanguage> Own = FoundLanguages(Release);
			for (const FFoundRelease& Other : Search.Releases)
			{
				std::ranges::copy_if(FoundLanguages(Other), std::back_inserter(Release.Elsewhere), [&](ELanguage Language)
				{
					return std::ranges::find(Own, Language) == Own.end() && std::ranges::find(Release.Elsewhere, Language) == Release.Elsewhere.end();
				});
			}
		}
		return Search;
	}

	TResult<Cri::FCpkArchive> OpenArchive(const FFoundArchive& Archive)
	{
		return Cri::FCpkArchive::Open(Archive.Bytes, ArchiveName(Archive.Path, Archive.PathInPackage));
	}
}
