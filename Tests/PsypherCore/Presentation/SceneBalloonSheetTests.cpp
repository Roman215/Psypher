#include "Formats/MessageSheet.h"
#include "Games/GameFiles.h"
#include "Presentation/SceneBalloon.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"

#include <set>

using namespace Psypher;
using namespace Psypher::Presentation;

TEST_CASE("Every Refined conversation sheet measures on its release's font in each language", "[Scene][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	const auto Platform = ReleasePlatform(Release);
	for (const auto Language : ReleaseLanguages(Release))
	{
		auto Files = FGameFiles::Open(Found, Language);
		REQUIRE(Files);
		REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
		std::set<std::string> Names;
		for (const auto& Source : Found.Archives)
		{
			if (Source.Role.Set != EArchiveSet::Refined ||
				(Source.Role.Language != ELanguage::English && Source.Role.Language != Language)) { continue; }
			const auto Archive = OpenArchive(Source);
			REQUIRE(Archive);
			for (const auto& Entry : Archive->Entries())
			{
				if (Entry.Path.starts_with("msgsheet/DramaMsg_") && Entry.Path.ends_with(".fms")) { Names.insert(Entry.Path); }
			}
		}
		const auto Bytes = Files->Read("DbReg/DbReg.drg");
		REQUIRE(Bytes);
		const auto Params = ReadRefinedParameters(*Bytes, Platform);
		REQUIRE(Params);
		const auto Style = FSceneBalloonStyle::Read(*Params);
		Simulation::FMersenneTwister Random;
		Tests::FOutcome Out;
		std::size_t Count = 0;
		for (const auto& Name : Names)
		{
			const auto Data = Files->Read(Name);
			REQUIRE(Data);
			const auto Sheet = ReadMessageSheet(*Data, Platform);
			REQUIRE(Sheet);
			for (const char C : Name) { Out.U8(static_cast<uint8>(C)); }
			Out.U8(0);
			Out.U32(static_cast<uint32>(Sheet->Messages.size()));
			for (const auto& Message : Sheet->Messages)
			{
				const auto Widget = OpenSceneBalloon({}, Message, Release, Style, 1, Random, Simulation::EMultiplyAdd::Rounded);
				for (const float V : {Widget.Text.Width, Widget.Text.Height, Widget.Text.RevealEnd})
				{
					Out.U32(Simulation::FloatBits(V));
				}
				++Count;
			}
		}
		CAPTURE(Language);
		CHECK(Names.size() == 72);
		CHECK(Count == 797);
		constexpr std::array Expected{"3c26c0cf4d63132e", "ef096c9224749540", "ff32cf77dcad4c6a",
			"5cf721349578a357", "f5a6e591e23de39f"};
		CHECK(Out.Digest() == Expected[static_cast<std::size_t>(Language)]);
	}
}
