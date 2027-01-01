#pragma once

#include "Presentation/ScissorDraw.h"
#include "Presentation/ShapeDraw.h"
#include "Presentation/SpriteDraw.h"
#include "Presentation/TextDraw.h"
#include "Simulation/Sprites/SpriteTrack.h"

#include <array>
#include <map>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

namespace Psypher::Presentation
{
	inline constexpr std::size_t DisplayViewCount = 83;

	/** How far across the picture goes, in pixels of a screen 1080 high: as far as the original's, or farther on a wider one; and how
	 * much of that, about its middle, there is something to show in: what is beside it stays black. */
	struct FScreenSpan
	{
		static constexpr float Usual = 1920.0f;
		float Width = Usual, Shown = Usual;

		bool IsWide() const { return Width != Usual; }
		/** What goes across the original's screen, widened as this one is. */
		float Across(float OfUsual) const { return OfUsual * Width / Usual; }
		bool operator==(const FScreenSpan&) const = default;
	};

	enum class ERenderTarget : uint8
	{
		Frame,
		Stage,
	};

	struct FSnapshotItem
	{
		FTextureReference Destination;
		/** The rectangle requested by the game, in screen pixels. */
		std::array<int16, 4> Rectangle{};
		/** Only what is drawn after it in the same frame is drawn from it. */
		bool bForFrame = false;
	};

	/**
	 * The screen taken into a copy that what follows is drawn into, or the copy laid over the screen again, through two
	 * tone curves one after the other when it has them; what follows then is drawn on the screen. A blank copy begins
	 * black instead; a copy subtracted leaves the screen less by its colour, its alpha unread.
	 */
	struct FScreenPassItem
	{
		enum class EPass : uint8
		{
			Take,
			GiveBack,
			Blank,
			Subtract,
		};
		EPass Pass = EPass::Take;
		std::optional<FToneCurves> ToneCurves;
	};

	using FDisplayItem = std::variant<FSpriteDrawItem, FTextDrawItem, FShapeDrawItem, FScissorItem, ERenderTarget,
		FSnapshotItem, FScreenPassItem>;

	struct FDisplayView
	{
		FViewSettings Settings;
		std::vector<FDisplayItem> Items;
	};

	/** A finished frame owns its transient drawing data. Sprite animation resources must outlive its draw. */
	class FDisplayFrame
	{
	public:
		FDisplayFrame() = default;
		FDisplayFrame(FDisplayFrame&&) = default;
		FDisplayFrame& operator=(FDisplayFrame&&) = default;

		const std::array<FDisplayView, DisplayViewCount>& Views() const { return OrderedViews; }
		const FScreenSpan& Screen() const { return Span; }
		/** A picture is kept of it that frames to come are drawn from: it is to be drawn, however many are due. */
		bool KeepsPicture() const { return bKeepsPicture; }

		/** A view of another frame's taken over, in this one's place for it. */
		PSYPHERCORE_API void TakeView(FDisplayFrame&& Other, uint32 View);

		/** What a view draws goes on past two places across it, in the view's units, as a mirror there would show it. */
		PSYPHERCORE_API void MirrorBeyond(uint32 View, float Left, float Right);
		/** What a view draws at one side of the screen's middle goes out as far as a wider picture does. */
		PSYPHERCORE_API void MoveToSides(uint32 View);
		/** Each item of a view's that fills the original's screen across goes on to a wider one's edges: a band drawn out from its ends,
		 * a picture of the whole screen as mirrors there would show it. So do sprites that one edge cuts off, if they are to. */
		PSYPHERCORE_API void RunOn(uint32 View);

	private:
		friend class FDisplayList;
		friend class FFrameMotion;
		bool bKeepsPicture = false;
		FScreenSpan Span;
		std::array<FDisplayView, DisplayViewCount> OrderedViews;
		std::vector<std::vector<FTextGlyph>> Glyphs;
		std::vector<std::vector<FShapeVertex>> Vertices;
	};

	/** What a figure does drawn in other drawings, which are its own frame for frame: play goes by its own all the same. */
	struct FCostume
	{
		const FSpriteAnimationSet* Of = nullptr;
		const FSpriteAnimationSet* Drawn = nullptr;
		/** What the parts' texture numbers name there. */
		std::array<FTextureReference, 8> Textures{};
	};

	class PSYPHERCORE_API FDisplayList
	{
	public:
		FDisplayList() = default;
		FDisplayList(const FDisplayList&) = delete;
		FDisplayList& operator=(const FDisplayList&) = delete;

		/** Persistent view settings. FinishFrame takes their value after the last item is queued. */
		std::array<FViewSettings, DisplayViewCount> Settings;
		/** The screen the views are set for. */
		FScreenSpan Screen;
		/** Worn by whatever sprite is of its set. */
		std::optional<FCostume> Costume;

		/** A missing view receives nothing. Negative layers share layer zero. */
		bool Queue(uint32 View, int32 Layer, int32 Priority, FDisplayItem Item);

		/** Submit several placements of one shape, storing its vertices once for the finished frame. */
		bool QueueShapeInstances(uint32 View, int32 Layer, int32 Priority, FShapeDrawItem Item,
			std::span<const Simulation::FMatrix44> Placements);

		/** Queue a posed track on its chosen view and layer, with the sprite's sorting rule. */
		bool QueueSprite(const Simulation::FSpriteTrack& Track, uint32 SpriteFlags, FSpriteDrawItem Item);

		/** Takes the queued items in drawing order and leaves the list ready for the next frame. */
		FDisplayFrame FinishFrame();

	private:
		struct FLayer
		{
			std::vector<FDisplayItem> Items;
			std::vector<int32> Priorities;
		};
		std::map<std::pair<uint32, int32>, FLayer> Layers;
		std::vector<std::vector<FTextGlyph>> Glyphs;
		std::vector<std::vector<FShapeVertex>> Vertices;
	};
}
