#include "Formats/ItemTree.h"
#include "Games/GameFiles.h"
#include "Games/RefinedSpriteResource.h"
#include "Presentation/PlayerConversationEffects.h"
#include "Presentation/PlayerConversationEntry.h"
#include "Simulation/Math/SingleFloat.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"
#include "Support/VendorConversation.h"

#include <algorithm>
#include <functional>

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Tests;

namespace
{
	class FEffectStage final : public IPlayerConversationEffectStage
	{
	public:
		FPlayerFormState Form;
		FTaskTree Tree;
		std::array<FTaskId, 11> Tasks{};
		std::vector<std::pair<uint8, bool>> Events;
		std::optional<FPlayerFormSmoke> Smoke;
		bool Palette = false, Allocate = false, Mutate = false;
		int32 Linked = 77;
		bool HasLink = false;
		std::function<void()> Bind;

		void Record(uint8 Code) { Events.emplace_back(Code, Form.FrogAppearance); }

		void OnTaskEvent(FTaskTree&, FTaskId Task, ETaskEvent Event) override
		{
			if (Event != ETaskEvent::End) { return; }
			const auto Index = std::ranges::find(Tasks, Task) - Tasks.begin();
			Record(static_cast<uint8>(Index));
			if (Mutate && Index == 0) { Form.Effects.Detach(6, Tasks[1]); }
		}
		void BindNormalAppearance() override { Record(20); if (Bind) { Bind(); } }
		bool ResetFoodPalette() override
		{
			if (Palette) { Record(21); }
			return Palette;
		}
		void SpawnFormSmoke(const FPlayerFormSmoke& Placement) override
		{
			Record(22);
			if (Allocate) { Smoke = Placement; Record(23); }
		}
		int32* VelvetDecoyTicks() override { return HasLink ? &Linked : nullptr; }
	};

	void Exercise(FOutcome& Out, EConversationPlayer Hero, int I)
	{
		FEffectStage Host;
		auto& Form = Host.Form;
		constexpr std::array<uint32, 9> Kinds{5, 6, 52, 64, 5, 6, 52, 64, 22};
		for (int N = 0; N < 11; ++N)
		{
			const auto Parent = N >= 9 && I%5 != 2 ? Host.Tasks[0] : Host.Tree.Root();
			Host.Tasks[N] = Host.Tree.Create(Parent);
		}
		for (int N : {8, 0, 4, 1, 5, 2, 6, 3, 7})
		{
			if ((I & (1 << (N%4))) || N == 8) { Form.Effects.Attach(Kinds[N], Host.Tasks[N]); }
		}
		if (I%5 == 1)
		{
			Form.Effects.Attach(5, Host.Tasks[4]);
			Form.Effects.Detach(5, Host.Tasks[4]);
		}
		if (I%5 == 2)
		{
			for (int N = 0; N < 4; ++N) { Host.Tree.End(Host.Tasks[N], Host); }
		}
		if (I%5 == 3)
		{
			Form.Effects.Attach(5, Host.Tasks[4]);
			Host.Tree.End(Host.Tasks[4], Host);
		}
		Host.Events.clear();
		Host.Mutate = I%6 == 3;
		Host.Allocate = I%7 != 3;
		Host.Palette = (I & 4) != 0;
		Host.HasLink = I%3 != 0;
		Form.FrogAppearance = (I & 1) != 0;
		Form.VerticalFacing = 0.75f;
		Form.SpriteScale = {0.625f, 1.25f};
		FVendorStage::FActor Player;
		Simulation::FSprite Body;
		Player.Sprite = &Body;
		Player.CurrentAction = 91;
		Player.Layer = 12+I;
		Player.Motion.Position = {31.25f+I, -78.5f+I};
		Player.Motion.Velocity = {4,-2};
		Player.Facing = I & 2 ? -1.f : 1.f;
		FPlayerConversationEffectPass Effects{Form, Host.Tree, Host, I%8 == 5};
		const FPlayerConversationInput Input{{}, Hero, 0, true, Simulation::EMultiplyAdd::Rounded, &Effects};
		FPlayerConversationEntry Entry;
		FTaskSequence Sequence;
		const auto Poses = FPlayerConversationPoses::Standard(Hero, true);
		Entry.Step(Sequence, Player, Input, Poses, {});
		Entry.Step(Sequence, Player, Input, Poses, {});
		CHECK(Player.EffectPreparations == 0);
		CHECK(Player.Motion.Velocity[0] == 0);
		CHECK(Player.Motion.Velocity[1] == -2);
		Out.U8(static_cast<uint32>(Host.Events.size()));
		for (const auto& [Code, Frog] : Host.Events) { Out.U8(Code); Out.U8(Frog); }
		for (uint32 Word = 0; Word < 3; ++Word)
		{
			uint32 Mask = 0;
			for (uint32 Bit = 0; Bit < 32; ++Bit)
			{
				if (Form.Effects.Present(Word*32+Bit)) { Mask |= 1u << Bit; }
			}
			Out.U32(Mask);
		}
		Out.U32(0xa0 | (Form.FrogAppearance ? 16 : 0));
		Out.U32(Host.Linked);
		for (const auto Id : Host.Tasks) { Out.U8(static_cast<uint8>(Host.Tree.State(Id))); }
		if (Host.Smoke)
		{
			for (const auto Pair : {Host.Smoke->Position, Host.Smoke->Direction, Host.Smoke->Scale})
			{
				for (float V : Pair) { Out.U32(Simulation::FloatBits(V)); }
			}
			Out.U32(Host.Smoke->View);
			Out.U32(FPlayerFormSmoke::Layer);
		}
	}
}

TEST_CASE("Conversation entry releases player effects in task order and restores the frog appearance", "[Scene][PlayerEffects]")
{
	for (const auto Player : {EConversationPlayer::Gwendolyn, EConversationPlayer::Cornelius,
		EConversationPlayer::Mercedes, EConversationPlayer::Oswald, EConversationPlayer::Velvet})
	{
		FOutcome Out;
		for (int I = 0; I < 64; ++I) { Exercise(Out, Player, I); }
		CHECK(Out.Digest() == (Player == EConversationPlayer::Velvet ? "cdd318bcab36867f" : "cf48680b91173a7b"));
	}
}

TEST_CASE("Cornelius waits on the restored body's opening marker after shedding frog form", "[Scene][PlayerEffects][GameData]")
{
	const auto Id = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Id);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	FCharacterFields Definition;
	Definition.ObjType = 2;
	Definition.VariType = 1;
	auto Regular = LoadRefinedActorSprite(*Files, Definition);
	REQUIRE(Regular);
	Definition.ObjType = 85;
	Definition.VariType = 0;
	auto Frog = LoadRefinedActorSprite(*Files, Definition);
	REQUIRE(Frog);
	Simulation::FSprite FrogBody, NormalBody;
	FrogBody.Set = &*Frog;
	NormalBody.Set = &*Regular;
	FrogBody.Flags = NormalBody.Flags = Simulation::SpriteFlags::Playing;
	FVendorStage::FActor Player;
	Player.Sprite = &FrogBody;
	Player.CurrentAction = 91;
	Player.PlayerAnimations = true;
	Player.PlayAnimation(1, 0, ESceneAnimationMethod::Set);
	FrogBody.Flags |= Simulation::SpriteFlags::Marked;
	FEffectStage Host;
	Host.Form.FrogAppearance = true;
	Host.Tasks[0] = Host.Tree.Create(Host.Tree.Root());
	Host.Form.Effects.Attach(5, Host.Tasks[0]);
	Host.Bind = [&] {
		CHECK(Host.Tree.State(Host.Tasks[0]) == ETaskState::Ending);
		CHECK(Player.Motion.Velocity[0] == 0);
		Player.Sprite = &NormalBody;
	};
	FPlayerConversationEffectPass Effects{Host.Form, Host.Tree, Host};
	const auto Profile = FConversationPlayerAppearance::ForStage(EConversationPlayer::Cornelius, 0, false);
	REQUIRE(Profile);
	FPlayerConversationInput Input{{}, Profile->Character, 0, false, Simulation::EMultiplyAdd::Rounded, &Effects};
	FTaskSequence Sequence;
	FPlayerConversationEntry Entry;
	Player.Motion.Velocity = {2, -1};
	Entry.Step(Sequence, Player, Input, Profile->Poses, {});
	CHECK_FALSE(Host.Form.FrogAppearance);
	CHECK(NormalBody.Animation == 234);
	CHECK(Sequence.Steps()[1] == 0);
	FRefinedParameters Parameters;
	Parameters.Values.resize(FRefinedParameters::Count);
	for (int I = 0; I < 360 && Player.CurrentAction == 91; ++I)
	{
		NormalBody.Step(&Player.BodyEvents);
		Sequence.Update([&](ESequencePhase Phase) {
			if (Phase == ESequencePhase::Step) { Entry.Step(Sequence, Player, Input, Profile->Poses, Parameters); }
			return true;
		});
	}
	CHECK(Player.CurrentAction == 90);
	CHECK(Player.EffectPreparations == 0);
}
