#pragma once

#include "Simulation/Objects/Attic.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <array>
#include <optional>
#include <vector>

namespace Psypher
{
	class FAtticBook;
	class FAtticCat;

	/** Alice's own actions, by the game's numbers (her class's): her commands ask for them by their slots, from 100 on. */
	namespace AliceAction
	{
		constexpr uint16 SitDown = 100, Seated = 101, StandUp = 102, TakeBook = 103, PutBookDown = 104, TakeCat = 105, PutCatDown = 106,
			CatOffLap = 107, OpenBook = 108, ToShelf = 110, AtShelf = 111, LeaveShelf = 112, ComeOut = 113;
	}

	/**
	 * Alice, in her attic: she walks about it, takes up one of the books that lie there and sits down with it to open it, plays
	 * with her cat, and looks through the shelf. She comes in by the door, or out of the book just closed.
	 */
	class FAlice final : public FRefinedPlayer
	{
	public:
		FAlice(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters, Simulation::FMersenneTwister& Random);

		bool CastsNoShadow() const override { return true; }
		/** Her cat and the books that lie here are made with her. */
		void EnteredStage() override;
		void LeaveStage() override;
		/** She has no bag, nor anything that would end. */
		void LeaveRound(int32, bool) override {}
		void ComeToRound(int32, bool) override {}
		void Forget(const FRefinedObject& Gone) override;
		/** Of the books her body carries pictures of, only the one in her hands shows. */
		uint16 HiddenParts() const override { return BooksUnseen; }

		bool CarriesCat() const { return Carried == ECarried::Cat; }
		/** She is taking it up; or that, or putting it down. */
		bool ReachesForCat() const { return Action() == AliceAction::TakeCat; }
		bool HandlesCat() const { return ReachesForCat() || Action() == AliceAction::PutCatDown; }
		bool TakesCat() const { return ReachesForCat() || CarriesCat(); }

		const FAtticCat* TheCat() const { return Cat; }
		const std::vector<FAtticBook*>& TheBooks() const { return Books; }

	protected:
		uint16 FirstAction(bool) const override;
		void BeforeAction() override;
		bool StepAction() override;
		void RunActions() override;
		bool RunCharacterAction(uint16 Action) override;
		bool RunCharacterSkill(int32, bool) override { return false; }
		int32 CharacterChargeLevel() const override { return -1; }
		int32 FallAnimation() override { return -1; }
		int32 MapAnimation(int32 Request) override;
		bool RecognizeOwnCommand(int32 Slot) override;
		float MoveAcceleration() const override;
		float MoveTopSpeed() const override;
		FMoveSpeeds WalkSpeeds() const override;

	private:
		enum class ECarried : uint8 { Nothing, Cat, Book };
		enum class EPlace : uint8 { OnFeet, Chair, Shelf };
		enum class ENear : uint8 { Nothing, Chair, Shelf };

		FAttic& Attic() const;
		bool Holds(ELogicalInput Input) const { return Current->Inputs->Held(Input); }
		bool Presses(ELogicalInput Input) const { return Current->Inputs->Pressed(Input); }

		// What is about her.
		/** The view raised and lowered by the right stick. */
		void LookAbout();
		void FindNear();
		/** The nearest of the books she stands at, and whether she stands at the cat. */
		FAtticBook* BookAtHand() const;
		bool CatAtHand() const;
		/** Which of the two she would take. */
		void ChooseAtHand();
		/** What her pose holds, hidden on the floor, and the chair behind her. */
		void ShowHeld();
		/** What she tells of the attic for the interface. */
		void TellAttic();
		FAttic::FName NameOver(const FRefinedObject* Thing) const;
		int32 HelpLine() const;

		// Her actions (AliceActions.cpp).
		void Enter();
		bool WalkIn();
		/** Out of the book just closed: seated with it. */
		void SitWithBook(int32 Book);
		void Readied();
		void Stand();
		void SitDown();
		void Sit();
		void SitAlone();
		void SitWithCat();
		void SitWithBook();
		void StandUp();
		void TakeBook();
		void PutBookDown();
		void SlideOthers();
		void TakeCat();
		void PutCatDown();
		void PutCatOff();
		void OpenBook();
		void GoToShelf();
		void StandAtShelf();
		void LeaveShelf();
		void ComeOut();

		/**
		 * She walks to a point, her steps at the second level of her action: turned to it, then on until she reaches it, passes it
		 * or meets a wall; a command of either mask takes her from it. True once there.
		 */
		bool WalkTo(std::array<float, 2> Point, float Reach, uint32 First, uint32 Second);
		/** Standing at a thing, her pose taking it up: turned about first when it lies the other way. */
		void TakeUp(const FRefinedObject& Thing, int32 Pose, int32 TurnedPose);
		/** A question of the attic's over her; its answer once it has closed. */
		void Ask(int32 Message, bool bNoFirst = false);
		std::optional<bool> Answered();
		/** A screen of the attic's asked for a moment after her yes, at a level of her action; true once it has closed. */
		bool Visit(EAtticScreen Screen, uint32 Level);
		/** She speaks a line of hers, by a chance in a hundred (0: always); whether she does. */
		bool Speak(int32 Voice, uint32 Chance);
		bool Speaking() const;
		bool AllBooksLie() const;

		ECarried Carried = ECarried::Nothing;
		EPlace Place = EPlace::OnFeet;
		ENear Near = ENear::Nothing;
		FAtticCat* Cat = nullptr;
		std::vector<FAtticBook*> Books;
		/** The book in her hands; the book and the cat she stands at; which she would take. */
		FAtticBook* Held = nullptr;
		FAtticBook* ReachedBook = nullptr;
		FAtticCat* ReachedCat = nullptr;
		FRefinedObject* Chosen = nullptr;
		/** The thing the last name was over: it stays until she leaves it. */
		const FRefinedObject* Named = nullptr;
		/** The chair's place and the shelf's. */
		std::array<float, 2> ChairPlace{}, ShelfPlace{};
		uint16 BooksUnseen = 0;
		/** The frames she stands before she stirs, drawn anew each time. */
		uint32 StirsAfter = 0;
		uint32 DrawStirring();
		/** What she says of her cat, and of sitting about, once each. */
		bool bSpokeOfCat = false, bSpokeAlone = false;
	};
}
