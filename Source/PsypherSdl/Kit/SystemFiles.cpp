#include "Kit/SystemFiles.h"

#include "Kit/AndroidActivity.h"

namespace SdlKit
{
	std::string NameOfPickedFile(const std::string& Address)
	{
#if defined(SDL_PLATFORM_ANDROID)
		if (std::string Name = AskActivity("nameOfPickedFile", Address); !Name.empty())
		{
			return Name;
		}
#endif
		return Address.substr(Address.find_last_of("/\\") + 1);
	}

#if defined(SDL_PLATFORM_ANDROID)
	void KeepPickedFile(const std::string& Address) { AskActivity("keepPickedFile", Address); }
	void ForgetPickedFile(const std::string& Address) { AskActivity("forgetPickedFile", Address); }
#else
	void KeepPickedFile(const std::string&) {}
	void ForgetPickedFile(const std::string&) {}
#endif
}
