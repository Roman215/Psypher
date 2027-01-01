#include "Simulation/Interface/LessonKinds.h"

#include "Simulation/Combat/StrikeBoxes.h"
#include "Simulation/Interface/SkillScreen.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Items/RewardChest.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/PlayerInventory.h"
#include "Simulation/StageCameraTask.h"

namespace Psypher
{
	namespace
	{
		/** A message its row waits on, answered by a button; one answered by a button that its row does not wait on; a
		 * title answered by a button. */
		constexpr FLesson::FSaying Answered{true, true, false}, Pressed{false, true, false}, TitlePressed{false, true, true},
			Title{true, false, true};

		/** What their holds hold: the exits, the talk, the pause, the asked screens, the screens' keys; raised as each is
		 * made, and asked by nothing ported: the cockpit's stage map and its other drawing. */
		namespace Hold
		{
			constexpr int32 Exits = 0, Talk = 1, Pause = 2, Screens = 4, MenuKeys = 10;
			constexpr int32 Made = 3, StageMap = 5, CockpitDrawing = 6;
			/** Raised by the psypher's, and asked by nothing found: checks of a number below 32, one refused under the
			 * first, all but four under the second. */
			constexpr int32 Checks = 7, FewChecks = 8;
		}

		/** The kind of item a prism is. */
		constexpr int32 PrismKind = 9;

		/**
		 * Gwendolyn's psypher, on its own stage: once its chest is in view, told of the skills prisms buy and asked to
		 * take its prism; let to the pause and her tree to learn a skill; then, her phozon points filled, asked to bring
		 * up the skill menu, told of it and through once it has gone with no skill in use, her points filled again.
		 */
		class FPsypherLesson final : public FLesson
		{
		public:
			explicit FPsypherLesson(FRefinedPlayer& InPlayer) : FLesson(Lesson::Psypher, InPlayer)
			{
				for (const int32 Bit : {Hold::Made, Hold::StageMap, Hold::CockpitDrawing, Hold::Checks})
				{
					SetHold(Bit, true);
				}
			}

			void TookItem(const FInventoryItem& Record) override { bPrismTaken |= ItemKind(Record.Item) == PrismKind; }
			void LearnedSkill(int32) override { bLearned = true; }

		protected:
			void Step(FRefinedObjects& Objects, FRefinedPlayer& Her) override
			{
				if (Sequence.Steps()[0] == Learning)
				{
					Learn(Objects);
				}
				else if (Sequence.Steps()[0] == Using)
				{
					Use(Objects, Her);
				}
			}

		private:
			/** Its parts: a skill learned with the prism, then one used from the skill menu. */
			static constexpr uint16 Learning = 0, Using = 1;

			void Learn(FRefinedObjects& Objects)
			{
				switch (Sequence.Steps()[1])
				{
				case 0:
					RefuseMost();
					if (ChestInView(Objects))
					{
						Sequence.NextStep(1);
					}
					break;
				case 1:
					if (Sequence.OnEntry(1, true))
					{
						SetHold(Hold::FewChecks, true);
						JoinRows(true);
						Say(0xD4, 120, 30, Title);
						Aside(0xD5, 120, 0);
					}
					RefuseMost();
					if (Quiet())
					{
						SetHold(Hold::FewChecks, false);
						Sequence.NextStep(1);
					}
					break;
				case 2:
					TakingPrism();
					break;
				case 3:
					if (Sequence.OnEntry(1, true))
					{
						SetHold(Hold::Pause, false);
					}
					if (Objects.Screens.Skills != nullptr)
					{
						Sequence.NextStep(1);
					}
					break;
				case 4:
					OnTree(Objects);
					break;
				default:
					break;
				}
			}

			/** Asked to take the prism; told of it a moment after she has. */
			void TakingPrism()
			{
				switch (Sequence.Steps()[2])
				{
				case 0:
					AskHelp(0xD6, 11);
					if (bPrismTaken)
					{
						Sequence.NextStep(2);
					}
					break;
				case 1:
					if (150 < Sequence.Ages()[2])
					{
						Sequence.NextStep(2);
					}
					break;
				case 2:
					if (Sequence.OnEntry(2, true))
					{
						JoinRows(true);
						Say(0xD7, 120, 0, Answered);
					}
					if (Quiet())
					{
						Sequence.NextStep(1);
					}
					break;
				default:
					break;
				}
			}

			/** Once she has learned a skill, told of skills with the screens' keys held; on once the pause has gone. */
			void OnTree(FRefinedObjects& Objects)
			{
				switch (Sequence.Steps()[2])
				{
				case 0:
					if (bLearned)
					{
						Sequence.NextStep(2);
					}
					break;
				case 1:
					if (Sequence.OnEntry(2, true))
					{
						SetHold(Hold::MenuKeys, true);
						JoinRows(true);
						Say(0xD9, 120, 60, Pressed);
						Say(0xDA, 120, 0, Pressed);
						Say(0xDB, 120, 0, Answered);
					}
					if (Quiet())
					{
						SetHold(Hold::MenuKeys, false);
						Sequence.NextStep(2);
					}
					break;
				case 2:
					if (Objects.Screens.Pause.Closed())
					{
						Sequence.SetStep(0, Using);
					}
					break;
				default:
					break;
				}
			}

			void Use(FRefinedObjects& Objects, FRefinedPlayer& Her)
			{
				const FSkillMenu& Menu = Objects.Screens.SkillMenu;
				switch (Sequence.Steps()[1])
				{
				case 0:
					if (Sequence.OnEntry(1, true))
					{
						Her.FillPhozonPoints();
						JoinRows(true);
						Say(0xDC, 120, 90, Title);
						Aside(0xDD, 120, 0);
					}
					RefuseMost();
					if (Quiet())
					{
						Sequence.NextStep(1);
					}
					break;
				case 1:
					AskHelp(0xDE, 11);
					if (Menu.Running())
					{
						Sequence.NextStep(1);
					}
					break;
				case 2:
					if (Sequence.OnEntry(1, true))
					{
						SetHold(Hold::MenuKeys, true);
						SetHold(Hold::Screens, true);
						Say(0xDF, 120, 60, Pressed);
						Say(0xE0, 120, 0, Answered);
					}
					if (Quiet())
					{
						SetHold(Hold::MenuKeys, false);
						Sequence.NextStep(1);
					}
					break;
				case 3:
					if (Menu.Closed() && Her.Action() != PlayerAction::Skill)
					{
						Sequence.NextStep(1);
					}
					break;
				case 4:
					if (Sequence.OnEntry(1, true))
					{
						SetHold(Hold::Pause, true);
						Aside(0xE1, 120, 60);
					}
					if (Quiet())
					{
						Her.FillPhozonPoints();
						Finish();
					}
					break;
				default:
					break;
				}
			}

			/** Its first chest has appeared, its body wholly in the camera's view. */
			static bool ChestInView(FRefinedObjects& Objects)
			{
				const FRefinedObject* Chest = FirstOf(Objects, FRewardChest::Type);
				if (Chest == nullptr || !Chest->Appeared())
				{
					return false;
				}
				const FStrikeBox Box = Chest->Boxes().Kinds[StrikeKind::Body].At(Chest->Body.Motion.Position[0],
					Chest->Body.Motion.Position[1]);
				if (Box.Empty())
				{
					return false;
				}
				const FStageCameraTask& Camera = Objects.Camera();
				return Camera.Left() <= Objects.NearerTheView(Box.X0) && Objects.NearerTheView(Box.X1) <= Camera.Right()
					&& Camera.Top() <= Box.Y0 && Box.Y1 <= Camera.Bottom();
			}

			bool bPrismTaken = false, bLearned = false;
		};

		/** The ability it teaches: Gwendolyn's glide. */
		constexpr int32 TaughtAbility = 0x6E;

		/**
		 * Gwendolyn's abilities, on her tree as it opens past the story's second chapter: told of them as the tree has
		 * stopped for it, led to her glide, asked to learn it, and through once she has.
		 */
		class FAbilitiesLesson final : public FLesson
		{
		public:
			explicit FAbilitiesLesson(FRefinedPlayer& InPlayer) : FLesson(Lesson::Activation, InPlayer)
			{
				for (const int32 Bit : {Hold::Made, Hold::Talk, Hold::Exits, Hold::StageMap, Hold::CockpitDrawing})
				{
					SetHold(Bit, true);
				}
			}

			void LearnedSkill(int32 Skill) override { bLearned |= Skill == TaughtAbility; }

		protected:
			void Step(FRefinedObjects& Objects, FRefinedPlayer&) override
			{
				// It goes on only over her tree.
				FSkillScreen* Tree = Objects.Screens.Skills.get();
				if (Tree == nullptr)
				{
					return;
				}
				switch (Sequence.Steps()[1])
				{
				case 0:
					if (Tree->LessonStage() == 1)
					{
						Sequence.NextStep(1);
					}
					break;
				case 1:
					if (Sequence.OnEntry(1, true))
					{
						SetHold(Hold::MenuKeys, true);
						JoinRows(true);
						Say(0xE2, 120, 120, TitlePressed);
						Say(0xE3, 120, 0, Answered);
					}
					if (Quiet())
					{
						Tree->LessonGoesOn();
						Sequence.NextStep(1);
					}
					break;
				case 2:
					Asking(*Tree);
					break;
				case 3:
					if (Sequence.OnEntry(1, true))
					{
						JoinRows(true);
						Say(0xE6, 120, 60, Pressed);
						Say(0xE7, 120, 0, Answered);
					}
					if (Quiet())
					{
						Tree->LessonOver();
						Finish();
					}
					break;
				default:
					break;
				}
			}

		private:
			/** Once the tree's cursor has led her to the glide and its price is asked, told how abilities are paid for;
			 * the keys let go until she has learned it. */
			void Asking(const FSkillScreen& Tree)
			{
				switch (Sequence.Steps()[2])
				{
				case 0:
					if (Tree.LessonStage() == 3)
					{
						Sequence.NextStep(2);
					}
					break;
				case 1:
					if (Sequence.OnEntry(2, true))
					{
						Say(0xE5, 120, 0, Answered);
					}
					if (Quiet())
					{
						Sequence.NextStep(2);
					}
					break;
				case 2:
					if (Sequence.OnEntry(2, true))
					{
						SetHold(Hold::MenuKeys, false);
					}
					if (bLearned)
					{
						Sequence.NextStep(1);
					}
					break;
				default:
					break;
				}
			}

			bool bLearned = false;
		};
	}

	std::unique_ptr<FLesson> MakeSkillLesson(int32 Number, FRefinedPlayer& Player)
	{
		switch (Number)
		{
		case Lesson::Psypher: return std::make_unique<FPsypherLesson>(Player);
		case Lesson::Activation: return std::make_unique<FAbilitiesLesson>(Player);
		default: return nullptr;
		}
	}
}
