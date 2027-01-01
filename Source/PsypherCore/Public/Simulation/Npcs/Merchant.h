#pragma once

#include "Simulation/Items/Shop.h"
#include "Simulation/MerchantAnimations.h"
#include "Simulation/Npcs/RefinedNpc.h"

#include <vector>

namespace Psypher
{
	class FRefinedPlayer;
	class FShopScreen;
	class FWorldItem;

	namespace MerchantAction
	{
		/** The player speaks to one: welcomed, then their scene if there is one. */
		constexpr uint16 Greeting = 96;
		/** She is asked what she wants; sells; is shown the wares; has her item box open. */
		constexpr uint16 Choice = 135, Buying = 136, Selling = 137, BoxOpen = 138;
		/** The wares put away again; the goods handed over; she leaves with nothing. */
		constexpr uint16 PuttingAway = 139, HandingOver = 140, Farewell = 141;
	}

	/**
	 * One of the stage's merchants (a travelling one, a ghost, a goblin, the towns' two and the Pookas' two): spoken to,
	 * they welcome the player and play their scene, then keep their shop's screens over the stage until she leaves,
	 * holding up each of their wares as she looks at it.
	 */
	class FMerchant final : public FRefinedNpc
	{
	public:
		PSYPHERCORE_API FMerchant(const FSpriteAnimationSet& Animations, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, const FCharacterFields& Row, EMerchantAppearance Appearance,
			const FNpcInteraction& Interaction);

		PSYPHERCORE_API void Forget(const FRefinedObject& Gone) override;

		/** What is in their hands for her to look at. */
		const FWorldItem* Held() const { return Sample; }

	protected:
		int32 RemapPose(int32 Index) const override;
		void Dispatch(uint16 Number) override;

	private:
		void GreetAction();
		/** They turn to face her; true once they have. */
		bool FaceHer(const FRefinedPlayer& Player);
		/** Their welcome, and the gesture after it; true once each is over. */
		bool Welcome(const FRefinedPlayer& Player);
		bool Bow();
		/** Their scene begun once she stands in it, or the choice at once without one. */
		void BeginScene(const FRefinedPlayer& Player);

		void ChoiceAction();
		void BuyFromHerAction();
		void SellAction();
		/** A step of the wares shown, the thing she looks at held up. */
		void ShowWares(FShopScreen& Shop);
		/** They have bent down for long enough to take up another thing. */
		bool Reached(FShopScreen& Shop);
		void PutAwayAction();
		void HandOverAction();
		/** Her bag and her item box brought up, the purse away meanwhile. */
		void OpenBoxAction();
		void FarewellAction();
		/** Their goodbye; true once it is over. */
		bool SeeOff(const FRefinedPlayer& Player);

		/** The thing a line offers, made in their hands; placed in them; gone. */
		void TakeSample(int32 Line);
		void HoldSample();
		void DropSample();
		/** What she bought thrown out before her, or given to her at once. */
		void GiveGoods(const FShopScreen& Shop);

		/** A pose put on; true once its end is marked. */
		bool Posed(int32 Pose);
		FRefinedPlayer* Guest() const;
		FShopScreen* ShopOf() const;

		const EMerchantAppearance Look;
		/** Their shop's number. */
		const int32 ShopNumber;
		/** What they offer her this time. */
		std::vector<FShopLine> Offered;
		FWorldItem* Sample = nullptr;
	};
}
