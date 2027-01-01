#pragma once

#include "Presentation/Classic/ClassicPanels.h"

#include <array>
#include <optional>
#include <vector>

namespace Psypher { struct FZoneStage; }
namespace Psypher::Simulation { class FClassicZoneWalk; }

namespace Psypher::Presentation
{
	/** A chapter's stages as circles and the ways between them: the one she is in, small in a corner, or all of them over the screen. */
	class FClassicZoneMap
	{
	public:
		struct FShown
		{
			/** The area's number, whose sign its stages bear. */
			int32 Area = 0;
			/** She knows the whole of it. */
			bool bKnown = false;
			/** Nothing else is open over the stage; and what shows how she stands is there too, as the small map asks. */
			bool bFree = true, bPlays = true;
			/** How far round the area she is (0 to 1), and which way she faces. */
			float Round = 0.0f, Side = 1.0f;
			/** How far the stick that moves the large map is pushed. */
			std::array<float, 2> Stick{};
			/** How much farther out than on the original's picture the small one stands. */
			float Beside = 0.0f;
		};

		PSYPHERCORE_API FClassicZoneMap(const FClassicPen& InPen, const Simulation::FClassicZoneWalk& InWalk);
		FClassicZoneMap(const FClassicZoneMap&) = delete;
		FClassicZoneMap& operator=(const FClassicZoneMap&) = delete;

		/** A step of it, after the one who walks there has had hers. */
		PSYPHERCORE_API void Step(const FShown& Now);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		/** It is over the whole screen. */
		bool IsLarge() const { return bLarge; }
		/** It is drawn so many views higher, over the lessons' words (0: in its own). */
		PSYPHERCORE_API void Raise(uint32 By);

	private:
		struct FMark
		{
			Simulation::FSprite Sprite;
			std::array<float, 2> At{};
			bool bShown = true;
		};
		struct FPlace
		{
			const FZoneStage* Stage = nullptr;
			Simulation::FSprite Circle;
			std::vector<FMark> Lines, Points;
			FMark Sign, Level;
			/** The step of the three sizes it has. */
			float Larger = 0.0f;
		};

		/** What each stage shows, by those she has been to. */
		void Dress();
		void DrawMark(FDisplayList& List, FMark& Mark, float Aside = 0.0f);
		void DrawLines(FDisplayList& List, FPlace& Of);
		void DrawPlace(FDisplayList& List, FPlace& Of);
		void DrawHer(FDisplayList& List);

		FClassicPlacing Placing;
		FClassicPen Pen;
		const Simulation::FClassicZoneWalk& Walk;
		std::vector<FPlace> Places;
		Simulation::FSprite Marker;
		FShown Shown;
		/** What on the map lies in the middle of the screen. */
		std::array<float, 2> Middle{};
		bool bLarge = false, bDrawn = false, bNew = true;
		/** It is large in this step for the last time. */
		bool bPutAway = false;
		/** The steps the mark of where she is glows by. */
		uint32 Steps = 0;
		uint32 Raised = 0;
	};

	/** The signs over the doors of a stage, and what is told of the one she stands at. */
	class FClassicDoorSigns
	{
	public:
		struct FSign
		{
			float X = 0.0f;
			/** The line and the hint it has for one who stands there. */
			int32 Line = 0, Hint = 0;
			bool bGate = false;
			Simulation::FSprite Sprite, Glow;
		};

		static constexpr std::string_view GlowAnimation = "GATE";

		/** `Area` is the number of the one she is in. */
		PSYPHERCORE_API FClassicDoorSigns(const FClassicPen& InPen, const FSpriteSheet& InEffects, const Simulation::FClassicZoneWalk& Walk, int32 Area);

		/** The sign she stands at (none: null). */
		PSYPHERCORE_API const FSign* At(float X) const;
		const std::vector<FSign>& Signs() const { return All; }
		/** Over the ground at each door; `bShown` while nothing else is. */
		PSYPHERCORE_API void Draw(FDisplayList& List, const Simulation::FClassicWorld& World, bool bShown);

	private:
		FClassicPen Pen;
		FSpriteSheet Effects;
		std::vector<FSign> All;
	};
}
