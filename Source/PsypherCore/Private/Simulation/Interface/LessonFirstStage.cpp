#include "Simulation/Interface/LessonKinds.h"

#include "Simulation/Enemies/ElfHunter.h"
#include "Simulation/Enemies/ElfKnight.h"
#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/RefinedPlayer.h"

namespace Psypher
{
	namespace
	{
		/** The lesson's parts, by the stage she has come to. */
		namespace Part
		{
			constexpr uint16 Moving = 1, Jumping = 2, Dropping = 3, Fighting = 4;
		}
		/** The fight's parts: her combo, the slide, the guard, the dash, the charged thrust, the running charge, the rising
		 * slash, the dive, the glide's dive; the battle; the seed's words; its planting, growing, its fruit eaten; the
		 * cockpit's counting. */
		namespace Fight
		{
			constexpr uint16 Combo = 0, Slide = 1, Guard = 2, Dash = 3, Thrust = 4, Charge = 5, Rising = 6, Dive = 7,
				GlideDive = 8, Battle = 9, Seeds = 10, Planting = 11, Growing = 12, Eating = 13, Counting = 14, Done = 15;
		}
		/** The seed the battle leaves, and its fruit. */
		constexpr int32 Seed = 1, Fruit = 8;
		/** The elf knight's variants she is taught on: one that guards little, one that attacks; the hunter's. */
		constexpr int32 MildKnight = 4, BoldKnight = 5, Hunter = 1;
		/** Where she is low enough on the third stage. */
		constexpr float Below = -50.0f;
		/** The phozon points a seed is planted with, in tenths. */
		constexpr int32 SeedPoints = 6;
		constexpr float PointTenth = 0.1f;
		/** The help's weight on the stage; a seed's, which outweighs what she stands by. */
		constexpr int32 Light = 1, Heavy = 11;
		/** A message its row waits on, answered by a button; a title, standing its frames. */
		constexpr FLesson::FSaying Answered{true, true, false}, Title{true, false, true};

		class FFirstStageLesson final : public FLesson
		{
		public:
			explicit FFirstStageLesson(FRefinedPlayer& InPlayer) : FLesson(Lesson::FirstStage, InPlayer) {}

			bool MayMix(const FInventoryItem&) const override { return false; }
			bool MayDiscard(const FInventoryItem& Record) const override { return Record.Item != Fruit; }

			void TookItem(const FInventoryItem& Record) override
			{
				if (Sequence.Steps()[0] == Part::Fighting && Record.Item == Seed)
				{
					bSeedTaken = true;
				}
			}

			void Ate(int32 Item) override
			{
				bFruitEaten = bFruitEaten || Item == Fruit;
			}

			void EnteredStage(std::string_view Label) override
			{
				if (Label == "FIRST_STAGE")
				{
					Sequence.SetStep(0, Part::Moving);
				}
				else if (Label == "FIRST_STAGE_02")
				{
					Sequence.SetStep(0, Part::Jumping);
				}
				else if (Label == "FIRST_STAGE_03")
				{
					Sequence.SetStep(0, Part::Dropping);
				}
				else if (Label == "FIRST_STAGE_04")
				{
					// Her way on is shut until the lesson's end.
					SetHold(0, true);
					Sequence.SetStep(0, Part::Fighting);
				}
			}

		protected:
			void Step(FRefinedObjects& Objects, FRefinedPlayer& Her) override
			{
				switch (Sequence.Steps()[0])
				{
				case Part::Moving: Moving(); break;
				case Part::Jumping: Jumping(); break;
				case Part::Dropping: Dropping(Her); break;
				case Part::Fighting: Fighting(Objects, Her); break;
				default: break;
				}
			}

		private:
			/** A part's first words, aside, then its help once they have gone. */
			void Told(int32 Message, int32 Frames, int32 Wait)
			{
				if (Sequence.OnEntry(1, true))
				{
					Aside(Message, Frames, Wait);
				}
				if (Quiet())
				{
					Sequence.NextStep(1);
				}
			}

			void Moving()
			{
				RefuseFew(false);
				if (Sequence.OnEntry(0, true))
				{
					JoinRows(true);
				}
				if (Sequence.Steps()[1] == 1)
				{
					if (10 < Sequence.Ages()[2])
					{
						AskHelp(0x13A, Light);
					}
				}
				else if (Sequence.Steps()[1] == 0)
				{
					Told(0x139, 60, 50);
				}
			}

			void Jumping()
			{
				RefuseFew(false);
				if (Sequence.OnEntry(0, true))
				{
					JoinRows(true);
				}
				if (Sequence.Steps()[1] == 1)
				{
					AskHelp(0x13D, Light);
				}
				else if (Sequence.Steps()[1] == 0)
				{
					Told(0x13C, 50, 120);
				}
			}

			void Dropping(FRefinedPlayer& Her)
			{
				RefuseFew(false);
				switch (Sequence.Steps()[1])
				{
				// She stays where she is until she has been told, and two seconds more.
				case 0:
					Her.StayOnFloor();
					Told(0x13E, 60, 30);
					break;
				case 1:
					if (120 < Sequence.Ages()[1])
					{
						AskHelp(0x141, Light);
					}
					else
					{
						Her.StayOnFloor();
					}
					if (Below < Her.Body.Motion.Position[1])
					{
						Sequence.NextStep(1);
					}
					break;
				case 2:
					if (Sequence.Steps()[2] == 1)
					{
						if (360 < Sequence.Ages()[2])
						{
							AskHelp(0x142, Light);
						}
					}
					else if (Sequence.Steps()[2] == 0 && Her.Grounded())
					{
						Sequence.NextStep(2);
					}
					break;
				default:
					break;
				}
			}

			/** The fight's next part. */
			void Onward() { Sequence.NextStep(1); }
			/** A move done: marked, the part's next step. */
			void Did(FRefinedObjects& Objects)
			{
				MarkDone(Objects);
				Sequence.NextStep(2);
			}
			/** The move's step: done, marked; then once she has left it, on. */
			void Move(FRefinedObjects& Objects, const FRefinedPlayer& Her, uint16 Action, int32 Help)
			{
				if (Sequence.Steps()[2] == 0)
				{
					if (Her.Action() == Action)
					{
						Did(Objects);
					}
				}
				else if (Her.Action() != Action)
				{
					Sequence.NextStep(2);
				}
				AskHelp(Help, Light);
			}
			/** The part's last step: a moment, then on. */
			void After()
			{
				if (60 < Sequence.Ages()[2])
				{
					Onward();
				}
			}
			static bool Alive(const FRefinedObject* Body) { return Body != nullptr && Body->HitPoints != 0; }

			/** A seed planted and growing, and whether its plant has come to bear. */
			static const FWorldItem* GrowingSeed(FRefinedObjects& Objects)
			{
				const FWorldItem* Found = nullptr;
				Objects.ForEach([&Found](FRefinedObject& Object)
				{
					if (Found == nullptr && Object.ObjectType == FWorldItem::Type && Object.Action() == FWorldItem::Planted)
					{
						Found = static_cast<const FWorldItem*>(&Object);
					}
				});
				return Found;
			}

			void Fighting(FRefinedObjects& Objects, FRefinedPlayer& Her)
			{
				const uint16 Now = Sequence.Steps()[1], Sub = Sequence.Steps()[2];
				if (Now < Fight::Planting)
				{
					RefuseFew(false);
				}
				switch (Now)
				{
				case Fight::Combo:
				{
					const FRefinedObject* Knight = FirstOf(Objects, FElfKnight::Type);
					switch (Sub)
					{
					case 0:
						if (Sequence.OnEntry(2, true))
						{
							Say(0x138, 80, 90, Title);
						}
						if (Quiet())
						{
							Sequence.NextStep(2);
						}
						break;
					case 1:
						// Her third blow of the combo.
						if (Her.Action() == PlayerAction::GroundAttack && 2 < Her.CommandRepeats(PlayerFlags::CommandSlot::GroundAttack))
						{
							Did(Objects);
						}
						AskHelp(0x144, Light);
						if (60 < Sequence.Ages()[2] && !Alive(Knight))
						{
							MakeFoe(Objects, FElfKnight::Type, MildKnight, false, false);
						}
						break;
					case 2:
						if (Her.Action() != PlayerAction::GroundAttack)
						{
							Sequence.NextStep(2);
						}
						AskHelp(0x144, Light);
						break;
					case 3:
						if (!Alive(Knight))
						{
							Onward();
						}
						break;
					default:
						break;
					}
					break;
				}
				case Fight::Slide:
				{
					const FRefinedObject* Knight = FirstOf(Objects, FElfKnight::Type);
					if (Sub == 0)
					{
						if (Her.Action() == PlayerAction::Slide)
						{
							Did(Objects);
						}
						if (Sequence.Ages()[1] < 31)
						{
							break;
						}
						if (!Alive(Knight))
						{
							MakeFoeAnySide(Objects, FElfKnight::Type, BoldKnight, false);
						}
						if (240 < Sequence.Ages()[1])
						{
							AskHelp(0x146, Light);
						}
					}
					else if (Sub == 1)
					{
						if (Her.Action() != PlayerAction::Slide)
						{
							Sequence.SetStep(2, 2);
						}
						AskHelp(0x146, Light);
					}
					else if (Sub == 2 && Knight == nullptr)
					{
						After();
					}
					break;
				}
				case Fight::Guard:
					if (Sub == 0)
					{
						AskHelp(0x147, Light);
						if (Her.Action() == PlayerAction::Guard && 30 < Her.Steps().Ages()[0])
						{
							Did(Objects);
						}
					}
					else if (Sub == 1)
					{
						After();
					}
					break;
				case Fight::Dash:
					if (Sub == 0)
					{
						AskHelp(0x148, Light);
						if (Her.Action() == PlayerAction::Dash)
						{
							Did(Objects);
						}
					}
					else if (Sub == 1)
					{
						After();
					}
					break;
				case Fight::Thrust:
					if (FirstOf(Objects, FElfKnight::Type) == nullptr && 120 < Sequence.Ages()[1])
					{
						MakeFoeAnySide(Objects, FElfKnight::Type, BoldKnight, false);
					}
					if (Sub < 2)
					{
						Move(Objects, Her, PlayerAction::ChargedThrust, 0x149);
					}
					else
					{
						After();
					}
					break;
				case Fight::Charge:
				{
					const FRefinedObject* Knight = FirstOf(Objects, FElfKnight::Type);
					if (Sub == 0)
					{
						if (Her.Action() == PlayerAction::RunningCharge)
						{
							Did(Objects);
						}
						if (Knight == nullptr)
						{
							MakeFoeAnySide(Objects, FElfKnight::Type, MildKnight, false);
						}
					}
					else if (Sub == 1)
					{
						if (60 < Sequence.Ages()[2] && Her.Action() != PlayerAction::RunningCharge)
						{
							Sequence.SetStep(2, 2);
						}
					}
					else
					{
						if (Sub == 2 && Knight == nullptr)
						{
							After();
						}
						break;
					}
					AskHelp(0x14A, Light);
					break;
				}
				case Fight::Rising:
				{
					const FRefinedObject* Flier = FirstOf(Objects, FElfHunter::Type);
					if (Sub == 0)
					{
						AskHelp(0x14B, Light);
						if (Sequence.Ages()[1] < 126)
						{
							break;
						}
						if (Flier == nullptr)
						{
							MakeFoeAnySide(Objects, FElfHunter::Type, Hunter, true);
						}
						if (Her.Action() == PlayerAction::RisingSlash)
						{
							Did(Objects);
						}
					}
					else if (Sub == 1)
					{
						if (Her.Action() != PlayerAction::RisingSlash)
						{
							Sequence.SetStep(2, 2);
						}
						AskHelp(0x14B, Light);
					}
					else if (Sub == 2 && Flier == nullptr)
					{
						After();
					}
					break;
				}
				case Fight::Dive:
				case Fight::GlideDive:
					if (FirstOf(Objects, FElfKnight::Type) == nullptr)
					{
						MakeFoeAnySide(Objects, FElfKnight::Type, MildKnight, false);
					}
					if (Sub < 2)
					{
						const bool bDive = Now == Fight::Dive;
						Move(Objects, Her, bDive ? PlayerAction::Dive : PlayerAction::GlideDive, bDive ? 0x14C : 0x14D);
					}
					else
					{
						After();
					}
					break;
				case Fight::Battle:
					Battle(Objects);
					// The seed taken ends the battle's words wherever they are.
					if (bSeedTaken)
					{
						Onward();
					}
					break;
				case Fight::Seeds:
					if (Sub == 0)
					{
						if (60 < Sequence.Ages()[2])
						{
							Sequence.NextStep(2);
						}
						break;
					}
					if (Sub == 1)
					{
						if (Sequence.OnEntry(2, true))
						{
							JoinRows(true);
							Say(0xC5, 120, 60, Title);
							Aside(0x151, 120, 0);
							Aside(0xC7, 120, 0);
							Aside(0x152, 120, 0);
						}
						RefuseMost();
						if (Quiet())
						{
							Onward();
						}
					}
					break;
				case Fight::Planting:
					if (Sub == 0)
					{
						if (bSeedTaken && SeedPoints <= static_cast<int32>(Her.PhozonPoints / PointTenth))
						{
							Sequence.NextStep(2);
						}
					}
					else if (Sub == 1)
					{
						AskHelp(0xCD, Heavy);
						if (GrowingSeed(Objects) != nullptr)
						{
							Sequence.NextStep(2);
						}
					}
					else if (Sub == 2)
					{
						Spoken(0xCE);
					}
					break;
				case Fight::Growing:
					if (Sub == 0)
					{
						AskHelp(0x153, Heavy);
						const FWorldItem* Plant = GrowingSeed(Objects);
						if (Plant == nullptr || Plant->Bearing())
						{
							Sequence.NextStep(2);
						}
					}
					else if (Sub == 1)
					{
						Spoken(0xD0);
					}
					break;
				case Fight::Eating:
					if (Sub == 0)
					{
						AskHelp(0xD1, Heavy);
						if (Her.Action() == PlayerAction::ItemAction)
						{
							Sequence.NextStep(2);
						}
					}
					else if (Sub == 1 && bFruitEaten && Her.Action() != PlayerAction::ItemAction)
					{
						Onward();
					}
					break;
				case Fight::Counting:
					if (Sub == 0)
					{
						// The cockpit's window has done counting what she gained, and a while has passed.
						if (Objects.Screens.Experience.WindowAlpha() == 0 && 180 < Sequence.Ages()[2])
						{
							Sequence.NextStep(2);
						}
					}
					else if (Sub == 1)
					{
						if (Sequence.OnEntry(2, true))
						{
							JoinRows(true);
							Say(0x154, 120, 0, Answered);
							Aside(0xD3, 120, 120);
						}
						if (Quiet())
						{
							Onward();
						}
					}
					break;
				case Fight::Done:
					// Her way on is open.
					SetHold(0, false);
					if (600 < Sequence.Ages()[1])
					{
						AskHelp(0x13B, Light);
					}
					break;
				default:
					break;
				}
			}

			/** A message waited on, the part on once it has gone. */
			void Spoken(int32 Message)
			{
				if (Sequence.OnEntry(2, true))
				{
					JoinRows(true);
					Say(Message, 120, 0, Answered);
				}
				if (Quiet())
				{
					Onward();
				}
			}

			void Battle(FRefinedObjects& Objects)
			{
				switch (Sequence.Steps()[2])
				{
				case 0:
					if (FirstOf(Objects, FElfKnight::Type) == nullptr && FirstOf(Objects, FElfHunter::Type) == nullptr
						&& 180 < Sequence.Ages()[2])
					{
						Sequence.NextStep(2);
					}
					break;
				case 1:
					if (Sequence.OnEntry(2, true))
					{
						Aside(0x14E, 80, 60);
					}
					if (Quiet())
					{
						Sequence.NextStep(2);
					}
					break;
				case 2:
					if (120 < Sequence.Ages()[2])
					{
						Sequence.NextStep(2);
					}
					break;
				case 3:
					if (Sequence.OnEntry(2, true) && Objects.Encounter != nullptr)
					{
						Objects.Encounter->StartBattle();
					}
					if (0 < Objects.Phozons().CountIn({}))
					{
						Sequence.NextStep(2);
					}
					break;
				case 4:
					if (Sequence.OnEntry(2, true))
					{
						JoinRows(true);
						Say(0x14F, 120, 0, {false, true, false, true});
						Say(0x150, 120, 0, Answered);
					}
					if (Quiet())
					{
						Sequence.NextStep(2);
					}
					break;
				default:
					break;
				}
			}

			bool bSeedTaken = false, bFruitEaten = false;
		};
	}

	std::unique_ptr<FLesson> MakeFirstStageLesson(FRefinedPlayer& Player)
	{
		return std::make_unique<FFirstStageLesson>(Player);
	}
}
