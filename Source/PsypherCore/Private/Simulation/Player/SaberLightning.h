#pragma once

#include "Formats/SpriteAnimation.h"
#include "Simulation/RefinedSpriteEvents.h"
#include "Simulation/Sprites/Sprite.h"
#include "Simulation/TaskSequence.h"
#include "Sound/StageSounds.h"

#include <array>
#include <optional>

namespace Psypher
{
	/**
	 * The lightning of Cornelius's saber: it gathers on his sword held up, is caught and then runs along the blade while the
	 * saber is drawn. A sprite of his own animations in a layer of its own, which no strike meets.
	 */
	class FSaberLightning
	{
	public:
		/** What it is told of him as it steps. */
		struct FBearer
		{
			bool bUsesSkill = false, bSaberDrawn = false;
		};
		/** Where he stands as it is drawn, and his blade from its hilt to its point while his pose shows it. */
		struct FHeld
		{
			std::array<float, 2> Place{};
			float Facing = 1.0f;
			int32 View = 0;
			std::optional<std::array<std::array<float, 2>, 2>> Blade;
		};

		/** His sword is held up; it is drawn; the saber is put away. */
		void Gather() { Sequence.SetStep(1, Gathering); }
		void Catch() { Sequence.SetStep(1, Caught); }
		void PutAway() { Sequence.SetStep(1, None); }
		/** Fading to its whole colour or to nothing. */
		void Show(bool bShown);

		void Step(const FSpriteAnimationSet& Animations, const FBearer& Bearer);
		void Pose(const FHeld& Held);
		void Advance(const FStageSounds* Sounds);
		void Mute() { Voice.Mute(); }

		/** As it is drawn this frame (none: it is not). */
		const Simulation::FSprite* Drawn() const { return bHidden ? nullptr : &Sprite; }

	private:
		enum EStep : uint16 { Unmade = 0, None = 1, Gathering = 2, Caught = 3, Settling = 4, AlongBlade = 5 };

		void Play(int32 Animation);

		FTaskSequence Sequence;
		Simulation::FSprite Sprite;
		FRefinedSpriteEvents Events;
		FSpriteVoice Voice;
		bool bHidden = true;
		/** How far it is stretched along the blade, kept as it last was. */
		float Stretch = 1.0f;
	};
}
