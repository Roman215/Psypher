#pragma once

#include "Presentation/Interface/ItemRingView.h"
#include "Simulation/Interface/ItemMenu.h"

namespace Psypher::Presentation
{
	/** The rings there are, over the ring's items: a sign for each, the one shown beating, and its name between the two
	 * buttons that change it. */
	class FCategoryPanel
	{
	public:
		/** How far it reaches up from its place, and to its sides with as many signs as it has. */
		static constexpr float Up = 34.0f;
		static float Across(const FItemRing& Ring, const FRefinedParameters& Parameters);
		explicit FCategoryPanel(const FInterfaceArtwork& Artwork);

		/** It opens once the ring runs and closes with it, but for a ring of keys, which has none; Hand is the place the
		 * ring stands about. */
		void Follow(const FItemRing& Ring, const FInterfaceFrame& Frame, std::array<float, 2> Hand);
		static bool GoesWith(const FItemRing& Ring) { return Ring.Listing != EMenuMode::Keys; }
		static std::array<float, 2> PlaceOver(std::array<float, 2> Hand, const FInterfaceFrame& Frame);
		void Draw(FDisplayList& List) { Root.Draw(List); }
		void Step() { Root.Step(); }

	private:
		enum class EState : uint8 { Closed, Opening, Open, Closing };
		void Begin(EState Next, int32 Animation, const FRefinedPlayer& Player);
		void FollowSigns(const FItemRing& Ring, const FRefinedParameters& Parameters);

		const FInterfaceArtwork& Artwork;
		FWidget Root;
		FSpriteWidget& Backing;
		FWidget& Words;
		FTextWidget &Name, &Before, &After;
		FWidget &Signs, &Row;
		FSpriteWidget& Cursor;
		std::vector<FSpriteWidget*> Kinds;
		EState State = EState::Closed;
		uint32 Age = 0;
	};

	/** The buttons a view of her bag takes and what each does, one below the other. */
	class FButtonHelpList final : public FWidget
	{
	public:
		/** How far it reaches to either side of its place, in its widest form. */
		static constexpr float Left = 47.0f, Right = 62.0f;

		explicit FButtonHelpList(const FInterfaceArtwork& InArtwork);

		void Show(const std::vector<FItemMenu::FButtonHelp>& Lines, const FRefinedParameters& Parameters);

	private:
		struct FLine
		{
			FWidget* Group;
			FSpriteWidget* Plate;
			FTextWidget *Button, *Action;
		};

		const FInterfaceArtwork& Artwork;
		std::vector<FLine> Made;
	};
}
