#pragma once

#include "Foundation/ByteSource.h"
#include "Foundation/Result.h"
#include "Platforms/PlayStation4/PfsImage.h"

#include <filesystem>
#include <string>
#include <vector>

namespace Psypher::PlayStation4
{
	/**
	 * A PS4 package as dump tools make it from a console's copy (a "fake" package), read in place: its file system
	 * image decrypted with the key its passcode gives, and the compressed image inside unpacked as it is read.
	 */
	class FPackage
	{
	public:
		/** Opens a package; an error when the file is no PS4 package or does not open with the dump tools' passcode. */
		PSYPHERCORE_API static TResult<FPackage> Open(const std::filesystem::path& Path);
		/** One whose bytes are had already, by the name it is told of under. */
		PSYPHERCORE_API static TResult<FPackage> Open(FByteSourcePtr File, const std::string& Name);

		/** The content's id, "EP1063-CUSA05262_00-ODINSPHERELE0000". */
		const std::string& ContentId() const { return Id; }

		/** The game's files, as an installed copy has them: "eboot.bin", "sce_sys/param.sfo", … */
		const std::vector<FPfsFile>& Files() const { return Image.Files(); }

		const FPfsFile* Find(std::string_view Path) const { return Image.Find(Path); }

		FByteSourcePtr OpenFile(const FPfsFile& File) const { return Image.OpenFile(File); }

		/** The game's trophy pack, which the package keeps beside its files; none in an update's. */
		const FByteSourcePtr& TrophyPack() const { return Trophies; }

	private:
		FPackage(std::string InId, FPfsImage InImage, FByteSourcePtr InTrophies)
			: Id(std::move(InId)), Image(std::move(InImage)), Trophies(std::move(InTrophies)) {}

		std::string Id;
		FPfsImage Image;
		FByteSourcePtr Trophies;
	};
}
