#pragma once

#include "Presentation/DisplayList.h"
#include "Presentation/Interface/ItemWidget.h"
#include "Presentation/ViewDraw.h"
#include "Simulation/PortOptions.h"

#include <array>
#include <vector>

namespace Psypher
{
	class FItemMenu;
	class FItemRing;
	class FRefinedObjects;
	class FRefinedPlayer;
	class FStageScreens;
}

namespace Psypher::Presentation
{
	class FCategoryPanel;
	class FButtonHelpList;

	/** The views as the picture before was drawn, to carry a place of the stage's onto the interface. */
	class FInterfaceViews
	{
	public:
		PSYPHERCORE_API void Take(const FDisplayList& List);
		/** A place of one view where another shows it. */
		PSYPHERCORE_API std::array<float, 2> Carry(std::array<float, 2> Place, uint32 From, uint32 To) const;
		/** How much farther out than on the original's picture the gauges at its sides stand, in the units they are placed in. */
		PSYPHERCORE_API float Beside(EHudArea Area) const;
		/** How far the window's left edge lies past the original picture's, in a view's own units: none on a picture no wider. */
		PSYPHERCORE_API float PastEdge(uint32 View) const;
		/** The left top and the right bottom of all the window shows, where a view has them. */
		PSYPHERCORE_API std::array<std::array<float, 2>, 2> Corners(uint32 View) const;

	private:
		std::vector<Simulation::FMatrix44> Pixels;
		FScreenSpan Screen;
	};

	/** What a screen of the interface is drawn from in a frame: the stage, the player on it and the views. */
	struct FInterfaceFrame
	{
		const FRefinedPlayer& Player;
		const FRefinedObjects& Objects;
		const FStageScreens& Screens;
		const FInterfaceViews& Views;
		/** The view the stage's bodies are drawn in, and the one hers is. */
		uint32 StageView, PlayerView;
	};

	/**
	 * The item ring as it stands over her hand: its items round it with the chosen one before the others, the chosen
	 * one's name over it and the buttons it takes beside it, and the rings there are with the name of the one shown.
	 */
	class FItemRingView
	{
	public:
		PSYPHERCORE_API explicit FItemRingView(const FInterfaceArtwork& Artwork);
		PSYPHERCORE_API ~FItemRingView();

		/** One frame of a menu's ring, after the stage's logic. */
		PSYPHERCORE_API void Follow(const FItemMenu& Menu, const FInterfaceFrame& Frame);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		PSYPHERCORE_API void Step();
		/** Where the item at its front was last shown. */
		const FIconPlace& Front() const { return FrontPlace; }

	private:
		static constexpr std::size_t MostItems = 10;

		void FollowFades(const FItemRing& Ring);
		/** How far it stands from her hand, to lie on the screen whole. */
		std::array<float, 2> Inward(const FItemRing& Ring, const FInterfaceFrame& Frame, std::array<float, 2> Hand) const;
		void FollowItems(const FItemMenu& Menu, const FInterfaceFrame& Frame, std::array<float, 2> Hand, std::array<float, 2> In);
		void FollowName(const FItemMenu& Menu, const FInterfaceFrame& Frame);

		const FInterfaceArtwork& Artwork;
		FWidget Root;
		std::array<FItemWidget*, MostItems> Items{};
		FButtonHelpList& Help;
		std::unique_ptr<FCategoryPanel> Panel;
		FNamePlate Name;
		FIconPlace FrontPlace;
		/** The fade it is in: shown or not. */
		bool bShown = false;
		/** It has stood still since it opened, as its name waits for. */
		bool bSettled = false;
		/** Its screen is held whole: nothing of it runs or is drawn. */
		bool bHeld = false;
	};
}
