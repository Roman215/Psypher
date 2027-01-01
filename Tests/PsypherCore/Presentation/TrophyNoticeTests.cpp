#include "Presentation/Interface/TrophyNotice.h"

#include "Games/RefinedStageScene.h"
#include "Support/GameFiles.h"
#include "Support/RoundWalk.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Tests;

namespace
{
	/** The rectangles and the letters queued in the notice's view. Their corners are the frame's, which has to outlive them. */
	struct FDrawn
	{
		std::vector<FShapeDrawItem> Shapes;
		std::size_t Texts = 0;
	};

	FDrawn DrawnIn(const FDisplayFrame& Frame)
	{
		FDrawn Drawn;
		for (const FDisplayItem& Item : Frame.Views()[FTrophyNotice::View].Items)
		{
			if (const auto* Shape = std::get_if<FShapeDrawItem>(&Item))
			{
				Drawn.Shapes.push_back(*Shape);
			}
			Drawn.Texts += std::holds_alternative<FTextDrawItem>(Item) ? 1 : 0;
		}
		return Drawn;
	}

	FTrophy Cup(std::string Name)
	{
		FTrophy Trophy;
		Trophy.Grade = ETrophyGrade::Gold;
		Trophy.Name = std::move(Name);
		return Trophy;
	}
}

TEST_CASE("A trophy's notice comes up, stands and goes, in the PS3's dress", "[Trophies][Presentation]")
{
	const std::optional<std::string> Folder = Tests::EnvironmentValue("PSYPHER_TEST_PS3_SYSTEM");
	if (!Folder)
	{
		Tests::SkipTest("PSYPHER_TEST_PS3_SYSTEM names no folder of the PS3's system files");
	}
	auto Files = PlayStation3::FindSystemFiles(*Folder);
	REQUIRE(Files);
	const auto Dress = FNoticeDress::Read(std::move(*Files), ELanguage::English);
	REQUIRE(Dress);

	const FTrophy Trophy = Cup("A Short Name");
	const auto Pictures = FTrophyNotice::PicturesOf(Trophy, &*Dress);
	REQUIRE(Pictures);
	REQUIRE(Pictures->size() == 3);
	CHECK((*Pictures)[1].Levels == Dress->Cups[1].Levels);
	// Two lines, drawn at twice their size, white.
	const FTexture& Words = (*Pictures)[2];
	CHECK(Words.Height == 2 * 2 * 28);
	const std::vector<uint8>& Bytes = Words.Levels.front();
	REQUIRE(Bytes.size() == std::size_t{Words.Width} * Words.Height * 4);
	const auto Covered = [&Bytes, &Words](uint32 FirstRow, uint32 Rows)
	{
		std::size_t Count = 0;
		for (std::size_t Pixel = std::size_t{FirstRow} * Words.Width; Pixel < std::size_t{FirstRow + Rows} * Words.Width; ++Pixel)
		{
			Count += Bytes[Pixel * 4 + 3] == 0xFF ? 1 : 0;
		}
		return Count;
	};
	CHECK(100 < Covered(0, Words.Height / 2));
	CHECK(100 < Covered(Words.Height / 2, Words.Height / 2));
	CHECK(Bytes[0] == 0xFF);

	const FInterfaceArtwork Artwork;
	FTrophyNotice Notice(Trophy, 7, &*Dress, Artwork);
	CHECK(Notice.Size() == std::array<float, 2>{540.0f, 110.0f});
	CHECK(FTrophyNotice(Cup("A Name Much Longer Than Any The Game Has Given To One Of Its Own Trophies Yet"), 7, &*Dress, Artwork).Size()[1] > 110.0f);
	FDisplayList List;
	FTrophyNotice::SetUpView(List);
	std::vector<uint8> Clear;
	int32 Frames = 0;
	for (; !Notice.IsOver(); ++Frames)
	{
		Notice.Draw(List);
		const FDisplayFrame Frame = List.FinishFrame();
		const FDrawn Drawn = DrawnIn(Frame);
		// The box, the cup over its shadow, the words.
		REQUIRE(Drawn.Shapes.size() == 4);
		CHECK(Drawn.Shapes[0].Texture == FTextureReference{7, 0});
		CHECK(Drawn.Shapes[1].Texture == FTextureReference{7, 1});
		CHECK(Drawn.Shapes[2].Texture == FTextureReference{7, 1});
		CHECK(Drawn.Shapes[3].Texture == FTextureReference{7, 2});
		Clear.push_back(Drawn.Shapes[0].Vertices.front().Colour[3]);
		Notice.Step();
	}
	CHECK(Frames == 300);
	CHECK(Clear.front() < 0x40);
	CHECK(Clear[150] == 0xFF);
	CHECK(Clear.back() < 0x40);
}

TEST_CASE("A long text is broken between its words", "[Trophies][Presentation]")
{
	const std::optional<std::string> Folder = Tests::EnvironmentValue("PSYPHER_TEST_PS3_SYSTEM");
	if (!Folder)
	{
		Tests::SkipTest("PSYPHER_TEST_PS3_SYSTEM names no folder of the PS3's system files");
	}
	auto Files = PlayStation3::FindSystemFiles(*Folder);
	REQUIRE(Files);
	const auto Dress = FNoticeDress::Read(std::move(*Files), ELanguage::English);
	REQUIRE(Dress);
	CHECK(BreakLines(Dress->Faces, "One line", 20.0f, 400.0f) == std::vector<std::u32string>{U"One line"});
	CHECK(BreakLines(Dress->Faces, "Two words", 20.0f, 60.0f) == std::vector<std::u32string>{U"Two", U"words"});
	CHECK(BreakLines(Dress->Faces, "Caf\xC3\xA9", 20.0f, 400.0f) == std::vector<std::u32string>{U"Caf\u00E9"});
}

TEST_CASE("Trophies earned are told of one after another over the game, plainly without the PS3's files", "[Trophies][Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, 1, {}, {}, 0);
	Walk.Run(10);
	CHECK(!Walk.Scene->TrophyTold());
	Walk.Scene->TellTrophy(3);
	Walk.Scene->TellTrophy(5);
	Walk.Run(1);
	CHECK(Walk.Scene->TrophyTold() == 3);
	CHECK(Walk.Scene->NewTrophies() == std::deque<int32>{5});
	const FDrawn Drawn = DrawnIn(Walk.Scene->Tick({}));
	// A box and the trophy's own picture, and two lines in the game's letters.
	CHECK(Drawn.Shapes.size() == 2);
	CHECK(Drawn.Texts == 2);
	Walk.Run(FTrophyNotice::Stands - 2);
	CHECK(Walk.Scene->TrophyTold() == 3);
	Walk.Run(1);
	CHECK(Walk.Scene->TrophyTold() == 5);
	Walk.Run(FTrophyNotice::Stands);
	CHECK(!Walk.Scene->TrophyTold());
}
