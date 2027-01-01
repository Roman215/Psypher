#include "Presentation/Classic/ClassicShopView.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicSeller.h"

#include "Support/ClassicEncounter.h"
#include "Support/ClassicPlay.h"
#include "Support/GameFiles.h"

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Simulation;

namespace
{
	constexpr FClassicArtFiles Interface{"INTERFACE.MBS", "INTERFACE.FTX"}, Things{"ONMEMORY.MBP", "ONMEMORY.FTP"};
	constexpr int32 SoundOfPaying = 0x123, SoundOfBack = 0x14F;
}

TEST_CASE("A seller's windows open and shut on their own animations, wait for their figures, and send her coins flying as she pays",
	"[Presentation][ClassicSellers][GameData]")
{
	using enum EClassicShopWindow;
	using EState = FClassicShop::EState;
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	const std::vector<std::string> Messages(0x2000, "A");
	const FClassicPen Pen(EReleaseId::PlayStation4Europe, {Arts.Find()(Interface).Animations, 1}, 0, Messages);
	Tests::FEncounter Encounter(Arts.Find(), "", {0, 0}, 0, 0.0f, {0, 0});
	std::vector<int32> Sounds;
	FClassicShopView View(Pen, Arts.Find()(Things), [&Sounds](int32 Number) { Sounds.push_back(Number); });
	FClassicPlayer& Her = *Encounter.Her;
	FClassicShop Shop(Her, &View);
	FDisplayList List;
	const auto Play = [&](const std::string& Script)
	{
		Encounter.Play(Script, [&](int32)
		{
			Shop.Step(Encounter.Pad, Her.Purse, Encounter.World);
			View.Step(Shop, Encounter.World, Her);
			View.Draw(List, Shop, Encounter.World, Her);
			(void)List.FinishFrame();
		});
	};
	const auto Until = [&](auto&& Done)
	{
		constexpr int32 Most = 300;
		int32 Taken = 0;
		for (; !Done() && Taken < Most; ++Taken) { Play("1"); }
		return Taken;
	};

	Shop.Show(Menu, nullptr);
	const int32 MenuOpens = Until([&] { return Shop.StateOf(Menu) == EState::Open; });
	CHECK(MenuOpens > 1);
	CHECK(MenuOpens < 300);
	Shop.Hide(Menu, nullptr);
	const int32 MenuShuts = Until([&] { return !Shop.IsUp(Menu); });
	CHECK(MenuShuts > 1);
	CHECK(MenuShuts < 300);

	// Each of its goods is named over what it costs, line by line.
	Shop.Fill(ClassicGoods(0));
	Shop.Show(Goods, nullptr);
	(void)Until([&] { return Shop.StateOf(Goods) == EState::Open; });
	Play("1");
	View.Step(Shop, Encounter.World, Her);
	View.Draw(List, Shop, Encounter.World, Her);
	std::vector<std::array<float, 2>> Named;
	constexpr uint32 LinesView = 0x2F;
	const FDisplayFrame Frame = List.FinishFrame();
	for (const FDisplayItem& Item : Frame.Views()[LinesView].Items)
	{
		if (const auto* const Words = std::get_if<FTextDrawItem>(&Item)) { Named.push_back({Words->World.Rows[3][0], Words->World.Rows[3][1]}); }
	}
	REQUIRE(Named.size() == 5);
	for (std::size_t Line = 0; Line < Named.size(); ++Line) { CHECK(Named[Line] == std::array{54.0f, -132.0f + 50.0f * static_cast<float>(Line)}); }
	Shop.Hide(Goods, nullptr);
	(void)Until([&] { return !Shop.IsUp(Goods); });

	Her.Purse.Set(0, 5);
	Shop.Price = 30;
	for (const EClassicShopWindow Each : {Coins, Worth, Paid}) { Shop.Show(Each, nullptr); }
	const int32 Opened = Until([&] { return Shop.StateOf(Coins) == EState::Open && Shop.StateOf(Worth) == EState::Open && Shop.StateOf(Paid) == EState::Open; });
	CHECK(Opened > 1);
	CHECK(Opened < 300);
	CHECK(View.IsWritten(Coins));
	CHECK(View.IsWritten(Worth));

	(void)Her.Purse.Pay(0, 1);
	Play("1");
	CHECK(Sounds == std::vector<int32>{SoundOfPaying});
	Her.Purse.TakeBack(0, 1);
	Play("60");
	CHECK(Sounds == std::vector<int32>{SoundOfPaying, SoundOfBack});

	Shop.HideAll(nullptr);
	const int32 Shut = Until([&] { return !Shop.AnyUp(); });
	CHECK(Shut > 1);
	CHECK(Shut < 300);
	CHECK(View.AreCoinsStill());
}
