#include "Simulation/Interface/StageBanner.h"

#include "Formats/ItemTree.h"

namespace Psypher
{
	void FStageBanner::Show(const FMapStageFields& Map, bool bBattle)
	{
		constexpr int32 Great = 1, Boss = 2, Rest = 3, Hardest = 4;
		if (Map.StageBattle == Boss)
		{
			return;
		}
		constexpr int32 Battle = 305, GreatBattle = 306, RestStage = 307, Ambush = 308, HardestBattle = 309;
		Picture.Restart(Map.StageBattle == Rest ? RestStage : Map.LoopStage && Map.Difficulty == Hardest ? HardestBattle
			: Map.StageBattle == Great ? GreatBattle : bBattle ? Battle : Ambush, 1.0f);
	}

	void FLevelUpWords::Show()
	{
		constexpr int32 LevelUp = 267;
		Picture.Restart(LevelUp, 1.0f);
		++Shown;
	}

	void FPassingWords::Finish()
	{
		if (Picture.Playing() < 0)
		{
			return;
		}
		// Gone once it has played through.
		if (Picture.Marked() || Picture.TurnedBack())
		{
			Clear();
			return;
		}
		Picture.Step();
	}
}
