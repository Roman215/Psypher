#include "Simulation/RefinedStagePause.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;

TEST_CASE("Refined pause arbitration gates camera, objects and effects on their own passes", "[Simulation][Tasks]")
{
	class FStage final : public ITaskDispatch
	{
	public:
		FTaskTree Tree;
		FTaskId Camera = Tree.Create(Tree.Root()), Objects = Tree.Create(Tree.Root());
		FTaskId Effects = Tree.Create(Tree.Root()), Pool = Tree.Create(Tree.Root()), Timer = Tree.Create(Tree.Root());
		FTaskId SoundA = Tree.Create(Effects), SoundB = Tree.Create(Effects);
		FRefinedStagePause Pause;
		std::optional<FStagePauseScene> Scene;
		std::optional<FStagePausePlayer> Player;
		FStagePauseResult Gates{};
		std::vector<uint8> Events;
		void OnTaskEvent(FTaskTree&, FTaskId Id, ETaskEvent Event) override
		{
			if (Id == Tree.Root() && Event == ETaskEvent::First)
			{
				Gates = Pause.Apply(Tree, {Camera,Effects,Pool}, Scene, Player, [&](FTaskId Child) -> FSpriteSounds* {
					REQUIRE((Child == SoundA || Child == SoundB));
					Events.push_back(Child == SoundA ? 3 : 4);
					return nullptr;
				});
			}
			if (Id == Timer && Event == ETaskEvent::Logic) { Pause.Tick(); }
			if (Id == Objects && Event == ETaskEvent::Third && CanPublishPlayerCamera(Tree,Camera,Player))
			{
				Events.insert(Events.end(), {1,2});
			}
		}
	} S;
	Tests::FOutcome Out;
	for (int Tick = 0; Tick < 32; ++Tick)
	{
		switch (Tick)
		{
		case 0: S.Pause.RequestHitStop(50,1); break;
		case 1: S.Pause.Objects.Request(3); break;
		case 2: S.Pause.RequestHitStop(4,0); break;
		case 3: S.Pause.Objects.Request(0); break;
		case 4: S.Pause.RequestHitStop(1,0); break;
		case 6: S.Pause.RequestHitStop(3,0); break;
		case 7: S.Pause.Objects.Request(2); break;
		case 8: S.Pause.SlowTicks = 9; break;
		case 17: S.Pause.RequestHitStop(2,0); break;
		case 19: S.Pause.SlowTicks = 5; break;
		case 20: S.Pause.Objects.Request(7); break;
		case 25: S.Pause.Objects.Request(1); break;
		}
		S.Scene = FStagePauseScene{static_cast<uint16>(Tick%4 == 1 ? 6 : 0), Tick%4 == 2 ? 4 : -1};
		if (Tick%4 == 0) { S.Scene.reset(); }
		S.Player = FStagePausePlayer{static_cast<uint16>(Tick%3 == 0 ? 123 : 92),Tick%3 == 1,Tick%2 != 0};
		if (Tick%8 == 1) { S.Player.reset(); }
		S.Tree.SetPasses(S.Camera, Tick%7 == 0 ? TaskPass::All ^ TaskPass::Logic : TaskPass::All, TaskPass::All);
		uint8 Passes = TaskPass::All ^ TaskPass::Draw ^ TaskPass::Final;
		if (Tick == 11) { Passes ^= TaskPass::Logic; }
		S.Events.clear();
		S.Tree.Update(S,{Passes});
		Out.U32(S.Pause.HitStopTicks());
		Out.U32(S.Pause.LastHitStopDuration());
		Out.U32(S.Pause.TicksOutsideHitStop());
		Out.U32(S.Pause.Objects.RemainingTicks());
		Out.U32(S.Pause.Objects.PendingTicks());
		Out.U32(S.Pause.SlowTicks);
		for (auto Id : {S.Camera,S.Effects,S.Pool}) { Out.U8(S.Tree.BranchPausedForFrame(Id)); }
		Out.U8(S.Gates.ObjectsPaused);
		for (auto Event : S.Events) { Out.U8(Event); }
		Out.U8(0);
	}
	CHECK(Out.Digest() == "751d64ea16f1be42");
}
