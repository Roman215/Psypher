#include "Simulation/Objects/RefinedObject.h"

#include "Simulation/Objects/Attic.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StagePlaces.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Random/LibraryRandom.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** The landing's drag by size class (0 to 7); a larger class takes 0.1. The game's table holds the fifth and
		 * seventh a step off the floats nearest 0.16 and 0.18. */
		constexpr float LandingDrag[] = {1.0f, 0.1f, 0.1f, 0.1f, 0.15f, 0.160000011f, 0.17f, 0.179999992f};

		constexpr uint32 GuardStance = 1u << 27, OutOfPlay = 1u << 16, NoPush = 1u << 9;

		namespace Parameter
		{
			/** The frames a defeated body lies still, then blinks, before it is gone. */
			constexpr std::size_t LieStill = 0xDB, Blink = 0xDC;
			/** The hit points an enemy's phozon gives back. */
			constexpr std::size_t PhozonHitPoints = 373;
		}
	}

	void FRefinedObject::StandOnStage()
	{
		// The kinds that keep their place: two of the stage's traps and the one beside them. A lying item and a butterfly
		// are only brought within the floors' ends.
		constexpr int32 Trap = 14, BesideTrap = 15, LyingItem = 5, Butterfly = 21;
		const bool bKeepsPlace = ObjectType == BesideTrap || (ObjectType == Trap && (Variant == 0 || Variant == 3));
		const FStageCameraLayout* Stage = StageLayout();
		if (bKeepsPlace || AsEnemy() != nullptr || AsShot() != nullptr || Stage == nullptr || !Stage->Floors
			|| (IsPlayer() && Objects != nullptr && Objects->AgainstLastDragon()))
		{
			return;
		}
		constexpr float Still = 1.1920929e-07f;
		const float Speed = VelocityX * VelocityX + Body.Ground.VerticalVelocity * Body.Ground.VerticalVelocity;
		std::array<float, 2>& Place = Body.Motion.Position;
		const std::array<float, 2> Nearest = Stage->Floors->NearestFloorPlace(StagePlaces::WrapX(Stage, Place[0]), Place[1],
			Stage->Bounds.Bottom);
		const bool bOnFloor = ObjectType != LyingItem && ObjectType != Butterfly && Speed < Still && SetOnFloorAsItAppears();
		Place = {Nearest[0], bOnFloor ? Nearest[1] : Place[1]};
	}

	int32 FRefinedObject::BossGaugeLevel() const
	{
		return Settings().StageMode == AtticBooks::LastBattles ? Settings().StageBattle : Settings().StageLevel;
	}

	void FRefinedObject::Appear()
	{
		bAppeared = true;
		// Its first frame's status: its level's, its hit points full.
		if (bLevelAwaited)
		{
			bLevelAwaited = false;
			EnterLevel(StatusLevel, AwaitedDifficulty);
		}
		RaiseRipple();
		StandOnStage();
		if (Objects != nullptr)
		{
			Objects->SettleAppearing(*this, Body.Motion.Position);
			// A boss takes up a gauge of the in-stage interface, which in its main form scales its hit points: a middle
			// boss's entry by the stage's level, a round boss's by the stage manager's mode and the stage's level (in the
			// last battles, by which of them it is).
			if (EncounterRank != EBossRank::None && !bAsksNoGauge)
			{
				const int32 Kind = EncounterRank == EBossRank::Middle || bMiddleBossGauge ? FBossGauges::MiddleBossKind
					: FBossGauges::RoundBossKind;
				Objects->Gauges().Assign(*this, !bPlainGauge, Kind, BossGaugeLevel(), Settings().StageMode);
			}
		}
		// A round's boss outside the boss rush stays where it fell, in its own colours.
		constexpr int32 BossRushRound = 10;
		if (EncounterRank == EBossRank::Round && Settings().Round != BossRushRound)
		{
			bStaysFelled = true;
			bKeepsColoursFallen = true;
		}
		ClassSetUp();
	}

	void FRefinedObject::IdleAction()
	{
		if (Sequence.OnEntry(0, true))
		{
			ChangeAnimation(10000);
		}
		ObjectFlags[0] |= GuardStance;
		if (IdleStep(1) && IdleFrames == 0)
		{
			EndAction(0);
		}
		if (IdleFrames != 0)
		{
			--IdleFrames;
		}
	}

	void FRefinedObject::RunObjectAction()
	{
		switch (Action())
		{
		case ObjectAction::Idle:
			IdleAction();
			return;
		case ObjectAction::Fall:
			if (FallToLanding(1))
			{
				EndAction(0);
			}
			return;
		case ObjectAction::Flinch:
			FlinchAction();
			return;
		case ObjectAction::Down:
			DownAction();
			return;
		case ObjectAction::GroundSlide:
			GroundSlideAction();
			return;
		case ObjectAction::GetUp:
			GetUpAction();
			return;
		case ObjectAction::Death:
			DeathAction();
			return;
		case ObjectAction::Stunned:
			StunnedAction();
			return;
		case ObjectAction::Frozen:
			FrozenAction();
			return;
		case ObjectAction::Held:
			HeldAction();
			return;
		case ObjectAction::HeldFlinch:
			HeldFlinchAction();
			return;
		default:
			return;
		}
	}

	bool FRefinedObject::PlayToEnd(uint32 Level, int32 Animation)
	{
		if (Animation < 0 || (9999 < Animation && MapAnimation(Animation) == -1))
		{
			return true;
		}
		if (Sequence.OnEntry(Level, true))
		{
			ChangeAnimation(Animation);
		}
		return AnimationEnded() || BodySprite.MainTrackTurnedBack();
	}

	bool FRefinedObject::OrderJump(std::array<float, 2> Speed)
	{
		JumpLaunch = Speed;
		Request(ObjectAction::Jump);
		return true;
	}

	bool FRefinedObject::JumpAction()
	{
		constexpr uint32 Level = 1;
		constexpr float Epsilon = 1.1920929e-07f;
		const auto Moving = [this]
		{
			return Epsilon <= VelocityX * VelocityX + Body.Ground.VerticalVelocity * Body.Ground.VerticalVelocity;
		};
		ObjectFlags[0] |= Object::OwnMotion;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				if (Moving() && VelocityX != 0.0f)
				{
					FacingX = VelocityX < 0.0f ? -1.0f : 1.0f;
				}
				SetAnimation(10016);
			}
			if (AnimationEnded())
			{
				SetVelocity(JumpLaunch);
				if (!Moving())
				{
					SetVelocity({FacingX * 10.0f, -20.0f});
				}
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(10017);
			}
			if (0.0f <= Body.Ground.VerticalVelocity)
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			return FallToLanding(Level + 1, MapAnimation(10018), MapAnimation(10020));
		default:
			return false;
		}
	}

	bool FRefinedObject::FallToLanding(uint32 Level)
	{
		return FallToLanding(Level, MapAnimation(10019), MapAnimation(10020));
	}

	bool FRefinedObject::FallToLanding(uint32 Level, int32 Falling, int32 Landing)
	{
		ObjectFlags[0] &= ~Object::Floating;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(Falling < 0 ? MapAnimation(10000) : Falling);
			}
			if (!Grounded())
			{
				ObjectFlags[0] |= Object::Rising;
				return false;
			}
			Sequence.SetStep(Level, 1);
			return false;
		}
		case 1:
		{
			const int32 Class = WeightClass();
			Drag = static_cast<uint32>(Class) < 8 ? LandingDrag[Class] : 0.1f;
			ObjectFlags[0] |= Object::Landing;
			if (Sequence.OnEntry(Level, true))
			{
				if (Landing < 0)
				{
					return true;
				}
				SetAnimation(Landing);
			}
			return AnimationEnded();
		}
		default:
			return false;
		}
	}

	bool FRefinedObject::FadeSprite(int32 Step)
	{
		uint8& Alpha = BodySprite.Colours[0].A;
		const int32 Next = static_cast<int32>(Alpha) + Step;
		if (0 <= Next && Next <= 255)
		{
			Alpha = static_cast<uint8>(Next);
			return false;
		}
		Alpha = static_cast<uint8>(std::clamp(Next, 0, 255));
		return true;
	}

	bool FRefinedObject::CommandWindowOpen() const
	{
		const uint32 Contacts = Body.Motion.ContactFlags;
		if ((Contacts & Contact::Restricted) != 0 || (ObjectFlags[0] & Object::Landing) != 0)
		{
			return (Contacts & Contact::CancelWindow) != 0;
		}
		return true;
	}

	void FRefinedObject::FlinchAction()
	{
		if (Sequence.OnEntry(0, true))
		{
			FlinchBegun();
			ChangeAnimation(10001);
		}
		if (IdleFrames != 0)
		{
			--IdleFrames;
		}
		Drag = 0.1f;
		ObjectFlags[0] |= Object::OwnMotion;
		if ((ObjectFlags[0] & Object::Floating) != 0)
		{
			VelocityX = Ease(VelocityX, 0.1f, 0.0f);
			Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity, 0.9f, 0.0f);
		}
		// It ends once its animation has ended or its main track looped; in the air, at its window.
		if (!AnimationEnded() && !BodySprite.MainTrackTurnedBack())
		{
			if (Grounded() || (Body.Motion.ContactFlags & Contact::CancelWindow) == 0)
			{
				return;
			}
		}
		else
		{
			VelocityX = 0.0f;
			if ((ObjectFlags[0] & Object::Floating) != 0)
			{
				Body.Ground.VerticalVelocity = 0.0f;
			}
		}
		EndAction(0);
	}

	bool FRefinedObject::GuardKnockbackAction()
	{
		constexpr std::size_t GuardHold = 0xF6;
		GuardTimer = static_cast<int32>(Parameters.Float(GuardHold));
		Drag = 0.05f;
		ObjectFlags[0] |= Object::Guarding;
		if ((ObjectFlags[0] & Object::Floating) != 0)
		{
			// Keep the slide, still the bounce; a speed already still is made a plain zero.
			KeepSpeedAcross(1.0f, 0.0f);
			float& Vertical = Body.Ground.VerticalVelocity;
			Vertical = 0.0f < std::fabs(Vertical) ? Vertical * 0.1f : 0.0f;
			Gravity = 0.07f;
		}
		bool bDone = false;
		if (Sequence.OnEntry(1, true))
		{
			const int32 Pose = MapAnimation(Grounded() ? 10033 : 10044);
			if (Pose < 0)
			{
				bDone = true;
			}
			else
			{
				SetAnimation(Pose);
			}
		}
		if (bDone || AnimationEnded())
		{
			SetAnimation(MapAnimation(10033));
			Request(ObjectAction::Guard);
			return true;
		}
		return false;
	}

	void FRefinedObject::HeldAction()
	{
		ObjectFlags[0] |= 1u << 14;
		if (Sequence.OnEntry(0, true))
		{
			SetAnimation(10050);
		}
	}

	void FRefinedObject::HeldFlinchAction()
	{
		if (Sequence.OnEntry(0, true))
		{
			SetAnimation(0 <= MapAnimation(10051) ? 10051 : 10050);
		}
		if (AnimationEnded())
		{
			Request(ObjectAction::Held);
		}
	}

	void FRefinedObject::StunnedAction()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		// A floater stunned in the air falls down instead, unless its class keeps it aloft.
		if (FallsStunnedAloft() && (ObjectFlags[0] & Object::Floating) != 0 && !Grounded())
		{
			KnockDown(-FacingX, 0, nullptr);
			Sequence.StopRepeating = true;
			return;
		}
		// It staggers into its reeling (10058), reels (10059) while the stun lasts, and comes round (10060).
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				const int32 Pose = MapAnimation(10058);
				if (Pose < 0)
				{
					Sequence.SetStep(1, 1);
					return;
				}
				SetAnimation(Pose);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 1);
			}
			break;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				const int32 Pose = MapAnimation(10059);
				SetAnimation(Pose == -1 ? MapAnimation(10000) : Pose);
			}
			if (!HasEffect(EffectKind::Stun))
			{
				Sequence.SetStep(1, 2);
			}
			break;
		case 2:
			if (Sequence.OnEntry(1, true))
			{
				const int32 Pose = MapAnimation(10060);
				if (Pose < 0)
				{
					EndAction(0);
					return;
				}
				SetAnimation(Pose);
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	void FRefinedObject::FrozenAction()
	{
		ObjectFlags[1] |= Object1::KeepsFacing;
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			const int32 Pose = MapAnimation(10061);
			SetAnimation(Pose == -1 ? MapAnimation(10000) : Pose);
		}
		// Encased while frozen solid, stunned or bound; let go, it falls into a down off the ground, or goes on.
		const bool bHeld = 1 < FreezeLevel() || HasEffect(EffectKind::Stun) || HasEffect(EffectKind::Bound);
		if (bHeld)
		{
			return;
		}
		if (!Grounded())
		{
			SetUpDown(FacingX, {VelocityX, Body.Ground.VerticalVelocity});
			return;
		}
		EndAction(0);
	}

	void FRefinedObject::DeathAction()
	{
		ObjectFlags[0] |= NoPush | OutOfPlay | Object::OwnMotion;
		ObjectFlags[0] &= ~Object::Floating;
		if (Sequence.OnEntry(0, true))
		{
			OnDeath();
			if (const FRefinedObject* Felling = Objects != nullptr ? Objects->Player() : nullptr)
			{
				Objects->Trophies.FellFoe(Settings().Round, static_cast<const FRefinedPlayer*>(Felling)->Character, ObjectType, Variant);
			}
			if (!IsPlayer() && Group != 1)
			{
				const int32 Count = bReleasesNoPhozons ? 0 : PhozonCount();
				ReleasePhozons(1.0f, Count, Count, nullptr, true);
				// A round's boss gave its drops as it was felled, but in the tenth round.
				if (!Body.Drops.RoundClearBoss || Settings().Round == 10)
				{
					PrepareDropRelease();
				}
				// A kill scores the stage's player.
				if (FRefinedObject* Player = Objects != nullptr && TakesPart() && !bScoresNothing
					? Objects->Player() : nullptr)
				{
					Player->ScoreDefeat(*this);
				}
			}
			VelocityX = 0.0f;
			Body.Ground.VerticalVelocity = 0.0f;
		}
		if (DeathSequence(1))
		{
			EndTask();
		}
	}

	void FRefinedObject::ReleasePhozons(float Scale, int32 Least, int32 Most, const std::array<float, 2>* Place,
		bool bGlow, bool bSeedsFirst)
	{
		if (Most <= 0)
		{
			return;
		}
		const int32 Low = std::min(Least, Most);
		const int32 Count = Low + static_cast<int32>(Random.Next() % static_cast<uint32>(Most + 1 - Low));
		for (int32 Index = 0; Index < Count && Objects != nullptr; ++Index)
		{
			FPhozon* Phozon = Objects->Phozons().Take(EPhozonOwner::Enemy, true);
			if (Phozon == nullptr)
			{
				continue;
			}
			Phozon->Place = Place != nullptr ? *Place : DamageCentre();
			Phozon->Speed[0] = (static_cast<float>(Objects->LibraryRandom().Next() & 7u) + -3.5f) * Scale
				+ Phozon->Speed[0];
			Phozon->Speed[1] = Phozon->Speed[1] - (Scale + Scale);
			Phozon->AbsorbWait = 20;
			Phozon->bSeedsFirst = bSeedsFirst;
			if (bGlow)
			{
				RaisePhozonGlow(Phozon->Place);
			}
		}
	}

	void FRefinedObject::RaisePhozonGlow(std::array<float, 2> Place)
	{
		constexpr int32 FirstGlow = 0x196;
		const int32 Look = FirstGlow + static_cast<int32>(Random.Next() & 3u);
		if (FStageEffect* Glow = RaiseCommonEffect(Look))
		{
			Glow->Place = Place;
		}
	}

	FStageEffect* FRefinedObject::RaiseAfterImage(uint32 Frame, int32 Every, int32 Frames, int32 FadeFrames, uint32 Colour,
		bool bUnheld)
	{
		if (BodySprite.Animation < 0 || (ObjectFlags[2] & Object2::Hidden) != 0 || Objects == nullptr)
		{
			return nullptr;
		}
		if (0 < Every && Frame % static_cast<uint32>(Every) != 0)
		{
			return nullptr;
		}
		FStageEffects& Manager = bUnheld ? Objects->HitEffects() : Objects->Effects();
		FStageEffect& Image = Manager.Make(StageEffectKind::Plain);
		Image.SetAnimation(Animations, BodySprite.Animation);
		Image.StartTime = BodySprite.Time;
		Image.Layer = DrawLayer;
		Image.Place = DrawnPlace();
		Image.Depth = RankSortKey(CurrentDrawRank()) - 1;
		Image.Direction = {FacingX, 0.0f};
		Image.Turn = DrawTurn;
		Image.Scale = DrawScale;
		Image.PlayFrames = Frames;
		Image.FadeFrames = FadeFrames;
		Image.Colour = Colour;
		Image.Flags |= StageEffectFlags::Unstepped;
		return &Image;
	}

	FStageEffect* FRefinedObject::RaiseCommonEffect(int32 Animation, bool bUnheld)
	{
		if (Objects == nullptr)
		{
			return nullptr;
		}
		FStageEffects& Manager = bUnheld ? Objects->HitEffects() : Objects->Effects();
		FStageEffect& Effect = Manager.MakeCommon(StageEffectKind::Plain, Animation, DrawnPlace());
		Effect.Direction = {FacingX, 0.0f};
		Effect.Scale = DrawScale;
		return &Effect;
	}

	FStageEffect* FRefinedObject::RaiseOwnEffect(int32 Animation, bool bUnheld)
	{
		if (Objects == nullptr)
		{
			return nullptr;
		}
		FStageEffects& Manager = bUnheld ? Objects->HitEffects() : Objects->Effects();
		FStageEffect& Effect = Manager.Make(StageEffectKind::Plain);
		Effect.SetAnimation(Animations, Animation);
		Effect.Layer = 4;
		Effect.Place = DrawnPlace();
		Effect.Direction = {FacingX, 0.0f};
		Effect.Scale = DrawScale;
		return &Effect;
	}

	std::array<float, 2> FRefinedObject::AbsorbPoint(const FPhozon&) const
	{
		constexpr uint32 AbsorbBox = 0x10;
		return BoxCorner(AbsorbBox, 0).value_or(DamageCentre());
	}

	void FRefinedObject::TakePhozon(FPhozon& Phozon)
	{
		PhozonsTaken = std::max(0, PhozonsTaken + 1);
		// A sparkle where it was taken, and with it its sound and the phozon's glow.
		constexpr int32 TakenSound = 100110;
		if (Objects != nullptr && Objects->Sparkles().Request(Phozon.Place))
		{
			PlaySound(TakenSound);
			RaisePhozonGlow(Phozon.Place);
		}
	}

	int32 FRefinedObject::PhozonHeal() const
	{
		// The game's mode 2 always gives back a tenth of three tenths of its most; Easy does so while it is below
		// three tenths of it, the parameter's otherwise; Normal the parameter's; the hard difficulties none.
		const FCombatSettings& Rules = Settings();
		const float Recovered = static_cast<float>(Parameters.Int(Parameter::PhozonHitPoints));
		const auto Share = [this] { return HitPointShare(); };
		if (Rules.GameMode != 2)
		{
			if (Rules.Difficulty == EDifficulty::Hard || Rules.Difficulty == EDifficulty::Hardest)
			{
				return 0;
			}
			if (Rules.Difficulty != EDifficulty::Easy || 0.3f < Share())
			{
				return static_cast<int32>(Recovered);
			}
		}
		return static_cast<int32>(static_cast<float>(MostHitPoints()) * 0.3f * 0.1f);
	}

	bool FRefinedObject::DeathSequence(uint32 Level)
	{
		const uint16 Step = Sequence.Steps()[Level];
		const uint32 Age = Sequence.Ages()[Level];
		switch (Step)
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				// A body already falling down keeps that animation; any other plays its death.
				if (BodySprite.Animation == MapAnimation(10028))
				{
					Sequence.SetStep(Level, 1);
					return false;
				}
				const int32 Death = MapAnimation(10030);
				if (Death < 0)
				{
					Sequence.SetStep(Level, 3);
					return false;
				}
				SetAnimation(Death);
			}
			// Until its animation marks its end, or its main track turns back.
			if (AnimationEnded() || BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			// A body that stays felled lies here for good.
			if (bStaysFelled)
			{
				return false;
			}
			if (VanishesAtOnce())
			{
				Sequence.SetStep(Level, 3);
				return false;
			}
			if (static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::LieStill))) < Age)
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			// It blinks before it is gone.
			if ((Age & 2u) != 0)
			{
				ObjectFlags[2] |= Object2::Hidden;
			}
			if (static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::Blink))) < Age)
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		default:
			return true;
		}
	}
}
