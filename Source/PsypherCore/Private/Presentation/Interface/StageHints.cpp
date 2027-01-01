#include "Presentation/Interface/StageInterface.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Items/RewardChest.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StageFixtures.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Props/RestaurantBell.h"
#include "Simulation/Props/StagePiece.h"

#include <algorithm>

namespace Psypher::Presentation
{
	namespace
	{
		/** The game's lines of what she may do where she stands, or may not. */
		namespace Hint
		{
			constexpr std::size_t Examine = 723, ChestKeyhole = 739, UseKey = 740, NeedKeys = 741, UseKeys = 742, OpenChest = 750,
				RingBell = 751;
			/** A door's keyhole is told of by the key it wants, from the first key's line on. */
			constexpr std::size_t Keyholes = 724;
			/** The stages' own messages, by their numbers from here on. */
			constexpr std::size_t StageMessages = 1061;
		}
		constexpr int32 FirstKey = 617, LastKey = 631;
		/** How much each kind of hint matters, of those asked for together. */
		constexpr int32 DoorWeight = 4, BodyWeight = 3, SwitchWeight = 0, SignWeight = 0;

		/** In a scene, or at the restaurant: the steps of hers in which nothing is told. */
		bool TellsNothing(uint16 Action)
		{
			return (PlayerAction::InScene <= Action && Action <= PlayerAction::TalkEnd) || (126 <= Action && Action <= 133);
		}
	}

	void FStageInterface::FollowHints(const FInterfaceFrame& Frame)
	{
		const FRefinedPlayer& Player = Frame.Player;
		const FRefinedObjects& Objects = Frame.Objects;
		// What tells these thinks with the stage, so a screen that holds it whole hushes them.
		if ((Objects.Encounter != nullptr && Objects.Encounter->State().HoldsDoors()) || !Frame.Screens.Menu.Closed()
			|| Objects.HeldWhole() || TellsNothing(Player.Action()))
		{
			return;
		}
		const FRefinedParameters& Parameters = Objects.Parameters();
		// Shrunk, or in her power, she opens nothing.
		const bool bHasHands = !Player.HasEffect(EffectKind::Small) && !Player.PoweredUp();
		if (const FRefinedObject* Body = Player.BodyInReach())
		{
			if (Body->ObjectType == FRestaurantBell::Type)
			{
				Foot.Tell(Artwork.Line(Hint::RingBell), BodyWeight, Parameters);
			}
			else if (Body->ObjectType == FStagePiece::Type)
			{
				if (const std::optional<int32> Told = static_cast<const FStagePiece*>(Body)->Message())
				{
					Foot.Tell(Artwork.Line(Hint::StageMessages + static_cast<std::size_t>(*Told)), BodyWeight, Parameters);
				}
			}
			else if (Body->ObjectType == FRewardChest::Type && bHasHands
				&& (Body->Variant == FRewardChest::Locked || !Objects.Settings.Options.Port.Mends(EPortFix::ChestKeyholes)))
			{
				const bool bHasKey = Player.Inventory.CountItem(ItemNumber::ChestKey) != 0;
				Foot.Tell(Artwork.Line(bHasKey ? Hint::OpenChest : Hint::ChestKeyhole), BodyWeight, Parameters);
			}
		}
		const FStageFixtures::FDoorWish Wish = Player.DoorInReach() != 0 && Objects.Fixtures != nullptr
			? Objects.Fixtures->Wish(Player.DoorInReach()) : FStageFixtures::FDoorWish{};
		if (Wish.Item != 0 && bHasHands)
		{
			const int32 Needed = std::max(Wish.Count, 1);
			const bool bEnough = static_cast<uint32>(Needed) <= Player.Inventory.CountItem(Wish.Item);
			const std::size_t Key = static_cast<std::size_t>(Wish.Item);
			const std::string_view Name = Key < Artwork.ItemNames.size() ? std::string_view(Artwork.ItemNames[Key]) : std::string_view();
			const std::array<FLineFilling, 2> Fillings{Needed, Name};
			std::string_view Line = Artwork.Line(Needed == 1 ? Hint::UseKey : Hint::UseKeys);
			if (!bEnough)
			{
				const bool bOwnKeyhole = FirstKey <= Wish.Item && Wish.Item <= LastKey;
				Line = Needed != 1 ? Artwork.Line(Hint::NeedKeys)
					: bOwnKeyhole ? Artwork.Line(Hint::Keyholes + static_cast<std::size_t>(Wish.Item - FirstKey)) : std::string_view();
			}
			Foot.Tell(FillLine(Line, Fillings), DoorWeight, Parameters);
		}
		if (Player.SwitchInReach() != 0 && (Player.Action() == PlayerAction::Idle || Player.Action() == PlayerAction::Walk)
			&& Objects.MenuInputs != nullptr && Objects.MenuInputs->Held(ELogicalInput::Up))
		{
			Foot.Tell(Artwork.Line(Hint::Examine), SwitchWeight, Parameters);
		}
		const std::optional<int32> Sign = Objects.Fixtures != nullptr
			? Objects.Fixtures->SignAt(Player.Body.Motion.Position[0]) : std::nullopt;
		if (Sign)
		{
			Foot.Tell(Artwork.Line(Hint::StageMessages + static_cast<std::size_t>(*Sign)), SignWeight, Parameters);
		}
	}
}
