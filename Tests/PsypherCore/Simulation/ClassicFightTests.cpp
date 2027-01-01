#include "Foundation/Sha1.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Support/ClassicFightCases.h"
#include "Support/ClassicPlay.h"
#include "Support/Environment.h"
#include "Support/GameFiles.h"

using namespace Psypher;
using namespace Psypher::Simulation;

namespace
{
	/** Two of Classic's Gwendolyn on the flat ground, the second of the foes' side and led by a pad of her own. */
	struct FTwo
	{
		FClassicWorld World;
		FClassicFlags Flags;
		std::array<FClassicPad, 2> Pads;
		std::array<FClassicPlayer*, 2> Both{};
		struct FAilsComing { int32 Step = 0; int32 Who = 0; int32 Which = 0; int32 Degree = 0; };
		std::vector<FAilsComing> Coming;

		FTwo(std::function<FClassicArt(const FClassicArtFiles&)> FindArt, float Apart, std::array<int32, 2> Levels)
		{
			Tests::PlayOnFlatGround(World, std::move(FindArt));
			for (std::size_t Which = 0; Which < Both.size(); ++Which)
			{
				Both[Which] = &Tests::AddPlayer(World, Pads[Which], Flags);
				Both[Which]->Place = {5000.0f + Apart * static_cast<float>(Which), 1000.0f};
			}
			World.Played = Both[0];
			Both[1]->SetTeam(EClassicTeam::Foe);
			for (FClassicPlayer* Each : Both) { Each->SetLevels(Levels[0], Levels[1]); }
		}

		void Step(const std::array<FPadState, 2>& Held)
		{
			for (std::size_t Which = 0; Which < Pads.size(); ++Which)
			{
				Pads[Which].TakeButtons(Flags);
				Pads[Which].Advance(Held[Which], true);
			}
			World.Step(false);
			World.Settle(false);
			World.Show(false);
		}

		std::string Line() const
		{
			std::string Told;
			for (const FClassicPlayer* Each : Both)
			{
				uint32 Ails = 0;
				for (uint32 Which = 0; Which < 7; ++Which) { Ails |= static_cast<uint32>(Each->Ailment(static_cast<EClassicAilment>(Which))) << Which * 2; }
				char Text[96];
				std::snprintf(Text, sizeof(Text), " life=%d calm=%d shock=%d unrest=%d ails=%x", Each->Life(), Each->CalmFor(), Each->ShockBorne(),
					Each->Restless(), Ails);
				Told += (Told.empty() ? "" : " | ") + Tests::TellPlayer(*Each) + Text;
			}
			return Told;
		}

		/** "30:1:0:2 ...": what comes to ail whom before which step: at 30 the second is poisoned in the second degree. */
		void AilsComing(const std::string& Text)
		{
			std::istringstream Each(Text);
			for (FAilsComing Next; Each >> Next.Step;)
			{
				for (int32* Part : {&Next.Who, &Next.Which, &Next.Degree})
				{
					char Colon = 0;
					Each >> Colon >> *Part;
				}
				Coming.push_back(Next);
			}
		}

		/** Both scripts played, the shorter holding nothing to the other's end, and what Tell does with each step. */
		template <typename FTell>
		void Play(const std::string& First, const std::string& Second, FTell&& Tell)
		{
			const std::array<std::vector<FPadState>, 2> Scripts = {Tests::Script(First), Tests::Script(Second)};
			for (std::size_t Index = 0; Index < std::max(Scripts[0].size(), Scripts[1].size()); ++Index)
			{
				std::array<FPadState, 2> Held;
				for (std::size_t Which = 0; Which < Held.size(); ++Which)
				{
					if (Index < Scripts[Which].size()) { Held[Which] = Scripts[Which][Index]; }
				}
				for (const FAilsComing& Each : Coming)
				{
					if (Each.Step == static_cast<int32>(Index)) { Both[static_cast<std::size_t>(Each.Who)]->SetAilment(static_cast<EClassicAilment>(Each.Which), Each.Degree); }
				}
				Step(Held);
				Tell(Index);
			}
		}
	};
}

TEST_CASE("A fight of two of Classic's Gwendolyn told step by step", "[.][ClassicFightTrace][GameData]")
{
	const auto Asked = [](const char* Name, const char* Else) { return Tests::EnvironmentValue(Name).value_or(Else); };
	const std::string First = Asked("PSYPHER_CLASSIC_SCRIPT", "");
	if (First.empty()) { Tests::SkipTest("no script in PSYPHER_CLASSIC_SCRIPT"); }
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	std::array<int32, 2> Levels{};
	std::istringstream(Asked("PSYPHER_CLASSIC_LEVELS", "0 0")) >> Levels[0] >> Levels[1];
	FTwo Two(Arts.Find(), std::stof(Asked("PSYPHER_CLASSIC_APART", "120")), Levels);
	Tests::SetWords(Two.Flags, Asked("PSYPHER_CLASSIC_WORDS", ""));
	Two.AilsComing(Asked("PSYPHER_CLASSIC_AILS", ""));
	Two.Play(First, Asked("PSYPHER_CLASSIC_FOE", ""), [&Two](std::size_t Index) { std::printf("%zu %s\n", Index, Two.Line().c_str()); });
}

TEST_CASE("Two of Classic's Gwendolyn strike, stagger, fall and ail in every step as the original's", "[Simulation][ClassicFight][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	for (const Tests::FClassicFightCase& Case : Tests::ClassicFightCases)
	{
		INFO(Case.Name);
		FTwo Two(Arts.Find(), Case.Apart, Case.Levels);
		Tests::SetWords(Two.Flags, std::string(Case.Words));
		Two.AilsComing(std::string(Case.Ails));
		std::string Told;
		Two.Play(std::string(Case.First), std::string(Case.Second), [&](std::size_t) { Told += Two.Line() + '\n'; });
		CHECK(FSha1::ToHex(FSha1::Hash({reinterpret_cast<const uint8*>(Told.data()), Told.size()})).substr(0, 16) == Case.Digest);
	}
}
