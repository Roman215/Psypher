#pragma once

#include "Formats/ItemTree.h"

#include <bit>

namespace Psypher
{
	struct FStageItemAssignment
	{
		int32 Index;
		int16 View;
		bool UnderLane;
		/** The item that holds it; 0 for the stage's own. */
		int32 Parent = 0;
	};

	template<class FVisitor>
	void VisitStageItems(const FItemTree& Tree, FVisitor&& Visitor)
	{
		uint32 Index = 1;
		uint16 View = 1, NextView = 1;
		const auto Visit = [&](auto&& Self, const FItem& Item, bool UnderLane, int32 Parent) -> void {
			++Index;
			if (Item.Kind == EItemKind::Lane)
			{
				View = NextView++;
				UnderLane = true;
			}
			// The assigned view follows traversal order. Only lane ancestry ends on leaving a subtree.
			const int32 Own = std::bit_cast<int32>(Index);
			Visitor(Item, FStageItemAssignment{Own, std::bit_cast<int16>(View), UnderLane, Parent});
			for (const auto& Child : Item.Children) { Self(Self, Child, UnderLane, Own); }
		};
		for (const auto& Child : Tree.Root.Children) { Visit(Visit, Child, false, 0); }
	}
}
