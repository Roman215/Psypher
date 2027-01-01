#pragma once

#include "Presentation/Interface/SpriteWidget.h"
#include "Presentation/Interface/TextWidget.h"

namespace Psypher
{
	struct FInventoryItem;
}

namespace Psypher::Presentation
{
	/** An item as an icon shows it. */
	struct FShownItem
	{
		int32 Item = 0;
		int32 Grade = 0;
	};

	/** An item's picture; all of them play by the game's one clock. */
	class FItemIcon final : public FSpriteWidget
	{
	public:
		explicit FItemIcon(const FInterfaceArtwork& Artwork) : FSpriteWidget(Artwork.Items, -1) {}

		PSYPHERCORE_API void Show(int32 Item, int32 Grade, uint32 Clock);
	};

	/** Where an icon stands on the interface, and how large. */
	struct FIconPlace
	{
		std::array<float, 2> Position{};
		float Scale = 1.0f;
	};

	/** A part that shows an item of a bag's: its picture on a plate, how many there are of a stack, and a mark when she
	 * wears it. */
	class FItemWidget final : public FWidget
	{
	public:
		PSYPHERCORE_API explicit FItemWidget(const FInterfaceArtwork& Artwork);

		/** The record shown this frame (none: the plate alone); the items' pictures all play by the game's one clock. Where so
		 * many of an item may lie together, a count that has reached it is coloured as a full stack's. */
		PSYPHERCORE_API void Show(const FInventoryItem* Record, bool bWorn, uint32 Clock, bool bFull = false);
		/** The picture whitened by so much of 255. */
		void Whiten(uint8 Amount) { Item.Whiten(Amount); }

	private:
		FSpriteWidget& Plate;
		FItemIcon& Item;
		FSpriteWidget& Mark;

	public:
		/** How many there are, placed by whoever shows the item. */
		FTextWidget& Count;
	};

	/** How many portions a food eaten in several has when it is whole; 0, it is eaten at once. */
	int32 WholePortions(int32 ItemNumber);
	/** An item's name as the interface writes it, with the portions left of a food eaten in several. */
	PSYPHERCORE_API std::string ItemLabel(int32 Item, const FInterfaceArtwork& Artwork);

	/** A plate with an item's name on it, as wide as the name needs. */
	class FNamePlate final : public FWidget
	{
	public:
		/** Where its name stands: about its place, or reaching from it to a side. */
		enum class EForm : uint8 { Centred, Aside };

		PSYPHERCORE_API explicit FNamePlate(const FInterfaceArtwork& Artwork);

		PSYPHERCORE_API void SetName(std::string_view Text, bool bFacesLeft, EForm InForm = EForm::Centred);
		/** Other words on it as it stands, its width left as it was. */
		void Reword(std::string_view Text) { Name.SetText(Named = Text); }
		/** It does not stand open: its plate unfolds from now on, its name coming in on it, so far seen. */
		PSYPHERCORE_API void Unfold(uint8 InNameOpacity = 0xFF);
		/** Its plate has unfolded; and how far its name is seen on it. */
		bool StandsOpen() const { return Unfolding < 0 || Plate.Over(); }
		void SetNameOpacity(uint8 InNameOpacity) { Name.Colour.FadeAlphaTo(InNameOpacity, 0); }

	protected:
		void StepOwn() override;

	private:
		FSpriteWidget& Plate;
		FTextWidget& Name;
		std::string Named;
		bool bFacedLeft = false;
		EForm Form = EForm::Centred;
		/** The frames it has been unfolding (none: it stands open), and how far its name comes in. */
		int32 Unfolding = -1;
		uint8 NameOpacity = 0xFF;
	};
}
