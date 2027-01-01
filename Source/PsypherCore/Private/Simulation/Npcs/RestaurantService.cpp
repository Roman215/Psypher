#include "Simulation/Npcs/RestaurantCook.h"

#include "Presentation/StageConversations.h"
#include "RestaurantCookPoses.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Items/Restaurant.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>
#include <cmath>
#include <iterator>

// His service: the order taken, the dish fetched, brought and set down.
namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		namespace Parameter
		{
			/** Where her table is taken to stand, across from her (at the travelling cook's); where a host lets her dish
			 * down from it. */
			constexpr std::size_t TableAcross = 6209, HostServesAcross = 6211;
			/** Where the dish is set down from her, and how it is let down there: the share of the way a frame and its
			 * most and least, across and down. */
			constexpr std::size_t DishAcross = 6214, DishDown = 6215, DishShare = 6225, DishMostAcross = 6226,
				DishLeastAcross = 6227, DishMostDown = 6228, DishLeastDown = 6229;
			/** His steps back from the table: their gain and their most. */
			constexpr std::size_t BackGain = 6220, BackMost = 6221;
		}

		/** Where he stops from her table: to present the dish, to set it down; how far he steps back from there. */
		constexpr float PresentingAt = -10.0f, ServingAt = -110.0f, StepsBackBy = 70.0f;
		/** How far past his view's end he goes for a dish. */
		constexpr float OutOfView = 100.0f;
		/** Heard from his pots while he is out of sight. */
		constexpr int32 AtWork = 347;
		/** He sets off at this speed. */
		constexpr float SettingOff = 0.1f;

		/** His poses' requests: setting off and going empty-handed; a dish to take away carried, stopped with; the tray
		 * carried, presented, stopped with, his speech over it, the dish let down, his steps back. */
		constexpr int32 SetsOff = 3, Goes = 4, AwayStops = 5, Carries = 15, Stops = 16, Presents = 17, LetsDown = 19,
			StepsBack = 20, WaitsBy = 13;
		/** The track of his pose that holds the dish, and the key past which it leaves his hand. */
		constexpr std::size_t DishTrack = 2;
		constexpr int32 DishLeaves = 10;
		/** The keys of his steps back he moves in; a host's. */
		constexpr int32 StepsFrom = 0, StepsTo = 5, HostStepsFrom = 1, HostStepsTo = 7;
		/** His lines' occasions: his promise of the order, his presenting of the dish. */
		constexpr int32 PromisesOn = 5, PresentsOn = 6;

		/** A value led to another a share of the way a frame, held between a most and a least. */
		float Led(float Value, float To, float Share, float Most, float Least)
		{
			const float Step = (To - Value) * Share;
			if (Value == To)
			{
				return To;
			}
			if (Least <= Step || Step <= -Least)
			{
				return std::max(-Most, std::min(Most, Step)) + Value;
			}
			if (Step <= 0.0f)
			{
				return Value - Least < To ? To : Value - Least;
			}
			return To < Value + Least ? To : Value + Least;
		}
	}

	bool FRestaurantCook::TakesAway() const { return Restaurant::IsTakenAway(Dish); }

	float FRestaurantCook::ServingAcross() const
	{
		return Hosts() ? static_cast<float>(static_cast<int32>(Parameters.Float(Parameter::HostServesAcross))) : ServingAt;
	}

	void FRestaurantCook::OrderAction()
	{
		enum : uint16 { Choosing, Closer, Promises, NothingMore };
		FRefinedPlayer* Player = Guest();
		if (Player == nullptr)
		{
			return;
		}
		switch (Sequence.Steps()[1])
		{
		case Choosing:
		{
			if (Sequence.OnEntry(1, true))
			{
				// A host's table is where she sits, and his camera stays as it is.
				TablePlace = (Hosts() ? 0.0f : Parameters.Float(Parameter::TableAcross)) + Player->Body.Motion.Position[0];
				if (!Hosts())
				{
					Objects->FrameCounter(ECounterView::CookWide);
				}
				Objects->AskCookMenu(At);
			}
			FCookMenu& Menu = Objects->Screens.Cook;
			const FCookMenu::EResult Result = Menu.TakeResult();
			if (Result == FCookMenu::EResult::None)
			{
				return;
			}
			Dish = Menu.Dish;
			Recipe = Menu.Recipe;
			Sequence.SetStep(1, Result == FCookMenu::EResult::Left ? NothingMore : Closer);
			return;
		}
		case Closer:
			if (Hosts())
			{
				Sequence.SetStep(1, Promises);
				return;
			}
			if (Sequence.OnEntry(1, true))
			{
				Objects->FrameCounter(ECounterView::CookClose);
				return;
			}
			if (Objects->Camera().Sequence.HoldingFocus())
			{
				Sequence.SetStep(1, Promises);
			}
			return;
		case Promises:
			if (Sequence.OnEntry(1, true))
			{
				SayOf(PromisesOn);
				ChangeAnimation(PoseOf(7));
			}
			if (LineDone())
			{
				ChangeAnimation(PoseOf(6));
				bOrdered = true;
				Request(CookAction::Fetching);
			}
			return;
		case NothingMore:
			Request(CookAction::Farewell);
			return;
		default:
			return;
		}
	}

	void FRestaurantCook::FetchAction()
	{
		enum : uint16 { Turning, SettingOut, Going, Back };
		switch (Sequence.Steps()[1])
		{
		case Turning:
			if (TurnStep(2))
			{
				VelocityX = FacingX * -SettingOff;
				Sequence.SetStep(1, SettingOut);
			}
			return;
		case SettingOut:
			GainWalk();
			ChangeAnimation(PoseOf(SetsOff));
			if (AnimationEnded())
			{
				Sequence.SetStep(1, Going);
			}
			return;
		case Going:
			GainWalk();
			ChangeAnimation(PoseOf(Goes));
			if (Objects->Camera().Right() < Body.Motion.Position[0] - OutOfView
				|| (Body.Motion.ContactFlags & Contact::WallRight) != 0)
			{
				Sequence.SetStep(1, Back);
			}
			return;
		case Back:
			VelocityX = 0.0f;
			FacingX = 1.0f;
			Objects->PlaySound(AtWork);
			Request(TakesAway() ? CookAction::BringingAway : CookAction::Serving);
			return;
		default:
			return;
		}
	}

	bool FRestaurantCook::WalkUp(int32 Pose, float Across)
	{
		if (Sequence.OnEntry(2, true))
		{
			FacingX = 1.0f;
			VelocityX = FacingX * -SettingOff;
			ChangeAnimation(Pose);
		}
		GainWalk();
		if (TablePlace + Across < Body.Motion.Position[0])
		{
			return false;
		}
		StopAt(TablePlace + Across);
		return true;
	}

	bool FRestaurantCook::CarryDish()
	{
		enum : uint16 { ToPresent, Stopping, Presenting, ToServe, StoppingToServe };
		const bool bAway = TakesAway();
		const int32 Walking = PoseOf(bAway ? Goes : Carries), Stopped = PoseOf(bAway ? AwayStops : Stops);
		if (Hosts())
		{
			return CarryHostsDish(bAway, Walking, Stopped);
		}
		switch (Sequence.Steps()[2])
		{
		case ToPresent:
			if (bAway)
			{
				Sequence.SetStep(2, ToServe);
			}
			else if (WalkUp(Walking, PresentingAt))
			{
				Sequence.SetStep(2, Stopping);
			}
			return false;
		case Stopping:
			ChangeAnimation(Stopped);
			if (AnimationEnded())
			{
				Sequence.SetStep(2, Presenting);
			}
			return false;
		case Presenting:
			if (Sequence.OnEntry(2, true))
			{
				ChangeAnimation(PoseOf(bAway ? 1 : Presents));
				SayOf(PresentsOn);
			}
			if (LineDone())
			{
				Sequence.SetStep(2, ToServe);
			}
			return false;
		case ToServe:
			if (WalkUp(Walking, ServingAt))
			{
				Sequence.SetStep(2, StoppingToServe);
			}
			return false;
		case StoppingToServe:
			ChangeAnimation(Stopped);
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FRestaurantCook::CarryHostsDish(bool bAway, int32 Walking, int32 Stopped)
	{
		// A host walks straight up to where he lets the dish down, and presents it there.
		enum : uint16 { ToServe, Stopping, Presenting };
		switch (Sequence.Steps()[2])
		{
		case ToServe:
			if (WalkUp(Walking, ServingAcross()))
			{
				Sequence.SetStep(2, Stopping);
			}
			return false;
		case Stopping:
			ChangeAnimation(Stopped);
			if (!AnimationEnded())
			{
				return false;
			}
			if (bAway)
			{
				return true;
			}
			Sequence.SetStep(2, Presenting);
			return false;
		case Presenting:
			if (Sequence.OnEntry(2, true))
			{
				ChangeAnimation(PoseOf(Presents));
				SayOf(PresentsOn);
			}
			return LineDone();
		default:
			return false;
		}
	}

	void FRestaurantCook::PrepareDish()
	{
		bCarries = true;
		DishInBag = Dish;
		FWorldItem* Made = Objects->MakeHeldItem(Dish);
		if (Made == nullptr)
		{
			return;
		}
		Made->User = this;
		Made->SilenceBody();
		Made->SetHeld(true);
		Made->SceneView = SceneView;
		Made->DrawLayer = Guest()->DrawnLayer() + 1;
		HeldDish = Made;
		Seize(*Made);
	}

	void FRestaurantCook::ReleaseDish()
	{
		HeldDish->SetHeld(false);
		if (HeldBody() == HeldDish)
		{
			LetHeldGo();
		}
		HeldDish->LetGo();
	}

	bool FRestaurantCook::HandDish()
	{
		ChangeAnimation(PoseOf(LetsDown));
		// A host's dish stays in his hands until it is set down.
		if (AnimationEnded() || Hosts())
		{
			return AnimationEnded();
		}
		const auto& Tracks = BodySprite.Tracks;
		const int32 Key = DishTrack < Tracks.size() ? Tracks[DishTrack].Key + Tracks[DishTrack].Start : 0;
		if (Key <= DishLeaves || HeldDish == nullptr)
		{
			return false;
		}
		HeldDish->DrawBefore(*Guest());
		ReleaseDish();
		const std::array<float, 2>& Hers = Guest()->Body.Motion.Position;
		std::array<float, 2>& Place = HeldDish->Body.Motion.Position;
		const float Share = Parameters.Float(Parameter::DishShare);
		Place[0] = Led(Place[0], Parameters.Float(Parameter::DishAcross) + Hers[0], Share,
			Parameters.Float(Parameter::DishMostAcross), Parameters.Float(Parameter::DishLeastAcross));
		Place[1] = Led(Place[1], Parameters.Float(Parameter::DishDown) + Hers[1], Share,
			Parameters.Float(Parameter::DishMostDown), Parameters.Float(Parameter::DishLeastDown));
		return false;
	}

	void FRestaurantCook::PlaceDish()
	{
		const FRefinedPlayer* Player = Guest();
		ReleaseDish();
		// Some dishes stand a little lower, the more so before Mercedes.
		float Lower = 0.0f;
		if (Recipe == 673 || Recipe == 692 || Recipe == 703)
		{
			Lower = 3.0f;
		}
		else if (Recipe == 672 || Recipe == 691)
		{
			Lower = 2.0f;
		}
		if (Lower != 0.0f && Player->Character == PlayerCharacter::Mercedes)
		{
			Lower += 2.0f;
		}
		const std::array<float, 2>& Hers = Player->Body.Motion.Position;
		HeldDish->Body.Motion.Position = {Parameters.Float(Parameter::DishAcross) + Hers[0],
			Parameters.Float(Parameter::DishDown) + Lower + Hers[1]};
		if (ServedDish != nullptr && ServedDish != HeldDish)
		{
			ServedDish->EndTask();
		}
		ServedDish = HeldDish;
	}

	void FRestaurantCook::ServeAction()
	{
		enum : uint16 { Bringing, LettingDown = 2, SettingDown = 3, SteppingBack = 4 };
		switch (Sequence.Steps()[1])
		{
		case Bringing:
			if (Sequence.OnEntry(1, true))
			{
				PrepareDish();
			}
			if (CarryDish())
			{
				Sequence.SetStep(1, LettingDown);
			}
			return;
		case LettingDown:
			if (HandDish())
			{
				Sequence.SetStep(1, SettingDown);
			}
			return;
		case SettingDown:
			if (HeldDish != nullptr)
			{
				HeldDish->DrawBefore(*Guest());
				PlaceDish();
			}
			Sequence.SetStep(1, SteppingBack);
			return;
		case SteppingBack:
			StepBackFromTable();
			return;
		default:
			return;
		}
	}

	void FRestaurantCook::StepBackFromTable()
	{
		if (Sequence.OnEntry(1, true))
		{
			ChangeAnimation(PoseOf(StepsBack));
		}
		const float Goal = TablePlace + ServingAcross() + StepsBackBy;
		const int32 From = Hosts() ? HostStepsFrom : StepsFrom, To = Hosts() ? HostStepsTo : StepsTo;
		const float Gain = Parameters.Float(Parameter::BackGain) * AnimationRate;
		const float Most = AnimationRate * Parameters.Float(Parameter::BackMost);
		if (!bSkips)
		{
			if ((BodySprite.Flags & Simulation::SpriteFlags::Playing) != 0 && !BodySprite.Tracks.empty())
			{
				const int32 Key = BodySprite.Tracks[0].Key + BodySprite.Tracks[0].Start;
				if (From <= Key && Key < To)
				{
					VelocityX = GainedSpeed(VelocityX, Gain, Most);
				}
				else
				{
					KeepSpeedAcross(AnimationRate, 0.0f);
				}
			}
			else
			{
				KeepSpeedAcross(AnimationRate, 0.0f);
			}
		}
		else if (constexpr float Near = 20.0f; Near < std::fabs(Goal - Body.Motion.Position[0]))
		{
			VelocityX = GainedSpeed(VelocityX, Gain, Most);
		}
		else
		{
			KeepSpeedAcross(1.0f, 0.0f);
		}
		const bool bThere = Goal <= Body.Motion.Position[0];
		if (!bThere && !AnimationEnded())
		{
			return;
		}
		if (bThere)
		{
			StopAt(Goal);
		}
		VelocityX = 0.0f;
		ChangeAnimation(PoseOf(WaitsBy));
		Request(CookAction::StandingBy);
	}

	void FRestaurantCook::StandByAction()
	{
		FRefinedPlayer* Player = Guest();
		KeepSpeedAcross(1.0f, 0.0f);
		if (Player == nullptr)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			Player->EatServedDish();
		}
		if (Player->Action() == PlayerAction::Seated)
		{
			Request(CookAction::Finishing);
		}
	}
}
