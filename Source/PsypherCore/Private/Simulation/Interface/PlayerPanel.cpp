#include "Simulation/Interface/PlayerPanel.h"

#include "Simulation/Data/GrowthData.h"
#include "Simulation/Interface/Lessons.h"
#include "Simulation/Interface/SkillScreen.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Player/Skills.h"

#include <algorithm>
#include <iterator>

namespace Psypher
{
	namespace
	{
		/** The plates' animations: each plate's three (coming, at rest, going) follow its first, and each character's
		 * set of nine the one before. */
		constexpr int32 FirstPlate = 0x2D1, PlateAnimations = 3, CharacterStride = 9;
		constexpr int32 LastLevel = static_cast<int32>(std::size(GrowthData::ExperienceToReach)) - 1;
		/** Her skills and abilities: 22 from her number times 22, 16 from 110 and her number times 16. */
		constexpr int32 SkillsEach = 22, AbilitiesFrom = 110, AbilitiesEach = 16, Characters = 5;
		/** The lesson that opens Gwendolyn's abilities. */
		constexpr int32 AbilitiesLesson = 7;

		int32 Reached(int32 Level)
		{
			return GrowthData::ExperienceToReach[std::clamp(Level, 0, LastLevel)];
		}
	}

	FPlayerFigures FPlayerPanel::Tell(const FRefinedPlayer& Player)
	{
		FPlayerFigures Told;
		const int32 Level = Player.Level();
		const int32 Reach = Reached(Level);
		const auto Span = static_cast<uint32>(Reached(Level + 1) - Reach);
		const auto Gained = static_cast<uint32>(Player.Experience - Reach);
		Told.Level = static_cast<float>(Level) + 1.0f;
		Told.HitPoints = static_cast<float>(Player.KeptHeal + Player.HitPoints);
		Told.MostHitPoints = static_cast<float>(Player.MostHitPoints());
		Told.PhozonPoints = Player.PhozonPoints;
		Told.MostPhozonPoints = Player.MostOfPhozonPoints();
		Told.ToNext = Level < LastLevel ? static_cast<float>(Span) - static_cast<float>(Gained) : 0.0f;
		// Below a float's step the way counts as none.
		constexpr float Least = 1.1920929e-07f;
		Told.Share = Least <= static_cast<float>(Span) ? static_cast<float>(Gained) / static_cast<float>(Span) : 0.0f;
		Told.Strength = Player.AttackPower();
		Told.Dexterity = Player.Endurance();
		Told.Attack = Player.StrikeOffence();
		Told.Constitution = Player.DefencePower();
		Told.Luck = Player.CurrentLuck();
		Told.Defence = Player.Status().Resistance + Player.WornResistance();
		Told.Stock = Player.Stock;
		Told.SkillPoints = Player.SkillPoints;
		Told.Gold = Player.Inventory.Gold;
		for (std::size_t Coin = 0; Coin < CoinItems.size(); ++Coin)
		{
			Told.Coins[Coin] = static_cast<int32>(Player.Inventory.CountItem(CoinItems[Coin]));
		}
		return Told;
	}

	bool AnySkillRaisable(const FRefinedPlayer& Player)
	{
		if (Player.Character < 0 || Characters <= Player.Character)
		{
			return false;
		}
		const int32 First = Player.Character * SkillsEach;
		for (int32 Skill = First; Skill < First + SkillsEach; ++Skill)
		{
			const int32 Level = Player.Progress.Acquired.Indexed[static_cast<std::size_t>(Skill)];
			const FSkillRecord* Next = Level != 0 ? Skills::LevelRecord(Skill, Level + 1) : nullptr;
			if (Next != nullptr && Next->Level != Level && static_cast<uint32>(Next->StockCost) <= static_cast<uint32>(Player.Stock))
			{
				return true;
			}
		}
		return false;
	}

	bool AnyAbilityLearnable(const FRefinedPlayer& Player, const FLessons& Lessons)
	{
		if (Player.Character == 0 && !FLessons::Done(Player, AbilitiesLesson)
			&& (Lessons.Running() == nullptr || Lessons.Running()->Number() != AbilitiesLesson))
		{
			return false;
		}
		if (Player.Character < 0 || Characters <= Player.Character)
		{
			return false;
		}
		const int32 First = AbilitiesFrom + Player.Character * AbilitiesEach;
		for (int32 Skill = First; Skill < First + AbilitiesEach; ++Skill)
		{
			const auto At = static_cast<std::size_t>(Skill);
			const FSkillRecord* Record = Skills::LevelRecord(Skill, 1);
			if (Player.Progress.AbilityMarks[At] != 0 && Player.Progress.Acquired.Indexed[At] == 0 && Record != nullptr
				&& static_cast<uint32>(Record->StockCost) <= static_cast<uint32>(Player.SkillPoints))
			{
				return true;
			}
		}
		return false;
	}

	void FPlayerPanel::SetAnimations(const FSpriteAnimationSet* Set)
	{
		FInterfaceScreen::SetAnimations(Set);
		for (FScreenSprite& Plate : Plates)
		{
			Plate.SetAnimations(Set);
		}
	}

	void FPlayerPanel::Show(int32 Kind, const FRefinedPlayer& Player)
	{
		for (int32 Index = 0; Index < PlateCount; ++Index)
		{
			Plates[static_cast<std::size_t>(Index)].Change(
				FirstPlate + PlateAnimations * Index + Kind + CharacterStride * Player.Character);
		}
	}

	bool FPlayerPanel::AnyMarked() const
	{
		return std::ranges::any_of(Plates, [](const FScreenSprite& Plate) { return Plate.Marked(); });
	}

	void FPlayerPanel::WhileOpening(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			bWordsShown = bHidden = false;
			Show(0, Frame.Player);
		}
		if (AnyMarked())
		{
			bWordsShown = true;
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FPlayerPanel::WhileRunning(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			bAbilitiesOpen = FSkillScreen::AbilitiesOpen(Frame.Player, Frame.Objects.Lessons);
			Show(1, Frame.Player);
		}
		bRaisable = AnySkillRaisable(Frame.Player);
		bLearnable = AnyAbilityLearnable(Frame.Player, Frame.Objects.Lessons);
	}

	void FPlayerPanel::WhileClosing(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			bWordsShown = false;
			Show(2, Frame.Player);
		}
		if (AnyMarked())
		{
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}

	void FPlayerPanel::FinishPictures()
	{
		FInterfaceScreen::FinishPictures();
		for (FScreenSprite& Plate : Plates)
		{
			Plate.Step();
		}
	}
}
