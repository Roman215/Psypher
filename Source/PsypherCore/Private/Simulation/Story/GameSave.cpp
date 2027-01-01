#include "Simulation/Story/GameSave.h"

#include "Foundation/SaveArchive.h"
#include "Foundation/SealedBytes.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/Attic.h"

#include <algorithm>
#include <string_view>

namespace Psypher
{
	namespace
	{
		/** A file begins with its name and the version of its fields, then comes the seal over the rest. */
		constexpr std::string_view Name = "PSYPHERGAME";
		constexpr uint32 Version = 6;

		/** The most a list may say it holds: a bag's records, a book's effects. */
		constexpr std::size_t MostEffects = 256, MostStages = 4096;

		void ExchangeShared(FSaveArchive& Archive, FInventoryProgress& Progress)
		{
			Archive.Value(Progress.Acquired.Indexed);
			Archive.Value(Progress.Acquired.BeforeIndexed);
			Archive.Value(Progress.Acquired.Counts);
			Archive.Value(Progress.Pending);
			Archive.Value(Progress.AbilityMarks);
			Archive.Value(Progress.TextFound);
			Archive.Value(Progress.TextCopies);
			Archive.Value(Progress.TutorialsDone);
			Archive.Value(Progress.HintsTold);
			Archive.Value(Progress.GuardReminders);
			Archive.Value(Progress.CookGreeted);
			Archive.Value(Progress.bCookThanked);
			Archive.Value(Progress.bShowsWholeBag);
			Archive.Value(Progress.bAllBoxesOpen);
			for (auto& Hers : Progress.Shortcuts)
			{
				for (FSkillShortcut& Shortcut : Hers)
				{
					Archive.Value(Shortcut.Skill);
					Archive.Value(Shortcut.Input);
					Archive.Value(Shortcut.bAirOnly);
				}
			}
			Archive.Value(Progress.SkillOrder);
			Archive.Value(Progress.SkillMenuTop);
			Archive.Value(Progress.SkillMenuRow);
			Archive.Value(Progress.MandragoraBlows);
			Archive.Value(Progress.PhozonsTaken);
		}

		/** Each character's own among what is found, put from one to the other. */
		void TakeOwn(FInventoryProgress& To, const FInventoryProgress& From)
		{
			To.Acquired.PlayerFlags = From.Acquired.PlayerFlags;
			To.AreaMaps = From.AreaMaps;
			To.SmallKeys = From.SmallKeys;
			To.DishesEaten = From.DishesEaten;
			To.EquipmentFound = From.EquipmentFound;
		}

		void Exchange(FSaveArchive& Archive, FPlayerRecord& Player)
		{
			for (int32* Field : {&Player.Level, &Player.Experience, &Player.SkillPoints, &Player.HitPoints, &Player.KeptHeal,
				&Player.EatenHitPoints, &Player.PhozonPoints, &Player.Stock})
			{
				Archive.Value(*Field);
			}
			Player.Inventory.Exchange(Archive);
			Archive.Value(Player.Progress.Acquired.PlayerFlags);
			Archive.Value(Player.Progress.AreaMaps);
			Archive.Value(Player.Progress.SmallKeys);
			Archive.Value(Player.Progress.DishesEaten);
			Archive.Value(Player.Progress.EquipmentFound);
			Archive.Value(Player.PowerUps.bFirst);
			Archive.Value(Player.PowerUps.First);
			Archive.Value(Player.PowerUps.bSecond);
			Archive.Value(Player.PowerUps.Second);
			Archive.List(Player.Effects, MostEffects, [&](FPlayerRecord::FEffect& Effect)
			{
				Archive.Value(Effect.Kind);
				Archive.Value(Effect.Time);
				Archive.Value(Effect.TimeMade);
				Archive.Value(Effect.Values);
				Archive.Value(Effect.Grade);
				Archive.Value(Effect.Sparks);
			});
		}

		void Exchange(FSaveArchive& Archive, FGameSave::FBook& Book)
		{
			Archive.Value(Book.bPlayed);
			if (!Book.bPlayed)
			{
				return;
			}
			Archive.Within(Book.Story.Played, 0, FStory::LastChapter);
			Archive.Within(Book.Story.Furthest, 0, FStory::LastChapter);
			Archive.Within(Book.Story.Act, FStory::EAct::Begun, FStory::EAct::Over);
			Archive.Value(Book.Story.ActShown);
			Archive.Value(Book.Story.PlaceShown);
			Archive.Value(Book.Story.Told.Chapter);
			Archive.Value(Book.Story.Told.Act);
			Archive.Maybe(Book.Place, [&](FGameSave::FPlace& Place)
			{
				Archive.Value(Place.Round);
				Archive.Index(Place.Stage, MostStages);
				Archive.Value(Place.Position);
				Archive.Value(Place.Facing);
			});
			Exchange(Archive, Book.Player);
			Book.Memory.Exchange(Archive);
			Archive.Value(Book.bOwnFlag);
			Archive.Value(Book.Frames);
		}

		void Exchange(FSaveArchive& Archive, FGameSave& Game)
		{
			for (FGameSave::FBook& Book : Game.Books)
			{
				Exchange(Archive, Book);
			}
			Archive.Within(Game.LastBattles.Battle, 0, FLastBattles::Count);
			for (int32& Character : Game.LastBattles.Sent)
			{
				Archive.Within(Character, -1, static_cast<int32>(FGameSave::BookCount) - 1);
			}
			Archive.Value(Game.LastBattles.ActShown);
			Archive.Value(Game.LastBattles.Frames);
			ExchangeShared(Archive, Game.Progress);
			for (FPlayerInventory& Box : Game.ItemBoxes)
			{
				Box.Exchange(Archive);
			}
			Archive.Value(Game.StageFlags);
			Archive.Value(Game.Flags);
			Archive.Value(Game.Grades.Bytes);
			Archive.Within(Game.LastBook, -1, AtticBooks::Endings);
			Archive.Within(Game.Difficulty, EDifficulty::Easy, EDifficulty::Hardest);
			Archive.Value(Game.Frames);
			for (int32* Field : {&Game.Saved.Year, &Game.Saved.Month, &Game.Saved.Day, &Game.Saved.Hour, &Game.Saved.Minute,
				&Game.Saved.Second, &Game.TimesSaved})
			{
				Archive.Value(*Field);
			}
			Archive.Value(Game.Order);
		}
	}

	void FGameSave::CountFrame(std::optional<int32> Book)
	{
		constexpr uint64 Most = 215784000;
		Frames = std::min(Frames + 1, Most);
		if (Book)
		{
			uint64& Own = *Book == AtticBooks::LastBattles ? LastBattles.Frames : Books[static_cast<std::size_t>(*Book)].Frames;
			Own = std::min(Own + 1, Most);
		}
	}

	bool FGameSave::SawLastScenes() const
	{
		for (std::size_t Scene = 0; Scene < GameFlag::LastScenesAsked; ++Scene)
		{
			if (!Flags.test(GameFlag::LastScenes + Scene))
			{
				return false;
			}
		}
		return true;
	}

	int32 FGameSave::Parts() const
	{
		for (std::size_t Part = GameFlag::LastPart; GameFlag::FirstPart <= Part; --Part)
		{
			if (Flags.test(Part))
			{
				return static_cast<int32>(Part - GameFlag::FirstPart) + 1;
			}
		}
		return 0;
	}

	void FGameSave::Keep(int32 Book, const FPlayerRecord& Player, const FStory& Story, const FRoundMemory& Memory,
		std::optional<FPlace> Place)
	{
		FBook& Kept = Books[static_cast<std::size_t>(Book)];
		Kept.bPlayed = true;
		Kept.Story = Story.Standing();
		Kept.Place = Place;
		Kept.Player = Player;
		Kept.Memory = Memory;
		Progress = Player.Progress;
		ItemBoxes = Player.ItemBoxes;
		Kept.bOwnFlag = Memory.Progress.Flags.test(FStageProgress::OwnFlag);
		KeepFlags(Memory);
		LastBook = Book;
	}

	void FGameSave::KeepFlags(const FRoundMemory& Memory)
	{
		StageFlags = Memory.Progress.Flags;
		StageFlags.reset(FStageProgress::OwnFlag);
		Flags = Memory.Progress.PrefixFlags;
		Grades = Memory.Grades;
	}

	FPlayerRecord FGameSave::PlayerOf(int32 Book) const
	{
		FPlayerRecord Player = Books[static_cast<std::size_t>(Book)].Player;
		const FInventoryProgress Own = Player.Progress;
		Player.Progress = Progress;
		// The last battles' book opens them to one another once it has been seen in the attic.
		Player.Progress.bAllBoxesOpen = Flags.test(GameFlag::BookSeen + AtticBooks::LastBattles);
		TakeOwn(Player.Progress, Own);
		Player.ItemBoxes = ItemBoxes;
		return Player;
	}

	FRoundMemory FGameSave::MemoryOf(int32 Book) const
	{
		FRoundMemory Memory = Books[static_cast<std::size_t>(Book)].Memory;
		Memory.Progress.Flags = StageFlags;
		Memory.Progress.Flags.set(FStageProgress::OwnFlag, Books[static_cast<std::size_t>(Book)].bOwnFlag);
		Memory.Progress.PrefixFlags = Flags;
		Memory.Grades = Grades;
		return Memory;
	}

	void FGameSave::BeginAgain()
	{
		// The flags to go, the game's and its stages' counted as one row: the books that lie and have been seen, the story, and
		// what the rounds' stages have kept, their visits and check points among it.
		constexpr std::array<std::array<std::size_t, 2>, 6> Gone{{{2, 14}, {109, 206}, {210, 210}, {0x136, 0x1FD}, {0x200, 0xFFF},
			{0x1040, 0x1360}}};
		for (const auto& [First, Last] : Gone)
		{
			for (std::size_t Flag = First; Flag <= Last; ++Flag)
			{
				if (Flag < Flags.size())
				{
					Flags.reset(Flag);
				}
				else
				{
					StageFlags.reset(Flag - Flags.size());
				}
			}
		}
		Flags.reset(GameFlag::Cleared);
		Flags.set(GameFlag::Tough);
		Grades = {};
		Progress.LosePages();
		Frames = 0;
		LastBattles = {};

		constexpr int32 KeyKind = 8;
		for (FBook& Book : Books)
		{
			Book.Story = {.Told = Book.Story.Told};
			Book.Place.reset();
			Book.Memory.Begin();
			Book.Memory.CameFrom.reset();
			Book.bOwnFlag = false;
			Book.Frames = 0;
			FPlayerRecord& Player = Book.Player;
			Player.Effects.clear();
			Player.Progress.AreaMaps.reset();
			Player.Progress.SmallKeys = {};
			Player.Progress.DishesEaten = {};
			Player.Progress.EquipmentFound.reset();
			for (std::size_t At = 0; At < Player.Inventory.Items().size(); ++At)
			{
				FInventoryItem& Item = *Player.Inventory.RecordAt(static_cast<int32>(At));
				if (ItemKind(Item.Item) == KeyKind)
				{
					Item.Count = 0;
				}
			}
		}
	}

	std::vector<uint8> FGameSave::Write() const
	{
		FSaveArchive Fields;
		const auto Game = std::make_unique<FGameSave>(*this);
		Exchange(Fields, *Game);
		return SealBytes(Name, Version, Fields.TakeWritten());
	}

	TResult<std::unique_ptr<FGameSave>> FGameSave::Read(std::span<const uint8> Bytes)
	{
		const auto Body = OpenSealedBytes(Name, Version, Bytes);
		if (!Body)
		{
			return Body.Error();
		}
		FSaveArchive Fields(*Body);
		auto Game = std::make_unique<FGameSave>();
		Exchange(Fields, *Game);
		if (!Fields.IsThrough())
		{
			return MakeError("a saved game whose fields do not fit");
		}
		return Game;
	}
}
