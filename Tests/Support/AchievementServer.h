#pragma once

#include "Games/WebPages.h"

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace Psypher::Tests
{
	/** RetroAchievements as a test plays it, with an account ("Ingway", "Psalms", whose token is "Frog") and a set of the test's own for the
	 * Classic game. Every answer comes with the next time it is asked for. */
	class FAchievementServer final : public IWebPages
	{
	public:
		/** What they are for: one was unlocked before; a clock that runs; a battle won; one that is counted; one that reads what is known to
		 * nobody. */
		enum : int32 { Before = 1, Begins, Wins, Patience, Unknown };

		uint32 Ask(const FWebQuery& Query) override;
		std::optional<FWebAnswer> TakeAnswer(uint32 Number) override;
		bool Open(const std::string&) override { return false; }

		/** A request of a kind ("login2") was asked, with a field ("p=Psalms") in its form. */
		bool WasAsked(std::string_view Kind, std::string_view Field = {}) const { return 0 < TimesAsked(Kind, Field); }
		int32 TimesAsked(std::string_view Kind, std::string_view Field = {}) const;

		/** False: nothing is answered. */
		bool bReached = true;
		/** False: the service has no such game. */
		bool bKnowsGame = true;
		std::vector<FWebQuery> Asked;
		/** The pictures asked for. */
		int32 PicturesAsked = 0;

	private:
		FWebAnswer AnswerTo(const FWebQuery& Query);

		std::map<uint32, FWebAnswer> Answers;
		uint32 LastNumber = 0;
	};
}
