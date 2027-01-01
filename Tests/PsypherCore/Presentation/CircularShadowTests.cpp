#include "Formats/Fmbs.h"
#include "Games/GameFiles.h"
#include "Presentation/CircularShadow.h"
#include "Presentation/DisplayList.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/Sprites/Sprite.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Presentation;

namespace
{
	// Complete queued packets from the original, in draw order.
	constexpr std::array<std::string_view, 31> Digests{
		"d4a050f09a70f66b", "e2e5795aa976320e", "aff27b9d8674d152", "aa48e9dc07081893", "5a566e59c040a171",
		"67c864242c387277", "f35ef148e280714b", "1a4cd05a1f41212c", "f1817fb00028af00", "da39a3ee5e6b4b0d",
		"539574f9358c8d7d", "da39a3ee5e6b4b0d", "da39a3ee5e6b4b0d", "f1817fb00028af00", "70f9a8841cc22f7b",
		"e224218d646968b1", "da39a3ee5e6b4b0d", "fb53a0e62ff17e49", "77b615fc222da9f1", "4e21f723d842b612",
		"d5abbbb6edf60d4c", "960c0e84b99c609b", "eff483a6030b2f73", "da39a3ee5e6b4b0d", "cf6ba1d3886f91d4",
		"da39a3ee5e6b4b0d", "a3f7e7209d96b914", "f34391e67893cc00", "4e203040584456d3", "24231f157c00eb7e",
		"56a4d658fab5cbc9"};

	constexpr FCircularShadowStyle DefaultStyle{0.301f, 400, 400, 20, 32, 0.5f};

	FCircularShadowView StageView()
	{
		FCircularShadowView View;
		View.StageView.Rows = {{{0.75f, -0.25f, 0.125f, 0}, {0.5f, 1.25f, 0.25f, 0},
			{-0.125f, 0.5f, 1, 0}, {31, -42, -2, 1}}};
		View.Picture = 13;
		View.TextureSize = {128, 64};
		return View;
	}

	FShadowFloor Segment(float Left, float LeftY, float Right, float RightY, float Angle)
	{
		return {{Left, LeftY, 0.75f, 8}, {Right, RightY, -1.25f, 12}, Angle};
	}

	void Record(Tests::FOutcome& Out, const FShapeDrawItem& Item)
	{
		Out.U32(0); // View, layer and priority checked by the markers around each submission.
		Out.U32(3);
		Out.U32(0);
		Out.U32(Item.Kind);
		Out.U32(Item.Blend);
		Out.U32(Item.AddressU);
		Out.U32(Item.AddressV);
		Out.U32(Item.Flags);
		REQUIRE(Item.Texture.has_value());
		CHECK(Item.Texture->Set == 13);
		Out.U32(Item.Texture->Index);
		Out.U32(static_cast<uint32>(Item.Vertices.size()));
		for (const auto& Row : Item.World.Rows)
		{
			for (float Value : Row)
			{
				Out.U32(Simulation::FloatBits(Value));
			}
		}
		for (const FShapeVertex& Vertex : Item.Vertices)
		{
			for (float Value : Vertex.Position)
			{
				Out.U32(Simulation::FloatBits(Value));
			}
			for (uint8 Byte : Vertex.Colour)
			{
				Out.U8(Byte);
			}
			for (float Value : Vertex.Texel)
			{
				Out.U32(Simulation::FloatBits(Value));
			}
		}
	}
}

TEST_CASE("Circular shadows queue the original floor pieces and clipped texels", "[Presentation]")
{
	constexpr std::array Heights{-30.0f, 0.0f, 93.25f, 400.0f, 900.0f};
	constexpr std::array Angles{0.0f, 90.0f, -90.0f, 90.25f, -125.0f};
	constexpr std::array Gaps{0.0f, 0.5f, 1.0f, 7.0f};
	for (std::size_t I = 0; I < Digests.size(); ++I)
	{
		INFO("case " << I);
		FCircularShadow Shadow;
		Shadow.StageX = 4;
		switch (I)
		{
		case 9: Shadow.StageX = -40; break;
		case 10: Shadow.StageX = 50; break;
		case 11: Shadow.StageX = -190; break;
		case 12: Shadow.StageX = 210; break;
		case 20: Shadow.StageX = 1040; break;
		case 21: Shadow.StageX = -970; break;
		case 22: Shadow.StageX = 0; break;
		case 26: Shadow.StageX = 500; break;
		case 27: Shadow.StageX = 988; break;
		}
		Shadow.GroundY = 60.75f;
		Shadow.SpriteY = Shadow.GroundY - ((I == 18 || I == 19) ? 0.0f : Heights[I % 5]);
		Shadow.RadiusX = I == 3 ? 5.0f : 64.0f;
		Shadow.RadiusY = I % 3 == 0 ? -12.0f : 24.0f;
		Shadow.Alpha = static_cast<uint8>(239 - 7 * I);
		Shadow.FloorOffsetX = I == 20 ? 1000.0f : 0.0f;
		if (I == 2 || I == 7 || I == 14 || I == 25)
		{
			Shadow.HorizontalBounds = {71, I == 25 ? 71.0f : -38.0f};
		}
		float Left = -20 - Shadow.FloorOffsetX, Right = 34 - Shadow.FloorOffsetX;
		if (I == 26 || I == 27)
		{
			Left = Shadow.StageX - 20;
			Right = Shadow.StageX + 20;
		}
		if (I == 23)
		{
			Right = Left;
		}
		if (I == 24)
		{
			std::swap(Left, Right);
		}
		const float Gap = Gaps[I % 4];
		const auto Previous = Segment(Left - 90 - Gap, 12, Left - Gap, 30, -130);
		const auto Next = Segment(Right + Gap, -17, Right + 90 + Gap, 10, 90);
		auto Floor = Segment(Left, 30.125f, Right, -17.5f, Angles[I % 5]);
		Floor.Previous = I == 18 ? &Floor : &Previous;
		Floor.Next = I == 19 ? nullptr : &Next;
		Shadow.Floor = I < 5 ? nullptr : &Floor;
		auto View = StageView();
		const bool Loop = (I >= 20 && I <= 22) || (I >= 26 && I <= 28);
		View.Placement = {I == 16 ? 700.0f : (I == 28 ? 980.0f : 0.0f), Loop, 1000, 500};
		if (I != 5 && I != 14)
		{
			View.CameraZoom = I == 17 ? 8.0f : (I == 26 ? 0.5f : 1.0f);
		}
		auto Style = DefaultStyle;
		if (I >= 29)
		{
			Style.ScaleHeight = 180;
			Style.FadeHeight = 950;
			Style.RenderScale = 0.875f;
			View.TextureSize = {197, 83};
		}
		FDisplayList List;
		List.Settings[0].Order = static_cast<uint32>(ELayerOrder::Ascending);
		List.Queue(0, 3, 0, ERenderTarget::Stage);
		QueueCircularShadow(List, Shadow, Style, View);
		List.Queue(0, 3, 0, ERenderTarget::Frame);
		const auto Frame = List.FinishFrame();
		const auto& Items = Frame.Views()[0].Items;
		REQUIRE(std::get<ERenderTarget>(Items.front()) == ERenderTarget::Stage);
		REQUIRE(std::get<ERenderTarget>(Items.back()) == ERenderTarget::Frame);
		Tests::FOutcome Out;
		for (std::size_t N = 1; N + 1 < Items.size(); ++N)
		{
			Record(Out, std::get<FShapeDrawItem>(Items[N]));
		}
		CHECK(Out.Digest() == Digests[I]);
	}
}

static std::string ActorFrames(const FSpriteAnimationSet* AnimationSet)
{
	const auto Previous = Segment(-110.5f, 12, -20.5f, 30, -130);
	const auto Next = Segment(34.5f, -17, 124.5f, 10, 90);
	auto Floor = Segment(-20, 30.125f, 34, -17.5f, 0);
	Floor.Previous = &Previous;
	Floor.Next = &Next;
	FCircularShadow Shadow;
	Shadow.StageX = 4;
	Shadow.SpriteY = -32.5f;
	Shadow.GroundY = 60.75f;
	Shadow.Alpha = 191;
	Shadow.RadiusX = 45.5f;
	Shadow.RadiusY = 13.25f;
	Shadow.Floor = &Floor;
	Simulation::FSprite Sprite;
	Sprite.Set = AnimationSet;
	Sprite.Flags = Simulation::SpriteFlags::Playing;
	if (!AnimationSet)
	{
		Sprite.Tracks.resize(1);
		auto& Matrix = Sprite.Tracks.front().Local;
		Matrix.Rows[0][0] = 0.75f;
		Matrix.Rows[1][0] = -0.5f;
		Matrix.Rows[3][0] = 3.25f;
		Sprite.Boxes.resize(2);
		Sprite.Boxes[0].Box.Kind = 9;
		Sprite.Boxes[1].Box.Kind = 0x201;
		Sprite.Boxes[1].Corners[0] = {-23, 2};
		Sprite.Boxes[1].Corners[3] = {17, -5};
	}
	FCircularShadowBounds Bounds;
	FDisplayList List;
	Tests::FOutcome Out;
	constexpr std::array CookPoses{0, 1, 3, 4};
	for (int Frame = 0; Frame < (AnimationSet ? 4 : 7); ++Frame)
	{
		if (AnimationSet)
		{
			REQUIRE(Sprite.SetAnimation(CookPoses[Frame], 0, nullptr));
			Sprite.Pose();
		}
		else
		{
			Sprite.BoxesUsed = (Frame == 2 || Frame == 3 || Frame == 6) ? 2 : 1;
		}
		std::optional<FShadowDamageBounds> Damage;
		if (Frame == 1 || Frame == 2 || Frame == 5)
		{
			Damage = FShadowDamageBounds{-31, 22, 2, 15};
		}
		Shadow.HorizontalBounds = Bounds.Update(Sprite, Frame == 3 ? -1.25f : 0.75f, Shadow.RadiusX, Damage);
		REQUIRE(Shadow.HorizontalBounds.has_value());
		for (float X : *Shadow.HorizontalBounds)
		{
			Out.U32(Simulation::FloatBits(X));
		}
		QueueCircularShadow(List, Shadow, DefaultStyle, StageView());
		const auto Finished = List.FinishFrame();
		const auto& Items = Finished.Views()[0].Items;
		Out.U32(static_cast<uint32>(Items.size()));
		for (const auto& Item : Items)
		{
			Record(Out, std::get<FShapeDrawItem>(Item));
		}
	}
	return Out.Digest();
}

TEST_CASE("An actor carries circular shadow bounds between its poses", "[Presentation]")
{
	CHECK(ActorFrames(nullptr) == "95c56810b029ca26");
}

TEST_CASE("The cook's authored shadow box places the shadow on the floor", "[Presentation]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Bytes = Files->Read("Character/REHD_Cook01.mbs");
	REQUIRE(Bytes);
	const auto Set = ReadFmbs(*Bytes);
	REQUIRE(Set);
	CHECK(ActorFrames(&*Set) == "bfc24683ef620a4f");
}
