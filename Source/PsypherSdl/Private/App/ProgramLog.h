#pragma once

#include <SDL3/SDL_log.h>

#include <filesystem>
#include <fstream>
#include <mutex>

namespace Psypher::Sdl
{
	/** Everything SDL logs written into a file too, line by line, for as long as this lives; the file of the run before is kept beside it, and
	 * the one of the run before that gives way. */
	class FProgramLog
	{
	public:
		explicit FProgramLog(const std::filesystem::path& File);
		~FProgramLog();
		FProgramLog(const FProgramLog&) = delete;
		FProgramLog& operator=(const FProgramLog&) = delete;

		/** The run before's. */
		const std::filesystem::path& Before() const { return LastRuns; }

	private:
		static void SDLCALL Write(void* Log, int Category, SDL_LogPriority Priority, const char* Line);

		const std::filesystem::path LastRuns;
		std::mutex Writing;
		std::ofstream Lines;
	};
}
