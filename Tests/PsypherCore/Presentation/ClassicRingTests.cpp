#include "Presentation/Classic/ClassicBagBoardView.h"
#include "Presentation/Classic/ClassicRingView.h"
#include "Presentation/Classic/ClassicWindows.h"
#include "Simulation/Classic/ClassicItemRing.h"

#include "Support/ClassicEncounter.h"
#include "Support/ClassicPlay.h"
#include "Support/GameFiles.h"

#include <algorithm>
#include <cmath>

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Simulation;

namespace
{
	constexpr uint32 RingView = 0x2F;
	constexpr FClassicArtFiles Interface{"INTERFACE.MBS", "INTERFACE.FTX"}, Things{"ONMEMORY.MBP", "ONMEMORY.FTP"};
	constexpr std::array<uint16, 3> Carried{2, 9, 0x6A};

	/** Classic's Gwendolyn with three things in her bag, and what is seen of it. */
	struct FLooking
	{
		Tests::FClassicArtOf Arts;
		std::vector<std::string> Messages;
		FClassicPen Pen;
		Tests::FEncounter Encounter;
		FClassicRingView View;
		FClassicBagBoardView BoardView;
		FClassicWindows Windows;
		FDisplayList List;
		FDisplayFrame Frame;

		explicit FLooking(const FFoundRelease& Release)
			: Arts(Release), Messages(0x2000, "A"), Pen(EReleaseId::PlayStation4Europe, {Arts.Find()(Interface).Animations, 1}, 0, Messages),
			  Encounter(Arts.Find(), "", {0, 0}, 0, 0.0f, {0, 0}), View(Pen, Arts.Find()(Things), Encounter.Flags),
			  BoardView(Pen, Arts.Find()(Things)), Windows(Pen, [](int32) {})
		{
			for (const uint16 Item : Carried) { CHECK(Her().Bags.Put(*FClassicCarried::Of(Item))); }
		}

		FClassicPlayer& Her() const { return *Encounter.Her; }

		void Play(const std::string& Script)
		{
			Encounter.Play(Script, [this](int32)
			{
				View.Step(Encounter.World, Her(), 1.0f, Windows);
				BoardView.Step(Her(), Windows);
				Windows.Step(Encounter.Pad, &Encounter.World, 1.0f);
				View.Draw(List, Encounter.World, Her());
				BoardView.Draw(List, Her());
				Windows.Draw(List);
				Frame = List.FinishFrame();
			}, false);
		}

		/** Something of the ring or the board is drawn there. */
		bool IsDrawnAt(uint32 Where, const std::array<float, 2>& At) const
		{
			return std::ranges::any_of(Frame.Views()[Where].Items, [&At](const FDisplayItem& Item)
			{
				const FSpriteDrawItem* Drawn = std::get_if<FSpriteDrawItem>(&Item);
				return Drawn != nullptr && std::fabs(Drawn->World.Rows[3][0] - At[0]) < 0.01f && std::fabs(Drawn->World.Rows[3][1] - At[1]) < 0.01f;
			});
		}
	};
}

TEST_CASE("What lies before her in her bag is at her hand, is named and is told of", "[Presentation][ClassicRing][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	FLooking Of(Release);
	Of.Play("20");
	CHECK(Of.Frame.Views()[RingView].Items.empty());
	CHECK(Of.Windows.NameShown() == 0);
	CHECK(Of.Windows.FootLine() == nullptr);

	Of.Play("1:T 60");
	REQUIRE(Of.Her().Ring().IsOpen());
	const auto [Ahead, Down] = Of.Her().RingFrom();
	const std::array<float, 2> Hand{Of.Her().Place[0] + Ahead, Of.Her().Place[1] + Down};
	CHECK(Of.IsDrawnAt(RingView, Hand));
	CHECK(Of.Windows.NameShown() == FindClassicItem(Carried[0])->Name);
	CHECK(Of.Windows.FootLine() != nullptr);

	// While they turn, nothing is before her.
	Of.Play("1:R 5");
	CHECK(Of.Her().Ring().Turned() != 0);
	CHECK_FALSE(Of.IsDrawnAt(RingView, Hand));
	CHECK(Of.Windows.NameShown() == 0);
	Of.Play("10");
	CHECK(Of.IsDrawnAt(RingView, Hand));
	const FClassicCarried* Before = Of.Her().Bags.Now().InHand();
	const FClassicItemRecord* Is = Before != nullptr ? FindClassicItem(Before->Item) : nullptr;
	CHECK(Of.Windows.NameShown() == (Is != nullptr ? Is->Name : 0));
	CHECK(Of.Her().Bags.Now().Chosen() != 0);

	Of.Play("1:X 30");
	CHECK(Of.Her().Ring().IsShut());
	CHECK(Of.Frame.Views()[RingView].Items.empty());
	CHECK(Of.Windows.NameShown() == 0);
}

TEST_CASE("On the board her bags lie with what is in them, and what she points at is named and told of", "[Presentation][ClassicRing][GameData]")
{
	using FAt = FClassicBagBoard::FAt;
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	FLooking Of(Release);
	const std::size_t Count = Of.Her().Bags.Count();
	REQUIRE(Count == 2);
	const auto IsAt = [&Of, Count](const FAt& Which) { return Of.IsDrawnAt(RingView, FClassicBagBoard::PlaceOf(Which, Count)); };
	Of.Play("20");
	CHECK(Of.Frame.Views()[RingView].Items.empty());

	Of.Play("1:R2 120");
	REQUIRE(Of.Her().Board().IsOpen());
	CHECK(IsAt({0}));
	CHECK(IsAt({1}));
	for (int32 Place = 0; Place < static_cast<int32>(Carried.size()); ++Place) { CHECK(IsAt({0, Place})); }
	CHECK_FALSE(IsAt({1, 0}));
	CHECK(Of.Windows.NameShown() == 0);
	CHECK(Of.Windows.FootLine() != nullptr);

	Of.Play("1:R 4 1:R 4");
	CHECK(Of.Windows.NameShown() == FindClassicItem(Carried[1])->Name);
	Of.Play("1:O 4 1:U 4");
	CHECK(Of.Windows.NameShown() == 0);
	// What she holds is marked where it lies until she lays it down.
	CHECK(Of.Her().Board().Picked() == FAt{0, 1});
	Of.Play("1:O 4");
	CHECK(IsAt({1, 0}));
	CHECK(Of.Windows.NameShown() == FindClassicItem(Carried[1])->Name);
	CHECK_FALSE(IsAt({0, 2}));

	Of.Play("1:X 60");
	CHECK(Of.Her().Board().IsGone());
	CHECK(Of.Frame.Views()[RingView].Items.empty());
	CHECK(Of.Windows.FootLine() == nullptr);
}

TEST_CASE("An empty place says which button opens the bag", "[Presentation][ClassicRing][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	FLooking Of(Release);
	while (Of.Her().Bags.Now().Count() != 0) { (void)Of.Her().Bags.Now().TakeOut(false); }
	Of.Play("20 1:T 60");
	REQUIRE(Of.Her().Ring().IsOpen());
	CHECK(Of.Windows.NameShown() == 0);
	CHECK(Of.Windows.FootLine() != nullptr);
}

TEST_CASE("A line told in the middle stands for its time without being asked for again", "[Presentation][ClassicRing][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	FLooking Of(Release);
	Of.Windows.Tell(1);
	int32 Steps = 0;
	for (; Steps < 400; ++Steps)
	{
		Of.Windows.Step(Of.Encounter.Pad, &Of.Encounter.World, 1.0f);
		if (Of.Windows.Line() == nullptr) { break; }
		Of.Windows.Draw(Of.List);
	}
	CHECK(Steps >= 180);
	CHECK(Steps < 240);
}
