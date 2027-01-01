#include "App/ProgramLog.h"

#include <SDL3/SDL_time.h>
#include <SDL3/SDL_timer.h>

#include <array>
#include <cstdio>
#include <system_error>

namespace Psypher::Sdl
{
	FProgramLog::FProgramLog(const std::filesystem::path& File) : LastRuns(File.parent_path() / (File.stem() += "-Before.log"))
	{
		std::error_code Error;
		std::filesystem::create_directories(File.parent_path(), Error);
		std::filesystem::rename(File, LastRuns, Error);
		Lines.open(File, std::ios::trunc);
		SDL_SetLogOutputFunction(&FProgramLog::Write, this);
	}

	FProgramLog::~FProgramLog() { SDL_SetLogOutputFunction(SDL_GetDefaultLogOutputFunction(), nullptr); }

	void SDLCALL FProgramLog::Write(void* Log, int Category, SDL_LogPriority Priority, const char* Line)
	{
		FProgramLog& Into = *static_cast<FProgramLog*>(Log);
		{
			std::array<char, 16> Clock{};
			SDL_Time Now = 0;
			if (SDL_DateTime Time{}; SDL_GetCurrentTime(&Now) && SDL_TimeToDateTime(Now, &Time, true))
			{
				std::snprintf(Clock.data(), Clock.size(), "%02d:%02d:%02d ", Time.hour, Time.minute, Time.second);
			}
			const std::lock_guard Lock(Into.Writing);
			Into.Lines << Clock.data() << (Priority >= SDL_LOG_PRIORITY_ERROR ? "Error: " : Priority == SDL_LOG_PRIORITY_WARN ? "Warning: " : "") << Line << std::endl;
		}
		SDL_GetDefaultLogOutputFunction()(nullptr, Category, Priority, Line);
	}
}
