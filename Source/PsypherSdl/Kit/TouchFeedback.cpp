#include "Kit/TouchFeedback.h"

#include "Kit/AndroidActivity.h"

namespace SdlKit
{
#if defined(SDL_PLATFORM_ANDROID)
	void FeelTouch() { TellActivity("feelTouch"); }
#else
	void FeelTouch() {}
#endif
}
