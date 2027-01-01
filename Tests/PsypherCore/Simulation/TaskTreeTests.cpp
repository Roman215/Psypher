#include "Simulation/TaskTree.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>
#include <algorithm>
#include <array>

using namespace Psypher;

TEST_CASE("Five live task passes preserve sibling order, pause gates and child-first removal", "[Simulation][Tasks]")
{
	class FDispatch final : public ITaskDispatch
	{
	public:
		Tests::FOutcome Out;
		std::array<FTaskId,12> Ids{};
		int Tick = 0;
		bool CanRemove(FTaskId Id) const override { return Id != Ids[6] || Tick >= 5; }
		void OnTaskEvent(FTaskTree& Tree, FTaskId Id, ETaskEvent Event) override
		{
			const auto It = std::ranges::find(Ids, Id);
			REQUIRE(It != Ids.end());
			const auto Index = static_cast<uint32>(It - Ids.begin());
			Out.U8(Index);
			Out.U8(static_cast<uint32>(Event));
			if (Event <= ETaskEvent::AlternateDraw) { CHECK(Tree.Current() == Id); }
			if (Tick == 1 && Index == 1 && Event == ETaskEvent::First)
			{
				Tree.PauseChildrenForFrame(Id);
				Tree.PauseBranchForFrame(Ids[2]);
				Tree.SetPasses(Ids[3], TaskPass::All, TaskPass::All ^ TaskPass::First);
			}
			if (Tick == 2 && Index == 4 && Event == ETaskEvent::Draw)
			{
				Tree.SetPasses(Id, TaskPass::All, TaskPass::All ^ TaskPass::Draw);
			}
		}
	} D;
	FTaskTree Tree;
	auto& Id = D.Ids;
	Id[0] = Tree.Root();
	constexpr std::array Parents{0,0,0,1,1,4,2,3};
	for (unsigned I = 1; I <= Parents.size(); ++I) { Id[I] = Tree.Create(Id[Parents[I-1]]); }
	for (D.Tick = 0; D.Tick < 10; ++D.Tick)
	{
		if (D.Tick == 1)
		{
			Tree.SetOrdinaryDrawDuringCatchUp(Id[4], true);
			Tree.SetPasses(Id[7], TaskPass::All ^ TaskPass::Logic, TaskPass::All);
		}
		if (D.Tick == 2)
		{
			Id[9] = Tree.Create(Id[5]);
			Tree.SetPaused(Id[2], true);
		}
		if (D.Tick == 3)
		{
			Tree.SetPaused(Id[2], false);
			Tree.End(Id[1], D);
			Tree.End(Id[1], D);
			Id[10] = Tree.Create(Id[4]);
			CHECK(Tree.State(Id[10]) == ETaskState::Ending);
		}
		if (D.Tick == 6)
		{
			Id[11] = Tree.Create(Id[3]);
			CHECK(Tree.State(Id[1]) == ETaskState::Removed);
			CHECK(Tree.Create(Id[1]) == FTaskId{});
		}
		if (D.Tick == 9) { Tree.End(Id[0], D); }
		FTaskFrame Frame;
		if (D.Tick == 4 || D.Tick == 9) { Frame.Passes = 0; }
		if (D.Tick == 7) { Frame.Passes = TaskPass::Logic | TaskPass::Draw; }
		Frame.AlternateDraw = D.Tick == 1 || D.Tick == 2;
		Tree.Update(D, Frame);
		CHECK(Tree.Current() == FTaskId{});
		D.Out.U8(255);
		D.Out.U8(Tree.Count());
	}
	CHECK(D.Out.Digest() == "5b8e72478d0b46e0");
	CHECK(Tree.Count() == 0);
	CHECK(Tree.Root() == FTaskId{});
}

TEST_CASE("A task created during traversal runs when its branch is reached", "[Simulation][Tasks]")
{
	class FSpawn final : public ITaskDispatch
	{
	public:
		FTaskId Early, Late, WithinEarly, WithinLate;
		std::vector<FTaskId> Order;
		void OnTaskEvent(FTaskTree& Tree, FTaskId Task, ETaskEvent Event) override
		{
			if (Event != ETaskEvent::Logic) { return; }
			Order.push_back(Task);
			if (Task == Late && WithinEarly == FTaskId{})
			{
				WithinEarly = Tree.Create(Early);
				WithinLate = Tree.Create(Late);
			}
		}
	} D;
	FTaskTree Tree;
	D.Early = Tree.Create(Tree.Root());
	D.Late = Tree.Create(Tree.Root());
	Tree.Update(D, {TaskPass::Logic});
	CHECK(D.Order == std::vector<FTaskId>{Tree.Root(),D.Early,D.Late,D.WithinLate});
	auto Copy = Tree;
	D.Order.clear();
	Copy.Update(D, {TaskPass::Logic});
	CHECK(D.Order == std::vector<FTaskId>{Tree.Root(),D.Early,D.WithinEarly,D.Late,D.WithinLate});
	CHECK(Copy.Parent(D.WithinLate) == D.Late);
}
