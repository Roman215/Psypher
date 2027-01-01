#include "Platforms/PlayStation3/SystemFiles.h"

#include "Platforms/PlayStation3/SystemResource.h"
#include "Support/GameFiles.h"
#include "Text/TrueTypeFont.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <cmath>
#include <numeric>

using namespace Psypher;

namespace
{
	/** The system's files as found in the folder a variable names, or the test skipped. */
	PlayStation3::FSystemFiles FilesIn(const char* Variable)
	{
		const std::optional<std::string> Folder = Tests::EnvironmentValue(Variable);
		if (!Folder)
		{
			std::fprintf(stderr, "%s names no folder\n", Variable);
			Tests::SkipTest("the PS3's system files are not there");
		}
		auto Found = PlayStation3::FindSystemFiles(*Folder);
		REQUIRE(Found);
		return std::move(*Found);
	}

	void CheckFiles(PlayStation3::FSystemFiles Files)
	{
		const auto Resource = PlayStation3::FSystemResource::Open(std::move(Files.Resource));
		REQUIRE(Resource);
		const auto Box = Resource->Picture("tex_notification");
		REQUIRE(Box);
		CHECK(Box->Width == 64);
		CHECK(Box->Height == 64);
		for (const std::string Grade : {"platinum", "gold", "silver", "bronze"})
		{
			const auto Cup = Resource->Picture("tex_notification_trophy_" + Grade);
			REQUIRE(Cup);
			CHECK(Cup->Format == ETextureFormat::Bc3);
			CHECK(Cup->Width == 100);
			CHECK(Cup->Height == 100);
		}
		const auto Message = Resource->Message("msg_trophy_obtain", 1);
		REQUIRE(Message);
		CHECK(*Message == "You have earned a trophy.");
		const auto French = Resource->Message("msg_trophy_obtain", 2);
		REQUIRE(French);
		CHECK(*French != *Message);
		const auto Chime = Resource->Sound("snd_trophy");
		REQUIRE(Chime);
		CHECK(Chime->Rate == 48000);
		CHECK(40000 < Chime->Samples.size());
		CHECK(Chime->Samples.size() < 60000);
		const float Loudest = std::abs(std::ranges::max(Chime->Samples, {}, [](float Sample) { return std::abs(Sample); }));
		CHECK(0.1f < Loudest);
		CHECK(Loudest <= 1.0f);
		CHECK(!Resource->Picture("tex_of_nothing"));
		CHECK(!Resource->Sound("snd_of_nothing"));
		CHECK(!Resource->Message("msg_of_nothing", 1));

		const auto Letters = FTrueTypeFont::Open(std::move(Files.Letters)), More = FTrueTypeFont::Open(std::move(Files.MoreLetters));
		REQUIRE(Letters);
		REQUIRE(More);
		for (char32_t Letter = U'!'; Letter <= U'~'; ++Letter)
		{
			CHECK((Letters->Has(Letter) || More->Has(Letter)));
		}
		for (const char32_t Letter : {U'\u00E9', U'\u00E8', U'\u00FC', U'\u00DF', U'\u00F1', U'\u2019'})
		{
			CHECK((Letters->Has(Letter) || More->Has(Letter)));
		}
		// An I is a stroke standing on the line, as high as capitals are, and an O is hollow.
		constexpr float Size = 100.0f;
		FCoverage Stroke(120, 140);
		Letters->Draw(U'I', Size, 20.0f, 110.0f, Stroke);
		const auto At = [](const FCoverage& Drawn, int32 X, int32 Y)
		{
			return Drawn.Pixels[static_cast<std::size_t>(Y) * static_cast<std::size_t>(Drawn.Width) + static_cast<std::size_t>(X)];
		};
		const int32 Middle = 20 + static_cast<int32>(Letters->Advance(U'I', Size) / 2.0f);
		CHECK(At(Stroke, Middle, 100) == 1.0f);
		CHECK(At(Stroke, Middle, 60) == 1.0f);
		CHECK(At(Stroke, Middle, 115) == 0.0f);
		CHECK(At(Stroke, Middle, 20) == 0.0f);
		FCoverage Ring(120, 140);
		Letters->Draw(U'O', Size, 10.0f, 110.0f, Ring);
		const int32 Centre = 10 + static_cast<int32>(Letters->Advance(U'O', Size) / 2.0f);
		CHECK(At(Ring, Centre, 74) < 0.001f);
		CHECK(0.0f < std::accumulate(Ring.Pixels.begin(), Ring.Pixels.end(), 0.0f));
		CHECK(std::ranges::all_of(Ring.Pixels, [](float Pixel) { return 0.0f <= Pixel && Pixel <= 1.0f; }));
	}
}

TEST_CASE("The PS3's own pictures, words, chime and typeface are found in its system folder", "[Platforms][Trophies]")
{
	CheckFiles(FilesIn("PSYPHER_TEST_PS3_SYSTEM"));
}

TEST_CASE("The PS3's own pictures, words, chime and typeface are found in its system's update", "[Platforms][Trophies]")
{
	CheckFiles(FilesIn("PSYPHER_TEST_PS3_UPDATE"));
}

TEST_CASE("Nothing of the PS3's system is found where it is not", "[Platforms][Trophies]")
{
	CHECK(!PlayStation3::FindSystemFiles(std::filesystem::path(PSYPHER_GAMES_DIR) / "missing"));
	CHECK(!PlayStation3::FSystemResource::Open(std::vector<uint8>(0x200)));
	CHECK(!FTrueTypeFont::Open(std::vector<uint8>(0x200)));
}
