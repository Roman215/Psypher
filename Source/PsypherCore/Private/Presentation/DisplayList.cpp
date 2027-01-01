#include "Presentation/DisplayList.h"
#include "Simulation/Sprites/Sprite.h"

#include <algorithm>
#include <iterator>

namespace Psypher::Presentation
{
	bool FDisplayList::Queue(uint32 View, int32 Layer, int32 Priority, FDisplayItem Item)
	{
		if (View >= DisplayViewCount)
		{
			return false;
		}
		if (auto* Text = std::get_if<FTextDrawItem>(&Item); Text && !Text->Glyphs.empty())
		{
			Text->Glyphs = Glyphs.emplace_back(Text->Glyphs.begin(), Text->Glyphs.end());
		}
		if (auto* Shape = std::get_if<FShapeDrawItem>(&Item); Shape && !Shape->Vertices.empty())
		{
			Shape->Vertices = Vertices.emplace_back(Shape->Vertices.begin(), Shape->Vertices.end());
		}
		FLayer& Destination = Layers[{View, std::max(0, Layer)}];
		Destination.Items.push_back(std::move(Item));
		Destination.Priorities.push_back(Priority);
		return true;
	}

	FDisplayFrame FDisplayList::FinishFrame()
	{
		FDisplayFrame Frame;
		Frame.Span = Screen;
		Frame.Glyphs = std::move(Glyphs);
		Frame.Vertices = std::move(Vertices);
		for (std::size_t View = 0; View < Settings.size(); ++View)
		{
			Frame.OrderedViews[View].Settings = Settings[View];
		}
		for (auto& [Location, Layer] : Layers)
		{
			FDisplayView& View = Frame.OrderedViews[Location.first];
			for (uint32 Index : LayerOrder(Layer.Priorities, View.Settings.Order))
			{
				const FSnapshotItem* const Kept = std::get_if<FSnapshotItem>(&Layer.Items[Index]);
				Frame.bKeepsPicture |= Kept != nullptr && !Kept->bForFrame;
				View.Items.push_back(std::move(Layer.Items[Index]));
			}
		}
		Layers.clear();
		return Frame;
	}

	void FDisplayFrame::TakeView(FDisplayFrame&& Other, uint32 View)
	{
		OrderedViews[View] = std::move(Other.OrderedViews[View]);
		// Its items look into what they were queued with.
		std::ranges::move(Other.Glyphs, std::back_inserter(Glyphs));
		std::ranges::move(Other.Vertices, std::back_inserter(Vertices));
	}

	bool FDisplayList::QueueShapeInstances(uint32 View, int32 Layer, int32 Priority, FShapeDrawItem Item,
		std::span<const Simulation::FMatrix44> Placements)
	{
		if (View >= DisplayViewCount || Placements.empty()) { return false; }
		if (!Item.Vertices.empty())
		{
			Item.Vertices = Vertices.emplace_back(Item.Vertices.begin(), Item.Vertices.end());
		}
		auto& Destination = Layers[{View, std::max(0, Layer)}];
		for (const auto& Matrix : Placements)
		{
			Item.World = Matrix;
			Destination.Items.emplace_back(Item);
			Destination.Priorities.push_back(Priority);
		}
		return true;
	}

	bool FDisplayList::QueueSprite(const Simulation::FSpriteTrack& Track, uint32 SpriteFlags, FSpriteDrawItem Item)
	{
		const int32 Priority = (SpriteFlags & Simulation::SpriteFlags::SortByDepth) != 0 ? Track.Depth : 0;
		return Queue(static_cast<uint32>(Track.DisplayList), Track.Priority, Priority, std::move(Item));
	}
}
