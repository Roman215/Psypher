#pragma once

#include "Simulation/GameOptions.h"
#include "Simulation/Player/LogicalInputs.h"
#include "Simulation/Player/PadState.h"

#include <initializer_list>
#include <vector>

namespace Psypher
{
	struct FRefinedParameters;

	/**
	 * The pad made into the game's logical inputs by the buttons' configuration: each input read from a small tree of
	 * conditions over the buttons (held together, held long, let go soon, pressed again and again, a motion of the
	 * stick ended by a button), all of them advanced once a step. The whole state is a value.
	 */
	class FPadBindings
	{
	public:
		/** With cross taking, it and circle have changed places in the menus and in what the stage takes: talks, doors, switches. */
		PSYPHERCORE_API explicit FPadBindings(const FRefinedParameters& Parameters, const FButtonCodes& Codes = DefaultButtons,
			bool bCrossTakes = false);

		/** The step's pad read, and the logical inputs advanced by it. */
		PSYPHERCORE_API void Advance(const FPadState& Pad, FLogicalInputs& Inputs);

	private:
		/** A condition's place among them. */
		using FId = int16;

		enum class EKind : uint8
		{
			Button,
			Axis,
			/** A way in the menus: the directional pad's or the stick's, or the one a finger on a screen clearly points. */
			MenuWay,
			/** Its children: any held, all held, all held and each no longer than the one before it. */
			Any,
			All,
			InTurn,
			/** Its source: not held; let go after a short press; held a number of frames; held, as a menu repeats it. */
			Not,
			ShortPress,
			Long,
			Repeated,
			/** Its source pressed twice within the window, then for as long as it is pressed again within it. */
			Again,
			/** The way four others point: up, right, down, left. */
			Direction,
			/** Others held one after another, each soon enough after the one before. */
			Motion,
		};

		struct FMotion
		{
			std::vector<FId> Steps;
			/** What breaks it off when held out of turn; those marked only before its last two steps. */
			struct FBreak
			{
				FId What = 0;
				bool bUntilLastTwo = false;
			};
			std::vector<FBreak> Breaks;
			/** The frames its first step may have been held, or -1 for any number. */
			int32 FirstWindow = -1;
			int32 Step = 0, Window = 0;
		};

		struct FCondition
		{
			EKind Kind = EKind::Button;
			EPadButton Button = EPadButton::Up;
			EPadAxis Axis = EPadAxis::LeftX;
			/** How far the axis must be pushed, the sign its way. */
			float Threshold = 0.0f;
			FId Source = 0;
			std::vector<FId> Children;
			int32 Frames = 0;
			int32 Window = 0, Presses = 0;
			bool bDown = false;
			/** A button heard no more until it is let go. */
			bool bDropped = false;
			FMotion Motion;
			/** The way it turns a skill, and how far along a motion is: the highest rank wins (-1 for anything else). */
			float Facing = 0.0f;
			int32 Rank = -1;
			FLogicalInput Record;

			bool Holds() const { return Record.IsHeld(); }
		};

		FId Add(FCondition Condition);
		FId AddButton(EPadButton Button);
		FId AddAxis(EPadAxis Axis, float Threshold);
		FId AddMenuWay(EPadButton Way, EPadAxis Axis, float Threshold);
		FId AddOver(EKind Kind, FId Source, int32 Frames = 0);
		FId AddOf(EKind Kind, std::initializer_list<FId> Children);
		FId AddMotion(std::initializer_list<FId> Steps, std::initializer_list<FMotion::FBreak> Breaks, float Facing,
			int32 FirstWindow = -1);
		/** The same motion to the left or the right. */
		FId AddEitherWay(FId Left, FId Right) { return AddOf(EKind::Any, {Left, Right}); }
		void Bind(uint8 Input, FId Condition) { Roots[Input] = Condition; }
		void Bind(ELogicalInput Input, FId Condition) { Bind(static_cast<uint8>(Input), Condition); }

		/** The buttons pressed within the last frames given dropped until let go, and no short press left of what else is held. */
		void DropPresses(int32 Within);
		bool Poll(FCondition& Condition, const FPadState& Pad, float& Value);
		bool PollMotion(FCondition& Condition);
		/** Where a direction's four point, right and down positive. */
		std::array<float, 2> Push(const FCondition& Direction) const;

		std::vector<FCondition> Conditions;
		/** Each logical input's condition (-1: none). */
		std::array<FId, FLogicalInputs::Count> Roots;
		int32 NextStepWindow = 0;
	};
}
