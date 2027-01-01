#pragma once

#include <cstdio>
#include <string>

namespace Psypher::Tests
{
	/** A file a test writes its steps to, to be laid beside the original's; none when it cannot be made. */
	inline std::FILE* OpenStepLog(const std::string& Path)
	{
#ifdef _MSC_VER
		std::FILE* File = nullptr;
		return fopen_s(&File, Path.c_str(), "w") == 0 ? File : nullptr;
#else
		return std::fopen(Path.c_str(), "w");
#endif
	}
}
