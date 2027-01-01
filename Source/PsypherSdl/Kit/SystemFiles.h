#pragma once

#include <string>

namespace SdlKit
{
	/** The name of a file the player has picked in the system's own dialog, by the address that gave (FFileDialog): where files have paths, the
	 * path's last part. */
	std::string NameOfPickedFile(const std::string& Address);
	/** The program may open it from now on, the next time it runs too, which needs nothing where files have paths; and needs it no more. */
	void KeepPickedFile(const std::string& Address);
	void ForgetPickedFile(const std::string& Address);
}
