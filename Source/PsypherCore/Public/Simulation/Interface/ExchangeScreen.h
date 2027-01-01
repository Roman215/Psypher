#pragma once

#include "Simulation/Interface/ItemView.h"

namespace Psypher
{
	/**
	 * Her bag and an item box side by side: what is chosen in the one goes into the other, a piece at a time. The cursor
	 * crosses between them at the ends of a row. Made with a merchant's shop, who opens it there, or by an item box.
	 */
	class PSYPHERCORE_API FExchangeScreen final : public FInterfaceScreen
	{
	public:
		/** Made over her bag and her own box. */
		explicit FExchangeScreen(FRefinedPlayer& Player);

		FItemBag Bag{FItemBag::EPart::ExchangeBag}, Box{FItemBag::EPart::Box};
		/** She chooses from her bag, to put into the box. */
		bool FromBag() const { return bFromBag; }
		const FItemBag& ChosenFrom() const { return bFromBag ? Bag : Box; }
		/** How far the two have changed places since the cursor last went over, 1 when they stand. */
		float Crossed = 1.0f;
		/** The characters' boxes are open to each other. */
		static bool MaySwitchBoxes(const FRefinedPlayer& Player, const FRefinedParameters& Parameters);

		void SetAnimations(const FSpriteAnimationSet* Set) override;

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void Carry(FScreenFrame& Frame) override;
		void FinishPictures() override;

	private:
		FItemBag& From() { return bFromBag ? Bag : Box; }
		FItemBag& To() { return bFromBag ? Box : Bag; }
		/** The cursor gone over to the other, on the same row; true when it has. */
		bool CrossOver();
		/** One of the item at the front taken across. */
		void Exchange(FScreenFrame& Frame);
		/** The next character's box shown, where they are open to each other. */
		void ShowNextBox(FScreenFrame& Frame);

		bool bFromBag = true;
	};
}
