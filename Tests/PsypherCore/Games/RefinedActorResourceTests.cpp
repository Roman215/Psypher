#include "Formats/ItemTree.h"
#include "Games/GameFiles.h"
#include "Games/RefinedSpriteResource.h"
#include "Support/GameFiles.h"

#include <limits>

using namespace Psypher;

TEST_CASE("A stage character selects its own appearance and timeline, including shared animations", "[Games][SpriteSounds]")
{
	FCharacterFields Chara;
	Chara.ObjType = 78;
	for (int I = 0; I < 3; ++I)
	{
		Chara.VariType = I;
		auto* Assets = RefinedActorAssets(Chara);
		REQUIRE(Assets);
		CHECK(Assets->Animation == "character/REHD_Steelarmor.mbs");
		CHECK(Assets->SoundTimeline == "OTM/Steelarmor0" + std::to_string(2-I) + ".otm");
	}
	Chara.VariType = 3;
	CHECK_FALSE(RefinedActorAssets(Chara));
	Chara.ObjType = std::numeric_limits<int32>::min();
	CHECK_FALSE(RefinedActorAssets(Chara));
	Chara.ObjType = 36;
	Chara.VariType = 0;
	Chara.Npc = true;
	Chara.CharaIndex = 844;
	const auto* Vendor = RefinedActorAssets(Chara);
	REQUIRE(Vendor);
	CHECK(Vendor->Animation == "character/REHD_Ghost_Vender.mbs");
	CHECK(Vendor->Picture == "character/HD_Ghost_Vender.ftx");
	Chara.VariType = -1;
	CHECK_FALSE(RefinedActorAssets(Chara));
}

TEST_CASE("Refined actors bind a registered sound variant or discover the sprite's companion", "[Games][SpriteSounds][GameData]")
{
	const auto Id = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Release, Id);
	auto Files = FGameFiles::Open(Release, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	FCharacterFields Chara;
	for (const bool Npc : {false,true})
	{
		Chara.Npc = Npc;
		Chara.ObjType = Npc ? 26 : 78;
		Chara.VariType = Npc ? 0 : 2;
		const auto Resource = LoadRefinedActorSprite(*Files, Chara);
		REQUIRE(Resource);
		REQUIRE(Resource->Sounds);
		const auto Bytes = Files->Read(Npc ? "OTM/Psypher_NPC.otm" : "OTM/Steelarmor00.otm");
		REQUIRE(Bytes);
		const auto Expected = ReadSoundTimeline(*Bytes);
		REQUIRE(Expected);
		CHECK(*Resource->Sounds == *Expected);
	}
	const auto Silent = LoadRefinedSprite(*Files, "Character/REHD_Gwendlyn_Common.mbs");
	REQUIRE(Silent);
	CHECK_FALSE(Silent->Sounds);
	CHECK_FALSE(LoadRefinedSprite(*Files, "Character/REHD_Gwendlyn.mbs", "OTM/missing.otm"));
	CHECK_FALSE(LoadRefinedSprite(*Files, "Character/missing.mbs"));
}
