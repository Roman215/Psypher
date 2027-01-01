#pragma once

#include "Simulation/Interface/InterfaceScreen.h"
#include "Simulation/Objects/Attic.h"

#include <array>

namespace Psypher
{
	class FLessons;

	/** What the player's panel tells of her, as it is written: her figures, her stocks and her money. */
	struct FPlayerFigures
	{
		/** Her level as it is told (from 1), her hit points (with what her accessories keep past them) and their most,
		 * her phozon points and their most, the experience still wanting to her next level (none at the last), and how
		 * much of the way there she has come (0-1). */
		float Level = 0.0f, HitPoints = 0.0f, MostHitPoints = 0.0f, PhozonPoints = 0.0f, MostPhozonPoints = 0.0f;
		float ToNext = 0.0f, Share = 0.0f;
		/** Her attack, endurance, offence, defence, luck and resistance (her own and her accessories'). */
		float Strength = 0.0f, Dexterity = 0.0f, Attack = 0.0f, Constitution = 0.0f, Luck = 0.0f, Defence = 0.0f;
		/** Her stock of phozons, her skill points, her gold, and her coins of the three kinds. */
		int32 Stock = 0, SkillPoints = 0, Gold = 0;
		std::array<int32, 3> Coins{};
	};

	/**
	 * The player's panel beside the pause menu (Refined): three plates in her own colours (her figures, her money and
	 * keys, her book), each coming in by its own animation and its words shown once one has; marks on the first while a
	 * skill may be raised or an ability learned.
	 */
	class PSYPHERCORE_API FPlayerPanel final : public FInterfaceScreen
	{
	public:
		enum EPlate : int32 { Figures, Purse, Book, PlateCount };
		/** The coins' items, in the panel's order. */
		static constexpr std::array<int32, 3> CoinItems{415, 417, 418};

		static FPlayerFigures Tell(const FRefinedPlayer& Player);

		const FScreenSprite& Plate(int32 Index) const { return Plates[static_cast<std::size_t>(Index)]; }
		/** Its words and marks are shown: once a plate has come in, until it closes. */
		bool WordsShown() const { return bWordsShown; }
		/** Put away while the pause menu's skills screen is up. */
		bool Hidden() const { return bHidden; }
		void Hide(bool bHide) { bHidden = bHide; }
		/** A learned skill of hers may be raised with her stock; an ability she has seen open may be learned. */
		bool SkillRaisable() const { return bRaisable; }
		bool AbilityLearnable() const { return bLearnable; }
		/** Her abilities are open to her (as her tree shows them), as it came to run. */
		bool AbilitiesOpen() const { return bAbilitiesOpen; }

		/** How the book played stands, and the frames of the whole game, as its scene keeps them told. */
		FBookStanding BookStands;
		uint32 GameFrames = 0;

		void SetAnimations(const FSpriteAnimationSet* Set) override;

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void FinishPictures() override;

	private:
		/** Each plate to its animation of a kind (0 coming, 1 at rest, 2 going) in her colours. */
		void Show(int32 Kind, const FRefinedPlayer& Player);
		bool AnyMarked() const;

		std::array<FScreenSprite, PlateCount> Plates;
		bool bWordsShown = false, bHidden = false, bRaisable = false, bLearnable = false, bAbilitiesOpen = false;
	};

	/** A learned skill of hers whose next level her stock pays for. */
	PSYPHERCORE_API bool AnySkillRaisable(const FRefinedPlayer& Player);
	/** An ability of hers not learned, that her tree showed open when it last closed, and that her skill points pay for;
	 * none for Gwendolyn before the lesson of the abilities but while it is taught. */
	PSYPHERCORE_API bool AnyAbilityLearnable(const FRefinedPlayer& Player, const FLessons& Lessons);
}
