#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/Cornelius.h"
#include "Simulation/Player/Gwendolyn.h"
#include "Simulation/Player/Mercedes.h"
#include "Simulation/Player/Oswald.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/Velvet.h"
#include "Simulation/Shots/MercedesShots.h"

#include <vector>

namespace Psypher
{
	using namespace PlayerFlags;

	namespace
	{
		namespace Parameter
		{
			/** Brionac's bolts: how many, the frames before the first, the frames between. */
			constexpr std::size_t BrionacBolts = 0x3BC, BrionacWait = 0x3BD, BrionacInterval = 0x3BE;
		}

		/** Her body's keyframe events: what Dainsleif's blows are struck at, and where its darkness falls. */
		constexpr uint32 BlowEvent = 1u << 2, DarknessEvent = 1u << 5;

		std::array<float, 2> MiddleOfView(const FStageCameraTask& Camera)
		{
			return {(Camera.Left() + Camera.Right()) * 0.5f, (Camera.Top() + Camera.Bottom()) * 0.5f};
		}
	}

	void FGwendolyn::FinishingArt()
	{
		enum : uint16 { Calling, FirstFilm, SecondFilm, ThirdFilm, FourthFilm, Striking, Landing };
		HoldForArt();
		const uint16 Step = Sequence.Steps()[1];
		if (Step == Calling)
		{
			if (Sequence.OnEntry(1, true))
			{
				bArtSkipped = false;
				BeginArt();
				ChangeAnimation(0xDE);
			}
			if (AnimationEnded() || bArtSkipped)
			{
				Sequence.SetStep(1, FirstFilm);
			}
		}
		else if (Step <= Striking)
		{
			if (Objects != nullptr)
			{
				Objects->Screens.bCockpitAwayNow = true;
			}
			if (Sequence.OnEntry(1, true))
			{
				if (Step == Striking)
				{
					bArtSkipped = false;
					HoldSoundEffects(false);
					SetAnimation(0xE4);
					StrikeAllFoes();
				}
				PlayFilm(ArtFilm, 0xDF + Step - FirstFilm);
				// The middle films are seen through a frame that moves over them.
				if (SecondFilm <= Step && Step <= FourthFilm)
				{
					PlayFilm(ArtSecond, 0xE5 + Step - SecondFilm);
				}
			}
			if (FilmOver(ArtFilm) || (Step != Striking && bArtSkipped))
			{
				EndFilm(ArtSecond);
				EndFilm(ArtFilm);
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
		}
		else if (Step == Landing)
		{
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(0xE4);
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
		}
		// She hangs where she is through it all, until she may be asked for something else as she comes out of it.
		if (Sequence.Steps()[1] < Striking || (Body.Motion.ContactFlags & Contact::CancelWindow) == 0)
		{
			ReadArtSkip();
			HangForArt();
			if (Objects != nullptr)
			{
				Objects->Camera().Sequence.Frozen = true;
			}
			CameraTracking.Offset = {};
			ObjectFlags[0] |= Object::NoPush | Object::TwentyFour;
			ObjectFlags[2] |= Object2::Shadowless;
			Drag = Gravity = 0.0f;
			PauseObjects();
		}
		else
		{
			FinishSkill();
		}
		FitFilms(ArtSecond);
	}

	void FGwendolyn::StrikeAllFoes()
	{
		if (Objects == nullptr)
		{
			return;
		}
		constexpr int32 Blow = 0x2F1;
		// Those about now: what they loose or leave as they fall is not struck.
		const std::vector<FRefinedObject*> Bodies(Objects->Objects().begin(), Objects->Objects().end());
		for (FRefinedObject* Foe : Bodies)
		{
			if (Foe != this && (Foe->AsShot() != nullptr || Foe->IsEnemy()) && Foe->Group != Group)
			{
				FHitRecord Hit;
				Hit.Attack = Blow;
				Hit.Attacker = this;
				Foe->TakeHit(Hit);
			}
		}
	}

	void FCornelius::Caladbolg()
	{
		constexpr uint16 LastSlash = 4;
		HoldForArt();
		HangForArt();
		PauseObjects();
		ObjectFlags[0] |= Object::TwentyFour;
		Drag = Gravity = 0.0f;
		const uint16 Step = Sequence.Steps()[1];
		if (LastSlash < Step)
		{
			return;
		}
		SetAttack(Step == LastSlash ? 0x17A : 0x179);
		if (Step != 0 && (Body.Motion.ContactFlags & Contact::SecondWindow) != 0)
		{
			Body.Motion.ContactFlags &= ~Contact::SecondWindow;
			if (Objects != nullptr)
			{
				Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, Step == LastSlash ? 2 : 1);
			}
		}
		if (Sequence.OnEntry(1, true))
		{
			if (Step == 0)
			{
				BeginArt();
				PutCockpitAway(true);
			}
			SetAnimation(0xBC + Step);
		}
		if (!AnimationEnded())
		{
			return;
		}
		if (Step != LastSlash)
		{
			Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			return;
		}
		PutCockpitAway(false);
		HoldSoundEffects(false);
		EndAction(0);
	}

	void FMercedes::Brionac()
	{
		HoldForArt();
		if (Sequence.Steps()[1] == 1)
		{
			PutCockpitAway(false);
			EndAction(0);
			return;
		}
		PauseObjects();
		if (Sequence.OnEntry(1, true))
		{
			PutCockpitAway(true);
			SetAnimation(Grounded() ? 0xCC : 0xCD);
		}
		if (PlayBrionac())
		{
			Sequence.SetStep(1, 1);
		}
	}

	bool FMercedes::PlayBrionac()
	{
		enum : uint16 { Drawing, Loosing, Falling };
		const uint16 Step = Sequence.Steps()[2];
		if (Sequence.OnEntry(2, true))
		{
			switch (Step)
			{
			case Drawing:
				bArtSkipped = false;
				BeginArt();
				PlayFilm(ArtFilm, 0xDE);
				break;
			case Loosing:
				PlayFilm(ArtSecond, 0xDF);
				PlayFilm(ArtFilm, 0xE1);
				break;
			case Falling:
				PlayFilm(ArtFilm, 0xE0);
				RainBrionac();
				break;
			default:
				break;
			}
		}
		if (FilmOver(ArtFilm) || bArtSkipped)
		{
			EndFilm(ArtSecond);
			EndFilm(ArtFilm);
			if (Step == Falling)
			{
				bArtSkipped = false;
				HoldSoundEffects(false);
				return true;
			}
			Sequence.NextStep(2);
		}
		if (Sequence.Steps()[2] != Falling)
		{
			ReadArtSkip();
		}
		FitFilms(ArtFilm);
		return false;
	}

	void FMercedes::RainBrionac()
	{
		if (Objects == nullptr)
		{
			return;
		}
		// Anywhere across the view, on the floor under her, one after another.
		const FStageCameraTask& Camera = Objects->Camera();
		for (int32 Bolt = 0; Bolt < Parameters.Int(Parameter::BrionacBolts); ++Bolt)
		{
			const float Across = static_cast<float>(Combat::RandomInt(Random, static_cast<int32>(Camera.Left()),
				static_cast<int32>(Camera.Right())));
			LaunchShot(MercedesShot::Brionac, {Across, FloorHeightAt({Across, Body.Motion.Position[1]})}, {FacingX, 0.0f},
				Parameters.Int(Parameter::BrionacWait) + Parameters.Int(Parameter::BrionacInterval) * Bolt);
		}
	}

	void FOswald::Dainsleif()
	{
		enum : uint16 { Called, CallingBack, Gathering, Vanishing, FirstBlow, SecondBlow, ThirdBlow, Falling, Landed, LettingGo, Fading };
		if (Objects == nullptr)
		{
			EndAction(0);
			return;
		}
		HoldForArt();
		HangForArt();
		PauseObjects();
		FStageCameraTask& Camera = Objects->Camera();
		Camera.Sequence.Frozen = true;
		CameraTracking.Offset = {};
		ObjectFlags[0] |= Object::NoPush;
		ObjectFlags[2] |= Object2::Shadowless;
		const std::array<float, 2> Middle{Camera.Pose().X, Camera.Pose().Y};
		const uint16 Step = Sequence.Steps()[1];
		if (CallingBack <= Step && Step <= ThirdBlow)
		{
			VelocityX = 0.0f;
			Body.Ground.VerticalVelocity = 0.0f;
			Gravity = 0.0f;
		}
		switch (Step)
		{
		case Called:
			if (Sequence.OnEntry(1, true))
			{
				bUncarried = true;
				Camera.Sequence.ResumePlayerFollow(CameraTarget());
			}
			HoldSoundEffects(true);
			PutCockpitAway(true);
			bArtPowered = PoweredUp();
			Sequence.SetStep(1, bArtPowered ? Gathering : CallingBack);
			break;
		case CallingBack:
			if (Sequence.OnEntry(1, true))
			{
				EndDarkness();
			}
			if (CallBerserkBack())
			{
				Sequence.SetStep(1, Vanishing);
			}
			if (Darkness == nullptr && (BodyEvents.Flags & DarknessEvent) != 0)
			{
				LooseDarkness(Middle);
			}
			break;
		case Gathering:
			if (Sequence.OnEntry(1, true))
			{
				EndDarkness();
			}
			GatherDarkness(Middle);
			break;
		case Vanishing:
			if (Sequence.OnEntry(1, true))
			{
				if (FStageEffect* Effect = RaiseOwnEffect(0x16B, true))
				{
					Effect->Place = Body.Motion.Position;
				}
				SetAnimation(0x169);
			}
			if (AnimationEnded())
			{
				Sequence.NextStep(1);
			}
			break;
		case FirstBlow:
			SetAttack(0x4FD);
			if (Sequence.OnEntry(1, true))
			{
				Body.Motion.Position = Middle;
				SetAnimation(0x170);
				Blows = 0;
			}
			if (AnimationEnded())
			{
				Sequence.NextStep(1);
			}
			break;
		case SecondBlow:
		case ThirdBlow:
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(0x171 + Step - SecondBlow);
			}
			if (AnimationEnded())
			{
				Sequence.NextStep(1);
			}
			break;
		case Falling:
		{
			constexpr float Above = 500.0f;
			constexpr uint32 Longest = 300;
			if (Sequence.OnEntry(1, true))
			{
				Body.Motion.Position = {Middle[0], Middle[1] - Above};
				ChangeAnimation(0x173);
			}
			else if (Grounded() || Longest <= Sequence.Ages()[1])
			{
				Sequence.NextStep(1);
			}
			break;
		}
		case Landed:
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(0x174);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, bArtPowered ? Fading : LettingGo);
			}
			break;
		case LettingGo:
			// The berserk called for the art goes with it.
			if (Sequence.OnEntry(2, true))
			{
				if (!PoweredUp())
				{
					Sequence.NextStep(1);
					break;
				}
				SetBerserk(false);
				SetAnimation(0xD4);
			}
			if (AnimationEnded())
			{
				Sequence.NextStep(1);
			}
			break;
		case Fading:
			if (Sequence.Steps()[2] == 0)
			{
				if (FStageEffect* Effect = RaiseOwnEffect(0x1A4))
				{
					Effect->Place = Middle;
					Effect->Layer = 2;
					Effect->Flags |= StageEffectFlags::FillsView;
				}
				Sequence.NextStep(2);
				Sequence.StopRepeating = true;
				break;
			}
			if (Darkness != nullptr)
			{
				constexpr int32 FadesOver = 10;
				Darkness->SetFrames(FadesOver);
				Darkness = nullptr;
			}
			PutCockpitAway(false);
			HoldSoundEffects(false);
			EndAction(0);
			break;
		default:
			break;
		}
		StrikeAcrossView(Middle);
	}

	void FOswald::GatherDarkness(std::array<float, 2> Middle)
	{
		constexpr uint32 GathersFor = 30;
		constexpr float DarkAt = 22.0f, GatheredAt = 32.0f;
		switch (Sequence.Steps()[2])
		{
		case 0:
			ChangeAnimation(0xC2);
			if (GathersFor <= Sequence.Ages()[2])
			{
				Sequence.NextStep(2);
			}
			break;
		case 1:
			ChangeAnimation(0xC3);
			if (Darkness == nullptr && BodySprite.Time == DarkAt)
			{
				LooseDarkness(Middle);
				Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, 1);
			}
			if (BodySprite.Time == GatheredAt)
			{
				Sequence.NextStep(2);
			}
			break;
		case 2:
			ChangeAnimation(0xC4);
			if (AnimationEnded())
			{
				Sequence.NextStep(1);
			}
			break;
		default:
			break;
		}
	}

	FRefinedShot* FOswald::LooseForArt(int32 Kind, std::array<float, 2> Middle)
	{
		FRefinedShot* Shot = LaunchShot(Kind, Middle, {1.0f, 0.0f});
		if (Shot != nullptr)
		{
			Shot->bHeardThroughArt = Shot->bUncarried = true;
		}
		return Shot;
	}

	void FOswald::LooseDarkness(std::array<float, 2> Middle) { Darkness = LooseForArt(OswaldShot::Darkness, Middle); }

	void FOswald::EndDarkness()
	{
		if (Darkness != nullptr)
		{
			Darkness->EndTask();
			Darkness = nullptr;
		}
	}

	void FOswald::StrikeAcrossView(std::array<float, 2> Middle)
	{
		constexpr uint16 FirstBlow = 4, ThirdBlow = 6;
		constexpr int32 FirstLook = 0x1A5;
		const uint16 Step = Sequence.Steps()[1];
		if (Step < FirstBlow || ThirdBlow < Step || (BodyEvents.Flags & BlowEvent) == 0)
		{
			return;
		}
		BodyEvents.Flags &= ~BlowEvent;
		if (FRefinedShot* Shot = LooseForArt(Step == ThirdBlow ? OswaldShot::DainsleifLast : OswaldShot::Dainsleif, Middle))
		{
			Shot->SetLookPose(10003, FirstLook + Blows);
			++Blows;
		}
	}

	void FVelvet::FinishingArt()
	{
		enum : uint16 { Called, Drawing, Closing };
		/** Before every layer of the stage, and moving as its characters' own does. */
		constexpr uint32 ArtView = 37;
		HoldForArt();
		HangForArt();
		PauseObjects();
		ObjectFlags[0] |= Object::NoPush;
		Drag = Gravity = 0.0f;
		switch (Sequence.Steps()[1])
		{
		case Called:
			if (Objects != nullptr)
			{
				Objects->Camera().Sequence.ResumePlayerFollow(CameraTarget());
			}
			Sequence.SetStep(1, Drawing);
			Sequence.StopRepeating = true;
			return;
		case Drawing:
			if (Sequence.OnEntry(1, true))
			{
				bUncarried = true;
				if (Objects != nullptr)
				{
					const std::array<float, 2> Middle = MiddleOfView(Objects->Camera());
					for (const int32 Kind : {VelvetShot::ArtGround, VelvetShot::Art})
					{
						if (FRefinedShot* Shot = LaunchShot(Kind, Middle, {FacingX, 0.0f}))
						{
							Shot->bHeardThroughArt = Shot->bUncarried = true;
							Shot->SceneView = ArtView;
						}
					}
				}
				HoldSoundEffects(true);
				PutCockpitAway(true);
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				SetAnimation(Grounded() ? 0x158 : 0x15A);
			}
			SceneView = ArtView;
			if (AnimationEnded())
			{
				Sequence.SetStep(1, Closing);
			}
			return;
		case Closing:
			if (Sequence.OnEntry(1, true))
			{
				SceneView.reset();
				SetAnimation(BodySprite.Animation == 0x15A ? 0x15B : 0x159);
			}
			if (AnimationEnded())
			{
				PutCockpitAway(false);
				HoldSoundEffects(false);
				ObjectFlags[0] &= ~(Object::Floating | Object::OwnMotion);
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}
}
