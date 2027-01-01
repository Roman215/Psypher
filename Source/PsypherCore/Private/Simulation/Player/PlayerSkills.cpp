#include "Simulation/Player/RefinedPlayer.h"

#include "Simulation/Objects/RefinedObjects.h"
#include "PlayerFlags.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace PlayerFlags;

	namespace
	{
		/** The blessing under which a skill's phozon points are not spent, which the first use ends. */
		constexpr int32 FreeCastEffect = 0x1C;
		/** An effect a skill ends as it begins (as Oswald's berserk call and Velvet's decoy trap do). */
		constexpr int32 SkillEndedEffect = 0x16;
		/** The actions below 29 in which no skill begins: the entrance, the down, the portal's clear, the held and
		 * reeling, the encased. */
		constexpr uint32 SkillRefusingActions = 0x1A809003u;
		constexpr uint16 FirstEventAction = 90, LastEventAction = 96, GettingUp = 14, ItemRing = 123;
		/** Rising more than this above where a skill began, the ride-through floors are not landed on. */
		constexpr float SkillRise = 64.0f;
	}

	bool FRefinedPlayer::SkillsAllowed() const
	{
		if ((ActionFlags & Action::Quiet) != 0 || (ActionHistory & Action::Quiet) != 0)
		{
			return false;
		}
		// Nor as a frog, nor in her plain form.
		if (Character == PlayerCharacter::Alice || InPlainForm() || bFrogForm)
		{
			return false;
		}
		const uint16 Now = Action();
		if (Now < FirstEventAction)
		{
			if (Now <= 28 && ((SkillRefusingActions >> Now) & 1u) != 0)
			{
				return false;
			}
		}
		else if (Now <= LastEventAction)
		{
			return false;
		}
		if (static_cast<uint16>(Now - ItemRing) < 2 || Now == GettingUp)
		{
			return false;
		}
		return !LogicHeld();
	}

	void FRefinedPlayer::Refuse(std::weak_ptr<FStageEffect>& Mark, int32 Look)
	{
		const FSpriteAnimationSet* Interface = Objects != nullptr ? Objects->Screens.InterfaceAnimations() : nullptr;
		if (!Mark.expired() || Interface == nullptr)
		{
			return;
		}
		constexpr int32 RefusedSound = 100826;
		FStageEffect& Effect = Objects->Effects().Make(StageEffectKind::Plain);
		Effect.SetAnimation(*Interface, Look);
		PlaySound(RefusedSound);
		Effect.AttachAtCentre(*this, false, -1);
		Mark = Effect.weak_from_this();
	}

	void FRefinedPlayer::FadeMark(std::weak_ptr<FStageEffect>& Mark)
	{
		if (const std::shared_ptr<FStageEffect> Shown = Mark.lock())
		{
			constexpr int32 Frames = 20;
			Shown->Fade(Frames);
		}
		Mark.reset();
	}

	bool FRefinedPlayer::SkillUsable(int32 Skill, bool* bShort, int32* Lacks)
	{
		if (bShort != nullptr)
		{
			*bShort = false;
		}
		uint32 Refused = SkillsAllowed() ? 0u : 2u;
		const FLearnedSkill* Learned = Gauge.Find(Skill < 0 ? UsedSkill : Skill);
		if (Skill < -1 || Learned == nullptr || Learned->Record == nullptr)
		{
			return false;
		}
		// A skill of the air's only off the ground (and not just landed), one of the ground's only on it.
		if (Learned->Record->bAirOnly && (Grounded() || Body.Ground.PreviouslyGrounded))
		{
			Refused |= 2u;
		}
		if (Learned->Record->bGroundOnly && !Grounded())
		{
			Refused |= 2u;
		}
		if (!CharacterAllowsSkill(Skill))
		{
			Refused |= 2u;
		}
		int32 Shortfall = 0;
		if (!PayForSkill(Skill, true, &Shortfall))
		{
			if (Lacks != nullptr)
			{
				*Lacks = Shortfall == 2 ? LacksPoints : Shortfall == 1 ? LacksPower : 0;
			}
			if (bShort != nullptr)
			{
				*bShort = Shortfall == 1 || Shortfall == 2;
			}
			return false;
		}
		return Refused == 0;
	}

	bool FRefinedPlayer::OffersSkillMenu() const
	{
		return SkillsAllowed() && std::ranges::any_of(Gauge.Learned, [](const FLearnedSkill& Learned)
		{
			return Learned.Record != nullptr && Learned.Record->Kind == 0 && !Learned.Record->bPassive;
		});
	}

	void FRefinedPlayer::TakeSkill(int32 Skill)
	{
		if (0 <= Skill && Gauge.Find(Skill) != nullptr)
		{
			HeldSkill = Skill;
		}
		RestartAction(PlayerAction::Skill, -1, -1, -1);
	}

	bool FRefinedPlayer::PayForSkill(int32 Skill, bool bCheckOnly, int32* Shortfall)
	{
		if (Skill < 0 || HasEffect(EffectKind::Small))
		{
			return false;
		}
		const FLearnedSkill* Learned = Gauge.Find(Skill);
		if (Learned == nullptr || Learned->Record == nullptr)
		{
			return false;
		}
		// Cornelius's lightning saber, drawn, is put away for nothing.
		constexpr int32 LightningSaber = 0x24;
		const int32 Cost = Skill == LightningSaber && PoweredUp() ? 0 : Learned->Record->PhozonCost;
		const bool bFree = HasEffect(FreeCastEffect);
		const int32 Points = bFree ? 0 : Cost;
		if (!bCheckOnly && bFree)
		{
			if (FAttachedEffect* Effect = FindEffect(FreeCastEffect))
			{
				Effect->End();
			}
		}
		if (PhozonPoints < static_cast<float>(Points))
		{
			if (Shortfall != nullptr)
			{
				*Shortfall = 2;
			}
			return false;
		}
		const int32 Power = Learned->Record->PowCost;
		if (static_cast<int32>(Gauge.Power) < Power)
		{
			if (Shortfall != nullptr)
			{
				*Shortfall = 1;
			}
			return false;
		}
		if (!bCheckOnly)
		{
			SetPhozonPoints(static_cast<float>(-Points) + PhozonPoints);
			const float Left = Gauge.Power - static_cast<float>(Power);
			Gauge.Power = Left < 0.0f ? 0.0f : (Gauge.MaxPower < Left ? Gauge.MaxPower : Left);
		}
		if (Shortfall != nullptr)
		{
			*Shortfall = 0;
		}
		return true;
	}

	void FRefinedPlayer::SkillAction()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		constexpr uint32 InSkill = 1u << 14;
		ObjectFlags[1] |= InSkill;
		// She blinks with her power through it: Gwendolyn and Cornelius blue, the rest pink.
		{
			constexpr std::size_t BlinkInterval = 0x186, BlinkLeast = 0x187, BlinkMost = 0x188;
			const int32 Interval = static_cast<int32>(Parameters.Float(BlinkInterval)), Half = Interval / 2;
			const int32 Least = static_cast<int32>(Parameters.Float(BlinkLeast));
			const int32 Most = static_cast<int32>(Parameters.Float(BlinkMost));
			const int32 Along = static_cast<int32>(Sequence.Ages()[0]) % Interval;
			const int32 Rise = Along < Half ? Along : Interval - Along;
			FFlashColour Colour = Character < PlayerCharacter::Mercedes ? FFlashColour{0x00, 0xC8, 0xFF, 0x00}
				: FFlashColour{0xFF, 0x00, 0xC8, 0x00};
			Colour[3] = static_cast<uint8>(Rise * (Most - Least) / Half + Least);
			BodyFlashes.Moment = Colour;
		}
		const bool bEntered = Sequence.OnEntry(0, true);
		if (bEntered)
		{
			// A skill ends the first effect of kind 0x16 she carries, and of kind 0x34 (the decoy's mark).
			for (const int32 Kind : {SkillEndedEffect, EffectKind::Decoy})
			{
				if (FAttachedEffect* Effect = FindEffect(Kind))
				{
					Effect->End();
				}
			}
			SkillStartY = Body.Motion.Position[1];
			UsedSkill = HeldSkill;
			// The shortcut is refused until it is let go, and so is any other while its buttons stay held.
			Commands[CommandSlot::Skill].State |= Command::Held;
			bSkillButtonsHeld = true;
		}
		if (SkillStartY != 100000.0f && Body.Motion.Position[1] < SkillStartY - SkillRise)
		{
			ObjectFlags[0] |= Object::NearFallStart;
		}
		const FLearnedSkill* Learned = UsedSkill >= 0 ? Gauge.Find(UsedSkill) : nullptr;
		if (Learned == nullptr)
		{
			Sequence.StopRepeating = true;
			EndAction(0);
			return;
		}
		const int32 Use = Learned->Record != nullptr ? Learned->Record->Use : 0;
		if (bEntered)
		{
			// Turned the way her shortcut's binding gives, else the way held, then paid for.
			float Way = DirectionOverride;
			if (Way == 0.0f)
			{
				Way = FacingX;
				if (Current->Inputs->Held(ELogicalInput::Left))
				{
					Way = -1.0f;
				}
				if (Current->Inputs->Held(ELogicalInput::Right))
				{
					Way = 1.0f;
				}
			}
			FacingX = Way;
			PayForSkill(UsedSkill, false);
		}
		constexpr uint32 SkillHeld = 1u << 21;
		ObjectFlags[1] |= SkillHeld;
		ActionFlags |= Action::Quiet;
		const int32 Skill = UsedSkill;
		RunCharacterSkill(Skill, bEntered);
		if (Use == 0)
		{
			// A strike may be cut by the dash at once.
			AskCommands(true, 1u << CommandSlot::Dash, 0);
		}
		// Every skill but three takes strikes without flinching or being knocked down.
		constexpr int32 UnarmouredA = 0xC, UnarmouredB = 0x21, Unarmoured24 = 0x24;
		if (Skill == UnarmouredA || Skill == UnarmouredB)
		{
			return;
		}
		if (Skill == Unarmoured24)
		{
			ActionFlags |= Action::Quiet;
			return;
		}
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
	}

	void FRefinedPlayer::StartSkillFlash()
	{
		SkillFlash = FTaskSequence{};
		SkillFlashAction = Action();
		bSkillFlashRunning = true;
	}

	int32 FRefinedPlayer::SkillValue(std::size_t Index) const
	{
		if (Action() != PlayerAction::Skill)
		{
			return 0;
		}
		const FSkillRecord* Record = AbilityRecord(UsedSkill);
		return Record != nullptr ? Record->Values[Index] : 0;
	}

	FStageEffect* FRefinedPlayer::MakeSkillFlash()
	{
		if (Objects == nullptr || Objects->EffectAnimations() == nullptr)
		{
			return nullptr;
		}
		constexpr int32 BlueFlash = 0x1A0, RedFlash = 0x1A1;
		const int32 FlashAnimation = PlayerCharacter::BearsBlueCrystal(Variant) ? BlueFlash : RedFlash;
		FStageEffect& Flash = Objects->HitEffects().Make(StageEffectKind::Plain);
		Flash.SetAnimation(*Objects->EffectAnimations(), FlashAnimation);
		Flash.Direction = {FacingX, 0.0f};
		Flash.Place = Body.Motion.Position;
		return &Flash;
	}

	void FRefinedPlayer::RunSkillFlash()
	{
		if (!bSkillFlashRunning)
		{
			return;
		}
		if (Action() != SkillFlashAction)
		{
			bSkillFlashRunning = false;
			return;
		}
		SkillFlash.Update([this](ESequencePhase Phase)
		{
			if (Phase != ESequencePhase::Step || !bSkillFlashRunning)
			{
				return true;
			}
			const uint16 Step = SkillFlash.Steps()[1];
			if (Step == 0)
			{
				// The strike's point, where her pose shows it.
				constexpr uint32 StrikePoint = 5, OtherPoint = 10;
				std::optional<std::array<float, 2>> Point = BoxCorner(StrikePoint, 0);
				if (!Point)
				{
					Point = BoxCorner(OtherPoint, 0);
				}
				const bool bPosed = Point.has_value();
				if (Objects != nullptr)
				{
					Objects->Pause().Objects.Request(1);
				}
				constexpr uint32 RunsThroughPauseFlag = 1u << 6;
				ObjectFlags[1] |= RunsThroughPauseFlag;
				const float Limit = FreezeLevel() == 1 ? 120.0f : 60.0f;
				if (static_cast<float>(SkillFlash.Ages()[1]) < Limit)
				{
					if (!bPosed)
					{
						return true;
					}
					// Its flash at the point, then the play stopped a moment.
					if (FStageEffect* Flash = MakeSkillFlash())
					{
						Flash->Place = *Point;
					}
					if (Objects != nullptr)
					{
						Objects->RequestHitStop(15);
					}
				}
				SkillFlash.SetStep(1, 1);
				return true;
			}
			if (Step == 1)
			{
				if (SkillFlash.OnEntry(1, true))
				{
					SkillFlashed();
				}
				if (1 < SkillFlash.Ages()[1])
				{
					SkillFlash.SetStep(1, 2);
					bSkillFlashRunning = false;
				}
			}
			return true;
		});
	}

	void FRefinedPlayer::PauseObjects()
	{
		if (Objects != nullptr)
		{
			Objects->Pause().Objects.Request(1);
		}
		constexpr uint32 RunsThroughPause = 1u << 6;
		ObjectFlags[1] |= RunsThroughPause;
	}

	void FRefinedPlayer::ChainFromSkill()
	{
		ActionFlags &= ~Action::Quiet;
		AskCommands(true, (1u << CommandSlot::UpAttack) | (1u << CommandSlot::SideAttack), 0);
	}

	bool FRefinedPlayer::FinishSkill()
	{
		if ((Body.Motion.ContactFlags & Contact::CancelWindow) != 0)
		{
			ActionFlags &= ~Action::Quiet;
		}
		return AskCommands(true, 0xFFFFFFFFu, 2);
	}
}
