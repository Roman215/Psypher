#include "Input/HidGamepadDevice.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "PsypherLog.h"
#include "ShaderCore.h"
#include "Shell/GraphicsStart.h"

DEFINE_LOG_CATEGORY(LogPsypher);

namespace
{
	class FPsypherModule final : public FDefaultGameModuleImpl
	{
	public:
		virtual void StartupModule() override
		{
			// The renderer's shaders live in the project's Shaders folder, mapped before any compile.
			AddShaderSourceDirectoryMapping(TEXT("/Psypher"), FPaths::Combine(FPaths::ProjectDir(), TEXT("Shaders")));
			HidGamepads::Register();
			GraphicsStart::Choose();
		}

		virtual void ShutdownModule() override
		{
			HidGamepads::Unregister();
			GraphicsStart::End();
		}
	};
}

IMPLEMENT_PRIMARY_GAME_MODULE(FPsypherModule, Psypher, "Psypher");
