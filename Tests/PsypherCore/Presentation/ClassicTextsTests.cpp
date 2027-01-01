#include "Presentation/Classic/ClassicTexts.h"
#include "Simulation/Classic/ClassicFlags.h"

#include "Support/ClassicPlay.h"
#include "Support/GameFiles.h"

#include <string>
#include <vector>

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Simulation;

TEST_CASE("A line too wide for its place is broken between its words, and nowhere else", "[Presentation][ClassicTexts][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	const std::vector<std::string> Messages(1);
	const FClassicPen Pen(EReleaseId::PlayStation4Europe, {Arts.Find()({"INTERFACE.MBS", "INTERFACE.FTX"}).Animations, 1}, 0, Messages);
	const std::string Text = "Interfere in the war raging above ground to save your beloved.\nPoints: 10    1/3";
	CHECK(Pen.Broken(Text, FClassicPen::AnyWidth) == Text);
	CHECK(Pen.Broken("", 100.0f).empty());
	CHECK(Pen.Broken("Armageddon", 1.0f) == "Armageddon");
	CHECK(Pen.Broken("one two\n", 1.0f) == "one\ntwo\n");
	constexpr float Most = 300.0f;
	const std::string Made = Pen.Broken(Text, Most);
	CHECK(Made.ends_with("\nPoints: 10    1/3"));
	std::string Joined = Made;
	std::ranges::replace(Joined, '\n', ' ');
	std::string Before = Text;
	std::ranges::replace(Before, '\n', ' ');
	CHECK(Joined == Before);
	CHECK(2 < std::ranges::count(Made, '\n') + 1);
	CHECK(Pen.Letter(Made, ClassicViews::Interface, true).Text.Width <= Most);
}

TEST_CASE("A text read where it was found opens on its leaf, the cursor down to it from the top", "[Presentation][ClassicTexts][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	const std::vector<std::string> Messages(0x2000, "A");
	const FClassicPen Pen(EReleaseId::PlayStation4Europe, {Arts.Find()({"INTERFACE.MBS", "INTERFACE.FTX"}).Animations, 1}, 0, Messages);
	FClassicFlags Flags;
	FClassicTexts Texts(Pen, Flags);
	// The first recipe's name, the fourth leaf's first; its tenth, below the eight lines shown.
	constexpr int32 FirstRecipe = 0x1E1;
	Texts.Open(FirstRecipe);
	CHECK(Texts.Leaf() == 3);
	CHECK(Texts.Text() == 0);
	Texts.Open(FirstRecipe + 9);
	CHECK(Texts.Leaf() == 3);
	CHECK(Texts.Text() == 9);
	// The line is counted by the name over the text; by the name in the list, or by the text, only the leaf is found, at its top.
	Texts.Open(0x21E + 4);
	CHECK(Texts.Leaf() == 1);
	CHECK(Texts.Text() == 4);
	Texts.Open(0xBE + 4);
	CHECK(Texts.Leaf() == 1);
	CHECK(Texts.Text() == 0);
	Texts.Open(0x238 + 17);
	CHECK(Texts.Leaf() == 2);
	CHECK(Texts.Text() == 17);
	// The first leaf is anything else's.
	Texts.Open(0x24A + 16);
	CHECK(Texts.Leaf() == 0);
	CHECK(Texts.Text() == 16);
	Texts.Open(FirstRecipe + 34);
	CHECK(Texts.Leaf() == 0);
	CHECK(Texts.Text() == 0);
	CHECK_FALSE(Texts.IsOver());
}
