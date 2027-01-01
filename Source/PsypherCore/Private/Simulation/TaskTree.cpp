#include "Simulation/TaskTree.h"

#include <utility>

namespace Psypher
{
	FTaskTree::FTaskTree() : Nodes(1) {}

	bool FTaskTree::Valid(FTaskId Id) const
	{
		return Id.Slot < Nodes.size() && Nodes[Id.Slot].State != ETaskState::Removed &&
			Nodes[Id.Slot].Generation == Id.Generation;
	}

	FTaskId FTaskTree::Handle(uint32 Slot) const
	{
		return Slot == None ? FTaskId{} : FTaskId{Slot, Nodes[Slot].Generation};
	}

	FTaskId FTaskTree::Root() const { return Live ? Handle(0) : FTaskId{}; }
	ETaskState FTaskTree::State(FTaskId Id) const { return Valid(Id) ? Nodes[Id.Slot].State : ETaskState::Removed; }
	FTaskId FTaskTree::Parent(FTaskId Id) const { return Valid(Id) ? Handle(Nodes[Id.Slot].Parent) : FTaskId{}; }
	FTaskId FTaskTree::FirstChild(FTaskId Id) const { return Valid(Id) ? Handle(Nodes[Id.Slot].First) : FTaskId{}; }
	FTaskId FTaskTree::NextSibling(FTaskId Id) const { return Valid(Id) ? Handle(Nodes[Id.Slot].Next) : FTaskId{}; }

	FTaskId FTaskTree::Create(FTaskId ParentId)
	{
		if (!Valid(ParentId) || Nodes[ParentId.Slot].Removing) { return {}; }
		uint32 Slot = Free;
		if (Slot == None)
		{
			if (Nodes.size() >= None) { return {}; }
			Slot = static_cast<uint32>(Nodes.size());
			Nodes.emplace_back();
		}
		else
		{
			Free = Nodes[Slot].Next;
			const uint32 Generation = Nodes[Slot].Generation + 1;
			Nodes[Slot] = FNode{};
			Nodes[Slot].Generation = Generation;
		}
		auto& ParentNode = Nodes[ParentId.Slot];
		auto& Child = Nodes[Slot];
		Child.Parent = ParentId.Slot;
		Child.Previous = ParentNode.Last;
		if (ParentNode.Last == None) { ParentNode.First = Slot; }
		else { Nodes[ParentNode.Last].Next = Slot; }
		ParentNode.Last = Slot;
		if (ParentNode.State == ETaskState::Ending) { Child.State = ETaskState::Ending; }
		++Live;
		return Handle(Slot);
	}

	void FTaskTree::End(FTaskId Id, ITaskDispatch& Dispatch)
	{
		if (!Valid(Id)) { return; }
		const bool AlreadyTraversing = std::exchange(Traversing, true);
		EndBranch(Id.Slot, Dispatch);
		Traversing = AlreadyTraversing;
	}

	void FTaskTree::EndBranch(uint32 Slot, ITaskDispatch& Dispatch)
	{
		for (auto Child = Nodes[Slot].First; Child != None; Child = Nodes[Child].Next)
		{
			EndBranch(Child, Dispatch);
		}
		if (Nodes[Slot].State != ETaskState::Ending)
		{
			Nodes[Slot].State = ETaskState::Ending;
			Dispatch.OnTaskEvent(*this, Handle(Slot), ETaskEvent::End);
		}
	}

	void FTaskTree::SetPaused(FTaskId Id, bool Paused)
	{
		if (Valid(Id) && Nodes[Id.Slot].State != ETaskState::Ending)
		{
			Nodes[Id.Slot].State = Paused ? ETaskState::Paused : ETaskState::Running;
		}
	}

	void FTaskTree::SetPasses(FTaskId Id, uint8 Self, uint8 Children)
	{
		if (!Valid(Id)) { return; }
		Nodes[Id.Slot].SelfPasses = Self;
		Nodes[Id.Slot].ChildPasses = Children;
	}

	void FTaskTree::SetOrdinaryDrawDuringCatchUp(FTaskId Id, bool Ordinary)
	{
		if (Valid(Id)) { Nodes[Id.Slot].OrdinaryDraw = Ordinary; }
	}

	void FTaskTree::PauseBranchForFrame(FTaskId Id) { if (Valid(Id)) { Nodes[Id.Slot].PauseBranch = true; } }
	void FTaskTree::PauseChildrenForFrame(FTaskId Id) { if (Valid(Id)) { Nodes[Id.Slot].PauseChildren = true; } }
	bool FTaskTree::BranchPausedForFrame(FTaskId Id) const { return Valid(Id) && Nodes[Id.Slot].PauseBranch; }
	void FTaskTree::ReleaseFramePauses()
	{
		for (auto& Node : Nodes) { Node.PauseBranch = Node.PauseChildren = false; }
	}
	bool FTaskTree::EnablesPass(FTaskId Id, uint8 Mask) const { return Valid(Id) && (Nodes[Id.Slot].SelfPasses & Mask) != 0; }

	void FTaskTree::Release(uint32 Slot)
	{
		auto& Node = Nodes[Slot];
		if (Node.Parent != None)
		{
			if (Node.Previous == None) { Nodes[Node.Parent].First = Node.Next; }
			else { Nodes[Node.Previous].Next = Node.Next; }
			if (Node.Next == None) { Nodes[Node.Parent].Last = Node.Previous; }
			else { Nodes[Node.Next].Previous = Node.Previous; }
		}
		Node.State = ETaskState::Removed;
		if (Node.Generation != ~uint32{0})
		{
			Node.Next = Free;
			Free = Slot;
		}
		--Live;
	}

	void FTaskTree::Cleanup(uint32 First, ITaskDispatch& Dispatch)
	{
		for (auto Slot = First; Slot != None; )
		{
			const auto Next = Nodes[Slot].Next;
			Nodes[Slot].PauseBranch = Nodes[Slot].PauseChildren = false;
			Cleanup(Nodes[Slot].First, Dispatch);
			// A readiness callback can attach a new child while deciding whether to release the parent.
			if (Nodes[Slot].State == ETaskState::Ending && Nodes[Slot].First == None && Dispatch.CanRemove(Handle(Slot))
				&& Nodes[Slot].First == None)
			{
				Nodes[Slot].Removing = true;
				Dispatch.OnTaskEvent(*this, Handle(Slot), ETaskEvent::Remove);
				Release(Slot);
			}
			Slot = Next;
		}
	}

	void FTaskTree::Pass(uint32 First, uint8 Mask, ETaskEvent Event, bool Alternate, ITaskDispatch& Dispatch)
	{
		const bool Drawing = Mask == TaskPass::Draw;
		for (auto Slot = First; Slot != None; Slot = Nodes[Slot].Next)
		{
			if (Nodes[Slot].State != ETaskState::Running || (!Drawing && Nodes[Slot].PauseBranch)) { continue; }
			if (Nodes[Slot].SelfPasses & Mask)
			{
				Visiting = Handle(Slot);
				const auto Which = Drawing && Alternate && !Nodes[Slot].OrdinaryDraw ? ETaskEvent::AlternateDraw : Event;
				Dispatch.OnTaskEvent(*this, Visiting, Which);
			}
			// A callback can append siblings or children and change the gates for the rest of this pass.
			if ((Nodes[Slot].ChildPasses & Mask) && (Drawing || !Nodes[Slot].PauseChildren))
			{
				Pass(Nodes[Slot].First, Mask, Event, Alternate, Dispatch);
			}
		}
		Visiting = {};
	}

	void FTaskTree::Update(ITaskDispatch& Dispatch, FTaskFrame Frame)
	{
		if (Traversing || !Live) { return; }
		Traversing = true;
		Cleanup(0, Dispatch);
		for (uint8 Index = 0; Live && Index < 5; ++Index)
		{
			const auto Mask = static_cast<uint8>(1u << Index);
			if (Frame.Passes & Mask) { Pass(0, Mask, static_cast<ETaskEvent>(Index), Frame.AlternateDraw, Dispatch); }
		}
		Traversing = false;
	}
}
