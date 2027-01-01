#pragma once

#include <SDL3/SDL_platform_defines.h>

#if defined(SDL_PLATFORM_ANDROID)
#include <string>

namespace SdlKit
{
	/** A method of the program's activity called (Android/java), which gives nothing back: with nothing, or a number. */
	void TellActivity(const char* Method);
	void TellActivity(const char* Method, int Number);
	/** One that takes a text and answers with one (empty: with nothing). */
	std::string AskActivity(const char* Method, const std::string& Text);
}
#endif
