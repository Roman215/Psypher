#include "Formats/ClassicZone.h"
#include "Simulation/Classic/ClassicChat.h"
#include "Simulation/Classic/ClassicTalker.h"

#include "Support/ClassicBook.h"

#include <array>
#include <string>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	/** A home of a book, come to by whoever's it is. */
	struct FHome : FBook
	{
		/** The home of a chapter whose stage is told by a script of that name. */
		FHome(int32 BookOf, int32 Chapter, std::string_view Script)
		{
			const std::string Zone = std::string(1, static_cast<char>('A' + BookOf)) + std::to_string(Chapter) + "_1H.ZLD";
			TResult<FGameFiles> Classic = Files.OfMode(EArchiveSet::Classic);
			REQUIRE(Classic);
			const TResult<FClassicZone> Read = ReadClassicZone(*Classic->Read(Zone));
			REQUIRE(Read);
			const auto Found = std::ranges::find(Read->Stages, Script, &FZoneStage::Script);
			REQUIRE(Found != Read->Stages.end());
			Keep(BookOf, Zone, Found->Number, Strong(), Chapter, 1);
			Game->OpenBook(BookOf);
			REQUIRE(0 < Until([&] { return Game->Plays() != nullptr && Her() != nullptr && IsFree(); }));
			Wait(60);
		}

		bool IsFree() const { return Plays().Walk() != nullptr && Plays().MayPause() && !Game->Stage().TellsStory(); }
		void Wait(int32 Steps)
		{
			for (int32 Each = 0; Each < Steps; ++Each) { Step(); }
		}
		void GoTo(float X)
		{
			REQUIRE(0 <= Until([&] { return GoesTo(X, 40.0f); }));
			Pad = {};
		}
		const FClassicChatPlace* Place(std::size_t Which) const
		{
			for (const auto& Each : Game->Stage().World()->Actors())
			{
				if (FClassicChatPlace* const At = Each->AsChatPlace(); At != nullptr && Which-- == 0) { return At; }
			}
			return nullptr;
		}
		bool Chats() const { return Game->Stage().IsChatting(); }
		/** The button that what she does was given: 0 the strike, 4 her bag. */
		EPadButton Given(int32 What) const
		{
			constexpr std::array ByNumber{EPadButton::Circle, EPadButton::Cross, EPadButton::Square, EPadButton::Triangle, EPadButton::L1, EPadButton::R1,
				EPadButton::L2, EPadButton::R2, EPadButton::TouchPad};
			return ByNumber.at(static_cast<std::size_t>(Game->Played().Flags.Word(ClassicWord::FirstButton + What)));
		}
		int32 Hint() const { return Windows().FootLine() != nullptr ? Windows().FootLine()->Shown() : 0; }
	};
	/** How to speak, where the button that takes does that too. */
	constexpr int32 HintToSpeak = 0x819;
}

TEST_CASE("Those who stand about in a Classic home chat as she stops by them", "[Games][ClassicGame][ClassicHomes]")
{
	FHome Home(0, 1, "A1_1_H1.SSB");
	const FClassicChatPlace* const At = Home.Place(0);
	REQUIRE(At != nullptr);
	CHECK(At->Fade == 1.0f);
	CHECK(At->Picture.bShown);
	CHECK(Home.Plays().Cockpit()->BattleClock().Text().empty());
	// The sign hangs over the floor between the two who have it.
	CHECK(At->Place[1] == Home.Her()->Place[1] - 150.0f);
	const FClassicActor *const One = Home.Find("dwarfA"), *const Other = Home.Find("dwarfB");
	REQUIRE(One != nullptr);
	REQUIRE(Other != nullptr);

	// Passing by it does not begin, nor by a press; but as she comes to rest.
	bool bNear = false;
	REQUIRE(0 <= Home.Until([&]
	{
		bNear = bNear || At->IsHerePlayed();
		CHECK_FALSE(Home.Chats());
		return Home.GoesTo(At->Place[0], 40.0f);
	}));
	CHECK(bNear);
	Home.Pad = {};
	REQUIRE(0 <= Home.Until([&] { return Home.Chats(); }, 60));
	CHECK(One->Story != nullptr);
	CHECK(One->Story == Other->Story);
	CHECK(Home.Her()->Story == nullptr);
	// She is at rest as long as she is stopping.
	Home.Wait(60);
	CHECK(At->Fade < 1.0f);
	// The menu may be opened meanwhile, and holds it.
	Home.Press(EPadButton::Options);
	REQUIRE(Home.Game->Paused() != nullptr);
	Home.Wait(2000);
	CHECK(Home.Chats());
	Home.Press(EPadButton::Options);
	REQUIRE(0 < Home.Until([&] { return Home.Game->Paused() == nullptr; }, 200));
	CHECK(Home.Chats());

	SECTION("The button that cancels ends it, and it begins again as she comes to rest anew")
	{
		Home.Press(EPadButton::Circle);
		CHECK_FALSE(Home.Chats());
		CHECK(One->Story == nullptr);
		CHECK(One->State() == FClassicActor::Idle);
		Home.Wait(60);
		CHECK_FALSE(Home.Chats());
		CHECK(At->Fade == 1.0f);
		Home.Pad.Hold(EPadButton::Left);
		Home.Wait(20);
		Home.Pad = {};
		REQUIRE(0 < Home.Until([&] { return Home.Chats(); }, 60));
	}
	SECTION("Left to itself it comes to its end")
	{
		REQUIRE(0 < Home.Until([&] { return !Home.Chats(); }, 6000));
		CHECK(Other->State() == FClassicActor::Idle);
		Home.Wait(60);
		CHECK_FALSE(Home.Chats());
	}
	SECTION("It ends as she speaks to another, and nothing breaks into that talk")
	{
		const FClassicActor* const Brigand = Home.Find("brigand");
		REQUIRE(Brigand != nullptr);
		REQUIRE(0 <= Home.Until([&] { return Home.GoesTo(Brigand->Place[0] + 90.0f, 10.0f); }));
		Home.Pad = {};
		Home.Pad.Hold(EPadButton::Left);
		Home.Wait(2);
		Home.Pad = {};
		REQUIRE(0 <= Home.Until([&] { return Home.Hint() == HintToSpeak; }, 60));
		Home.Press(EPadButton::Square);
		REQUIRE(0 <= Home.Until([&] { return Home.Game->Stage().IsTalking(); }, 200));
		REQUIRE(0 <= Home.Until([&] { return Brigand->Story != nullptr; }, 200));
		CHECK_FALSE(Home.Chats());
		Home.Press(EPadButton::Options);
		CHECK(Home.Game->Paused() == nullptr);
	}
}

TEST_CASE("A chat in a Classic home that she has a part in waits for her to speak", "[Games][ClassicGame][ClassicHomes]")
{
	FHome Home(0, 2, "A2_1_H1.SSB");
	const FClassicChatPlace* const At = Home.Place(0);
	REQUIRE(At != nullptr);
	CHECK(At->Fade == 0.0f);
	Home.GoTo(At->Place[0]);
	Home.Wait(120);
	CHECK(At->IsHerePlayed());
	CHECK_FALSE(Home.Chats());
	CHECK(Home.Hint() == HintToSpeak);
	CHECK(At->Fade == 0.0f);
	const FClassicActor* const One = Home.Find("dwarfA");
	REQUIRE(One != nullptr);
	CHECK(const_cast<FClassicActor*>(One)->AsCharacter()->AsTalker()->MarkShown() == 255);
	Home.Press(EPadButton::Square);
	REQUIRE(0 <= Home.Until([&] { return Home.Chats(); }, 10));
	CHECK(Home.Her()->Story != nullptr);
	REQUIRE(0 < Home.Until([&] { return !Home.Chats(); }, 6000));
	REQUIRE(0 <= Home.Until([&] { return Home.Her()->State() == ClassicDoes::Stands && !Home.Game->Stage().IsTalking(); }, 200));
	Home.Wait(120);
	CHECK_FALSE(Home.Chats());
	CHECK(Home.IsFree());
}

TEST_CASE("At home Gwendolyn wears her dress, and Cornelius and Velvet have no arms", "[Games][ClassicGame][ClassicHomes]")
{
	struct FBody
	{
		int32 Book, Chapter;
		std::string_view Script;
		int16 Stands, Walks, Crouches, Looks;
	};
	const FBody Is = GENERATE(FBody{0, 4, "A4_1_H1.SSB", 0x00, 0x0B, 0x07, 0x10}, FBody{1, 2, "B2_1_H1.SSB", 0x1C, 0x0C, 0x05, 0x0F}, FBody{4, 5, "E5_1_H1.SSB", 0x52, 0x30, 0x39, 0x3D});
	CAPTURE(Is.Script);
	FHome Home(Is.Book, Is.Chapter, Is.Script);
	const FClassicPlayer& Her = *Home.Her();
	CHECK(Her.Animation() == Is.Stands);
	const float From = Her.Place[0];
	Home.Pad.Hold(EPadButton::Right);
	REQUIRE(0 < Home.Until([&] { return Her.Animation() == Is.Walks; }, 60));
	Home.Wait(20);
	CHECK(From + 40.0f < Her.Place[0]);
	Home.Pad = {};
	REQUIRE(0 < Home.Until([&] { return Her.Animation() == Is.Stands && Her.Speed[0] == 0.0f; }, 120));
	Home.Pad.Hold(EPadButton::Down);
	REQUIRE(0 < Home.Until([&] { return Her.Animation() == Is.Crouches; }, 60));
	Home.Pad = {};
	REQUIRE(0 < Home.Until([&] { return Her.Animation() == Is.Stands; }, 120));
	// Away from whom she could speak to: the button that strikes does that too.
	Home.Wait(60);
	for (int32 Each = 0; Each < 10 && Home.Hint() == HintToSpeak; ++Each)
	{
		Home.Pad.Hold(EPadButton::Right);
		Home.Wait(40);
		Home.Pad = {};
		Home.Wait(60);
	}
	REQUIRE(Home.Hint() != HintToSpeak);
	// She neither strikes nor guards, but has her bag.
	Home.Press(Home.Given(0));
	Home.Wait(5);
	CHECK(Her.State() == ClassicDoes::Stands);
	Home.Press(Home.Given(4));
	REQUIRE(0 <= Home.Until([&] { return Her.State() == ClassicDoes::OpensBag && Her.Animation() == Is.Looks; }, 60));
	Home.Wait(60);
	Home.Press(EPadButton::Circle);
	REQUIRE(0 < Home.Until([&] { return Her.State() == ClassicDoes::Stands; }, 120));
}
