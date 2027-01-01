#include "Simulation/Combat/AttachedEffects.h"

#include "Games/RefinedSpriteResource.h"
#include "Simulation/Combat/Buffs.h"
#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Combat/PlasmaCircle.h"
#include "Simulation/Combat/WhipSlam.h"
#include "Simulation/Combat/VelvetMark.h"
#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObject.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/PlayerInventory.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Psypher
{
	namespace
	{
		/** The effect kind of each status, by its number. */
		constexpr int32 StatusEffects[StatusNumber::Count] = {EffectKind::Burn, EffectKind::Freeze, EffectKind::Poison,
			EffectKind::Stun, EffectKind::Curse, EffectKind::Small, EffectKind::Slow, EffectKind::Bound};

		/** Whom a status runs at a pace for: the player, the round's boss, a middle boss, or another. */
		enum EOwnerClass : int32 { Player, RoundBoss, MiddleBoss, Other };

		/** A pace by the owner's class (the player, a middle boss, the round's boss, another), times the difficulty's
		 * rate: the hard ones quicker, Easy slower. */
		float Paced(int32 Class, float ForPlayer, float ForMiddle, float ForRound, float ForOther, EDifficulty Difficulty)
		{
			float Pace = ForOther;
			switch (Class)
			{
			case Player: Pace = ForPlayer; break;
			case MiddleBoss: Pace = ForMiddle; break;
			case RoundBoss: Pace = ForRound; break;
			default: break;
			}
			switch (Difficulty)
			{
			case EDifficulty::Hardest: return Pace * 1.3f;
			case EDifficulty::Hard: return Pace * 1.2f;
			case EDifficulty::Easy: return Pace * 0.8f;
			default: return Pace;
			}
		}

		/** A burn: it hurts its body at its level's interval and burns out quicker the faster its body moves; a body
		 * lying after a down neither hurts nor burns out by moving (unless stunned). */
		class FBurn final : public FAttachedEffect
		{
		public:
			explicit FBurn(FRefinedObject& Owner) : FAttachedEffect(Owner, EffectKind::Burn) {}

		protected:
			void CountDown() override
			{
				AddTime(-((1.0f / 9.0f) * WornRecovery(EquipmentBonus::BurnRecovery)));
			}

			void Step() override
			{
				CountDownToEnd();
				const bool bSeen = OwnerSeen();
				const int32 Size = FlameSize();
				ShowFlames(Size, bSeen);
				if (Owner->Action() == ObjectAction::Down && !Owner->HasEffect(EffectKind::Stun))
				{
					return;
				}
				if (Owner->HoldsEffects())
				{
					return;
				}
				if (bSeen)
				{
					RaiseSmoke(Size);
				}
				const auto [SpeedX, SpeedY] = Owner->Velocity();
				AddTime(-(std::sqrt(SpeedX * SpeedX + SpeedY * SpeedY) * (1.0f / 36.0f)));
				const uint32 Interval = static_cast<uint32>(CombatDifficulty::BurnInterval(Level()));
				if (Owner->Objects != nullptr && Owner->Objects->FrameCount() % Interval == 0)
				{
					Owner->TakeStatusHurt(Hurt());
				}
				// It glows, four frames of every eight, while it is shown.
				if (bSeen && Owner->Objects != nullptr && (Owner->Objects->FrameCount() & 4) == 0)
				{
					Owner->Flash(2, {0xFF, 0x50, 0x00, 0x80}, true);
				}
			}

		private:
			/** Which of the three flames, and of the smokes, by how tall its body's class is. */
			int32 FlameSize() const
			{
				constexpr float Small = 80.0f, Middling = 130.0f;
				const FActorSpawnProperties* Class = RefinedActorSpawnProperties(Owner->ObjectType, Owner->Variant);
				const float Height = Class != nullptr ? Class->Height : 0.0f;
				return Height <= Small ? 0 : Height <= Middling ? 1 : 2;
			}

			void ShowFlames(int32 Size, bool bSeen)
			{
				constexpr int32 Flames = 0x1CA, FadeFrames = 20;
				constexpr std::size_t FlameScale = 0x14B;
				if (LacksLook() && Wear(Flames + Size, true))
				{
					Look->Depth = 1;
				}
				if (Look)
				{
					const float Scale = Owner->Objects->Parameters().Float(FlameScale);
					Look->Scale = {Scale, Scale};
					FadeLook(bSeen, FadeFrames);
				}
			}

			/** A puff every tenth frame, of five looks in turn. */
			void RaiseSmoke(int32 Size)
			{
				constexpr int32 Smoke = 0x1CD, Looks = 5;
				constexpr uint32 Every = 10;
				constexpr std::size_t SmokeScale = 0x14C;
				if (Owner->Objects == nullptr || Owner->Objects->FrameCount() % Every != 0)
				{
					return;
				}
				if (FStageEffect* Puff = Owner->RaiseCommonEffect(Smoke + Size * Looks + Puffs))
				{
					const float Scale = Owner->Objects->Parameters().Float(SmokeScale);
					Puff->Place = Owner->DamageCentre();
					Puff->Depth = 0;
					Puff->Scale = {Scale, Scale};
				}
				Puffs = (Puffs + 1) % Looks;
			}

			int32 Puffs = 0;

			/** A share of its body's most hit points: the player's 1.5%, a round's boss's 0.3%, a middle boss's 0.8%,
			 * another's 2%; the player's by the difficulty's rate. At least one. */
			int32 Hurt() const
			{
				const float Fullest = static_cast<float>(Owner->MostHitPoints());
				float Value = 0.0f;
				switch (OwnerClass(true))
				{
				case Player: Value = Fullest * 0.015f; break;
				case RoundBoss: Value = Fullest * 0.003f; break;
				case MiddleBoss: Value = Fullest * 0.008f; break;
				default: Value = Fullest * 0.02f; break;
				}
				if (Owner->IsPlayer())
				{
					const FCombatSettings& Settings = Owner->CombatSettings();
					Value = Value * CombatDifficulty::StatusDamageRate(Settings.Difficulty, Settings.GameMode, true);
				}
				return static_cast<int32>(std::max(1.0f, Value));
			}
		};

		/** A freeze: its body crawls at level 1 and is frozen solid above it (its object's own rules); a player
		 * struggles out of it, each press shaking her. */
		class FFreeze final : public FAttachedEffect
		{
		public:
			explicit FFreeze(FRefinedObject& Owner) : FAttachedEffect(Owner, EffectKind::Freeze) {}
			~FFreeze() override
			{
				if (Look)
				{
					Look->End();
				}
			}

			void Freed() override { Shatter(); }

		protected:
			void CountDown() override
			{
				AddTime(-(Pace() * WornRecovery(EquipmentBonus::FreezeRecovery)));
			}

			void Step() override
			{
				CountDownToEnd();
				ShowIce();
				if (Owner->IsPlayer() && Struggle(Pace() * 4.5f, true) && Remaining <= 0.0f)
				{
					End();
				}
			}

			void Hold() override
			{
				if (Look && Look->Sprite().ColourFades[0] < 1)
				{
					FadeLook(!Owner->HiddenFromView(), 20);
				}
			}

		private:
			/** The ice about it, solid above level 1, of three sizes by its body's longer side, and as large as that. */
			void ShowIce()
			{
				constexpr int32 SolidIce = 0x1B9, Rime = 0x1BF, NextSize = 2, FadeFrames = 10;
				constexpr std::size_t SmallUpTo = 0x1C3, MiddlingUpTo = 0x1C4, FirstSide = 0x1C5;
				if (!OwnerSeen() || Owner->Objects == nullptr)
				{
					FadeLook(false, FadeFrames);
					return;
				}
				const FRefinedParameters& Parameters = Owner->Objects->Parameters();
				const std::array<float, 2> Place = Owner->Body.Motion.Position;
				const FStrikeBox Box = Owner->Boxes().Kinds[StrikeKind::Body].At(Place[0], Place[1]);
				const float Longer = std::max(Box.X1 - Box.X0, Box.Y1 - Box.Y0);
				const int32 Size = Longer <= Parameters.Float(SmallUpTo) ? 0 : Longer <= Parameters.Float(MiddlingUpTo) ? 1 : 2;
				if ((1 < LevelNow) != (1 < LevelBefore))
				{
					Shatter();
				}
				const float Scale = Longer / Parameters.Float(FirstSide + static_cast<std::size_t>(Size));
				if (LacksLook())
				{
					const int32 Animation = (LevelNow == 1 ? Rime : SolidIce) + Size * NextSize;
					if (Wear(Animation, true))
					{
						SortLookWithOwner();
					}
					WornIce = Animation;
					WornScale = Scale;
				}
				if (Look)
				{
					FadeLook(true, FadeFrames);
					Look->Scale = {Scale, Scale};
				}
			}

			/** The ice bursts: its look gives way to the same ice breaking, loose of the play once the body has fallen. */
			void Shatter()
			{
				if (!Look || Owner->HoldsEffects())
				{
					return;
				}
				Look->End();
				Look.LetGo();
				if (FStageEffect* Broken = Owner->RaiseCommonEffect(WornIce + 1, Owner->HitPoints == 0))
				{
					Broken->AttachAtCentre(*Owner, true, -1);
					Broken->Scale = {WornScale, WornScale};
				}
			}

			int32 WornIce = -1;
			float WornScale = 0.0f;

			float Pace() const
			{
				return Paced(OwnerClass(), 0.41666666f, 0.33333334f, 0.47619048f, 0.23809524f,
					Owner->CombatSettings().Difficulty);
			}
		};

		/** A stun: its body reels (its object's own rules); a player struggles out of it. */
		class FStun final : public FAttachedEffect
		{
		public:
			explicit FStun(FRefinedObject& Owner) : FAttachedEffect(Owner, EffectKind::Stun) {}

		protected:
			void CountDown() override
			{
				AddTime(-Pace());
			}

			void Step() override
			{
				CountDownToEnd();
				ShowStars();
				if (Owner->IsPlayer())
				{
					Struggle(Pace() * 3.5f, false);
				}
			}

		private:
			/** Its body's own look of a stun, at the box its pose has for it and turned as that lies; unseen without one. */
			void ShowStars()
			{
				constexpr uint32 StarsBox = 0xC;
				constexpr float OfACircle = 9.58738e-05f, HalfATurn = 3.1415927f;
				if (LacksLook())
				{
					if (FStageEffect* Raised = Owner->RaiseStunEffect())
					{
						Look.Hold(*Raised);
					}
				}
				if (!Look)
				{
					return;
				}
				PoseOwner();
				const std::optional<std::array<float, 2>> At = Owner->BoxCorner(StarsBox, 0), Along = Owner->BoxCorner(StarsBox, 3);
				const bool bLeft = Owner->Facing() < 0.0f;
				float Angle = 0.0f;
				if (At && Along && *At != *Along)
				{
					Angle = static_cast<float>(Simulation::TableArctangent((*Along)[1] - (*At)[1], (*Along)[0] - (*At)[0])) * OfACircle;
					Angle = bLeft ? -Angle : Angle;
				}
				Look->Place = At.value_or(Owner->Body.Motion.Position);
				Look->Turn = bLeft ? -(Angle + HalfATurn) : Angle;
				Look->Flags = !At || Owner->HiddenFromView() ? Look->Flags | StageEffectFlags::Hidden
					: Look->Flags & ~StageEffectFlags::Hidden;
			}

			float Pace() const
			{
				return Paced(OwnerClass(), 0.47619048f, 0.41666666f, 0.5555556f, 0.2777778f,
					Owner->CombatSettings().Difficulty);
			}
		};

		/** A poison: it hurts its body at its level's interval, shaking it; a crouching player sweats it out faster. */
		class FPoison final : public FAttachedEffect
		{
		public:
			explicit FPoison(FRefinedObject& Owner) : FAttachedEffect(Owner, EffectKind::Poison) {}

		protected:
			void CountDown() override
			{
				AddTime(-((1.0f / 9.0f) * WornRecovery(EquipmentBonus::PoisonRecovery)));
			}

			void Step() override
			{
				CountDownToEnd();
				constexpr int32 Bubbles = 0x1C7;
				if (LacksLook() && Wear(Bubbles, false))
				{
					Look->Flags |= StageEffectFlags::AtBodyTop;
				}
				const int32 Current = Level();
				const uint32 Interval = static_cast<uint32>(static_cast<uint32>(Current - 1) < 3 ? 120 - 30 * (Current - 1) : 15);
				if (Owner->Objects != nullptr && Owner->Objects->FrameCount() % Interval == 0)
				{
					Owner->TakeStatusHurt(Hurt());
					Owner->ShakeFor(10);
					Owner->Flash(20, {0xFF, 0x00, 0xFF, 0x80}, true);
				}
				constexpr uint16 Crouch = 16;
				if (Owner->IsPlayer() && Owner->Action() == Crouch)
				{
					AddTime(-0.5f);
				}
			}

		private:
			/** A share of its body's most hit points: 1% of a round's boss's, 1.5% of a middle boss's, 3% of
			 * another's (the player's too, by the difficulty's rate), at least one. */
			int32 Hurt() const
			{
				const float Fullest = static_cast<float>(Owner->MostHitPoints());
				const auto AtLeastOne = [](float Value) { return Value < 1.0f ? 1.0f : Value; };
				float Value = 0.0f;
				switch (OwnerClass(true))
				{
				case RoundBoss: Value = AtLeastOne(Fullest * 0.01f); break;
				case MiddleBoss: Value = AtLeastOne(Fullest * 0.015f); break;
				default: Value = AtLeastOne(Fullest * 0.03f); break;
				}
				if (Owner->IsPlayer())
				{
					const FCombatSettings& Settings = Owner->CombatSettings();
					Value = Value * CombatDifficulty::StatusDamageRate(Settings.Difficulty, Settings.GameMode, false);
				}
				return static_cast<int32>(std::max(1.0f, Value));
			}
		};

		/** A curse: it wears off over 1800 frames a level (600 for a boss). */
		class FCurse final : public FAttachedEffect
		{
		public:
			explicit FCurse(FRefinedObject& Owner) : FAttachedEffect(Owner, EffectKind::Curse) {}

		protected:
			void CountDown() override
			{
				const int32 Class = OwnerClass();
				AddTime(-((100.0f / (Class == RoundBoss || Class == MiddleBoss ? 600.0f : 1800.0f))
					* WornRecovery(EquipmentBonus::CurseRecovery)));
			}
		};

		/** Bound: held fast in the frozen pose, it wears off at half a frame each frame; a player struggles out of it
		 * a press at a time, each shaking her and drawing which flake of it breaks off. */
		class FBound final : public FAttachedEffect
		{
		public:
			explicit FBound(FRefinedObject& Owner) : FAttachedEffect(Owner, EffectKind::Bound) {}

		protected:
			void CountDown() override
			{
				AddTime(-0.5f);
			}

			void Ending() override
			{
				constexpr int32 BreakingBonds = 0x1F6;
				if (FStageEffect* Broken = Owner->RaiseCommonEffect(BreakingBonds))
				{
					Broken->AttachAtCentre(*Owner, true, -1);
				}
			}

			void Step() override
			{
				constexpr int32 Bonds = 0x1F5, Flakes = 0x1F7;
				const std::array<float, 2> Centre = Owner->DamageCentre();
				CountDownToEnd();
				if (LacksLook() && Wear(Bonds, true))
				{
					SortLookWithOwner();
				}
				if (!Owner->IsPlayer())
				{
					return;
				}
				const int32 Presses = Owner->StrugglePresses();
				if (0 < Presses)
				{
					Owner->ShakeFor(10);
					AddTime(-static_cast<float>(Presses));
					if (Remaining <= 0.0f)
					{
						End();
					}
					constexpr int32 FlakeRank = 6;
					if (FStageEffect* Flake = Owner->RaiseCommonEffect(Flakes + static_cast<int32>(Draw() & 1u)))
					{
						Flake->Layer = FRefinedObject::LaneLayer;
						Flake->Depth = FRefinedObject::RankSortKey(FlakeRank);
						Flake->Place = Centre;
					}
				}
			}
		};

		/** An effect whose time simply runs out, a frame at a time (small, slow, the pain feather's blessing). */
		class FPlainEffect final : public FAttachedEffect
		{
		public:
			FPlainEffect(FRefinedObject& Owner, int32 Kind) : FAttachedEffect(Owner, Kind) {}
		};

		/** The blessing against burn and freeze: it runs its first value's seconds, whatever time it is given. */
		class FWard final : public FAttachedEffect
		{
		public:
			explicit FWard(FRefinedObject& Owner) : FAttachedEffect(Owner, EffectKind::Ward) {}

			void Begin() override
			{
				Remaining = static_cast<float>(static_cast<int32>(Values[0] * 60.0f));
			}
		};

		/** Mercedes's unlimited ammo: it runs its first value's seconds, which is also the most it may run. */
		class FUnlimitedAmmo final : public FAttachedEffect
		{
		public:
			explicit FUnlimitedAmmo(FRefinedObject& Owner) : FAttachedEffect(Owner, EffectKind::UnlimitedAmmo) {}

			void Begin() override
			{
				const int32 Frames = static_cast<int32>(Values[0] * 60.0f);
				Remaining = static_cast<float>(Frames);
				Longest = -1 < Frames ? static_cast<float>(Frames) : 0.0f;
			}
		};
	}

	namespace StatusNumber
	{
		int32 EffectOf(int32 Status)
		{
			return static_cast<uint32>(Status) < static_cast<uint32>(Count) ? StatusEffects[Status] : 0;
		}

		int32 OfEffect(int32 Kind)
		{
			for (int32 Status = 0; Status < Count; ++Status)
			{
				if (StatusEffects[Status] == Kind)
				{
					return Status;
				}
			}
			return -1;
		}
	}

	std::unique_ptr<FAttachedEffect> FAttachedEffect::Make(FRefinedObject& Owner, int32 Kind)
	{
		switch (Kind)
		{
		case EffectKind::Burn: return std::make_unique<FBurn>(Owner);
		case EffectKind::Freeze: return std::make_unique<FFreeze>(Owner);
		case EffectKind::Stun: return std::make_unique<FStun>(Owner);
		case EffectKind::Poison: return std::make_unique<FPoison>(Owner);
		case EffectKind::Curse: return std::make_unique<FCurse>(Owner);
		case EffectKind::Bound: return std::make_unique<FBound>(Owner);
		case EffectKind::Ward: return std::make_unique<FWard>(Owner);
		case EffectKind::PlasmaCircle:
		case EffectKind::SparkCircle:
		case EffectKind::SparkStore:
			return std::make_unique<FPlasmaCircle>(Owner, Kind);
		case EffectKind::UnlimitedAmmo: return std::make_unique<FUnlimitedAmmo>(Owner);
		case EffectKind::VelvetMark: return std::make_unique<FVelvetMark>(Owner);
		case EffectKind::WhipSlam: return std::make_unique<FWhipSlamWatch>(Owner);
		case EffectKind::GuardStrike:
		case EffectKind::MealStrike:
		case EffectKind::VelvetGuardStrike:
		case EffectKind::ComboStrike: return std::make_unique<FStrikeBuff>(Owner, Kind);
		case EffectKind::Revive: return std::make_unique<FReviveEffect>(Owner);
		default:
			if (FTimedBlessing::SecondsValue(Kind) != -1)
			{
				return std::make_unique<FTimedBlessing>(Owner, Kind);
			}
			return std::make_unique<FPlainEffect>(Owner, Kind);
		}
	}

	int32 FAttachedEffect::GlowOf(int32 Kind)
	{
		struct FGlow
		{
			int32 Kind, Animation;
		};
		constexpr FGlow Glows[] = {{EffectKind::Riches, 0x1EB}, {EffectKind::StrikePower, 0x1E2},
			{EffectKind::PowQuicken, 0x1C9}, {0x15, 0x1C8}, {EffectKind::Unseen, 0x1EC}, {EffectKind::Toughness, 0x1E1},
			{0x18, 0x278}, {EffectKind::Antidote, 0x1EA}, {EffectKind::Fortune, 0x1EB}, {EffectKind::Experience, 0x276},
			{0x1C, 0x277}, {EffectKind::IceWard, 0x1E9}, {EffectKind::FireWard, 0x1E8}, {0x21, 0xE3},
			{EffectKind::Ward, 0x1E8}, {EffectKind::AirStrikePower, 0x1EA}, {EffectKind::IcePower, 0x1EC},
			{EffectKind::Shelter, 0x1E9}, {EffectKind::PainFeather, 0x1EC}, {0x2B, 0x276}, {0x2C, 0x277}, {0x2D, 0x278},
			{0x2E, 0x279}, {EffectKind::UnlimitedAmmo, 0x27A}, {0x31, 0x27B}, {EffectKind::March, 0x27B},
			{EffectKind::Decoy, 0x1EC}, {EffectKind::Mark, 0x1C8}};
		const FGlow* const Found = std::ranges::find(Glows, Kind, &FGlow::Kind);
		return Found != std::end(Glows) ? Found->Animation : -1;
	}

	FAttachedEffect::FAttachedEffect(FRefinedObject& InOwner, int32 Kind)
		: Owner(&InOwner), EffectKind(Kind)
	{
		// A bad state runs for no more than three levels; the small state and the effects that are no bad state for
		// as long as they are given.
		const int32 Status = StatusNumber::OfEffect(Kind);
		Longest = Status != -1 && Status != StatusNumber::Small ? 299.0f : 100000.0f;
	}

	FAttachedEffect::~FAttachedEffect()
	{
		if (Look)
		{
			Look->PlayFrames = 1;
		}
	}

	float FAttachedEffect::ShareLeft() const
	{
		return std::numeric_limits<float>::epsilon() <= std::abs(TimeMade) ? Remaining / TimeMade : Remaining;
	}

	int32 FAttachedEffect::Level() const
	{
		return (static_cast<int32>(Remaining) + 99) / 100;
	}

	void FAttachedEffect::LimitTime(float Time)
	{
		Remaining = 0.0f <= Time ? std::min(Longest, Time) : Time;
	}

	void FAttachedEffect::AddTime(float Amount)
	{
		Remaining = std::min(Longest, std::max(0.0f, Amount + Remaining));
	}

	void FAttachedEffect::Logic()
	{
		if (bEnded)
		{
			return;
		}
		// Paused objects hold their effects too, their looks kept with them; so does a player in an event or held, who
		// wears none.
		if (Owner->Objects != nullptr && Owner->Objects->Paused())
		{
			if (Look)
			{
				Look->Follow();
			}
			Hold();
			return;
		}
		LevelBefore = LevelNow;
		LevelNow = Level();
		if (Owner->HoldsEffects())
		{
			if (Look)
			{
				Look->End();
				Look.LetGo();
			}
			Hold();
			return;
		}
		// A blessing glows about its owner's middle, at the glow's own size.
		if (const int32 Glow = GlowOf(EffectKind); Glow != -1 && LacksLook() && Wear(Glow, true))
		{
			Look->Scale = {1.0f, 1.0f};
		}
		Step();
	}

	void FAttachedEffect::End()
	{
		if (bEnded)
		{
			return;
		}
		bEnded = true;
		// Its look fades from now on.
		if (Look)
		{
			Look->PlayFrames = 1;
		}
		Ending();
		Owner->LetGoOf(*this);
	}

	FRefinedShot* FAttachedEffect::LaunchShot(int32 Kind, std::array<float, 2> Place, std::array<float, 2> Direction)
	{
		return Owner->LaunchShot(Kind, Place, Direction);
	}

	FRefinedShot* FAttachedEffect::LaunchGroundShotOf(FRefinedObject& Thrower, int32 Kind, std::array<float, 2> Place,
		std::array<float, 2> Direction)
	{
		return Thrower.LaunchGroundShot(Kind, Place, Direction, 0, 1.0f);
	}

	FStageEffect* FAttachedEffect::RaiseOwnEffectOf(FRefinedObject& Raiser, int32 Animation)
	{
		return Raiser.RaiseOwnEffect(Animation);
	}

	void FAttachedEffect::Step()
	{
		CountDownToEnd();
	}

	void FAttachedEffect::CountDown()
	{
		if (0.0f <= Remaining)
		{
			Remaining = Remaining - 1.0f;
			if (Remaining <= 0.0f)
			{
				Remaining = 0.0f;
			}
		}
	}

	float FAttachedEffect::WornRecovery(int32 Kind) const
	{
		return Owner->HasWornBonus(Kind) ? Owner->WornBonus(Kind) * 0.01f + 1.0f : 1.0f;
	}

	void FAttachedEffect::CountDownToEnd()
	{
		if (0.0f < Remaining)
		{
			CountDown();
		}
		if (Remaining == 0.0f)
		{
			Remaining = 0.0f;
			End();
		}
	}

	bool FAttachedEffect::LacksLook() const { return !Look && !Owner->HoldsEffects(); }

	bool FAttachedEffect::Wear(int32 Animation, bool bAtCentre)
	{
		FStageEffect* Made = Owner->RaiseCommonEffect(Animation);
		if (Made == nullptr)
		{
			return false;
		}
		Look.Hold(*Made);
		if (bAtCentre)
		{
			Made->AttachAtCentre(*Owner, true, -1);
		}
		else
		{
			Made->Attach(*Owner, true, -1);
		}
		return true;
	}

	void FAttachedEffect::SortLookWithOwner()
	{
		Look->Layer = Owner->DrawLayer;
		Look->Depth = FRefinedObject::RankSortKey(Owner->CurrentDrawRank());
	}

	void FAttachedEffect::FadeLook(bool bShown, int32 Frames)
	{
		if (Look)
		{
			Look->FadeColour({255, 255, 255, static_cast<uint8>(bShown ? 255 : 0)}, Frames);
		}
	}

	void FAttachedEffect::PoseOwner() { Owner->BodySprite.Pose(); }

	bool FAttachedEffect::OwnerSeen() const
	{
		return !Owner->HiddenFromView() && !Owner->Boxes().Kinds[StrikeKind::Body].Empty();
	}

	bool FAttachedEffect::Struggle(float Rate, bool bShake)
	{
		const int32 Presses = Owner->StrugglePresses();
		if (Presses < 1)
		{
			return false;
		}
		if (bShake)
		{
			Owner->ShakeFor(10);
		}
		AddTime(-(Rate * static_cast<float>(Presses)));
		return true;
	}

	int32 FAttachedEffect::OwnerClass(bool bHurt) const
	{
		if (Owner->IsPlayer())
		{
			return Player;
		}
		// A few kinds of character are hurt as sparingly as the round's boss.
		const int32 Type = Owner->ObjectType, Variant = Owner->Variant;
		const bool bHurtAsBoss = (Type == 38 && static_cast<uint32>(Variant - 2) < 4u) || (Type == 39 && Variant == 1);
		if (Owner->BossRank() == EBossRank::Round || (bHurt && bHurtAsBoss))
		{
			return RoundBoss;
		}
		return Owner->BossRank() == EBossRank::Middle ? MiddleBoss : Other;
	}

	uint32 FAttachedEffect::Draw() const
	{
		return Owner->Random.Next();
	}
}
