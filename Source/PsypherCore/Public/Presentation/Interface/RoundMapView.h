#pragma once

#include "Presentation/Interface/ItemRingView.h"
#include "Presentation/RoundMapConnections.h"
#include "Presentation/RoundMapDraw.h"
#include "Simulation/MapTreasure.h"
#include "Simulation/Sprites/Sprite.h"

namespace Psypher { class FRoundMemory; class FStageExits; }

namespace Psypher::Presentation
{
	class FKeyLine;

	/** What a round's map is drawn from: the pieces with their picture of the scene's, the round's own tree, its stages'
	 * rewards and what the round remembers, of a character's round by its number. */
	struct FRoundMapSource
	{
		FRoundMapArtwork Art;
		uint32 Picture = 0;
		const FItem& Round;
		std::span<const FRoundRewardMap> Stages;
		const FRoundMemory& Memory;
		int32 Player = 0, Number = 0;
	};

	/** The round's map, while its screen is up: a dark plate over the stage, the stages she knows of and the ways between
	 * them, and an arrow where she stands, faded with a glance; none of it on a stage joined to the round's home or on a
	 * lesson's own round. Or, while the map of the check points is up, smaller about a view that follows the
	 * cursor to the check point it stands at, with her own stage's marked. */
	class FRoundMapView
	{
	public:
		PSYPHERCORE_API FRoundMapView(const FInterfaceArtwork& Artwork, FRoundMapSource InSource);

		/** She has come to a stage, by its place among the round's. */
		PSYPHERCORE_API void Enter(std::size_t Stage);
		PSYPHERCORE_API void Follow(const FInterfaceFrame& Frame, FKeyLine& ButtonLine);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		PSYPHERCORE_API void Step();

		/** What she knows of the round marked anew. */
		void Refresh(const FRefinedPlayer& Player);
		/** The stages and the ways between them queued in a view of theirs, whose looks are set. */
		void Queue(FDisplayList& List, FRoundMapDrawSettings How);
		const FRoundMapSource& Drawn() const { return Source; }
		/** The stage she is on, by its place among the round's; it as the round's map has it. */
		std::size_t Current() const { return Here; }
		const FMapStageFields& StageFields() const { return Source.Stages[Here].Map; }
		/** The place on the map of one on her stage, and the turn there of a body that faces a way: round the stage's
		 * circle, on one that loops. */
		std::array<float, 2> PlaceOf(const std::array<float, 2>& Place) const;
		float HeadingOf(const std::array<float, 2>& Place, float Facing) const;

	private:
		void FollowCheckPoints(const FInterfaceFrame& Frame, FKeyLine& ButtonLine, bool bBegins);
		/** The arrow at her place on the stage, along the way she faces. */
		void PointArrow(const FRefinedPlayer& Player);
		/** A stage's check point on the map (none: it has none). */
		std::optional<std::array<float, 2>> CheckPointPlace(const FStageExits& Exits, std::size_t Stage) const;

		const FRoundMapSource Source;
		const FSpriteSheet Items;
		FRoundMapConnections Connections;
		std::vector<FRoundStageMarker> Stages;
		/** The first reward of each stage. */
		std::vector<Simulation::FSprite> Rewards;
		std::vector<FRoundPortalMarker> Doors;
		FRoundMapPaths Paths;
		FSpriteWidget Arrow;
		std::size_t Here = 0;
		std::array<float, 2> Middle{};
		float Scale = 1.0f;
		uint32 Frames = 0;
		/** How much of it shows. */
		float Alpha = 1.0f;
		bool bUp = false, bHidden = false;
		/** The check points' map: the cursor's picture, the stage it stands at, the view's middle easing toward its check
		 * point, and her own stage's place. */
		FSpriteWidget Cursor;
		std::size_t Pointed = 0;
		std::array<float, 2> Camera{}, Target{}, Start{};
		bool bCheckPoints = false;
		/** The plate stays a frame as the map goes for the check points. */
		bool bDarkOnce = false;
	};
}
