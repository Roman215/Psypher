#include "Formats/ItemTree.h"
#include "Games/GameFiles.h"
#include "Games/RefinedSpriteResource.h"
#include "Presentation/PlayerConversationEntry.h"
#include "Simulation/Math/SingleFloat.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"
#include "Support/VendorConversation.h"

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Simulation;
using namespace Psypher::Tests;

namespace
{
	struct FPlayerCases
	{
		const char* Art;
		std::array<const char*,5> Digests;
	};
	constexpr FPlayerCases Cases[] = {
		{"Gwendlyn", {"1208389856d1774e","26167d046d85c5a3","cbf4417bfea74366","b4c54d326d7fa642","5f9c758100f47c47"}},
		{"Pooka01", {"e0a99cf864a6077f","5f6a793db8b0698a","5f6a793db8b0698a","6314a76787ad31fe","8f6fd97dedb86170"}},
		{"Mercedes", {"7437a1e3db4186bc","72d47c65b028deba","9f5fca7c5d89c040","77283fdf67d24810","259147bbffe4d60e"}},
		{"Oswald", {"4e5feb8788d032b3","1d17c3882fcfa8f1","d5ca43b564487011","9c7ccd9c67a12e58","6747b829d7187f50"}},
		{"Velbet", {"5afcc0fc0f88ba35","819e1acf10a608d0","51bdd311b8642712","1ec8100c7352e6a1","025fdf01c3946bf2"}},
		{"Alice", {"5f64d0528699e0e1","1b17e14dc0dabf55","1b17e14dc0dabf55","5f64d0528699e0e1","3cb9dca38e602751"}},
		{"Gwendlyn_D", {"cc8fee4f70d048a9","a8bd788899e4e704","21950e116fae7813","f2fa4d31a1390752","906155c4ed103797"}},
		{"Pooka01_NoArmsPlayer", {"ab9824b80f20c08d","bb2f4d3fb245505b","bb2f4d3fb245505b","6e49c65750d6ef04","6e0d224af245e429"}},
		{"Velbet_NoArmsPlayer", {"5afcc0fc0f88ba35","819e1acf10a608d0","51bdd311b8642712","1ec8100c7352e6a1","025fdf01c3946bf2"}}};
}

TEST_CASE("Refined players back away and settle into the speaking slot", "[Scene][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Data = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Data);
	const auto Params = ReadRefinedParameters(*Data, ReleasePlatform(Release));
	REQUIRE(Params);
	for (std::size_t I = 0; I < std::size(Cases); ++I)
	{
		FCharacterFields Definition;
		Definition.ObjType = 2;
		Definition.VariType = static_cast<int32>(I);
		FOutcome Map;
		for (bool Skip : {false,true})
		{
			const auto Appearance = FConversationPlayerAppearance::For(Definition, Skip);
			REQUIRE(Appearance);
			const auto& P = Appearance->Poses;
			for (int16 N : {P.Idle,P.Rest,P.Backstep,P.Opening}) { Map.U16(N); }
			for (int16 N : P.Incoming) { Map.U16(N); }
			for (int16 N : P.Settled) { Map.U16(N); }
		}
		constexpr std::array Maps{"d749a3a980a2b363","54dafaa6e595e262","7fb3db2fabf5f0f8","12e4db96c05142e0","ea2bec6907d90332",
			"59376455fd46f9e0","39ed38a380788066","e21b334a60657507","ea2bec6907d90332"};
		CHECK(Map.Digest() == Maps[I]);
		auto Art = Files->Read(std::string("Character/REHD_") + Cases[I].Art + ".mbs");
		REQUIRE(Art);
		auto Set = ReadFmbs(*Art);
		REQUIRE(Set);
		for (int C = 0; C < 5; ++C)
		{
			CAPTURE(Cases[I].Art,C);
			FVendorStage::FActor Actor;
			FSprite Body;
			Body.Set = &*Set;
			Body.Flags = SpriteFlags::Playing;
			Actor.Sprite = &Body;
			Actor.PlayerAnimations = true;
			Actor.CurrentAction = 91;
			Actor.Facing = C == 1 || C == 4 ? -1.f : 1.f;
			Actor.Motion.Velocity = {3.75f,-2};
			std::vector<FConversationTarget> Targets{{2,91,184,20}, {}, {3,91,320,15}};
			if (C == 1 || C == 4) { Targets.push_back({3,96,C == 1 ? -112.f : -195.f,62}); }
			if (C == 2) { Targets.clear(); }
			constexpr int8 Slots[]{1,2,-1,4,3};
			const auto Appearance = FConversationPlayerAppearance::For(Definition, C == 3);
			REQUIRE(Appearance);
			const FPlayerConversationInput Input{Targets,Appearance->Character,Slots[C],C == 3};
			FPlayerConversationEntry Entry;
			FTaskSequence Sequence;
			FOutcome Out;
			for (int Tick = 0; Tick < 360 && Actor.CurrentAction == 91; ++Tick)
			{
				Sequence.Update([&](ESequencePhase Phase) {
					if (Phase == ESequencePhase::Step) { Entry.Step(Sequence,Actor,Input,Appearance->Poses,*Params); }
					return true;
				});
				Out.U16(Actor.CurrentAction);
				Out.U16(Sequence.Steps()[1]);
				Out.U16(Body.Animation);
				for (float V : {Body.Time,Actor.Motion.Velocity[0],Entry.SpeedLimit,Actor.Motion.Position[0]})
				{
					Out.U32(FloatBits(V));
				}
				Out.U8(Actor.EffectPreparations);
				Actor.Motion.Position[0] += Actor.Motion.Velocity[0];
				Body.Step(&Actor.BodyEvents);
			}
			const bool Waiting = Appearance->Character == EConversationPlayer::Alice && (C == 0 || C == 3 || C == 4);
			CHECK(Actor.CurrentAction == (Waiting ? 91 : 90));
			if (Waiting) { CHECK(Sequence.Steps()[1] == 1); }
			CHECK(Out.Digest() == Cases[I].Digests[C]);
		}
	}
}

TEST_CASE("The map stage selects the player's alternate conversation appearance", "[Scene][PlayerEffects]")
{
	constexpr int32 Alternate[] = {6,7,2,3,8,5};
	for (int32 Hero = -1; Hero <= 6; ++Hero)
	{
		for (uint16 Flag : std::array<uint16,4>{0,1,2,65535})
		{
			const auto Profile = FConversationPlayerAppearance::ForStage(static_cast<EConversationPlayer>(Hero), Flag, false);
			if (Hero < 0 || Hero > 5) { CHECK_FALSE(Profile); continue; }
			REQUIRE(Profile);
			CHECK(static_cast<int32>(Profile->Character) == Hero);
			CHECK(Profile->Variant == (Flag ? Alternate[Hero] : Hero));
		}
	}
}

TEST_CASE("The last eligible NPC sets conversation spacing at the thirty-unit cutoff", "[Scene]")
{
	FRefinedParameters Params;
	Params.Values.resize(FRefinedParameters::Count);
	Params.Values[6598] = 40;
	Params.Values[6599] = 60;
	for (const auto Rule : {EMultiplyAdd::Rounded, EMultiplyAdd::Fused})
	{
		FOutcome Out;
		for (int I = 0; I < 64; ++I)
		{
			constexpr float Directions[]{-1,0,1,0.875f};
			float X = (I-32)*1.375f, Facing = Directions[I%4];
			const float Range = (I-7)*1.11328125f;
			std::vector<FConversationTarget> Targets{{},{2,96,500,200},{2,91,83.3125f+I,Range},{3,91,-100,16}};
			if (I%3 == 0) { Targets.push_back({3,96,-193.25f+I,Range}); }
			if (I < 4)
			{
				X = 0; Facing = 1;
				Targets = {{2,91,66.f+(I-1)*0.0009765625f,0}};
				if (I == 3) { Targets = {{},{2,96,300,0}}; }
			}
			else if (I == 4) { X = 0; Facing = 1; Targets = {{2,91,0,64.41962432861328f}}; }
			const float Distance = ConversationBackstepDistance(Targets,X,Facing,Params,Rule);
			if (I == 0 || I == 3) { CHECK(Distance == 0); }
			if (I == 1) { CHECK(Distance == 30); }
			Out.U32(FloatBits(Distance));
		}
		CHECK(Out.Digest() == (Rule == EMultiplyAdd::Rounded ? "f79a6ca89bf6116d" : "cf7f1da986657e6e"));
	}
}
