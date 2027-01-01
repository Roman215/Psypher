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
	struct FCase
	{
		std::array<int16,4> Rest;
		const char* Selection;
		const char* Talk;
		const char* Exit;
	};
	constexpr FCase Cases[] = {
		{{266,269,273,277}, "a6dd17d8837c2fc9","2aa70e6b1ac6be9f","5bc6d8af66ac5552"},
		{{254,257,261,265}, "5474e14b7919442d","6155c6517c6561c2","68e5ab7d610214dd"},
		{{232,235,239,243}, "f62c8ca338f249df","a504009f0891e73c","30b160d94b809a1f"},
		{{440,443,447,451}, "ac1e57167398f2ac","a127a906dcabfdc8","a3dd3200dd1a9d83"},
		{{371,373,377,525}, "214a33ada9381efa","b80e65153ac22f64","26eec512f21ae7e6"},
		{{2,-1,-1,-1}, "e533c4ba416a31d6","1934dbd0e36ab89e","8d271ba752eed8ce"},
		{{60,63,67,71}, "aa92edb315a88907","0eafde9360fb5464","769f5b1c03c75eb1"},
		{{38,41,45,49}, "e8e7a2d1114a495a","424178427a488b06","1cd58ff41fb89ec7"},
		{{371,373,377,525}, "214a33ada9381efa","b80e65153ac22f64","26eec512f21ae7e6"}
	};

	class FRequestedPose final : public FPlayerConversationActor
	{
	public:
		FSprite Body;
		int16 Requested = -1;
		FSprite* PrimarySprite() override { return &Body; }
		void PrepareConversationEffects() override {}
		void Turn(float Value) override { Facing = Value; }
		void RequestAction(uint8 Value) override { CurrentAction = Value; }
		void PlayAnimation(int32 Number, float Time, ESceneAnimationMethod Method) override
		{
			CHECK(Time == Body.Time);
			CHECK(Method == ESceneAnimationMethod::ChangeIfDifferent);
			Requested = static_cast<int16>(Number);
		}
	};

	class FExitStage final : public IPlayerConversationExitStage
	{
	public:
		void ReleaseConversationFocus() override { Released = true; }
		void SuppressControllerInput(uint8 Input) override
		{
			if (Input == 53) { First = true; }
			else { REQUIRE(Input == 42); REQUIRE(First); Second = true; }
		}
		bool Released = false, First = false, Second = false;
	};

	void Record(FOutcome& Out, FVendorStage::FActor& Player)
	{
		const auto& Body = *Player.PrimarySprite();
		Out.U16(Player.CurrentAction);
		Out.U16(Body.Animation);
		Out.U32(FloatBits(Body.Time));
		Out.U32(FloatBits(Body.TimeSinceSet));
		Out.U16(static_cast<uint16>(Body.Tracks.size()));
		for (const auto& Track : Body.Tracks) { Out.U16(Track.Key); Out.U32(Track.Remaining); }
	}

	std::vector<int> RestPoses(const FCase& C)
	{
		std::vector<int> Result;
		for (int Pose : C.Rest) { if (Pose >= 0) { Result.push_back(Pose); } }
		return Result;
	}

	void CheckTalk(const FConversationPlayerAppearance& Profile, const FCase& C, FVendorStage::FActor& Player)
	{
		FOutcome Out;
		auto Seeds = RestPoses(C);
		Seeds.push_back(0);
		Seeds.push_back(Profile.Variant == 1 ? 242 : C.Rest[0]+1);
		for (int Pose : Seeds)
		{
			Player.PlayAnimation(Pose, 3.75f, ESceneAnimationMethod::Set);
			for (int Tick = 0; Tick < 24; ++Tick)
			{
				switch (Tick)
				{
				case 0: case 1: case 10: Player.CurrentAction = 93; Player.DispatchTalk(Profile); break;
				case 6: case 14: case 20: Player.CurrentAction = 94; Player.DispatchTalk(Profile); break;
				}
				Record(Out, Player);
				Player.PrimarySprite()->Step(&Player.BodyEvents);
			}
		}
		CHECK(Out.Digest() == C.Talk);
	}

	void CheckExit(const FConversationPlayerAppearance& Profile, const FCase& C, FVendorStage::FActor& Player)
	{
		FOutcome Out;
		auto Seeds = RestPoses(C);
		Seeds.push_back(C.Rest[0]+1);
		Seeds.push_back(0);
		for (int Pose : Seeds)
		{
			const int Modes = Profile.Variant == 1 && Pose == 0 ? 4 : 3;
			for (int Mode = 0; Mode < Modes; ++Mode)
			{
				Player.PlayAnimation(Pose, 2.25f, ESceneAnimationMethod::Set);
				Player.CurrentAction = 92;
				FExitStage Stage;
				FSceneInteraction Shared;
				Shared.InteractionActive = Shared.HasInteractionPrompt = true;
				Shared.PlayerExitRequested = Mode == 2;
				bool SkipOpening = Mode == 1 || Mode == 2;
				FTaskSequence Sequence;
				for (int Tick = 0; Tick < 120 && Player.CurrentAction == 92; ++Tick)
				{
					Sequence.Update([&](ESequencePhase Phase) {
						if (Phase == ESequencePhase::Step)
						{
							StepPlayerConversationExit(Sequence, Player, Profile, {Shared, SkipOpening, Mode == 3}, Stage);
						}
						return Player.CurrentAction == 92;
					});
					Record(Out, Player);
					Out.U16(Sequence.Steps()[2]);
					Out.U32(static_cast<uint32>(Shared.InteractionActive) | (Shared.PlayerExitRequested << 1) | (Shared.HasInteractionPrompt << 2));
					Out.U32(0x40 | (SkipOpening ? 32 : 0));
					Out.U8(Stage.Released); Out.U8(Stage.First); Out.U8(Stage.Second);
					if (Player.CurrentAction == 92) { Player.PrimarySprite()->Step(&Player.BodyEvents); }
				}
				CHECK(Player.CurrentAction != 92);
			}
		}
		CHECK(Out.Digest() == C.Exit);
	}
}

TEST_CASE("Player talk commands and conversation exits follow the current retail body pose", "[PlayerSpeech][Scene][GameData]")
{
	const auto Id = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Release, Id);
	auto Files = FGameFiles::Open(Release, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	for (int Variant = 0; Variant < static_cast<int>(std::size(Cases)); ++Variant)
	{
		CAPTURE(Id, Variant);
		FCharacterFields Definition;
		Definition.ObjType = 2;
		Definition.VariType = Variant;
		auto Art = LoadRefinedActorSprite(*Files, Definition);
		REQUIRE(Art);
		const auto Profile = FConversationPlayerAppearance::For(Definition, false);
		REQUIRE(Profile);
		FRequestedPose Recorder;
		FOutcome Selection;
		Recorder.Body.Time = 3.75f;
		for (uint16 Action : std::array<uint16,2>{93,94})
		{
			for (int I = -1; I < static_cast<int>(Art->Animations.size()); ++I)
			{
				Recorder.Requested = -1;
				Recorder.CurrentAction = Action;
				Recorder.Body.Animation = static_cast<int16>(I);
				Recorder.DispatchTalk(*Profile);
				Selection.U16(Recorder.Requested);
				Selection.U16(Recorder.CurrentAction);
			}
		}
		CHECK(Selection.Digest() == Cases[Variant].Selection);
		FVendorStage::FActor Player;
		FSprite Sprite;
		Sprite.Set = &*Art;
		Sprite.Flags = SpriteFlags::Playing;
		Player.Sprite = &Sprite;
		Player.PlayerAnimations = true;
		CheckTalk(*Profile, Cases[Variant], Player);
		CheckExit(*Profile, Cases[Variant], Player);
	}
}
