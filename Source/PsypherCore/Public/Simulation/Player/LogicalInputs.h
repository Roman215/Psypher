#pragma once

#include "Foundation/Types.h"
#include "Simulation/Player/PadState.h"

#include <array>
#include <bitset>
#include <optional>
#include <utility>

namespace Psypher
{
	struct FRefinedParameters;

	/** Logical inputs the player reads, by the game's own numbers, named for what the default configuration binds. */
	enum class ELogicalInput : uint8
	{
		/** The circle button itself, whatever it does. */
		Circle = 0x01,
		/** The cross button itself. */
		CrossButton = 0x02,
		/** The square button itself. */
		SquareButton = 0x03,
		/** The directional pad's buttons, and the left stick's four ways (each with how far it is pushed). */
		PadUp = 0x04,
		PadRight = 0x05,
		PadDown = 0x06,
		PadLeft = 0x07,
		StickUp = 0x09,
		StickRight = 0x0A,
		StickDown = 0x0B,
		StickLeft = 0x0C,
		/** The right stick up and down, as the pad's own. */
		RightStickUp = 0x0E,
		RightStickDown = 0x10,
		/** What begins a talk, takes her through a door and works a switch: the button the menus take by. */
		Interact = 0x1B,
		/** The in-stage menus' buttons: the one that takes and the one that cancels (circle and cross, or the other way round), triangle and square,
		 * the four directions, the two that change category (L1 and R1), the one that throws away (down and triangle),
		 * the one for the equipment (options), the one that changes the view (the touch pad), and R1 and L1 again. */
		MenuConfirm = 0x1B,
		MenuCancel = 0x1C,
		MenuTriangle = 0x1D,
		MenuSquare = 0x1E,
		MenuUp = 0x1F,
		MenuDown = 0x20,
		MenuLeft = 0x21,
		MenuRight = 0x22,
		/** The right stick up and down. */
		LookUp = 0x24,
		LookDown = 0x25,
		MenuBack = 0x50,
		MenuNext = 0x51,
		MenuDiscard = 0x52,
		MenuEquip = 0x13,
		MenuView = 0x14,
		MenuOther = 0x15,
		MenuOption = 0x16,
		/** Square's attack, held while square is. */
		Square = 0x29,
		Cross = 0x2A,
		Talk = 0x2B,
		/** Square's guard, held while square is. */
		Guard = 0x2C,
		/** Oswald's berserk called: triangle while R1 is held. */
		Berserk = 0x2D,
		/** R1 pressed. */
		Dash = 0x2E,
		/** R1 held: phozons drawn in. */
		Absorb = 0x2F,
		/** R1 and square together. */
		AbsorbOther = 0x30,
		Triangle = 0x31,
		/** L1, as the stage reads it. */
		L1Held = 0x32,
		/** The round's map (the touch pad, or the right stick pressed). */
		Map = 0x33,
		/** Square let go after a short press, or pressed again soon after one: an attack. */
		Tap = 0x34,
		Jump = 0x35,
		/** Square held 20 frames or more. */
		Charge = 0x36,
		/** R1 let go after a short press. */
		DashTap = 0x37,
		/** Cross with down: the drop through a floor; and down let go after a short press, which an option lets do it. */
		DropThrough = 0x38,
		DropByTap = 0x39,
		/** Down and square together; and the frame after they are. */
		DownSquare = 0x3A,
		DownSquareAfter = 0x3B,
		Glide = 0x3C,
		Skill = 0x3D,
		/** Mercedes's guard while her data has square loose her shots: down and square held 20 frames. */
		ShotGuard = 0x3E,
		Up = 0x3F,
		Down = 0x40,
		Left = 0x41,
		Right = 0x42,
		/** Down alone, no other direction with it. */
		DownOnly = 0x49,
		/** The right stick pushed 0.95 or more any way: the round's map at a glance. */
		MapGlance = 0x4D,
		/** Circle held as she eats or drinks: she goes on with the item's next portion. */
		KeepEating = 0x4E,
		/** Options: the game paused. */
		Pause = 0x4F,
		/** The first and the last of the ways a skill can be called by, in a row. */
		FirstSkillCall = 0x53,
		LastSkillCall = 0x66,
	};

	/** The four directions the stick or d-pad is read as for the attacks, or none while it rests. */
	enum class EInputSector : int32
	{
		None = -1,
		Right = 0,
		Down = 1,
		Left = 2,
		Up = 3,
	};

	/**
	 * One logical input as the game keeps it: whether it is held this frame and was the last, how long it has been held
	 * or released, and its suppression until it is let go. Advanced once a frame, before the stage's tasks run.
	 */
	struct FLogicalInput
	{
		bool bHeld = false, bWasHeld = false;
		/** Ignores the sources until let go. */
		bool bSuppressed = false;
		/** Never polled: always reads as let go. */
		bool bDisabled = false;
		float Value = 0.0f, PreviousValue = 0.0f;
		/** The way its binding turns a skill used through it (-1 left, 1 right), or 0 for the held direction's (every
		 * binding the skill shortcuts take by default). */
		float Facing = 0.0f;
		/** How far along its binding is, when that is a motion: of two skills called at once the further one's is used. */
		int32 Rank = -1;
		int32 HeldTicks = 0, HeldRun = 0, ReleasedTicks = 0;
		int32 LastHeldTicks = 0, LastReleasedTicks = 0;

		/** The frame's poll: held or not, with the value its source reads (1 for a button). */
		PSYPHERCORE_API void Advance(bool bPolledHeld, float PolledValue);

		bool IsHeld() const { return bHeld && !bSuppressed && !bDisabled; }
		bool IsPressed() const { return IsHeld() && !bWasHeld; }
		bool IsUp() const { return !bHeld; }
		/** A menu's reading of a held direction: on its press, then from its 20th frame every fifth. */
		bool IsRepeated() const
		{
			return IsHeld() && (HeldTicks == 1 || (20 <= HeldTicks && (HeldTicks - 30) % 5 == 0));
		}
		bool IsReleased() const { return !bHeld && bWasHeld; }
	};

	/** What a binding reads for a logical input. */
	struct FPolledInput
	{
		bool bHeld = false;
		float Value = 0.0f, Facing = 0.0f;
		int32 Rank = -1;
	};

	/**
	 * The pad's logical inputs, 104 of them, each advanced from whether the frame holds it, and the direction the stick
	 * or d-pad points (x to the right, y down).
	 */
	class FLogicalInputs
	{
	public:
		static constexpr std::size_t Count = 104;
		using FHeld = std::bitset<Count>;

		/** The frame's inputs with the d-pad's direction: the held directions pushed whole. */
		PSYPHERCORE_API void Advance(const FHeld& Held);
		/** The frame's inputs as the pad's bindings read them, how far the directions are pushed, and the right stick. */
		PSYPHERCORE_API void Advance(const std::array<FPolledInput, Count>& Polled, std::array<float, 2> Pushed,
			std::array<float, 2> RightPushed = {});

		const FLogicalInput& operator[](ELogicalInput Input) const { return Inputs[static_cast<uint8>(Input)]; }
		bool Held(ELogicalInput Input) const { return (*this)[Input].IsHeld(); }
		bool Pressed(ELogicalInput Input) const { return (*this)[Input].IsPressed(); }
		bool Up(ELogicalInput Input) const { return (*this)[Input].IsUp(); }
		bool Repeated(ELogicalInput Input) const { return (*this)[Input].IsRepeated(); }
		bool Released(ELogicalInput Input) const { return (*this)[Input].IsReleased(); }
		int32 HeldTicks(ELogicalInput Input) const { return (*this)[Input].HeldTicks; }
		int32 ReleasedTicks(ELogicalInput Input) const { return (*this)[Input].ReleasedTicks; }
		/** Held until let go and pressed again. */
		void Suppress(ELogicalInput Input) { Inputs[static_cast<uint8>(Input)].bSuppressed = true; }
		/** The same of every one of them. */
		void SuppressAll()
		{
			for (FLogicalInput& Input : Inputs)
			{
				Input.bSuppressed = true;
			}
		}
		/** Its hold counted from now. */
		void ClearHeldTicks(ELogicalInput Input) { Inputs[static_cast<uint8>(Input)].HeldTicks = 0; }
		/** Whatever is held now and was pressed within the last frames given is heard no more until it is let go, but the
		 * directions, which go on. */
		PSYPHERCORE_API void DropPresses(int32 Within);
		/** The frames within which the presses are to be dropped since last asked, for the pad's bindings. */
		std::optional<int32> TakeDropped() { return std::exchange(DroppedWithin, std::nullopt); }
		/** Let go for this frame, whatever the pad holds; still held in the next, it is a press again. */
		PSYPHERCORE_API void LetGo(ELogicalInput Input);
		void LetGoSkillCalls()
		{
			for (uint8 Input = static_cast<uint8>(ELogicalInput::FirstSkillCall);
				Input <= static_cast<uint8>(ELogicalInput::LastSkillCall); ++Input)
			{
				LetGo(static_cast<ELogicalInput>(Input));
			}
		}
		/** The button an input is bound to ignored until let go by whatever reads how it is held or pressed again: the
		 * input itself still reads it. */
		void IgnoreButton(ELogicalInput Input) { Ignored.set(static_cast<std::size_t>(Input)); }
		/** The inputs whose buttons are to be ignored since last asked, for the pad's bindings. */
		FHeld TakeIgnoredButtons() { return std::exchange(Ignored, {}); }

		/** Of two inputs, the one held longer (the second when even). */
		ELogicalInput LongerHeld(ELogicalInput First, ELogicalInput Second) const
		{
			return HeldTicks(Second) < HeldTicks(First) ? First : Second;
		}
		/** Of two inputs, the one let go more recently (the second when even). */
		ELogicalInput RecentlyReleased(ELogicalInput First, ELogicalInput Second) const
		{
			return ReleasedTicks(First) < ReleasedTicks(Second) ? First : Second;
		}

		/** The key and the pad's button struck this frame, whatever they stand for (none: none was). */
		FKeyNumber Struck() const { return StruckKey; }
		std::optional<EPadButton> StruckButton() const { return StruckOnPad; }
		void SetStruck(const FPadState& Pad)
		{
			StruckKey = Pad.Struck;
			StruckOnPad = Pad.StruckButton;
		}

		const std::array<float, 2>& Direction() const { return DirectionVector; }
		/** The same as far as it is pushed, each way from -1 to 1. */
		const std::array<float, 2>& Pushed() const { return PushVector; }
		/** How far the right stick is pushed, each way from -1 to 1 (none from held inputs alone). */
		const std::array<float, 2>& RightPushed() const { return RightVector; }
		/** Which way the direction points, by the parameters' bounds between the four, or none under 0.3 of a push. */
		PSYPHERCORE_API EInputSector Sector(const FRefinedParameters& Parameters) const;

	private:
		/** Of two opposite ways held at once, the one held longer let go. */
		void KeepOneWay(ELogicalInput First, ELogicalInput Second);

		std::array<FLogicalInput, Count> Inputs{};
		std::array<float, 2> DirectionVector{}, PushVector{}, RightVector{};
		FHeld Ignored;
		/** Those dropped and not let go since. */
		FHeld Dropped;
		std::optional<int32> DroppedWithin;
		FKeyNumber StruckKey = NoKey;
		std::optional<EPadButton> StruckOnPad;
	};
}
