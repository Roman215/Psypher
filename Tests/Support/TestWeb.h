#pragma once

#include "Games/WebPages.h"

#include <string>
#include <utility>
#include <vector>

namespace Psypher::Tests
{
	/** The web as the test plays it: what was asked for and opened, and the answer the test gives. */
	class FTestWeb final : public IWebPages
	{
	public:
		virtual uint32 Ask(const FWebQuery& Query) override
		{
			Asked.push_back(Query.Address);
			return bReaches ? static_cast<uint32>(Asked.size()) : 0;
		}
		virtual std::optional<FWebAnswer> TakeAnswer(uint32 Number) override
		{
			return Number == Asked.size() ? std::exchange(Answer, std::nullopt) : std::nullopt;
		}
		virtual bool Open(const std::string& Address) override
		{
			Opened.push_back(Address);
			return bReaches;
		}

		std::vector<std::string> Asked, Opened;
		std::optional<FWebAnswer> Answer;
		bool bReaches = true;
	};
}
