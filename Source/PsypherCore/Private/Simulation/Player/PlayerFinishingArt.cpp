#include "Simulation/Player/RefinedPlayer.h"

#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Sprites/PosedBox.h"
#include "Sound/StageSounds.h"

#include <cmath>

namespace Psypher
{
	using namespace PlayerFlags;

	namespace
	{
		/** The view an art's films fill, over the stage. */
		constexpr int32 FilmView = 43;
		/** The box a film's frame poses to place it by, and how wide it is where it neither grows nor shrinks it. */
		constexpr uint32 FrameBox = 0x10;
		constexpr float FrameWidth = 100.0f, FairysFrameWidth = 95.0f;
	}

	void FRefinedPlayer::HoldForArt()
	{
		bFinishingArt = true;
		ActionFlags |= Action::Quiet;
		ObjectFlags[0] |= Object::Sixteen;
		if (const FStageSounds* Heard = Objects != nullptr ? Objects->Sounds() : nullptr)
		{
			Heard->HoldAmbience();
		}
	}

	void FRefinedPlayer::HangForArt()
	{
		constexpr uint32 TurnsHeld = 1u << 28;
		ActionFlags |= Action::HoldsCamera;
		ObjectFlags[0] |= Object::OwnMotion;
		ObjectFlags[1] |= TurnsHeld;
	}

	void FRefinedPlayer::BeginArt()
	{
		if (Objects == nullptr)
		{
			return;
		}
		Objects->Camera().Sequence.ResumePlayerFollow(CameraTarget());
		HoldSoundEffects(true);
	}

	void FRefinedPlayer::HoldSoundEffects(bool bHold)
	{
		if (const FStageSounds* Heard = Objects != nullptr ? Objects->Sounds() : nullptr)
		{
			Heard->PauseEffects(bHold);
		}
	}

	void FRefinedPlayer::PutCockpitAway(bool bAway)
	{
		if (Objects != nullptr)
		{
			Objects->Screens.bCockpitAway = bAway;
		}
	}

	void FRefinedPlayer::PlayFilm(std::weak_ptr<FStageEffect>& Film, int32 Animation)
	{
		Film.reset();
		if (FStageEffect* Effect = RaiseOwnEffect(Animation, true))
		{
			Effect->View = FilmView;
			Effect->Place = {};
			Effect->Direction = {1.0f, 0.0f};
			Film = Effect->weak_from_this();
		}
	}

	bool FRefinedPlayer::FilmOver(const std::weak_ptr<FStageEffect>& Film)
	{
		const std::shared_ptr<FStageEffect> Effect = Film.lock();
		return Effect == nullptr || Effect->Ended() || (Effect->Sprite().Flags & Simulation::SpriteFlags::Marked) != 0;
	}

	void FRefinedPlayer::EndFilm(std::weak_ptr<FStageEffect>& Film)
	{
		if (const std::shared_ptr<FStageEffect> Effect = Film.lock())
		{
			Effect->End();
		}
		Film.reset();
	}

	void FRefinedPlayer::ReadArtSkip()
	{
		if (Current->Inputs->Held(ELogicalInput::MenuEquip))
		{
			bArtSkipped = true;
		}
	}

	void FRefinedPlayer::FitFilms(const std::weak_ptr<FStageEffect>& Frame)
	{
		const std::shared_ptr<FStageEffect> Effect = Frame.lock();
		if (Effect == nullptr || Effect->Ended() || Effect->Sprite().Set == nullptr)
		{
			return;
		}
		const std::optional<Simulation::FPosedBox> Box = Simulation::FindPosedBox(Effect->Sprite(), FrameBox,
			Simulation::ESpriteSpace::Local);
		if (!Box)
		{
			return;
		}
		const std::array<float, 2> First = Box->Corner(0, Simulation::EMultiplyAdd::Rounded),
			Across = Box->Corner(2, Simulation::EMultiplyAdd::Rounded);
		const float Wide = std::fabs(First[0] - Across[0]);
		// Gwendolyn's frame is what her films are seen through: the view closes in on it. The others' moves them with it.
		FFilmFit Fit;
		if (Character == PlayerCharacter::Gwendolyn)
		{
			Fit.Scale = 1.0f / (Wide / FrameWidth);
			Fit.Offset = {Fit.Scale * -First[0], Fit.Scale * -First[1]};
		}
		else
		{
			Fit.Scale = Wide / (Character == PlayerCharacter::Mercedes ? FairysFrameWidth : FrameWidth);
			Fit.Offset = {Fit.Scale * First[0], Fit.Scale * First[1]};
		}
		FilmFit = Fit;
	}
}
