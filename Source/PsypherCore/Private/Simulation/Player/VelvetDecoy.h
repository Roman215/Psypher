#pragma once

#include "Simulation/Objects/RefinedObject.h"

namespace Psypher
{
	/**
	 * Velvet's decoy (character type 3): her likeness left where she called it, in her own poses, playing her ground
	 * combo over and over while she goes unseen. Nothing strikes it and nothing pushes it. It lasts its frames, or
	 * until her cover ends, and then fades away.
	 */
	class FVelvetDecoy final : public FRefinedObject
	{
	public:
		static constexpr int32 Type = 3;

		FVelvetDecoy(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random);

		/** It enters the stage at its caller's place, facing her way, at her level, for its frames. */
		void Enter(const FRefinedObject& Caller, std::array<float, 2> Place, int32 Level, int32 Frames);
		/** Its time is cut short: it fades from its next frame. */
		void Dismiss() { FramesLeft = 0; }
		bool CastsNoShadow() const override { return true; }
		void Forget(const FRefinedObject& Gone) override;

	protected:
		int32 MapAnimation(int32 Request) override;
		void Request(uint16 Action) override { ObjectRequest(Action); }
		/** On the ground its combo begins again; in the air it rests a while (and falls). */
		void EndAction(int32 Reason) override;
		void RunActions() override;
		/** Its frames count down as its pose steps; out of them, or its caller's cover gone, it fades and ends. */
		void AfterSpriteStep() override;
		FStatusRules StatusRules() const override
		{
			FStatusRules Rules;
			Rules.bAlternateGrowth = true;
			return Rules;
		}

	private:
		void Step();
		/** Her ground combo's three hits and one of its two finishes, each slowing from its lunge. */
		void ComboAction();

		const FRefinedObject* Caller = nullptr;
		int32 FramesLeft = 0;
	};
}
