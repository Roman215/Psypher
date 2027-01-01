#include "App/SystemWebPages.h"
#include "Games/Achievements.h"
#include "Games/ClassicMemory.h"
#include "Games/UpdateCheck.h"
#include "Kit/WebFetch.h"
#include "Kit/WebRequest.h"

#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_timer.h>
#include <catch_amalgamated.hpp>

#include <algorithm>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace
{
	/** The answer to a request, waited for past the time a server has: some systems drop what others refuse at once. */
	std::optional<SdlKit::FWebPage> AnswerTo(SdlKit::FWebRequest& Request)
	{
		for (int Waited = 0; Waited < (SdlKit::AnswerSeconds + 5) * 100; ++Waited)
		{
			if (std::optional<SdlKit::FWebPage> Page = Request.Take())
			{
				return Page;
			}
			SDL_Delay(10);
		}
		return std::nullopt;
	}
}

TEST_CASE("A web request nobody answers ends with no status and no page", "[Sdl]")
{
	// Nothing listens at this computer's own port 1, and the second is no address: neither test leaves the computer.
	for (const char* Address : {"http://127.0.0.1:1/latest", "no address"})
	{
		CAPTURE(Address);
		SdlKit::FWebRequest Request({Address, "Psypher/Test"});
		const std::optional<SdlKit::FWebPage> Page = AnswerTo(Request);
		REQUIRE(Page);
		CHECK(Page->Status == 0);
		CHECK(Page->Body.empty());
		CHECK_FALSE(Request.Take());
	}
}

TEST_CASE("A web request can be given up before its answer", "[Sdl]")
{
	const Uint64 Begun = SDL_GetTicks();
	{
		const SdlKit::FWebRequest Request({"http://127.0.0.1:1/latest", "Psypher/Test"});
	}
	CHECK(SDL_GetTicks() - Begun < 10000);
}

// Asks GitHub itself, so it runs only when it is named: PsypherSdlTests "[Web]". Until the port has a release GitHub answers 404.
TEST_CASE("The newest release is learnt from GitHub", "[.][Web]")
{
	Psypher::Sdl::FSystemWebPages Web;
	std::string Told;
	Psypher::FUpdateCheck Updates(&Web, "0.0.1", [&Told](const std::string& Line) { Told = Line; });
	Updates.Ask();
	for (int Waited = 0; Waited < 3000 && Updates.News().State == Psypher::EUpdateState::Asking; ++Waited)
	{
		SDL_Delay(10);
		Updates.Follow();
	}
	WARN(Told);
	if (Updates.News().State == Psypher::EUpdateState::Newer)
	{
		CHECK_FALSE(Updates.News().Version.empty());
	}
	else
	{
		CHECK(Told == "GitHub does not tell of the newest version (status 404)");
	}
}

// Asks RetroAchievements itself, with an account given in the environment: PsypherSdlTests "[RetroAchievements]". It unlocks nothing.
TEST_CASE("The Classic game's achievements are learnt from RetroAchievements", "[.][RetroAchievements]")
{
	using namespace Psypher;
	const char* const Name = SDL_getenv("RETROACHIEVEMENTS_USER");
	const char* const Password = SDL_getenv("RETROACHIEVEMENTS_PASSWORD");
	if (Name == nullptr || Password == nullptr) { SKIP("no account is given"); }
	const std::filesystem::path Folder = std::filesystem::temp_directory_path() / "PsypherTests-RetroAchievements";
	std::filesystem::remove_all(Folder);
	Sdl::FSystemWebPages Web;
	const FClassicMemory Memory;
	const auto Waits = [](FAchievements& Achievements, EAchievementsState For)
	{
		for (int Waited = 0; Waited < 6000 && Achievements.Status().State != For; ++Waited)
		{
			SDL_Delay(10);
			Achievements.Update(0.01);
		}
		return Achievements.Status().State == For;
	};
	{
		FAchievements Achievements(Web, "0.0.1", Folder, [](const std::string&) {});
		Achievements.BeginGame(Memory);
		REQUIRE(Achievements.SignIn(Name, "not the password"));
		REQUIRE(Waits(Achievements, EAchievementsState::SignedOut));
		CHECK(Achievements.Status().Problem == ESignInProblem::Refused);
		REQUIRE(Achievements.SignIn(Name, Password));
		REQUIRE(Waits(Achievements, EAchievementsState::Ready));
		const std::vector<FAchievement> List = Achievements.List();
		CHECK(100 < List.size());
		CHECK(Achievements.Status().Count == static_cast<int32>(List.size()));
		CHECK(std::ranges::none_of(List, [](const FAchievement& Each) { return Each.Title.empty() || Each.Points < 0; }));
	}
	// Begun again, it signs in by what was kept.
	FAchievements Again(Web, "0.0.1", Folder, [](const std::string&) {});
	Again.BeginGame(Memory);
	REQUIRE(Waits(Again, EAchievementsState::Ready));
	Again.SignOut();
	CHECK(Again.Status().State == EAchievementsState::SignedOut);
	std::filesystem::remove_all(Folder);
}
