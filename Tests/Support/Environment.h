#pragma once

#include <cstdlib>
#include <optional>
#include <string>

namespace Psypher::Tests
{
	/** An environment variable's value, if it is set. */
	inline std::optional<std::string> EnvironmentValue(const char* Name)
	{
#ifdef _MSC_VER
		char* Value = nullptr;
		std::size_t Size = 0;
		if (_dupenv_s(&Value, &Size, Name) != 0 || Value == nullptr)
		{
			return std::nullopt;
		}
		std::string Result(Value);
		std::free(Value);
		return Result;
#else
		const char* Value = std::getenv(Name);
		return Value == nullptr ? std::nullopt : std::optional<std::string>(Value);
#endif
	}
}
