#include "Presentation/RoundMapPaths.h"
#include "Presentation/DisplayList.h"
#include "Support/RefinedStageFiles.h"

using namespace Psypher;
using namespace Psypher::Presentation;
using Simulation::EMultiplyAdd;

namespace
{
	void Record(Tests::FOutcome& Out, const FShapeVertex& V)
	{
		for (float Value : V.Position) { Out.U32(std::bit_cast<uint32>(Value)); }
		for (auto Channel : V.Colour) { Out.U8(Channel); }
	}
}

TEST_CASE("Round path triangles follow bends, endpoint colours and the map palette", "[Presentation]")
{
	const auto Rule = GENERATE(EMultiplyAdd::Rounded,EMultiplyAdd::Fused);
	Tests::FOutcome Out;
	for (int N = 0; N < 96; ++N)
	{
		std::array<std::array<float,2>,6> Points{{{13.25f,-37.5f},{90.5f,9},{60,-41.75f},{0,12},{-64,135},{15.25f,27}}};
		const int Last = 1+N%5;
		if (N%7 == 1) { Points[1] = Points[0]; }
		if (N%7 == 2) { Points[Last] = Points[0]; }
		if (N%7 == 3 && Last >= 2) { Points[2] = Points[0]; }
		const auto C = [N](int I) { return static_cast<uint8>(N*17+I*37); };
		FRoundMapConnection Path{{Points[0],Points[Last]},{{{C(0),C(1),C(2),C(3)},{C(4),C(5),C(6),C(7)}}},
			std::span(Points).subspan(1,Last-1)};
		std::vector<FShapeVertex> Vertices;
		AppendRoundMapPath(Vertices,Path,N%8,Rule);
		REQUIRE(Vertices.size() == static_cast<std::size_t>(Last)*18);
		for (const auto& V : Vertices) { Record(Out,V); }
	}
	CHECK(Out.Digest() == (Rule == EMultiplyAdd::Fused ? "681168e1fa5c406b" : "31732e917ac36855"));
	Tests::FOutcome Short;
	for (int N = 0; N < 8; ++N)
	{
		const float Step = std::array{0.f,0x1p-24f,0x1p-23f,0x1p-22f}[N%4];
		const std::array<std::array<float,2>,2> Bends{{{Step,-Step},{10.f,0.f}}};
		const FRoundMapConnection Path{{{{0,0},{Step,N%2 ? -Step : Step}}},{{{0,0,0,0},{255,255,255,255}}},Bends};
		std::vector<FShapeVertex> V;
		AppendRoundMapPath(V,Path,N%8,Rule);
		for (const auto& Vertex : V) { Record(Short,Vertex); }
	}
	CHECK(Short.Digest() == (Rule == EMultiplyAdd::Fused ? "8050e0a4040f0577" : "012c83b94b317158"));
}

TEST_CASE("Round maps build ordered path ranges, triangles and base opacity from the game files", "[Presentation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America,EReleaseId::PlayStation4Europe);
	const auto Rule = GENERATE(EMultiplyAdd::Rounded,EMultiplyAdd::Fused);
	PSYPHER_REQUIRE_RELEASE(Found,Release);
	auto Files = FGameFiles::Open(Found,ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	Tests::FOutcome Corpus;
	std::size_t Paths = 0, Vertices = 0;
	for (const auto& Name : Tests::EnglishRefinedFiles(Found,".orb"))
	{
		const auto Data = Files->Read(Name);
		REQUIRE(Data);
		const auto Tree = ReadItemTree(*Data,ReleasePlatform(Release));
		REQUIRE(Tree);
		const auto& Round = Tree->Root.Children.at(0);
		const FRoundMapConnections Links(Round,Rule);
		FRoundMapVisibility Visibility;
		for (std::size_t I = 0; I < Round.Children.size(); ++I)
		{
			Visibility.Stages.push_back({(I&1)!=0,(I&2)!=0});
		}
		auto Mesh = Links.BuildPaths(Visibility);
		Tests::FOutcome Out;
		for (const auto Range : Mesh.Ranges)
		{
			Out.U32(static_cast<uint32>(Range.Portal));
			Out.U32(static_cast<uint32>(Range.First));
			Out.U32(static_cast<uint32>(Range.Count));
		}
		REQUIRE(Mesh.BaseAlpha.size() == Mesh.Vertices.size());
		for (std::size_t I = 0; I < Mesh.Vertices.size(); ++I)
		{
			Record(Out,Mesh.Vertices[I]);
			Out.U32(std::bit_cast<uint32>(Mesh.BaseAlpha[I]));
		}
		Paths += Mesh.Ranges.size();
		Vertices += Mesh.Vertices.size();
		for (char C : Out.Digest()) { Corpus.U8(C); }
		std::vector<bool> BoundMarks;
		for (const auto& Range : Mesh.Ranges) { BoundMarks.push_back(Range.BothStagesMarked); }
		for (auto& Stage : Visibility.Stages) { Stage = {true,true}; }
		REQUIRE(Mesh.Refresh(Visibility));
		REQUIRE(Mesh.Ranges.size() == BoundMarks.size());
		for (std::size_t I = 0; I < BoundMarks.size(); ++I) { CHECK(Mesh.Ranges[I].BothStagesMarked == BoundMarks[I]); }
	}
	CHECK(Paths == 940);
	CHECK(Vertices == 27162);
	CHECK(Corpus.Digest() == (Rule == EMultiplyAdd::Fused ? "c01d73022ea078bc" : "a2a9fe351184a3ea"));
}

TEST_CASE("Round path submission fades from base alpha and blinks unmarked connections", "[Presentation]")
{
	FRoundMapPaths Mesh;
	for (int I = 0; I < 54; ++I)
	{
		Mesh.Vertices.push_back({{static_cast<float>(I),0,0},{},{}});
		Mesh.BaseAlpha.push_back((I*29%256)/255.f);
	}
	Mesh.Ranges = {{0,0,18,true},{1,18,18,false},{2,36,18,true}};
	FDisplayList List;
	Tests::FOutcome Out;
	constexpr std::array Ticks{0u,19u,20u,39u,40u,59u,60u,79u};
	for (int I = 0; I < 8; ++I)
	{
		FRoundMapPathSettings Settings{3,Ticks[I],static_cast<uint8>(255-23*I),I%2 != 0,I==6 ? 0 : -1};
		if (I == 3) { Settings.Mask.emplace().Width = 0.75f; }
		Mesh.Queue(List,Settings);
		const auto Frame = List.FinishFrame();
		for (const auto& V : Mesh.Vertices) { Out.U8(V.Colour[3]); }
		const auto& Items = Frame.Views()[3].Items;
		Out.U32(static_cast<uint32>(Items.size()));
		for (const auto& Entry : Items)
		{
			const auto& Item = std::get<FShapeDrawItem>(Entry);
			REQUIRE_FALSE(Item.Vertices.empty());
			Out.U32(static_cast<uint32>(Item.Vertices.front().Position[0]));
			Out.U32(static_cast<uint32>(Item.Vertices.size()));
			Out.U32(Item.Kind); Out.U32(Item.Flags); Out.U32(0);
			CHECK_FALSE(Item.Texture);
			CHECK(Item.Blend == 0);
			CHECK(Item.Mask.has_value() == Settings.Mask.has_value());
			if (Item.Mask) { CHECK(Item.Mask->Width == 0.75f); }
		}
	}
	CHECK(Out.Digest() == "e85d933961ff0c82");
}
