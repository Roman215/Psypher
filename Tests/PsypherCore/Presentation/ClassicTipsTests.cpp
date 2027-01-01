#include "Presentation/Classic/ClassicTips.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicSave.h"

#include "Support/ClassicPlay.h"
#include "Support/GameFiles.h"

#include <algorithm>
#include <memory>

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Simulation;

namespace
{
	using ETip = FClassicTips::ETip;
	constexpr FClassicArtFiles Interface{"INTERFACE.MBS", "INTERFACE.FTX"};
	constexpr int32 FirstTold = 0x39B;

	/** What is told once, over nothing, by a pad. */
	struct FTelling
	{
		Tests::FClassicArtOf Arts;
		std::vector<std::string> Messages;
		FClassicPen Pen;
		std::unique_ptr<FClassicSave> Game = std::make_unique<FClassicSave>();
		FClassicPad Pad;
		FPadState Held;
		FClassicTips Tips;
		FDisplayList List;
		FDisplayFrame Frame;

		explicit FTelling(const FFoundRelease& Release)
			: Arts(Release), Messages(0x2000, "A"), Pen(EReleaseId::PlayStation4Europe, {Arts.Find()(Interface).Animations, 1}, 0, Messages),
			  Tips(Pen, ELanguage::English, *Game)
		{
		}

		void Step(bool bFree = true)
		{
			Pad.Advance(Held, true);
			Tips.Step(Pad, bFree);
			Tips.Draw(List);
			Frame = List.FinishFrame();
		}
		void Steps(int32 Count, bool bFree = true)
		{
			for (int32 Each = 0; Each < Count; ++Each) { Step(bFree); }
		}
		void Press(EPadButton Button)
		{
			Held.Hold(Button);
			Step();
			Held.Hold(Button, false);
		}
		bool IsDrawn(uint32 View) const { return !Frame.Views()[View].Items.empty(); }
	};
}

TEST_CASE("What befalls her the first time is explained once, all standing still until it was read", "[Presentation][ClassicTips][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	FTelling Of(Release);
	const ETip Tip = FClassicTips::Of(EClassicAilment::Freeze);
	CHECK(Tip == ETip::Frozen);
	Of.Tips.Ask(Tip);
	Of.Steps(31);
	CHECK_FALSE(Of.Tips.Holds());
	// She holds all else for something of her own: it waits.
	Of.Steps(20, false);
	CHECK_FALSE(Of.Tips.Holds());
	Of.Step();
	CHECK(Of.Tips.Holds());
	REQUIRE(Of.Tips.Line() != nullptr);
	CHECK(Of.Tips.Line()->Shown() == 0x757);
	// It is not taken before it asks for that.
	Of.Press(EPadButton::Cross);
	Of.Steps(30);
	CHECK_FALSE(Of.IsDrawn(ClassicViews::OverInterface));
	Of.Step();
	CHECK(Of.IsDrawn(ClassicViews::OverInterface));
	Of.Steps(100);
	CHECK(Of.Tips.Holds());
	CHECK_FALSE(Of.Tips.WasTold(Tip));
	Of.Press(EPadButton::Circle);
	Of.Steps(20);
	CHECK(Of.IsDrawn(ClassicViews::OverInterface));
	Of.Press(EPadButton::Cross);
	Of.Step();
	CHECK_FALSE(Of.IsDrawn(ClassicViews::OverInterface));
	int32 Closes = 0;
	for (; Closes < 200 && Of.Tips.Holds(); ++Closes) { Of.Step(); }
	CHECK(16 <= Closes);
	CHECK(Closes < 60);
	CHECK(Of.Tips.WasTold(Tip));
	CHECK(Of.Game->Flags.Bit(FirstTold + 2));
	CHECK(Of.Game->KeptFlags.Bit(FirstTold + 2));
	CHECK(Of.Tips.Line() == nullptr);
	Of.Tips.Ask(Tip);
	Of.Steps(60);
	CHECK_FALSE(Of.Tips.Holds());
}

TEST_CASE("Of what is told once a fall and the map's button have words of their own", "[Presentation][ClassicTips][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	struct FWords { ETip Tip; int32 Button, Message; };
	for (const auto& [Tip, Button, Message] : {FWords{ETip::Falls, 8, 10}, FWords{ETip::HasMap, 8, 0x75F}, FWords{ETip::HasMap, 11, 0x81A},
		FWords{ETip::HasMap, 12, 0x81B}, FWords{ETip::Shops, 11, 0x75D}, FWords{ETip::IsFrog, 8, 0x759}})
	{
		FTelling Of(Release);
		Of.Game->Flags.SetWord(ClassicWord::FirstButton + 6, Button);
		Of.Tips.Ask(Tip);
		Of.Steps(40);
		REQUIRE(Of.Tips.Line() != nullptr);
		CHECK(Of.Tips.Line()->Shown() == Message);
	}
}
