#pragma once

#include "Presentation/Interface/InterfaceArtwork.h"
#include "Presentation/Interface/Widget.h"

#include <memory>

namespace Psypher
{
	class FRefinedObjects;
	class FRefinedPlayer;
	class FStageScreens;
}

namespace Psypher::Presentation
{
	struct FCockpitFrame;
	class FBossBars;
	class FFoeLists;
	class FHintBubbles;
	class FMainGauge;
	class FRoundMapView;
	class FSmallGauges;
	class FSmallMap;
	class FStageRadar;
	class FStateIcons;

	/** A part of the cockpit that follows the stage. */
	class ICockpitGauge
	{
	public:
		virtual ~ICockpitGauge() = default;
		/** One frame's reading of the stage, before it is drawn. */
		virtual void Follow(const FCockpitFrame& Frame) = 0;
	};

	/**
	 * The stage's gauges over the picture: her hit points, POW, phozon points and level; her phozons, her purse and her
	 * bag; the states and blessings upon her; Oswald's power; the bosses' bars and the foes told of; the radar and the
	 * round's map; and, on the stage itself, the small gauges and the guards', the name of the item in her reach, her
	 * experience over her head and the hints.
	 */
	class FStageCockpit
	{
	public:
		PSYPHERCORE_API explicit FStageCockpit(const FInterfaceArtwork& Artwork);
		PSYPHERCORE_API ~FStageCockpit();

		/** The scale of the picture's own gauges. */
		static constexpr float Magnified = 0.8f;

		/** She comes to a stage: it stays away a while, and nothing of the last one's is left on it. */
		PSYPHERCORE_API void EnterStage();
		/** One frame, after the stage's logic. What stands at the picture's sides stands so much farther out, as a wider picture
		 * has them. */
		PSYPHERCORE_API void Update(const FRefinedPlayer& Player, const FRefinedObjects& Objects,
			const FStageScreens& Screens, float Beside = 0.0f);
		/** Her gauge, the states, the bosses' bars and the small gauges are Classic's, not its own. */
		PSYPHERCORE_API void GiveWay(bool bToClassic);
		/** How much of her gauge is seen. */
		uint8 HerOpacity() const;
		/** What of it a menu hides while the rest is seen: all that stands on the stage and the maps, or the maps, the name and the hints. */
		void Hide(bool bStage, bool bMaps);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		/** The frame's last pass. */
		PSYPHERCORE_API void Step();
		FStageRadar& StageRadar() { return Radar; }
		/** Gone whole this frame: what else is seen through its windows goes with it. */
		bool Away() const { return Root.bHidden; }
		/** The map of the round entered (none: it is left). */
		void SetRoundMap(FRoundMapView* Map);

	private:
		/** The side of the picture a gauge stands at. */
		enum class ESide : int8 { Left = -1, Middle = 0, Right = 1 };
		/** A gauge, the part it is (kept by the one that carries it) and the parameters its place is read from. */
		struct FGauge
		{
			ICockpitGauge* Gauge;
			FWidget* Part;
			std::size_t Place;
			ESide Side = ESide::Middle;
		};

		/** A gauge made within a group. */
		template <typename T>
		T& Make(FWidget& Group, const FInterfaceArtwork& Artwork, std::size_t Place, ESide Side);

		/** The picture's own gauges with their groups at its top and bottom, and what stands on the stage. */
		FWidget Root, Stage;
		FWidget &Top, &Bottom;
		std::vector<FGauge> Gauges;
		FStageRadar& Radar;
		FSmallMap& RoundMap;
		FFoeLists* Foes = nullptr;
		FMainGauge* Hers = nullptr;
		FStateIcons* States = nullptr;
		FBossBars* Bosses = nullptr;
		FSmallGauges* Small = nullptr;
		FHintBubbles* Hints = nullptr;
		/** What stands on the stage, each by its own rule, gone with the picture's; and the guards' gauges, which stay but
		 * while the cockpit is put away. These and the name of the item in her reach stand still meanwhile. */
		std::vector<FGauge> OnStage;
		FGauge Guards{}, ItemName{};
		/** The frames before it first shows. */
		int32 Waits;
	};
}
