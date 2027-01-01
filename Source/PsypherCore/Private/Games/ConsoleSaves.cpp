#include "Games/ConsoleSaves.h"

#include "Foundation/PathText.h"
#include "Foundation/WholeFiles.h"
#include "Games/ClassicConsoleSave.h"
#include "Games/Data/ConsoleSaveData.h"

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>
#include <system_error>

namespace Psypher
{
	namespace
	{
		/** The marks of the file and, within it, of the Refined mode's games, whose version follows theirs. */
		constexpr std::string_view FileMark = "OSSD", GamesMark = "OSD2";
		constexpr std::size_t MarkAt = 4, FileVersionAt = 8, FileVersion = 0x2B, Games = 0x20400, GamesVersionAt = 8;
		constexpr uint32 GamesVersion = 0xF;
		/** The Refined mode's: ten games, then what has been done in any of them. */
		constexpr std::size_t FirstGame = 0x10, EachGame = 0x18610, Done = 0xF3CB0, FirstRoll = 0xF3CB4, WholeRoll = 0xF3CB8;

		/** A game's fields. */
		namespace Game
		{
			constexpr std::size_t Frames = 0x20, BookFrames = 0x24, LastBattlesFrames = 0x38, Date = 0x3C, TimesSaved = 0x5C, MandragoraBlows = 0x80,
				PhozonsTaken = 0x84;
			constexpr std::size_t Counts = 0x1800, LastBattle = 0x1804, Sent = 0x1805, LastActShown = 0x18C8, Grades = 0x1A00;
			constexpr std::size_t Bits = 0x2000, BitCount = 160 * 32, Characters = 0x2280, EachCharacter = 0x44E0;
			constexpr std::size_t Tutorials = 0x17AE4, BeforeIndexed = 0x17AFB, Skills = 0x17AFC, Hints = 0x18364, GuardReminders = 0x183FA,
				Difficulty = 0x18465, TextFound = 0x184C5, TextCopies = 0x18568;
		}

		/** What the characters share of their skills, from Game::Skills on. */
		namespace Skills
		{
			constexpr std::size_t Pending = 0xBE, Order = 0x17C, Marks = 0x2F8, Shortcuts = 0x3B8, EachCharacter = 0xF0, EachShortcut = 12;
		}

		/** Bits that are the whole game's, not one of the story's flags. */
		namespace GameBit
		{
			constexpr std::size_t WholeBag = 1, CookGreeted = 0x16, CookThanked = 0x1B;
		}

		/** A character's fields. */
		namespace Hers
		{
			constexpr std::size_t Level = 0x190, Experience = 0x194, HitPoints = 0x198, PhozonPoints = 0x19C, Stock = 0x1A0, EatenHitPoints = 0x1A4,
				SkillPoints = 0x1AC, FirstPower = 0x1B0, FirstHolds = 0x1C0, SecondHolds = 0x1C4, SecondPower = 0x1C8, KeptHeal = 0x1CC,
				SparksOfOne = 0x1E8, SparksOfOther = 0x1EC;
			constexpr std::size_t Chapter = 0x1F0, Act = 0x1F4, Round = 0x1F8, Stage = 0x1FC, Place = 0x200, Facing = 0x208, Furthest = 0x20C,
				Gold = 0x210, Worn = 0x218, CameFrom = 0x224, PlaceShown = 0x230, ToldChapter = 0x258, ToldAct = 0x25C;
			constexpr std::size_t DishesEaten = 0x600, SmallKeys = 0x646, ActShown = 0x64E;
			constexpr std::size_t Bits = 0x800, AreaMapBits = 6, OwnFlagBit = 14, EquipmentBits = 0x40, PlayedBit = 0xC0, ChapterBegunBit = 0xC1;
			constexpr std::size_t RoundMemory = 0x900, Bag = 0x1898, BagRecords = 128, Box = 0x289C, BoxRecords = 168, MenuTop = 0x3DA1,
				MenuRow = 0x3DA2, Effects = 0x3DA8, EffectCount = 66, EachEffect = 0x1C;
			/** The effects whose circle has sparks left of it. */
			constexpr int32 OneCircle = 0x11, OtherCircle = 0x10;
		}

		/** What her round remembers, from Hers::RoundMemory on. */
		namespace Remembered
		{
			constexpr std::size_t Won = 0, Counts = 4, Things = 0x204, EachThing = 0x30, Next = 0xE04, Round = 0xE08, Items = 0xE0C, Grown = 0xF90,
				GrownStages = 64;
		}

		constexpr std::size_t EachItem = 0x20;

		/** Items' and recipes' counts lie among other bytes of the game's: the first and the last of them. */
		constexpr std::array<std::array<std::size_t, 2>, 2> CountRanges{{{10, 35}, {70, 130}}};

		FInventoryItem ItemIn(const FConsoleFields& In)
		{
			FInventoryItem Item;
			Item.Item = In.S32(0);
			Item.Uses = In.S32(4);
			Item.Count = Item.WorkingCount = In.S32(8);
			Item.SortDetail = In.S16(0xC);
			Item.Grade = In.S8(0xE);
			Item.Flags = In.U8(0xF);
			Item.Serial = In.U16(0x10);
			return Item;
		}

		/** A bag or an item box: how many records it has, then those. One that was never written is as a new one. */
		bool TakeRecords(FPlayerInventory& To, const FConsoleFields& In, std::size_t Most)
		{
			const int32 Count = In.S32(0);
			if (Count == 0)
			{
				return true;
			}
			if (Count < 0 || Most < static_cast<std::size_t>(Count))
			{
				return false;
			}
			std::vector<FInventoryItem> Records;
			for (std::size_t Index = 0; Index < static_cast<std::size_t>(Count); ++Index)
			{
				Records.push_back(ItemIn(In.At(4 + Index * EachItem)));
			}
			return To.TakeRecords(std::move(Records));
		}

		FLeftThing ThingIn(const FConsoleFields& In)
		{
			constexpr uint32 FacesRight = 1, Planted = 2, OutOfTheGround = 4, Young = 8;
			constexpr int32 Item = 5, Mandragora = 18, Chicken = 20;
			const uint32 Marks = In.U32(0x2C);
			FLeftThing Thing;
			Thing.Stage = In.U8(0x28);
			Thing.Type = In.U8(0x29);
			// The low bits of a chicken's are not what it has eaten.
			Thing.Amount = Thing.Type == Chicken ? In.U8(0x2A) >> 2 : In.U8(0x2A);
			Thing.Place = {In.F32(0x20), In.F32(0x24)};
			Thing.Facing = (Marks & FacesRight) != 0 ? 1.0f : -1.0f;
			if (Thing.Type == Item)
			{
				const FInventoryItem Lies = ItemIn(In);
				Thing.Item = Lies.Item;
				Thing.Grade = Lies.Grade;
				Thing.Uses = Lies.Uses;
			}
			Thing.bPlanted = (Marks & Planted) != 0;
			Thing.bYoung = (Marks & Young) != 0;
			Thing.bInGround = Thing.Type == Mandragora && (Marks & OutOfTheGround) == 0;
			return Thing;
		}

		void ReadRound(FRoundMemory& To, const FConsoleFields& In)
		{
			for (std::size_t Index = 0; Index < To.Progress.RoundItems.size(); ++Index)
			{
				To.Progress.RoundItems[Index] = In.S32(Remembered::Items + 4 * Index);
			}
			std::ranges::copy(In.Raw(Remembered::Counts, To.Progress.RoundCharacterCounts.size()), To.Progress.RoundCharacterCounts.begin());
			// The things lie in a ring: once it has gone round, the oldest is the one it comes to next.
			constexpr std::size_t Ring = FRoundMemory::MostLeft;
			constexpr uint8 NoThing = 0xFF;
			const std::size_t Next = std::min<std::size_t>(In.U32(Remembered::Next), Ring - 1);
			const bool bRound = In.U8(Remembered::Round) != 0;
			std::deque<FLeftThing> Things;
			for (std::size_t Each = bRound ? 0 : Ring - Next; Each < Ring; ++Each)
			{
				const FConsoleFields Thing = In.At(Remembered::Things + (Next + Each) % Ring * Remembered::EachThing);
				if (Thing.U8(0x29) != NoThing)
				{
					Things.push_back(ThingIn(Thing));
				}
			}
			std::set<std::size_t> Grown;
			for (std::size_t Stage = 0; Stage < Remembered::GrownStages; ++Stage)
			{
				if ((In.U64(Remembered::Grown) >> Stage & 1) != 0)
				{
					Grown.insert(Stage);
				}
			}
			To.TakeKept(In.U32(Remembered::Won), std::move(Grown), std::move(Things));
		}

		void ReadEffects(std::vector<FPlayerRecord::FEffect>& To, const FConsoleFields& In)
		{
			constexpr uint32 KindBits = 0xFFFFFF;
			for (std::size_t Index = 0; Index < Hers::EffectCount; ++Index)
			{
				const FConsoleFields From = In.At(Hers::Effects + Index * Hers::EachEffect);
				const uint32 Is = From.U32(0);
				const auto Kind = static_cast<int32>(Is & KindBits);
				if (Kind == 0)
				{
					continue;
				}
				FPlayerRecord::FEffect Effect{.Kind = Kind, .Time = From.F32(4), .TimeMade = From.F32(8)};
				for (std::size_t Value = 0; Value < Effect.Values.size(); ++Value)
				{
					Effect.Values[Value] = From.F32(0x10 + 4 * Value);
				}
				Effect.Grade = static_cast<int8>(Is >> 24);
				Effect.Sparks = Kind == Hers::OneCircle ? In.S32(Hers::SparksOfOne) : Kind == Hers::OtherCircle ? In.S32(Hers::SparksOfOther) : 0;
				To.push_back(Effect);
			}
		}

		void ReadOwn(FInventoryProgress& To, const FConsoleFields& In)
		{
			constexpr std::size_t Extensions = 4;
			for (std::size_t Bag = 0; Bag < Extensions; ++Bag)
			{
				To.Acquired.PlayerFlags |= static_cast<uint8>(In.Bit(Hers::Bits, Bag) ? 1u << Bag : 0u);
			}
			for (std::size_t Map = 0; Map < To.AreaMaps.size(); ++Map)
			{
				To.AreaMaps.set(Map, In.Bit(Hers::Bits, Hers::AreaMapBits + Map));
			}
			for (std::size_t Found = 0; Found < To.EquipmentFound.size(); ++Found)
			{
				To.EquipmentFound.set(Found, In.Bit(Hers::Bits, Hers::EquipmentBits + Found));
			}
			std::ranges::copy(In.Raw(Hers::SmallKeys, To.SmallKeys.size()), To.SmallKeys.begin());
			std::ranges::copy(In.Raw(Hers::DishesEaten, To.DishesEaten.size()), To.DishesEaten.begin());
		}

		bool ReadBook(FGameSave::FBook& To, const FConsoleFields& In)
		{
			To.bPlayed = In.Bit(Hers::Bits, Hers::PlayedBit);
			if (!To.bPlayed)
			{
				return true;
			}
			To.Story = {In.S32(Hers::Chapter), In.S32(Hers::Furthest), static_cast<FStory::EAct>(In.S32(Hers::Act)), In.U8(Hers::ActShown),
				In.S32(Hers::PlaceShown), {In.S32(Hers::ToldChapter), In.S32(Hers::ToldAct)}};
			// A chapter that has just begun is gone on with at its round's home.
			const int32 Round = In.S32(Hers::Round), Stage = In.S32(Hers::Stage);
			if (0 <= Round && 0 <= Stage && !In.Bit(Hers::Bits, Hers::ChapterBegunBit))
			{
				To.Place = {Round, static_cast<std::size_t>(Stage), {In.F32(Hers::Place), In.F32(Hers::Place + 4)}, In.F32(Hers::Facing)};
			}
			FPlayerRecord& Player = To.Player;
			Player.Level = In.S32(Hers::Level);
			Player.Experience = In.S32(Hers::Experience);
			Player.SkillPoints = In.S32(Hers::SkillPoints);
			Player.HitPoints = In.S32(Hers::HitPoints);
			Player.KeptHeal = In.S32(Hers::KeptHeal);
			Player.EatenHitPoints = In.S32(Hers::EatenHitPoints);
			Player.PhozonPoints = In.S32(Hers::PhozonPoints);
			Player.Stock = In.S32(Hers::Stock);
			Player.PowerUps = {In.S32(Hers::FirstHolds) != 0, static_cast<float>(In.S32(Hers::FirstPower)),
				In.S32(Hers::SecondHolds) != 0, static_cast<float>(In.S32(Hers::SecondPower))};
			if (!TakeRecords(Player.Inventory, In.At(Hers::Bag), Hers::BagRecords))
			{
				return false;
			}
			Player.Inventory.Gold = In.S32(Hers::Gold);
			for (std::size_t Place = 0; Place < Player.Inventory.Worn.size(); ++Place)
			{
				Player.Inventory.Worn[Place] = static_cast<uint16>(In.S32(Hers::Worn + 4 * Place));
			}
			ReadOwn(Player.Progress, In);
			ReadEffects(Player.Effects, In);
			ReadRound(To.Memory, In.At(Hers::RoundMemory));
			const int32 From = In.S32(Hers::CameFrom), FromStage = In.S32(Hers::CameFrom + 4), Door = In.S32(Hers::CameFrom + 8);
			if (0 <= From && 0 <= FromStage && 0 <= Door)
			{
				To.Memory.CameFrom = {From, static_cast<std::size_t>(FromStage), static_cast<std::size_t>(Door)};
			}
			To.bOwnFlag = In.Bit(Hers::Bits, Hers::OwnFlagBit);
			return true;
		}

		/** What the characters share of their skills. The oldest games had them in another order, and little else of it. */
		void ReadSkills(FInventoryProgress& To, const FConsoleFields& In, bool bOldOrder)
		{
			const std::span<const uint8> Levels = In.Raw(0, To.Acquired.Indexed.size());
			if (bOldOrder)
			{
				for (std::size_t Old = 0; Old < Levels.size(); ++Old)
				{
					To.Acquired.Indexed[ConsoleSaveData::PlaceOfOldSkill[Old]] = Levels[Old];
				}
				return;
			}
			std::ranges::copy(Levels, To.Acquired.Indexed.begin());
			std::ranges::copy(In.Raw(Skills::Pending, To.Pending.size()), To.Pending.begin());
			std::ranges::copy(In.Raw(Skills::Order, To.SkillOrder.size()), To.SkillOrder.begin());
			std::ranges::copy(In.Raw(Skills::Marks, To.AbilityMarks.size()), To.AbilityMarks.begin());
			for (std::size_t Who = 0; Who < To.Shortcuts.size(); ++Who)
			{
				for (std::size_t Which = 0; Which < To.Shortcuts[Who].size(); ++Which)
				{
					const FConsoleFields From = In.At(Skills::Shortcuts + Who * Skills::EachCharacter + Which * Skills::EachShortcut);
					FSkillShortcut& Shortcut = To.Shortcuts[Who][Which];
					Shortcut.Skill = From.S32(0);
					Shortcut.Input = From.S32(4);
					Shortcut.bAirOnly = From.U8(8) != 0;
				}
			}
		}

		void ReadProgress(FInventoryProgress& To, const FConsoleFields& In, bool bOldOrder)
		{
			ReadSkills(To, In.At(Game::Skills), bOldOrder);
			To.Acquired.BeforeIndexed = In.U8(Game::BeforeIndexed);
			for (const auto& [First, Last] : CountRanges)
			{
				for (std::size_t Which = First; Which <= Last; ++Which)
				{
					To.Acquired.Counts[Which] = In.S8(Game::Counts + Which);
				}
			}
			for (std::size_t Tutorial = 0; Tutorial < To.TutorialsDone.size(); ++Tutorial)
			{
				To.TutorialsDone.set(Tutorial, In.Bit(Game::Tutorials, Tutorial));
			}
			for (std::size_t Hint = 0; Hint < To.HintsTold.size(); ++Hint)
			{
				To.HintsTold.set(Hint, In.U8(Game::Hints + Hint) != 0);
			}
			To.GuardReminders = In.U8(Game::GuardReminders);
			for (std::size_t Who = 0; Who < To.CookGreeted.size(); ++Who)
			{
				const FConsoleFields Character = In.At(Game::Characters + Who * Game::EachCharacter);
				To.CookGreeted.set(Who, In.Bit(Game::Bits, GameBit::CookGreeted + Who));
				To.SkillMenuTop[Who] = Character.U8(Hers::MenuTop);
				To.SkillMenuRow[Who] = Character.U8(Hers::MenuRow);
			}
			To.bCookThanked = In.Bit(Game::Bits, GameBit::CookThanked);
			To.bShowsWholeBag = In.Bit(Game::Bits, GameBit::WholeBag);
			To.MandragoraBlows = In.S32(Game::MandragoraBlows);
			To.PhozonsTaken = In.S32(Game::PhozonsTaken);
			std::ranges::copy(In.Raw(Game::TextFound, To.TextFound.size()), To.TextFound.begin());
			std::ranges::copy(In.Raw(Game::TextCopies, To.TextCopies.size()), To.TextCopies.begin());
		}

		std::unique_ptr<FGameSave> ReadGame(const FConsoleFields& In, bool bOldOrder)
		{
			if (In.S32(Game::TimesSaved) <= 0)
			{
				return nullptr;
			}
			auto Read = std::make_unique<FGameSave>();
			for (std::size_t Who = 0; Who < FGameSave::BookCount; ++Who)
			{
				const FConsoleFields Character = In.At(Game::Characters + Who * Game::EachCharacter);
				if (!ReadBook(Read->Books[Who], Character) || !TakeRecords(Read->ItemBoxes[Who], Character.At(Hers::Box), Hers::BoxRecords))
				{
					return nullptr;
				}
				Read->Books[Who].Frames = In.U32(Game::BookFrames + 4 * Who);
				Read->LastBattles.Sent[Who] = In.S8(Game::Sent + Who);
			}
			Read->LastBattles.Battle = In.U8(Game::LastBattle);
			Read->LastBattles.ActShown = In.U8(Game::LastActShown);
			Read->LastBattles.Frames = In.U32(Game::LastBattlesFrames);
			ReadProgress(Read->Progress, In, bOldOrder);
			for (std::size_t Bit = 0; Bit < Game::BitCount; ++Bit)
			{
				if (!In.Bit(Game::Bits, Bit))
				{
					continue;
				}
				if (Bit < Read->Flags.size())
				{
					Read->Flags.set(Bit);
				}
				else
				{
					Read->StageFlags.set(Bit - Read->Flags.size());
				}
			}
			std::ranges::copy(In.Raw(Game::Grades, Read->Grades.Bytes.size()), Read->Grades.Bytes.begin());
			Read->LastBook = In.S8(Game::Counts);
			Read->Difficulty = static_cast<EDifficulty>(In.U8(Game::Difficulty));
			Read->Frames = In.U32(Game::Frames);
			Read->Saved = {In.S32(Game::Date), In.S32(Game::Date + 4), In.S32(Game::Date + 8), In.S32(Game::Date + 12), In.S32(Game::Date + 16),
				In.S32(Game::Date + 20)};
			Read->TimesSaved = std::min(In.S32(Game::TimesSaved), FGameSave::MostSaves);
			// Only what the port would read of a game of its own is one.
			auto Checked = FGameSave::Read(Read->Write());
			return Checked ? std::move(*Checked) : nullptr;
		}

		bool IsMarked(std::span<const uint8> Bytes, std::string_view Mark)
		{
			return std::equal(Mark.begin(), Mark.end(), Bytes.begin() + static_cast<std::ptrdiff_t>(MarkAt));
		}

		/** What the save data are called where they lie on a console, or are given away by it. */
		bool IsConsoleName(std::string Name)
		{
			constexpr std::array<std::string_view, 4> Names{"save0.dat", "os2savefile00.dat", "savedata00", "sdimg_savedata00"};
			std::ranges::transform(Name, Name.begin(), [](unsigned char Letter) { return static_cast<char>(std::tolower(Letter)); });
			return std::ranges::find(Names, Name) != Names.end();
		}
	}

	TResult<FConsoleSave> FConsoleSave::Read(std::span<const uint8> Bytes)
	{
		if (Bytes.size() != Size || !IsMarked(Bytes, FileMark) || !IsMarked(Bytes.subspan(Games), GamesMark))
		{
			return MakeError("no save data of the game's");
		}
		const bool bHighFirst = FConsoleFields(Bytes, true).U32(FileVersionAt) == FileVersion;
		const FConsoleFields File(Bytes, bHighFirst);
		const FConsoleFields Refined = File.At(Games);
		const uint32 Version = Refined.U32(GamesVersionAt);
		if (File.U32(FileVersionAt) != FileVersion || GamesVersion < Version)
		{
			return MakeError("save data of a version of the game that is not known");
		}
		FConsoleSave Save;
		for (std::size_t Place = 0; Place < Save.Refined.size(); ++Place)
		{
			Save.Refined[Place] = ReadGame(Refined.At(FirstGame + Place * EachGame), Version < GamesVersion);
		}
		for (std::size_t Place = 0; Place < Save.Classic.size(); ++Place)
		{
			Save.Classic[Place] = ClassicConsoleSave::Read(File.At(ClassicConsoleSave::First + Place * ClassicConsoleSave::Each));
		}
		Save.Record = {Refined.U32(Done) != 0, {Refined.U32(FirstRoll) != 0, Refined.U32(WholeRoll) != 0}};
		return Save;
	}

	FConsoleSaveSearch FindConsoleSaves(const std::filesystem::path& Folder)
	{
		FConsoleSaveSearch Search;
		std::vector<std::filesystem::path> Files;
		std::error_code Error;
		for (auto It = std::filesystem::recursive_directory_iterator(Folder, std::filesystem::directory_options::skip_permission_denied, Error);
			!Error && It != std::filesystem::recursive_directory_iterator(); It.increment(Error))
		{
			std::error_code Unread;
			if (!It->is_regular_file(Unread))
			{
				continue;
			}
			const bool bNamed = IsConsoleName(NameText(It->path()));
			if (It->file_size(Unread) == FConsoleSave::Size)
			{
				Files.push_back(It->path());
			}
			Search.bLocked = Search.bLocked || bNamed;
		}
		std::ranges::sort(Files);
		for (const std::filesystem::path& Path : Files)
		{
			const auto Bytes = ReadWholeFile(Path);
			if (!Bytes || !Bytes->has_value())
			{
				continue;
			}
			if (auto Save = FConsoleSave::Read(**Bytes))
			{
				Search.Found.push_back(std::move(*Save));
			}
		}
		Search.bLocked = Search.bLocked && Search.Found.empty();
		return Search;
	}

	FConsoleSaveSearch FindConsoleSaves(std::span<const FGivenFile> Picked)
	{
		FConsoleSaveSearch Search;
		for (const FGivenFile& Each : Picked)
		{
			if (Each.Bytes != nullptr && Each.Bytes->Size() == FConsoleSave::Size)
			{
				const auto Bytes = ReadBytes(*Each.Bytes, 0, FConsoleSave::Size);
				if (auto Save = Bytes ? FConsoleSave::Read(*Bytes) : TResult<FConsoleSave>(Bytes.Error())) { Search.Found.push_back(std::move(*Save)); }
			}
			Search.bLocked = Search.bLocked || IsConsoleName(Each.Name);
		}
		Search.bLocked = Search.bLocked && Search.Found.empty();
		return Search;
	}
}
