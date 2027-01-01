#pragma once

#include "Simulation/Interface/GameUpdates.h"

#include <functional>
#include <string>
#include <string_view>

namespace Psypher
{
	class IWebPages;

	/** Asks GitHub for the port's newest release and compares it with the version that runs. */
	class FUpdateCheck final : public IGameUpdates
	{
	public:
		/** The newest release as GitHub's service tells of it, and the page the player downloads it from. */
		static constexpr std::string_view ReleaseAddress = "https://api.github.com/repos/Roman215/Psypher/releases/latest";
		static constexpr std::string_view PageAddress = "https://github.com/Roman215/Psypher/releases/latest";

		/** Takes a line for the log. */
		using FLogged = std::function<void(const std::string& Line)>;

		/** The web outlasts it (none: nothing is asked). */
		PSYPHERCORE_API FUpdateCheck(IWebPages* InWeb, std::string InVersion, FLogged InLogged);

		const std::string& Running() const override { return Version; }
		const FUpdateNews& News() const override { return Known; }
		bool MayAsk() const override { return Web != nullptr; }
		PSYPHERCORE_API void Ask() override;
		PSYPHERCORE_API void OpenPage() override;

		/** The answer is taken once it has come. */
		PSYPHERCORE_API void Follow();

	private:
		/** What the service's answer tells. */
		FUpdateNews Read(const std::string& Body) const;

		IWebPages* Web;
		const std::string Version;
		FLogged Log;
		FUpdateNews Known;
		/** The question under way. */
		uint32 Asked = 0;
	};
}
