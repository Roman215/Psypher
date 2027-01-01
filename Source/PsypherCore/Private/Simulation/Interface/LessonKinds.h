#pragma once

#include "Simulation/Interface/Lessons.h"

#include <memory>

namespace Psypher
{
	/** A lesson of a number made for her (none for a number without one). */
	std::unique_ptr<FLesson> MakeLesson(int32 Number, FRefinedPlayer& Player);

	/** Gwendolyn's first stages: moving, jumping, dropping, then her every move on the elves, a battle, the seed it
	 * leaves planted and grown, its fruit eaten. */
	std::unique_ptr<FLesson> MakeFirstStageLesson(FRefinedPlayer& Player);
	/** The lessons Gwendolyn's map stages turn her aside to: Maury's cooking, and the three of mixing. */
	std::unique_ptr<FLesson> MakeMapLesson(int32 Number, FRefinedPlayer& Player);
	/** The other books' first lessons, and the way to the village. */
	std::unique_ptr<FLesson> MakeBookLesson(int32 Number, FRefinedPlayer& Player);
	/** The lessons of her skills: Gwendolyn's psypher, and her abilities on her tree. */
	std::unique_ptr<FLesson> MakeSkillLesson(int32 Number, FRefinedPlayer& Player);
}
