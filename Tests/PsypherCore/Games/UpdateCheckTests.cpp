#include "Games/UpdateCheck.h"
#include "Simulation/Interface/UpdateList.h"
#include "Simulation/PortOptions.h"
#include "Support/TestWeb.h"
#include "Text/PortLines.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	/** The release service's answer, with a tag, its notes naming another. */
	std::string Release(const std::string& Tag)
	{
		return R"({"url": "https://example.org/1", "body": "Its \"tag_name\": \"v9.9.9\" is not this.", "tag_name" : ")" + Tag + R"(", "name": "Psypher"})";
	}

	bool Knows(const FUpdateCheck& Check, EUpdateState State, const std::string& Version = {})
	{
		return Check.News().State == State && Check.News().Version == Version;
	}

	/** A version's check answered so. */
	FUpdateNews After(const std::string& Version, const std::string& Body, int32 Status = 200)
	{
		FTestWeb Web;
		FUpdateCheck Check(&Web, Version, [](const std::string&) {});
		Check.Ask();
		REQUIRE(Knows(Check, EUpdateState::Asking));
		Web.Answer = {Status, Body};
		Check.Follow();
		return Check.News();
	}
}

TEST_CASE("The port asks for its newest version once at a time and tells a newer one from its own", "[Games][Updates]")
{
	FTestWeb Web;
	std::vector<std::string> Lines;
	FUpdateCheck Check(&Web, "0.1.0", [&](const std::string& Line) { Lines.push_back(Line); });
	CHECK(Check.MayAsk());
	CHECK(Knows(Check, EUpdateState::Unasked));
	Check.Follow();
	CHECK(Web.Asked.empty());

	Check.Ask();
	CHECK(Web.Asked == std::vector<std::string>{std::string(FUpdateCheck::ReleaseAddress)});
	Check.Ask();
	CHECK(Web.Asked.size() == 1);
	Check.Follow();
	CHECK(Knows(Check, EUpdateState::Asking));
	CHECK(Lines.empty());

	Web.Answer = {200, Release("v0.1.1")};
	Check.Follow();
	CHECK(Knows(Check, EUpdateState::Newer, "0.1.1"));
	CHECK(Lines.size() == 1);
	Check.OpenPage();
	CHECK(Web.Opened == std::vector<std::string>{std::string(FUpdateCheck::PageAddress)});
}

TEST_CASE("The port's versions are compared by their numbers", "[Games][Updates]")
{
	CHECK(After("0.1.5", Release("v0.1.5")).State == EUpdateState::Current);
	CHECK(After("0.1.5", Release("0.1.4")).State == EUpdateState::Current);
	CHECK(After("0.1.9", Release("v0.1.10")).Version == "0.1.10");
	CHECK(After("0.9.9", Release("v1.0")).Version == "1.0.0");
	CHECK(After("0.1.5", Release("v0.1.5.1")).Version == "0.1.5.1");
}

TEST_CASE("An answer that names no version tells of none, and it can be asked for again", "[Games][Updates]")
{
	for (const std::string& Body : {std::string(), std::string("{}"), std::string("\"tag_name\""), std::string("\"tag_name\": 7"), std::string("\"tag_name\": \"v0.1.6"),
		Release(""), Release("nightly"), Release("v0.1.6-beta"), Release("v0..6"), Release("v1.2.3.4.5"), Release("v99999999.0.0")})
	{
		INFO(Body);
		CHECK(After("0.1.5", Body).State == EUpdateState::Failed);
	}
	CHECK(After("0.1.5", Release("v0.1.6"), 404).State == EUpdateState::Failed);
	CHECK(After("0.1.5", "", 0).State == EUpdateState::Failed);

	FTestWeb Web;
	FUpdateCheck Check(&Web, "0.1.5", [](const std::string&) {});
	Web.bReaches = false;
	Check.Ask();
	CHECK(Knows(Check, EUpdateState::Failed));
	Web.bReaches = true;
	Check.Ask();
	Web.Answer = {200, Release("v0.1.5")};
	Check.Follow();
	CHECK(Knows(Check, EUpdateState::Current));

	FUpdateCheck Alone(nullptr, "0.1.5", [](const std::string&) {});
	CHECK_FALSE(Alone.MayAsk());
	Alone.Ask();
	Alone.Follow();
	Alone.OpenPage();
	CHECK(Knows(Alone, EUpdateState::Unasked));
}

TEST_CASE("The updates' page asks, then opens the page of a newer version, and keeps whether it is asked at the start", "[Games][Updates][Options]")
{
	enum ERow : int32 { Newest, AtStart, Defaults };
	FTestWeb Web;
	FUpdateCheck Check(&Web, "0.1.0", [](const std::string&) {});
	FUpdateList Page;
	FPortOptions Options;
	Page.Read(Check, Options);
	REQUIRE(Page.Count() == 3);
	CHECK(Page.Title() == PortLine::Updates);
	CHECK(FUpdateList::NameOf(Check) == PortLine::Updates);
	const auto Shown = [&](int32 Row) { return Page.Value(Row).Line; };
	CHECK(Shown(Newest) == PortLine::FirstUpdateState);
	CHECK(Page.HelpOf(Newest) == PortLine::AsksNowHelp);

	Page.Take(Newest);
	CHECK(Web.Asked.size() == 1);
	CHECK(Shown(Newest) == PortLine::FirstUpdateState + static_cast<int32>(EUpdateState::Asking));
	Web.Answer = {200, Release("v0.2.0")};
	Check.Follow();
	CHECK(FUpdateList::NameOf(Check) == PortLine::UpdateAvailable);
	CHECK(PortLineIn(ELanguage::English, Shown(Newest)) == "0.2.0");
	CHECK(Page.HelpOf(Newest) == PortLine::OpensPageHelp);
	Page.Take(Newest);
	CHECK(Web.Asked.size() == 1);
	CHECK(Web.Opened.size() == 1);

	CHECK(Shown(AtStart) == PortLine::On);
	Page.Change(AtStart, -1);
	Page.Hand(Options);
	CHECK_FALSE(Options.bAsksForUpdates);
	CHECK(Shown(AtStart) == PortLine::Off);
	Page.Take(Defaults);
	Page.Hand(Options);
	CHECK(Options.bAsksForUpdates);
}
