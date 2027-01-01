#pragma once

#include "Simulation/Player/LogicalInputs.h"
#include "Simulation/RefinedSpriteEvents.h"
#include "Simulation/Sprites/Sprite.h"
#include "Simulation/TaskSequence.h"

namespace Psypher
{
	class FRefinedObjects;
	class FRefinedPlayer;
	class FStageScreens;

	/** The steps every screen of the in-stage interface goes through; any other is a screen's own. */
	namespace ScreenStep
	{
		constexpr uint16 Made = 0, Closed = 1, Opening = 2, Running = 3, Closing = 4;
	}

	/**
	 * A screen's picture: an animation of the interface's sprites, stepped in the frame's last pass. A screen opens and
	 * closes over its animation's length; without the sprites an animation counts as over at once.
	 */
	class PSYPHERCORE_API FScreenSprite
	{
	public:
		void SetAnimations(const FSpriteAnimationSet* Set);
		/** Plays an animation from its start, unless it plays already. */
		void Change(int32 Number);
		/** Plays an animation from its start at a pace, whatever plays. */
		void Restart(int32 Number, float Pace);
		/** The pace it plays at from now. */
		void SetPace(float Pace);
		/** Its colour taken toward another over some frames; or set at once; or its alpha alone set. */
		void FadeColour(FSpriteColour Target, int16 Frames);
		void SetColour(FSpriteColour Colour);
		void SetAlpha(uint8 Alpha);
		/** Its animation's tracks: how many; every one hidden and held still; one shown and let run. */
		int32 TrackCount() const { return static_cast<int32>(Sprite.Tracks.size()); }
		void HideTracks();
		void ShowTrack(int32 Track);
		void Step();
		/** Posed as it is drawn this frame: placed by a matrix, on a view at an order; unless it can not be. */
		void Pose(const Simulation::FMatrix44& Matrix, int16 View, int32 Order);
		bool Posable() const;
		/** Posed with its first colour visible since its last step. */
		bool Shown() const;
		/** Its animation's extent placed by the matrix it was last posed with (x0, y0, x1, y1); false without one. */
		bool PlacedExtent(std::array<float, 4>& Out) const;

		int32 Playing() const { return Number; }
		/** A keyframe that marks its end has passed since the animation was set, or did in the last step. */
		bool Marked() const;
		bool MarkedThisStep() const;
		/** Its main track stopped or turned back in the last step. */
		bool TurnedBack() const;
		/** A keyframe has raised its signal (the event of kind 9) since the animation was set (without the sprites, at
		 * once). */
		bool Signalled() const;
		const Simulation::FSprite& Picture() const { return Sprite; }

	private:
		Simulation::FSprite Sprite;
		FRefinedSpriteEvents Events;
		int32 Number = -1;
	};

	/** What a screen's frame reads and changes: the interface, the stage, the player and the frame's inputs. */
	struct FScreenFrame
	{
		FStageScreens& Screens;
		FRefinedObjects& Objects;
		FRefinedPlayer& Player;
		FLogicalInputs& Inputs;

		/** A button as the screens read it: let go while a message waits for one. */
		PSYPHERCORE_API bool Pressed(ELogicalInput Input) const;
		PSYPHERCORE_API bool Held(ELogicalInput Input) const;
		PSYPHERCORE_API bool Repeated(ELogicalInput Input) const;
		/** How far an input is pushed (0-1), as the screens read it. */
		PSYPHERCORE_API float Value(ELogicalInput Input) const;

		PSYPHERCORE_API void PlaySound(int32 Number) const;
		/** Sounds a choice as taken or as refused; whether it is taken. */
		PSYPHERCORE_API bool Answer(bool bAccepted) const;
		/** A refusal told by a message. */
		PSYPHERCORE_API void Refuse(int32 Message) const;
	};

	/** A screen of the in-stage interface: it opens as asked, runs, and closes as asked. */
	class PSYPHERCORE_API FInterfaceScreen
	{
	public:
		FInterfaceScreen();
		virtual ~FInterfaceScreen() = default;

		FTaskSequence Sequence;
		/** Asked to open or to close: taken up by its next step. */
		void Open() { bOpenAsked = true; }
		void Close() { bCloseAsked = true; }
		uint16 Step() const { return Sequence.Steps()[0]; }
		bool Running() const { return Step() == ScreenStep::Running; }
		/** Shut, with no opening asked. */
		bool Closed() const { return Step() == ScreenStep::Closed && !bOpenAsked; }
		/** The animation its panel plays. */
		int32 PanelAnimation() const { return Panel.Playing(); }
		/** Its own step held; or its whole branch, which is not drawn then either. */
		bool bLogicHeld = false, bPaused = false;

		/** The interface's sprites its pictures are of. */
		virtual void SetAnimations(const FSpriteAnimationSet* Set) { Panel.SetAnimations(Set); }
		/** One frame of its task, then of what it carries. */
		void Logic(FScreenFrame& Frame);
		/** The frame's last pass: its pictures stepped. */
		void Finish();

	protected:
		virtual void WhileClosed(FScreenFrame&) {}
		virtual void WhileOpening(FScreenFrame&) {}
		virtual void WhileRunning(FScreenFrame&) {}
		virtual void WhileClosing(FScreenFrame&) {}
		/** After each turn of its step, the closing's and the screen's own among them. */
		virtual void InStep(FScreenFrame&, uint16) {}
		/** What it carries, after its own step. */
		virtual void Carry(FScreenFrame&) {}
		virtual void FinishPictures() { Panel.Step(); }

		FScreenSprite Panel;
		bool bOpenAsked = false, bCloseAsked = false;

	private:
		void Turn(FScreenFrame& Frame);
	};

	/** A screen's animation in the player's own colours: each character's set follows the one before. */
	int32 CharacterAnimation(int32 Animation, const FRefinedPlayer& Player);
}
