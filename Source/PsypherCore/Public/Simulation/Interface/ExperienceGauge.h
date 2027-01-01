#pragma once

#include "Simulation/Interface/GaugeBar.h"
#include "Simulation/Interface/InterfaceScreen.h"

namespace Psypher
{
	struct FRefinedParameters;

	/**
	 * Her experience as the interface shows it: a bar that counts up to what she has, level by level, and the window
	 * around it, which comes up while the bar moves, stays a while after it and goes again. The window is updated ahead
	 * of the interface's screens; at the travelling restaurant's table it shows only while she sits.
	 */
	class PSYPHERCORE_API FExperienceGauge : public FInterfaceScreen
	{
	public:
		FExperienceGauge() { Sequence.SetStep(0, ScreenStep::Running); }

		/** The window stands as it is, as the bar does while its branch is held. */
		bool bWindowHeld = false;
		/** One frame of the window, before the screens' own; the player's options may keep it away. */
		void UpdateWindow(const FRefinedPlayer& Player, const FRefinedParameters& Parameters, bool bKeptAway);
		/** The frame's last pass of the window, before the screens' own. */
		void FadeWindow();

		/** The window is up, all of it. */
		bool FullyShown() const { return Alpha == Opaque; }

		uint8 WindowAlpha() const { return static_cast<uint8>(Alpha); }
		/** How many frames the window stays after the last move. */
		int32 StaysFor() const { return Stays; }
		int32 ShownLevel() const { return Level; }
		float ShownExperience() const { return Bar.Shown; }
		/** What the bar shows of the level, and what it lacks to the next. */
		float ShownShare() const { return Bar.ShownShare(); }
		int32 ShownToNext() const;

	protected:
		void WhileRunning(FScreenFrame& Frame) override;
		void FinishPictures() override;

	private:
		static constexpr int32 Opaque = 0xFF;


		/** Whether the bar has moved since it was last asked; what it shows is then known. */
		bool BarMoved();
		void BeginFade(int32 To, int32 Frames);

		FGaugeBar Bar;
		/** The level the bar shows and the one she had in its last step; the value last known. */
		int32 Level = 0, TargetLevel = 0;
		float SeenValue = 0.0f;
		bool bBegun = false;
		int32 Alpha = 0, FadesTo = 0, FadeLeft = 0, Stays = 0;
		bool bFadesIn = false, bFadesOut = false;
	};
}
