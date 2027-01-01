#pragma once

#include "Games/GameId.h"
#include "Presentation/Classic/ClassicPanels.h"
#include "Simulation/Classic/ClassicActor.h"

#include <optional>
#include <string>
#include <vector>

namespace Psypher::Presentation
{
	/**
	 * What the Classic game covers the screen with while it makes a place ready: the sign of a book; the same with her who is played
	 * going by under it, from one stage to another; or the card that names a place. It stays until it is asked to go and has gone.
	 */
	class FClassicCard
	{
	public:
		static constexpr std::string_view TitleAnimation = "STAGENAME";

		/** What comes after it, each with a sign of its own. */
		enum class EBefore : uint8 { Battle, Home, Scene };
		/** A place as its card names it: its picture's name, the book, the chapter and the act. */
		struct FPlace
		{
			std::string Name;
			int32 Book = 0, Chapter = 0, Act = 0;
			EBefore Before = EBefore::Battle;
			ELanguage Language = ELanguage::English;
		};
		/** Who goes by: her art, and the animation of her gait. */
		struct FGoesBy
		{
			Simulation::FClassicArt Art;
			int32 Animation = 0;
		};

		PSYPHERCORE_API explicit FClassicCard(const FClassicPen& InPen);
		PSYPHERCORE_API FClassicCard(const FClassicPen& InPen, const FGoesBy& Who);
		/** `Art` is the place's own; `bNamed`: what it says is told in the player's language under it. */
		PSYPHERCORE_API FClassicCard(const FClassicPen& InPen, const FPlace& Place, const FSpriteSheet& Art, bool bNamed);

		/** The picture and the animations of a place's card, among the Classic mode's files. */
		static std::string ArtOf(const std::string& Name, ELanguage Language) { return Language == ELanguage::Japanese ? Name : "US_" + Name; }

		/** Asked in each step until it is gone: true then. */
		PSYPHERCORE_API bool Leave();
		/** `bPasses`: it is not waited for. */
		PSYPHERCORE_API void Step(bool bPasses);
		PSYPHERCORE_API void Draw(FDisplayList& List);

		bool IsGone() const { return Part == EPart::Gone; }
		/** All in the area stands still under it. */
		bool Holds() const { return Kind == EKind::Place && Part != EPart::Gone; }

	private:
		enum class EKind : uint8 { Sign, GoesBy, Place };
		enum class EPart : uint8 { Comes, Passes, Stands, Leaves, Gone };

		void Enter(EPart To)
		{
			Part = To;
			Steps = 0;
		}
		/** How light what it shows is now. */
		uint8 Light() const;

		FClassicPen Pen;
		EKind Kind;
		EPart Part = EPart::Comes;
		int32 Steps = 0;
		/** The steps it has been there. */
		int32 Age = 0;
		std::vector<Simulation::FSprite> Signs;
		/** The place's own picture, behind one of the signs' and before the rest. */
		std::optional<Simulation::FSprite> Own;
		uint32 OwnPicture = 0;
		std::optional<FClassicPen::FWords> Caption;
		Simulation::FClassicPicture Passer;
		float PasserX = 0.0f;
	};
}
