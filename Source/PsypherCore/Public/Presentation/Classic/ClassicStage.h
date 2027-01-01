#pragma once

#include "Formats/ClassicArea.h"
#include "Presentation/FarLanes.h"
#include "Presentation/SpriteSubmission.h"
#include "Simulation/Classic/ClassicSight.h"

#include <optional>
#include <string_view>
#include <vector>

namespace Psypher::Presentation
{
	/** What lies on a Classic drawing: a fog of one colour, and the light its own colours are seen in. */
	struct FClassicShade
	{
		/** 255 without fog, 0 the fog's colour alone. */
		float Clear = 255.0f;
		std::array<uint8, 4> Colour{0, 0, 0, 255};
		std::array<float, 4> Light{1.0f, 1.0f, 1.0f, 1.0f};

		PSYPHERCORE_API void Put(Simulation::FSprite& Sprite, FSpriteLook& Look) const;
	};

	/** A colour of a sprite's given at once, its parts of the unit cut to bytes. */
	PSYPHERCORE_API void SetSpriteColour(Simulation::FSprite& Sprite, std::size_t Which, const std::array<float, 4>& Colour);

	/** The area's number and the letter and figure after it, as its file's name gives them (none: -1). */
	struct FClassicAreaName
	{
		int32 Number = 0;
		int32 Letter = -1;
		int32 Figure = -1;

		PSYPHERCORE_API static FClassicAreaName Of(std::string_view File);
	};

	/** The art an area names, by its files' places there: each file's animations, or its picture. */
	struct FClassicAreaArt
	{
		std::vector<const FSpriteAnimationSet*> Animations;
		std::vector<uint32> Pictures;
	};

	/**
	 * An area of the Classic game as it stands: its lanes' sprites, the light of each place, and where the view is. A
	 * frame goes: `Step` (the light where the view was), the view put to its place, `PlaceViews`, then `Draw`.
	 */
	class FClassicStage
	{
	public:
		/** The views the lanes take from the first on, the ground's lane eight; and those that go with the ground. */
		static constexpr uint32 GroundViews = 8;
		static constexpr std::array<uint32, 3> CopiedViews{0x25, 0x26, 0x27};

		PSYPHERCORE_API FClassicStage(const FClassicArea& Area, FClassicAreaName Name, const FClassicAreaArt& Art);

		/** The middle of what is seen, in the ground's units, and how large. */
		float ViewX = 0.0f;
		float ViewY = 0.0f;
		float Scale() const { return ViewScale; }
		float InverseScale() const { return Inverse; }
		PSYPHERCORE_API void SetScale(float Scale);
		/** What the lanes held to an actor go with: its place (none: they stand still). */
		std::optional<std::array<float, 2>> Held;
		/** What the picture shows of it, of a wider screen or on its way to the view (none: what the view does). The view's still is
		 * which light there is, and what the drawings sound with as they move. */
		std::optional<Simulation::FClassicSight> Picture;

		PSYPHERCORE_API void Step(bool bStill);
		PSYPHERCORE_API void PlaceViews(FDisplayList& List);
		PSYPHERCORE_API void Draw(FDisplayList& List, bool bStill, Simulation::ISpriteEvents* Events = nullptr);
		/** The lanes that were painted for the original's picture alone go on past their ends on a wider one. */
		PSYPHERCORE_API void Extend(FDisplayFrame& Frame);
		/** Where each of them ends: those that stand, and in an area with ends those that pass slower than the ground. The others end nowhere. */
		PSYPHERCORE_API std::vector<FPaintedSpan> EndsOfLanes() const;
		/** Every drawing at its animation's start again. */
		PSYPHERCORE_API void Restart();

		/** The light of the lanes before the ground goes from one to the other (red, green, blue, alpha) in so many steps. */
		PSYPHERCORE_API void FadeNear(const std::array<uint8, 4>& From, const std::array<uint8, 4>& To, float Steps);
		/** The same of the lanes behind the ground. */
		PSYPHERCORE_API void FadeFar(const std::array<uint8, 4>& From, const std::array<uint8, 4>& To, float Steps);
		/** How deep the haze of either's is, going likewise (1: as the area has it); it moves on while a light does. */
		PSYPHERCORE_API void FadeNearHaze(float From, float To, float Steps);
		PSYPHERCORE_API void FadeFarHaze(float From, float To, float Steps);

		/** The shade the actors take at a place they have come to from another (none: no span sets it). */
		PSYPHERCORE_API bool ActorShade(float X, float LastX, FClassicShade& Into) const;
		/** The ground's width, about which places go round (a few areas have no ground's lane, and go round nowhere). */
		float GroundWidth() const { return GroundLane ? Lanes[*GroundLane].Width : WidthWithoutGround; }
		/** A place brought within half the ground's width of the view's. */
		PSYPHERCORE_API float Around(float X) const;
		/** The view of the things on the ground: its lane's first. */
		uint32 GroundView() const { return GroundLane ? Lanes[*GroundLane].View : 0; }
		const FClassicArea& Area() const { return *Record; }

	private:
		struct FPart
		{
			const FAreaPart* Record = nullptr;
			Simulation::FSprite Sprite;
			/** One that moves only while it is seen, as a wider screen shows it: that sees it sooner and longer (none: as it is). */
			std::optional<Simulation::FSprite> Wider;
			FSpriteLook Look;
			uint32 Picture = 0;
			float X = 0.0f;
			float Y = 0.0f;
			/** What it covers about its place: left, top, right, bottom. */
			std::array<float, 4> Extent{};
			int32 Wait = 0;
		};

		struct FLane
		{
			const FAreaLane* Record = nullptr;
			uint32 View = 0;
			float Width = 0.0f;
			/** Where the view is in the lane's own units. */
			float X = 0.0f;
			float Y = 0.0f;
			/** Where the middle of the picture is in them across. */
			float PictureX = 0.0f;
			std::array<float, 4> Tint{1.0f, 1.0f, 1.0f, 1.0f};
			/** How much of its shade's fog the lane shows: none in an area just come to, all once a scene has ended in it
			 * (the spot put right). */
			float Haze = 0.0f;
			FClassicShade Shade;
			std::vector<FPart> Parts;
		};

		static constexpr float WidthWithoutGround = 600.0f;

		static FPart MakePart(const FAreaLane& Lane, const FAreaPart& Record, uint32 View, const FClassicAreaArt& Art);
		bool Sees(const FLane& Lane, const FPart& Part, float X) const;
		/** A lane drawn three times side by side, in the areas whose skies are narrower than the view's way. */
		bool IsTripled(const FLane& Lane) const;
		/** The parts of the sixth area's farther floor that are drawn over its others at the area's seam. */
		std::size_t SeamParts(const FLane& Lane) const;
		void DrawPart(FDisplayList& List, const FLane& Lane, FPart& Part) const;
		void DrawTripled(FDisplayList& List, const FLane& Lane, FPart& Part) const;
		/** On a wider screen: a part each time it is seen as its lane goes round (never: false). */
		bool DrawRepeated(FDisplayList& List, const FLane& Lane, FPart& Part) const;
		/** Of the copies in a tripled lane the one to the right lies over the others, and not the one to the left. */
		bool IsRightOver() const { return Name.Number == 3 || Name.Number == 19; }
		/** Its lane stands whatever the view does, or goes with an actor. */
		static bool Stands(const FLane& Lane) { return Lane.Record->FactorX == 0.0f; }
		void Light(const FLane& Lane, const FPart& Part, Simulation::FSprite& Sprite, FSpriteLook& Look) const;
		bool BlendShade(float X, float LastX, const FAreaShadeSpan& Span, FClassicShade& Into) const;

		const FClassicArea* Record;
		FClassicAreaName Name;
		std::vector<FLane> Lanes;
		std::optional<std::size_t> GroundLane;
		std::vector<FClassicShade> Shades;
		/** Where the lanes end, found as a wider picture first shows them. */
		std::vector<FPaintedSpan> Ends;
		float LastViewX = 0.0f;
		float ViewScale = 1.0f;
		float Inverse = 1.0f;
		struct FFade
		{
			std::array<float, 4> From{};
			std::array<float, 4> To{};
			float Steps = 0.0f;
			float Gone = 0.0f;

			/** Where it is, then a step on (none: it is over). */
			std::optional<std::array<float, 4>> Step(bool bStill);
		};
		static FFade TintFade(const std::array<uint8, 4>& From, const std::array<uint8, 4>& To, float Steps);
		FFade Near;
		FFade Far;
		FFade NearHaze;
		FFade FarHaze;
	};
}
