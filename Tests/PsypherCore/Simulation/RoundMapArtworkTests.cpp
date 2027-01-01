#include "Formats/Ftex.h"
#include "Presentation/RoundMapArtwork.h"
#include "Presentation/DisplayList.h"
#include "Presentation/RoundMapDraw.h"
#include "Simulation/Sprites/Sprite.h"
#include "Support/RefinedStageFiles.h"

using namespace Psypher;
using namespace Psypher::Presentation;
using Simulation::EMultiplyAdd;

TEST_CASE("Round map artwork binds each atlas and queues its textured icon fans", "[Presentation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America,EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found,Release);
	auto Files = FGameFiles::Open(Found,ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	for (uint16 Theme = 0; Theme < 8; ++Theme)
	{
		auto Atlas = FRoundMapArtwork::Load(*Files);
		REQUIRE(Atlas);
		const auto Path = FRoundMapArtwork::PicturePath(Theme);
		REQUIRE(Path);
		const auto Picture = Files->Read(*Path);
		REQUIRE(Picture);
		const auto Textures = ReadFtex(*Picture);
		REQUIRE(Textures);
		REQUIRE(Atlas->Areas.size() == 59);
		REQUIRE(Textures->size() == 1);
		CHECK((*Textures)[0].Name.starts_with("HD_Maps_arranged00"+std::to_string(Theme)+"."));
		for (const auto& Area : Atlas->Areas)
		{
			REQUIRE(Area.TextureIndex < Textures->size());
			const auto& Texture = (*Textures)[Area.TextureIndex];
			CHECK(Area.Picture[2] <= Texture.Width);
			CHECK(Area.Picture[3] <= Texture.Height);
		}
		if (Theme != 0) { continue; }
		const auto Areas = Atlas->Areas;
		for (const auto Rule : {EMultiplyAdd::Rounded,EMultiplyAdd::Fused})
		{
			Atlas->Areas = Areas;
			FDisplayList List;
			Tests::FOutcome Out;
			const auto Draw = [&](int Index,int N) {
				const FRoundStageIcon Icon{Index,{37.25f+N*0.5f,-88.75f+N},std::array{0.f,0.78539818525f,-1.57079637f,2.375f}[N]};
				FRoundIconStyle Style;
				Style.Scale = std::array<std::array<float,2>,4>{{{1,1},{1,1},{0.75f,-1.25f},{2,0.5f}}}[N];
				Style.View = 3; Style.TextureSet = 91; Style.Layer = N%5;
				Style.Tint = {71,153,207,173};
				if (N == 2) { Style.Mask.emplace().Width = 0.625f; }
				const bool Queued = Atlas->Queue(List,Icon,Style,Rule);
				const auto Frame = List.FinishFrame();
				const auto& Items = Frame.Views()[3].Items;
				REQUIRE(Items.size() == static_cast<std::size_t>(Queued));
				Out.U8(Queued);
				if (!Queued) { return; }
				const auto& Shape = std::get<FShapeDrawItem>(Items.front());
				REQUIRE(Shape.Texture);
				CHECK(Shape.Texture->Set == 91);
				REQUIRE(Shape.Mask.has_value() == Style.Mask.has_value());
				if (Shape.Mask) { CHECK(Shape.Mask->Width == 0.625f); }
				REQUIRE(Shape.Vertices.size() == 4);
				Out.U32(Style.Layer); Out.U32(Shape.Texture->Index); Out.U32(Shape.Kind); Out.U32(Shape.Flags);
				for (const auto& V : Shape.Vertices)
				{
					for (float F : V.Position) { Out.U32(std::bit_cast<uint32>(F)); }
					for (auto C : V.Colour) { Out.U8(C); }
					for (float F : V.Texel) { Out.U32(std::bit_cast<uint32>(F)); }
				}
			};
			for (int I = 0; I < 59; ++I) { for (int N = 0; N < 4; ++N) { Draw(I,N); } }
			for (int I = 0; I < 4; ++I)
			{
				Atlas->Areas[I].Orientation = 1; Atlas->Areas[I].TextureIndex = 2;
				Draw(I,I);
			}
			Draw(-1,0); Draw(59,0);
			CHECK(Out.Digest() == (Rule == EMultiplyAdd::Fused ? "292fc0a201bfa05a" : "61e97772530ca3e9"));
		}
	}
	CHECK_FALSE(FRoundMapArtwork::PicturePath(8));
}

TEST_CASE("Round-map drawing culls and orders stage icons, item sprites, paths and portals", "[Presentation]")
{
	const auto Rule = GENERATE(EMultiplyAdd::Rounded,EMultiplyAdd::Fused);
	FRoundMapArtwork Art;
	for (uint16 I = 0; I < 36; ++I) { Art.Areas.push_back({I,{-1,-1,1,1},{I,0,I,1}}); }
	std::array<FRoundStageMarker,3> Stages;
	std::array<FRoundPortalMarker,3> Portals;
	std::array<Simulation::FSprite,3> Items;
	std::vector<FRoundMapStageDraw> Entries;
	for (int I = 0; I < 3; ++I)
	{
		auto& S = Stages[I];
		auto& P = Portals[I];
		S.Bounds = P.Bounds = {I*80.f-20.f,0,I*80.f+10.f,30.f};
		S.Current = I==0;
		for (int J = 0; J < 10; ++J) { S.Icons[J].Animation = I*10+J; }
		P.BaseIcon = 30+2*I;
		P.OverlayIcon = P.BaseIcon+1;
		P.Highlight = I==1;
		if (I==1) { P.OverlayTint = {60,60,60,255}; }
		Entries.push_back({S,&Items[I]});
	}
	FRoundMapPaths Paths;
	Paths.Vertices.resize(18);
	Paths.BaseAlpha.resize(18);
	Paths.Ranges.push_back({0,0,18,true});
	Tests::FOutcome Out;
	FDisplayList List;
	for (int N = 0; N < 19; ++N)
	{
		FRoundMapDrawSettings Settings;
		Settings.View = 3;
		Settings.Frame = std::array{0u,13u,19u,20u,30u,39u,40u,59u,60u,79u,91u,117u,32u,40u,0x1000013u,80u,81u,82u,83u}[N];
		Settings.Opacity = static_cast<uint8>(N >= 15 ? 195 : N >= 12 ? std::array{180,153,237}[N-12] : 255-13*N);
		Settings.Dimmed = N%4==1 && N<12;
		Settings.FocusedStage = N >= 15 ? -1 : std::array{-1,-1,-1,-1,2,9}[N%6];
		Settings.SelectedPortal = N%3;
		Settings.ScreenSize = {80,80};
		Settings.InversePixels.Rows[3][0] = std::array{0.f,80.f,-30.f}[N%3];
		if (N >= 12)
		{
			auto& M = Settings.InversePixels.Rows;
			M[0][0]=0.75f; M[0][1]=0.5f; M[1][0]=-1.25f; M[1][1]=0.25f; M[3][0]=80; M[3][1]=-8;
		}
		Settings.Arithmetic = Rule;
		for (int I = 0; I < 3; ++I)
		{
			Stages[I].Display = (I+std::min(15,N))%5!=3;
			Portals[I].Visible = (I+std::min(15,N))%5!=4;
		}
		QueueRoundMap(List,Art,Entries,Portals,Paths,Settings,[&](FDisplayList& Destination,Simulation::FSprite& Sprite) {
			const FShapeVertex Tag{{static_cast<float>(&Sprite-Items.data()),0,0},{0,0,0,Sprite.Colours[0].A},{}};
			FShapeDrawItem Item;
			Item.Vertices = std::span(&Tag,1);
			CHECK(Destination.Queue(Sprite.DisplayList,0,0,Item));
		});
		const auto Frame = List.FinishFrame();
		std::vector<uint8> Events;
		for (const auto& Entry : Frame.Views()[3].Items)
		{
			const auto& Shape = std::get<FShapeDrawItem>(Entry);
			const auto& V = Shape.Vertices.front();
			if (Shape.Kind == static_cast<uint32>(EShapeKind::TriangleFan))
			{
				Events.push_back(1); Events.push_back(static_cast<uint8>(V.Texel[0]));
				Events.insert(Events.end(),V.Colour.begin(),V.Colour.end());
			}
			else if (Shape.Kind == static_cast<uint32>(EShapeKind::Points))
			{
				Events.insert(Events.end(),{2,static_cast<uint8>(V.Position[0]),V.Colour[3]});
			}
			else { REQUIRE(Shape.Kind == static_cast<uint32>(EShapeKind::Triangles)); Events.push_back(3); }
		}
		Out.U32(static_cast<uint32>(Events.size()));
		for (auto E : Events) { Out.U8(E); }
	}
	CHECK(Out.Digest() == "7d602aaa3ddbd631");
}
