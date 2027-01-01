#pragma once

#include "Games/GameLibrary.h"

#include <filesystem>
#include <string>
#include <vector>

namespace Psypher::Sdl
{
	/** The files of their copies the player has picked on a device whose folders cannot be looked through: their addresses, by which the
	 * system opens them again the next time too, kept in a file. */
	class FPickedFiles
	{
	public:
		/** Those a file has from before. */
		explicit FPickedFiles(std::filesystem::path InFile);

		/** Files just picked: one of the name of an earlier takes its place. */
		void Add(const std::vector<std::string>& Addresses);
		/** Each by its name, opened where it still can be. */
		std::vector<FGivenFile> Open() const;
		/** One of them by its address alone. */
		static FGivenFile Open(const std::string& Name, const std::string& Address);
		/** Those that cannot be opened: their names; and they are among these no more. */
		std::vector<std::string> Gone() const;
		void ForgetGone();

	private:
		struct FPicked
		{
			std::string Name, Address;
		};

		void Keep() const;

		const std::filesystem::path File;
		std::vector<FPicked> Files;
	};
}
