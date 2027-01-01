#include "Presentation/SceneryLane.h"

#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/StageLayers.h"

#include <algorithm>
#include <bit>
#include <cmath>

namespace Psypher::Presentation
{
	void FSceneryLane::Wrap(const FLaneFields& Lane, float Displacement)
	{
		if (!Lane.LoopLane) { return; }
		Lap = std::bit_cast<int32>(static_cast<uint32>(Lap) + (Displacement > 0 ? ~0u : 1u));
		if (Lane.CharaLane || !(Lane.LoopX > 0)) { return; }
		const float Wrapped = Simulation::Fmodf(Displacement * Lane.ScrollX + OriginX, Lane.LoopX);
		OriginX = static_cast<float>(Simulation::TruncateToInt32(Wrapped));
		if (OriginX < 0) { OriginX += Lane.LoopX; }
	}

	FSceneryCopies FSceneryLane::Select(const FLaneFields& Lane, const FStageCameraBounds& View,
		const FStageScenerySprite& Scenery, FSceneryPlayback Playback, const FStageLayers* Layers) const
	{
		FSceneryCopies Copies;
		if (Layers)
		{
			const auto* State = Layers->Item(Scenery.Item.ItemIndex);
			Playback.Inactive |= !State || !State->Active();
			Playback.StepOffscreen |= State && State->StepOffscreen;
		}
		const auto& B = Scenery.Bounds;
		const float X = Scenery.DrawMatrix.Rows[3][0];
		if (!Lane.LoopLane)
		{
			if (!Playback.Inactive && B[0] <= View.Right && View.Left <= B[2] && View.Top <= B[3] && B[1] <= View.Bottom)
			{
				Copies.Visible = Copies.Draws = 1;
				Copies.TranslationX[0] = X;
			}
		}
		else if (const int32 Width = Simulation::TruncateToInt32(Lane.LoopX); Width > 0)
		{
			const int32 Left = Simulation::TruncateToInt32(View.Left);
			const uint32 LapIndex = static_cast<uint32>(Left / Width) - 1u -
				static_cast<uint32>(static_cast<float>(Left % Width) < OriginX);
			const int32 LapOffset = std::bit_cast<int32>(LapIndex * static_cast<uint32>(Width));
			float Offset = OriginX + static_cast<float>(LapOffset), First = 0, Last = 0;
			if (Playback.EveryCopy)
			{
				Offset = OriginX + std::ceil((View.Left - B[2] - OriginX) / static_cast<float>(Width)) * static_cast<float>(Width);
			}
			const uint8 Most = Playback.EveryCopy ? static_cast<uint8>(Copies.TranslationX.size()) : uint8{6};
			for (int I = 0; I < std::max<int>(10, Most) && B[0] + Offset <= View.Right; ++I)
			{
				Last = Offset;
				if (View.Left <= B[2] + Offset)
				{
					if (!Copies.Visible) { First = Offset; }
					++Copies.Visible;
				}
				Offset += static_cast<float>(Width);
			}
			Copies.Visible = std::min(Copies.Visible, Most);
			if (!Playback.Inactive)
			{
				Copies.Draws = Copies.Visible;
				Offset = Lane.LoopRightToLeft ? Last : First;
				for (uint8 I = 0; I < Copies.Draws; ++I)
				{
					Copies.TranslationX[I] = X + Offset;
					Offset += static_cast<float>(Lane.LoopRightToLeft ? -Width : Width);
				}
			}
		}
		const auto& Fields = Scenery.Item.Fields;
		const bool AlwaysStep = Playback.StepOffscreen || Fields.ColCheck || Fields.ColFloor || Fields.ColRideFloor || Scenery.HasEvents;
		Copies.Step = !Playback.Inactive && (AlwaysStep || (Copies.Visible && !Playback.ExternallyDriven && !Fields.SyncStageScrollVal));
		return Copies;
	}
}
