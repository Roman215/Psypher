#pragma once

#include "Games/GameId.h"
#include "Presentation/DisplayList.h"
#include "Presentation/Interface/TextIcons.h"
#include "Simulation/Sprites/Sprite.h"
#include "Text/GameTables.h"

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace Psypher { struct FRefinedParameters; }

namespace Psypher::Presentation
{
	/** What a card comes before: a scene of the story, the home stage she comes to, or another stage of a round. */
	enum class ECardBefore : uint8 { Scene, Home, Stage };

	/** What names a scene of the story, or a stage: the place's picture, the book, the chapter and the figure in it. */
	struct FSceneCard
	{
		std::string Name;
		int32 Book = 0;
		int32 Chapter = 0;
		int32 Figure = 0;
		ECardBefore Before = ECardBefore::Scene;

		friend bool operator==(const FSceneCard&, const FSceneCard&) = default;
	};

	/** The picture of a card's place, among the Refined mode's files. */
	PSYPHERCORE_API std::string SceneCardPicture(const FSceneCard& Card);

	/** A stage as its card is chosen by. */
	struct FCardStage
	{
		int32 Book = 0, Chapter = 0;
		/** The round's home stage, and the kind of map stage it is. */
		bool bHome = false;
		int32 StageType = 0;
		/** The character type of the round's boss on it (none: -1). */
		int32 Boss = -1;
		/** A lesson is played on it. */
		bool bLesson = false;
	};
	/** The card before a stage, or none. */
	PSYPHERCORE_API std::optional<FSceneCard> StageCard(const FCardStage& Stage);

	/** The number of a card's place among the messages that name them (one that has none: the first's). */
	PSYPHERCORE_API int32 CardPlaceNumber(std::string_view Name);
	/** The place's picture has its name in English letters: in this language it stands under the card as well. */
	constexpr bool NamesCards(ELanguage Language) { return Language == ELanguage::Chinese; }
	/** The place's name, and what it is lettered with: the first font. */
	struct FCardCaption
	{
		std::string Words;
		FLettering Letters;
		uint32 Font = 0;
	};

	/** The card before a scene of the story. It stands while the scene is made ready, then draws aside from over it. Before
	 * a stage it plays through by itself: before a home one it then draws near as it fades, the stage seen behind it. */
	class FSceneCardView
	{
	public:
		static constexpr std::string_view AnimationFile = "GUI/REHD_StageName.mbs";
		/** The views' last, over all that the scene shows. */
		static constexpr uint32 View = 0x51;

		/** Its own art, and the interface's. */
		PSYPHERCORE_API FSceneCardView(const FSceneCard& Card, const FSpriteSheet& Art, const FSpriteSheet& Interface,
			const FRefinedParameters& Parameters, ELanguage Language = ELanguage::English, const std::optional<FCardCaption>& Caption = {});
		PSYPHERCORE_API ~FSceneCardView();
		/** Its view set up among a list's, which it stands over. */
		PSYPHERCORE_API static void SetUpView(FDisplayList& List);

		PSYPHERCORE_API void Step();
		/** Drawn, and a step of its animations. */
		PSYPHERCORE_API void Draw(FDisplayList& List);
		/** It has stood long enough to be read. */
		bool HasBeenShown() const { return bShown; }
		/** The scene is ready. */
		void Close() { bClosed = true; }
		bool IsOver() const { return Part == EPart::Over; }
		/** The stage behind it may begin. */
		bool LetsBegin() const { return Part == EPart::Fades || Part == EPart::Over; }
		/** Taken away at once. */
		void End() { Part = EPart::Over; }
		/** The animation one of its parts plays, the card's own first. */
		std::string_view Plays(std::size_t Sprite) const;

	private:
		enum class EPart : uint8 { Stands, DrawsAside, Waits, Leaves, Comes, Rests, Fades, Over };
		/** The card, what it draws aside by, its words, and the sign that all is being read. */
		enum ESprite : std::size_t { Card, Curtain, Book, Chapter, Figure, Frame, Reading, Sprites };

		struct FCaption;

		/** The place's name is to be read now. */
		bool Tells() const;
		/** A step of one before a stage. */
		void StepBeforeStage();
		/** Over a stage seen wider than the original's screen what is drawn next is still that screen's picture: cut at its edges, which move
		 * out as it grows, with black beside it that fades as it does. */
		void KeepToItself(FDisplayList& List) const;

		std::array<Simulation::FSprite, Sprites> Parts;
		ECardBefore Before;
		uint32 Picture;
		uint32 InterfacePicture;
		float LeastTime, MostTime, CurtainTime;
		/** What its scale gains a frame as it rests, and as it fades. */
		float GainResting, GainFading;
		float Scale = 1.0f, Gain = 0.0f;
		EPart Part = EPart::Stands;
		int32 LeavingSteps = 0;
		bool bShown = false;
		bool bClosed = false;
		/** What is left of the card: left, top, right, bottom. */
		std::array<float, 4> Left{};
		std::unique_ptr<FCaption> Caption;
	};
}
