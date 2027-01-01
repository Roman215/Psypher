#include "Simulation/RoundMemory.h"

#include "Foundation/SaveArchive.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/RoundStages.h"

namespace Psypher
{
	namespace
	{
		/** A check point's flag among the save's, or none outside the story's rounds. */
		std::optional<std::size_t> CheckPointFlag(int32 Player, int32 Round, uint16 Index)
		{
			constexpr int32 Players = 5, Rounds = 8, First = 0x1030, EachPlayer = 160, EachRound = 16;
			if (Player < 0 || Players <= Player || Round < 1 || Rounds < Round || EachRound <= Index)
			{
				return std::nullopt;
			}
			const std::size_t Flag = static_cast<std::size_t>(First + Player * EachPlayer + Round * EachRound + Index);
			return Flag - decltype(FStageProgress::PrefixFlags){}.size();
		}

		/** The rounds of the story's areas; and what a stage whose battle is a round's boss's says of it. */
		constexpr int32 FirstRound = 1, LastRound = 8, BossBattle = 2;
	}

	void FRoundMemory::Keep(const FRefinedObjects& Objects, std::size_t Stage)
	{
		for (const FRefinedObject* Object : Objects.Objects())
		{
			if (Object->Ended())
			{
				continue;
			}
			for (FLeftThing& Thing : Object->LeftBehind())
			{
				Thing.Stage = Stage;
				if (Objects.Settings.LeftThings == ELeftThings::Original && Things.size() == MostLeft)
				{
					Things.pop_front();
				}
				Things.push_back(Thing);
			}
		}
	}

	void FRoundMemory::Return(FRefinedObjects& Objects, std::size_t Stage, int32 Level)
	{
		std::deque<FLeftThing> Elsewhere;
		for (const FLeftThing& Thing : Things)
		{
			if (Thing.Stage == Stage)
			{
				Objects.MakeAgain(Thing, Level);
			}
			else
			{
				Elsewhere.push_back(Thing);
			}
		}
		Things = std::move(Elsewhere);
	}

	void FRoundMemory::Win(int32 Player, int32 Round, int32 Battle, std::optional<int32> Grade)
	{
		if (Battle < 0)
		{
			return;
		}
		Won |= StageClearBit(static_cast<uint32>(Battle), Shift);
		if (Grade)
		{
			Grades.Improve(Player, Round, Battle, *Grade);
		}
	}

	bool FRoundMemory::IsMastered(int32 Player, int32 Round, const FRoundStages& Stages) const
	{
		constexpr int32 Best = 0;
		return FirstRound <= Round && Round <= LastRound && std::ranges::all_of(Stages.Stages(), [&](const FRoundStages::FStage& Stage)
		{
			return !Stage.IsBattle() || Stage.Fields->StageBattle == BossBattle || Grades.Best(Player, Round, Stage.Battle) == Best;
		});
	}

	void FRoundMemory::ForgetBossGrades(int32 Player, int32 Round, const FRoundStages& Stages)
	{
		for (const FRoundStages::FStage& Stage : Stages.Stages())
		{
			if (Stage.IsBattle() && Stage.Fields->StageBattle == BossBattle && FirstRound <= Round && Round <= LastRound)
			{
				Grades.Forget(Player, Round, Stage.Battle);
			}
		}
	}

	bool FRoundMemory::ReachCheckPoint(int32 Player, int32 Round, uint16 Index)
	{
		const std::optional<std::size_t> Flag = CheckPointFlag(Player, Round, Index);
		// The round's own start is a check point only once another has been reached.
		if (!Flag || Index == 0 || Progress.Flags.test(*Flag))
		{
			return false;
		}
		Progress.Flags.set(*Flag);
		Progress.Flags.set(*CheckPointFlag(Player, Round, 0));
		return true;
	}

	bool FRoundMemory::HasCheckPoint(int32 Player, int32 Round, uint16 Index) const
	{
		const std::optional<std::size_t> Flag = CheckPointFlag(Player, Round, Index);
		return Flag && Progress.Flags.test(*Flag);
	}

	void FRoundMemory::Begin()
	{
		Things.clear();
		Grown.clear();
		Won = 0;
		Progress.RoundItems = {};
		Progress.RoundCharacterCounts = {};
	}

	void FRoundMemory::GiveBack(FRoundMemory Kept)
	{
		Kept.Progress.Flags = Progress.Flags;
		Kept.Progress.PrefixFlags = Progress.PrefixFlags;
		Kept.Grades = Grades;
		*this = std::move(Kept);
	}

	void FRoundMemory::Exchange(FSaveArchive& Archive)
	{
		constexpr std::size_t MostThings = 65536, MostStages = 4096;
		Archive.Value(Progress.RoundItems);
		Archive.Value(Progress.RoundCharacterCounts);
		Archive.Maybe(CameFrom, [&](FRoundLeft& From)
		{
			Archive.Value(From.Round);
			Archive.Index(From.Stage, MostStages);
			Archive.Index(From.Door, MostStages);
		});
		Archive.List(Things, MostThings, [&](FLeftThing& Thing)
		{
			Archive.Index(Thing.Stage, MostStages);
			Archive.Value(Thing.Type);
			Archive.Value(Thing.Amount);
			Archive.Value(Thing.Place);
			Archive.Value(Thing.Facing);
			Archive.Value(Thing.Item);
			Archive.Value(Thing.Grade);
			Archive.Value(Thing.Uses);
			Archive.Value(Thing.bPlanted);
			Archive.Value(Thing.bYoung);
			Archive.Value(Thing.bInGround);
		});
		std::vector<std::size_t> Stages(Grown.begin(), Grown.end());
		Archive.List(Stages, MostStages, [&](std::size_t& Stage) { Archive.Index(Stage, MostStages); });
		Grown = {Stages.begin(), Stages.end()};
		Archive.Value(Won);
	}
}
