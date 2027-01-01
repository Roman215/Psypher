#include "Foundation/Sha1.h"
#include "Simulation/Classic/ClassicFoe.h"
#include "Support/ClassicCameraCases.h"
#include "Support/ClassicEncounter.h"
#include "Support/ClassicQuietFight.h"
#include "Support/Environment.h"
#include "Support/GameFiles.h"

using namespace Psypher;
using namespace Psypher::Simulation;
using Tests::FEncounter;

namespace
{
	/** A fight that is seen. */
	struct FSeenFight final : Tests::FQuietFight
	{
		FSeenFight(FEncounter& Encounter, bool bInAtHome, bool bInDoorsOpen) : bAtHome(bInAtHome), bDoorsOpen(bInDoorsOpen) { Encounter.World.Fight = this; }

		bool IsAtHome() const override { return bAtHome; }
		bool AreDoorsOpen() const override { return bDoorsOpen; }

		bool bAtHome, bDoorsOpen;
	};

	std::string Seen(const FEncounter& Encounter)
	{
		char Text[128];
		const FClassicCamera& Camera = *Encounter.Camera;
		std::snprintf(Text, sizeof(Text), "x=%.9g y=%.9g zoom=%.9g seen=%.9g,%.9g", Camera.Place[0], Camera.Place[1], Camera.Zoom, Encounter.World.View[0], Encounter.World.View[1]);
		return Text;
	}

	void MakeBoss(const FEncounter& Encounter) { static_cast<FClassicFoe*>(Encounter.Who(1))->bBoss = true; }
}

TEST_CASE("Classic's camera in a battle told step by step", "[.][ClassicCameraTrace][GameData]")
{
	const auto Asked = [](const char* Name, const char* Else) { return std::istringstream(Tests::EnvironmentValue(Name).value_or(Else)); };
	const std::string Script = Asked("PSYPHER_CLASSIC_SCRIPT", "").str();
	if (Script.empty()) { Tests::SkipTest("no script in PSYPHER_CLASSIC_SCRIPT"); }
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	std::array<int32, 2> Levels{};
	std::array<int32, 4> Foe{};
	int32 Area = 0, Place = 0, Boss = 0;
	float Apart = 0.0f;
	Asked("PSYPHER_CLASSIC_LEVELS", "0 0") >> Levels[0] >> Levels[1];
	Asked("PSYPHER_CLASSIC_FOE", "30 0 0 0") >> Foe[0] >> Foe[1] >> Foe[2] >> Foe[3];
	Asked("PSYPHER_CLASSIC_SEEN", "1 0 0") >> Area >> Place >> Boss;
	Asked("PSYPHER_CLASSIC_APART", "200") >> Apart;
	FEncounter Encounter(Arts.Find(), "", {static_cast<uint16>(Foe[0]), static_cast<uint16>(Foe[2]), static_cast<uint16>(Foe[3])}, Foe[1], Apart, Levels,
		Asked("PSYPHER_CLASSIC_WHO", "").str(), Area);
	const FSeenFight Fight(Encounter, (Place & 8) != 0, (Place & 0x20) != 0);
	if (Boss != 0) { MakeBoss(Encounter); }
	Encounter.AilsComing(Asked("PSYPHER_CLASSIC_AILS", "").str());
	Encounter.Play(Script, [&Encounter](int32) { std::printf("%s # %s\n", Seen(Encounter).c_str(), Encounter.Line().c_str()); });
}

TEST_CASE("The Classic view goes with her, looks to the foes and shows them as near as the area lets it, in every step as the original's",
	"[Simulation][ClassicFoes][ClassicCamera][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	for (const Tests::FClassicCameraCase& Case : Tests::ClassicCameraCases)
	{
		INFO(Case.Name);
		FEncounter Encounter(Arts.Find(), "", Case.Kinds, Case.Variant, Case.Apart, Case.Levels, Case.Who, Case.Area);
		const FSeenFight Fight(Encounter, Case.bAtHome, Case.bDoorsOpen);
		if (Case.bBoss) { MakeBoss(Encounter); }
		Encounter.AilsComing(std::string(Case.Ails));
		std::string Told;
		Encounter.Play(std::string(Case.Script), [&](int32) { Told += Seen(Encounter) + '\n'; });
		CHECK(FSha1::ToHex(FSha1::Hash({reinterpret_cast<const uint8*>(Told.data()), Told.size()})).substr(0, 16) == Case.Digest);
	}
}
