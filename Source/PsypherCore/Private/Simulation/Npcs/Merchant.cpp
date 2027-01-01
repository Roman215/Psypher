#include "Simulation/Npcs/Merchant.h"

#include "Formats/ItemTree.h"
#include "NpcPoses.h"
#include "Presentation/StageConversations.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/NpcSpeechAnimations.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Random/LibraryRandom.h"

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** Their poses' requests. */
		namespace Pose
		{
			/** What they stand in while she chooses, and spoken to: turning about, turned, the welcome, after it; the
			 * townspeople's bow and their rising from it. */
			constexpr int32 Waits = 0xE5, Turns = 0xF2, Turned = 0xF3, Welcomes = 0xF4, Welcomed = 0xF5;
			constexpr int32 Bows = 0x18, Rises = 0x1B;
			/** A thing of their wares shown: reaching down for the first, searching, held up, shown, put back; all put
			 * away. */
			constexpr int32 Reaches = 0xE6, Searches = 0xE7, HoldsUp = 0xE8, Shows = 0xE9, PutsBack = 0xEA, PutsAway = 0xEF;
			/** The goods handed over: gathered, carried, thrown, thrown out; the goodbye, and after it. */
			constexpr int32 Gathers = 0xEB, Carries = 0xEC, Throws = 0xED, Thrown = 0xEE, SeesOff = 0xF0, Left = 0xF1;
		}

		namespace Parameter
		{
			/** Bought goods thrown out: the least speed across, how hard they fly up, and what each of five steps adds
			 * across. */
			constexpr std::size_t ThrownAcross = 6130, ThrownUp = 6131, ThrownStep = 6132;
		}

		constexpr int32 ThrownSteps = 5;
		/** The box of theirs that holds a thing, by its first corner. */
		constexpr uint32 HandBox = 0x10;
		/** How long they carry the goods. */
		constexpr uint32 CarryFrames = 30;
		/** The travelling merchant searches for at least so many frames, and up to as many more. */
		constexpr int32 SearchFrames = 20;
		constexpr int32 PotionKind = 6, Seedless = 244;

		const FNpcSpeechAnimations& SpeechOf(EMerchantAppearance Look)
		{
			switch (Look)
			{
			case EMerchantAppearance::Merchant:
			case EMerchantAppearance::Ghost: return FNpcSpeechAnimations::OfMerchant(ENpcTalkMode::Restart);
			case EMerchantAppearance::Goblin:
			case EMerchantAppearance::Town: return FNpcSpeechAnimations::OfMerchant(ENpcTalkMode::Transition);
			default: return FNpcSpeechAnimations::OfMerchant(ENpcTalkMode::KeepTime);
			}
		}
	}

	FMerchant::FMerchant(const FSpriteAnimationSet& Animations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, const FCharacterFields& Row, EMerchantAppearance Appearance,
		const FNpcInteraction& InInteraction)
		: FRefinedNpc(Animations, InParameters, InRandom, Row, SpeechOf(Appearance), InInteraction), Look(Appearance),
		  ShopNumber(Row.NpcShopIndex != 0xffff ? Row.NpcShopIndex : 0)
	{}

	FRefinedPlayer* FMerchant::Guest() const
	{
		FRefinedObject* Player = Objects != nullptr ? Objects->Player() : nullptr;
		return Player != nullptr ? Player->AsPlayer() : nullptr;
	}

	FShopScreen* FMerchant::ShopOf() const { return Objects->Screens.Shop.get(); }

	void FMerchant::Forget(const FRefinedObject& Gone)
	{
		FRefinedNpc::Forget(Gone);
		if (&Gone == Sample)
		{
			Sample = nullptr;
		}
	}

	int32 FMerchant::RemapPose(int32 Index) const
	{
		const FRefinedPlayer* Player = Guest();
		return MerchantAnimationNumber(Look, Index, Player != nullptr && Player->Character == PlayerCharacter::Cornelius);
	}

	bool FMerchant::Posed(int32 Pose)
	{
		ChangeAnimation(Pose);
		return AnimationEnded();
	}

	void FMerchant::Dispatch(uint16 Number)
	{
		ObjectFlags[1] |= 1u << 30 | 1u << 31;
		if (Guest() == nullptr)
		{
			FRefinedNpc::Dispatch(Number);
			return;
		}
		switch (Number)
		{
		case ObjectAction::Idle: ChangeAnimation(NpcPose::Standing); return;
		case MerchantAction::Greeting: GreetAction(); return;
		case MerchantAction::Choice: ChoiceAction(); return;
		case MerchantAction::Buying: BuyFromHerAction(); return;
		case MerchantAction::Selling: SellAction(); return;
		case MerchantAction::BoxOpen: OpenBoxAction(); return;
		case MerchantAction::PuttingAway: PutAwayAction(); return;
		case MerchantAction::HandingOver: HandOverAction(); return;
		case MerchantAction::Farewell: FarewellAction(); return;
		default: FRefinedNpc::Dispatch(Number); return;
		}
	}

	void FMerchant::GreetAction()
	{
		enum : uint16 { Turning, Welcoming, Bowing };
		const FRefinedPlayer& Player = *Guest();
		switch (Sequence.Steps()[1])
		{
		case Turning:
			if (Sequence.OnEntry(1, true))
			{
				Objects->FrameCounter(ECounterView::VendorClose);
				if (Objects->Conversations != nullptr)
				{
					Objects->Conversations->ReadScene(*this);
				}
			}
			if (FaceHer(Player))
			{
				ChangeAnimation(Pose::Turned);
				Sequence.SetStep(1, Welcoming);
			}
			return;
		case Welcoming:
			if (Welcome(Player))
			{
				Sequence.SetStep(1, Bowing);
			}
			return;
		case Bowing:
			if (Bow())
			{
				ChangeAnimation(Pose::Welcomed);
				BeginScene(Player);
			}
			return;
		default:
			return;
		}
	}

	bool FMerchant::FaceHer(const FRefinedPlayer& Player)
	{
		const float Way = -Player.Facing();
		if (Way != 0.0f && FacingX != Way)
		{
			TurnAbout(Way);
			return false;
		}
		return !Plays(Pose::Turns) || PoseDone();
	}

	bool FMerchant::Welcome(const FRefinedPlayer& Player)
	{
		// The ghost only appears; King Cornelius is welcomed by the townspeople alone, who welcome nobody else so.
		const bool bKing = Player.Character == PlayerCharacter::Cornelius;
		const bool bWelcomes = Look == EMerchantAppearance::Town ? bKing : Look != EMerchantAppearance::Ghost && !bKing;
		return !bWelcomes || Posed(Pose::Welcomes);
	}

	bool FMerchant::Bow()
	{
		if (Look != EMerchantAppearance::Town)
		{
			return true;
		}
		const bool bRises = Sequence.Steps()[2] != 0;
		if (Sequence.OnEntry(2, true))
		{
			ChangeAnimation(bRises ? Pose::Rises : Pose::Bows);
		}
		if (!PoseDone())
		{
			return false;
		}
		if (!bRises)
		{
			Sequence.SetStep(2, 1);
		}
		return bRises;
	}

	void FMerchant::BeginScene(const FRefinedPlayer& Player)
	{
		if (Player.Action() != PlayerAction::InScene)
		{
			return;
		}
		if (Objects->Conversations == nullptr || !Objects->Conversations->HoldsScene(*this))
		{
			Request(MerchantAction::Choice);
			return;
		}
		Objects->Conversations->StartScene(*this, Definition.Reversed ? -FacingX : FacingX);
		Request(NpcAction::InScene);
	}

	void FMerchant::ChoiceAction()
	{
		enum : uint16 { Asking, Choosing };
		FShopScreen* Shop = ShopOf();
		if (Sequence.Steps()[1] == Asking)
		{
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(Pose::Waits);
				if (Shop == nullptr)
				{
					Objects->AskShop();
					return;
				}
				Shop->Choice.Open();
			}
			else if (Shop == nullptr)
			{
				return;
			}
			Sequence.SetStep(1, Choosing);
			return;
		}
		if (Shop == nullptr || !Shop->Choice.Closed())
		{
			return;
		}
		switch (Shop->Choice.Chosen)
		{
		case FShopChoice::EChoice::Buy: Request(MerchantAction::Selling); return;
		case FShopChoice::EChoice::Sell: Request(MerchantAction::Buying); return;
		case FShopChoice::EChoice::ItemBox: Request(MerchantAction::BoxOpen); return;
		case FShopChoice::EChoice::Leave: Request(MerchantAction::Farewell); return;
		default: return;
		}
	}

	void FMerchant::BuyFromHerAction()
	{
		FRefinedPlayer& Player = *Guest();
		if (Sequence.OnEntry(0, true))
		{
			Player.SellItems();
			Objects->FrameCounter(ECounterView::VendorSell);
		}
		if (Player.Action() == PlayerAction::InScene)
		{
			Request(MerchantAction::Choice);
		}
	}

	void FMerchant::SellAction()
	{
		FShopScreen* Shop = ShopOf();
		if (Shop == nullptr)
		{
			return;
		}
		if (Sequence.OnEntry(0, true))
		{
			Objects->FrameCounter(ECounterView::VendorBrowse);
		}
		if (Sequence.Steps()[1] == 0)
		{
			if (Sequence.OnEntry(1, true))
			{
				static const FStageProgress NothingYet;
				const FStageProgress& Story = Objects->Encounter != nullptr ? Objects->Encounter->Progress() : NothingYet;
				Offered = Psypher::Shop::Lines(Psypher::Shop::OfLevel(ShopNumber, Settings().StageLevel), *Guest(), Story, Settings(), Parameters);
				Shop->Wares.SetLines(Offered);
				Shop->Wares.Open();
			}
			ShowWares(*Shop);
			return;
		}
		Shop->bPaid = true;
		Request(MerchantAction::HandingOver);
	}

	void FMerchant::ShowWares(FShopScreen& Shop)
	{
		enum : uint16 { Reaching, Searching, HoldingUp, Showing, PuttingBack = 5 };
		FShopWares& Wares = Shop.Wares;
		switch (Sequence.Steps()[2])
		{
		case Reaching:
			if (Posed(Pose::Reaches))
			{
				Sequence.SetStep(2, Searching);
			}
			break;
		case Searching:
			if (Reached(Shop))
			{
				Sequence.SetStep(2, HoldingUp);
			}
			break;
		case HoldingUp:
			if (Sequence.OnEntry(2, true))
			{
				TakeSample(Wares.Line());
			}
			HoldSample();
			if (Posed(Pose::HoldsUp))
			{
				Sequence.SetStep(2, Showing);
			}
			break;
		case Showing:
			ChangeAnimation(Pose::Shows);
			if (!Wares.Closed())
			{
				if (Wares.LineChanged())
				{
					Sequence.SetStep(2, PuttingBack);
				}
			}
			else if (Wares.Result == FShopWares::EResult::Left)
			{
				Request(MerchantAction::PuttingAway);
			}
			else if (Wares.Result == FShopWares::EResult::Bought)
			{
				Sequence.SetStep(1, 1);
			}
			return;
		case PuttingBack:
			HoldSample();
			if (Posed(Pose::PutsBack))
			{
				Sequence.SetStep(2, Wares.LineChanged() ? Searching : HoldingUp);
			}
			break;
		default:
			break;
		}
		if (Wares.Closed() && Wares.Result == FShopWares::EResult::Left)
		{
			Request(MerchantAction::PuttingAway);
		}
	}

	bool FMerchant::Reached(FShopScreen& Shop)
	{
		ChangeAnimation(Pose::Searches);
		if (Look == EMerchantAppearance::Merchant)
		{
			const uint32 Least = static_cast<uint32>(Objects->LibraryRandom().Next() % SearchFrames + SearchFrames);
			if (Sequence.Ages()[2] <= Least)
			{
				return false;
			}
		}
		else if (!BodySprite.MainTrackTurnedBack())
		{
			return false;
		}
		// Searched for as long again while she goes on to other things.
		Sequence.RestartAge(2);
		return !Shop.Wares.LineChanged();
	}

	void FMerchant::TakeSample(int32 Line)
	{
		DropSample();
		if (Line < 0 || static_cast<int32>(Offered.size()) <= Line)
		{
			return;
		}
		const FShopLine& Shown = Offered[static_cast<std::size_t>(Line)];
		Sample = Objects->MakeHeldItem(Shown.Item);
		if (Sample == nullptr)
		{
			return;
		}
		Sample->User = this;
		Sample->SceneView = SceneView;
		Sample->SetHeld(true);
		Sample->TakeRecord(Shown.Item, Shown.HeldGrade(), 0);
	}

	void FMerchant::HoldSample()
	{
		if (Sample == nullptr)
		{
			return;
		}
		LetHeldGo();
		if (const std::optional<std::array<float, 2>> Hand = BoxCorner(HandBox, 0))
		{
			Seize(*Sample);
			Sample->Body.Motion.Position = *Hand;
		}
	}

	void FMerchant::DropSample()
	{
		if (Sample != nullptr)
		{
			Sample->EndTask();
			Sample = nullptr;
		}
	}

	void FMerchant::PutAwayAction()
	{
		if (Sequence.OnEntry(0, true))
		{
			Objects->FrameCounter(ECounterView::VendorClose);
			DropSample();
		}
		if (Posed(Pose::PutsAway))
		{
			Request(MerchantAction::Choice);
		}
	}

	void FMerchant::HandOverAction()
	{
		enum : uint16 { Gathering, Carrying, Throwing = 3, Waiting, Leaving };
		FRefinedPlayer& Player = *Guest();
		FShopScreen* Shop = ShopOf();
		if (Sequence.OnEntry(0, true))
		{
			Objects->FrameCounter(ECounterView::VendorClose);
		}
		switch (Sequence.Steps()[1])
		{
		case Gathering:
			if (Sequence.OnEntry(1, true) && Shop != nullptr)
			{
				Shop->CloseParts();
			}
			if (Posed(Pose::Gathers))
			{
				Sequence.SetStep(1, Carrying);
			}
			return;
		case Carrying:
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(Pose::Carries);
			}
			if (CarryFrames < Sequence.Ages()[1])
			{
				Sequence.SetStep(1, Throwing);
			}
			return;
		case Throwing:
			if (Sequence.OnEntry(1, true))
			{
				DropSample();
				if (Shop != nullptr)
				{
					GiveGoods(*Shop);
				}
				Objects->Screens.EndShop();
			}
			if (Posed(Pose::Throws))
			{
				ChangeAnimation(Pose::Thrown);
				Sequence.SetStep(1, Waiting);
			}
			return;
		case Waiting:
			if (Sequence.OnEntry(1, true))
			{
				Objects->Camera().Sequence.ReleaseFocus();
			}
			if (SeeOff(Player))
			{
				Sequence.SetStep(1, Leaving);
			}
			return;
		case Leaving:
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(Pose::Left);
			}
			if (Player.Action() != PlayerAction::Idle)
			{
				Player.LeaveTalk();
			}
			Request(ObjectAction::Idle);
			return;
		default:
			return;
		}
	}

	void FMerchant::GiveGoods(const FShopScreen& Shop)
	{
		if (!Shop.bPaid)
		{
			return;
		}
		FRefinedPlayer& Player = *Guest();
		const std::array<float, 2> Hand = BoxCorner(HandBox, 0).value_or(Body.Motion.Position);
		const std::vector<FShopLine>& Lines = Shop.Wares.Lines();
		for (std::size_t Index = 0; Index < Lines.size(); ++Index)
		{
			const FShopLine& Line = Lines[Index];
			for (int32 Piece = 0; Piece < Shop.Wares.Pieces()[Index]; ++Piece)
			{
				if (IsDirectStageReward(Line.Item))
				{
					Player.ReceiveItem(Line.Item, 0, Player.Body.Motion.Position);
					if (Line.Flag != -1 && Objects->Encounter != nullptr)
					{
						Objects->Encounter->Progress().Flags.set(static_cast<std::size_t>(Line.Flag));
					}
					continue;
				}
				const bool bGraded = ItemKind(Line.Item) == PotionKind || Line.Item == Seedless;
				FWorldItem* Thrown = Objects->MakeWorldItem(Line.Item, bGraded ? Line.HeldGrade() : int8{0}, Hand, {0.0f, 0.0f});
				if (Thrown == nullptr)
				{
					continue;
				}
				const auto Step = static_cast<float>(Combat::RandomBelow(Random, ThrownSteps));
				Thrown->SetVelocity({(Step * Parameters.Float(Parameter::ThrownStep)
					+ Parameters.Float(Parameter::ThrownAcross)) * FacingX, 0.0f});
				Thrown->SetLaunch(Parameters.Float(Parameter::ThrownUp));
			}
		}
	}

	bool FMerchant::SeeOff(const FRefinedPlayer& Player)
	{
		return Look == EMerchantAppearance::Ghost || Look == EMerchantAppearance::Town
			|| Player.Character == PlayerCharacter::Cornelius || Posed(Pose::SeesOff);
	}

	void FMerchant::OpenBoxAction()
	{
		FShopScreen* Shop = ShopOf();
		FExchangeScreen* Exchange = Objects->Screens.Exchange.get();
		if (Shop == nullptr || Exchange == nullptr)
		{
			return;
		}
		if (Sequence.OnEntry(0, true))
		{
			Shop->bPurseHidden = true;
			Exchange->Open();
			return;
		}
		if (Exchange->Step() == ScreenStep::Closed)
		{
			Shop->bPurseHidden = false;
			Request(MerchantAction::Choice);
		}
	}

	void FMerchant::FarewellAction()
	{
		enum : uint16 { SeeingOff, Gone };
		FRefinedPlayer& Player = *Guest();
		if (Sequence.Steps()[1] == SeeingOff)
		{
			if (Sequence.OnEntry(1, true))
			{
				if (FShopScreen* Shop = ShopOf())
				{
					Shop->CloseParts();
				}
				Objects->Camera().Sequence.ReleaseFocus();
			}
			if (SeeOff(Player))
			{
				Sequence.SetStep(1, Gone);
			}
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			ChangeAnimation(Pose::Left);
		}
		Objects->Screens.EndShop();
		Player.LeaveTalk();
		Request(ObjectAction::Idle);
	}
}
