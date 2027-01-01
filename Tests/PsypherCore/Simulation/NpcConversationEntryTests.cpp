#include "Formats/ItemTree.h"
#include "Formats/RefinedParameters.h"
#include "Games/GameFiles.h"
#include "Games/RefinedSpriteResource.h"
#include "Presentation/NpcConversationEntry.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/RefinedSpriteEvents.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"
#include "Support/VendorConversation.h"

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Simulation;
using namespace Psypher::Tests;

namespace
{
	class FStage final : public INpcConversationEntryStage
	{
	public:
		void BindPlayer(int8 Slot) override { CHECK(Slot == 1); }
		void FrameSpeaker() override { ++Frames; }
		void StartPage(float) override { ++Starts; }
		uint8 Frames = 0, Starts = 0;
	};

	struct FCase { int8 Initial, Requested; int32 Pose; float Facing; int Ready, Hold; uint16 Phase; };
	constexpr FCase Cases[] = {{0,2,192,1,2,9,0}, {0,0,192,-1,8,19,0}, {1,2,193,-1,11,4,0},
		{2,2,198,-1,0,12,4}, {2,1,198,-1,0,3,4}, {1,-1,197,-1,0,7,6}};
	constexpr const char* Digests[][6] = {
		{"e6997072ae27b04e","66ef9fce864846e6","f9d5810b63b0ba2e","28f820230eb07cbd","a7cfd49398b2bb68","b84418c729694f1e"},
		{"081df0d55f0f9df6","dc2a5f9581e3e751","41d2a69a3c32aca5","e7ebb1a83fe409d9","898e445e934319e8","8d455b4ab774bbf8"},
		{"ca7b1cc9b98dcd2f","fb609a4373fcad02","a614fe1d755616c9","01efdee2bac9c8fa","fbecceaf046b2cb8","5f3276a8c067b380"}};
}

TEST_CASE("NPCs face the player and enter the requested conversation pose before starting the page", "[Scene][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	constexpr int32 Types[] = {2,4,12};
	for (std::size_t I = 0; I < std::size(Types); ++I)
	{
		FCharacterFields Def;
		Def.Npc = true;
		Def.ObjType = Types[I];
		Def.VariType = Types[I] == 12 ? 1 : 0;
		auto Art = LoadRefinedActorSprite(*Files, Def);
		REQUIRE(Art);
		const auto* Poses = FNpcSpeechAnimations::For(Def);
		REQUIRE(Poses);
		// Both original player profiles produce these same maps at negative, zero and positive facing.
		FOutcome Map;
		for (int Profile = 0; Profile < 2; ++Profile)
		{
			for (float Facing : {-1.f, 0.f, 1.f})
			{
				for (int N = 192; N < 224; ++N) { Map.U32(Poses->Resolve(N, Facing)); }
				for (int N : {-1,191,224,9999,10000}) { Map.U32(Poses->Resolve(N, Facing)); }
			}
		}
		constexpr std::array Maps{"11c5c9af95b7b3ea", "d46623f08ec48f1b", "c3f0d9ff969d902f"};
		CHECK(Map.Digest() == Maps[I]);
		for (std::size_t J = 0; J < std::size(Cases); ++J)
		{
			const auto& C = Cases[J];
			CAPTURE(I,J);
			FScenePage Page;
			Page.Tracks.resize(2);
			Page.Tracks[0].Actor = "speaker"; Page.Tracks[0].Slot = C.Requested;
			Page.Tracks[1].Actor = "player"; Page.Tracks[1].Slot = 1;
			FNpcConversationEntry Entry(Page, "speaker");
			Entry.ActiveSlot = C.Initial;
			FVendorStage Cast;
			auto& Npc = Cast.Cast[1];
			FSprite Body;
			Body.Set = &*Art;
			Body.Flags = SpriteFlags::Playing;
			Npc.Sprite = &Body;
			Npc.SpeechAnimations = Poses;
			Npc.Motion.Velocity = {3.75f,-2.25f};
			Npc.CurrentAction = 91;
			Npc.PlayAnimation(C.Pose, 0, ESceneAnimationMethod::Set);
			FTaskSequence Sequence;
			Sequence.SetStep(1, C.Phase);
			FStage Stage;
			FOutcome Out;
			for (int Tick = 0; Tick < 360 && !Stage.Starts; ++Tick)
			{
				Sequence.Update([&](ESequencePhase Phase) {
					if (Phase == ESequencePhase::Step)
					{
						Entry.Step(Sequence, Npc, *Poses, {C.Facing,0.5f,static_cast<uint16>(Tick >= C.Ready ? 90 : 7),
							Def.ObjType,Tick >= C.Hold}, Stage);
					}
					return true;
				});
				Out.U16(Sequence.Steps()[1]);
				Out.U16(Npc.CurrentAction);
				Out.U8(static_cast<uint8>(Entry.ActiveSlot));
				Out.U8(static_cast<uint8>(C.Requested));
				Out.U8(Entry.TurnPending);
				Out.U8((Body.Flags & SpriteFlags::MirrorX) != 0);
				Out.U16(Body.Animation);
				Out.U32(FloatBits(Npc.Facing));
				for (float V : Npc.Motion.Velocity) { Out.U32(FloatBits(V)); }
				Out.U32(FloatBits(Entry.Direction));
				Out.U8(Stage.Frames);
				Out.U8(Stage.Starts);
				Body.Step(&Npc.BodyEvents);
			}
			CHECK(Stage.Starts == 1);
			CHECK(Out.Digest() == Digests[I][J]);
		}
	}
}

TEST_CASE("Every round-bound ordinary speaker reaches its authored pose with its own braking and turn tracks", "[Npc][Scene][GameData]")
{
	const auto Id = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Id);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	auto Tuning = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Tuning);
	auto Parameters = ReadRefinedParameters(*Tuning, ReleasePlatform(Id));
	REQUIRE(Parameters);
	struct FSlotCase { int32 Type, Variant; int8 Slot; int StartTick; const char* Trace; };
	constexpr FSlotCase Slots[] = {
		{2, 0, 2, 29, "43bfeabf8afb5092"}, {3, 0, 2, 25, "1ce79ee9ea5b8f16"},
		{4, 0, 2, 15, "396b158c3841511b"}, {5, 0, 0, 23, "eaa3a8bd74bea313"},
		{5, 0, 1, 42, "10f65c4c96a908a9"}, {6, 0, 0, 85, "45928233d460ef0b"},
		{6, 0, 1, 116, "51129bb005119a3d"}, {7, 0, 0, 39, "ea9ce6fbcf807865"},
		{7, 0, 1, 45, "75fb6480d81d540c"}, {7, 1, 0, 30, "d00f4da718496b0d"},
		{7, 1, 1, 36, "ca36de8947917158"}, {8, 0, 0, 29, "4a23baa70697ceac"},
		{8, 0, 2, 50, "7ed1dfa6ba883770"}, {8, 1, 2, 50, "0ed123ae0bb079b1"},
		{9, 0, 0, 24, "c326c10d05e2b850"}, {9, 0, 2, 24, "3e8223e762f631a0"},
		{10, 0, 1, 18, "c280013532cc96d3"}, {10, 1, 0, 26, "2d8caa0ba16cc4d2"},
		{10, 1, 1, 46, "1d6c2e6cef7e23e7"}, {11, 0, 0, 67, "124440c217c53bee"},
		{12, 0, 0, 52, "2fbbd58b5185d2e0"}, {12, 0, 2, 52, "89d26d4d50f9c6e6"},
		{12, 1, 0, 51, "848ac0cafeafba4c"}, {14, 0, 0, 23, "946141ecb2099384"},
		{14, 2, 2, 22, "58f328375f6bf9fc"}, {15, 0, 0, 43, "a7a4116d6ecd2b06"},
		{15, 0, 2, 86, "0abcd736e4330d29"}, {15, 1, 0, 43, "a7a4116d6ecd2b06"},
		{15, 1, 2, 86, "0abcd736e4330d29"}, {16, 0, 1, 43, "30e3723fd84e6b1e"},
		{16, 1, 1, 43, "30e3723fd84e6b1e"}, {17, 0, 2, 75, "794dae993b470ef0"},
		{18, 0, 1, 64, "535ef606bc8ed0dc"}, {19, 0, 0, 38, "436b5e3e842db7f1"},
		{19, 0, 1, 72, "4b7036fd85ef866f"}, {19, 1, 0, 38, "436b5e3e842db7f1"},
		{19, 1, 1, 72, "4b7036fd85ef866f"}, {20, 0, 0, 18, "a08d6c769e704c9c"},
		{21, 0, 0, 85, "da80c05aae5ee2e5"}, {23, 0, 1, 33, "7aa598f6cb152b42"},
		{24, 0, 0, 20, "630a07d26b4598a1"}, {25, 0, 1, 85, "36764a175867a92d"},
		{28, 0, 0, 112, "9cb6e9f3a18ad6c1"}, {28, 0, 1, 112, "a621347ded0bc04c"},
		{28, 0, 2, 112, "29f98d18c5abf4d1"}, {29, 0, 2, 28, "1e8a229a298f0bb6"},
		{30, 0, 0, 85, "63808a6080a17004"}, {31, 0, 0, 19, "fa8d163a62b3dab5"},
		{31, 0, 2, 19, "610d4ddde3e0cb7d"}, {31, 1, 0, 19, "fa8d163a62b3dab5"},
		{31, 1, 2, 19, "610d4ddde3e0cb7d"}, {33, 0, 0, 31, "7ab47e543b344b9a"},
	};
	for (const auto& C : Slots)
	{
		CAPTURE(Id, C.Type, C.Variant, C.Slot);
		FCharacterFields Def;
		Def.Npc = true;
		Def.ObjType = C.Type;
		Def.VariType = C.Variant;
		auto Art = LoadRefinedActorSprite(*Files, Def);
		REQUIRE(Art);
		const auto* Poses = FNpcSpeechAnimations::For(Def);
		REQUIRE(Poses);
		FVendorStage Cast;
		auto& Npc = Cast.Cast[1];
		FSprite Body;
		Body.Set = &*Art;
		Body.Flags = SpriteFlags::Playing;
		Npc.Sprite = &Body;
		Npc.SpeechAnimations = Poses;
		Npc.Motion.Velocity = {3.75f, -2.25f};
		Npc.CurrentAction = 91;
		Npc.PlayAnimation(192, 0, ESceneAnimationMethod::Set);
		FScenePage Page;
		Page.Tracks.resize(2);
		Page.Tracks[0].Actor = "speaker";
		Page.Tracks[0].Slot = C.Slot;
		Page.Tracks[1].Actor = "player";
		Page.Tracks[1].Slot = 1;
		FNpcConversationEntry Entry(Page, "speaker");
		FTaskSequence Sequence;
		FStage Stage;
		FOutcome Out;
		int Tick = 0;
		for (; !Stage.Starts && Tick <= C.StartTick; ++Tick)
		{
			Sequence.Update([&](ESequencePhase Phase) {
				if (Phase == ESequencePhase::Step)
				{
					Entry.Step(Sequence, Npc, *Poses, {1, Poses->BrakingFactor(), static_cast<uint16>(Tick >= 8 ? 90 : 7),
						Def.ObjType, Tick >= 12}, Stage);
				}
				return true;
			});
			Out.U16(Sequence.Steps()[1]);
			Out.U16(Npc.CurrentAction);
			Out.U8(static_cast<uint8>(Entry.ActiveSlot));
			Out.U8(C.Slot);
			Out.U8(Entry.TurnPending);
			Out.U8((Body.Flags & SpriteFlags::MirrorX) != 0);
			Out.U16(Body.Animation);
			Out.U32(FloatBits(Npc.Facing));
			for (float V : Npc.Motion.Velocity) { Out.U32(FloatBits(V)); }
			Out.U32(FloatBits(Entry.Direction));
			Out.U8(Stage.Frames);
			Out.U8(Stage.Starts);
			Out.U32(FloatBits(Body.Time));
			Out.U16(static_cast<uint16>(Body.Tracks.size()));
			for (const auto& Track : Body.Tracks)
			{
				Out.U16(Track.Key);
				Out.U32(Track.Remaining);
				Out.U16(Track.Flags & SpriteTrackFlags::Paused);
			}
			Body.Step(&Npc.BodyEvents);
		}
		CHECK(Stage.Starts == 1);
		CHECK(Tick == C.StartTick + 1);
		CHECK(Out.Digest() == C.Trace);
	}
}
