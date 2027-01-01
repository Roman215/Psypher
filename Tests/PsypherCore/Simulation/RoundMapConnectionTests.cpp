#include "Presentation/RoundMapConnections.h"
#include "Support/RefinedStageFiles.h"

using namespace Psypher;
using namespace Psypher::Presentation;

TEST_CASE("Refined round portals pair and refresh both connection endpoints", "[Presentation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America,EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found,Release);
	auto Files = FGameFiles::Open(Found,ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	Tests::FOutcome Corpus;
	int Count = 0, Rounds = 0;
	for (const auto& Path : Tests::EnglishRefinedFiles(Found,".orb"))
	{
		const auto Data = Files->Read(Path);
		REQUIRE(Data);
		const auto Tree = ReadItemTree(*Data,ReleasePlatform(Release));
		REQUIRE(Tree);
		REQUIRE(Tree->Root.Children.size() == 1);
		const auto& Round = Tree->Root.Children.front();
		const FRoundMapConnections Links(Round,Simulation::EMultiplyAdd::Rounded);
		Tests::FOutcome Out;
		for (int Profile = 0; Profile < 4; ++Profile)
		{
			std::vector<FRoundMapStageState> Stages;
			for (std::size_t I = 0; I < Round.Children.size(); ++I)
			{
				Stages.push_back({((I+Profile)&1) != 0,((I+Profile)&2) != 0});
			}
			for (std::size_t I = 0; I < Links.PortalCount(); ++I)
			{
				const auto Peer = Links.Peer(I);
				Out.U32(Peer ? static_cast<uint32>(*Peer) : ~0u);
				const auto Line = Links.Connection(I,Stages);
				Out.U8(Line.has_value());
				if (!Line) { continue; }
				for (const auto& Point : Line->Ends)
				{
					for (float V : Point) { Out.U32(std::bit_cast<uint32>(V)); }
				}
				for (const auto C : Line->Colours)
				{
					for (uint8 V : {C.Red,C.Green,C.Blue,C.Alpha}) { Out.U8(V); }
				}
				Out.U16(static_cast<uint16>(Line->Bends.size()));
				for (const auto& Point : Line->Bends)
				{
					for (float V : Point) { Out.U32(std::bit_cast<uint32>(V)); }
				}
			}
		}
		for (char C : Out.Digest()) { Corpus.U8(C); }
		Count += static_cast<int>(Links.PortalCount());
		++Rounds;
	}
	CHECK(Count == 2498);
	CHECK(Rounds == 40);
	CHECK(Corpus.Digest() == "3f7dba1892fa425e");
}
