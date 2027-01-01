#include "Games/Achievements.h"
#include "Games/ClassicMemory.h"
#include "Input/PlayersTyping.h"
#include "Support/AchievementServer.h"
#include "Support/ClassicBook.h"

#include <bit>
#include <string>
#include <vector>

using namespace Psypher;
using namespace Psypher::Simulation;
using namespace Psypher::Tests;

namespace
{
	/** Achievements nobody has: they only look at the memory. */
	struct FOnlooker final : IGameAchievements
	{
		FAchievementsStatus Status() const override { return {}; }
		bool SignIn(const std::string&, const std::string&) override { return false; }
		void SignOut() override {}
		std::vector<FAchievement> List() override { return {}; }
		void BeginGame(const IConsoleMemory& InMemory) override { Memory = &InMemory; }
		void EndGame() override { Memory = nullptr; }
		void Follow() override { ++Steps; }
		std::optional<FAchievementNotice> TakeNotice() override { return std::nullopt; }
		const FTexture* Badge(const std::string&) override { return nullptr; }

		uint32 Read(uint32 Address, std::size_t Bytes = 4) const
		{
			std::array<uint8, 4> Into{};
			INFO(std::hex << Address);
			REQUIRE(Memory->Read(Address, std::span(Into).first(Bytes)) == Bytes);
			return std::bit_cast<uint32>(Into);
		}
		/** By way of a pointer that lies at an address, or is null. */
		uint32 By(uint32 Pointer, uint32 Off, std::size_t Bytes = 4) const { return Read(Read(Pointer) + Off, Bytes); }

		const IConsoleMemory* Memory = nullptr;
		int32 Steps = 0;
	};

	constexpr uint32 Core = 0x3FD478, FlagsAt = 0x1986114, BodyAt = 0x1986160, State = 0x1986168, Steps = 0x19865B8, Whole = 0x19865CC, Runs = 0x19865F8, Boss = 0x19865F9,
		StageAt = 0x19867B4, KeptWords = 0x19A2718, KeptBits = 0x19A2F1C;
	constexpr uint32 Life = 0x468, MostLife = 0x46C, StrengthLevel = 0x4AD, Pow = 0x7CC, Kind = 0x90, Won = 0xA4;
	enum : uint32 { IsStanding = 2, IsHome = 8, IsScene = 0x10 };
}

TEST_CASE("The console's memory tells of the Classic game what the original's would", "[Games][ClassicGame][Achievements]")
{
	FOnlooker Seen;
	{
		FBook Book;
		Book.Game->SetGameAchievements(&Seen, nullptr);
		REQUIRE(Seen.Memory != nullptr);
		std::array<uint8, 4> Bytes{};
		CHECK(Seen.Memory->Read(0x500000, Bytes) == 0);
		CHECK(Seen.Memory->Read(StageAt, Bytes) == 4);

		Book.Open("A1_3S.ZLD", 1, Strong(), 1, 3);
		CHECK(0 < Seen.Steps);
		// The game's own object leads to its flags and to whoever is played.
		CHECK(Seen.Read(Core) + 0x90 == BodyAt);
		REQUIRE(0 < Book.Until([&] { return Book.IsFighting(); }));
		const FClassicFlags& Flags = Book.Game->Played().Flags;
		const uint32 Words = Seen.By(FlagsAt, 0x10);
		CHECK(Seen.Read(Words + ClassicWord::Chapter * 4) == 1);
		CHECK(Seen.Read(Words + ClassicWord::Difficulty * 4) == static_cast<uint32>(Flags.Word(ClassicWord::Difficulty)));
		CHECK(Seen.Read(KeptWords) == static_cast<uint32>(GwendolynsBook));
		CHECK(Seen.Read(KeptWords + ClassicWord::FirstArea * 4) == static_cast<uint32>(Flags.Word(ClassicWord::FirstArea)));
		CHECK(Seen.Read(Runs, 1) == 1);
		CHECK(Seen.Read(Boss, 1) == 0);
		CHECK(Seen.By(StageAt, Won) == 4);
		CHECK(Seen.By(StageAt, Kind, 1) == static_cast<uint32>(Book.Plays().Walk()->Now().Kind));
		CHECK(Seen.By(BodyAt, Life) == static_cast<uint32>(Book.Her()->Life()));
		CHECK(Seen.By(BodyAt, MostLife) == static_cast<uint32>(Book.Her()->MostLife()));
		CHECK(Seen.By(BodyAt, StrengthLevel, 1) == 60);
		CHECK(std::bit_cast<float>(Seen.By(BodyAt, Pow)) == Book.Her()->Pow());

		// What a battle was reckoned is there as its clock stops, and stays; it is won once that has been told.
		bool bReckoned = false;
		Book.Game->Played().KeptFlags.SetBit(741, true);
		for (int32 Each = 0; Each < 12000 && !bReckoned; ++Each)
		{
			Book.Strike();
			bReckoned = Book.Plays().Score().has_value();
			CHECK(Seen.Read(Runs, 1) == (Book.Plays().Round()->IsClockRunning() ? 1u : 0u));
			CHECK((Seen.Read(Whole) != 0) == bReckoned);
		}
		Book.Pad = {};
		REQUIRE(bReckoned);
		CHECK(Seen.Read(Runs, 1) == 0);
		CHECK(Seen.Read(Whole) == static_cast<uint32>(Book.Plays().Score()->Whole));
		CHECK(Seen.Read(Steps) == static_cast<uint32>(Book.Plays().Round()->StepsTaken()));
		CHECK((Seen.By(StageAt, Won) & 1) == 0);
		CHECK(Seen.Read(KeptBits + 741 / 8, 1) == 1u << 741 % 8);
		REQUIRE(0 < Book.Until([&] { return Book.IsWon(); }));
		CHECK((Seen.By(StageAt, Won) & 1) == 1);
		CHECK((Seen.Read(State) & (IsStanding | IsHome | IsScene)) == 0);

		Book.Press(EPadButton::Options);
		REQUIRE(Book.Game->Paused() != nullptr);
		CHECK((Seen.Read(State) & IsStanding) != 0);
	}
	CHECK(Seen.Memory == nullptr);
}

TEST_CASE("In a scene of Classic's nobody is played, and Alice in her room is none of the five", "[Games][ClassicGame][Achievements]")
{
	FOnlooker Seen;
	FBook Book;
	Book.Game->SetGameAchievements(&Seen, nullptr);
	Book.Game->Played().Flags.SetBit(ClassicBit::Asked, true);
	Book.Enter(false);
	REQUIRE(0 < Book.Until([&] { return Book.Does(AliceDoes::Free); }));
	CHECK(Seen.Read(BodyAt) != 0);
	CHECK(Seen.By(BodyAt, MostLife) == 1);
	CHECK(std::bit_cast<float>(Seen.By(BodyAt, Pow)) == FClassicPlayer::MostPow);
	CHECK(Seen.By(BodyAt, StrengthLevel, 1) == 0);
	CHECK(Seen.Read(StageAt) == 0);
	CHECK(Seen.By(StageAt, Kind, 1) == 0);
	Book.Game->OpenBook(GwendolynsBook);
	REQUIRE(0 < Book.Until([&] { return Book.Game->Prologue() != nullptr && Book.Game->Prologue()->HasBegun(); }, 600));
	for (int32 Each = 0; Each < 60; ++Each) { Book.Step(); }
	Book.Press(EPadButton::Options);
	REQUIRE(0 <= Book.Until([&] { return Book.Game->Plays() != nullptr && Book.Game->Stage().TellsStory(); }, 900));
	Book.Step();
	CHECK(Seen.Read(BodyAt) == 0);
	CHECK(Seen.Read(State) == IsScene);
}

TEST_CASE("What is unlocked in Classic is told over the game with its picture", "[Games][ClassicGame][Achievements]")
{
	FBook Book;
	FAchievementServer Server;
	FAchievements Achievements(Server, "1.2.3", Book.Folder.Path / "RetroAchievements", [](const std::string&) {});
	FPlayersTyping Typed;
	Book.Game->SetGameAchievements(&Achievements, &Typed);
	REQUIRE(Achievements.SignIn("Ingway", "Psalms"));
	for (int32 Each = 0; Each < 8; ++Each) { Achievements.Update(0.1); }
	REQUIRE(Achievements.Status().State == EAchievementsState::Ready);
	Book.Open("A1_3S.ZLD", 1, Strong(), 1, 3);
	const auto IsTold = [&] { return !Book.Game->Telling().IsFree(); };
	REQUIRE(0 <= Book.Until([&] { return Achievements.Status().Unlocked == 2; }));
	CHECK(Book.IsFighting());
	// Its picture is asked for, and waited with for a while.
	REQUIRE_FALSE(IsTold());
	for (int32 Each = 0; Each < 20; ++Each) { Book.Step(); }
	CHECK_FALSE(IsTold());
	Achievements.Update(0.1);
	Achievements.Update(0.1);
	Book.Step();
	CHECK(IsTold());
	CHECK(0 < Book.Frame.Views()[Presentation::FTrophyNotice::View].Items.size());
	REQUIRE(0 < Book.Until([&] { return !IsTold(); }, Presentation::FTrophyNotice::Stands));
	Book.Game.reset();
	Achievements.Update(20.0);
	CHECK(Achievements.Status().State == EAchievementsState::Loading);
}
