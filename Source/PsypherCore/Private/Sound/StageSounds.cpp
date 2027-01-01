#include "Sound/StageSounds.h"

#include "Formats/SpriteAnimation.h"
#include "Presentation/DisplayList.h"
#include "Sound/RefinedSound.h"
#include "Sound/SoundManager.h"

namespace Psypher
{
	namespace
	{
		FSpriteSoundFrame Placed(const FStageSounds& Stage, const Simulation::FSprite& Sprite, FSpriteSoundFrame Frame)
		{
			Frame.Clip = Stage.ClipOf(Sprite.DisplayList);
			Frame.Owner.EnglishVoices = Stage.bEnglishVoices;
			return Frame;
		}
	}

	void FStageSounds::Play(int32 Number) const { Owner.PlayEffect(Number, nullptr, 127); }

	void FStageSounds::PauseEffects(bool bPause) const { Owner.PauseEffects(bPause); }

	void FStageSounds::HoldAmbience() const { Owner.HoldAmbience(); }

	const Simulation::FMatrix44* FStageSounds::ClipOf(int32 View) const
	{
		return 0 <= View && static_cast<std::size_t>(View) < Views.Settings.size()
			? &Views.Settings[static_cast<std::size_t>(View)].Clip : nullptr;
	}

	FSpriteSounds& FSpriteVoice::Made(const FStageSounds& Stage)
	{
		if (!Kept)
		{
			Kept = std::make_unique<FSpriteSounds>(Stage.Manager);
		}
		return *Kept;
	}

	void FSpriteVoice::Step(const FStageSounds* Stage, Simulation::FSprite& Sprite, Simulation::ISpriteEvents* Events,
		const FSpriteSoundFrame& Frame)
	{
		const FSoundTimeline* Timeline = Sprite.Set != nullptr ? Sprite.Set->Sounds.get() : nullptr;
		// A sprite without a timeline has no sounds to follow but those its owner has played on it.
		if (Stage == nullptr || (Timeline == nullptr && !Kept))
		{
			Sprite.Step(Events);
			return;
		}
		Made(*Stage).Step(Sprite, Events, Timeline, Placed(*Stage, Sprite, Frame));
	}

	void FSpriteVoice::Seek(const FStageSounds* Stage, Simulation::FSprite& Sprite, Simulation::ISpriteEvents* Events,
		float Time, const FSpriteSoundFrame& Frame)
	{
		const FSoundTimeline* Timeline = Sprite.Set != nullptr ? Sprite.Set->Sounds.get() : nullptr;
		if (Stage == nullptr || Timeline == nullptr || Frame.SkipTimeline)
		{
			Sprite.SetTime(Time, Events);
			return;
		}
		FSpriteSounds& Sounds = Made(*Stage);
		Sounds.BeforeStep(Sprite);
		Sprite.SetTime(Time, Events);
		Sounds.AfterStep(Sprite, Timeline, Placed(*Stage, Sprite, Frame));
	}

	void FSpriteVoice::Play(const FStageSounds* Stage, const Simulation::FSprite& Sprite, int32 Number, uint8 Level,
		const FSpriteSoundFrame& Frame)
	{
		if (Stage != nullptr)
		{
			Made(*Stage).Play(Sprite, Number, Level, Placed(*Stage, Sprite, Frame));
		}
	}

	void FSpriteVoice::Mute()
	{
		if (Kept)
		{
			Kept->Mute();
		}
	}
}
