#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/StageExits.h"
#include "Simulation/Props/Butterfly.h"
#include "Support/StagePlay.h"

#include <catch_amalgamated.hpp>

#include <cstdio>
#include <set>

using namespace Psypher;
using namespace Psypher::Tests;
using namespace Psypher::Presentation;

namespace
{
	constexpr int32 RadarView = 48, SmallMapView = 47;
	/** The textures of the interface's that soften the windows' edges. */
	constexpr int32 RadarEdge = 3, SmallMapEdge = 2;

	/** What a view holds, by kind. */
	struct FHeldItems
	{
		std::vector<const FShapeDrawItem*> Shapes;
		std::vector<const FSpriteDrawItem*> Sprites;
		std::size_t Texts = 0, Scissors = 0;

		FHeldItems(const FDisplayFrame& Frame, int32 View)
		{
			for (const FDisplayItem& Item : Frame.Views()[static_cast<std::size_t>(View)].Items)
			{
				if (const auto* Shape = std::get_if<FShapeDrawItem>(&Item)) { Shapes.push_back(Shape); }
				if (const auto* Sprite = std::get_if<FSpriteDrawItem>(&Item)) { Sprites.push_back(Sprite); }
				Texts += std::holds_alternative<FTextDrawItem>(Item) ? 1 : 0;
				Scissors += std::holds_alternative<FScissorItem>(Item) ? 1 : 0;
			}
		}

		bool MaskedBy(int32 Edge) const
		{
			const auto Under = [Edge](const auto* Item) { return Item->Mask && Item->Mask->Texture.Index == Edge; };
			return std::ranges::all_of(Shapes, Under) && std::ranges::all_of(Sprites, Under);
		}
		/** The sets of animations its sprites are of. */
		std::set<const FSpriteAnimationSet*> Sets() const
		{
			std::set<const FSpriteAnimationSet*> Found;
			for (const FSpriteDrawItem* Sprite : Sprites) { Found.insert(Sprite->Animation); }
			return Found;
		}
	};

	FStageRound RoundOf(int32 Character, int32 Number)
	{
		FStageRound Round;
		Round.Character = Character;
		Round.Number = Number;
		return Round;
	}
}

TEST_CASE("The radar shows the stage with a sign for each body, and the round's map stands by it", "[Games][Interface][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	// A stage of pots, a chest and a butterfly: no battle.
	FPlay Play = FPlay::On(Found, Release, "Round/GWE/1_Valentine.orb", "MAPSTAGE08",
		RoundOf(PlayerCharacter::Gwendolyn, 1));
	FRefinedObjects& Objects = *Play.Player().Objects;
	FGameOptions& Options = Objects.Settings.Options;
	Play.Run(90, {ELogicalInput::Right});

	const FHeldItems Radar(Play.Frame, RadarView);
	REQUIRE(Radar.Shapes.size() == 1);
	CHECK(Radar.MaskedBy(RadarEdge));
	// The stage's picture, from its first corner to its last, a quarter of it seen.
	const FShapeDrawItem& Picture = *Radar.Shapes.front();
	REQUIRE(Picture.Vertices.size() == 2);
	CHECK(Picture.Texture.has_value());
	CHECK(Picture.Vertices[0].Position[0] < Play.Player().Body.Motion.Position[0]);
	CHECK(Play.Player().Body.Motion.Position[0] < Picture.Vertices[1].Position[0]);
	CHECK(Picture.Vertices[0].Colour[3] == 0x3F);
	// Her sign, the stage's things' and the camera's frame: each sheet its own.
	CHECK(3 < Radar.Sets().size());
	for (const FRefinedObject* Body : Objects.Objects())
	{
		// No body's own pictures stand on it: they have signs.
		CHECK_FALSE(Radar.Sets().contains(Body->Sprite().Set));
	}
	// Three layers cut to the window, and let go.
	CHECK(Radar.Scissors == 6);

	// A thing let lie is a mark among them, once planted the plant it grows into.
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Holds = [&](std::string_view File)
	{
		const auto Data = Files->Read(File);
		REQUIRE(Data);
		const auto Of = ReadFmbs(*Data);
		REQUIRE(Of);
		const auto Sets = FHeldItems(Play.Frame, RadarView).Sets();
		return std::ranges::any_of(Sets, [&](const FSpriteAnimationSet* Set)
		{
			return Set->Parts.size() == Of->Parts.size() && Set->Animations.size() == Of->Animations.size();
		});
	};
	constexpr std::string_view Marks = "Icon_EX/REHD_OnMemory_Icon_EX.mbs";
	REQUIRE_FALSE(Holds(Marks));
	constexpr int32 Seed = 1;
	const auto [X, Y] = Play.Player().Body.Motion.Position;
	FWorldItem* const Lying = Objects.MakeWorldItem(Seed, 0, {X - 200.0f, Y - 20.0f}, {});
	REQUIRE(Lying != nullptr);
	Play.Run(20);
	CHECK(Holds(Marks));
	FWorldItem* const Plant = Objects.LeaveItem(*Lying);
	REQUIRE(Plant != nullptr);
	CHECK(Plant->RadarSign() == ERadarSign::Mark);
	Plant->ReadiedAction = FWorldItem::Planted;
	Play.Run(60);
	CHECK(Plant->RadarSign() == ERadarSign::Shape);

	// The round's map about her place, under its own edges: the stages she knows with what they give, and her arrow.
	const FHeldItems Map(Play.Frame, SmallMapView);
	CHECK_FALSE(Map.Shapes.empty());
	CHECK_FALSE(Map.Sprites.empty());
	CHECK(Map.MaskedBy(SmallMapEdge));
	CHECK(Map.Texts == 0);

	// Each gone by the player's choice, over a second.
	Options.bNoRadar = true;
	Play.Run(90, {ELogicalInput::Left});
	CHECK(FHeldItems(Play.Frame, RadarView).Sprites.empty());
	CHECK_FALSE(FHeldItems(Play.Frame, SmallMapView).Sprites.empty());
	Options.bNoSmallMap = true;
	Play.Run(90, {ELogicalInput::Right});
	CHECK(FHeldItems(Play.Frame, SmallMapView).Sprites.empty());
	Options.bNoRadar = false;
	Play.Run(90, {ELogicalInput::Left});
	CHECK(FHeldItems(Play.Frame, RadarView).Shapes.size() == 1);
}

TEST_CASE("In a battle the round's map stands at its stage, with the time it is to be won in", "[Games][Interface][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::On(Found, Release, "Round/GWE/2_Elrit.orb", "MAPSTAGE08",
		RoundOf(PlayerCharacter::Gwendolyn, 2));
	const FStageEncounter* Encounter = Play.Scene->Objects()->Arrangement();
	REQUIRE(Encounter != nullptr);
	REQUIRE(Encounter->ShowsScore());
	Play.Run(120, {ELogicalInput::Right});

	const uint32 Left = Encounter->TimeLeft() / 60;
	REQUIRE(0 < Left);
	char Told[16];
	std::snprintf(Told, sizeof(Told), "%02u:%02u", Left / 60, Left % 60);
	CHECK(Play.Shown(SmallMapView, Told, EGameFont::A) == 1);
	// Its grade stands over the map, past the window's edges.
	CHECK_FALSE(FHeldItems(Play.Frame, SmallMapView).MaskedBy(SmallMapEdge));
	// The exits are shut: none is on the radar.
	CHECK_FALSE(FHeldItems(Play.Frame, RadarView).Shapes.empty());
}

TEST_CASE("At the round's home there is neither the radar nor the round's map", "[Games][Interface][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::On(Found, Release, "Round/GWE/2_Elrit.orb", "MAPSTAGE17",
		RoundOf(PlayerCharacter::Gwendolyn, 2));
	REQUIRE(Play.Player().Objects->Exits->MapStage().bJoinsHome);
	// Walking brings the gauges up, but not these.
	Play.Run(120, {ELogicalInput::Right});
	CHECK(Play.Frame.Views()[RadarView].Items.empty());
	CHECK(Play.Frame.Views()[SmallMapView].Items.empty());
}

TEST_CASE("On a dark stage the radar tells that it is jammed", "[Games][Interface][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FPlay Play = FPlay::On(Found, EReleaseId::PlayStation4Europe, "Round/GWE/7_Endelphia.orb", "MAPSTAGE31",
		RoundOf(PlayerCharacter::Gwendolyn, 7));
	Play.Run(120, {ELogicalInput::Right});
	const FHeldItems Radar(Play.Frame, RadarView);
	CHECK(Radar.Shapes.empty());
	// Its words alone, of the interface's own sheet.
	CHECK_FALSE(Radar.Sprites.empty());
	CHECK(Radar.Sets().size() == 1);
}
