#pragma once

#include "Presentation/Interface/ItemRingView.h"
#include "Presentation/Interface/NumberWidget.h"
#include "Presentation/Interface/ShapeWidget.h"
#include "Simulation/Interface/ResultsScreen.h"

#include <array>
#include <vector>

namespace Psypher::Presentation
{
	class FKeyLine;

	/** A line of what a battle was scored for: its name with how often or how much, and its points. */
	class FScoreLine final : public FWidget
	{
	public:
		FScoreLine(const FInterfaceArtwork& InArtwork, float PointsX);

		void Show(const FResultsScreen::FLine& Line, float MostNameWidth);

	private:
		const FInterfaceArtwork& Artwork;
		FTextWidget &Name, &Points;
	};

	/**
	 * A battle's results beside her, as their screen brings them up: the time and her longest chain, the lines that were
	 * scored rolling by behind two plates, the score, what each grade asks, the grade, the treasures and the coins; and the
	 * page that lists the lines, which she turns to.
	 */
	class FResultsView
	{
	public:
		PSYPHERCORE_API explicit FResultsView(const FInterfaceArtwork& InArtwork);

		PSYPHERCORE_API void Follow(const FResultsScreen& Screen, const FInterfaceFrame& Frame, FKeyLine& ButtonLine);
		void Draw(FDisplayList& List) { Root.Draw(List); }
		void Step() { Root.Step(); }

	private:
		static constexpr std::size_t Asked = 4, MostTreasures = 3, Coins = 5;

		/** What stands on each page, in the order it is drawn. */
		void MakeScorePage();
		void MakeMainPage();
		void FollowScorePage(const FResultsScreen& Screen, const FRefinedParameters& Parameters);
		void FollowMainPage(const FResultsScreen& Screen, const FInterfaceFrame& Frame);
		/** What she was given beside the score. */
		void FollowRewards(const FResultsScreen& Screen, const FInterfaceFrame& Frame);
		/** The button that turns the page, where the language's words leave it room. */
		void PlaceButton(FTextWidget& Button, std::size_t Place, const FRefinedParameters& Parameters) const;

		const FInterfaceArtwork& Artwork;
		FWidget Root;
		FSpriteWidget& Back;

		FWidget& ScorePage;
		FSpriteWidget* Plate = nullptr;
		FNumberWidget* PageScore = nullptr;
		FTextWidget* PageButton = nullptr;
		FWidget* Heads = nullptr;
		std::array<FTextWidget*, 2> Headings{};
		FWidget* Lines = nullptr;
		std::vector<FScoreLine*> Listed;

		FWidget& MainPage;
		FSpriteWidget* Panel = nullptr;
		FTextWidget* MainButton = nullptr;
		FWidget* Told = nullptr;
		FWidget* Time = nullptr;
		std::array<FNumberWidget*, 3> TimeParts{};
		FNumberWidget* Chain = nullptr;
		FWidget* AskedList = nullptr;
		std::array<FNumberWidget*, Asked + 1> AskedScores{};
		FWidget* TreasureList = nullptr;
		std::array<FItemIcon*, MostTreasures> Treasures{};
		FWidget* CoinList = nullptr;
		struct FCoin
		{
			FItemIcon* Icon;
			FTextWidget* Count;
		};
		std::array<FCoin, Coins> CoinIcons{};
		std::array<FBoxWidget*, 2> Mats{};
		FNumberWidget* Score = nullptr;
		FWidget* Rolling = nullptr;
		std::vector<FScoreLine*> Rolled;
		FSpriteWidget* Grade = nullptr;
	};
}
