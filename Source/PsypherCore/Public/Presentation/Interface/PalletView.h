#pragma once

#include "Presentation/Interface/ItemRingView.h"
#include "Simulation/Interface/ItemPallet.h"

#include <span>

namespace Psypher::Presentation
{
	/**
	 * The places of a pallet with the items laid on them. One newly laid comes flying from the front of the bag's view,
	 * one taken back falls away fading; its place stays empty meanwhile.
	 */
	class FPalletPlaces
	{
	public:
		/** The places are parts of Carrier's, each icon drawn at a scale. */
		PSYPHERCORE_API FPalletPlaces(const FInterfaceArtwork& Artwork, FWidget& Carrier, std::size_t Count, float InScale);

		void Put(std::size_t Index, const std::array<float, 2>& At) { Places[Index]->Position = At; }
		/** One frame of a pallet's, Shown its items by their places. */
		PSYPHERCORE_API void Follow(const FItemPallet& Pallet, std::span<const FShownItem> Shown, const FIconPlace& Front,
			uint32 Clock);
		/** The icons in flight, over all the pallet. */
		PSYPHERCORE_API void Draw(FDisplayList& List);

	private:
		struct FFlight
		{
			FItemIcon* Icon = nullptr;
			FIconPlace From, To;
			float LastAlpha = 255.0f;
			int32 Left = 0;
		};

		FWidget& Carrier;
		const float Scale;
		std::vector<FItemIcon*> Places;
		std::vector<FShownItem> Last;
		FWidget InFlight;
		std::vector<FFlight> Flights;
	};

	/** One of the pallets that come up beside the view of her bag: the seeds', the food's or the accessories'. */
	class FPalletView
	{
	public:
		enum class EKind : uint8 { Seeds, Food, Accessories };

		PSYPHERCORE_API FPalletView(const FInterfaceArtwork& Artwork, EKind InKind);

		/** One frame, after the stage's logic; Front is where the bag's view shows its front item. */
		PSYPHERCORE_API void Follow(const FItemPallet& Pallet, const FIconPlace& Front, const FInterfaceFrame& Frame);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		PSYPHERCORE_API void Step();

	private:
		void FollowNeed(const FItemPallet& Pallet, const FInterfaceFrame& Frame);

		const EKind Kind;
		FWidget Root;
		FSpriteWidget& Panel;
		FPalletPlaces Places;
		/** What the seeds need of her stock to grow. */
		FSpriteWidget& NeedBack;
		FTextWidget &NeedName, &Need;
	};
}
