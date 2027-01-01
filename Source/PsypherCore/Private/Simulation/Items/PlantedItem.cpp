#include "Simulation/Items/WorldItem.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Data/ItemUseData.h"
#include "Simulation/Effects/Phozons.h"
#include "Simulation/Items/ItemUse.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Props/HangingFruit.h"
#include "Simulation/Props/Livestock.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	/** The stage that bears fruit: its poses as it ripens, bears, and as one or the other of two fruit has come down
	 * (-1: none), its withering, and whether its fruit hangs no longer than the difficulty's while. */
	struct FFruitBearing
	{
		int32 Ripening, Ripened, Bearing, FirstDown, SecondDown, Withering;
		bool bLasts;
	};

	namespace
	{
		/** A planted item draws phozons in from beyond the usual reach. */
		constexpr int32 FarReach = 1002;
		/** The planted items stand this far apart at least. */
		constexpr float PlantedApart = 50.0f;
		/** A seed set back within its floor is brought in by a draw of at most this. */
		constexpr float FloorDraw = 200.0f;
		/** The kinds of a plant's stages. */
		enum class EStage : uint8 { Grow, Fruit, Napple, Rosemile, Baromett, Egg };
		/** A stage: its kind, its plant's row of needs and its place in it, its poses, its fruit's (when it bears). */
		struct FStage
		{
			EStage Kind;
			int32 Plant = 0, Phase = 0, Pose = -1, Grown = -1;
			int32 Fruit = -1;
		};
		/** The plants' fruit-bearing stages: the mulberry's, the muggle's, the grape's, the ruewort's. */
		constexpr FFruitBearing FruitStages[] = {
			{0xBD, 0xBE, 0xBF, 0xC2, 0xC5, 0xC0, true},
			{0xA6, 0xA7, 0xA8, -1, -1, 0xA9, true},
			{0xB2, 0xB3, 0xB4, -1, -1, 0xB5, true},
			{-1, -1, 0xD7, -1, -1, 0xD8, false},
		};
		/** Every plant's stages in turn: the mulberry (seed 1), the muggle (2), the grape (3), the napple (4), the
		 * rosemile (7), the baromett (5), the ruewort (6), the egg (212). */
		constexpr FStage Stages[] = {
			{EStage::Grow, 0, 0, 0xB7, 0xB8}, {EStage::Grow, 0, 1, 0xB9, 0xBA}, {EStage::Grow, 0, 2, 0xBB, 0xBC},
			{EStage::Fruit, 0, 3, -1, -1, 0},
			{EStage::Grow, 1, 0, 0x9C, 0x9D}, {EStage::Grow, 1, 1, 0x9E, 0x9F}, {EStage::Grow, 1, 2, 0xA0, 0xA1},
			{EStage::Grow, 1, 3, 0xA2, 0xA3}, {EStage::Grow, 1, 4, 0xA4, 0xA5}, {EStage::Fruit, 1, 5, -1, -1, 1},
			{EStage::Grow, 2, 0, 0x9C, 0x9D}, {EStage::Grow, 2, 1, -1, 0xAB}, {EStage::Grow, 2, 2, 0xAC, 0xAD},
			{EStage::Grow, 2, 3, 0xAE, 0xAF}, {EStage::Grow, 2, 4, 0xB0, 0xB1}, {EStage::Fruit, 2, 5, -1, -1, 2},
			{EStage::Grow, 3, 0, 0x6D, 0x6F}, {EStage::Grow, 3, 1, 0x70, 0x72}, {EStage::Grow, 3, 2, 0x73, 0x75},
			{EStage::Grow, 3, 3, 0x76, 0x78}, {EStage::Grow, 3, 4, 0x79, 0x7B}, {EStage::Grow, 3, 5, 0x7C, 0x7E},
			{EStage::Napple, 3, 6},
			{EStage::Rosemile},
			{EStage::Grow, 4, 0, 0x8C, 0x8D}, {EStage::Grow, 4, 1, 0x8E, 0x8F}, {EStage::Grow, 4, 2, 0x90, 0x91},
			{EStage::Baromett, 4, 3, 0x92, 0x93}, {EStage::Baromett, 4, 4, 0x94, 0x95},
			{EStage::Grow, 5, 0, 0xD1, 0xD2}, {EStage::Grow, 5, 1, 0xD3, 0xD4}, {EStage::Grow, 5, 2, 0xD5, 0xD6},
			{EStage::Fruit, 5, 3, -1, -1, 3},
			{EStage::Egg},
		};
		/** The stage each seed's plant starts at (seeds 1-7), and the egg's. */
		constexpr uint16 FirstStages[] = {0, 4, 10, 16, 24, 29, 23};
		constexpr int32 EggItem = 212;
		constexpr uint16 EggFirstStage = 33;
		/** The fruit each seed's plant bears, its spoilt fruit (the seed's number past 15) for the seeds 1-4. */
		constexpr int32 FruitItems[] = {0x08, 0x09, 0x0B, 0x0D, 0x10, 0xD7, 0x12};
		constexpr int32 SpoiltFruit = 0xF;
		/** Where its fruit hangs about the plant, by seed (none for the seeds that bear none this way). */
		struct FFruitPlaces
		{
			int32 Seed;
			std::array<float, 2> Places[2];
			int32 Count;
		};
		constexpr FFruitPlaces FruitPlaces[] = {
			{1, {{{-65.0f, 5.0f}}, {{75.0f, -20.0f}}}, 2},
			{2, {{{-50.0f, -150.0f}}, {}}, 1},
			{3, {{{-50.0f, -150.0f}}, {}}, 1},
			{6, {{{-10.0f, -100.0f}}, {}}, 1},
		};
		/** How long a plant's fruit hangs, by the difficulty (Hardest Normal's in the original). */
		constexpr uint32 FruitLasts[] = {3600, 1800, 1200, 1800};
		constexpr int32 FruitDownSound = 103034;
		/** A struck fruit comes down thrown up; a falling one is let drop. */
		constexpr float StruckDown = -20.0f;

		/** A plant's need to a phase of its growth: its phases' phozons summed to it. */
		int32 NeedTo(int32 Plant, int32 Phase)
		{
			int32 Need = 0;
			for (int32 Each = 0; Each <= Phase; ++Each)
			{
				Need += ItemUseData::PlantPhozons[Plant][Each];
			}
			return Need;
		}

		// The napple's own last stage.
		/** Its poses: grown, putting out its first fruit, holding it, putting out its second, drying. */
		constexpr int32 NappleGrown = 0x7F, NappleFirst = 0x80, NappleHolding = 0x81, NappleDrying = 0x8A;
		/** Its fruit's poses: ripe, ripening, dried. */
		constexpr int32 NappleRipe = 0x86, NappleRipening = 0x83, NappleDried = 0x88;
		/** Its napple, its dried napple; when they dry and drop as it withers (its parameters). */
		constexpr int32 Napple = 0x0D, DriedNapple = 0x13;
		constexpr std::size_t NappleDries = 0x8E, NappleDrops = 0x8D;
		/** It waits this long before its first fruit. */
		constexpr uint32 NappleWait = 180;

		// The rosemile.
		/** Its phozons and the frames between them (its parameters). */
		constexpr std::size_t RosemilePhozons = 0x1459, RosemileInterval = 0x145B;
		/** Its bloom's poses, in turn: each held a second, or played through. */
		constexpr int32 RosemileOpening[] = {200, 0xC9, 0xCA, 0xCB, 0xCC, 0xCD};
		constexpr int32 RosemileBloom = 0xCE, RosemileFading = 0xCF;
		/** Its phozons come off this far above it. */
		constexpr float RosemileAbove = 200.0f;

		// The egg.
		constexpr int32 EggStill = 0x46, EggHatching = 0x48;
		constexpr uint32 EggWait = 300;
	}

	uint32 FruitFrames(EDifficulty Difficulty, EFruitTime Rule)
	{
		if (Difficulty == EDifficulty::Hardest && Rule == EFruitTime::HardOnHardest)
		{
			Difficulty = EDifficulty::Hard;
		}
		return FruitLasts[static_cast<std::size_t>(Difficulty)];
	}

	int32 SeedNeed(int32 Item)
	{
		return 1 <= Item && Item <= static_cast<int32>(std::size(ItemUseData::PlantPhozons)) ? NeedTo(Item - 1, 6) : 0;
	}

	bool FWorldItem::RefusesPhozons() const
	{
		return SeedNeed(Number) <= PhozonsTaken;
	}

	void FWorldItem::PlantedAction()
	{
		// Every frame: out of play, still, facing right, drawing phozons in from far off.
		constexpr uint32 Three = 1u << 3, Sixteen = 1u << 16, Twenty = 1u << 20;
		ObjectFlags[0] |= Object::OwnMotion | Twenty | Sixteen | Three;
		ObjectFlags[1] |= Twenty | Object1::Anchored;
		FacingX = 1.0f;
		VelocityX = 0.0f;
		Body.Ground.VerticalVelocity = 0.0f;
		PlantedReach = FarReach;
		const bool bSeed = Kind() == 0;
		if (bSeed)
		{
			DrawRank = 1;
		}
		if (Sequence.OnEntry(0, true))
		{
			if (bSeed && Objects != nullptr)
			{
				SetPlantedApart();
				Objects->AddPlanted(*this);
			}
			if (1 <= Number && Number <= static_cast<int32>(std::size(FirstStages)))
			{
				Sequence.SetStep(1, FirstStages[Number - 1]);
			}
			else if (Number == EggItem)
			{
				Sequence.SetStep(1, EggFirstStage);
			}
		}
		const uint16 Index = Sequence.Steps()[1];
		if (Index >= std::size(Stages))
		{
			return;
		}
		const FStage& Stage = Stages[Index];
		constexpr uint32 Level = 2;
		switch (Stage.Kind)
		{
		case EStage::Grow:
			if (GrowStage(Level, Stage.Pose, Stage.Grown, NeedTo(Stage.Plant, Stage.Phase)))
			{
				Sequence.SetStep(1, static_cast<uint16>(Index + 1));
			}
			return;
		case EStage::Baromett:
			if (BaromettStage(Level, Stage.Pose, Stage.Grown, NeedTo(Stage.Plant, Stage.Phase)))
			{
				// Its first bearing grows on to its second; its second is its last.
				if (Index + 1u < std::size(Stages) && Stages[Index + 1].Kind == EStage::Baromett)
				{
					Sequence.SetStep(1, static_cast<uint16>(Index + 1));
				}
				else
				{
					EndTask();
				}
			}
			return;
		case EStage::Fruit:
			if (FruitStage(Level, FruitStages[Stage.Fruit], NeedTo(Stage.Plant, Stage.Phase)))
			{
				EndTask();
			}
			return;
		case EStage::Napple:
			if (NappleStage(Level, NeedTo(Stage.Plant, Stage.Phase)))
			{
				EndTask();
			}
			return;
		case EStage::Rosemile:
			if (RosemileStage(Level))
			{
				EndTask();
			}
			return;
		case EStage::Egg:
			if (EggStage(Level))
			{
				EndTask();
			}
			return;
		}
	}

	void FWorldItem::SetPlantedApart()
	{
		Objects->Phozons().AddAbsorber(*this);
		// Set apart across from the planted items within 50 of it: as far left as they push it, or as far right,
		// whichever is nearer (the right on a tie).
		const float X = Body.Motion.Position[0], Y = Body.Motion.Position[1];
		float Left = X, Right = X;
		const auto Near = [Y](float At, const FWorldItem& Other)
		{
			const float Across = At - Other.Body.Motion.Position[0], Down = Y - Other.Body.Motion.Position[1];
			return std::sqrt(Across * Across + Down * Down) < PlantedApart;
		};
		for (const FWorldItem* Other : Objects->PlantedItems())
		{
			if (Near(Left, *Other))
			{
				Left -= PlantedApart;
			}
		}
		for (const FWorldItem* Other : Objects->PlantedItems())
		{
			if (Near(Right, *Other))
			{
				Right += PlantedApart;
			}
		}
		Body.Motion.Position[0] = std::fabs(Right - X) <= std::fabs(Left - X) ? Right : Left;
		// Held within its floor: off either end, brought back in by a draw.
		constexpr float None = 100000.0f;
		const FStageFloorContact& Contact = Body.Ground.Contact;
		const float FloorLeft = Contact.LeftDistance != None ? (Contact.Position[0] - Contact.LeftDistance) + 1.0f
			: -None;
		const float FloorRight = Contact.RightDistance != None ? Contact.RightDistance + Contact.Position[0] - 1.0f
			: None;
		const float Span = std::min(FloorDraw, FloorRight - FloorLeft);
		float& At = Body.Motion.Position[0];
		if (At < FloorLeft)
		{
			At = Combat::RandomBetween(Random, 0.0f, Span) + FloorLeft;
		}
		else if (FloorRight < At)
		{
			At = FloorRight - Combat::RandomBetween(Random, 0.0f, Span);
		}
	}

	bool FWorldItem::GrowStage(uint32 Level, int32 Pose, int32 Grown, int32 Need)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Its pose until it has taken its need, then on.
			if (Sequence.OnEntry(Level, true))
			{
				if (Pose != -1)
				{
					SetAnimation(Pose);
					bGrowsBack = bGrowsBack && Need <= PhozonsTaken;
					return false;
				}
			}
			else if (PhozonsTaken < Need)
			{
				return false;
			}
			Sequence.SetStep(Level, 1);
			return false;
		case 1:
			// Growing: its pose played through.
			if (Sequence.OnEntry(Level, true))
			{
				if (Grown == -1 || bGrowsBack)
				{
					return true;
				}
				SetAnimation(Grown);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	FHangingFruit* FWorldItem::HangFruit(std::size_t Slot, std::array<float, 2> Offset)
	{
		Fruits[Slot] = Objects != nullptr ? Objects->HangFruit(*this, Offset) : nullptr;
		return Fruits[Slot];
	}

	void FWorldItem::FruitFalls(std::size_t Slot, int32 Item, float Fall)
	{
		FHangingFruit& Fruit = *Fruits[Slot];
		FruitsDown |= 1u << Slot;
		bSpent = true;
		if (0 <= Item && Objects != nullptr)
		{
			Objects->MakeWorldItem(Item, 0, Fruit.Body.Motion.Position, {0.0f, Fall});
			PlaySound(FruitDownSound);
		}
		Fruit.EndTask();
		Fruits[Slot] = nullptr;
	}

	bool FWorldItem::TakeStruckFruit(std::size_t Slot, int32 Item)
	{
		const FHangingFruit* Fruit = Fruits[Slot];
		if (Fruit == nullptr || !Fruit->Struck())
		{
			return false;
		}
		// Struck down: the camera shaken, the stage stopped a moment, the fruit thrown up as an item.
		if (Objects != nullptr)
		{
			Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 0);
			Objects->RequestHitStop(5);
		}
		FruitFalls(Slot, Item, StruckDown);
		return true;
	}

	bool FWorldItem::FruitStage(uint32 Level, const FFruitBearing& Stage, int32 Need)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Ripening, once it has taken its need and its track has come round.
			if (Sequence.OnEntry(Level, true))
			{
				if (Stage.Ripening == -1)
				{
					Sequence.NextStep(Level);
				}
				else
				{
					SetAnimation(Stage.Ripening);
				}
				if (bGrowsBack)
				{
					Sequence.SetStep(Level, 1);
				}
				return false;
			}
			if (Need <= PhozonsTaken && BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			// Ripened: its pose played through (a plant without one at once, its last stage's having ended), then it
			// bears.
			if (Sequence.OnEntry(Level, true))
			{
				if (Stage.Ripened == -1)
				{
					Sequence.NextStep(Level);
				}
				else
				{
					SetAnimation(Stage.Ripened);
				}
			}
			if (AnimationEnded() || bGrowsBack)
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 3:
			bBearing = true;
			BearFruit(Level, Stage);
			return false;
		case 4:
			// Withering: what still hangs (of the first four seeds' plants) falls spoilt.
			if (Sequence.OnEntry(Level, true))
			{
				const int32 Seed = Number;
				if (1 <= Seed && Seed <= 4)
				{
					const std::size_t Count = Seed == 1 ? 2 : 1;
					for (std::size_t Slot = 0; Slot < Count; ++Slot)
					{
						if ((FruitsDown & (1u << Slot)) == 0 && Fruits[Slot] != nullptr && Objects != nullptr)
						{
							Objects->MakeWorldItem(Seed + SpoiltFruit, 0, Fruits[Slot]->Body.Motion.Position,
								{0.0f, 0.0f});
							PlaySound(FruitDownSound);
						}
					}
				}
				SetAnimation(Stage.Withering);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	void FWorldItem::BearFruit(uint32 Level, const FFruitBearing& Stage)
	{
		const bool bSeed = 1 <= Number && Number <= static_cast<int32>(std::size(FruitItems));
		if (Sequence.OnEntry(Level, true))
		{
			constexpr int32 Leafy = 6;
			constexpr float HintAbove = -128.0f;
			HangHint(Number == Leafy ? HintNumber::Leaves : HintNumber::Fruit, HintAbove);
			SetAnimation(Stage.Bearing);
			for (const FFruitPlaces& Places : FruitPlaces)
			{
				if (Places.Seed != Number)
				{
					continue;
				}
				for (int32 Slot = 0; Slot < Places.Count; ++Slot)
				{
					HangFruit(static_cast<std::size_t>(Slot), Places.Places[Slot]);
				}
			}
		}
		// Each fruit struck down, the plant posed by what is left of it.
		for (std::size_t Slot = 0; Slot < Fruits.size(); ++Slot)
		{
			if (!TakeStruckFruit(Slot, bSeed ? FruitItems[Number - 1] : -1))
			{
				continue;
			}
			if (FruitsDown == 2 && Stage.SecondDown != -1)
			{
				ChangeAnimation(Stage.SecondDown);
			}
			else if (FruitsDown == 1 && Stage.FirstDown != -1)
			{
				ChangeAnimation(Stage.FirstDown);
			}
		}
		// Its fruit all down (a mulberry's both, another's one) or its time up, it withers.
		const bool bAged = Stage.bLasts
			&& FruitFrames(Settings().Difficulty, Settings().Balance.FruitTime) <= Sequence.Ages()[Level];
		const bool bDone = Number == 1 ? FruitsDown == 3u || bAged : FruitsDown != 0 || bAged;
		if (bDone)
		{
			Sequence.SetStep(Level, 4);
		}
	}

	bool FWorldItem::NappleStage(uint32 Level, int32 Need)
	{
		// Its napples are held at its hand's first and fourth corners as its pose moves them.
		constexpr uint32 Hand = 0x10;
		const std::optional<std::array<float, 2>> First = BoxCorner(Hand, 0), Fourth = BoxCorner(Hand, 3);
		const std::array<float, 2>& At = Body.Motion.Position;
		const auto Hold = [&At](FHangingFruit* Fruit, const std::optional<std::array<float, 2>>& Corner)
		{
			if (Fruit != nullptr && Corner)
			{
				Fruit->HoldAt({(*Corner)[0] - At[0], (*Corner)[1] - At[1]});
			}
		};
		Hold(Fruits[0], First);
		Hold(Fruits[1], Fourth);
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(NappleGrown);
				if (bGrowsBack)
				{
					Sequence.SetStep(Level, 1);
				}
			}
			else if (BodySprite.MainTrackTurnedBack() && Need <= PhozonsTaken)
			{
				Sequence.SetStep(Level, 1);
			}
			break;
		case 1:
			// A while on, its first napple, ripe at once.
			Sequence.OnEntry(Level, true);
			if (NappleWait < Sequence.Ages()[Level] && Need <= PhozonsTaken)
			{
				if (First)
				{
					if (FHangingFruit* Fruit = HangFruit(0, {(*First)[0] - At[0], (*First)[1] - At[1]}))
					{
						Fruit->Pose = NappleRipe;
					}
				}
				Sequence.SetStep(Level, 2);
			}
			break;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(NappleFirst);
			}
			else if (AnimationEnded())
			{
				Sequence.SetStep(Level, 3);
			}
			break;
		case 3:
			// Its second napple, ripening.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(NappleHolding);
				break;
			}
			if (BodySprite.MainTrackTurnedBack() && Need <= PhozonsTaken)
			{
				if (Fourth)
				{
					if (FHangingFruit* Fruit = HangFruit(1, {(*Fourth)[0] - At[0], (*Fourth)[1] - At[1]}))
					{
						Fruit->Pose = NappleRipening;
					}
				}
				Sequence.SetStep(Level, 4);
			}
			break;
		case 4:
		{
			// The second ripens; with both down, or its time up, it withers.
			if (Need <= PhozonsTaken && Fruits[1] != nullptr)
			{
				Fruits[1]->Pose = NappleRipe;
			}
			const uint32 Lasts = FruitFrames(Settings().Difficulty, Settings().Balance.FruitTime);
			if ((Fruits[0] == nullptr && Fruits[1] == nullptr) || Lasts < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 6);
			}
			break;
		}
		case 6:
		{
			// Withering: its napples dry, then drop.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(NappleDrying);
			}
			const int32 Age = static_cast<int32>(Sequence.Ages()[Level]);
			if (Age == Parameters.Int(NappleDries))
			{
				for (FHangingFruit* Fruit : Fruits)
				{
					if (Fruit != nullptr)
					{
						Fruit->Pose = NappleDried;
					}
				}
			}
			if (Age == Parameters.Int(NappleDrops))
			{
				for (std::size_t Slot = 0; Slot < Fruits.size(); ++Slot)
				{
					if (Fruits[Slot] != nullptr)
					{
						FruitFalls(Slot, DriedNapple, 0.0f);
					}
				}
			}
			return AnimationEnded();
		}
		default:
			break;
		}
		if (Sequence.Steps()[Level] == 6)
		{
			return false;
		}
		for (std::size_t Slot = 0; Slot < Fruits.size(); ++Slot)
		{
			TakeStruckFruit(Slot, Napple);
		}
		return false;
	}

	bool FWorldItem::RosemileStage(uint32 Level)
	{
		const uint16 Step = Sequence.Steps()[Level];
		if (Step == 0)
		{
			// Its phozons counted, then it opens.
			if (Sequence.OnEntry(Level, true) && !bGrowsBack)
			{
				RosemileLeft = Parameters.Int(RosemilePhozons);
			}
			Sequence.SetStep(Level, bGrowsBack ? static_cast<uint16>(std::size(RosemileOpening) + 1) : 1);
			return false;
		}
		if (Step <= std::size(RosemileOpening))
		{
			// Opening: each pose held a second, or played through, in turn.
			ChangeAnimation(RosemileOpening[Step - 1]);
			const bool bHeldPose = Step % 2 == 1;
			if (bHeldPose ? 59u < Sequence.Ages()[Level] : AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		}
		if (Step == std::size(RosemileOpening) + 1)
		{
			// In bloom: a phozon off it every so often, until none is left.
			ChangeAnimation(RosemileBloom);
			const int32 Interval = static_cast<int32>(Parameters.Float(RosemileInterval));
			if (static_cast<int32>(Sequence.Ages()[Level]) % Interval == 0)
			{
				if (RosemileLeft < 1)
				{
					bSpent = true;
					Sequence.NextStep(Level);
				}
				else
				{
					const std::array<float, 2> Above{Body.Motion.Position[0], Body.Motion.Position[1] - RosemileAbove};
					ReleasePhozons(1.0f, 1, 1, &Above, true);
					--RosemileLeft;
				}
			}
			return false;
		}
		// Fading.
		ChangeAnimation(RosemileFading);
		return AnimationEnded();
	}

	bool FWorldItem::BaromettStage(uint32 Level, int32 Pose, int32 Grown, int32 Need)
	{
		bGrowsBack = false;
		const bool bDone = GrowStage(Level, Pose, Grown, Need);
		// A sheep born where its pose shows its hand (posed anew for it): the first facing left, the next right.
		BodySprite.Update(false, &BodyEvents);
		constexpr uint32 Hand = 0x10;
		if (const std::optional<std::array<float, 2>> Corner = BoxCorner(Hand, 0); Corner && Objects != nullptr)
		{
			const float Facing = FruitsDown == 0 ? -1.0f : 1.0f;
			++FruitsDown;
			Objects->MakeLivestock(FSheep::Type, this, *Corner, Facing);
		}
		return bDone;
	}

	bool FWorldItem::EggStage(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(EggStill);
			}
			if (EggWait <= Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			// Hatching: then a chick where it lay, facing left.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(EggHatching);
			}
			if (!AnimationEnded())
			{
				return false;
			}
			if (Objects != nullptr)
			{
				Objects->MakeLivestock(FChicken::Type, this, Body.Motion.Position, -1.0f, true);
			}
			return true;
		default:
			return false;
		}
	}
}
