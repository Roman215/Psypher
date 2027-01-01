#include "Presentation/RefinedViews.h"
#include "Presentation/SpriteSubmission.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Presentation;

namespace
{
	FSpriteAnimationSet OneFrameAnimation(uint8 FrameMode, uint32 KeyFlags)
	{
		FSpriteAnimationSet Set;
		Set.Parts.resize(2);
		Set.Frames.push_back(FSpriteFrame{{-8, -4, 8, 4}, 0, 0, 2, 0, 0});
		Set.Transforms.push_back(FSpriteTransform{{0, 0, 0}, {0, 0, 0}, {1, 1}, {255, 128, 64, 200}});
		FSpriteKey Key;
		Key.Duration = 4;
		Key.Flags = KeyFlags;
		Key.FrameInterpolation = FrameMode;
		Key.Blend = 3;
		Set.Keys.push_back(Key);
		Set.Sequences.push_back(FSpriteSequence{0, 1, 4, -1, 0});
		Set.Animations.push_back(FSpriteAnimation{"idle", {-8, -4, 8, 4}, 0, 1, 0, 0, 0, 0});
		return Set;
	}
}

TEST_CASE("A posed sprite queues its keyframe's draw with the owner's look", "[Presentation]")
{
	const FSpriteAnimationSet Set = OneFrameAnimation(1, SpriteKeyFlags::DrawPartsStraight);
	Simulation::FSprite Sprite;
	Sprite.Set = &Set;
	Sprite.Flags = Simulation::SpriteFlags::Playing;
	Sprite.DisplayList = 7;
	Sprite.Priority = 3;
	REQUIRE(Sprite.SetAnimation(0, 0.0f, nullptr));
	Sprite.Matrix.Rows[3] = {100, 50, 0, 1};
	Sprite.Pose();

	FSpriteLook Look;
	Look.FogAmount = 40;
	Look.FogSwitch = 1;
	FDisplayList List;
	CHECK(QueueSpriteDraws(List, Sprite, Look, 5) == 1);
	const FDisplayFrame Frame = List.FinishFrame();
	REQUIRE(Frame.Views()[7].Items.size() == 1);
	const auto& Item = std::get<FSpriteDrawItem>(Frame.Views()[7].Items[0]);
	CHECK(Item.Animation == &Set);
	CHECK(Item.Picture == 5);
	CHECK(Item.World.Rows[3][0] == 100.0f);
	CHECK(Item.Colour == std::array<uint8, 4>{255, 128, 64, 200});
	CHECK(Item.Blend == 3);
	CHECK(Item.FrameMode == 1);
	CHECK(Item.Frames[1] == &Set.Frames[0]);
	CHECK(Item.FogSwitch == 1);
	CHECK(Item.FogScale == 1.0f);
	CHECK(Item.FogColours[1] == std::array<uint8, 4>{255, 255, 255, 255});
	CHECK(Item.Flags == SpriteDrawFlags::Separate);

	// The owner's blend replaces the keyframe's; a hidden sprite or an invisible colour queues nothing.
	Look.Blend = 1;
	Sprite.Flags |= Simulation::SpriteFlags::KeepPartGrouping;
	FDisplayList Second;
	CHECK(QueueSpriteDraws(Second, Sprite, Look, 5) == 1);
	const FDisplayFrame SecondFrame = Second.FinishFrame();
	const auto& Blended = std::get<FSpriteDrawItem>(SecondFrame.Views()[7].Items[0]);
	CHECK(Blended.Blend == 1);
	CHECK(Blended.Flags == 0);
	Sprite.Flags |= Simulation::SpriteFlags::Hidden;
	CHECK(QueueSpriteDraws(Second, Sprite, Look, 5) == 0);
}

TEST_CASE("The Refined projection maps the gameplay view across the clip space", "[Presentation]")
{
	const auto Centred = RefinedProjection(800.0f, 448.0f, false);
	CHECK(Simulation::TransformPoint(Centred, 400.0f, 224.0f) == std::array<float, 2>{1.0f, -1.0f});
	const auto TopLeft = RefinedProjection(1280.0f, 720.0f, true);
	CHECK(Simulation::TransformPoint(TopLeft, 0.0f, 0.0f) == std::array<float, 2>{-1.0f, 1.0f});
	CHECK(Simulation::TransformPoint(TopLeft, 1280.0f, 720.0f) == std::array<float, 2>{1.0f, -1.0f});
	const auto Inverse = Simulation::Invert(Centred);
	const auto Corner = Simulation::TransformPoint(Inverse, 1.0f, -1.0f);
	CHECK(Corner[0] == Catch::Approx(400.0f));
	CHECK(Corner[1] == Catch::Approx(224.0f));
}
