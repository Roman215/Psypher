#include "Formats/Fmbs.h"
#include "Formats/StaffRoll.h"
#include "Simulation/Sprites/Sprite.h"
#include "Text/StaffRollLayout.h"

#include "Games/GameFiles.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

#include <bit>
#include <string>
#include <string_view>
#include <vector>

using namespace Psypher;
using namespace std::string_view_literals;

namespace
{
	std::vector<uint8> Bytes(std::string_view Text)
	{
		return std::vector<uint8>(Text.begin(), Text.end());
	}

	/** Every letter of every set advancing by its byte's value in tenths, but set 1's by 20. */
	FStaffRollFonts Fonts()
	{
		FStaffRollFonts Fonts;
		for (std::size_t Font = 0; Font < FStaffRollFonts::Count; ++Font)
		{
			for (std::size_t Letter = 0; Letter < 256; ++Letter)
			{
				Fonts.Advances[Font][Letter] = Font == 1 ? 20.0f : static_cast<float>(Letter) / 10.0f;
			}
		}
		return Fonts;
	}

	FStaffRollLine LayOut(std::string_view Line)
	{
		TResult<FStaffRollLine> Laid = LayOutStaffRollLine(Line, Fonts());
		REQUIRE(Laid);
		return std::move(*Laid);
	}
}

TEST_CASE("The staff roll's lines split as the game splits them", "[Text][StaffRoll]")
{
	const TResult<std::vector<std::string>> Lines =
		ReadStaffRollLines(Bytes("\xEF\xBB\xBF@I1\r\n\r\n@F0One\n\nTwo\0Three\r\nLast"sv));
	REQUIRE(Lines);
	CHECK(*Lines == std::vector<std::string>{"@I1", " ", "@F0One", "Two", "Three", "Last"});

	// The first three bytes are skipped whatever they are; a line is kept to its first 254 bytes.
	const TResult<std::vector<std::string>> Long = ReadStaffRollLines(Bytes("abc" + std::string(300, 'x')));
	REQUIRE(Long);
	CHECK(*Long == std::vector<std::string>{std::string(254, 'x')});

	CHECK_FALSE(ReadStaffRollLines(Bytes("\xEF\xBB\xBFOne\r\n100%\r\n")));
}

TEST_CASE("A staff roll line's codes and letters lay out", "[Text][StaffRoll]")
{
	const FStaffRollLine Name = LayOut("@F2D@F0ab @C @Sx");
	REQUIRE(Name.Letters.size() == 6);
	CHECK(Name.Letters[0].Character == 'D');
	CHECK(Name.Letters[0].Font == 2);
	CHECK(Name.Letters[1].X == 6.8f);
	CHECK(Name.Letters[1].Font == 0);
	CHECK(Name.Letters[3].Character == ' ');
	CHECK(Name.Centre == 6.8f + 9.7f + 9.8f + 3.2f);
	CHECK(Name.Letters[4].Character == ' ');
	CHECK(Name.Letters[5].Character == 'x');
	CHECK(Name.Picture == -1);
	CHECK(Name.Decoration == -1);
	CHECK_FALSE(Name.bEnding);

	// A scale of hundredths, 1 at zero or without a number; a set past the six, or a byte past 0x7F, advances nothing.
	const FStaffRollLine Scaled = LayOut("@S50a@S0a@Sa@F1a@F9a\xC3\xA9@F1a");
	REQUIRE(Scaled.Letters.size() == 8);
	CHECK(Scaled.Letters[0].Scale == 0.5f);
	CHECK(Scaled.Letters[1].X == 0.5f * 9.7f);
	CHECK(Scaled.Letters[1].Scale == 1.0f);
	CHECK(Scaled.Letters[2].Scale == 1.0f);
	CHECK(Scaled.Letters[3].Font == 1);
	CHECK(Scaled.Letters[5].X == Scaled.Letters[4].X);
	CHECK(Scaled.Letters[5].Character == -61);
	CHECK(Scaled.Letters[6].X == Scaled.Letters[4].X);
	CHECK(Scaled.Letters[7].X == Scaled.Letters[4].X);
	CHECK(Scaled.Centre == (Scaled.Letters[7].X + 20.0f) * 0.5f);

	const FStaffRollLine Marks = LayOut("@A3@I11@f@Ix@");
	CHECK(Marks.Letters.size() == 1);
	CHECK(Marks.Letters[0].Character == 'x');
	CHECK(Marks.Picture == 3);
	CHECK(Marks.Decoration == -1);
	CHECK(Marks.bEnding);

	CHECK(LayOut("@F123456789012345a").Letters[0].Font == static_cast<uint32>(123456789012345ull));
	CHECK_FALSE(LayOutStaffRollLine("@F1234567890123456a", Fonts()));
}

TEST_CASE("A sprite's extent joins its bounded tracks, and keeps the last when none is", "[Simulation][Sprite]")
{
	Simulation::FSprite Sprite;
	std::array<float, 4> Out = {9.0f, 9.0f, 9.0f, 9.0f};
	CHECK_FALSE(Sprite.MeasureBounds(Out));
	CHECK(Out == std::array<float, 4>{9.0f, 9.0f, 9.0f, 9.0f});

	Sprite.Tracks.resize(3);
	Sprite.Tracks[0].Flags = Simulation::SpriteTrackFlags::Bounded;
	Sprite.Tracks[0].Bounds = {4.0f, -2.0f, -1.0f, 3.0f};
	Sprite.Tracks[1].Flags = Simulation::SpriteTrackFlags::Bounded | Simulation::SpriteTrackFlags::Stopped;
	Sprite.Tracks[1].Bounds = {-50.0f, -50.0f, 50.0f, 50.0f};
	Sprite.Tracks[2].Flags = Simulation::SpriteTrackFlags::Bounded;
	Sprite.Tracks[2].Bounds = {2.0f, 1.0f, 6.0f, 2.0f};
	REQUIRE(Sprite.MeasureBounds(Out));
	CHECK(Out == std::array<float, 4>{2.0f, -2.0f, 6.0f, 3.0f});

	Sprite.Tracks[0].Flags = 0;
	Sprite.Tracks[2].Flags = 0;
	Out = {};
	CHECK_FALSE(Sprite.MeasureBounds(Out));
	CHECK(Out == std::array<float, 4>{2.0f, -2.0f, 6.0f, 3.0f});
}

namespace
{
	std::vector<uint8> RefinedFile(const FGameFiles& Files, std::string_view Path)
	{
		TResult<std::vector<uint8>> Bytes = Files.Read(Path);
		REQUIRE(Bytes);
		return std::move(*Bytes);
	}

	std::string FontsDigest(const FStaffRollFonts& Fonts)
	{
		Tests::FOutcome Out;
		for (const std::array<float, 256>& Advances : Fonts.Advances)
		{
			for (const float Advance : Advances)
			{
				Out.U32(std::bit_cast<uint32>(Advance));
			}
		}
		return Out.Digest();
	}

	/** Each line's centre, picture, decoration, ending mark and letters, as the oracle's script writes them. */
	std::string LinesDigest(const std::vector<std::string>& Lines, const FStaffRollFonts& Fonts)
	{
		Tests::FOutcome Out;
		for (const std::string& Line : Lines)
		{
			const TResult<FStaffRollLine> Laid = LayOutStaffRollLine(Line, Fonts);
			REQUIRE(Laid);
			Out.U32(std::bit_cast<uint32>(Laid->Centre));
			Out.U32(static_cast<uint32>(Laid->Picture));
			Out.U32(static_cast<uint32>(Laid->Decoration));
			Out.U8(Laid->bEnding ? 1 : 0);
			Out.U32(static_cast<uint32>(Laid->Letters.size()));
			for (const FStaffRollLetter& Letter : Laid->Letters)
			{
				Out.U32(std::bit_cast<uint32>(Letter.X));
				Out.U32(std::bit_cast<uint32>(Letter.Scale));
				Out.U32(static_cast<uint32>(Letter.Character));
				Out.U32(Letter.Font);
			}
		}
		return Out.Digest();
	}

	struct FExpectedRoll
	{
		std::string_view Path;
		std::size_t Lines;
		std::string_view Digest;
	};
}

// The expected digests are the oracle's: the original's routines measuring the letter sets from the game's sprite and
// laying out every line of both releases' staff rolls (`dev vectors staffroll`).
TEST_CASE("Both releases' staff rolls lay out as the original lays them out", "[Text][StaffRoll][GameData]")
{
	struct FRelease
	{
		EReleaseId Id;
		std::array<FExpectedRoll, 2> Rolls;
	};
	const FRelease Releases[] = {
		{EReleaseId::PlayStation3America,
			{{{"StaffRoll/RE_StaffRoll_True.txt", 602, "72a0a3a12e1bcb63"},
				{"StaffRoll/RE_StaffRoll_Complete.txt", 621, "7a2b33b05706e4bf"}}}},
		{EReleaseId::PlayStation4Europe,
			{{{"StaffRoll/RE_StaffRoll_True.txt", 710, "69f236290f8ebb43"},
				{"StaffRoll/RE_StaffRoll_Complete.txt", 729, "3756217bdc64be09"}}}},
	};
	for (const FRelease& Release : Releases)
	{
		const std::optional<FFoundRelease> Found = Tests::FindTestRelease(Release.Id);
		if (!Found)
		{
			Tests::SkipTest("release not found in Games/");
		}
		TResult<FGameFiles> Files = FGameFiles::Open(*Found, ELanguage::English);
		REQUIRE(Files);
		REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));

		const TResult<FSpriteAnimationSet> Sprite = ReadFmbs(RefinedFile(*Files, "GUI/REHD_staffroll.mbs"));
		REQUIRE(Sprite);
		const TResult<FStaffRollFonts> Fonts = MeasureStaffRollFonts(*Sprite);
		REQUIRE(Fonts);
		CHECK(FontsDigest(*Fonts) == "b3c33c9a067dd5d4");

		for (const FExpectedRoll& Roll : Release.Rolls)
		{
			const TResult<std::vector<std::string>> Lines = ReadStaffRollLines(RefinedFile(*Files, Roll.Path));
			REQUIRE(Lines);
			CHECK(Lines->size() == Roll.Lines);
			CHECK(LinesDigest(*Lines, *Fonts) == Roll.Digest);
		}
	}
}
