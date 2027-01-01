#include "Simulation/Objects/BattleDirector.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Enemies/RefinedEnemy.h"
#include "Simulation/Objects/ObjectGroups.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StagePlaces.h"
#include "Simulation/StageCamera.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace Psypher
{
	namespace
	{
		/** The frames between two hand-outs of targets. */
		constexpr uint32 Interval = 5;
		/** The width of a band of distance from the target, and the distance a waiting place is drawn within beyond its
		 * band's start. */
		constexpr float BandWidth = 150.0f, WaitLeast = 20.0f, WaitMost = 130.0f;
		/** A battle class takes no part in the budgets. */
		constexpr int32 Unbudgeted = 2;
		/** The straight distance between two objects' places. */
		float Distance(const FStageCameraLayout& Stage, const FRefinedObject& From, const FRefinedObject& To)
		{
			const auto& A = From.Body.Motion.Position;
			const auto& B = To.Body.Motion.Position;
			const float Across = A[0] - StagePlaces::NearerX(&Stage, A[0], B[0]);
			const float Down = A[1] - B[1];
			return std::sqrt(Across * Across + Down * Down);
		}

		/** The distance across between two objects' places. */
		float DistanceAcross(const FStageCameraLayout& Stage, const FRefinedObject& From, const FRefinedObject& To)
		{
			const float X = From.Body.Motion.Position[0];
			return std::fabs(X - StagePlaces::NearerX(&Stage, X, To.Body.Motion.Position[0]));
		}

		/** The band of distance across an enemy stands in from its target. */
		std::size_t BandOf(float Across)
		{
			return static_cast<std::size_t>(std::min(static_cast<int32>(Across / BandWidth), 4));
		}

		/** The enemy lets go of its target and waits. */
		void Withdraw(FRefinedEnemy& Enemy)
		{
			Enemy.Aggression = EAggression::Waiting;
			Enemy.Target = nullptr;
		}

		/** An enemy of a target's hostile side the director considers, with its row. */
		const FCharacterCombat* Considered(const FRefinedObject& Target, FRefinedEnemy& Enemy)
		{
			if (!ObjectGroups::Hostile(Target.Group, Enemy.Group))
			{
				return nullptr;
			}
			return FindCharacterCombat(Enemy.ObjectType, Enemy.Variant);
		}
	}

	void FBattleDirector::Step(FRefinedObjects& Objects)
	{
		if (Objects.FrameCount() % Interval == 0)
		{
			for (FRefinedObject* Object : Objects.Objects())
			{
				if (Object->IsPlayer())
				{
					AssignTargets(Objects, Object->BattleTarget());
					break;
				}
			}
			for (FRefinedEnemy* Ally : Allies)
			{
				AssignTargets(Objects, *Ally);
			}
			if (!Allies.empty())
			{
				for (FRefinedObject* Object : Objects.Objects())
				{
					if (FRefinedEnemy* Enemy = Object->AsEnemy())
					{
						AssignAllies(Objects, *Enemy);
					}
				}
			}
		}
		WatchItemSlots(Objects.Settings.Difficulty);
	}

	bool FBattleDirector::ItemSlotFree(EDifficulty Difficulty) const
	{
		const int32 Count = std::min(CombatDifficulty::ItemSlots(Difficulty), static_cast<int32>(ItemSlots.size()));
		for (int32 Index = 0; Index < Count; ++Index)
		{
			if (ItemSlots[static_cast<std::size_t>(Index)].Frames == 0
				&& ItemSlots[static_cast<std::size_t>(Index)].Holder == nullptr)
			{
				return true;
			}
		}
		return false;
	}

	void FBattleDirector::TakeItemSlot(FRefinedObject& Holder, uint16 Action, EDifficulty Difficulty)
	{
		// Every free slot is taken (the loop goes on past the first).
		const int32 Count = std::min(CombatDifficulty::ItemSlots(Difficulty), static_cast<int32>(ItemSlots.size()));
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FItemSlot& Slot = ItemSlots[static_cast<std::size_t>(Index)];
			if (Slot.Frames == 0 && Slot.Holder == nullptr)
			{
				constexpr int32 Held = 10;
				Slot.Holder = &Holder;
				Slot.Action = Action;
				Slot.Frames = Held;
			}
		}
	}

	void FBattleDirector::WatchItemSlots(EDifficulty Difficulty)
	{
		for (FItemSlot& Slot : ItemSlots)
		{
			if (0 < Slot.Frames)
			{
				--Slot.Frames;
			}
			if (Slot.Frames != 0)
			{
				continue;
			}
			if (Slot.Holder == nullptr)
			{
				Slot = FItemSlot{};
			}
			else if (Slot.Holder->Action() != Slot.Action && Slot.Shot == nullptr)
			{
				Slot = FItemSlot{};
				Slot.Frames = CombatDifficulty::RetargetTime(Difficulty);
			}
		}
	}

	void FBattleDirector::KeepItemShot(const FRefinedObject& Holder, const FRefinedObject& Shot, EDifficulty Difficulty)
	{
		const int32 Count = std::min(CombatDifficulty::ItemSlots(Difficulty), static_cast<int32>(ItemSlots.size()));
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FItemSlot& Slot = ItemSlots[static_cast<std::size_t>(Index)];
			if (Slot.Holder == &Holder)
			{
				Slot.Shot = &Shot;
			}
		}
	}

	void FBattleDirector::FightBeside(FRefinedEnemy& Ally)
	{
		if (std::ranges::find(Allies, &Ally) == Allies.end())
		{
			Allies.push_back(&Ally);
		}
	}

	void FBattleDirector::Forget(const FRefinedObject& Gone)
	{
		std::erase_if(Allies, [&Gone](const FRefinedEnemy* Ally) { return static_cast<const FRefinedObject*>(Ally) == &Gone; });
		for (FItemSlot& Slot : ItemSlots)
		{
			if (Slot.Holder == &Gone)
			{
				Slot.Holder = nullptr;
			}
			if (Slot.Shot == &Gone)
			{
				Slot.Shot = nullptr;
			}
		}
	}

	void FBattleDirector::CountPlaces(FRefinedObjects& Objects, const FRefinedObject& Target)
	{
		Sides = {};
		Bands = {};
		for (FRefinedObject* Object : Objects.Objects())
		{
			FRefinedEnemy* Enemy = Object->AsEnemy();
			if (Enemy == nullptr || Considered(Target, *Enemy) == nullptr)
			{
				continue;
			}
			if (Enemy->HitPoints == 0 || Enemy->Action() == ObjectAction::Down)
			{
				Withdraw(*Enemy);
				continue;
			}
			const float X = Enemy->Body.Motion.Position[0];
			const float TargetX = Target.Body.Motion.Position[0];
			const std::size_t Side = TargetX <= X ? 1 : 0;
			++Bands[Side][BandOf(std::fabs(X - TargetX))];
			++Sides[Side];
		}
	}

	void FBattleDirector::PlaceToWait(FRefinedEnemy& Enemy, const FRefinedObject& Target,
		Simulation::FMersenneTwister& Random)
	{
		const float X = Enemy.Body.Motion.Position[0];
		const float TargetX = Target.Body.Motion.Position[0];
		// It keeps its own side unless the other has fewer enemies, and takes the farthest of the emptiest bands there.
		const std::size_t Own = TargetX <= X ? 1 : 0;
		const std::size_t Side = Sides[Own] <= Sides[1 - Own] ? Own : 1 - Own;
		std::size_t Band = 0;
		int32 Fewest = std::min(Bands[Side][0], 100000);
		for (std::size_t Index = 1; Index < BandCount; ++Index)
		{
			if (Bands[Side][Index] <= Fewest)
			{
				Fewest = Bands[Side][Index];
				Band = Index;
			}
		}
		const float Beyond = Combat::RandomBetween(Random, WaitLeast, WaitMost);
		const std::size_t From = BandOf(std::fabs(X - TargetX));
		const float Direction = Side == 1 ? 1.0f : -1.0f;
		Enemy.WaitX = Direction * (static_cast<float>(Band) * BandWidth + Beyond) + TargetX;
		Bands[Own][From] = std::max(0, Bands[Own][From] - 1);
		++Bands[Side][Band];
		Sides[Own] = std::max(0, Sides[Own] - 1);
		++Sides[Side];
	}

	void FBattleDirector::AssignTargets(FRefinedObjects& Objects, FRefinedObject& Target)
	{
		CountPlaces(Objects, Target);
		const FCombatSettings& Settings = Objects.Settings;
		const std::array<float, 2> Budgets = {CombatDifficulty::MeleeBudget(Settings.Difficulty, Settings.GameMode),
			CombatDifficulty::RangedBudget(Settings.Difficulty, Settings.GameMode)};
		std::array<float, 2> Spent{};
		std::array<std::vector<FRefinedEnemy*>, 2> Sent;
		const FStageCameraLayout& Stage = Objects.Stage();
		for (FRefinedObject* Object : Objects.Objects())
		{
			FRefinedEnemy* Enemy = Object->AsEnemy();
			const FCharacterCombat* Row = Enemy != nullptr ? Considered(Target, *Enemy) : nullptr;
			if (Row == nullptr)
			{
				continue;
			}
			if (Enemy->HitPoints == 0 || Enemy->Action() == ObjectAction::Down)
			{
				Withdraw(*Enemy);
				continue;
			}
			const int32 Class = Row->BattleClass();
			if (!Target.CanBeTargeted())
			{
				continue;
			}
			EAggression Aggression = EAggression::Attacking;
			if (Class != Unbudgeted)
			{
				if (Class != 0 && Class != 1)
				{
					continue;
				}
				const std::size_t Budget = static_cast<std::size_t>(Class);
				const float Cost = Row->BattleCost();
				std::vector<FRefinedEnemy*>& List = Sent[Budget];
				bool bSent = true;
				if (Budgets[Budget] < Cost + Spent[Budget])
				{
					// Over the budget: it displaces the first enemy sent of no less cost that stands farther away, or
					// is held back.
					const float Away = Distance(Stage, *Enemy, Target);
					const auto Displaced = std::find_if(List.begin(), List.end(), [&](const FRefinedEnemy* Other)
					{
						const FCharacterCombat* OtherRow = FindCharacterCombat(Other->ObjectType, Other->Variant);
						return !(OtherRow->BattleCost() < Cost) && Away < Distance(Stage, *Other, Target);
					});
					if (Displaced == List.end())
					{
						bSent = false;
						Aggression = EAggression::HeldBack;
						if (Enemy->WaitX == FRefinedEnemy::NoWaitingPlace)
						{
							PlaceToWait(*Enemy, Target, Objects.Random());
						}
					}
					else
					{
						FRefinedEnemy& Other = **Displaced;
						List.erase(Displaced);
						Spent[Budget] -= FindCharacterCombat(Other.ObjectType, Other.Variant)->BattleCost();
						Other.Aggression = EAggression::HeldBack;
						Other.Target = &Target;
					}
				}
				if (bSent)
				{
					List.push_back(Enemy);
					Spent[Budget] = Cost + Spent[Budget];
				}
			}
			// An enemy on another target nearer to it keeps that one.
			if (Enemy->Target != nullptr && Enemy->Target != &Target
				&& DistanceAcross(Stage, *Enemy, *Enemy->Target) < DistanceAcross(Stage, *Enemy, Target))
			{
				continue;
			}
			Enemy->Aggression = Aggression;
			Enemy->Target = &Target;
		}
	}

	void FBattleDirector::AssignAllies(FRefinedObjects& Objects, FRefinedEnemy& Enemy)
	{
		const FStageCameraLayout& Stage = Objects.Stage();
		for (FRefinedEnemy* Beside : Allies)
		{
			// Cursed, the frog standing for it fights on.
			FRefinedObject* Frog = Beside->HasEffect(EffectKind::Curse) ? Beside->StandingFrog() : nullptr;
			FRefinedEnemy* Ally = Frog != nullptr ? Frog->AsEnemy() : Beside;
			const FCharacterCombat* Row = Considered(Enemy, *Ally);
			// One no bigger than her foot is left alone.
			if (Row == nullptr || !Enemy.CanBeTargeted() || Enemy.HasEffect(EffectKind::Small))
			{
				continue;
			}
			if (Ally->HitPoints == 0 || Ally->Action() == ObjectAction::Down)
			{
				Withdraw(*Ally);
				continue;
			}
			const int32 Class = Row->BattleClass();
			if (Class != 0 && Class != 1 && Class != Unbudgeted)
			{
				continue;
			}
			// On another enemy nearer to it, it keeps that one.
			if (Ally->Target != nullptr && Ally->Target != &Enemy
				&& DistanceAcross(Stage, *Ally, *Ally->Target) < DistanceAcross(Stage, *Ally, Enemy))
			{
				continue;
			}
			Ally->Aggression = EAggression::Attacking;
			Ally->Target = &Enemy;
		}
	}
}
