#include "Simulation/Interface/LessonKinds.h"

#include "Simulation/Enemies/Frog.h"
#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Enemies/Troll.h"
#include "Simulation/Enemies/TrollKid.h"
#include "Simulation/Interface/Tips.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/Mercedes.h"
#include "Simulation/Player/Oswald.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <cfloat>
#include <cmath>

namespace Psypher
{
	namespace
	{
		/** The help's weight; one that outweighs any other. */
		constexpr int32 Light = 1, Heavy = 11;
		/** A message its row waits on, answered by a button; a title, standing its frames. */
		constexpr FLesson::FSaying Answered{true, true, false}, Title{true, false, true};
		/** The tip of the way to the village. */
		constexpr int32 VillageTip = 0x11;

		bool Alive(const FRefinedObject* Body) { return Body != nullptr && Body->HitPoints != 0; }

		/** The battle of the lesson's stage begun. */
		void StartBattle(FRefinedObjects& Objects)
		{
			if (Objects.Encounter != nullptr)
			{
				Objects.Encounter->StartBattle();
			}
		}

		/** Gwendolyn's way to the village: its tip told, through once no tip is told or waits. */
		class FVillageWayLesson final : public FLesson
		{
		public:
			explicit FVillageWayLesson(FRefinedPlayer& InPlayer) : FLesson(Lesson::VillageWay, InPlayer) {}

		protected:
			void Step(FRefinedObjects& Objects, FRefinedPlayer&) override
			{
				if (Sequence.OnEntry(0, true))
				{
					Objects.Tips.Ask(Objects, VillageTip);
				}
				if (Objects.Tips.Idle())
				{
					Finish();
				}
			}
		};

		/** Cornelius's: two asides, then the stage's battle. */
		class FCorneliusLesson final : public FLesson
		{
		public:
			explicit FCorneliusLesson(FRefinedPlayer& InPlayer) : FLesson(Lesson::Cornelius, InPlayer) {}

			void EnteredStage(std::string_view Label) override
			{
				if (Label == "CORNELIUS")
				{
					Sequence.SetStep(0, 0);
				}
			}

		protected:
			void Step(FRefinedObjects& Objects, FRefinedPlayer&) override
			{
				switch (Sequence.Steps()[1])
				{
				case 0:
				case 1:
					if (Sequence.OnEntry(1, true))
					{
						JoinRows(true);
						if (Sequence.Steps()[1] == 0)
						{
							Aside(0x11B, 120, 90);
						}
						else
						{
							Aside(0x119, 140, 40);
						}
					}
					if (Quiet())
					{
						Sequence.NextStep(1);
					}
					break;
				case 2:
					if (Sequence.OnEntry(1, true))
					{
						StartBattle(Objects);
					}
					break;
				default:
					break;
				}
			}
		};

		/** Mercedes's: her flight on its first stage; on the second her shots, her charged shot and the shot her
		 * crossbow's gathered power gives, on frogs; then the battle. */
		class FMercedesLesson final : public FLesson
		{
		public:
			explicit FMercedesLesson(FRefinedPlayer& InPlayer) : FLesson(Lesson::Mercedes, InPlayer) {}

			void EnteredStage(std::string_view Label) override
			{
				if (Label == "MERCEDES")
				{
					Sequence.SetStep(0, Flight);
				}
				else if (Label == "MERCEDES2")
				{
					Sequence.SetStep(0, Shots);
				}
			}

		protected:
			void Step(FRefinedObjects& Objects, FRefinedPlayer& Her) override
			{
				if (Sequence.Steps()[0] == Flight)
				{
					Flying();
				}
				else if (Sequence.Steps()[0] == Shots)
				{
					if (Her.Character != PlayerCharacter::Mercedes)
					{
						End();
						return;
					}
					Shooting(Objects, static_cast<FMercedes&>(Her));
				}
			}

		private:
			/** Its parts, by the stage she has come to. */
			static constexpr uint16 Flight = 0, Shots = 1;
			static constexpr int32 FrogVariant = 0;

			void Flying()
			{
				if (Sequence.OnEntry(0, true))
				{
					JoinRows(true);
				}
				if (Sequence.Steps()[1] == 1)
				{
					AskHelp(0x11E, Light);
				}
				else if (Sequence.Steps()[1] == 0)
				{
					if (Sequence.OnEntry(1, true))
					{
						Aside(0x11D, 120, 60);
					}
					if (Quiet())
					{
						Sequence.NextStep(1);
					}
				}
			}

			void Frog(FRefinedObjects& Objects)
			{
				MakeFoeAnySide(Objects, FFrog::Type, FrogVariant, false);
			}

			void Shooting(FRefinedObjects& Objects, FMercedes& Her)
			{
				const uint16 Sub = Sequence.Steps()[2];
				switch (Sequence.Steps()[1])
				{
				case 0:
					if (Sequence.OnEntry(1, true))
					{
						JoinRows(true);
						Say(0x11C, 80, 40, Title);
					}
					if (Quiet())
					{
						Sequence.NextStep(1);
					}
					break;
				case 1:
					// Her plain shots, on one frog at a time.
					AskHelp(0x120, Heavy);
					if (Sub == 0)
					{
						if (60 < Sequence.Ages()[2])
						{
							Frog(Objects);
							Sequence.NextStep(2);
						}
					}
					else if (Sub == 1 && !Alive(FirstOf(Objects, FFrog::Type)))
					{
						Sequence.NextStep(1);
					}
					break;
				case 2:
				{
					// Her charged shot.
					const FRefinedObject* Frogs = FirstOf(Objects, FFrog::Type);
					switch (Sub)
					{
					case 0:
						if (!Alive(Frogs))
						{
							Frog(Objects);
						}
						if (Her.Action() == MercedesAction::ChargedShot)
						{
							MarkDone(Objects);
							Sequence.NextStep(2);
						}
						AskHelp(0x121, Light);
						break;
					case 1:
						if (Her.Action() != MercedesAction::ChargedShot)
						{
							Sequence.NextStep(2);
						}
						AskHelp(0x121, Light);
						break;
					case 2:
						if (Sequence.OnEntry(2, true))
						{
							Say(0x122, 120, 20, Answered);
						}
						if (Quiet())
						{
							Sequence.NextStep(2);
						}
						break;
					case 3:
						if (Frogs == nullptr && 60 < Sequence.Ages()[2])
						{
							Sequence.NextStep(1);
						}
						break;
					default:
						break;
					}
					break;
				}
				case 3:
					// The power her crossbow gathers while she holds her fire, from its wait begun anew.
					if (Sub == 0)
					{
						if (Sequence.OnEntry(2, true))
						{
							Say(0x123, 120, 0, Answered);
							Her.ResetShotCharge();
						}
						if (Sequence.Ages()[2] < 60)
						{
							Her.ResetShotCharge();
						}
						RefuseMany();
						if (Her.ShotCharged() && Quiet())
						{
							Sequence.NextStep(2);
						}
						if (!Alive(FirstOf(Objects, FFrog::Type)))
						{
							Frog(Objects);
						}
					}
					else if (Sub == 1)
					{
						AskHelp(0x124, Light);
						if (!Her.ShotCharged())
						{
							Sequence.NextStep(2);
						}
					}
					else if (Sub == 2)
					{
						if (Sequence.OnEntry(2, true))
						{
							Aside(0x125, 80, 120);
						}
						if (Quiet())
						{
							Sequence.NextStep(1);
						}
					}
					break;
				case 4:
					if (Sub == 0)
					{
						if (120 < Sequence.Ages()[2])
						{
							Sequence.NextStep(2);
						}
					}
					else if (Sub == 1 && Sequence.OnEntry(2, true))
					{
						StartBattle(Objects);
					}
					break;
				default:
					break;
				}
			}
		};

		/** Oswald's: his berserk's gauge filled on trolls, his berserk called, used and let drain; then the battle. */
		class FOswaldLesson final : public FLesson
		{
		public:
			explicit FOswaldLesson(FRefinedPlayer& InPlayer) : FLesson(Lesson::Oswald, InPlayer) {}

		protected:
			void Step(FRefinedObjects& Objects, FRefinedPlayer& Her) override
			{
				if (Her.Character != PlayerCharacter::Oswald)
				{
					End();
					return;
				}
				auto& Him = static_cast<FOswald&>(Her);
				switch (Sequence.Steps()[1])
				{
				case 0:
					if (Sequence.OnEntry(1, true))
					{
						Him.SetPowerUpPower(0.0f);
						JoinRows(true);
						Say(0x126, 80, 40, Title);
					}
					RefuseFew(true);
					if (Quiet())
					{
						Sequence.NextStep(1);
					}
					break;
				case 1:
					if (Berserk(Objects, Him))
					{
						Sequence.NextStep(2);
					}
					break;
				case 2:
					if (Sequence.Steps()[2] == 0)
					{
						if (120 < Sequence.Ages()[2])
						{
							Sequence.NextStep(2);
						}
					}
					else if (Sequence.Steps()[2] == 1 && Sequence.OnEntry(2, true))
					{
						StartBattle(Objects);
					}
					break;
				default:
					break;
				}
			}

		private:
			static constexpr int32 Variant = 0;

			/** A troll (or a troll's child) about while none lives. */
			void Foe(FRefinedObjects& Objects, int32 Type)
			{
				if (!Alive(FirstOf(Objects, Type)))
				{
					MakeFoeAnySide(Objects, Type, Variant, false);
				}
			}

			/** His berserk holds (either of them). */
			static bool Powered(const FRefinedPlayer& Him) { return Him.PoweredUp(); }

			/** His gauge's power out of its most, none while its most is none. */
			static bool Share(const FOswald& Him, float& Out)
			{
				const float Most = Him.BerserkMost();
				if (std::fabs(Most) < FLT_EPSILON)
				{
					return false;
				}
				Out = Him.BerserkPower() / Most;
				return true;
			}

			/** The berserk's part, by its step: true once the step is through. */
			bool Berserk(FRefinedObjects& Objects, const FOswald& Him)
			{
				float Part = 0.0f;
				switch (Sequence.Steps()[2])
				{
				case 0:
					if (Sequence.OnEntry(2, true))
					{
						Aside(0x127, 80, 40);
					}
					RefuseFew(true);
					return Quiet();
				case 1:
					Foe(Objects, FTrollKid::Type);
					AskHelp(0x128, Light);
					return Share(Him, Part) && 0.3f < Part;
				case 2:
					Foe(Objects, FTroll::Type);
					AskHelp(0x12A, Light);
					return std::fabs(Him.BerserkMost() - Him.BerserkPower()) < FLT_EPSILON;
				case 3:
					if (Sequence.OnEntry(2, true))
					{
						Say(299, 80, 40, Answered);
					}
					return Quiet();
				case 4:
					AskHelp(299, Heavy);
					return Powered(Him);
				case 5:
				case 6:
				{
					// Through once the gauge has drained below its mark and the help has been read.
					const bool bFirst = Sequence.Steps()[2] == 5;
					Foe(Objects, FTroll::Type);
					AskHelp(bFirst ? 300 : 0x12D, Light);
					if (Share(Him, Part) && (bFirst ? 0.85f : 0.5f) <= Part)
					{
						return false;
					}
					return HelpRead();
				}
				case 7:
					AskHelp(0x12E, Light);
					if (Share(Him, Part) && 0.1f <= Part && Powered(Him))
					{
						return false;
					}
					return HelpRead();
				case 8:
					if (Sequence.OnEntry(2, true))
					{
						Say(0x12F, 80, 40, Answered);
						Aside(0x130, 80, 40);
					}
					if (Quiet() && FirstOf(Objects, FTroll::Type) == nullptr && FirstOf(Objects, FTrollKid::Type) == nullptr)
					{
						Sequence.NextStep(1);
					}
					return false;
				default:
					return false;
				}
			}
		};

		/** Velvet's: an aside, then the stage's battle. */
		class FVelvetLesson final : public FLesson
		{
		public:
			explicit FVelvetLesson(FRefinedPlayer& InPlayer) : FLesson(Lesson::Velvet, InPlayer) {}

		protected:
			void Step(FRefinedObjects& Objects, FRefinedPlayer&) override
			{
				if (Sequence.Steps()[1] == 0)
				{
					if (Sequence.OnEntry(1, true))
					{
						JoinRows(true);
						Aside(0x137, 120, 90);
					}
					if (Quiet())
					{
						Sequence.NextStep(1);
					}
				}
				else if (Sequence.Steps()[1] == 1)
				{
					if (Sequence.Steps()[2] == 1)
					{
						if (Sequence.OnEntry(2, true))
						{
							StartBattle(Objects);
						}
					}
					else if (Sequence.Steps()[2] == 0 && 30 < Sequence.Ages()[2])
					{
						Sequence.NextStep(2);
					}
				}
			}
		};
	}

	std::unique_ptr<FLesson> MakeBookLesson(int32 Number, FRefinedPlayer& Player)
	{
		switch (Number)
		{
		case Lesson::VillageWay: return std::make_unique<FVillageWayLesson>(Player);
		case Lesson::Cornelius: return std::make_unique<FCorneliusLesson>(Player);
		case Lesson::Mercedes: return std::make_unique<FMercedesLesson>(Player);
		case Lesson::Oswald: return std::make_unique<FOswaldLesson>(Player);
		case Lesson::Velvet: return std::make_unique<FVelvetLesson>(Player);
		default: return nullptr;
		}
	}
}
