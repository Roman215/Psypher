#include "Simulation/Player/Cornelius.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/PlayerMotion.h"
#include "Simulation/Shots/CorneliusShots.h"

#include <algorithm>

namespace Psypher
{
	using namespace PlayerFlags;
	using namespace PlayerMotion;

	namespace
	{
		namespace Parameter
		{
			/** A parameter that is always 0 (DEBUG.ALL_OFF): the tempest keeps none of his speed across by it. */
			constexpr std::size_t AllOff = 0;
			/** The strike ray: the frames he gathers it, and the frames it is held thrusting him back. */
			constexpr std::size_t StrikeRayGather = 741, StrikeRayStay = 742;
			/** Its thrust back: its first speed, the share of his speed kept a frame, the frames between its renewals
			 * (a least and a spread), the speed each renewal throws him back at. */
			constexpr std::size_t StrikeRayBack = 818, StrikeRayBackKeep = 819, StrikeRayRenewLeast = 820,
				StrikeRayRenewSpread = 821, StrikeRayBackAgain = 822;
			/** How often in a hundred frames the screen flashes under it, and how white. */
			constexpr std::size_t StrikeRayFlashes = 823, StrikeRayWhite = 824;
			/** The brave hurl: the frames its blade grows over, and the scale it grows to. */
			constexpr std::size_t BraveHurlGrowFrames = 657, BraveHurlMost = 658;
			/** The mega spark: its height's change over its least hold; its least and most scale. */
			constexpr std::size_t MegaSparkHeight = 659, MegaSparkLeast = 661, MegaSparkMost = 662;
			/** The tempest: its frames, its blade's scale, its spin's least and most rate, its drift down in the air. */
			constexpr std::size_t TempestFrames = 696, TempestScale = 697, TempestLeastRate = 698,
				TempestMostRate = 699, TempestDrift = 700;
		}

		/** The cast's requests: its wind-up, its release. */
		constexpr int32 WindUpPose = 20049, ReleasePose = 20050;
		/** The step a cast reports the frame its spell is loosed, and the frame it ends. */
		constexpr int32 Loosed = 3, CastEnded = 6;
		/** The box his sword's point is posed by, where his sparks set off from; the box his hand is posed by. */
		constexpr uint32 SwordPoint = 3, Hand = 5;
		/** The tempest's blade fades in over its last second about him. */
		constexpr int32 TempestFadeIn = 60;
	}

	void FCornelius::SparkBolt()
	{
		const int32 Step = CastSpell(1, 0, WindUpPose, ReleasePose, -1, -1);
		if (Step == CastEnded)
		{
			EndAction(0);
			return;
		}
		if (Step == Loosed)
		{
			LooseSparkBall(CorneliusShot::SparkBolt);
			return;
		}
		if (Step < Loosed)
		{
			// He drifts down slowly as he casts, his rise eased.
			Gravity = 0.1f;
			if (Body.Ground.VerticalVelocity < 0.0f)
			{
				Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity, 0.95f);
			}
		}
	}

	void FCornelius::MegaSpark()
	{
		const int32 LeastHold = SkillValue();
		const int32 Step = CastSpell(1, -1, WindUpPose, ReleasePose, -1, LeastHold);
		if (Step == CastEnded)
		{
			EndAction(0);
			return;
		}
		if (Step != Loosed)
		{
			return;
		}
		// Larger the longer its cast was held, up to its most at the least hold.
		const std::array<float, 2> Place = BoxCorner(SwordPoint, 0).value_or(DamageCentre());
		if (FRefinedShot* Spark = LaunchShot(CorneliusShot::MegaSpark, Place, {FacingX, 0.0f}))
		{
			const float Least = Parameters.Float(Parameter::MegaSparkLeast);
			const float Most = Parameters.Float(Parameter::MegaSparkMost);
			const float Scale = std::min(Most,
				Least + ((Most - Least) * static_cast<float>(CastHeld)) / static_cast<float>(LeastHold));
			Spark->SetScale({Scale, Scale});
			const std::array<float, 2> Speed = Spark->Velocity();
			Spark->SetVelocity({Speed[0],
				Parameters.Float(Parameter::MegaSparkHeight) / static_cast<float>(LeastHold) + Speed[1]});
		}
	}

	void FCornelius::BraveHurl()
	{
		constexpr int32 WindUp = 0xA8, Release = 0xA9, FollowThrough = 0xAA;
		const int32 Step = CastSpell(1, 0, WindUp, Release, FollowThrough, -1);
		if (Step == CastEnded)
		{
			EndAction(0);
			return;
		}
		if (Step != Loosed)
		{
			return;
		}
		// His blade sent along the ground, growing each way to its most over its frames.
		if (FRefinedShot* Blade = LaunchShot(CorneliusShot::BraveHurl, Body.Motion.Position, {FacingX, 0.0f}))
		{
			const float Frames = Parameters.Float(Parameter::BraveHurlGrowFrames);
			const float Most = Parameters.Float(Parameter::BraveHurlMost);
			const float Growth = Most / static_cast<float>(static_cast<int32>(Frames));
			Blade->SetGrowth({Growth, Growth}, {Most, Most});
		}
	}

	void FCornelius::StrikeRay()
	{
		if (StrikeRayStep())
		{
			EndAction(0);
		}
	}

	bool FCornelius::StrikeRayStep()
	{
		const uint16 Step = Sequence.Steps()[1];
		// The parameter of the frames a step lasts, for the steps that last a while.
		std::size_t Lasts = 0;
		const auto OffsetTo = [this](std::array<float, 2> Point)
		{
			bRayOffsetKept = true;
			RayOffset = {Point[0] - Body.Motion.Position[0], Point[1] - Body.Motion.Position[1]};
		};
		switch (Step)
		{
		case 0:
			// He gathers it.
			if (Sequence.OnEntry(1, true))
			{
				bRayOffsetKept = false;
				SetAnimation(0x85);
			}
			Lasts = Parameter::StrikeRayGather;
			break;
		case 1:
			// The ray at his hand, held there until his sword's point is posed.
			if (Sequence.OnEntry(1, true))
			{
				if (const std::optional<std::array<float, 2>> At = BoxCorner(Hand, 0))
				{
					if (HeldShot == nullptr)
					{
						HeldShot = LaunchShot(CorneliusShot::StrikeRay, *At, {FacingX, 0.0f});
					}
					OffsetTo(*At);
				}
				SetAnimation(0x86);
			}
			if (const std::optional<std::array<float, 2>> Point = BoxCorner(SwordPoint, 0))
			{
				OffsetTo(*Point);
				if (HeldShot != nullptr)
				{
					HeldShot->Body.Motion.Position = *Point;
				}
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
			break;
		case 2:
		{
			// It thrusts him back, again and again at a drawn pace, the screen flashing by a draw.
			const auto DrawPause = [this]
			{
				const int32 Least = Parameters.Int(Parameter::StrikeRayRenewLeast);
				return Combat::RandomInt(Random, Least, Least + 1 + Parameters.Int(Parameter::StrikeRayRenewSpread));
			};
			if (Sequence.OnEntry(1, true))
			{
				VelocityX = -(Parameters.Float(Parameter::StrikeRayBack) * FacingX);
				if (HeldShot != nullptr)
				{
					HeldShot->Show(0x8B);
				}
				if (Objects != nullptr)
				{
					FStageCameraShake& Shake = Objects->Camera().Sequence.Shake;
					Shake.QueuePreset(ECameraShakeAxis::Vertical, 2);
					Shake.Queue(ECameraShakeAxis::Vertical, {0.0f, 4.0f, 4.0f, 1.0f, 300});
				}
				RayPause = DrawPause();
			}
			else
			{
				const int32 Left = RayPause;
				if (Left == 0)
				{
					VelocityX = -(Parameters.Float(Parameter::StrikeRayBackAgain) * FacingX);
				}
				RayPause = Left - 1;
				if (Left < 1)
				{
					RayPause = DrawPause();
				}
			}
			VelocityX = Keep(VelocityX, Parameters.Float(Parameter::StrikeRayBackKeep));
			Drag = 0.0f;
			// By a draw a frame the screen whitens anew.
			if (static_cast<int32>(Random.Next() % 100u) < Parameters.Int(Parameter::StrikeRayFlashes))
			{
				FlashUnderRay(true);
			}
			Lasts = Parameter::StrikeRayStay;
			break;
		}
		case 3:
			// Its end: the ray let go as his pose plays out.
			if (Sequence.OnEntry(1, true))
			{
				if (HeldShot != nullptr)
				{
					HeldShot->Show(0x8C);
				}
				SetAnimation(0x88);
				FlashUnderRay(false);
			}
			if (AnimationEnded())
			{
				EndHeldShot();
				return true;
			}
			FinishSkill();
			break;
		default:
			break;
		}
		if (Lasts != 0 && static_cast<uint32>(Parameters.Int(Lasts)) <= Sequence.Ages()[1])
		{
			Sequence.SetStep(1, static_cast<uint16>(Step + 1));
		}
		if (HeldShot != nullptr && bRayOffsetKept)
		{
			HeldShot->Body.Motion.Position = {Body.Motion.Position[0] + RayOffset[0],
				Body.Motion.Position[1] + RayOffset[1]};
		}
		return false;
	}

	void FCornelius::FlashUnderRay(bool bWhitens)
	{
		if (Objects != nullptr)
		{
			constexpr int32 Frames = 10;
			const uint8 White = static_cast<uint8>(std::clamp(Parameters.Int(Parameter::StrikeRayWhite), 0, 255));
			RayFlash = Objects->Screens.Fade.Flash(bWhitens ? 0 : White, bWhitens ? White : 0, Frames);
		}
	}

	void FCornelius::EndRayFlash()
	{
		if (RayFlash != 0 && Objects != nullptr)
		{
			Objects->Screens.Fade.EndFlash(RayFlash);
		}
		RayFlash = 0;
	}

	void FCornelius::Thundercloud()
	{
		const int32 Step = CastSpell(1, 0, WindUpPose, ReleasePose, -1, -1);
		if (Step == CastEnded)
		{
			EndAction(0);
			return;
		}
		if (Step != Loosed)
		{
			return;
		}
		// The cloud above him, striking at the skill's pace.
		FRefinedShot* Cloud = LaunchShot(CorneliusShot::Thundercloud,
			{Body.Motion.Position[0] + 0.0f, Body.Motion.Position[1] + -300.0f}, {FacingX, 0.0f});
		if (Cloud != nullptr)
		{
			static_cast<FThundercloud*>(Cloud)->SetBoltPace(SkillValue());
		}
	}

	void FCornelius::PlasmaCircle()
	{
		Bless(1, EffectKind::PlasmaCircle);
	}

	void FCornelius::Tempest()
	{
		ObjectFlags[0] |= Object::OwnMotion | Object::NoPush | Object::Rising;
		VelocityX = Keep(VelocityX, Parameters.Float(Parameter::AllOff));
		if (!Grounded())
		{
			// In the air he hangs, drifting down.
			Gravity = 0.0f;
			Body.Ground.VerticalVelocity = Parameters.Float(Parameter::TempestDrift) * 0.1f
				+ Body.Ground.VerticalVelocity * 0.9f;
			VelocityX = Keep(VelocityX, 0.98f);
		}
		const uint16 Step = Sequence.Steps()[1];
		switch (Step)
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0x93);
			}
			Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			break;
		case 1:
		{
			// His spin quickens; for its last second the blade fades in about him.
			const int32 Frames = Parameters.Int(Parameter::TempestFrames);
			const float Least = Parameters.Float(Parameter::TempestLeastRate);
			const float Most = Parameters.Float(Parameter::TempestMostRate);
			AnimationRate = Least + ((Most - Least) * static_cast<float>(Sequence.Ages()[1])) / static_cast<float>(Frames);
			if (Sequence.Steps()[2] == 1)
			{
				if (Sequence.OnEntry(2, true))
				{
					EndHeldShot();
					HeldShot = LaunchShot(CorneliusShot::Tempest, Body.Motion.Position, {FacingX, 0.0f});
					if (HeldShot != nullptr)
					{
						HeldShot->SetAlpha(0);
					}
				}
				if (HeldShot != nullptr)
				{
					HeldShot->SetAlpha(static_cast<uint8>(static_cast<int32>(
						(static_cast<float>(Sequence.Ages()[2]) * 255.0f) / 60.0f)));
				}
			}
			else if (Sequence.Steps()[2] == 0 && static_cast<uint32>(Frames - TempestFadeIn) <= Sequence.Ages()[1])
			{
				Sequence.SetStep(2, 1);
			}
			FollowHeldShot(Body.Motion.Position);
			if (static_cast<uint32>(Frames) <= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
			break;
		}
		case 2:
			// The blade loosed the way he turns, and let go.
			if (Sequence.OnEntry(1, true))
			{
				FacingX = HeldDirection(FacingX);
				SetAnimation(0x96);
				if (HeldShot != nullptr)
				{
					HeldShot->SetVelocity({FacingX * 6.0f, HeldShot->Velocity()[1]});
					HeldShot->SetSpeeds(3.0f, 0.1f, 6.0f);
					HeldShot->ExpireIn(180);
				}
			}
			if (AnimationEnded())
			{
				HeldShot = nullptr;
				EndAction(0);
			}
			break;
		default:
			break;
		}
		if (HeldShot != nullptr)
		{
			HeldShot->SetScale({Parameters.Float(Parameter::TempestScale), HeldShot->BodyScale()[1]});
		}
	}
}
