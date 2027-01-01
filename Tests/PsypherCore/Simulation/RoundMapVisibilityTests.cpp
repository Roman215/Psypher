#include "Presentation/RoundMapConnections.h"
#include "Simulation/StageLayers.h"
#include "Simulation/PlayerInventory.h"
#include "Formats/RefinedParameters.h"
#include "Support/RefinedStageFiles.h"

using namespace Psypher;
using namespace Psypher::Presentation;

TEST_CASE("Round maps discover stages and portals through saved visits and grades", "[Presentation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America,EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found,Release);
	auto Files = FGameFiles::Open(Found,ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	Tests::FOutcome Corpus;
	int Maps = 0, Portals = 0;
	for (const auto& Path : Tests::EnglishRefinedFiles(Found,".orb"))
	{
		const auto Data = Files->Read(Path);
		REQUIRE(Data);
		const auto Tree = ReadItemTree(*Data,ReleasePlatform(Release));
		REQUIRE(Tree);
		const auto& Round = Tree->Root.Children.at(0);
		const FRoundMapConnections Links(Round,Simulation::EMultiplyAdd::Rounded);
		Maps += static_cast<int>(Round.Children.size());
		Portals += static_cast<int>(Links.PortalCount());
		Tests::FOutcome Out;
		for (int N = 0; N < 8; ++N)
		{
			const auto Chapter = std::array{1,1,2,8,9,10,11,12}[N];
			const int Player = N%5;
			FStageProgress Progress;
			FStageGrades Grades;
			FPlayerInventory Inventory;
			FInventoryProgress Awards;
			const FPickupContext Context{Chapter};
			if (N == 3) { REQUIRE(Inventory.Receive({615},Awards,Context,{})); }
			int Battle = 0;
			for (std::size_t I = 0; I < Round.Children.size(); ++I)
			{
				const auto& Stage = std::get<FMapStageFields>(Round.Children[I].Fields);
				for (const auto& Flag : Stage.StateFlags)
				{
					if (!Flag.KeyItem) { continue; }
					const auto Target = static_cast<uint32>((Flag.KeyItem+N)%4);
					for (auto Count = Inventory.CountItem(Flag.KeyItem); Count < Target; ++Count)
					{
						REQUIRE(Inventory.Receive({Flag.KeyItem},Awards,Context,{}));
					}
				}
				if (N%3 == 2)
				{
					for (const auto& Flag : Stage.StateFlags)
					{
						if (Flag.StateFlagIndex != 0xffff) { Progress.Flags.set(Flag.StateFlagIndex); }
					}
				}
				if (N && (I+N)%3) { Progress.VisitStage(Player,Chapter,I); }
				if (Stage.LoopStage || Stage.StageBattle == 2)
				{
					if (N && (I+N)%4) { Grades.Improve(Player,Chapter,Battle,2); }
					++Battle;
				}
			}
			const auto State = Links.Visibility(Progress,Grades,Player,Chapter,N == 5 ? 5 : Player,Awards);
			for (auto Stage : State.Stages) { Out.U8(Stage.Visible); Out.U8(Stage.Marked); }
			for (bool PortalVisible : State.Portals) { Out.U8(PortalVisible); }
			std::size_t P = 0;
			for (std::size_t I = 0; I < Round.Children.size(); ++I)
			{
				for (const auto& Child : Round.Children[I].Children)
				{
					const auto Marker = Links.Marker(P,State,Progress,Inventory);
					REQUIRE(Marker);
					CHECK(Marker->Visible == (State.Portals[P] && State.Stages[I].Visible));
					CHECK(Marker->StartPortal == std::get<FMapPortalFields>(Child.Fields).StageStartPortal);
					if (!std::get<FMapPortalFields>(Child.Fields).KeyLabel.empty())
					{
						Out.U32(Marker->BaseIcon); Out.U32(Marker->OverlayIcon);
						Out.U8(Marker->Visible); Out.U8(Marker->StartPortal); Out.U8(Marker->Highlight);
					}
					++P;
				}
			}
			for (std::size_t Bit = 0; Bit < 4096; Bit += 8)
			{
				uint8 Byte = 0;
				for (int J = 0; J < 8; ++J)
				{
					const auto K = Bit+J;
					const bool Set = K < 512 ? Progress.PrefixFlags[K] : Progress.Flags[K-512];
					if (Set) { Byte |= static_cast<uint8>(1u << J); }
				}
				Out.U8(Byte);
			}
		}
		for (char C : Out.Digest()) { Corpus.U8(C); }
	}
	CHECK(Maps == 967);
	CHECK(Portals == 2498);
	CHECK(Corpus.Digest() == "b22ce468204cd00a");
}
