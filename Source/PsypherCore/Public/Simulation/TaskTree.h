#pragma once

#include "Foundation/Types.h"

#include <vector>

namespace Psypher
{
	struct FTaskId
	{
		uint32 Slot = ~uint32{0}, Generation = 0;
		bool operator==(const FTaskId&) const = default;
	};

	enum class ETaskState { Running, Paused, Ending, Removed };
	enum class ETaskEvent { First, Logic, Third, Draw, Final, AlternateDraw, End, Remove };
	namespace TaskPass
	{
		constexpr uint8 First = 1, Logic = 2, Third = 4, Draw = 8, Final = 16, All = 31;
	}
	struct FTaskFrame
	{
		uint8 Passes = TaskPass::All;
		bool AlternateDraw = false;
	};

	class FTaskTree;
	class ITaskDispatch
	{
	public:
		virtual void OnTaskEvent(FTaskTree& Tree, FTaskId Task, ETaskEvent Event) = 0;
		virtual bool CanRemove(FTaskId) const { return true; }
	protected:
		~ITaskDispatch() = default;
	};

	/** A frame's live task tree. Handles survive storage growth and expire when a slot is released.
	 * Character and UI state belong to the dispatcher. A copy between frames retains the tree's ordering. */
	class PSYPHERCORE_API FTaskTree
	{
	public:
		FTaskTree();
		FTaskId Root() const;
		FTaskId Current() const { return Visiting; }
		uint32 Count() const { return Live; }
		ETaskState State(FTaskId Task) const;
		FTaskId Parent(FTaskId Task) const;
		FTaskId FirstChild(FTaskId Task) const;
		FTaskId NextSibling(FTaskId Task) const;
		FTaskId Create(FTaskId Parent);
		void End(FTaskId Task, ITaskDispatch& Dispatch);
		void SetPaused(FTaskId Task, bool Paused);
		void SetPasses(FTaskId Task, uint8 Self, uint8 Children);
		void SetOrdinaryDrawDuringCatchUp(FTaskId Task, bool Ordinary);
		/** Applied during a frame. Cleanup clears these gates before the following frame's first pass. */
		void PauseBranchForFrame(FTaskId Task);
		void PauseChildrenForFrame(FTaskId Task);
		bool BranchPausedForFrame(FTaskId Task) const;
		/** The frame's gates released, as Cleanup does, for a caller that runs its passes itself. */
		void ReleaseFramePauses();
		/** The task's own pass mask, independent of its ancestors and the frame's temporary pause. */
		bool EnablesPass(FTaskId Task, uint8 Pass) const;
		void Update(ITaskDispatch& Dispatch, FTaskFrame Frame = {});

	private:
		static constexpr uint32 None = ~uint32{0};
		struct FNode
		{
			uint32 Generation = 1, Parent = None, First = None, Last = None, Previous = None, Next = None;
			uint8 SelfPasses = TaskPass::All, ChildPasses = TaskPass::All;
			ETaskState State = ETaskState::Running;
			bool PauseBranch = false, PauseChildren = false, OrdinaryDraw = false, Removing = false;
		};
		std::vector<FNode> Nodes;
		uint32 Free = None, Live = 1;
		FTaskId Visiting;
		bool Traversing = false;
		bool Valid(FTaskId Id) const;
		FTaskId Handle(uint32 Slot) const;
		void EndBranch(uint32 Slot, ITaskDispatch& Dispatch);
		void Cleanup(uint32 First, ITaskDispatch& Dispatch);
		void Release(uint32 Slot);
		void Pass(uint32 First, uint8 Mask, ETaskEvent Event, bool Alternate, ITaskDispatch& Dispatch);
	};
}
