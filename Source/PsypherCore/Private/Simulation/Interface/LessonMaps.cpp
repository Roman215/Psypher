#include "Simulation/Interface/LessonKinds.h"

#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Npcs/RestaurantCook.h"
#include "Simulation/PlayerInventory.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Props/Breakable.h"
#include "Simulation/Props/Mandragora.h"

#include <algorithm>
#include <initializer_list>

namespace Psypher
{
	namespace
	{
		/** The help's weight: one that outweighs any other. */
		constexpr int32 Heavy = 11;
		/** A message its row waits on, answered by a button; one answered by a button that its row does not wait on; a
		 * title, standing its frames. */
		constexpr FLesson::FSaying Answered{true, true, false}, Pressed{false, true, false}, Title{true, false, true};
		/** Her action while the item menu is up. */
		constexpr uint16 InItemRing = 124;

		/** What the holds of the map stages' lessons hold: the talk, the pause, the asked screens, the screens' keys. */
		namespace Hold
		{
			constexpr int32 Talk = 1, Pause = 2, Screens = 4, MenuKeys = 10;
			/** Raised by each as it is made, and asked by nothing ported: the cockpit's stage map and its other
			 * drawing. */
			constexpr int32 Made = 3, StageMap = 5, CockpitDrawing = 6;
		}

		bool Is(const FInventoryItem* Record, int32 Item) { return Record != nullptr && Record->Item == Item; }

		/** A screen made and not yet closed again. */
		bool Up(const FInterfaceScreen& Screen)
		{
			const uint16 Step = Screen.Step();
			return Step == ScreenStep::Opening || Step == ScreenStep::Running || Step == ScreenStep::Closing;
		}

		/**
		 * Maury's, on a stage of the lessons' round: his bell rung, a recipe and its ingredient found in the item box, a
		 * dish ordered of him, and through once she has eaten and he has seen her off. While it teaches she uses, mixes
		 * and lays out nothing, keeps the ingredient once she has it, and it alone of what lies about is spared.
		 */
		class FCookingLesson final : public FLesson
		{
		public:
			explicit FCookingLesson(FRefinedPlayer& InPlayer) : FLesson(Lesson::Cooking, InPlayer)
			{
				SetHold(Hold::Made, true);
			}

			bool MayUse(const FInventoryItem&) const override { return false; }
			bool MayMix(const FInventoryItem&) const override { return false; }
			bool MayDiscard(const FInventoryItem& Record) const override
			{
				return !bIngredientTaken || Record.Item != Ingredient;
			}
			bool MayMixWith(const FInventoryItem*) const override { return false; }
			bool TakeBack(const FInventoryItem*, bool) override { return false; }
			bool MayLay(const FInventoryItem*) const override { return false; }
			bool KeepsLying(int32 Item) const override { return Item == Ingredient; }
			void TookItem(const FInventoryItem& Record) override
			{
				bRecipeTaken |= Record.Item == Recipe;
				bIngredientTaken |= Record.Item == Ingredient;
			}
			void CookCame() override { bCookCame = true; }

		protected:
			void Step(FRefinedObjects& Objects, FRefinedPlayer& Her) override
			{
				switch (Sequence.Steps()[1])
				{
				case 0:
					// The stage's banner let pass, or 61 frames without one.
					if (Sequence.Steps()[2] == 0)
					{
						if (Objects.Screens.Banner.Playing() != -1 || 60 < Sequence.Ages()[2])
						{
							Sequence.NextStep(2);
						}
					}
					else if (Objects.Screens.Banner.Playing() == -1)
					{
						Sequence.NextStep(1);
					}
					break;
				case 1:
					if (bCookCame)
					{
						Sequence.NextStep(1);
					}
					break;
				case 2:
					if (Sequence.OnEntry(1, true))
					{
						JoinRows(true);
						Say(0xB4, 60, 90, Title);
						Aside(0xB5, 90, 10);
						SetHold(Hold::Talk, true);
					}
					RefuseMost();
					if (Quiet())
					{
						Sequence.NextStep(1);
					}
					break;
				case 3:
					Finding(Objects, Her);
					break;
				case 4:
					if (Sequence.OnEntry(1, true))
					{
						SetHold(Hold::Talk, false);
					}
					if (600 < Sequence.Ages()[1])
					{
						AskHelp(0xBA, Heavy);
					}
					// He is waited for until she has spoken to him (the original's waiting is the port's idle).
					if (const FRefinedObject* Cook = TheCook(Objects); Cook != nullptr && Cook->Action() != ObjectAction::Idle)
					{
						Sequence.NextStep(1);
					}
					break;
				case 5:
					Ordering(Objects);
					break;
				case 6:
					if (Sequence.OnEntry(1, true))
					{
						SetHold(Hold::Screens, true);
					}
					RefuseFew(true);
					if (Sequence.Steps()[2] == 0)
					{
						if (!Her.AtRestaurant())
						{
							Sequence.NextStep(2);
						}
					}
					else
					{
						if (Sequence.OnEntry(2, true))
						{
							JoinRows(true);
							Say(0xBD, 120, 0, Pressed);
							Say(0xBE, 120, 0, Answered);
						}
						if (Quiet())
						{
							Sequence.NextStep(1);
						}
					}
					break;
				case 7:
					SeenOff(Objects);
					break;
				default:
					break;
				}
			}

		private:
			/** The recipe and the ingredient it teaches on, both in the stage's box. */
			static constexpr int32 Recipe = 0x2B5, Ingredient = 0xD4;

			/** Both found (said where, unless she has them already), and she holds nothing up. */
			void Finding(FRefinedObjects& Objects, const FRefinedPlayer& Her)
			{
				if (Sequence.OnEntry(1, true))
				{
					if (bIngredientTaken && bRecipeTaken)
					{
						Sequence.NextStep(1);
						return;
					}
					Say(0xB7, 120, 20, Pressed);
					Say(0xB8, 120, 0, Answered);
					HangHint(Objects, FBreakable::Type, HintNumber::Cooking);
				}
				if (!Quiet() || Her.HoldsUpReward())
				{
					return;
				}
				if (!bIngredientTaken)
				{
					if (!bRecipeTaken)
					{
						AskHelp(0xB9, Heavy);
					}
					return;
				}
				if (bRecipeTaken)
				{
					Sequence.NextStep(1);
				}
			}

			/** His menu up and a dish's ingredients being chosen; then she talks no more, and the screens' keys are held
			 * while its two lines are said. */
			void Ordering(FRefinedObjects& Objects)
			{
				const FRefinedObject* Cook = TheCook(Objects);
				if (Sequence.Steps()[2] == 0)
				{
					if (Cook == nullptr)
					{
						return;
					}
					const FCookMenu& Menu = Objects.Screens.Cook;
					if (!Up(Menu) && Cook->Action() == ObjectAction::Idle && 600 < Sequence.Ages()[2])
					{
						AskHelp(0xBA, Heavy);
					}
					if (Up(Menu) && Cook->Action() == CookAction::TakingOrder && Up(Menu.Ingredients()))
					{
						SetHold(Hold::Talk, true);
						Sequence.NextStep(2);
					}
					return;
				}
				if (Sequence.OnEntry(2, true))
				{
					JoinRows(true);
					SetHold(Hold::MenuKeys, true);
					Say(0xBB, 120, 60, Pressed);
					Say(0xBC, 120, 0, Answered);
				}
				if (Quiet())
				{
					SetHold(Hold::MenuKeys, false);
					Sequence.NextStep(1);
				}
			}

			/** He has seen her off, the window of her experience is gone and 181 frames have passed: its last words,
			 * and through 61 frames after. */
			void SeenOff(FRefinedObjects& Objects)
			{
				RefuseFew(true);
				switch (Sequence.Steps()[2])
				{
				case 0:
					if (const FRefinedObject* Cook = TheCook(Objects);
						Cook != nullptr && (Cook->Action() == ObjectAction::Idle || Cook->Action() == CookAction::Farewell))
					{
						Sequence.NextStep(2);
					}
					break;
				case 1:
					if (Objects.Screens.Experience.WindowAlpha() == 0 && 180 < Sequence.Ages()[2])
					{
						Sequence.NextStep(2);
					}
					break;
				case 2:
					if (Sequence.OnEntry(2, true))
					{
						JoinRows(true);
						Say(0xBF, 120, 0, Answered);
					}
					if (Quiet())
					{
						Sequence.NextStep(2);
					}
					break;
				case 3:
					if (60 < Sequence.Ages()[2])
					{
						Finish();
					}
					break;
				default:
					break;
				}
			}

			/** The first of the stage's speakers of no variant, when it is the cook. */
			static const FRefinedObject* TheCook(FRefinedObjects& Objects)
			{
				FRefinedObject* Found = FirstOf(Objects, FRefinedNpc::ActorType, 0);
				const FRefinedNpc* Npc = Found != nullptr ? Found->AsNpc() : nullptr;
				return Npc != nullptr && Npc->Kind() == FRestaurantCook::NpcNumber ? Found : nullptr;
			}

			bool bCookCame = false, bRecipeTaken = false, bIngredientTaken = false;
		};

		/**
		 * A lesson of mixing, on a stage of the lessons' round: a title and two asides, the items to find, a mix to make
		 * of them, its last words, and through once she has put the item menu away. While it teaches she uses nothing,
		 * and the items it teaches on lie about unthinned.
		 */
		class FMixingLesson : public FLesson
		{
		public:
			bool MayUse(const FInventoryItem&) const override { return false; }

		protected:
			FMixingLesson(int32 Number, FRefinedPlayer& InPlayer) : FLesson(Number, InPlayer)
			{
				SetHold(Hold::Made, true);
				SetHold(Hold::StageMap, true);
				SetHold(Hold::CockpitDrawing, true);
			}

			/** Its title and two asides, her inputs held the most; through once all are said. */
			bool Opening(int32 First)
			{
				if (Sequence.OnEntry(1, true))
				{
					JoinRows(true);
					Say(First, 120, 60, Title);
					Aside(First + 1, 120, 0);
					Aside(First + 2, 120, 0);
				}
				RefuseMost();
				return Quiet();
			}

			/** Its last words, answered one by one with the screens' keys held from all but them, no screen to be asked
			 * for from now on; through once all are said. */
			bool Closing(std::initializer_list<int32> Words)
			{
				if (Sequence.OnEntry(1, true))
				{
					SetHold(Hold::MenuKeys, true);
					SetHold(Hold::Screens, true);
					JoinRows(true);
					int32 Wait = 60;
					std::size_t Left = Words.size();
					for (const int32 Message : Words)
					{
						Say(Message, 120, Wait, --Left == 0 ? Answered : Pressed);
						Wait = 0;
					}
				}
				RefuseFew(true);
				if (!Quiet())
				{
					return false;
				}
				SetHold(Hold::MenuKeys, false);
				return true;
			}

			/** Through once she has put the item menu away. */
			void PutAway(const FRefinedPlayer& Her)
			{
				RefuseFew(true);
				if (Her.Action() != InItemRing)
				{
					Finish();
				}
			}

			/** The help while she mixes: one with the mixing shut, the other with it up. */
			void MixingHelp(const FRefinedObjects& Objects, int32 Shut, int32 Up)
			{
				AskHelp(Objects.Screens.Mix.Step() == ScreenStep::Closed ? Shut : Up, Heavy);
			}

			/** A wait of 61 frames at its step, then the items to be found waited for, a hint over the box they lie in,
			 * the help after some frames. */
			bool Finding(FRefinedObjects& Objects, uint16 WaitStep, int32 Hint, int32 Help, uint32 HelpAfter, bool bFound)
			{
				if (Sequence.Steps()[2] == WaitStep)
				{
					if (60 < Sequence.Ages()[2])
					{
						Sequence.NextStep(2);
					}
					return false;
				}
				if (Sequence.OnEntry(2, true))
				{
					HangHint(Objects, FBreakable::Type, Hint);
				}
				if (HelpAfter < Sequence.Ages()[2])
				{
					AskHelp(Help, Heavy);
				}
				return bFound;
			}
		};

		/** The first: a mandragora dug up, the prism and the potion found, a potion mixed of them. */
		class FFirstMixingLesson final : public FMixingLesson
		{
		public:
			explicit FFirstMixingLesson(FRefinedPlayer& InPlayer) : FMixingLesson(Lesson::FirstMixing, InPlayer) {}

			bool MayMix(const FInventoryItem& Record) const override
			{
				return !bMixHeld && !bMixed && Record.Item == Potion;
			}
			bool MayDiscard(const FInventoryItem&) const override { return !bMixed; }
			bool MayMixWith(const FInventoryItem* Front) const override { return Is(Front, Mandragora); }
			bool MayLay(const FInventoryItem*) const override { return false; }
			bool KeepsLying(int32 Item) const override
			{
				return Item == Potion || Item == Mandragora || (Item == Made && bMixed);
			}
			void TookItem(const FInventoryItem& Record) override
			{
				bMandragoraTaken |= Record.Item == Mandragora;
				bPotionTaken |= Record.Item == Potion;
				bPrismTaken |= Record.Item == Prism;
			}
			void Mixed(int32 Item) override { bMixed |= Item == Made; }

		protected:
			void Step(FRefinedObjects& Objects, FRefinedPlayer& Her) override
			{
				switch (Sequence.Steps()[1])
				{
				case 0:
					if (Opening(0xE8))
					{
						Sequence.NextStep(1);
					}
					break;
				case 1:
				{
					if (Sequence.OnEntry(1, true))
					{
						HangHint(Objects, FMandragora::Type, HintNumber::LessonMandragora);
					}
					AskHelp(0xEC, Heavy);
					const auto* Root = static_cast<const FMandragora*>(FirstOf(Objects, FMandragora::Type, 1));
					if (Root == nullptr || !Root->IsBuried())
					{
						Sequence.NextStep(1);
					}
					break;
				}
				case 2:
					if (Sequence.Steps()[2] == 0)
					{
						AskHelp(0xED, Heavy);
						if (bMandragoraTaken)
						{
							Sequence.NextStep(2);
						}
					}
					else if (Finding(Objects, 1, HintNumber::FirstMixing, 0xEE, 180, bPotionTaken && bPrismTaken && !Her.HoldsUpReward()))
					{
						Sequence.NextStep(1);
					}
					break;
				case 3:
					if (Sequence.OnEntry(1, true))
					{
						Say(0xEF, 120, 120, Answered);
					}
					if (Quiet())
					{
						Sequence.NextStep(1);
					}
					break;
				case 4:
					if (Sequence.OnEntry(1, true))
					{
						bMixHeld = false;
					}
					MixingHelp(Objects, 0xF0, 0xF1);
					if (bMixed)
					{
						Sequence.NextStep(1);
					}
					break;
				case 5:
					if (Closing({0xF2, 0xF3, 0xF4}))
					{
						Sequence.NextStep(1);
					}
					break;
				case 6:
					PutAway(Her);
					break;
				default:
					break;
				}
			}

		private:
			/** The potion mixed, the mandragora mixed into it, the prism, the potion made. */
			static constexpr int32 Potion = 0xF4, Mandragora = 0xF5, Prism = 0x2C7, Made = 0x17E;
			bool bMandragoraTaken = false, bPotionTaken = false, bPrismTaken = false, bMixed = false, bMixHeld = true;
		};

		/** The second: a material and a mandragora found, the material mixed with it. */
		class FSecondMixingLesson final : public FMixingLesson
		{
		public:
			explicit FSecondMixingLesson(FRefinedPlayer& InPlayer) : FMixingLesson(4, InPlayer) {}

			bool MayMix(const FInventoryItem& Record) const override
			{
				return !bMixHeld && !bMixed && Record.Item == Material;
			}
			bool MayDiscard(const FInventoryItem&) const override { return !bMixed; }
			bool MayMixWith(const FInventoryItem* Front) const override { return Is(Front, Mandragora); }
			bool MayLay(const FInventoryItem*) const override { return false; }
			bool KeepsLying(int32 Item) const override
			{
				return Item == Mandragora || Item == Material || (Item == Made && bMixed);
			}
			void TookItem(const FInventoryItem& Record) override
			{
				bMandragoraTaken |= Record.Item == Mandragora;
				bMaterialTaken |= Record.Item == Material;
			}
			void Mixed(int32 Item) override { bMixed |= Item == Made; }

		protected:
			void Step(FRefinedObjects& Objects, FRefinedPlayer& Her) override
			{
				switch (Sequence.Steps()[1])
				{
				case 0:
					if (Opening(0xF5))
					{
						Sequence.NextStep(1);
					}
					break;
				case 1:
					if (Finding(Objects, 0, HintNumber::SecondMixing, 0xF8, 300, bMaterialTaken && bMandragoraTaken))
					{
						Sequence.NextStep(1);
					}
					break;
				case 2:
					if (Sequence.OnEntry(1, true))
					{
						bMixHeld = false;
					}
					MixingHelp(Objects, 0xF9, 0xFA);
					if (bMixed)
					{
						Sequence.NextStep(1);
					}
					break;
				case 3:
					if (Closing({0xFB, 0xFC, 0xFD}))
					{
						Sequence.NextStep(1);
					}
					break;
				case 4:
					PutAway(Her);
					break;
				default:
					break;
				}
			}

		private:
			/** The mandragora, the material mixed, the potion made. */
			static constexpr int32 Mandragora = 0xF5, Material = 0x177, Made = 0x17E;
			bool bMandragoraTaken = false, bMaterialTaken = false, bMixed = false, bMixHeld = true;
		};

		/** The third: two of a material laid out on the pallet and mixed into the potion. */
		class FThirdMixingLesson final : public FMixingLesson
		{
		public:
			explicit FThirdMixingLesson(FRefinedPlayer& InPlayer) : FMixingLesson(5, InPlayer) {}

			bool MayMix(const FInventoryItem& Record) const override
			{
				return !bMixHeld && !bMixed && Record.Item == Potion;
			}
			bool MayDiscard(const FInventoryItem&) const override { return !bMixed; }
			bool MayMixWith(const FInventoryItem* Front) const override { return Is(Front, Material) && 1 < LaidCount; }
			bool TakeBack(const FInventoryItem* Front, bool bAnyLaid) override
			{
				// Counted by the item at the ring's front, as the game counts it.
				if (Is(Front, Material) && bAnyLaid)
				{
					--LaidCount;
				}
				return true;
			}
			bool MayLay(const FInventoryItem* Front) const override { return Is(Front, Material); }
			void Laid(const FInventoryItem* Front) override
			{
				if (Is(Front, Material))
				{
					++LaidCount;
				}
			}
			bool KeepsLying(int32 Item) const override { return Item == Material || Item == Potion; }
			void TookItem(const FInventoryItem& Record) override
			{
				if (Record.Item == Material)
				{
					MaterialsTaken = std::min(MaterialsTaken + 1, 2);
				}
				bPotionTaken |= Record.Item == Potion;
			}
			void Mixed(int32 Item) override { bMixed |= Item == Potion; }

		protected:
			void Step(FRefinedObjects& Objects, FRefinedPlayer& Her) override
			{
				switch (Sequence.Steps()[1])
				{
				case 0:
					if (Sequence.OnEntry(1, false))
					{
						SetHold(Hold::Pause, true);
					}
					if (Opening(0xFE))
					{
						Sequence.NextStep(1);
					}
					break;
				case 1:
					if (Finding(Objects, 0, HintNumber::ThirdMixing, 0x101, 300, bPotionTaken && 2 <= MaterialsTaken))
					{
						Sequence.NextStep(1);
					}
					break;
				case 2:
					Laying(Objects, Her);
					break;
				case 3:
					if (Closing({0x106, 0x107}))
					{
						Sequence.NextStep(1);
					}
					break;
				case 4:
					PutAway(Her);
					break;
				default:
					break;
				}
			}

		private:
			/** The materials laid on the pallet and mixed: the help by what the menu shows, the word once the material
			 * is at the ring's front, through once mixed. */
			void Laying(FRefinedObjects& Objects, const FRefinedPlayer& Her)
			{
				if (Sequence.OnEntry(1, true))
				{
					bMixHeld = false;
				}
				const FItemMenu& Menu = Objects.Screens.Menu;
				const bool bMixing = Objects.Screens.Mix.Step() != ScreenStep::Closed;
				const bool bAtFront = Is(Menu.Chosen(Her), Material);
				const int32 Help = !bMixing ? 0x102 : !Menu.ShowsBag() && !bAtFront ? 0x103 : 0x105;
				if (Sequence.Steps()[2] == 0)
				{
					AskHelp(0x102, Heavy);
					if (bMixing)
					{
						Sequence.NextStep(2);
					}
					return;
				}
				AskHelp(Help, Heavy);
				switch (Sequence.Steps()[3])
				{
				case 0:
					if (bAtFront)
					{
						Sequence.NextStep(3);
					}
					break;
				case 1:
					if (Sequence.OnEntry(3, true))
					{
						SetHold(Hold::MenuKeys, true);
						JoinRows(true);
						Say(0x104, 120, 90, Answered);
					}
					if (Quiet())
					{
						SetHold(Hold::MenuKeys, false);
						Sequence.NextStep(3);
					}
					break;
				default:
					if (bMixed)
					{
						Sequence.NextStep(1);
					}
					break;
				}
			}

			/** The material laid out, the potion it is mixed into (and made again). */
			static constexpr int32 Material = 8, Potion = 0x17E;
			int32 MaterialsTaken = 0, LaidCount = 0;
			bool bPotionTaken = false, bMixed = false, bMixHeld = true;
		};
	}

	std::unique_ptr<FLesson> MakeMapLesson(int32 Number, FRefinedPlayer& Player)
	{
		switch (Number)
		{
		case Lesson::Cooking: return std::make_unique<FCookingLesson>(Player);
		case Lesson::FirstMixing: return std::make_unique<FFirstMixingLesson>(Player);
		case 4: return std::make_unique<FSecondMixingLesson>(Player);
		case 5: return std::make_unique<FThirdMixingLesson>(Player);
		default: return nullptr;
		}
	}
}
