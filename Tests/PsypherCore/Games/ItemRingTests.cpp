#include "Presentation/RefinedViews.h"
#include "Support/StagePlay.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <array>
#include <limits>

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Tests;

namespace
{
	/** The views the ring is drawn in: its things, the name of those shown, itself and the name of its front one. */
	constexpr std::array<std::size_t, 4> RingViews{57, 58, 61, 62};
	/** Things of many kinds, for a wide row of signs. */
	constexpr std::array Bag{8, 9, 10, 11, 12, 13, 244, 244, 246, 246, 252, 385, 385};

	struct FReach
	{
		float Left = std::numeric_limits<float>::max(), Up = Left, Right = -Left, Down = -Left;
		bool operator==(const FReach&) const = default;
	};

	/** How far out on the picture what stands in the ring's views reaches, in pixels of a screen 1080 high: of a picture as much as
	 * shows of the smallest about its middle. The band at the screen's foot, in the last of them, is none of the ring's. */
	FReach ReachOf(const FDisplayFrame& Frame)
	{
		constexpr float PictureReach = 14.0f * RefinedScreenWidth / 800.0f, Band = 400.0f;
		FReach Reach;
		const auto Take = [&Reach](std::array<float, 2> At, float About)
		{
			Reach = {std::min(Reach.Left, At[0] - About), std::min(Reach.Up, At[1] - About), std::max(Reach.Right, At[0] + About),
				std::max(Reach.Down, At[1] + About)};
		};
		for (const std::size_t Number : RingViews)
		{
			const FDisplayView& View = Frame.Views()[Number];
			for (const FDisplayItem& Item : View.Items)
			{
				if (const auto* Sprite = std::get_if<FSpriteDrawItem>(&Item); Sprite != nullptr && Sprite->Extent[2] - Sprite->Extent[0] < Band)
				{
					const auto& Place = Sprite->World.Rows[3];
					Take(Simulation::TransformPoint(View.Settings.Pixels, Place[0], Place[1]), PictureReach);
				}
				else if (const auto* Text = std::get_if<FTextDrawItem>(&Item))
				{
					const Simulation::FMatrix44 ToPixels = Simulation::Multiply(Text->World, View.Settings.Pixels);
					for (const FTextGlyph& Glyph : Text->Glyphs)
					{
						for (const auto& [X, Y] : Glyph.Corners) { Take(Simulation::TransformPoint(ToPixels, X, Y), 0.0f); }
					}
				}
			}
		}
		return Reach;
	}

	bool IsWithin(const FReach& Reach, const FScreenSpan& Screen)
	{
		const float Beside = (Screen.Width - Screen.Shown) * 0.5f;
		return Beside <= Reach.Left && Reach.Right <= Screen.Width - Beside && 0.0f <= Reach.Up && Reach.Down <= RefinedScreenHeight;
	}
}

TEST_CASE("At a stage's ends the item ring lies on the screen whole, but as the original has it", "[Games][Interface][GameData][Wide]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const int32 Character = GENERATE(range(0, 5));
	enum class EPlace : uint8 { LeftEnd, Middle, RightEnd };
	const EPlace Place = GENERATE(EPlace::LeftEnd, EPlace::Middle, EPlace::RightEnd);
	CAPTURE(Character, static_cast<int32>(Place));
	FStageRound Round;
	Round.Character = Character;
	Round.Number = 2;
	const auto At = [&](std::optional<std::array<float, 2>> Stands)
	{
		return FPlay::On(Found, EReleaseId::PlayStation4Europe, "Round/GWE/2_Elrit.orb", "MAPSTAGE00", Round, Stands);
	};
	constexpr float FromEnd = 80.0f, Floor = 240.0f;
	const FStageCameraBounds Bounds = At({}).Scene->Layout().Bounds;
	FPlay Play = At(std::array{Place == EPlace::LeftEnd ? Bounds.Left + FromEnd : Place == EPlace::RightEnd ? Bounds.Right - FromEnd
		: (Bounds.Left + Bounds.Right) * 0.5f, Floor});
	for (const int32 Item : Bag) { Play.Player().StoreItem(Item, 1); }
	EFixesPreset& Fixes = Play.Scene->Objects()->Settings().Options.Port.Fixes;
	const FItemMenu& Menu = Play.Screens().Menu;
	int32 PastEdge = 0;
	for (const float Window : {16.0f / 9.0f, 21.0f / 9.0f})
	{
		Play.Scene->SetWindow(Window);
		for (const ELogicalInput Way : {ELogicalInput::Left, ELogicalInput::Right})
		{
			CAPTURE(Window, static_cast<int32>(Way));
			REQUIRE(Play.Until([&] { return Play.Player().Facing() == (Way == ELogicalInput::Left ? -1.0f : 1.0f); }, Way));
			Play.Run(60);
			Play.Run(1, {ELogicalInput::Triangle});
			REQUIRE(Play.Until([&] { return Menu.Running(); }));
			const FReach Mended = ReachOf(Play.Frame);
			CHECK(IsWithin(Mended, Play.Frame.Screen()));
			// It stands still while it turns.
			Play.Run(4, {ELogicalInput::MenuDown});
			CHECK(IsWithin(ReachOf(Play.Frame), Play.Frame.Screen()));
			Play.Run(40);

			Fixes = EFixesPreset::Original;
			Play.Run(1);
			const FReach Original = ReachOf(Play.Frame);
			Fixes = EFixesPreset::PortEnhancements;
			Play.Run(1);
			PastEdge += IsWithin(Original, Play.Frame.Screen()) ? 0 : 1;
			if (IsWithin(Original, Play.Frame.Screen()) && Place == EPlace::Middle) { CHECK(ReachOf(Play.Frame) == Original); }
			REQUIRE(Play.Until([&] { return Menu.Closed(); }, ELogicalInput::MenuCancel));
		}
	}
	// Either way she faces, on either picture.
	CHECK(PastEdge == (Place == EPlace::Middle ? 0 : 4));
}
