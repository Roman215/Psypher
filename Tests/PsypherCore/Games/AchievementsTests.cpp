#include "Foundation/WholeFiles.h"
#include "Games/Achievements.h"
#include "Games/ClassicMemory.h"
#include "Input/PlayersTyping.h"
#include "Support/AchievementServer.h"
#include "Support/ClassicBook.h"
#include "Text/PortLines.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	/** A memory the test writes: 0 wherever the set looks, but for what lies nowhere. */
	struct FTestMemory final : IConsoleMemory
	{
		uint32 Read(uint32 Address, std::span<uint8> Into) const override
		{
			if (Address == Nowhere) { return 0; }
			for (std::size_t Byte = 0; Byte < Into.size(); ++Byte)
			{
				const auto Found = Bytes.find(Address + static_cast<uint32>(Byte));
				Into[Byte] = Found != Bytes.end() ? Found->second : uint8{0};
			}
			return static_cast<uint32>(Into.size());
		}

		static constexpr uint32 Nowhere = 0x500000, ClockRuns = 0x19865F8;
		std::map<uint32, uint8> Bytes;
	};

	/** A player's achievements at the stand-in service, and what the log was told. */
	struct FPlayerAtServer
	{
		explicit FPlayerAtServer(const std::filesystem::path& Folder)
			: Achievements(Server, "1.2.3", Folder, [this](const std::string& Line) { Lines.push_back(Line); })
		{
		}

		/** What was asked is answered, and what that asks for in turn. */
		void Wait(double Seconds = 0.8)
		{
			for (int32 Times = 0; Times < 8; ++Times) { Achievements.Update(Seconds / 8.0); }
		}

		void SignIn()
		{
			REQUIRE(Achievements.SignIn("Ingway", "Psalms"));
			Wait();
		}

		/** The game takes so many steps with its clock so. */
		void Play(int32 Steps, bool bRuns)
		{
			Memory.Bytes[FTestMemory::ClockRuns] = bRuns ? 1 : 0;
			for (int32 Step = 0; Step < Steps; ++Step) { Achievements.Follow(); }
		}

		EAchievementsState State() const { return Achievements.Status().State; }

		FAchievementServer Server;
		std::vector<std::string> Lines;
		FTestMemory Memory;
		FAchievements Achievements;
	};

	std::string Kept(const std::filesystem::path& File)
	{
		const auto Read = ReadWholeFile(File);
		return Read && *Read ? std::string((*Read)->begin(), (*Read)->end()) : std::string("(none)");
	}

	void Keep(const std::filesystem::path& File, std::string_view Text)
	{
		REQUIRE_FALSE(ReplaceWholeFile(File, {reinterpret_cast<const uint8*>(Text.data()), Text.size()}));
	}
}

TEST_CASE("Nothing is asked of RetroAchievements until the player signs in, and nothing after they sign out", "[Games][Achievements]")
{
	const FSavesFolder Folder;
	const std::filesystem::path Account = Folder.Path / "Account.txt";
	{
		FPlayerAtServer Player(Folder.Path);
		Player.Achievements.BeginGame(Player.Memory);
		Player.Play(4, true);
		Player.Wait();
		CHECK(Player.Server.Asked.empty());
		CHECK(Player.Achievements.Status() == FAchievementsStatus{});
		CHECK_FALSE(Player.Achievements.SignIn("", "Psalms"));
		CHECK_FALSE(Player.Achievements.SignIn("Ingway", ""));
		CHECK(Player.Server.Asked.empty());

		REQUIRE(Player.Achievements.SignIn("Ingway", "Psalms"));
		CHECK(Player.State() == EAchievementsState::SigningIn);
		CHECK_FALSE(Player.Achievements.SignIn("Ingway", "Psalms"));
		Player.Wait();
		CHECK(Player.Achievements.Status() == FAchievementsStatus{EAchievementsState::Ready, ESignInProblem::None, "Ingway", 1, 5});
		CHECK(Kept(Account) == "Ingway\nFrog\n");
		for (const std::string& Line : Player.Lines) { CHECK(Line.find("Psalms") == std::string::npos); }
	}
	{
		// The next session signs in by itself, by the token, once the Classic game is played.
		FPlayerAtServer Player(Folder.Path);
		Player.Wait();
		CHECK(Player.Server.Asked.empty());
		Player.Achievements.BeginGame(Player.Memory);
		CHECK(Player.Achievements.Status().Player == "Ingway");
		Player.Wait();
		CHECK(Player.State() == EAchievementsState::Ready);
		CHECK(Player.Server.WasAsked("login2", "t=Frog"));
		CHECK_FALSE(Player.Server.WasAsked("login2", "p=Psalms"));

		Player.Achievements.SignOut();
		CHECK(Player.Achievements.Status() == FAchievementsStatus{});
		CHECK(Kept(Account) == "(none)");
		const std::size_t Asked = Player.Server.Asked.size();
		Player.Play(4, true);
		Player.Wait(200.0);
		CHECK(Player.Server.Asked.size() == Asked);
	}
}

TEST_CASE("A sign-in that fails says whether it was turned down or not answered", "[Games][Achievements]")
{
	const FSavesFolder Folder;
	FPlayerAtServer Player(Folder.Path);
	Player.Achievements.BeginGame(Player.Memory);
	REQUIRE(Player.Achievements.SignIn("Ingway", "Psalm"));
	Player.Wait();
	CHECK(Player.Achievements.Status() == FAchievementsStatus{EAchievementsState::SignedOut, ESignInProblem::Refused});

	Player.Server.bReached = false;
	REQUIRE(Player.Achievements.SignIn("Ingway", "Psalms"));
	Player.Wait();
	CHECK(Player.Achievements.Status() == FAchievementsStatus{EAchievementsState::SignedOut, ESignInProblem::Unreachable});
	Player.Server.bReached = true;
	Player.SignIn();
	CHECK(Player.State() == EAchievementsState::Ready);
}

TEST_CASE("A sign-in kept from before outlasts a service that is away, and not one that turns it down", "[Games][Achievements]")
{
	const FSavesFolder Folder;
	Keep(Folder.Path / "Account.txt", "Ingway\nFrog\n");
	{
		FPlayerAtServer Player(Folder.Path);
		Player.Server.bReached = false;
		Player.Achievements.BeginGame(Player.Memory);
		Player.Wait();
		CHECK(Player.Achievements.Status() == FAchievementsStatus{EAchievementsState::Unreachable, ESignInProblem::None, "Ingway"});
		Player.Server.bReached = true;
		Player.Wait();
		CHECK(Player.State() == EAchievementsState::Unreachable);
		Player.Wait(80.0);
		CHECK(Player.State() == EAchievementsState::Ready);
	}
	Keep(Folder.Path / "Account.txt", "Ingway\nToad\n");
	FPlayerAtServer Player(Folder.Path);
	Player.Achievements.BeginGame(Player.Memory);
	Player.Wait();
	CHECK(Player.Achievements.Status() == FAchievementsStatus{EAchievementsState::SignedOut, ESignInProblem::Refused});
	CHECK(Kept(Folder.Path / "Account.txt") == "(none)");
}

TEST_CASE("Achievements are unlocked by what the memory tells, told and reported once", "[Games][Achievements]")
{
	const FSavesFolder Folder;
	{
		FPlayerAtServer Player(Folder.Path);
		Player.Achievements.BeginGame(Player.Memory);
		Player.SignIn();
		std::vector<FAchievement> List = Player.Achievements.List();
		REQUIRE(List.size() == 5);
		CHECK(List[0].Title == "First Steps");
		CHECK(List[0].Description == "Begin a battle.");
		CHECK(List[0].Points == 1);
		CHECK_FALSE(List[0].bUnlocked);
		CHECK(List[4].Title == "Before");
		CHECK(List[4].bUnlocked);

		// One is unlocked as it comes to be so, not where it was from the start.
		Player.Play(5, false);
		CHECK_FALSE(Player.Achievements.TakeNotice());
		Player.Play(5, true);
		const std::optional<FAchievementNotice> Notice = Player.Achievements.TakeNotice();
		REQUIRE(Notice);
		CHECK(Notice->Title == "First Steps");
		CHECK_FALSE(Player.Achievements.TakeNotice());
		CHECK(Player.Achievements.Badge(Notice->Badge) == nullptr);
		Player.Wait();
		CHECK(Player.Server.PicturesAsked == 1);
		const FTexture* const Badge = Player.Achievements.Badge(Notice->Badge);
		REQUIRE(Badge != nullptr);
		CHECK(Badge->Width == 64);
		CHECK(Player.Server.TimesAsked("awardachievement", "a=2") == 1);
		CHECK(Player.Achievements.Status().Unlocked == 2);
		List = Player.Achievements.List();
		const auto Patience = std::ranges::find(List, "Patience", &FAchievement::Title);
		REQUIRE(Patience != List.end());
		CHECK_FALSE(Patience->Progress.empty());
		// What lies where nobody knows is never taken for 0.
		CHECK_FALSE(std::ranges::find(List, "Elsewhere", &FAchievement::Title)->bUnlocked);

		// A game begun anew comes to the same, with nothing left to unlock.
		Player.Achievements.EndGame();
		Player.Achievements.BeginGame(Player.Memory);
		Player.Play(5, false);
		Player.Play(5, true);
		CHECK_FALSE(Player.Achievements.TakeNotice());
		CHECK(Player.Server.TimesAsked("achievementsets") == 1);

		// Left for a while, the service hears of it no longer; begun again, the set is asked for once more.
		Player.Achievements.EndGame();
		Player.Wait(20.0);
		CHECK(Player.State() == EAchievementsState::Loading);
		const std::size_t Asked = Player.Server.Asked.size();
		Player.Wait(400.0);
		CHECK(Player.Server.Asked.size() == Asked);
		Player.Achievements.BeginGame(Player.Memory);
		Player.Wait();
		CHECK(Player.State() == EAchievementsState::Ready);
		CHECK(Player.Server.TimesAsked("achievementsets") == 2);
	}
	// The words to a client the service doesn't know are the log's, and none of the list.
	FPlayerAtServer Player(Folder.Path);
	Player.Achievements.BeginGame(Player.Memory);
	Player.Wait();
	Player.Play(400, false);
	CHECK_FALSE(Player.Achievements.TakeNotice());
	CHECK(std::ranges::any_of(Player.Lines, [](const std::string& Line) { return Line.find("Unknown Emulator") != std::string::npos; }));
}

TEST_CASE("An unlock that is not answered is reported once the service is back", "[Games][Achievements]")
{
	const FSavesFolder Folder;
	FPlayerAtServer Player(Folder.Path);
	Player.Achievements.BeginGame(Player.Memory);
	Player.SignIn();
	Player.Play(2, false);
	Player.Server.bReached = false;
	Player.Play(2, true);
	REQUIRE(Player.Achievements.TakeNotice());
	Player.Wait();
	CHECK(std::ranges::any_of(Player.Lines, [](const std::string& Line) { return Line.find("cannot be reached") != std::string::npos; }));
	CHECK(Player.Achievements.Status().Unlocked == 2);
}

TEST_CASE("A game RetroAchievements does not know has none of its achievements", "[Games][Achievements]")
{
	const FSavesFolder Folder;
	FPlayerAtServer Player(Folder.Path);
	Player.Server.bKnowsGame = false;
	Player.Achievements.BeginGame(Player.Memory);
	Player.SignIn();
	CHECK(Player.State() == EAchievementsState::UnknownGame);
	CHECK(Player.Achievements.List().empty());
	Player.Play(4, true);
	CHECK_FALSE(Player.Achievements.TakeNotice());
}

TEST_CASE("What is typed is a text's while a menu asks for one", "[Input][Achievements]")
{
	FPlayersTyping Typed;
	Typed.Add("lost");
	CHECK(Typed.Text().empty());
	Typed.Start("Ing", false);
	CHECK(Typed.IsAsked());
	Typed.Add("w\r\nay\xC3\xA9");
	CHECK(Typed.Text() == "Ingway\xC3\xA9");
	Typed.Erase();
	CHECK(Typed.Text() == "Ingway");
	Typed.Add(std::string(400, 'x'));
	CHECK(Typed.Text().size() == FPlayersTyping::MostBytes);
	Typed.Close(ETypingEnd::Done);
	CHECK(Typed.End() == ETypingEnd::Done);
	Typed.Stop();
	CHECK(Typed.Text().empty());
	CHECK(Typed.End() == ETypingEnd::None);
	Typed.Close(ETypingEnd::Done);
	CHECK(Typed.End() == ETypingEnd::None);
	Typed.Start("", true);
	CHECK(Typed.IsSecret());
	CHECK(Typed.Asked() == 2);
}
