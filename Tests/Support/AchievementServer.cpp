#include "Support/AchievementServer.h"

#include "Formats/Png.h"
#include "Games/Achievements.h"

#include <catch_amalgamated.hpp>

#include <algorithm>

namespace Psypher::Tests
{
	namespace
	{
		/** An achievement as the service tells of it. */
		std::string One(int32 Number, std::string_view Title, std::string_view Description, int32 Points, std::string_view When)
		{
			const std::string Badge = "0000" + std::to_string(Number % 10), Pictures = "https://example.org/Badge/" + Badge;
			return R"({"ID":)" + std::to_string(Number) + R"(,"MemAddr":")" + std::string(When) + R"(","Title":")" + std::string(Title) + R"(","Description":")"
				+ std::string(Description) + R"(","Points":)" + std::to_string(Points) + R"(,"Author":"","Modified":1,"Created":1,"BadgeName":")" + Badge
				+ R"(","Flags":3,"Type":null,"Rarity":0,"RarityHardcore":0,"BadgeURL":")" + Pictures + R"(.png","BadgeLockedURL":")" + Pictures + R"(_lock.png"})";
		}

		std::string Set()
		{
			constexpr int32 Warning = 101000001;
			using EOne = FAchievementServer;
			return R"({"Success":true,"GameId":7,"Title":"The Game","ImageIconUrl":"https://example.org/Images/1.png","RichPresenceGameId":7,
				"RichPresencePatch":"Display:\nReading","ConsoleId":21,"Sets":[{"Title":null,"Type":"core","AchievementSetId":70,"GameId":7,
				"ImageIconUrl":"https://example.org/Images/1.png","Achievements":[)"
				+ One(Warning, "Warning: Unknown Emulator", "Hardcore unlocks cannot be earned using this emulator.", 0, "1=1.300.") + ","
				+ One(EOne::Before, "Before", "Unlocked before.", 5, "0xX019a2d58=9999") + ","
				+ One(EOne::Begins, "First Steps", "Begin a battle.", 1, "0xH019865f8=1_d0xH019865f8=0") + ","
				+ One(EOne::Wins, "Won", "Win a battle.", 10, "I:0xX019867b4_0xM000000a4=1_I:0xX019867b4_d0xM000000a4=0_I:0xX003fd478&33554431_0xX00000090!=0") + ","
				+ One(EOne::Patience, "Patience", "Wait for a long while.", 25, "M:1=1.100000.") + ","
				+ One(EOne::Unknown, "Elsewhere", "Nobody knows what lies there.", 3, "0xX00500000=0") + R"(],"Leaderboards":[]}]})";
		}

		bool Has(const FWebQuery& Query, std::string_view Field) { return ("&" + Query.Form + "&").find("&" + std::string(Field) + "&") != std::string::npos; }
	}

	uint32 FAchievementServer::Ask(const FWebQuery& Query)
	{
		// The service wants the port's name and the library's on everything it is asked.
		CHECK(Query.Agent.starts_with("Psypher/1.2.3 ("));
		CHECK(Query.Agent.find(") rcheevos/12.5") != std::string::npos);
		Asked.push_back(Query);
		Answers[++LastNumber] = bReached ? AnswerTo(Query) : FWebAnswer{};
		return LastNumber;
	}

	std::optional<FWebAnswer> FAchievementServer::TakeAnswer(uint32 Number)
	{
		const auto Found = Answers.extract(Number);
		return Found ? std::optional(Found.mapped()) : std::nullopt;
	}

	int32 FAchievementServer::TimesAsked(std::string_view Kind, std::string_view Field) const
	{
		return static_cast<int32>(std::ranges::count_if(Asked, [&](const FWebQuery& Query) { return Has(Query, "r=" + std::string(Kind)) && (Field.empty() || Has(Query, Field)); }));
	}

	FWebAnswer FAchievementServer::AnswerTo(const FWebQuery& Query)
	{
		if (Query.Address.starts_with("https://example.org/Badge/"))
		{
			++PicturesAsked;
			constexpr uint32 Side = 64;
			const std::vector<uint8> File = WritePng(Side, Side, std::vector<uint8>(Side * Side * 4, 0xFF));
			return {200, std::string(File.begin(), File.end())};
		}
		if (Has(Query, "r=login2"))
		{
			if (Has(Query, "u=Ingway") && (Has(Query, "p=Psalms") || Has(Query, "t=Frog")))
			{
				return {200, R"({"Success":true,"User":"Ingway","AvatarUrl":"https://example.org/Ingway.png","Token":"Frog","Score":0,"SoftcoreScore":5,"Messages":0,"Permissions":1,"AccountType":"Registered"})"};
			}
			return {401, R"({"Success":false,"Status":401,"Code":"invalid_credentials","Error":"Invalid user/password combination. Please try again."})"};
		}
		// Everything else is asked with the token alone.
		CHECK(Has(Query, "u=Ingway"));
		CHECK(Has(Query, "t=Frog"));
		CHECK(Query.Form.find("Psalms") == std::string::npos);
		if (Has(Query, "r=achievementsets"))
		{
			return bKnowsGame && Has(Query, "m=" + std::string(FAchievements::GameHash)) ? FWebAnswer{200, Set()}
				: FWebAnswer{404, R"({"Success":false,"Status":404,"Code":"not_found","Error":"Unknown game"})"};
		}
		if (Has(Query, "r=startsession"))
		{
			return {200, R"({"Success":true,"ServerNow":1700000000,"Unlocks":[{"ID":1,"When":1600000000}],"HardcoreUnlocks":[]})"};
		}
		// Casual unlocks alone.
		if (Has(Query, "r=awardachievement")) { CHECK(Has(Query, "h=0")); }
		return {200, R"({"Success":true})"};
	}
}
