#include "Simulation/Player/RefinedPlayer.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/StrikeBoxes.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Text/GameTables.h"

#include <algorithm>

namespace Psypher
{
	using namespace PlayerFlags;

	namespace
	{
		/** The commands' windows as the player's constructors leave them: how many requests in a row each allows. */
		constexpr std::pair<int32, int32> CommandWindows[] = {
			{CommandSlot::GroundAttack, 4}, {CommandSlot::AirAttack, 4}, {CommandSlot::ChargedCrouchAttack, 1},
			{CommandSlot::UpAttack, 1}, {CommandSlot::SideAttack, 3}, {CommandSlot::Glide, 1}, {CommandSlot::Jump, 2},
			{CommandSlot::Dash, 3},
		};
	}

	FRefinedPlayer::FRefinedPlayer(int32 InCharacter, const FSpriteAnimationSet& BodyAnimations,
		const FRefinedParameters& InParameters, Simulation::FMersenneTwister& InRandom)
		: FRefinedObject(BodyAnimations, InParameters, InRandom), Character(InCharacter),
		CameraStyle(FPlayerCameraStyle::FromParameters(InParameters))
	{
		Group = 1;
		ObjectType = 2;
		// The factory's variant of the player is her character, but for the plain forms, which set their own.
		Variant = InCharacter;
		BodyLight = {true, {0.0f, -45.0f}, {0, 0, 0x40, 0x55}, 300.0f};
		for (FPlayerCommand& Command : Commands)
		{
			Command.Countdown = -1;
		}
		for (const auto& [Slot, Window] : CommandWindows)
		{
			Commands[Slot].Window = Commands[Slot].FrogWindow = Window;
		}
	}

	void FRefinedPlayer::Enter(float X, float Y, float Facing, int32 Level, EDifficulty Difficulty)
	{
		EnterLevel(Level, Difficulty);
		// Her POW gauge full, listing the skills the save has her learned.
		ResetGauge();
		Body.Motion.Position = {X, Y};
		Body.Motion.Previous = Body.Motion.Position;
		Body.Motion.ContactFlags |= 1u;
		Body.Ground.FallStartY = -100000.0f;
		FacingX = Facing;
		Sequence.SetStep(0, PlayerAction::Idle);
		Sequence.OnEntry(0, true);
		// The stage's start has her appear; her entrance's request of the idle makes her one of the pool's absorbers.
		bAppeared = true;
		RaiseRipple();
		if (Objects != nullptr)
		{
			Objects->Phozons().AddAbsorber(*this);
		}
	}

	FStatusRules FRefinedPlayer::StatusRules() const
	{
		// Whether the second attack and defence values grow with the level is the player's parameters' choice.
		constexpr std::size_t OffenceGrows = 0x169, ResistanceGrows = 0x16A;
		FStatusRules Rules;
		Rules.bPlayer = true;
		Rules.bOffenceFromLevel = Parameters.Float(OffenceGrows) != 0.0f;
		Rules.bResistanceFromLevel = Parameters.Float(ResistanceGrows) != 0.0f;
		return Rules;
	}

	void FRefinedPlayer::LogicPass(const FPlayerFrameInput& Frame)
	{
		Pending = Frame;
		LogicPass();
	}

	void FRefinedPlayer::LogicPass()
	{
		CommonLogicPass();
	}

	void FRefinedPlayer::CommonLogicPass()
	{
		const FPlayerFrameInput& Frame = Pending;
		Current = &Frame;
		Draws = 0;
		const FLogicalInputs& Inputs = *Frame.Inputs;
		using enum ELogicalInput;
		if (Inputs.Pressed(Right) || Inputs.Pressed(Left) || Inputs.Pressed(Up) || Inputs.Pressed(Down)
			|| Inputs.Pressed(Square) || Inputs.Pressed(Cross))
		{
			Random.Next();
			++Draws;
		}
		if (!Inventory.HasBonus(EquipmentBonus::Overheal))
		{
			KeptHeal = 0;
		}
		// The window for a guard's counter closes.
		if (0 < CounterWindow)
		{
			--CounterWindow;
		}
		if (0 < DropFrames)
		{
			--DropFrames;
		}
		RunChainClock();
		// Each frame forgets which commands were triggered, allowed or set by hand, and the actions allow theirs anew;
		// while the stage is paused about her the commands are read into her buffer instead.
		if (!LogicHeld())
		{
			for (FPlayerCommand& Command : Commands)
			{
				Command.State &= ~(Command::Triggered | Command::Allowed | Command::Manual);
				// The press that worked a switch asks for nothing else.
				if (bSwitchPressed && &Command != &Commands[CommandSlot::Walk])
				{
					Command.State |= Command::Manual;
				}
			}
		}
		else
		{
			ReadCommandsUnderPause();
		}
		bSwitchPressed = false;
		RegenerateGauge();
		if (Body.Ground.VerticalVelocity < 0.0f)
		{
			Body.Ground.FallStartY = -100000.0f;
		}
		AdvanceCharge();
		// Her push box anew each frame, before her action (which may change it for the frame).
		RenewPushShape();
		// Her accessories' pull runs through a strike's stop too (the zones are applied after every object's logic).
		if (Inventory.HasBonus(EquipmentBonus::ItemPull))
		{
			PullAbout();
		}
		// Her curse over, a frog comes back to herself.
		EndLiftedFrogForm();
		if (LogicHeld() || StopTimer >= 1)
		{
			if (!LogicHeld())
			{
				FollowStriker();
			}
			ObjectFlags[1] |= Object1::KeepsFacing;
			Invincibility();
			WarnOfHitPoints();
			AdvanceCommands();
			SumDamage();
			// A coin struck out of a foe comes out through the strike's stop.
			DropStruckCoin();
			AfterLogic();
			RunSkillFlash();
			Current = nullptr;
			return;
		}
		// While she stands, walks or crouches she may drop through her floor, and the frames since her last pickup count
		// down; they end as she rises.
		const uint16 Before = Action();
		if (Before < 17 && ((0x10180u >> Before) & 1u) != 0)
		{
			DropThroughFloor();
			if (0 < PickupTimer)
			{
				--PickupTimer;
			}
		}
		if (Body.Ground.VerticalVelocity < 0.0f)
		{
			PickupTimer = 0;
		}
		ObjectLogic();
		// A heavy accessory keeps her where she is against the force zones.
		if (Inventory.HasBonus(EquipmentBonus::Heavy))
		{
			ObjectFlags[1] |= Object1::Anchored;
		}
		// Nothing strikes or seizes her outside the stage's play, in a scene, at a counter or a table, or with a find to
		// hold up.
		if (!StageInPlay())
		{
			ObjectFlags[0] |= Object::Sixteen | Object::Seventeen | Object::Twenty;
		}
		if (bRewardToHoldUp || static_cast<uint16>(Action() - 90) < 5 || static_cast<uint16>(Action() - 126) < 8)
		{
			ObjectFlags[0] |= Object::Sixteen | Object::Twenty;
		}
		DropStruckCoin();
		// The items about her looked over; the nearest coin within reach she takes by touch.
		PollItems();
		CollectItem(ReachedCoin);
		HoldJumpWhileDropping();
		// The player keeps its facing when a strike knocks it back, and is never left behind by a stage's scroll.
		ObjectFlags[1] |= Object1::KeepsFacing | Object1::NeverLeftBehind;
		FollowThrustGlow();
		// Her charged thrust takes strikes without flinching or being knocked down (or, by the parameters' choice, out
		// of play).
		if (Action() == PlayerAction::ChargedThrust)
		{
			constexpr std::size_t ThrustInvincible = 387;
			if (Parameters.Float(ThrustInvincible) != 0.0f)
			{
				ObjectFlags[0] |= Object::Sixteen;
			}
			else
			{
				ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
			}
		}
		// A dash asked while the stage was paused is taken as the pause ends.
		TakeBufferedCommand();
		Invincibility();
		WarnOfHitPoints();
		AdvanceCommands();
		// Her run-up, as her walk measured it, quickens her pace and her animation (every character but Alice).
		if (Character != PlayerCharacter::Alice)
		{
			SpeedScale = RunScale;
			AnimationRate *= RunAnimationScale;
		}
		SumDamage();
		AfterLogic();
		RunSkillFlash();
		Current = nullptr;
	}

	void FRefinedPlayer::AdvanceCharge()
	{
		// Down and square held together charge the crouching thrust; let go, the charge lasts two frames more.
		const uint16 Number = Action();
		const bool bExcluded = Number == 12 || Number == 103 || (Number == 106 && !Grounded())
			|| static_cast<uint16>(Number - 90) < 5 || static_cast<uint16>(Number - 126) < 8 || HitPoints == 0
			|| !StageInPlay() || Number == PlayerAction::Absorb || Number == PlayerAction::ItemRing;
		if (!Current->Inputs->Held(ELogicalInput::DownSquare) || bExcluded)
		{
			if (0 < ChargeGrace && --ChargeGrace == 0)
			{
				ChargeTicks = 0;
			}
			return;
		}
		const int32 Before = ChargeLevel();
		++ChargeTicks;
		ChargeGrace = 2;
		if (const int32 Level = ChargeLevel(); Before < Level)
		{
			RaiseThrustGlow(Level);
		}
	}

	bool FRefinedPlayer::CanAct() const
	{
		// The statuses' poses, the conversations, the absorb's end, the skill, the item ring and the scenes'.
		const uint16 Number = Action();
		const bool bPosed = Number == 27 || Number == 28 || static_cast<uint16>(Number - 90) < 5 || Number == 121
			|| static_cast<uint16>(Number - 123) < 3 || static_cast<uint16>(Number - 126) < 10;
		return HitPoints != 0 && !bRewardToHoldUp && !bFrogForm && !HasEffect(EffectKind::Small) && HeldBy() == nullptr
			&& !bPosed;
	}

	void FRefinedPlayer::RaiseThrustGlow(int32 Level)
	{
		const int32 Look = CanAct() ? ChargeGlowAnimation(Level) : -1;
		FStageEffect* Glow = Look != -1 ? RaiseOwnEffect(Look) : nullptr;
		if (Glow == nullptr)
		{
			return;
		}
		// Over every lane of the stage, in the characters' view copied there.
		constexpr int32 OverStageView = 39, LingerFrames = 20;
		Glow->View = OverStageView;
		Glow->Layer = 6;
		if (!AbsorbPoints.empty())
		{
			Glow->Place = AbsorbPoints.front()[0];
		}
		if (const std::shared_ptr<FStageEffect> Last = ThrustGlow.lock())
		{
			Last->PlayFrames = LingerFrames;
		}
		ThrustGlow = Glow->weak_from_this();
	}

	void FRefinedPlayer::FollowThrustGlow()
	{
		const std::shared_ptr<FStageEffect> Glow = ThrustGlow.lock();
		if (Glow == nullptr)
		{
			return;
		}
		if (AbsorbPoints.empty() || !CanAct())
		{
			Glow->Flags |= StageEffectFlags::Hidden;
			return;
		}
		Glow->Flags &= ~StageEffectFlags::Hidden;
		Glow->Place = AbsorbPoints.front()[0];
	}

	void FRefinedPlayer::RunActions()
	{
		Sequence.Update([this](ESequencePhase Phase)
		{
			if (Phase == ESequencePhase::Before)
			{
				// At a restaurant's table what her keyframes add lays her parts among the layers, as the table's are; elsewhere it sorts them.
				using namespace Simulation::SpriteFlags;
				const bool bAtTable = static_cast<uint16>(Action() - PlayerAction::Seated) <= PlayerAction::GettingUp - PlayerAction::Seated;
				BodySprite.Flags = bAtTable ? (BodySprite.Flags & ~OffsetDepth) | OffsetPriority : (BodySprite.Flags | OffsetDepth) & ~OffsetPriority;
				// Each frame's strikes carry no attack until the action names one; then her character's own part.
				SetAttack(-1);
				if (Gauge.Power == Gauge.MaxPower)
				{
					ActionFlags |= Action::FullGauge;
				}
				BeforeAction();
			}
			if (Phase == ESequencePhase::Step)
			{
				// Knocked down, she is not stopped by the walls and ceilings that push bodies.
				if (Action() == ObjectAction::Down)
				{
					ObjectFlags[0] |= Object::PassesPushingWalls;
				}
				return StepAction();
			}
			if (Phase == ESequencePhase::After)
			{
				RaiseSlashTrail();
			}
			// The phozons owed are given again after each of her actions but three (123 to 125).
			if (Phase == ESequencePhase::After && static_cast<uint16>(Action() - 123) > 2 && Objects != nullptr)
			{
				Objects->Phozons().RepayDebts();
			}
			// Her accessory that spends her stock for damage takes a phozon of it every interval of the stage's clock.
			if (Phase == ESequencePhase::After && Objects != nullptr && !Objects->Paused()
				&& Inventory.HasBonus(EquipmentBonus::StockDamage))
			{
				constexpr std::size_t SpendInterval = 0x1A7;
				const uint32 Interval = static_cast<uint32>(static_cast<int32>(Parameters.Float(SpendInterval)));
				if (Objects->FrameCount() % Interval == 0 && Stock != 0)
				{
					Stock = std::min(Stock - 1, StockLimit);
				}
			}
			// The skill's shortcut is asked after every action, outside a skill's (or the critical's) busy frames.
			if (Phase == ESequencePhase::After && !LogicHeld() && (ActionFlags & Action::Quiet) == 0
				&& (ActionHistory & Action::Quiet) == 0 && CommandReady(CommandSlot::Skill, 0))
			{
				ClearTriggers();
				Request(PlayerAction::Skill);
			}
			if (Phase == ESequencePhase::After)
			{
				AwaitHoldingUp();
			}
			return true;
		});
	}

	void FRefinedPlayer::RaiseSlashTrail()
	{
		// The blade's trail boxes (kinds 18 and 19) raise its trail once; it is let go when neither is posed.
		constexpr uint32 FirstBox = 18, SecondBox = 19;
		const bool bSecond = SpriteHasBox(BodySprite, SecondBox);
		if (!bSecond && !SpriteHasBox(BodySprite, FirstBox))
		{
			bTrailRaised = false;
			return;
		}
		if (bTrailRaised)
		{
			return;
		}
		bTrailRaised = true;
		constexpr float Spread = 0.17453292f, Pi = 3.1415927f;
		const float Strayed = Combat::RandomBetween(Random, -Spread, Spread);
		if (Objects == nullptr)
		{
			return;
		}
		// It lies along the box's side, from its first corner to its fourth.
		const uint32 Kind = bSecond ? SecondBox : FirstBox;
		const std::array<float, 2> From = BoxCorner(Kind, 0).value_or(Body.Motion.Position);
		const std::array<float, 2> To = BoxCorner(Kind, 3).value_or(From);
		float Turn = From == To ? 0.0f
			: static_cast<float>(Simulation::TableArctangent(To[1] - From[1], To[0] - From[0])) * 9.58738e-05f;
		if (FacingX < 0.0f)
		{
			Turn = Pi - (Strayed - Turn);
		}
		else
		{
			Turn += Strayed;
		}
		// A pair of looks for each character's blade, one for each box.
		int32 Pair = 2;
		switch (Character)
		{
		case PlayerCharacter::Gwendolyn:
		case PlayerCharacter::Cornelius:
			Pair = 0;
			break;
		case PlayerCharacter::Mercedes:
		case PlayerCharacter::Velvet:
			Pair = 1;
			break;
		case PlayerCharacter::Oswald:
			Pair = PoweredUp() ? 3 : 1;
			break;
		default:
			break;
		}
		constexpr int32 FirstTrail = 0x99;
		constexpr std::size_t AcrossScale = 0x158, DownScale = 0x159;
		FStageEffect& Trail = Objects->HitEffects().Make(StageEffectKind::Plain);
		if (const FSpriteAnimationSet* const Common = Objects->EffectAnimations())
		{
			Trail.SetAnimation(*Common, FirstTrail + Pair * 2 + (bSecond ? 1 : 0));
		}
		Trail.Turn = Turn;
		const std::array<float, 2> Way = Simulation::TableWay(GameQuarterSine(), Turn);
		Trail.Speed = {Way[0] * FacingX * DrawScale[0] * 10.0f, Way[1] * FacingX * DrawScale[1] * 10.0f};
		Trail.Scale = {Parameters.Float(AcrossScale) * DrawScale[0], Parameters.Float(DownScale) * DrawScale[1]};
		Trail.Attach(*this, true, -1);
		Trail.Offset = {From[0] - Body.Motion.Position[0], From[1] - Body.Motion.Position[1]};
	}

	void FRefinedPlayer::AdvanceCommands()
	{
		for (FPlayerCommand& Command : Commands)
		{
			Command.TriggeredFor = (Command.State & Command::Triggered) != 0 ? Command.TriggeredFor + 1 : 0;
			Command.CountdownCopy = --Command.Countdown;
		}
		RenewCommands();
		AdvanceSlideRefusal();
	}

	void FRefinedPlayer::RenewCommands()
	{
		const auto Renew = [this](int32 Slot)
		{
			FPlayerCommand& Command = Commands[Slot];
			Command.Repeats = std::min(Command.Window, -1);
		};
		if (Grounded() && Body.Ground.VerticalVelocity >= 0.0f)
		{
			JumpCount = 0;
			Renew(CommandSlot::Jump);
		}
		const bool bStands = Grounded(), bStood = Body.Ground.PreviouslyGrounded;
		// Struck upward from the ground, she may once more in the air; there, not before she has landed.
		const FPlayerCommand& Upward = Commands[CommandSlot::UpAttack];
		if (bStands != bStood || (Upward.Repeats != -1 && (Upward.State & Command::Airborne) == 0 && Action() != PlayerAction::RisingSlash))
		{
			Renew(CommandSlot::UpAttack);
		}
		if (!bStands || bStood)
		{
			return;
		}
		// Landed: but for what the action she lands in counts itself.
		if (Action() != PlayerAction::RunningCharge)
		{
			Renew(CommandSlot::SideAttack);
		}
		if (Action() != PlayerAction::Jump)
		{
			Renew(CommandSlot::Jump);
		}
		if (Action() != PlayerAction::Glide)
		{
			Renew(CommandSlot::Glide);
		}
	}

	void FRefinedPlayer::AdvanceSlideRefusal()
	{
		if (0 < SlideRefused)
		{
			SlideRefused = Current->Inputs->Held(ELogicalInput::Square) ? SlideRefused - 1 : 0;
		}
		else if (Action() == PlayerAction::Dive && Grounded() && !Body.Ground.PreviouslyGrounded)
		{
			SlideRefused = FirstChargeTime();
		}
	}

	void FRefinedPlayer::DropThroughFloor()
	{
		// An item she may take from where she stands is taken instead.
		const bool bTakes = ReachedItem != nullptr && bItemInReach && ReachedItem->IsWorldItem()
			&& static_cast<const FWorldItem*>(ReachedItem)->MayBeTaken();
		if (!Grounded() || !Body.Ground.Contact.RideThrough || bTakes || PickupTimer != 0
			|| ((ActionFlags | ActionHistory) & Action::StaysOnFloor) != 0)
		{
			return;
		}
		const FLogicalInputs& Inputs = *Current->Inputs;
		if (!Inputs.Pressed(ELogicalInput::DropThrough)
			&& !(Settings().Options.bTapDropsThrough && Inputs.Pressed(ELogicalInput::DropByTap)))
		{
			return;
		}
		constexpr int32 HopRefusedFrames = 12;
		bDropping = true;
		ObjectFlags[0] |= Object::NearFallStart;
		Body.Ground.FallStartY = Body.Ground.Contact.Position[1];
		DropFrames = HopRefusedFrames;
		Commands[CommandSlot::Jump].State |= Command::Held;
	}

	void FRefinedPlayer::StayOnFloor()
	{
		ActionFlags |= Action::StaysOnFloor;
	}

	void FRefinedPlayer::HoldJumpWhileDropping()
	{
		if (!bDropping)
		{
			return;
		}
		if (Current->Inputs->Held(ELogicalInput::Jump))
		{
			Commands[CommandSlot::Jump].State |= Command::Held;
		}
		const bool bLanded = Grounded() && !Body.Ground.PreviouslyGrounded;
		if (bLanded || Body.Ground.FallStartY == -100000.0f || Action() == PlayerAction::Glide)
		{
			bDropping = false;
		}
	}

	FStrikeBox FRefinedPlayer::PushBox() const
	{
		return PushShape.At(Body.Motion.Position[0], Body.Motion.Position[1]);
	}

	void FRefinedPlayer::RenewPushShape()
	{
		// A box of its own, from its feet up to its height at the body's scale (a small state shrinks it).
		constexpr float HalfWidth = 32.0f, Height = 150.0f;
		const float Up = DrawScale[1] * -Height;
		PushShape = {-HalfWidth, std::min(Up, 0.0f), HalfWidth, std::max(Up, 0.0f), 0.0f};
	}

	void FRefinedPlayer::HoldOutOfPlayUntilStrike(bool bStarted)
	{
		if (bStarted)
		{
			bStrikePosed = false;
		}
		if (SpriteHasBox(BodySprite, 1))
		{
			bStrikePosed = true;
		}
		if (!bStrikePosed)
		{
			ObjectFlags[0] |= Object::Sixteen;
		}
	}

	void FRefinedPlayer::RestartAction(uint16 Next, int16 Step1, int16 Step2, int16 Step3)
	{
		// A step of -1 is left as it is.
		ClearTriggers();
		Request(Next);
		const int16 Steps[] = {Step1, Step2, Step3};
		for (uint32 Level = 1; Level <= 3; ++Level)
		{
			if (Steps[Level - 1] != -1)
			{
				Sequence.SetStep(Level, Steps[Level - 1]);
			}
		}
	}
}
