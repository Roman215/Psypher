#include "Games/GameSaves.h"

#include "Formats/ZipArchive.h"
#include "Foundation/PathText.h"
#include "Foundation/SaveArchive.h"
#include "Foundation/WholeFiles.h"
#include "Games/ConsoleSaves.h"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <ctime>
#include <map>
#include <string>
#include <string_view>
#include <system_error>

namespace Psypher
{
	namespace
	{
		/** What the file of the games' record begins with, and the version of what follows. */
		constexpr uint32 RecordMark = 0x524F5350, RecordVersion = 1;

		void Exchange(FSaveArchive& Archive, FGamesRecord& Record)
		{
			Archive.Value(Record.bCleared);
			Archive.Value(Record.RollSeen);
		}

		std::vector<uint8> WriteRecord(FGamesRecord Record)
		{
			FSaveArchive Archive;
			uint32 Mark = RecordMark, Version = RecordVersion;
			Archive.Value(Mark);
			Archive.Value(Version);
			Exchange(Archive, Record);
			return Archive.TakeWritten();
		}

		/** None that can be read: nothing has been done. */
		FGamesRecord ReadRecord(std::span<const uint8> Bytes)
		{
			FSaveArchive Archive(Bytes);
			uint32 Mark = 0, Version = 0;
			Archive.Value(Mark);
			Archive.Value(Version);
			FGamesRecord Record;
			if (Mark != RecordMark || Version != RecordVersion)
			{
				return Record;
			}
			Exchange(Archive, Record);
			return Archive.IsThrough() ? Record : FGamesRecord{};
		}

		/** The record in a file (none, or none that can be read: an empty one). */
		FGamesRecord RecordIn(const std::filesystem::path& File)
		{
			const auto Bytes = ReadWholeFile(File);
			return Bytes && Bytes->has_value() ? ReadRecord(**Bytes) : FGamesRecord{};
		}
		FTrophyRecord TrophiesIn(const std::filesystem::path& File)
		{
			const auto Bytes = ReadWholeFile(File);
			return Bytes && Bytes->has_value() ? FTrophyRecord::Read(**Bytes) : FTrophyRecord{};
		}

		/** A copy's folder, and the date in its name. */
		constexpr const char* BackupsName = "Backups";
		constexpr const char* DatePattern = "%04d-%02d-%02d %02d-%02d-%02d";
		std::string Written(const FSaveDate& Date)
		{
			std::array<char, 80> Text{};
			std::snprintf(Text.data(), Text.size(), DatePattern, Date.Year, Date.Month, Date.Day, Date.Hour, Date.Minute, Date.Second);
			return Text.data();
		}
		std::optional<FSaveDate> DateIn(const std::string& Name)
		{
			constexpr std::array<std::pair<std::size_t, std::size_t>, 6> Figures{{{0, 4}, {5, 2}, {8, 2}, {11, 2}, {14, 2}, {17, 2}}};
			std::array<int32, 6> Read{};
			for (std::size_t Each = 0; Each < Figures.size(); ++Each)
			{
				const auto [First, Many] = Figures[Each];
				if (Name.size() < First + Many) { return std::nullopt; }
				std::from_chars(Name.data() + First, Name.data() + First + Many, Read[Each]);
			}
			const FSaveDate Date{Read[0], Read[1], Read[2], Read[3], Read[4], Read[5]};
			return Written(Date) == Name ? std::optional(Date) : std::nullopt;
		}

		/** The same game, neither of them played on since it was saved. */
		bool IsSame(const FGameSave& A, const FGameSave& B)
		{
			return A.Saved == B.Saved && A.Frames == B.Frames && A.TimesSaved == B.TimesSaved;
		}
		bool IsSame(const Simulation::FClassicSave& A, const Simulation::FClassicSave& B)
		{
			return A.Saved == B.Saved && A.Steps == B.Steps && A.BooksTold == B.BooksTold;
		}

		/** A game from elsewhere and the place it lies in there. */
		template <typename TGame>
		struct TNewGame
		{
			const TGame* Game = nullptr;
			int32 Place = 0;
		};

		/** Each game once that is not among those in the places. */
		template <typename TGame, typename TPlaces, std::size_t Count>
		std::vector<TNewGame<TGame>> NotAmong(const TPlaces& Here, std::span<const FConsoleSave> Saves,
			std::array<std::unique_ptr<TGame>, Count> FConsoleSave::* Mode)
		{
			std::vector<TNewGame<TGame>> New;
			for (const FConsoleSave& Save : Saves)
			{
				for (std::size_t Lies = 0; Lies < Count; ++Lies)
				{
					const TGame* const Game = (Save.*Mode)[Lies].get();
					bool bHere = Game == nullptr
						|| std::ranges::any_of(New, [Game](const TNewGame<TGame>& Other) { return IsSame(*Other.Game, *Game); });
					for (int32 Place = 0; Place < TPlaces::Places && !bHere; ++Place)
					{
						bHere = Here.At(Place) != nullptr && IsSame(*Here.At(Place), *Game);
					}
					if (!bHere)
					{
						New.push_back({Game, static_cast<int32>(Lies)});
					}
				}
			}
			return New;
		}
	}

	FGameSaves::FGameSaves(std::filesystem::path InFolder) : Folder(std::move(InFolder)), Asides(Folder, ""), ClassicGames(Folder)
	{
		Done = RecordIn(RecordFile());
		Won = TrophiesIn(Folder / TrophiesName);
		WonInClassic = TrophiesIn(Folder / ClassicTrophiesName);
		if (const auto Bytes = ReadWholeFile(OptionsFile()); Bytes && Bytes->has_value())
		{
			if (const auto Read = FGameOptions::Read(**Bytes))
			{
				Chosen = *Read;
			}
		}
		uint32 Latest = 0;
		for (int32 Place = 0; Place < Places; ++Place)
		{
			FHeld& Held = Games[static_cast<std::size_t>(Place)];
			const auto Bytes = ReadWholeFile(FileOf(Place));
			if (Bytes && !Bytes->has_value())
			{
				continue;
			}
			auto Game = Bytes ? FGameSave::Read(**Bytes) : TResult<std::unique_ptr<FGameSave>>(Bytes.Error());
			Held.bBroken = !Game;
			if (!Game)
			{
				continue;
			}
			Held.Game = std::move(*Game);
			if (Latest <= Held.Game->Order)
			{
				Latest = Held.Game->Order;
				LastPlace = Place;
			}
		}
	}

	std::optional<FError> FGameSaves::Save(int32 Place, FGameSave& Game, const FSaveDate& Now)
	{
		auto Kept = std::make_unique<FGameSave>(Game);
		Kept->Saved = Now;
		Kept->TimesSaved = std::min(Kept->TimesSaved + 1, FGameSave::MostSaves);
		if (auto Failed = Put(Place, std::move(Kept)))
		{
			return Failed;
		}
		Game.Saved = Now;
		Game.TimesSaved = At(Place)->TimesSaved;
		Game.Order = At(Place)->Order;
		return std::nullopt;
	}

	std::optional<FError> FGameSaves::SaveQuick(const FGameSave& Game, bool bInBook, const FSaveDate& Now)
	{
		return Asides.Save(FAside::AtOnce, Game, bInBook ? uint8{1} : uint8{0}, Now);
	}

	std::optional<FError> FGameSaves::SaveOnItsOwn(const FGameSave& Game, bool bInBook, const FSaveDate& Now, bool bWon)
	{
		return Asides.SaveNext(Game, bInBook ? uint8{1} : uint8{0}, Now, bWon);
	}

	FGameSaves::FQuick FGameSaves::Aside(int32 Which) const
	{
		const FAside::FHeld& Held = Asides.At(Which);
		return Held.Game != nullptr ? FQuick{std::make_unique<FGameSave>(*Held.Game), Held.Where != 0} : FQuick{};
	}

	std::optional<FError> FGameSaves::Put(int32 Place, std::unique_ptr<FGameSave> Game)
	{
		Game->Order = 0;
		for (const FHeld& Held : Games)
		{
			Game->Order = std::max(Game->Order, Held.Game ? Held.Game->Order + 1 : 0);
		}
		if (auto Failed = ReplaceWholeFile(FileOf(Place), Game->Write()))
		{
			return Failed;
		}
		Games[static_cast<std::size_t>(Place)] = {std::move(Game), false};
		LastPlace = Place;
		return std::nullopt;
	}

	TResult<bool> FGameSaves::Add(const FGameSave& Game, int32 Wanted)
	{
		const auto IsEmpty = [](const FHeld& Held) { return Held.Game == nullptr && !Held.bBroken; };
		const auto Own = Games.begin() + Wanted;
		const auto Empty = IsEmpty(*Own) ? Own : std::ranges::find_if(Games, IsEmpty);
		if (Empty == Games.end())
		{
			return false;
		}
		const int32 Before = LastPlace;
		if (auto Failed = Put(static_cast<int32>(Empty - Games.begin()), std::make_unique<FGameSave>(Game)))
		{
			return *Failed;
		}
		if (0 <= Before)
		{
			if (auto Failed = Put(Before, std::make_unique<FGameSave>(*At(Before))))
			{
				return *Failed;
			}
		}
		return true;
	}

	int32 FGameSaves::CountNew(std::span<const FConsoleSave> Saves) const
	{
		return static_cast<int32>(NotAmong(*this, Saves, &FConsoleSave::Refined).size()
			+ NotAmong(ClassicGames, Saves, &FConsoleSave::Classic).size());
	}

	FBroughtGames FGameSaves::Bring(std::span<const FConsoleSave> Saves)
	{
		FBroughtGames Brought;
		const auto AddEach = [&Brought](auto& Places, auto New)
		{
			// Those saved last come first: they are the ones to have a place, and where none has been played here yet the
			// very last is gone on with.
			std::ranges::stable_sort(New, std::ranges::greater{}, [](const auto& Each) { return Each.Game->Saved; });
			for (const auto& Each : New)
			{
				const TResult<bool> Added = Places.Add(*Each.Game, Each.Place);
				if (!Added)
				{
					Brought.bFailed = true;
					return;
				}
				++(*Added ? Brought.Added : Brought.NoPlace);
			}
		};
		AddEach(*this, NotAmong(*this, Saves, &FConsoleSave::Refined));
		AddEach(ClassicGames, NotAmong(ClassicGames, Saves, &FConsoleSave::Classic));

		FGamesRecord Both = Done;
		for (const FConsoleSave& Save : Saves) { Both.Join(Save.Record); }
		if (Both != Done && KeepRecord(Both))
		{
			Brought.bFailed = true;
		}
		return Brought;
	}

	void FGamesRecord::Join(const FGamesRecord& Other)
	{
		bCleared = bCleared || Other.bCleared;
		for (std::size_t Roll = 0; Roll < RollSeen.size(); ++Roll) { RollSeen[Roll] = RollSeen[Roll] || Other.RollSeen[Roll]; }
	}

	std::vector<std::string> FGameSaves::GameNames()
	{
		std::vector<std::string> Names;
		for (int32 Place = 0; Place < Places; ++Place) { Names.push_back(NameOf(Place)); }
		for (int32 Place = 0; Place < FClassicSaves::Places; ++Place) { Names.push_back(FClassicSaves::NameOf(Place)); }
		for (int32 Which = 0; Which < FAside::Count; ++Which)
		{
			Names.push_back(FAside::NameOf("", Which));
			Names.push_back(FClassicSaves::FAside::NameOf(FClassicSaves::Prefix, Which));
		}
		return Names;
	}

	std::vector<std::string> FGameSaves::CopiedNames()
	{
		std::vector<std::string> Names = GameNames();
		Names.insert(Names.end(), {OptionsName, RecordName, TrophiesName, ClassicTrophiesName});
		return Names;
	}

	std::filesystem::path FGameSaves::BackupOf(const FSaveDate& Made) const { return Folder / BackupsName / Written(Made); }

	std::vector<FSaveDate> FGameSaves::Backups() const
	{
		std::vector<FSaveDate> Made;
		std::error_code Error;
		for (const auto& Entry : std::filesystem::directory_iterator(Folder / BackupsName, Error))
		{
			const std::optional<FSaveDate> Date = DateIn(PathText(Entry.path().filename()));
			if (Date && Entry.is_directory(Error)) { Made.push_back(*Date); }
		}
		std::ranges::sort(Made, std::ranges::greater{});
		return Made;
	}

	TResult<EBackedUp> FGameSaves::BackUp(const FSaveDate& Now) const
	{
		const std::filesystem::path Into = BackupOf(Now);
		const std::vector<std::string> Names = CopiedNames();
		const std::size_t OfGames = GameNames().size();
		std::vector<std::pair<std::string, std::vector<uint8>>> Kept;
		for (std::size_t Each = 0; Each < Names.size(); ++Each)
		{
			if (Each == OfGames && Kept.empty()) { return EBackedUp::Nothing; }
			auto Bytes = ReadWholeFile(Folder / Names[Each]);
			if (!Bytes) { return Bytes.Error(); }
			if (Bytes->has_value()) { Kept.emplace_back(Names[Each], std::move(**Bytes)); }
		}
		for (const auto& [Name, Bytes] : Kept)
		{
			if (auto Failed = ReplaceWholeFile(Into / Name, Bytes)) { return *Failed; }
		}
		return EBackedUp::Done;
	}

	FPackedGames FGameSaves::Pack(const FSaveDate& Backup) const
	{
		const std::string Within = Written(Backup);
		std::vector<FZippedFile> Files;
		for (const std::string& Name : CopiedNames())
		{
			auto Bytes = ReadWholeFile(BackupOf(Backup) / Name);
			if (!Bytes) { return {EBackedUp::Failed, {}, {}}; }
			if (Bytes->has_value()) { Files.push_back({Within + "/" + Name, std::move(**Bytes)}); }
		}
		return {EBackedUp::Done, "Psypher saves " + Within + ".zip", WriteZip(Files)};
	}

	TResult<int32> FGameSaves::Unpack(FByteSourcePtr Bytes, const FSaveDate& Now) const
	{
		/** More than any of them holds. */
		constexpr uint64 Largest = uint64{1} << 24;
		const auto Zip = FZipArchive::Open(std::move(Bytes));
		if (!Zip) { return Zip.Error(); }
		const std::vector<std::string> Copied = CopiedNames(), OfGames = GameNames();
		struct FCopy
		{
			std::vector<std::pair<std::string, std::vector<uint8>>> Files;
			bool bGames = false, bBroken = false;
		};
		std::map<std::string, FCopy> Copies;
		for (const FZipEntry& Entry : Zip->Entries())
		{
			const std::size_t Slash = Entry.Path.find_last_of('/');
			const std::string Name = Entry.Path.substr(Slash + 1);
			if (std::ranges::find(Copied, Name) == Copied.end() || Largest < Entry.Size) { continue; }
			FCopy& Into = Copies[Slash != std::string::npos ? Entry.Path.substr(0, Slash) : ""];
			auto File = Zip->Read(Entry);
			if (!File) { return File.Error(); }
			if (std::ranges::find(OfGames, Name) != OfGames.end())
			{
				Into.bGames = true;
				const auto IsAside = [&Name](const std::string& Prefix) { return Name.starts_with(Prefix + "Auto") || Name.starts_with(Prefix + "Quick"); };
				const bool bReads = IsAside(FClassicSaves::Prefix) ? FClassicSaves::FAside::Reads(*File) : IsAside("") ? FAside::Reads(*File)
					: Name.starts_with(FClassicSaves::Prefix) ? static_cast<bool>(Simulation::FClassicSave::Read(*File)) : static_cast<bool>(FGameSave::Read(*File));
				Into.bBroken = Into.bBroken || !bReads;
			}
			Into.Files.emplace_back(Name, std::move(*File));
		}
		int32 Taken = 0;
		bool bNow = false;
		for (const auto& [Path, Copy] : Copies)
		{
			const std::optional<FSaveDate> Made = DateIn(Path.substr(Path.find_last_of('/') + 1));
			if (!Copy.bGames || Copy.bBroken || (!Made && std::exchange(bNow, true))) { continue; }
			for (const auto& [Name, File] : Copy.Files)
			{
				if (auto Failed = ReplaceWholeFile(BackupOf(Made.value_or(Now)) / Name, File)) { return *Failed; }
			}
			++Taken;
		}
		return Taken;
	}

	std::optional<FError> FGameSaves::GoBackTo(const FSaveDate& Backup, const FSaveDate& Now)
	{
		const std::filesystem::path From = BackupOf(Backup);
		using FFiles = std::vector<std::pair<std::string, std::optional<std::vector<uint8>>>>;
		const auto Read = [](const std::filesystem::path& In) -> TResult<FFiles>
		{
			FFiles Files;
			for (const std::string& Name : GameNames())
			{
				auto Bytes = ReadWholeFile(In / Name);
				if (!Bytes) { return Bytes.Error(); }
				Files.emplace_back(Name, std::move(*Bytes));
			}
			return Files;
		};
		const auto Put = [this](const FFiles& Files) -> std::optional<FError>
		{
			for (const auto& [Name, Bytes] : Files)
			{
				if (Bytes)
				{
					if (auto Failed = ReplaceWholeFile(Folder / Name, *Bytes)) { return Failed; }
					continue;
				}
				std::error_code Error;
				std::filesystem::remove(Folder / Name, Error);
				if (Error) { return MakeError("the file " + Name + " cannot be deleted: " + Error.message()); }
			}
			return std::nullopt;
		};
		const TResult<FFiles> There = Read(From), Here = Read(Folder);
		if (!There) { return There.Error(); }
		if (!Here) { return Here.Error(); }
		if (std::ranges::none_of(*There, [](const auto& File) { return File.second.has_value(); }))
		{
			return MakeError("the backup " + PathText(From) + " holds no saved game");
		}
		if (const TResult<EBackedUp> Made = BackUp(Now); !Made) { return Made.Error(); }
		if (auto Failed = Put(*There))
		{
			// As much of them as can be is as it was.
			(void)Put(*Here);
			return Failed;
		}
		FGameSaves Anew(Folder);
		Asides = std::move(Anew.Asides);
		Games = std::move(Anew.Games);
		ClassicGames = std::move(Anew.ClassicGames);
		LastPlace = Anew.LastPlace;
		FGamesRecord Both = Done;
		Both.Join(RecordIn(From / RecordName));
		if (Both != Done) { (void)KeepRecord(Both); }
		for (const auto& [Of, Name] : {std::pair{EArchiveSet::Refined, TrophiesName}, std::pair{EArchiveSet::Classic, ClassicTrophiesName}})
		{
			FTrophyRecord All = Trophies(Of);
			All.Join(TrophiesIn(From / Name));
			if (All.Write() != Trophies(Of).Write()) { (void)KeepTrophies(All, Of); }
		}
		return std::nullopt;
	}

	std::optional<FError> FGameSaves::Delete(int32 Place)
	{
		std::error_code Error;
		const std::filesystem::path File = FileOf(Place);
		std::filesystem::remove(File, Error);
		if (Error)
		{
			return MakeError("the file " + PathText(File) + " cannot be deleted: " + Error.message());
		}
		Games[static_cast<std::size_t>(Place)] = {};
		LastPlace = LastPlace == Place ? -1 : LastPlace;
		return std::nullopt;
	}

	std::optional<FError> FGameSaves::KeepOptions(const FGameOptions& Options)
	{
		Chosen = Options;
		return ReplaceWholeFile(OptionsFile(), Options.Write());
	}

	std::optional<FError> FGameSaves::KeepRecord(const FGamesRecord& Record)
	{
		Done = Record;
		return ReplaceWholeFile(RecordFile(), WriteRecord(Record));
	}

	std::optional<FError> FGameSaves::KeepTrophies(const FTrophyRecord& Trophies, EArchiveSet Of)
	{
		const bool bClassic = Of == EArchiveSet::Classic;
		(bClassic ? WonInClassic : Won) = Trophies;
		return ReplaceWholeFile(Folder / (bClassic ? ClassicTrophiesName : TrophiesName), Trophies.Write());
	}

	std::vector<int32> FGameSaves::EarnTrophies(const FTrophySet& Asked, EArchiveSet Of)
	{
		if (Asked.none()) { return {}; }
		FTrophyRecord Record = Trophies(Of);
		std::vector<int32> New = Record.Earn(Asked, Now());
		// Held for as long as the game runs even when the file cannot be written.
		if (!New.empty()) { (void)KeepTrophies(Record, Of); }
		return New;
	}

	bool FGameSaves::HasCleared() const
	{
		return Done.bCleared || std::any_of(Games.begin(), Games.end(), [](const FHeld& Held) { return Held.Game && Held.Game->bCleared(); });
	}

	std::string FGameSaves::NameOf(int32 Place)
	{
		const std::string Number = std::to_string(Place + 1);
		return "Game" + std::string(2 - std::min<std::size_t>(Number.size(), 2), '0') + Number + ".save";
	}

	FSaveDate FGameSaves::Now()
	{
		const std::time_t Seconds = std::time(nullptr);
		std::tm Local{};
#if defined(_WIN32)
		localtime_s(&Local, &Seconds);
#else
		localtime_r(&Seconds, &Local);
#endif
		return {Local.tm_year + 1900, Local.tm_mon + 1, Local.tm_mday, Local.tm_hour, Local.tm_min, Local.tm_sec};
	}

	FSavePlaces::FSavePlaces(FGameSaves& InSaves, std::unique_ptr<FGameSave>& InGame) : Saves(InSaves), Game(InGame) { Remember(); }

	FSavePlaces::~FSavePlaces() = default;

	void FSavePlaces::Remember() { Before = Game != nullptr ? std::make_unique<FGameSave>(*Game) : nullptr; }

	bool FSavePlaces::Save(int32 Place)
	{
		if (KeepsBook)
		{
			KeepsBook();
		}
		if (Saves.Save(Place, *Game, FGameSaves::Now()))
		{
			return false;
		}
		Own = Place;
		Remember();
		return true;
	}

	bool FSavePlaces::Load(int32 Place)
	{
		const FGameSave* Saved = Saves.At(Place);
		if (Saved == nullptr)
		{
			return false;
		}
		Game = std::make_unique<FGameSave>(*Saved);
		Saves.Loaded(Place);
		Saves.LastStays();
		Own = Place;
		Remember();
		return true;
	}

	bool FSavePlaces::Delete(int32 Place)
	{
		if (Saves.Delete(Place))
		{
			return false;
		}
		Own = Own == Place ? -1 : Own;
		return true;
	}

	void FSavePlaces::ForgetTrophies()
	{
		// Let go for as long as the game runs even when the file cannot be written.
		(void)Saves.KeepTrophies({});
	}

	FConsoleGames FSavePlaces::FindConsoleGames()
	{
		OfConsoles = std::make_unique<FConsoleSaveSearch>(FindConsoleSaves(Saves.GamesFolder()));
		return Told();
	}

	FConsoleGames FSavePlaces::LookIn(std::span<const FGivenFile> Picked)
	{
		OfConsoles = std::make_unique<FConsoleSaveSearch>(FindConsoleSaves(Picked));
		int32 Copies = 0;
		for (const FGivenFile& Each : Picked)
		{
			const TResult<int32> Taken = Each.Bytes != nullptr ? Saves.Unpack(Each.Bytes, FGameSaves::Now()) : TResult<int32>(0);
			Copies += Taken ? *Taken : 0;
		}
		return OfConsoles->Found.empty() && 0 < Copies ? FConsoleGames{FConsoleGames::EFound::Backup} : Told();
	}

	FConsoleGames FSavePlaces::Told() const
	{
		using enum FConsoleGames::EFound;
		if (OfConsoles->Found.empty())
		{
			return {OfConsoles->bLocked ? Locked : None};
		}
		const int32 Missing = Saves.CountNew(OfConsoles->Found);
		return {0 < Missing ? New : Known, Missing};
	}

	FBroughtGames FSavePlaces::BringConsoleGames()
	{
		const std::unique_ptr<FConsoleSaveSearch> Bringing = std::move(OfConsoles);
		return Bringing != nullptr ? Saves.Bring(Bringing->Found) : FBroughtGames{};
	}

	EBackedUp FSavePlaces::BackUp()
	{
		const TResult<EBackedUp> Made = Saves.BackUp(FGameSaves::Now());
		return Made ? *Made : EBackedUp::Failed;
	}

	FPackedGames FSavePlaces::PackUp()
	{
		const FSaveDate Now = FGameSaves::Now();
		const TResult<EBackedUp> Made = Saves.BackUp(Now);
		return !Made ? FPackedGames{EBackedUp::Failed, {}, {}} : *Made == EBackedUp::Done ? Saves.Pack(Now) : FPackedGames{};
	}

	bool FSavePlaces::GoBackTo(const FSaveDate& Backup) { return !Saves.GoBackTo(Backup, FGameSaves::Now()); }

	bool FSavePlaces::WriteAside(const std::function<std::optional<FError>(const FGameSave&)>& Writes)
	{
		const FGameSave Stood = *Game;
		if (KeepsBook)
		{
			KeepsBook();
		}
		const bool bSaved = !Writes(*Game);
		*Game = Stood;
		return bSaved;
	}

	bool FSavePlaces::SaveQuick(bool bInItsBook)
	{
		return WriteAside([&](const FGameSave& Now) { return Saves.SaveQuick(Now, bInItsBook, FGameSaves::Now()); });
	}

	bool FSavePlaces::SaveOnItsOwn(bool bInItsBook, bool bWon)
	{
		return WriteAside([&](const FGameSave& Now) { return Saves.SaveOnItsOwn(Now, bInItsBook, FGameSaves::Now(), bWon); });
	}

	bool FSavePlaces::GoOnWith(const TSavedGame<FGameSave>& Saved)
	{
		if (Saved.As == ESavedAs::InPlace)
		{
			bInBook = true;
			return Load(Saved.Number);
		}
		FGameSaves::FQuick Aside = Saves.Aside(Saved.Number);
		if (Aside.Game == nullptr)
		{
			return false;
		}
		bInBook = Aside.bInBook;
		TakeUp(std::move(Aside.Game));
		return true;
	}

	void FSavePlaces::TakeUp(std::unique_ptr<FGameSave> Taken)
	{
		Game = std::move(Taken);
		Saves.LastStays();
		Own = -1;
		for (int32 Place = 0; Place < FGameSaves::Places; ++Place)
		{
			// The place it was last saved to, if nothing else has been since.
			const FGameSave* const Saved = Saves.At(Place);
			if (Saved != nullptr && Game->TimesSaved != 0 && Saved->Order == Game->Order) { Own = Place; }
		}
		Remember();
	}

	void FSavePlaces::Begin()
	{
		Game = std::make_unique<FGameSave>();
		Saves.LastStays();
		Own = -1;
		Remember();
	}

	void FSavePlaces::BeginAgain(int32 Place)
	{
		Game = std::make_unique<FGameSave>(*Saves.At(Place));
		Game->BeginAgain();
		Saves.LastStays();
		Own = Place;
		Remember();
	}

	void FSavePlaces::PutBack()
	{
		const int32 Last = Game->LastBook;
		*Game = *Before;
		Saves.LastStays();
		// A book that does not lie there yet was not played last.
		const bool bLies = Last <= 0 || Game->Flags.test(GameFlag::BookLies + static_cast<std::size_t>(Last));
		Game->LastBook = bLies ? Last : -1;
	}
}
