#include "Simulation/Player/RefinedPlayer.h"

#include "Simulation/Data/ItemUseData.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Npcs/RestaurantCook.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StageFixtures.h"
#include "Simulation/Props/RestaurantPiece.h"

// Her meal at a restaurant: she sits down at the travelling cook's table, or comes in to a town's, eats what is set
// before her, and gets up again, or walks out.
namespace Psypher
{
	namespace
	{
		namespace Parameter
		{
			constexpr std::size_t HurriedPace = 6143;
			/** Backing to the seat: the pace of her pose, and how fast at most. */
			constexpr std::size_t SeatingPace = 6223, SeatingMost = 6224;
			/** Where she sits at a town's table. */
			constexpr std::size_t TownSeat = 6222;
		}

		/** Her poses' requests: up from where she stands; backing to the seat; walking to it and turning before it;
		 * sitting down; settling, and sitting; getting up. */
		constexpr int32 Straightens = 20059, BacksToSeat = 20058, WalksToSeat = 20077, TurnsAtSeat = 20079,
			SitsDown = 20080, Settles = 20083, Sits = 20084, GetsUp = 20082;

		/** How a dish is taken up by its use, eaten a bite at a time and finished; a spoonful or a draught is let go once its
		 * pose has played, a bite of any other chewed for the dish's frames. */
		struct FEating
		{
			int32 Takes, Bites, Finishes;
			bool bPlaysOut;
		};
		constexpr FEating Plain{20086, 20087, 20088, false}, Spooned{20089, 20090, 20091, true},
			Drunk{20092, 20093, 20094, true};
		constexpr int32 SpoonedUse = 9, DrunkUse = 10;

		/** Walking to her seat: what she gains a frame and her most; backing to it: what she sets off with and gains; how
		 * she brakes before it. */
		constexpr float WalkGain = 0.4f, WalkMost = 2.0f, BackStart = -0.1f, BackGain = 0.5f, Brake = 0.5f;
		/** How far into its pose a bite is taken. */
		constexpr float BiteAt = 80.0f;

		/** At a town's table, her poses' requests: walking, as she comes in and goes; braking at her seat; sitting down;
		 * rising from it; turning to go. */
		constexpr int32 WalksAtTable = 20071, BrakesAtSeat = 20072, SitsAtSeat = 20074, RisesFromSeat = 20076,
			TurnsToGo = 20073;
		/** Where she comes in from, what she sets off and gains with, and how far she walks before she brakes at her
		 * seat; how fast she walks out. */
		constexpr float ComesInFrom = 100.0f, ComingStart = 0.1f, BrakesPast = 215.0f, WalksOut = -2.0f;
		/** The table's scenery, drawn over her; the town's door she leaves by. */
		constexpr std::string_view TableScenery = "TABLE", TownDoor = "PORTAL00";
	}

	void FRefinedPlayer::SitDownWith(FRestaurantCook& TableCook)
	{
		Cook = &TableCook;
		Request(PlayerAction::SittingDown);
	}

	void FRefinedPlayer::EatServedDish() { Request(PlayerAction::Dining); }

	void FRefinedPlayer::LeaveTable() { Request(PlayerAction::GettingUp); }

	void FRefinedPlayer::WalkOut() { Request(PlayerAction::WalkingOut); }

	void FRefinedPlayer::HideShadowAtTable()
	{
		if (Character == PlayerCharacter::Mercedes || Character == PlayerCharacter::Velvet)
		{
			ObjectFlags[2] |= ObjectFlags::Object2::Shadowless;
		}
	}

	bool FRefinedPlayer::AtRestaurant() const
	{
		return PlayerAction::Seated <= Action() && Action() <= PlayerAction::GettingUp;
	}

	void FRefinedPlayer::TableAction(uint16 Number)
	{
		switch (Number)
		{
		case PlayerAction::Seated:
			if (Objects->TownTable())
			{
				HideShadowAtTable();
			}
			VelocityX = 0.0f;
			return;
		case PlayerAction::ComingToTable:
			ComeToTableAction();
			return;
		case PlayerAction::SittingDown:
			SitDownAction();
			return;
		case PlayerAction::Dining:
			if (Objects->TownTable())
			{
				HideShadowAtTable();
			}
			DineAction();
			return;
		case PlayerAction::WalkingOut:
			WalkOutAction();
			return;
		case PlayerAction::GettingUp:
			if (Sequence.OnEntry(0, true))
			{
				if (FStageMusic* Music = Objects != nullptr ? Objects->Music() : nullptr)
				{
					Music->Resume(Objects->MusicBattle());
				}
				bSitsAtTable = false;
			}
			ChangeAnimation(GetsUp);
			if (AnimationEnded())
			{
				Request(PlayerAction::Idle);
			}
			return;
		default:
			return;
		}
	}

	float FRefinedPlayer::SeatPlace() const
	{
		for (const FRefinedObject* Object : Objects->Objects())
		{
			if (Object->ObjectType == FRestaurantPiece::Type && Object->Variant == FRestaurantPiece::Seat && !Object->Ended())
			{
				return Object->Body.Motion.Position[0];
			}
		}
		return 0.0f;
	}

	void FRefinedPlayer::SitDownAction()
	{
		enum : uint16 { Straightening, ChoosingWay, Walking, Backing, Arriving, Sitting, Settling };
		const float Seat = SeatPlace();
		const auto PoseTurnsOver = [this] { return AnimationEnded() || BodySprite.MainTrackTurnedBack(); };
		float& X = Body.Motion.Position[0];
		if (Sequence.OnEntry(0, true))
		{
			if (FStageMusic* Music = Objects != nullptr ? Objects->Music() : nullptr)
			{
				Music->Dine();
			}
			LayAsideForTalk();
		}
		switch (Sequence.Steps()[1])
		{
		case Straightening:
			if (0 <= MapAnimation(Straightens))
			{
				ChangeAnimation(Straightens);
				if (!AnimationEnded())
				{
					return;
				}
			}
			Sequence.SetStep(1, ChoosingWay);
			return;
		case ChoosingWay:
			Sequence.SetStep(1, FacingX <= 0.0f ? Walking : Backing);
			return;
		case Walking:
			if (Sequence.Steps()[2] == 0)
			{
				if (Sequence.OnEntry(2, true))
				{
					ChangeAnimation(WalksToSeat);
					VelocityX = FacingX;
				}
				VelocityX = GainedSpeed(VelocityX, WalkGain, WalkMost);
				if (X <= Seat)
				{
					// The step between, which would brake her first, is passed by: she slides on as she turns.
					Sequence.SetStep(2, 2);
				}
				return;
			}
			if (Sequence.OnEntry(2, true))
			{
				ChangeAnimation(TurnsAtSeat);
				FacingX = -FacingX;
			}
			if (PoseTurnsOver())
			{
				Sequence.SetStep(1, Arriving);
			}
			return;
		case Backing:
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(BacksToSeat);
				VelocityX = FacingX * BackStart;
			}
			AnimationRate = Parameters.Float(Parameter::SeatingPace);
			VelocityX = GainedSpeed(VelocityX, BackGain, Parameters.Float(Parameter::SeatingMost));
			if (X <= Seat)
			{
				Sequence.SetStep(1, Arriving);
			}
			return;
		case Arriving:
			KeepSpeedAcross(Brake, 0.0f);
			if (PoseTurnsOver())
			{
				X = Seat;
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				Sequence.SetStep(1, Sitting);
			}
			return;
		case Sitting:
			if (Sequence.OnEntry(1, true))
			{
				FacingX = 1.0f;
			}
			ChangeAnimation(SitsDown);
			if (AnimationEnded())
			{
				bSitsAtTable = true;
				Sequence.SetStep(1, Settling);
			}
			return;
		case Settling:
			SettleAtTable();
			return;
		default:
			return;
		}
	}

	void FRefinedPlayer::ComeToTableAction()
	{
		enum : uint16 { Entering, Walking, Braking, Sitting, Settling };
		const auto PoseTurnsOver = [this] { return AnimationEnded() || BodySprite.MainTrackTurnedBack(); };
		float& X = Body.Motion.Position[0];
		if (Sequence.OnEntry(0, true))
		{
			LayAsideForTalk();
		}
		HideShadowAtTable();
		switch (Sequence.Steps()[1])
		{
		case Entering:
			if (Sequence.OnEntry(1, true))
			{
				X = ComesInFrom;
				ChangeAnimation(WalksAtTable);
				FacingX = 1.0f;
				VelocityX = FacingX * ComingStart;
				// The table stands before her as she sits at it.
				if (Objects->TownTable() && Objects->Fixtures != nullptr)
				{
					Objects->Fixtures->DrawInLayer(TableScenery, DrawLayer + 1);
				}
			}
			Sequence.SetStep(1, Walking);
			return;
		case Walking:
			VelocityX = GainedSpeed(VelocityX, WalkGain, WalkMost);
			if (BrakesPast < X)
			{
				Sequence.SetStep(1, Braking);
			}
			return;
		case Braking:
			KeepSpeedAcross(Brake, 0.0f);
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(BrakesAtSeat);
			}
			if (PoseTurnsOver())
			{
				X = Parameters.Float(Parameter::TownSeat);
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				Sequence.SetStep(1, Sitting);
			}
			return;
		case Sitting:
			ChangeAnimation(SitsAtSeat);
			if (AnimationEnded())
			{
				bSitsAtTable = true;
				Sequence.SetStep(1, Settling);
			}
			return;
		case Settling:
			SettleAtTable();
			return;
		default:
			return;
		}
	}

	void FRefinedPlayer::WalkOutAction()
	{
		enum : uint16 { Rising, Turning, Leaving, Gone };
		HideShadowAtTable();
		switch (Sequence.Steps()[1])
		{
		case Rising:
			if (Sequence.OnEntry(1, true))
			{
				bSitsAtTable = false;
			}
			ChangeAnimation(RisesFromSeat);
			if (AnimationEnded())
			{
				Sequence.SetStep(1, Turning);
			}
			return;
		case Turning:
			if (Sequence.OnEntry(1, true))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				FacingX = -FacingX;
				if (MapAnimation(TurnsToGo) < 0)
				{
					Sequence.SetStep(1, Leaving);
					return;
				}
				SetAnimation(TurnsToGo);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, Leaving);
			}
			return;
		case Leaving:
			ObjectFlags[1] |= ObjectFlags::Object1::PassesViewWalls;
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(WalksAtTable);
				return;
			}
			VelocityX = WalksOut;
			if ((Body.Motion.ContactFlags & ObjectFlags::Contact::WallLeft) != 0)
			{
				Objects->LeaveBy(TownDoor);
				Sequence.SetStep(1, Gone);
			}
			return;
		case Gone:
			if (!Objects->TownTable())
			{
				Request(PlayerAction::Idle);
			}
			return;
		default:
			return;
		}
	}

	void FRefinedPlayer::SettleAtTable()
	{
		ChangeAnimation(Settles);
		if (AnimationEnded())
		{
			ChangeAnimation(Sits);
			Request(PlayerAction::Seated);
		}
	}

	void FRefinedPlayer::DineAction()
	{
		enum : uint16 { TakingUp, Biting, Finishing, Settling };
		if (Cook == nullptr)
		{
			Request(PlayerAction::Seated);
			return;
		}
		const int32 Use = ItemUseData::Uses[Cook->DishLeft()].Use;
		const FEating& Eats = Use == DrunkUse ? Drunk : Use == SpoonedUse ? Spooned : Plain;
		switch (Sequence.Steps()[1])
		{
		case TakingUp:
			ChangeAnimation(Eats.Takes);
			if (AnimationEnded())
			{
				Sequence.SetStep(1, Biting);
			}
			return;
		case Biting:
			ChangeAnimation(Eats.Bites);
			if (TakeBite(Eats.bPlaysOut))
			{
				SetAnimation(Eats.Bites);
				Sequence.SetStep(1, Biting);
			}
			return;
		case Finishing:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(Eats.Finishes);
			}
			if (AnimationEnded())
			{
				Cook->DishEaten();
				Sequence.SetStep(1, Settling);
			}
			return;
		case Settling:
			SettleAtTable();
			return;
		default:
			return;
		}
	}

	bool FRefinedPlayer::TakeBite(bool bPlaysOut)
	{
		constexpr uint16 Finishing = 2;
		enum : uint16 { Reaching, Chewing, PlayingOut };
		const ItemUseData::FItemUse& Use = ItemUseData::Uses[Cook->DishLeft()];
		switch (Sequence.Steps()[2])
		{
		case Reaching:
			if (BodySprite.Time < (Cook->Skips() ? 0.0f : BiteAt))
			{
				return false;
			}
			if (Use.Emptied == 0)
			{
				Sequence.SetStep(1, Finishing);
			}
			else
			{
				Cook->TurnDish();
			}
			Sequence.SetStep(2, bPlaysOut ? PlayingOut : Chewing);
			return false;
		case Chewing:
		{
			uint32 Frames = Cook->Skips() ? 0u : static_cast<uint32>(Use.Frames);
			if (Cook->Hurries())
			{
				Frames /= static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::HurriedPace)));
			}
			if (Sequence.Ages()[1] < Frames)
			{
				return false;
			}
			break;
		}
		case PlayingOut:
			if (!AnimationEnded() && !BodySprite.MainTrackTurnedBack())
			{
				return false;
			}
			break;
		default:
			return false;
		}
		if (Use.Emptied != 0)
		{
			return true;
		}
		Sequence.SetStep(1, Finishing);
		return false;
	}
}
