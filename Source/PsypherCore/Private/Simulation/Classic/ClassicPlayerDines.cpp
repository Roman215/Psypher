#include "Simulation/Classic/ClassicKitchen.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicWorld.h"

#include <algorithm>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr float Gravity = 0.7f, MostFall = 32.0f;
		/** She comes in from outside at the left: in the restaurant from nearer. Her chair is at so much, and she walks to it. */
		constexpr float ComesFrom = -100.0f, ComesFromInRestaurant = 50.0f, ComesBelow = 100.0f, Chair = 217.0f, NearChair = 215.0f;
		constexpr float WalksBy = 0.4f, MostWalk = 2.0f;
		/** The steps before she comes in, the step within an eating her dish is half eaten and then eaten; and before she is gone. */
		constexpr uint16 ComesAfter = 101, EatenAt = 61, GoneAfter = 11;
	}

	void FClassicPlayer::Dine(uint8 From, EClassicKitchen At)
	{
		DinesAt = At;
		// She comes in and goes out past where the room may be walked.
		bLeavesArea = true;
		if (State() != ClassicDoes::Dines)
		{
			if (const FDining* const Table = Dining(); Table != nullptr && !Table->Art.Animations.empty()) { UseArt(World.FindArt(Table->Art)); }
			SetState(ClassicDoes::Dines);
		}
		Enter(From);
	}

	void FClassicPlayer::Feed(int32 More, int32 Mends, int32 Most)
	{
		Fed = std::min(Fed + More, Most);
		Mend(Mends, false);
		Reckon();
	}

	void FClassicPlayer::Dines()
	{
		enum : uint8 { SitsDown, Sits, HasEaten = 3, EatsFirst = 4, EatsLast = 6, Leaves = 7 };
		(void)Fall(Gravity, MostFall);
		const FDining* const Table = Dining();
		if (Table == nullptr) { return; }
		const float Outside = DinesAt == EClassicKitchen::Restaurant ? ComesFromInRestaurant : ComesFrom;
		const auto Shows = [this](int32 Animation) { ChangeAnimation(Animation); };
		const auto Eaten = [this](int32 Phase)
		{
			if (World.Kitchens != nullptr && World.Kitchens->Kitchen() != nullptr) { World.Kitchens->Kitchen()->DishPhase = Phase; }
		};
		const uint8 Now = Part();
		if (Now == SitsDown)
		{
			switch (Beat())
			{
			case 0:
				if (BeatBegins())
				{
					Place = {Outside, ComesBelow};
					SetAnimation(Table->SitsDown[0]);
					Face(1.0f);
				}
				if (ComesAfter <= BeatSteps()) { EnterBeat(1); }
				break;
			case 1:
				if (BeatBegins()) { Shows(Table->SitsDown[1]); }
				Push(WalksBy, MostWalk);
				if (NearChair < Place[0]) { EnterBeat(2); }
				break;
			case 2:
				(void)Slow(0.5f);
				Shows(Table->SitsDown[2]);
				if (AnimationOver())
				{
					Place[0] = Chair;
					Speed[0] = 0.0f;
					EnterBeat(3);
				}
				break;
			case 3:
				Shows(Table->SitsDown[3]);
				if (AnimationOver()) { EnterBeat(4); }
				break;
			case 4:
				Shows(Table->SitsDown[4]);
				if (AnimationOver()) { Enter(Sits); }
				break;
			default: break;
			}
			return;
		}
		if (Now == HasEaten)
		{
			if (Beat() == 0)
			{
				Shows(Table->SitsDown[4]);
				if (AnimationOver()) { EnterBeat(1); }
			}
			else { Shows(Table->Sits); }
			return;
		}
		if (EatsFirst <= Now && Now <= EatsLast)
		{
			const std::size_t Way = static_cast<std::size_t>(Now - EatsFirst);
			const std::array<int16, 3>& Eats = Table->Eats[Way];
			// The first way of eating is half done and done at a step within its turns; the others at their ends.
			const bool bByStep = Way == 0;
			switch (Beat())
			{
			case 0:
				Shows(Table->Takes);
				if (AnimationOver()) { EnterBeat(1); }
				break;
			case 1:
				Shows(Eats[0]);
				if (AnimationOver())
				{
					SetAnimation(Eats[1]);
					EnterBeat(2);
				}
				break;
			case 2:
			case 3:
			{
				const int32 Phase = Beat() - 1;
				if (bByStep && BeatSteps() == EatenAt) { Eaten(Phase); }
				if (!AnimationOver()) { break; }
				if (!bByStep) { Eaten(Phase); }
				SetAnimation(Beat() == 2 ? Eats[1] : Eats[2]);
				EnterBeat(static_cast<uint8>(Beat() + 1));
				break;
			}
			case 4:
				if (AnimationOver()) { Enter(HasEaten); }
				break;
			default: break;
			}
			return;
		}
		if (Now == Leaves)
		{
			const std::array<int16, 6>& Goes = Table->Leaves;
			switch (Beat())
			{
			case 0:
				Shows(Goes[0]);
				if (AnimationOver()) { EnterBeat(1); }
				break;
			case 1:
				if (Goes[1] < 0)
				{
					EnterBeat(2);
					break;
				}
				Shows(Goes[1]);
				if (AnimationOver()) { EnterBeat(2); }
				break;
			case 2:
				if (0.0f <= Side)
				{
					Face(-1.0f);
					SetAnimation(Goes[2]);
				}
				else if (Animation() != Goes[2] || AnimationOver()) { EnterBeat(3); }
				break;
			case 3:
				Push(WalksBy, MostWalk);
				Shows(Goes[3]);
				if (AnimationOver()) { EnterBeat(4); }
				break;
			case 4:
				if (BeatBegins()) { Shows(Goes[4]); }
				Push(WalksBy, MostWalk);
				if (Place[0] < Outside) { EnterBeat(5); }
				break;
			case 5:
				if (BeatBegins()) { Shows(Goes[5]); }
				if (GoneAfter <= BeatSteps()) { SetState(InScene); }
				break;
			default: break;
			}
			return;
		}
		// She sits.
		if (Begins()) { Shows(Table->Sits); }
	}
}
