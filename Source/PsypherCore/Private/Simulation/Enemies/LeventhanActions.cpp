#include "Simulation/Enemies/Leventhan.h"

#include "Simulation/Enemies/LeventhanParameters.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Shots/LeventhanShots.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = LeventhanParameter;

	namespace
	{
		/** Its attacks: its tail, its kick, its smash, its roll, its somersault, its tackle, its glide. */
		constexpr int32 TailAttack = 0x32A, KickAttack = 0x32B, SmashAttack = 0x32D, RollAttack = 0x32E;
		constexpr int32 SomersaultAttack = 0x330, TackleAttack = 0x331, GlideAttack = 0x32F;
		/** The keyframe event a pose raises as its strike begins. */
		constexpr uint32 StrikeEvent = 1u << 5;
		/** Firing, it is unshaken by strikes (it keeps its action). */
		constexpr uint32 Unshaken = 1u << 8;
		/** It spits its fireball ahead and down. */
		constexpr float FireballDown = 0.9f;
		/** The frames a fireball waits for its shot at most; the frames its swept laser rises at most. */
		constexpr uint32 FireballFrames = 300, SweepRiseFrames = 180;
		/** The slowing of its laser's kickback; of its swept laser's rise and fall. */
		constexpr float LaserKickbackSlowing = 0.01f, SweepFallSlowing = 0.05f;
		/** Its tackle sets off at this share of its facing; its glide comes no nearer the floor than this. */
		constexpr float TackleStart = 0.1f, GlideClearance = 40.0f;
		/** Done climbing from its glide once slower across than this. */
		constexpr float GlideClimbed = 3.0f;
	}

	void FLeventhan::ClassAction(uint16 Number)
	{
		constexpr uint32 Level = 1;
		const bool bBerserk = Current == EState::Berserk;
		const auto Halved = [bBerserk](int32 Frames) { return bBerserk ? Frames / 2 : Frames; };
		const auto AimAtEngaged = [this](bool bLevel)
		{
			if (Engaged != nullptr && Engaged->CanBeTargeted())
			{
				Point = {Engaged->Body.Motion.Position[0],
					bLevel ? Body.Motion.Position[1] : Engaged->Body.Motion.Position[1]};
			}
		};
		bool bDone = false;
		switch (Number)
		{
		case LeventhanAction::LandOrRise:
			switch (Sequence.Steps()[Level])
			{
			case 0:
				Sequence.SetStep(Level, bFlying ? 1 : 2);
				return;
			case 1:
				bDone = LandStep(Level + 1);
				break;
			case 2:
				if (Sequence.Steps()[Level + 1] != 0)
				{
					return;
				}
				if (Sequence.OnEntry(Level + 1, true))
				{
					bFlying = true;
				}
				bDone = FloatToHeight(Height, Level + 2, 0x71);
				break;
			default:
				return;
			}
			break;
		case LeventhanAction::TailSwipe:
			AttackId = TailAttack;
			bDone = AttackSequence(1.0f, Parameters.Float(Parameter::TailSpeed), Parameters.Float(Parameter::TailSlowing),
				Level, 0x21, 0x22, 0x23, -1, -1, false);
			break;
		case LeventhanAction::Kick:
			AttackId = KickAttack;
			bDone = KickStep(Level);
			break;
		case LeventhanAction::Smash:
			AttackId = SmashAttack;
			bDone = SmashStep(Level);
			break;
		case LeventhanAction::Roll:
			AttackId = RollAttack;
			bDone = RollStep(Level, static_cast<uint32>(Halved(Parameters.Int(Parameter::RollWind))));
			break;
		case LeventhanAction::Somersault:
			AttackId = SomersaultAttack;
			bDone = SomersaultStep(Level, static_cast<uint32>(Halved(Parameters.Int(Parameter::SomersaultWind))));
			break;
		case LeventhanAction::Tackle:
			// It keeps its point on its target as it goes.
			AimAtEngaged(false);
			bDone = TackleStep(Level);
			break;
		case LeventhanAction::Fireball:
			bDone = FireballStep(Level);
			break;
		case LeventhanAction::ShortLaser:
		case LeventhanAction::LongLaser:
			bDone = LineLaserStep(Level, Number == LeventhanAction::LongLaser);
			break;
		case LeventhanAction::SweptLaser:
			// Its point across stays on its target, at its own height.
			AimAtEngaged(true);
			bDone = SweptLaserStep(Level);
			break;
		case LeventhanAction::Glide:
			AttackId = GlideAttack;
			bDone = GlideStep(Level);
			break;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	bool FLeventhan::LandStep(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (FloatToHeight(0.0f, Level + 1, 10000))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x70);
			}
			if (AnimationEnded())
			{
				SetVelocity({0.0f, 0.0f});
				bFlying = false;
				return true;
			}
			return false;
		default:
			return false;
		}
	}

	bool FLeventhan::KickStep(uint32 Level)
	{
		const float Root = std::sqrt(FacingX * FacingX + 1.0f);
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Up and back, its wind-up slowed.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x25);
				const float Speed = Parameters.Float(Parameter::KickRise) / Root;
				SetVelocity({Speed * -FacingX, -Speed});
			}
			AnimationRate = Parameters.Float(Parameter::KickRate);
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			// Down ahead at 45 degrees until it lands.
			ObjectFlags[0] |= Object::NoPush;
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x26);
				const float Speed = Parameters.Float(Parameter::KickSpeed) / Root;
				SetVelocity({FacingX * Speed, Speed});
			}
			if (Grounded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			// Landed, a wave runs along the ground ahead.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x28);
				SetVelocity({0.0f, 0.0f});
				constexpr float Step = 320.0f;
				LaunchGroundShot(LeventhanShot::KickWave, Body.Motion.Position, {FacingX, 0.0f}, 0, 1.0f, 100000.0f, Step);
			}
			if (AnimationEnded())
			{
				bFlying = false;
				return true;
			}
			return false;
		default:
			return false;
		}
	}

	bool FLeventhan::RollStep(uint32 Level, uint32 Wind)
	{
		// It steers toward its point all along, slowing but as it rolls.
		bool bSlowing = true;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x2B);
			}
			if (BodySprite.MainTrackTurnedBack() || (BodyEvents.Flags & StrikeEvent) != 0)
			{
				Sequence.NextStep(Level);
			}
			break;
		case 1:
			if (Wind < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			break;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x2C);
			}
			if (WithinReach(Point, true) || (Body.Motion.ContactFlags & (Contact::WallLeft | Contact::WallRight)) != 0)
			{
				Sequence.NextStep(Level);
			}
			bSlowing = false;
			break;
		case 3:
			if (static_cast<uint32>(Parameters.Int(Parameter::RollStop)) < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			break;
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x2D);
			}
			if (AnimationEnded())
			{
				SetVelocity({0.0f, 0.0f});
				return true;
			}
			break;
		default:
			break;
		}
		SteerToward(Point, {Parameters.Float(Parameter::RollSpeed), Parameters.Float(Parameter::RollGain),
			Parameters.Float(Parameter::RollSlowing)}, true, bSlowing);
		return false;
	}

	bool FLeventhan::SomersaultStep(uint32 Level, uint32 Wind)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x79);
			}
			if (!BodySprite.MainTrackTurnedBack())
			{
				return false;
			}
			break;
		case 1:
			if (Sequence.Ages()[Level] <= Wind)
			{
				return false;
			}
			break;
		case 2:
			// Flipped up and back into the air, slowing across.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x7A);
				VelocityX = Parameters.Float(Parameter::SomersaultAcross) * FacingX;
				Body.Ground.VerticalVelocity = -Parameters.Float(Parameter::SomersaultUp);
			}
			ObjectFlags[0] |= Object::NoPush | Object::OwnMotion;
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::SomersaultSlowing));
			if (!AnimationEnded())
			{
				return false;
			}
			break;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x7B);
				bFlying = true;
			}
			ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
			if (AnimationEnded())
			{
				SetVelocity({0.0f, 0.0f});
				return true;
			}
			return false;
		default:
			return false;
		}
		Sequence.NextStep(Level);
		return false;
	}

	bool FLeventhan::TackleStep(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x7C);
			}
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			// Across ever faster, striking, until past its point or there (after its least frames); berserk it rises
			// from its tackle into the air.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x7D);
				VelocityX = FacingX * TackleStart;
			}
			Drag = 0.0f;
			VelocityX = Gain(VelocityX, Parameters.Float(Parameter::TackleGain), Parameters.Float(Parameter::TackleSpeed));
			ObjectFlags[0] |= Object::NoPush;
			AttackId = TackleAttack;
			if (static_cast<uint32>(Parameters.Int(Parameter::TackleFrames)) <= Sequence.Ages()[Level]
				&& (!LiesAhead(Point[0]) || WithinReach(Point)))
			{
				Sequence.SetStep(Level, Current == EState::Berserk ? 4 : 2);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x7E);
			}
			Drag = 0.0f;
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::TackleSlowing));
			if ((BodyEvents.Flags & StrikeEvent) != 0)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({0.0f, 0.0f});
			}
			return AnimationEnded();
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				bFlying = true;
				SetAnimation(0x6A);
			}
			EaseSpeeds(Parameters.Float(Parameter::TackleRiseSlowing));
			if (AnimationEnded())
			{
				SetVelocity({0.0f, 0.0f});
				return true;
			}
			return false;
		default:
			return false;
		}
	}

	bool FLeventhan::FireballStep(uint32 Level)
	{
		const std::array<float, 2> Ahead{FacingX, FireballDown};
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (FloatToHeight(Parameters.Float(Parameter::FireballHeight), Level + 1, 0x31))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({0.0f, 0.0f});
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			// Spat from its mouth as its pose shows it; done once it is in flight (or gone), or after its most frames.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x32);
			}
			if (ShotPointPosed())
			{
				if (const std::optional<std::array<float, 2>> Mouth = BoxCorner(3, 0))
				{
					FireballShot = LaunchShot(LeventhanShot::Fireball, *Mouth, Ahead);
				}
			}
			switch (Sequence.Steps()[Level + 1])
			{
			case 0:
				if (FireballShot != nullptr)
				{
					Sequence.NextStep(Level + 1);
				}
				break;
			case 1:
				if (FireballShot == nullptr || ShotAction::Launch < FireballShot->Action())
				{
					Sequence.NextStep(Level);
				}
				break;
			default:
				break;
			}
			if (FireballFrames <= Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 3:
			// Sent back against its fireball's flight (without one, along its spitting's way), slowing to a stop.
			if (Sequence.OnEntry(Level, true))
			{
				std::array<float, 2> Back = Ahead;
				if (FireballShot != nullptr)
				{
					const std::array<float, 2>& Way = FireballShot->Way();
					const float Length = std::sqrt(Way[1] * Way[1] + Way[0] * Way[0]);
					Back = {0.0f, 0.0f};
					if (1.1920929e-07f <= Length)
					{
						const float Scale = -1.0f / Length;
						Back = {Scale * Way[0], Scale * Way[1]};
					}
				}
				const float Kickback = Parameters.Float(Parameter::FireballKickback);
				const float Length = std::sqrt(Back[0] * Back[0] + Back[1] * Back[1]);
				std::array<float, 2> Speed{0.0f, 0.0f};
				if (1.1920929e-07f <= Length)
				{
					const float Scale = Kickback / Length;
					Speed = {Back[0] * Scale, Back[1] * Scale};
				}
				SetVelocity(Speed);
			}
			{
				const float Slowing = Parameters.Float(Parameter::FireballKickbackSlowing);
				EaseSpeeds(Slowing);
				const float X = VelocityX, Y = Body.Ground.VerticalVelocity;
				if (std::sqrt(X * X + Y * Y) < Slowing)
				{
					SetVelocity({0.0f, 0.0f});
					Sequence.NextStep(Level);
				}
			}
			return false;
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x33);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	void FLeventhan::HoldLaserAtMouth()
	{
		if (LaserShot == nullptr)
		{
			return;
		}
		if (const std::optional<std::array<float, 2>> Mouth = BoxCorner(3, 0))
		{
			LaserShot->Body.Motion.Position = *Mouth;
		}
	}

	bool FLeventhan::LineLaserStep(uint32 Level, bool bLong)
	{
		ObjectFlags[1] |= Unshaken | Object1::Unstoppable;
		const bool bBerserk = Current == EState::Berserk;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// To its target's height (none: its own), no nearer the floor than a little, as its wind-up loops once.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(bLong ? 0x4E : 0x38);
				LaserRise = Body.Motion.Position;
				if (Engaged != nullptr && Engaged->CanBeTargeted())
				{
					LaserRise[1] = Engaged->Body.Motion.Position[1];
				}
				const float Clearance = bLong ? 100.0f : 30.0f;
				LaserRise[1] = std::max(Body.Ground.Contact.Position[1] - Clearance, LaserRise[1]);
			}
			// It stops short as it reaches its move's point, not this one.
			SteerToward(LaserRise, WalkSpeeds(), true, WithinReach(Point, true));
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.NextStep(Level);
			}
			break;
		case 1:
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({0.0f, 0.0f});
			}
			int32 Wait = Parameters.Int(bLong ? Parameter::LongLaserWait : Parameter::ShortLaserWait);
			if (bBerserk)
			{
				Wait /= 2;
			}
			if (static_cast<uint32>(Wait) < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			break;
		}
		case 2:
			// Fired from its mouth as its pose shows it: its length and its stretch a frame (berserk, half as fast again).
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(bLong ? 0x4F : 0x39);
			}
			if (ShotPointPosed())
			{
				if (const std::optional<std::array<float, 2>> Mouth = BoxCorner(3, 0))
				{
					LaserShot = static_cast<FLeventhanLaser*>(LaunchShot(bLong ? LeventhanShot::LongLaser
						: LeventhanShot::Laser, *Mouth, {FacingX, 0.0f}));
					if (LaserShot != nullptr)
					{
						LaserShot->Reach = static_cast<int32>(Parameters.Float(bLong ? Parameter::LongLaserLength
							: Parameter::ShortLaserLength));
						float Stretch = Parameters.Float(bLong ? Parameter::LongLaserStretch : Parameter::ShortLaserStretch);
						if (bBerserk)
						{
							Stretch *= 1.5f;
						}
						LaserShot->Stretch = static_cast<int32>(Stretch);
					}
					Sequence.NextStep(Level);
				}
			}
			break;
		case 3:
			// The long one pushes it back; on once its laser has stretched out.
			if (Sequence.OnEntry(Level, true) && bLong)
			{
				VelocityX = -(Parameters.Float(Parameter::LongLaserKickback) * FacingX);
			}
			if (LaserShot == nullptr || LaserShot->Stretched())
			{
				Sequence.NextStep(Level);
			}
			break;
		case 4:
		{
			// Fired its least frames, then while it faces its target, its most at longest.
			VelocityX = Ease(VelocityX, LaserKickbackSlowing);
			int32 Least = Parameters.Int(bLong ? Parameter::LongLaserLeast : Parameter::ShortLaserLeast);
			if (bBerserk)
			{
				Least /= 2;
			}
			const int32 Most = Parameters.Int(bLong ? Parameter::LongLaserMost : Parameter::ShortLaserMost);
			const uint32 Age = Sequence.Ages()[Level];
			const bool bKeep = Age <= static_cast<uint32>(Least) || !NotFacing(Engaged);
			if (!bKeep || static_cast<uint32>(Most) < Age)
			{
				Sequence.NextStep(Level);
			}
			break;
		}
		case 5:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(bLong ? 0x50 : 0x3A);
				if (LaserShot != nullptr)
				{
					LaserShot->Vanish();
				}
			}
			if (AnimationEnded())
			{
				return true;
			}
			break;
		default:
			break;
		}
		HoldLaserAtMouth();
		return false;
	}

	bool FLeventhan::SweptLaserStep(uint32 Level)
	{
		ObjectFlags[1] |= Unshaken | Object1::Unstoppable;
		// Its laser runs from its mouth along its pose's line, moved on by its own speed.
		std::array<float, 2> Way{}, Start{};
		const bool bAimed = AimAlongBox(3, 0, 3, Way, Start);
		Start = {VelocityX + Start[0], Body.Ground.VerticalVelocity + Start[1]};
		const float Down = Parameters.Float(Parameter::SweepDown);
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			// Up to its height above the floor (or for its most frames), its wind-up played.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x46);
				LaserRise = {Body.Motion.Position[0],
					Body.Ground.Contact.Position[1] - Parameters.Float(Parameter::SweepHeight)};
			}
			const bool bThere = WithinReach(LaserRise, true) || SweepRiseFrames < Sequence.Ages()[1];
			SteerToward(LaserRise, WalkSpeeds(), true, bThere);
			if (bThere && AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			break;
		}
		case 1:
			// Off ahead and down, the laser fired along its line.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x47);
				VelocityX = FacingX * TackleStart;
				Body.Ground.VerticalVelocity = Down;
			}
			VelocityX = Gain(VelocityX, Parameters.Float(Parameter::SweepGain), Parameters.Float(Parameter::SweepAcross));
			Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity, SweepFallSlowing);
			if (!bAimed)
			{
				return false;
			}
			LaserShot = static_cast<FLeventhanLaser*>(LaunchShot(LeventhanShot::Laser, Start, Way));
			Sequence.NextStep(Level);
			break;
		case 2:
		{
			// On across until past its point or nearer it than its nearest range (after its least frames), or its most.
			VelocityX = Gain(VelocityX, Parameters.Float(Parameter::SweepGain), Parameters.Float(Parameter::SweepAcross));
			Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity, SweepFallSlowing);
			ObjectFlags[0] |= Object::NoPush;
			const uint32 Age = Sequence.Ages()[Level];
			bool bKeep = true;
			if (static_cast<uint32>(Parameters.Int(Parameter::SweepLeast)) <= Age)
			{
				bKeep = LiesAhead(Point[0]) && Ranges()[0] < DistanceAcrossTo(Point[0]);
			}
			if (!bKeep || static_cast<uint32>(Parameters.Int(Parameter::SweepMost)) < Sequence.Ages()[Level])
			{
				Sequence.NextStep(Level);
			}
			break;
		}
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x48);
				if (LaserShot != nullptr)
				{
					LaserShot->Vanish();
				}
				Body.Ground.VerticalVelocity = -Down;
			}
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::SweepSlowing));
			Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity, SweepFallSlowing);
			if (AnimationEnded())
			{
				SetVelocity({0.0f, 0.0f});
				return true;
			}
			break;
		default:
			break;
		}
		if (LaserShot != nullptr && bAimed)
		{
			LaserShot->Body.Motion.Position = Start;
			LaserShot->HeadAlong(Way);
		}
		return false;
	}

	bool FLeventhan::GlideStep(uint32 Level)
	{
		ObjectFlags[0] |= Object::NoPush;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (!FloatToHeight(Parameters.Float(Parameter::GlideHeight), Level + 1, 10000))
			{
				return false;
			}
			break;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({0.0f, 0.0f});
				SetAnimation(0x68);
			}
			if (!AnimationEnded())
			{
				return false;
			}
			break;
		case 2:
			// A dive to a little above the floor over its frames; then (weakened, toward its egg) a run along it.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x69);
				const float Drop = std::max(1.0f, HeightAboveFloor() - GlideClearance);
				VelocityX = Parameters.Float(Parameter::GlideDownAcross) * FacingX;
				Body.Ground.VerticalVelocity = Drop / Parameters.Float(Parameter::GlideDownFrames);
			}
			if (static_cast<uint32>(Parameters.Int(Parameter::GlideDownFrames)) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, Current == EState::Weak ? 4 : 3);
			}
			return false;
		case 3:
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				Body.Ground.VerticalVelocity = 0.0f;
			}
			// Running at its egg, it catches it once its strike has made it normal again.
			if (Sequence.Steps()[Level] == 4 && Current == EState::Normal)
			{
				Sequence.SetStep(Level, 5);
				return false;
			}
			VelocityX = Gain(VelocityX, Parameters.Float(Parameter::GlideStayGain),
				Parameters.Float(Parameter::GlideStaySpeed));
			if (LiesAhead(Point[0]))
			{
				return false;
			}
			Sequence.SetStep(Level, 6);
			return false;
		case 5:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x6A);
			}
			EaseSpeeds(Parameters.Float(Parameter::GlideCatchSlowing));
			if (!AnimationEnded())
			{
				return false;
			}
			SetVelocity({0.0f, 0.0f});
			return true;
		case 6:
			// Past its point, it climbs back to its height.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x6B);
				Body.Ground.VerticalVelocity = -(Height / Parameters.Float(Parameter::GlideUpFrames));
			}
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::GlideUpSlowing));
			if (GlideClimbed < std::fabs(VelocityX))
			{
				return false;
			}
			break;
		case 7:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x6C);
			}
			EaseSpeeds(Parameters.Float(Parameter::GlideUpSlowing));
			if (!AnimationEnded())
			{
				return false;
			}
			SetVelocity({0.0f, 0.0f});
			return true;
		default:
			return false;
		}
		Sequence.NextStep(Level);
		return false;
	}

	bool FLeventhan::SmashStep(uint32 Level)
	{
		if (Sequence.OnEntry(Level, true))
		{
			VelocityX = FacingX;
		}
		ObjectFlags[0] |= Object::NoPush;
		return AttackSequence(Parameters.Float(Parameter::SmashRate), Parameters.Float(Parameter::SmashSpeed),
			Parameters.Float(Parameter::SmashSlowing), Level + 1, 0x2E, 0x2F, 0x30, -1, -1, false);
	}

	bool FLeventhan::CounterStep(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			uint16 Next = 4;
			if (bFlying)
			{
				const uint32 Draw = Random.Next() % 3u;
				Next = Draw == 2u ? 3 : (Draw == 1u ? 2 : 1);
				if (Draw == 2u)
				{
					Point = {Body.Motion.Position[0] + Ranges()[1] * FacingX, Body.Motion.Position[1]};
					if (Engaged != nullptr && Engaged->CanBeTargeted() && LiesAhead(Engaged->Body.Motion.Position[0])
						&& DistanceTo(*Engaged) <= Ranges()[2])
					{
						Point = Engaged->Body.Motion.Position;
					}
				}
			}
			Sequence.SetStep(Level, Next);
			return false;
		}
		case 1:
			AttackId = KickAttack;
			return KickStep(Level + 1);
		case 2:
			AttackId = SmashAttack;
			return SmashStep(Level + 1);
		case 3:
			AttackId = RollAttack;
			return RollStep(Level + 1, static_cast<uint32>(Parameters.Int(Parameter::RollWind) / 2));
		case 4:
			AttackId = SomersaultAttack;
			return SomersaultStep(Level + 1, static_cast<uint32>(Parameters.Int(Parameter::SomersaultWind) / 2));
		default:
			return false;
		}
	}
}
