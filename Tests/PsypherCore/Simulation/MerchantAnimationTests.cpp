#include "Formats/ItemTree.h"
#include "Games/RefinedSpriteResource.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/MerchantAnimations.h"
#include "Simulation/NpcSpeechAnimations.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Simulation;
using namespace Psypher::Tests;

TEST_CASE("Refined merchant animation selection follows the player across every mapped request", "[Merchant]")
{
	FOutcome Out;
	for (const auto Appearance : {EMerchantAppearance::Merchant, EMerchantAppearance::Ghost, EMerchantAppearance::Goblin,
		EMerchantAppearance::Town, EMerchantAppearance::Pooka, EMerchantAppearance::PookaSecond})
	{
		for (bool Cornelius : {false,true})
		{
			for (int Number = 0; Number < 246; ++Number) { Out.U32(MerchantAnimationNumber(Appearance, Number, Cornelius)); }
			CHECK(MerchantAnimationNumber(Appearance, 9999, Cornelius) == 9999);
			CHECK(MerchantAnimationNumber(Appearance, 10000, Cornelius) == -1);
		}
	}
	CHECK(Out.Digest() == "8eea953361fdc80d");
}

TEST_CASE("Ordinary NPCs select body and mouth poses from their stage appearance", "[Npc]")
{
	FCharacterFields Chara;
	FOutcome Out;
	int Count = 0;
	for (int Type = 2; Type <= 33; ++Type)
	{
		Chara.ObjType = Type;
		Chara.Npc = true;
		for (Chara.VariType = 0; RefinedActorAssets(Chara); ++Chara.VariType)
		{
			const auto* Poses = FNpcSpeechAnimations::For(Chara);
			REQUIRE(Poses);
			++Count;
			Out.U32(Type);
			Out.U32(Chara.VariType);
			Out.U32(static_cast<uint32>(Poses->TalkMode()));
			for (float Rate : {Poses->WalkGain(), Poses->BrakingFactor(), Poses->WalkSpeed()}) { Out.U32(FloatBits(Rate)); }
			for (bool Cornelius : {false, true})
			{
				for (float Facing : {-1.f, 0.f, 1.f})
				{
					for (int Request = 191; Request <= 229; ++Request) { Out.U32(Poses->Resolve(Request, Facing, Cornelius)); }
					for (int Request : {-32768, -1, 0, 91, 245, 9999, 10000, 20000})
					{
						Out.U32(Poses->Resolve(Request, Facing, Cornelius));
					}
				}
			}
		}
		CHECK_FALSE(FNpcSpeechAnimations::For(Chara));
		Chara.Npc = false;
		Chara.VariType = 0;
		CHECK_FALSE(FNpcSpeechAnimations::For(Chara));
	}
	CHECK(Count == 44);
	CHECK(Out.Digest() == "8800bbcd12bd5315");
}
