#include "Simulation/ActorEffectTasks.h"

#include <algorithm>

namespace Psypher
{
	void FActorEffectTasks::Attach(uint32 Kind, FTaskId Task)
	{
		if (Kind / 32 >= Mask.size() || Task == FTaskId{}) { return; }
		Bindings.push_back({Kind, Task});
		Mask[Kind / 32] |= 1u << (Kind % 32);
	}

	void FActorEffectTasks::Detach(uint32 Kind, FTaskId Task)
	{
		if (Kind / 32 >= Mask.size()) { return; }
		const auto Removed = std::erase_if(Bindings, [&](const FBinding& B) { return B.Kind == Kind && B.Task == Task; });
		// Removing this task clears the kind even if another task of that kind remains in the list.
		if (Removed) { Mask[Kind / 32] &= ~(1u << (Kind % 32)); }
	}

	bool FActorEffectTasks::Present(uint32 Kind) const
	{
		return Kind / 32 < Mask.size() && (Mask[Kind / 32] & (1u << (Kind % 32))) != 0;
	}

	void FActorEffectTasks::EndFirst(uint32 Kind, FTaskTree& Tree, ITaskDispatch& Dispatch) const
	{
		if (!Present(Kind)) { return; }
		for (const auto& Binding : Bindings)
		{
			if (Binding.Kind != Kind) { continue; }
			const auto State = Tree.State(Binding.Task);
			if (State == ETaskState::Running || State == ETaskState::Paused)
			{
				Tree.End(Binding.Task, Dispatch);
				return;
			}
		}
	}
}
