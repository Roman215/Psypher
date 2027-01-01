#include "Presentation/Interface/InterfaceLines.h"
#include "Presentation/Interface/SpriteWidget.h"
#include "Presentation/Interface/TextWidget.h"
#include "Support/InterfaceTexts.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <vector>

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Tests;
using Catch::Approx;

namespace
{
	constexpr int32 View = 61, Over = 62;

	/** How far across a text's letters reach on the view, from the first's left to the last's right. */
	std::array<float, 2> Reach(const FTextDrawItem& Text)
	{
		const auto Across = [&Text](const std::array<float, 2>& At) { return At[0] * Text.World.Rows[0][0] + Text.World.Rows[3][0]; };
		float Least = Across(Text.Glyphs.front().Corners[0]), Most = Least;
		for (const FTextGlyph& Glyph : Text.Glyphs)
		{
			for (const std::array<float, 2>& Corner : Glyph.Corners)
			{
				Least = std::min(Least, Across(Corner));
				Most = std::max(Most, Across(Corner));
			}
		}
		return {Least, Most};
	}
}

TEST_CASE("A part of the interface stands, fades and hides within the part that carries it", "[Presentation][Interface]")
{
	const FInterfaceLetters Letters;
	FWidget Root;
	Root.View = View;
	Root.Position = {100.0f, -50.0f};
	Root.SetScale(0.5f);
	Root.Colour.Now = {0xFF, 0x80, 0xFF, 0x80};
	FWidget& Group = Root.Carry<FWidget>();
	Group.Position = {20.0f, 40.0f};
	FTextWidget& Text = Group.Carry<FTextWidget>(Letters.Artwork, EGameFont::A);
	Text.SetText("Psypher");
	Text.Position = {10.0f, 0.0f};
	Text.SetScale(2.0f);
	Text.Colour.Now = {0xFF, 0xFF, 0x00, 0xFF};
	FTextWidget& Above = Group.Carry<FTextWidget>(Letters.Artwork, EGameFont::A);
	Above.SetText("x");
	Above.View = Over;

	FDisplayList List;
	Root.Draw(List);
	FDisplayFrame Frame = List.FinishFrame();
	REQUIRE(TextsOf(Frame, View).size() == 1);
	CHECK(TextsOf(Frame, Over).size() == 1);
	const FTextDrawItem Drawn = TextsOf(Frame, View).front();
	CHECK(Drawn.World.Rows[3][0] == Approx(100.0f + (20.0f + 10.0f) * 0.5f));
	CHECK(Drawn.World.Rows[3][1] == Approx(-50.0f + 40.0f * 0.5f));
	CHECK(Drawn.World.Rows[0][0] == Approx(1.0f));
	CHECK(Drawn.Colour == std::array<uint8, 4>{0xFF, 0x80, 0x00, 0x80});

	// Drawn at the view's origin at its carriers' scale, while what it carries stands where they place it.
	Text.bAtOrigin = true;
	FTextWidget& Beside = Text.Carry<FTextWidget>(Letters.Artwork, EGameFont::A);
	Beside.SetText("y");
	Root.Draw(List);
	Frame = List.FinishFrame();
	REQUIRE(TextsOf(Frame, View).size() == 2);
	const FTextDrawItem AtOrigin = TextsOf(Frame, View)[0], Carried = TextsOf(Frame, View)[1];
	CHECK(AtOrigin.World.Rows[3][0] == 0.0f);
	CHECK(AtOrigin.World.Rows[3][1] == 0.0f);
	CHECK(AtOrigin.World.Rows[0][0] == Approx(1.0f));
	CHECK(Carried.World.Rows[3][0] == Approx(100.0f + (20.0f + 10.0f) * 0.5f));
	Text.bAtOrigin = false;
	Beside.bHidden = true;

	// Let go over four frames: each takes its share of what is left, and nothing is drawn at its end.
	Root.Colour.Now = {0xFF, 0xFF, 0xFF, 0xFF};
	Root.FadeOut(4);
	for (const int32 Alpha : {192, 128, 64, 0})
	{
		Root.Step();
		CHECK(Root.Colour.Now[3] == Alpha);
	}
	Root.Draw(List);
	CHECK(TextsOf(List.FinishFrame(), View).empty());

	Root.FadeIn(0);
	Group.bHidden = true;
	Root.Draw(List);
	CHECK(TextsOf(List.FinishFrame(), View).empty());
}

TEST_CASE("A text of the interface lies about its place and keeps within its width", "[Presentation][Interface]")
{
	const FInterfaceLetters Letters;
	FTextWidget Text(Letters.Artwork, EGameFont::C);
	Text.View = View;
	Text.SetText("12345G");
	const float Width = Text.Width();
	REQUIRE(Width > 0.0f);
	const auto Drawn = [&Text]
	{
		FDisplayList List;
		Text.Draw(List);
		return Reach(TextsOf(List.FinishFrame(), View).back());
	};
	const std::array<float, 2> Start = Drawn();
	Text.Across = ETextAlignment::End;
	CHECK(Drawn()[0] == Approx(Start[0] - Width).margin(0.01));
	Text.Across = ETextAlignment::Centre;
	CHECK(Drawn()[0] == Approx(Start[0] - Width / 2.0f).margin(0.01));

	// Wider than it may be, it is drawn narrower by as much; the letters' height stays.
	Text.Across = ETextAlignment::Start;
	Text.MostWidth = Width / 2.0f;
	const std::array<float, 2> Narrow = Drawn();
	CHECK(Narrow[1] - Narrow[0] == Approx((Start[1] - Start[0]) / 2.0f).margin(0.01));
	Text.MostWidth = Width * 2.0f;
	CHECK(Drawn() == Start);

	// Its shadow goes under it, a step to the right and down.
	Text.bShadow = true;
	FDisplayList List;
	Text.Draw(List);
	const FDisplayFrame Frame = List.FinishFrame();
	const std::vector<FTextDrawItem> Both = TextsOf(Frame, View);
	REQUIRE(Both.size() == 2);
	CHECK(Both[0].Colour == std::array<uint8, 4>{0, 0, 0, 0xFF});
	CHECK(Both[0].World.Rows[3][0] == Both[1].World.Rows[3][0] + 1.0f);
	CHECK(Both[0].World.Rows[3][1] == Both[1].World.Rows[3][1] + 1.0f);
}

TEST_CASE("A picture of the interface turned the other way stands where it stood", "[Presentation][Interface]")
{
	FSpriteAnimationSet Set;
	Set.Parts.resize(2);
	Set.Frames.push_back(FSpriteFrame{{-8, -4, 8, 4}, 0, 0, 2, 0, 0});
	Set.Transforms.push_back(FSpriteTransform{{6, 2, 0}, {0, 0, 0}, {1, 1}, {255, 255, 255, 255}});
	FSpriteKey Key;
	Key.Duration = 4;
	Set.Keys.push_back(Key);
	Set.Sequences.push_back(FSpriteSequence{0, 1, 4, -1, 0});
	Set.Animations.push_back(FSpriteAnimation{"arrow", {-8, -4, 8, 4}, 0, 1, 0, 0, 0, 0});

	FWidget Group;
	Group.View = View;
	Group.Position = {100.0f, 50.0f};
	Group.SetScale(0.5f);
	FSpriteWidget& Arrow = Group.Carry<FSpriteWidget>(FSpriteSheet{&Set, 0}, 0);
	Arrow.Position = {20.0f, 0.0f};
	const auto Drawn = [&Group]
	{
		FDisplayList List;
		Group.Draw(List);
		const FDisplayFrame Frame = List.FinishFrame();
		REQUIRE(Frame.Views()[View].Items.size() == 1);
		return std::get<FSpriteDrawItem>(Frame.Views()[View].Items.front()).World;
	};
	const Simulation::FMatrix44 Before = Drawn();
	CHECK(Before.Rows[0][0] == Approx(0.5f));
	CHECK(Before.Rows[3][0] == Approx(100.0f + (20.0f + 6.0f) * 0.5f));
	Arrow.Mirror(true);
	const Simulation::FMatrix44 Turned = Drawn();
	CHECK(Turned.Rows[0][0] == Approx(-0.5f));
	CHECK(Turned.Rows[1][1] == Approx(0.5f));
	CHECK(Turned.Rows[3][0] == Approx(100.0f + (20.0f - 6.0f) * 0.5f));
	CHECK(Turned.Rows[3][1] == Before.Rows[3][1]);
	Arrow.Mirror(false);
	CHECK(Drawn().Rows == Before.Rows);
}

TEST_CASE("The game's lines are filled in their order", "[Presentation][Interface]")
{
	const std::array<FLineFilling, 3> Fillings{std::string_view("Onionne"), 12, 1.5f};
	CHECK(FillLine("%s: %d for %g", Fillings) == "Onionne: 12 for 1.5");
	CHECK(FillLine("25%% of %s", Fillings) == "25% of Onionne");
	// A language may turn a name and a number about, as the Spanish does where a door asks for several of an item.
	const std::array<FLineFilling, 2> Wish{3, std::string_view("Onion")};
	CHECK(FillLine("Use %d %s(s)", Wish) == "Use 3 Onion(s)");
	CHECK(FillLine("Utilizar %s x%d", Wish) == "Utilizar Onion x3");
	CHECK(FillLine("%d/%d of %s", std::array<FLineFilling, 3>{std::string_view("Onion"), 1, 2}) == "1/2 of Onion");
	CHECK(FillLine("%s, %s", Wish) == "Onion, 3");
	// An opening past the last filling stays empty; a sign that opens nothing is the line's own.
	CHECK(FillLine("%d%d%d%d.", std::array<FLineFilling, 1>{7}) == "7.");
	CHECK(FillLine("100%", {}) == "100%");
	// An opening may tell the places it takes at least.
	CHECK(FillLine("(%2d/%2d)", std::array<FLineFilling, 2>{3, 12}) == "( 3/12)");
	CHECK(FillLine("+%4d", std::array<FLineFilling, 1>{12345}) == "+12345");
	CHECK(FillLine("10%2", {}) == "10%2");
	// A measure's places after its point, a count written as one; a half rounds to the even.
	CHECK(FillLine("%.f/%.f", std::array<FLineFilling, 2>{12.5f, 30}) == "12/30");
	CHECK(FillLine("%.f exp", std::array<FLineFilling, 1>{13.5f}) == "14 exp");
	CHECK(FillLine("%.2f", std::array<FLineFilling, 1>{1.5f}) == "1.50");
	CHECK(FillLine("50%.", {}) == "50%.");
	CHECK(PaddedNumber(7, 3) == "  7");
	CHECK(PaddedNumber(1234, 3) == "1234");
}

TEST_CASE("A line of buttons can be told less one of them", "[Presentation][Interface]")
{
	constexpr std::string_view Line = "@#(100)Take @#(2)Send away @#(23)Delete";
	CHECK(Presentation::WithoutButton(Line, "@#(2)") == "@#(100)Take @#(23)Delete");
	CHECK(Presentation::WithoutButton(Line, "@#(23)") == "@#(100)Take @#(2)Send away ");
	CHECK(Presentation::WithoutButton(Line, "@#(7)") == Line);
}
