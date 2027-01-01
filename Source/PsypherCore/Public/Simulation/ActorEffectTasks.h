#pragma once

#include "Simulation/TaskTree.h"

#include <array>
#include <vector>

namespace Psypher
{
	/** An actor's registered effects, in insertion order. The presence mask has its own lifetime. */
	class PSYPHERCORE_API FActorEffectTasks
	{
	public:
		void Attach(uint32 Kind, FTaskId Task);
		void Detach(uint32 Kind, FTaskId Task);
		bool Present(uint32 Kind) const;
		void EndFirst(uint32 Kind, FTaskTree& Tree, ITaskDispatch& Dispatch) const;

	private:
		struct FBinding { uint32 Kind; FTaskId Task; };
		std::vector<FBinding> Bindings;
		std::array<uint32, 3> Mask{};
	};
}
