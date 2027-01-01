#include "Simulation/Effects/CriticalFlash.h"

#include "Formats/RefinedParameters.h"
#include "Simulation/Math/EasedProgress.h"
#include "Simulation/Player/RefinedPlayer.h"

namespace Psypher
{
	namespace
	{
		/** How much larger it is drawn at first; the frames it shrinks over and their easings. */
		constexpr std::size_t FirstScale = 363, ShrinkFrames = 365, ShrinkEaseIn = 366, ShrinkEaseOut = 367;
		/** The frames from one to the next, and how opaque each is. */
		constexpr std::size_t Interval = 369, Opacity = 370;
		/** The height of those who have a critical chain. */
		constexpr std::size_t GwendolynHeight = 394, CorneliusHeight = 395, OswaldHeight = 396, VelvetHeight = 397;
		constexpr int32 Adding = 1;
		/** Her keyframes' event as her pose reaches the strike. */
		constexpr uint32 StrikeEvent = 1u << 6;

		float HeightOf(const FRefinedPlayer& Player, const FRefinedParameters& Parameters)
		{
			switch (Player.Character)
			{
			case PlayerCharacter::Gwendolyn: return Parameters.Float(GwendolynHeight);
			case PlayerCharacter::Cornelius: return Parameters.Float(CorneliusHeight);
			case PlayerCharacter::Oswald: return Parameters.Float(OswaldHeight);
			case PlayerCharacter::Velvet: return Parameters.Float(VelvetHeight);
			default: return 0.0f;
			}
		}
	}

	FCriticalFlash::FCriticalFlash(FStageEffects& Manager, int32 Kind, uint16 Serial, FRefinedPlayer& InPlayer,
		const FRefinedParameters& InParameters, int32 InMore)
		: FStageEffect(Manager, Kind, Serial), Player(&InPlayer), Parameters(InParameters), More(InMore)
	{
	}

	void FCriticalFlash::Raise(FStageEffects& Manager, FRefinedPlayer& Player, const FRefinedParameters& Parameters,
		int32 More)
	{
		const Simulation::FSprite& Body = Player.Sprite();
		if (Body.Set == nullptr)
		{
			return;
		}
		FCriticalFlash& Flash = Manager.MakeOf<FCriticalFlash>(StageEffectKind::Plain, Player, Parameters, More);
		Flash.SetAnimation(*Body.Set, Body.Animation);
		Flash.Layer = 2;
		Flash.Place = Player.DrawnPlace();
		Flash.Direction = {Player.Facing(), 0.0f};
	}

	void FCriticalFlash::Forget(const FRefinedObject& Gone)
	{
		FStageEffect::Forget(Gone);
		if (Player == &Gone)
		{
			Player = nullptr;
		}
	}

	void FCriticalFlash::ClassStep(uint16)
	{
		if (Player == nullptr)
		{
			End();
			return;
		}
		const float Larger = Parameters.Float(FirstScale);
		const std::array<float, 2> Own = Player->BodyScale();
		if (Sequence.Steps()[1] == 0)
		{
			// It takes her pose and her colours, faint and added to what it is drawn over.
			const Simulation::FSprite& Body = Player->Sprite();
			EffectSprite.Colours = Body.Colours;
			EffectSprite.ColourTargets = Body.Colours;
			EffectSprite.ColourFades = {};
			SetRefinedSpritePose(EffectSprite, Body.Animation, Body.Time, &Events);
			Scale = {Larger * Own[0], Larger * Own[1]};
			EffectSprite.Colours[0].A = static_cast<uint8>(Parameters.Int(Opacity));
			Blend = Adding;
			Height = HeightOf(*Player, Parameters);
			Sequence.SetStep(1, 1);
			return;
		}
		const float Frames = Parameters.Float(ShrinkFrames);
		const float Shrunk = Simulation::EasedProgress(static_cast<float>(Sequence.Ages()[1]), 0.0f, Frames,
			Parameters.Float(ShrinkEaseIn), Parameters.Float(ShrinkEaseOut));
		const float Size = (1.0f - Shrunk) * Larger + Shrunk;
		Scale = {Size * Own[0], Own[1] * Size};
		const std::array<float, 2>& Foot = Player->Body.Motion.Position;
		Place = {Foot[0], Own[1] * (Size - 1.0f) * Height * 0.5f + Foot[1]};
		if (Sequence.Steps()[2] == 0)
		{
			if (More < 1)
			{
				Sequence.SetStep(2, 1);
			}
			else if (static_cast<uint32>(Parameters.Int(Interval)) < Sequence.Ages()[2])
			{
				Raise(Effects, *Player, Parameters, More - 1);
				Sequence.SetStep(2, 1);
			}
		}
		bStands = bStands || (Events.Flags & StrikeEvent) != 0;
		if (bStands)
		{
			EffectSprite.Speed = 0;
		}
		if (static_cast<uint32>(Frames) < Sequence.Ages()[1])
		{
			End();
		}
	}
}
