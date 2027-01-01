#pragma once

#include "Presentation/Interface/RoundMapView.h"
#include "Presentation/Interface/SpriteWidget.h"
#include "Presentation/Interface/StageCockpit.h"
#include "Presentation/Interface/TextWidget.h"
#include "Presentation/Interface/TimedWidget.h"

#include <vector>

namespace Psypher::Presentation
{
	/**
	 * The round's map in a window of the cockpit, dim about the place she stands at; in a battle about its stage, with
	 * the grade the battle stands at and the time it is to be won in; and where a battle has closed round her, her stage
	 * alone with a mark for each foe.
	 */
	class FSmallMap final : public FTimedWidget, public ICockpitGauge
	{
	public:
		explicit FSmallMap(const FInterfaceArtwork& InArtwork);

		/** The map of the round entered (none: it is left). */
		void SetRound(FRoundMapView* Round);
		void Follow(const FCockpitFrame& Frame) override;

	protected:
		void DrawOwn(FDisplayList& List, const FPlaced& At) override;
		void StepOwn() override;

	private:
		struct FFoe
		{
			FRoundStageIcon Icon;
			FItemColour Tint;
		};
		/** What the marks on it were last made by: the stage, the battles won, and what she carries. */
		struct FKnown
		{
			std::size_t Stage = 0;
			uint32 Won = 0, Carried = 0;
			bool operator==(const FKnown&) const = default;
		};
		void MarkFoes(const FRefinedObjects& Objects);
		void FollowScore(const FCockpitFrame& Frame);
		void DrawScore(FDisplayList& List, uint8 Opacity);

		const FInterfaceArtwork& Artwork;
		FRoundMapView* Map = nullptr;
		std::optional<FKnown> Known;
		std::array<float, 2> Size{};
		float Magnified = 1.0f, ScoreShown = 1.0f;
		/** The place of the map it is drawn about, and how far aside of its window's middle that stands. */
		std::array<float, 2> Middle{};
		float Aside = 0.0f;
		bool bDrawn = false, bAlone = false;
		std::vector<FFoe> Foes;
		FSpriteWidget Arrow;

		/** The battle's score nearing what it comes to, its grade, and the way from that to the next, in hundredths. */
		bool bScored = false;
		float Score = 0.0f;
		uint32 Grade = 0, TimeLeft = 0;
		FSpriteWidget GradeGauge, TimePlate;
		FTextWidget Time;
	};
}
