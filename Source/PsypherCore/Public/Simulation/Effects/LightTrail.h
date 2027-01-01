#pragma once

#include "Foundation/Types.h"

#include <array>
#include <memory>
#include <vector>

namespace Psypher
{
	struct FStageCameraLayout;

	/**
	 * A trail of light behind something that moves: a line of up to thirty-two points, each with the way across the line
	 * there and a colour that fades a share a frame. Whoever leads it adds a point where it has come, or moves the last
	 * one there; let go, it fades out by itself.
	 */
	class FLightTrail
	{
	public:
		using FColour = std::array<uint8, 4>;

		struct FPoint
		{
			std::array<float, 2> Place{};
			/** The unit vector across the line. */
			std::array<float, 2> Side{};
			FColour Colour{};
		};

		/** A trail of a colour that keeps a share of its light a frame. */
		FLightTrail(FColour TrailColour, float KeptShare) : Colour(TrailColour), Kept(KeptShare) {}

		/** A point added at a place, the oldest given up for it once there are thirty-two, or the last moved there. The
		 * places are kept on the laps of a looping stage nearest the view. */
		PSYPHERCORE_API void Lead(std::array<float, 2> Place, bool bNewPoint, const FStageCameraLayout& Stage, float ViewX);
		/** It is led no more, and fades out faster. */
		void LetGo() { Kept = 0.7f; }
		void End() { bEnded = true; }
		/** The frame's end: its points keep a share of their light, and it ends once all are dark. */
		PSYPHERCORE_API void FinalPass(const FStageCameraLayout& Stage);

		bool Ended() const { return bEnded; }
		const std::vector<FPoint>& Points() const { return Line; }

		/** Its colour, the strength it is drawn at and its width. */
		FColour Colour;
		float Strength = 1.0f, Width = 1.0f;

	private:
		float Kept;
		bool bEnded = false;
		std::vector<FPoint> Line;
	};

	/** The trails about, in the order made. Those of what a pause holds are held with it; the others only by a menu. */
	class FLightTrails
	{
	public:
		PSYPHERCORE_API std::shared_ptr<FLightTrail> Make(FLightTrail::FColour Colour, float Kept, bool bHeldByPause = true);
		/** The frame's end, for those that are not held; the ended ones let go. */
		PSYPHERCORE_API void FinalPass(const FStageCameraLayout& Stage, bool bPaused);
		/** The stage is left: every trail gone. */
		PSYPHERCORE_API void Clear();
		/** Each trail in turn. */
		template <typename FVisit>
		void ForEach(FVisit&& Visit) const
		{
			for (const FTrail& Trail : Trails)
			{
				Visit(static_cast<const FLightTrail&>(*Trail.Light));
			}
		}
		std::size_t Count() const { return Trails.size(); }

	private:
		struct FTrail
		{
			std::shared_ptr<FLightTrail> Light;
			bool bHeldByPause = true;
		};
		std::vector<FTrail> Trails;
	};

	/** A trail's hold by the one thing that leads it all its life: made as it is first led (or anew, once dark), and gone
	 * with its leader. */
	class FLedTrail
	{
	public:
		FLedTrail(FLightTrail::FColour InColour, float InKept) : Colour(InColour), Kept(InKept) {}
		FLedTrail(const FLedTrail&) = delete;
		FLedTrail& operator=(const FLedTrail&) = delete;
		~FLedTrail() { End(); }

		PSYPHERCORE_API FLightTrail& In(FLightTrails& Trails, bool bHeldByPause = true);
		void End()
		{
			if (Trail)
			{
				Trail->End();
				Trail.reset();
			}
		}
		/** It is about, with a point or more. */
		bool Lit() const { return Trail && !Trail->Ended() && !Trail->Points().empty(); }

	private:
		const FLightTrail::FColour Colour;
		const float Kept;
		std::shared_ptr<FLightTrail> Trail;
	};
}
