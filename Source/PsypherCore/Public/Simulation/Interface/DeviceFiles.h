#pragma once

#include "Foundation/ByteSource.h"
#include "Foundation/Types.h"

#include <optional>
#include <string>
#include <vector>

namespace Psypher
{
	/** How a file has fared that was to be put somewhere: it is there, could not be written, or the player has left it. */
	enum class EPutFile : uint8 { Done, Failed, Left };

	/** On a device whose folders the player cannot reach, such as a phone, files come in and go out through dialogs of the system's own,
	 * which open over the window, one at a time. */
	class IDeviceFiles
	{
	public:
		virtual ~IDeviceFiles() = default;
		/** The player picks the files of their copies; the game is begun from them, which is the program's to do. */
		virtual void PickGames() = 0;
		/** They pick files for a screen to look at; and those picked, once the dialog has closed (none: it was left). */
		virtual void Pick() = 0;
		virtual std::optional<std::vector<FGivenFile>> TakePicked() = 0;
		/** A file they put where they like, by this name or another, or the program's log; and how that went, once the dialog has closed. */
		virtual void Put(const std::string& Name, std::vector<uint8> Bytes) = 0;
		virtual void PutLog() = 0;
		virtual std::optional<EPutFile> TakePut() = 0;
	};
}
