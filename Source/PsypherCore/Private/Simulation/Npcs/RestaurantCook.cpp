#include "Simulation/Npcs/RestaurantCook.h"

#include "Presentation/StageConversations.h"
#include "RestaurantCookPoses.h"
#include "Formats/ItemTree.h"
#include "Games/RefinedSpriteResource.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Items/Restaurant.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StageFixtures.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Props/RestaurantPiece.h"

#include <iterator>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		namespace Parameter
		{
			/** How much faster the meal goes as the player hurries it (twenty times this while it is skipped). */
			constexpr std::size_t HurriedPace = 6143;
			/** His walk's most and its gain, his hands free and carrying the tray. */
			constexpr std::size_t WalkMost = 6604, WalkGain = 6605, TrayWalkMost = 6606, TrayWalkGain = 6607;
		}

		/** The animation of each of his poses by its request, and the requests the tray changes while he carries it. */
		constexpr int32 PosesAsked[] = {0, 8, 12, 15, 16, 17, 3, 9, 19, 22, 23, 24, 25, 21, 22, 27, 28, 29, 30, 31, 32};
		constexpr int32 TrayRequests[] = {8, 14, 10, 11, 12, 5, 13, 14};
		constexpr int32 TurningRequest = 10062, TurningPose = 2;
		/** A town's host's, in the kitchen and in the café; any other request of his is a pose of his own, but the end of
		 * a turn, which he has none for. */
		constexpr int32 KitchenPoses[] = {0, 1, 59, 19, 20, 21, 14, 15, 22, 85, 60, 23, 24, 84, 85, 26, 27, 28, 29, 30, 31};
		constexpr int32 CafePoses[] = {0, 1, 59, 19, 20, 21, 14, 15, 22, 95, 60, 23, 24, 94, 95, 26, 27, 28, 29, 30, 31};
		static_assert(std::size(KitchenPoses) == std::size(PosesAsked) && std::size(CafePoses) == std::size(PosesAsked));
		constexpr int32 TurnedRequest = 10063;

		/** Where a town's host waits, across his stage and down it: in the kitchen, in the café. */
		constexpr float HostAcross = 420.0f, KitchenHostDown = 127.0f, CafeHostDown = 125.0f;
		/** The café's chair, shown in each character's own animation (the first for any other). */
		constexpr std::string_view Chair = "CHAIR";
		constexpr int32 ChairCharacters = 5;
		/** The frames a host lets pass before he greets her. */
		constexpr uint32 HostGreets = 80;
		/** His lines' occasions: his greeting, his asking for her order, his farewell. */
		constexpr int32 GreetsOn = 0, AsksOn = 4, PartsOn = 9;

		/** What he says on each character's first visit. */
		constexpr int32 GwendolynsFirst[] = {1002, 1003, 1004, 1005}, CorneliusesFirst[] = {1006, 1007, 1008},
			MercedesesFirst[] = {1009, 1010, 1011}, OswaldsFirst[] = {1012, 1013, 1014}, VelvetsFirst[] = {1015, 1016, 1017};
		constexpr std::span<const int32> FirstVisits[] = {GwendolynsFirst, CorneliusesFirst, MercedesesFirst, OswaldsFirst,
			VelvetsFirst};
		/** What he says of the round he has come to (0: nothing). */
		constexpr int32 RoundLines[] = {1028, 1026, 1027, 0, 1030, 0, 1029};
		/** "Now then...", as he comes to her order; and what he thanks her with for the whole of his recipes. */
		constexpr int32 NowThen = 1031;
		constexpr int32 Thanks[] = {1045, 1046, 1047, 1049};
		/** What he gives her for them, and what is shown then. */
		constexpr int32 ThankingGift = 360, Received = 994, BagFull = 743;

		/** Where each piece of his furniture stands from him, in the order he sets them out. */
		constexpr float PiecesAcross[FRestaurantPiece::Variants] = {-250.0f, -250.0f, 250.0f};
		constexpr float FloorProbe = 100.0f;

		/** The frames the stage goes dark over as a meal is skipped. */
		constexpr int32 SkipFade = 30;

		FCharacterFields CookRow()
		{
			FCharacterFields Row;
			Row.Npc = true;
			Row.ObjType = FRestaurantCook::NpcNumber;
			Row.NpcLabel = "cook";
			return Row;
		}
	}

	FRestaurantCook::FRestaurantCook(const FSpriteAnimationSet& InBody, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, const FCharacterFields& Row, const FNpcInteraction& InInteraction,
		Restaurant::ETable Table)
		: FRefinedNpc(InBody, InParameters, InRandom, Row, FNpcSpeechAnimations::Plain(), InInteraction), At(Table)
	{
	}

	bool FRestaurantCook::Hosts() const { return Restaurant::PaidInCoins(At); }

	FCharacterFields FRestaurantCook::HostRow(Restaurant::ETable Table)
	{
		FCharacterFields Row;
		Row.Npc = true;
		Row.ObjType = HostNumber;
		Row.VariType = static_cast<int32>(Table);
		Row.NpcLabel = "host";
		return Row;
	}

	void FRestaurantCook::Open(FRefinedObjects& Objects, const FSpriteAnimationSet& Animations, Restaurant::ETable Table,
		int32 Character)
	{
		const FCharacterFields Row = HostRow(Table);
		const FNpcInteraction* Interaction = RefinedNpcInteraction(Row);
		if (!Restaurant::PaidInCoins(Table) || Interaction == nullptr)
		{
			return;
		}
		auto Host = std::make_unique<FRestaurantCook>(Animations, Objects.Parameters(), Objects.Random(), Row, *Interaction,
			Table);
		Host->PlaceAt({HostAcross, Table == Restaurant::ETable::Kitchen ? KitchenHostDown : CafeHostDown}, 1.0f);
		Objects.Adopt(std::move(Host));
		if (Table == Restaurant::ETable::Cafe && Objects.Fixtures != nullptr)
		{
			Objects.Fixtures->Animate(Chair, Character < ChairCharacters ? Character + 1 : 1);
		}
	}

	void FRestaurantCook::Bring(FRefinedObject& Bell, const FSpriteAnimationSet& Animations, std::array<float, 2> Place,
		float Facing)
	{
		FRefinedObjects* Objects = Bell.Objects;
		const FCharacterFields Row = CookRow();
		const FNpcInteraction* Interaction = RefinedNpcInteraction(Row);
		if (Objects == nullptr || Interaction == nullptr)
		{
			return;
		}
		auto Cook = std::make_unique<FRestaurantCook>(Animations, Objects->Parameters(), Objects->Random(), Row, *Interaction,
			Restaurant::ETable::Travelling);
		Cook->PlaceAt(Place, Facing);
		Objects->Adopt(std::move(Cook));
	}

	FRefinedPlayer* FRestaurantCook::Guest() const
	{
		FRefinedObject* Player = Objects != nullptr ? Objects->Player() : nullptr;
		return Player != nullptr ? Player->AsPlayer() : nullptr;
	}

	void FRestaurantCook::Forget(const FRefinedObject& Gone)
	{
		FRefinedNpc::Forget(Gone);
		if (&Gone == HeldDish)
		{
			HeldDish = nullptr;
		}
		if (&Gone == ServedDish)
		{
			ServedDish = nullptr;
		}
	}

	int32 FRestaurantCook::PoseOf(int32 Request) const
	{
		const auto Asked = static_cast<std::size_t>(Request);
		const std::size_t Posed = bCarries && Asked < std::size(TrayRequests) ? TrayRequests[Asked] : Asked;
		const int32* Posing = At == Restaurant::ETable::Kitchen ? KitchenPoses : At == Restaurant::ETable::Cafe ? CafePoses
			: PosesAsked;
		return Posing[Posed];
	}

	int32 FRestaurantCook::MapAnimation(int32 Request)
	{
		if (Request == TurningRequest)
		{
			return PoseOf(TurningPose);
		}
		if (!Hosts() || Request == TurnedRequest)
		{
			return -1;
		}
		return static_cast<uint32>(Request) < std::size(PosesAsked) ? PoseOf(Request) : Request;
	}

	void FRestaurantCook::Dispatch(uint16 Number)
	{
		ObjectFlags[1] |= Object1::PassesViewWalls | 1u << 31;
		ObjectFlags[0] |= Object::OwnMotion;
		if (const FRefinedPlayer* Player = Guest(); Player != nullptr && Player->InSceneAction())
		{
			StepLine();
		}
		if (CookAction::TakingOrder < Number && Number <= CookAction::BringingAway && Number != CookAction::Finishing)
		{
			ReadSkipAndHurry();
		}
		ReadWalk(Number);
		switch (Number)
		{
		case ObjectAction::Readied:
			if (Hosts())
			{
				FRefinedNpc::Dispatch(Number);
				return;
			}
			ReadyAction();
			return;
		case ObjectAction::Idle:
			if (Sequence.OnEntry(0, true))
			{
				ChangeAnimation(PoseOf(0));
				if (Hosts())
				{
					Request(CookAction::Hosting);
				}
			}
			return;
		case CookAction::Greeting:
		case CookAction::Hosting:
			if (Hosts())
			{
				HostingAction();
			}
			else
			{
				GreetingAction();
			}
			return;
		case CookAction::TakingOrder:
			OrderAction();
			return;
		case CookAction::Serving:
			ServeAction();
			return;
		case CookAction::Fetching:
			FetchAction();
			return;
		case CookAction::StandingBy:
			StandByAction();
			return;
		case CookAction::Finishing:
			FinishAction();
			return;
		case CookAction::BringingAway:
			BringAwayAction();
			return;
		case CookAction::HandingAway:
			HandAwayAction();
			return;
		case CookAction::Farewell:
			if (Hosts())
			{
				SeeOutAction();
			}
			else
			{
				FarewellAction();
			}
			return;
		default:
			FRefinedNpc::Dispatch(Number);
			return;
		}
	}

	void FRestaurantCook::ReadSkipAndHurry()
	{
		constexpr float SkippedPace = 20.0f;
		FRefinedPlayer* Player = Guest();
		bHurries = false;
		if (Player == nullptr || Objects->MenuInputs == nullptr)
		{
			return;
		}
		FScreenFade& Fade = Objects->Screens.Fade;
		const float Pace = Parameters.Float(Parameter::HurriedPace);
		if (bSkips)
		{
			if (Fade.Over(FScreenFade::EWay::Out))
			{
				PaceAnimation(Pace * SkippedPace);
				Player->PaceAnimation(Pace * SkippedPace);
			}
			return;
		}
		if (Cancels())
		{
			bSkips = true;
			Fade.Begin(FScreenFade::EWay::Out, SkipFade);
		}
		else if (Confirms())
		{
			bHurries = true;
			PaceAnimation(Pace);
			Player->PaceAnimation(Pace);
		}
	}

	void FRestaurantCook::ReadWalk(uint16 Number)
	{
		const float Pace = 1.0f < AnimationRate ? AnimationRate + AnimationRate : AnimationRate;
		const bool bTray = Number != CookAction::Fetching;
		WalkGained = Parameters.Float(bTray ? Parameter::TrayWalkGain : Parameter::WalkGain) * Pace;
		WalkMost = Pace * Parameters.Float(bTray ? Parameter::TrayWalkMost : Parameter::WalkMost);
	}

	void FRestaurantCook::GainWalk()
	{
		VelocityX = GainedSpeed(VelocityX, WalkGained, WalkMost);
	}

	void FRestaurantCook::StopAt(float X)
	{
		Body.Motion.Position[0] = X;
		Body.Motion.Previous = Body.Motion.Position;
		Body.Ground.FallStartY = Body.Motion.Position[1];
		VelocityX = 0.0f;
	}

	void FRestaurantCook::ReadyAction()
	{
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			ChangeAnimation(CookPose::SettingUp);
			SetOutKitchen();
		}
		if (PoseTurnsOver())
		{
			ChangeAnimation(PoseOf(0));
			Request(ObjectAction::Idle);
		}
	}

	void FRestaurantCook::SetOutKitchen()
	{
		if (Objects == nullptr)
		{
			return;
		}
		for (int32 Piece = 0; Piece < FRestaurantPiece::Variants; ++Piece)
		{
			const float X = Body.Motion.Position[0] + PiecesAcross[Piece];
			const float Floor = FloorHeightAt({X, Body.Motion.Position[1] - FloorProbe});
			auto Made = std::make_unique<FRestaurantPiece>(Animations, Parameters, Random, Piece);
			Made->PlaceAt({X, Floor}, FacingX);
			Objects->Adopt(std::move(Made));
		}
	}

	void FRestaurantCook::GreetingAction()
	{
		/** The steps: she sits down, his first visit's lines, his greeting, a line more or one of the round, her new
		 * recipes, and on to her order. */
		enum : uint16 { Seating, FirstVisit, Greets, AnyLine, RoundLine, AnyRecipes, Recipes, Orders = 8 };
		FRefinedPlayer* Player = Guest();
		if (Player == nullptr)
		{
			return;
		}
		if (Sequence.OnEntry(0, true))
		{
			QueueNewRecipes();
		}
		const std::size_t Who = static_cast<std::size_t>(Player->Character);
		const int32 Round = Settings().Round - 1;
		switch (Sequence.Steps()[1])
		{
		case Seating:
			if (Sequence.Steps()[2] == 0)
			{
				if (Sequence.OnEntry(2, true))
				{
					Player->SitDownWith(*this);
				}
				if (Player->Action() == PlayerAction::Seated)
				{
					Sequence.SetStep(2, 1);
				}
			}
			else if (Sequence.Steps()[2] == 1)
			{
				if (Sequence.OnEntry(2, true))
				{
					Objects->FrameCounter(ECounterView::VendorClose);
				}
				if (!Objects->Camera().Sequence.HoldingFocus())
				{
					return;
				}
				if (Who < Player->Progress.CookGreeted.size() && !Player->Progress.CookGreeted.test(Who))
				{
					Player->Progress.CookGreeted.set(Who);
					Sequence.SetStep(1, FirstVisit);
					return;
				}
				Sequence.SetStep(1, Greets);
			}
			return;
		case FirstVisit:
		{
			if (Sequence.OnEntry(1, true))
			{
				FirstLines = FirstVisits[Who];
			}
			const std::size_t Said = Sequence.Steps()[2];
			if (!SayPosed(FirstLines[Said]))
			{
				return;
			}
			if (FirstLines.size() != Said + 1)
			{
				Sequence.NextStep(2);
				return;
			}
			Sequence.SetStep(1, AnyRecipes);
			return;
		}
		case Greets:
			if (SayPosed(KeptLine(1, 0)))
			{
				const uint32 Draw = Random.Next() % 100;
				const bool bOfRound = static_cast<std::size_t>(Round) < std::size(RoundLines) && RoundLines[Round] != 0;
				Sequence.SetStep(1, bOfRound && 49 < Draw ? RoundLine : AnyLine);
			}
			return;
		case AnyLine:
			if (SayPosed(KeptLine(1, 1)))
			{
				Sequence.SetStep(1, AnyRecipes);
			}
			return;
		case RoundLine:
			if (SayPosed(RoundLines[Round]))
			{
				Sequence.SetStep(1, AnyRecipes);
			}
			return;
		case AnyRecipes:
			Sequence.SetStep(1, NewRecipes.empty() ? Orders : Recipes);
			return;
		case Recipes:
			if (Sequence.Steps()[2] == 0)
			{
				if (SayPosed(KeptLine(2, 2)))
				{
					Sequence.NextStep(2);
				}
			}
			else if (Sequence.Steps()[2] == 1)
			{
				if (Sequence.OnEntry(2, true))
				{
					ChangeStance(PoseOf(0));
				}
				if (ShowNewRecipes())
				{
					Sequence.SetStep(1, Orders);
				}
			}
			return;
		case Orders:
			if (Sequence.OnEntry(1, true))
			{
				Say(NowThen);
				ChangeStance(PoseOf(1));
			}
			if (LineDone())
			{
				bSkips = false;
				ChangeStance(PoseOf(0));
				Request(CookAction::TakingOrder);
			}
			return;
		default:
			return;
		}
	}

	void FRestaurantCook::HostingAction()
	{
		enum : uint16 { Greets, Asks };
		FRefinedPlayer* Player = Guest();
		if (Player == nullptr)
		{
			return;
		}
		if (Sequence.Steps()[1] == Asks)
		{
			if (Sequence.OnEntry(1, true))
			{
				SayOf(AsksOn);
				ChangeAnimation(PoseOf(7));
			}
			if (LineDone())
			{
				bSkips = false;
				ChangeAnimation(PoseOf(6));
				Request(CookAction::TakingOrder);
			}
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			Player->ServedBy(*this);
			ChangeAnimation(PoseOf(6));
		}
		// He greets her as she sits down, and asks for her order once she sits (at once if she sits before he greets).
		if (Sequence.Ages()[1] == HostGreets)
		{
			SayOf(GreetsOn);
			ChangeAnimation(PoseOf(7));
		}
		if (!LineDone())
		{
			return;
		}
		ChangeAnimation(PoseOf(6));
		if (Player->Action() == PlayerAction::Seated)
		{
			Sequence.SetStep(1, Asks);
		}
	}

	void FRestaurantCook::SeeOutAction()
	{
		enum : uint16 { Parting, Leaving };
		FRefinedPlayer* Player = Guest();
		if (Player == nullptr)
		{
			return;
		}
		if (Sequence.Steps()[1] == Parting)
		{
			if (Sequence.OnEntry(1, true))
			{
				SayOf(PartsOn);
				ChangeAnimation(PoseOf(bOrdered ? 7 : 1));
			}
			if (LineDone())
			{
				ChangeAnimation(PoseOf(bOrdered ? 6 : 0));
				Sequence.SetStep(1, Leaving);
			}
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			Objects->Camera().Sequence.ReleaseFocus();
			Player->WalkOut();
		}
	}

	void FRestaurantCook::FarewellAction()
	{
		enum : uint16 { AnyThanks, Parting, Thanking, Giving, Leaving };
		FRefinedPlayer* Player = Guest();
		if (Player == nullptr)
		{
			return;
		}
		switch (Sequence.Steps()[1])
		{
		case AnyThanks:
			Sequence.SetStep(1, KnowsEveryRecipe() && !Player->Progress.bCookThanked ? Thanking : Parting);
			return;
		case Parting:
			if (Sequence.OnEntry(1, true))
			{
				Say(DrawLine(9));
				ChangeStance(PoseOf(bOrdered ? 7 : 1));
			}
			if (LineDone())
			{
				Sequence.SetStep(1, Leaving);
			}
			return;
		case Thanking:
		{
			const std::size_t Said = Sequence.Steps()[2];
			if (Said < std::size(Thanks) && SayPosed(Thanks[Said]))
			{
				if (Said + 1 == std::size(Thanks))
				{
					Sequence.NextStep(1);
				}
				else
				{
					Sequence.NextStep(2);
				}
			}
			return;
		}
		case Giving:
			if (!Player->Inventory.HasRoomFor(ThankingGift, Player->Progress))
			{
				Objects->Screens.Message.Show(BagFull);
			}
			else
			{
				GiveItem(ThankingGift, Received);
				Player->Progress.FindEquipment(ThankingGift);
				Player->Progress.bCookThanked = true;
			}
			Sequence.SetStep(1, Leaving);
			return;
		case Leaving:
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(PoseOf(0));
				Objects->Camera().Sequence.ReleaseFocus();
				if (bCarries)
				{
					ChangeAnimation(CookPose::PutsTrayAway);
					bCarries = false;
				}
				Player->LeaveTable();
			}
			if (PoseTurnsOver())
			{
				ChangeAnimation(PoseOf(0));
			}
			return;
		default:
			return;
		}
	}
}
