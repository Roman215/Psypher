#pragma once

#include "Games/GameId.h"

#include <array>

namespace Psypher::Presentation
{
	/** The few words the Classic game writes in its figures' letters, which its sheets of messages have not. */
	struct FClassicLabels
	{
		/** A row of blows, with their number in it; and that it is broken. */
		const char* Chain;
		const char* ChainBreak;
		/** What is written as a battle is won, how large, and for how many steps. */
		const char* StageClear;
		float StageClearSize;
		int32 StageClearFor;
		/** By their numbers, each ailment with its degree in it, and that it is over (null: nothing is told of it). */
		std::array<const char*, 7> Ails, Recovers;
		/** And that it is kept off. */
		std::array<const char*, 7> Resists;
		/** Over what is told once; then what to press, where that stands and where its button does. */
		const char* Tutorial;
		const char* Press;
		float PressX, PressButtonX;

		PSYPHERCORE_API static const FClassicLabels& Of(ELanguage Language);
	};
}
