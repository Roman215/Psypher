#pragma once

#include "Games/ConsoleFields.h"
#include "Simulation/Classic/ClassicSave.h"

#include <memory>

namespace Psypher
{
	/** How the consoles' save data lay out the games of the Classic mode: the first of them, and how far apart they lie. */
	namespace ClassicConsoleSave
	{
		inline constexpr std::size_t First = 0x408, Each = 0x4914;
		/** The game in a place, or none. */
		std::unique_ptr<Simulation::FClassicSave> Read(const FConsoleFields& Game);
	}
}
