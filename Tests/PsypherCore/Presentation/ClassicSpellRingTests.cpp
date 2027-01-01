#include "Presentation/Classic/ClassicSpellRingView.h"
#include "Presentation/Classic/ClassicWindows.h"
#include "Presentation/ShapeDraw.h"
#include "Simulation/Classic/ClassicPlayer.h"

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
	constexpr uint32 RingView = 0x2E;
	constexpr FClassicArtFiles Interface{"INTERFACE.MBS", "INTERFACE.FTX"};

	/** Classic's Gwendolyn with the ring of spells on L1, as a new game has it, and what is seen of the ring. */
	struct FChoosing
	{
		Tests::FClassicArtOf Arts;
		std::vector<std::string> Messages;
		FClassicPen Pen;
		Tests::FEncounter Encounter;
		FClassicSpellRingView View;
		FClassicWindows Windows;
		FDisplayList List;
		FDisplayFrame Frame;

		explicit FChoosing(const FFoundRelease& Release)
			: Arts(Release), Messages(0x2000, "A"), Pen(EReleaseId::PlayStation4Europe, {Arts.Find()(Interface).Animations, 1}, 0, Messages),
			  Encounter(Arts.Find(), "", {0, 0}, 0, 0.0f, {0, 0}), View(Pen), Windows(Pen, [](int32) {})
		{
			constexpr int32 RingWord = ClassicWord::FirstButton + 5, L1 = 4;
			Encounter.Flags.SetWord(RingWord, L1);
		}

		FClassicPlayer& Her() const { return *Encounter.Her; }

		void Play(const std::string& Script)
		{
			Encounter.Play(Script, [this](int32)
			{
				View.Step(Her(), Windows);
				Windows.Step(Encounter.Pad, &Encounter.World, 1.0f);
				View.Draw(List, Encounter.World, Her());
				Windows.Draw(List);
				Frame = List.FinishFrame();
			}, false);
		}

		/** The bands drawn. */
		int32 Bands() const
		{
			return static_cast<int32>(std::ranges::count_if(Frame.Views()[RingView].Items, [](const FDisplayItem& Item)
			{
				const FShapeDrawItem* Drawn = std::get_if<FShapeDrawItem>(&Item);
				return Drawn != nullptr && Drawn->Kind == static_cast<uint32>(EShapeKind::TriangleStrip);
			}));
		}

		bool IsDrawnAt(const std::array<float, 2>& At) const
		{
			return std::ranges::any_of(Frame.Views()[RingView].Items, [&At](const FDisplayItem& Item)
			{
				const FSpriteDrawItem* Drawn = std::get_if<FSpriteDrawItem>(&Item);
				return Drawn != nullptr && std::fabs(Drawn->World.Rows[3][0] - At[0]) < 0.01f && std::fabs(Drawn->World.Rows[3][1] - At[1]) < 0.01f;
			});
		}
	};
}

TEST_CASE("The ring of spells opens about her over a dark, shows her spells and tells of the chosen one, and closes", "[Presentation][ClassicSpells][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	FChoosing Of(Release);
	Of.Play("20");
	CHECK(Of.Frame.Views()[RingView].Items.empty());

	// First a circle opens about her; the bands come from the tenth step, and the spells with them.
	Of.Play("1:L1 5");
	REQUIRE(Of.Her().SpellRing().Now() == FClassicSpellRing::EState::Opens);
	CHECK(Of.Bands() == 1);
	CHECK(Of.Windows.FootLine() == nullptr);
	Of.Play("20");
	CHECK(Of.Bands() == 3);
	CHECK(Of.Windows.FootLine() != nullptr);

	Of.Play("10");
	REQUIRE(Of.Her().SpellRing().Now() == FClassicSpellRing::EState::Chooses);
	CHECK(Of.View.Dark().Colour()[3] == 0x40);
	CHECK(Of.Bands() == 2);
	const float Turn = FClassicSpellRing::LastTurn;
	CHECK(Of.IsDrawnAt({300.0f - 510.0f * std::sin(Turn), 510.0f * std::cos(Turn) - 124.0f}));
	CHECK(Of.Windows.FootLine() != nullptr);

	// Left, it closes, and she lowers her stone and stands again.
	Of.Play("1:L1 40");
	CHECK(Of.Her().SpellRing().IsShut());
	CHECK(Of.Frame.Views()[RingView].Items.empty());
	CHECK(Of.View.Dark().Colour()[3] == 0);
	Of.Play("60");
	CHECK(Of.Her().State() == ClassicDoes::Stands);
}
