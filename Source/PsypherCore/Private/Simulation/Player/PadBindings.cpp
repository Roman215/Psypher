#include "Simulation/Player/PadBindings.h"

#include "Formats/RefinedParameters.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace Psypher
{
	namespace
	{
		/** The parameters of a motion: how long its first step may be held when that is up or down, and its others. */
		constexpr std::size_t UpDownFirstWindow = 435, StepWindow = 436;
		/** A press shorter than this is a short one; held as long, a long one; a motion's next step comes within it. */
		constexpr int32 LongPress = 20;
		/** The glide asks for the jump held this long. */
		constexpr int32 GlidePress = 30;
		/** A press within this many frames of the last one's end is one more of the same run. */
		constexpr int32 RunWindow = 10;
		constexpr int32 RunPresses = 2;
		/** How far a stick points before it counts, and how far it is pushed right over. */
		constexpr float StickPoints = 0.3f, StickPushed = 0.95f;
		/** The same first step of a motion ended by the skill's button. */
		constexpr int32 SkillFirstWindow = 15;
		/** The logical input that reads which way the directions point. */
		constexpr uint8 WayInput = 0x43;

		/** The codes of the buttons' configuration: from 0 the eight buttons (circle, cross, square, triangle, L1, R1, L2, R2),
		 * R1 with one of the first five, the eight held, and the touch pad. The last three are had by another action's button:
		 * the guard by the attack's held, the absorbing by the release's with the attack's, the release by the absorbing's. */
		constexpr uint8 WithR1 = 8, WhileHeld = 13, TouchPadCode = 21, AttackHeld = 22, ReleaseAndAttack = 23, AbsorbAndAttack = 24;
		constexpr uint8 L1Code = 4, R1Code = 5, WithR1Last = WithR1 + L1Code;

		/** An action's code stands on the button that is another's code. */
		bool Shares(const FButtonCodes& Codes, uint8 Button, uint8 Other)
		{
			if (Other == AbsorbAndAttack)
			{
				Other = Codes[ButtonAction::Absorb];
			}
			else if (Other == ReleaseAndAttack)
			{
				Other = Codes[ButtonAction::Release];
			}
			else if (Other == AttackHeld)
			{
				const uint8 Attack = Codes[ButtonAction::Attack];
				Other = static_cast<uint8>(Attack < WithR1 ? Attack + WhileHeld : ButtonCodes);
			}
			if (WithR1 <= Button)
			{
				return false;
			}
			return Other == Button + WhileHeld || (Button == L1Code && Other == WithR1Last)
				|| (Button == R1Code && WithR1 <= Other && Other <= WithR1Last);
		}
	}

	FPadBindings::FId FPadBindings::Add(FCondition Condition)
	{
		Conditions.push_back(std::move(Condition));
		return static_cast<FId>(Conditions.size() - 1);
	}

	FPadBindings::FId FPadBindings::AddButton(EPadButton Button)
	{
		FCondition Condition;
		Condition.Button = Button;
		return Add(std::move(Condition));
	}

	FPadBindings::FId FPadBindings::AddAxis(EPadAxis Axis, float Threshold)
	{
		FCondition Condition;
		Condition.Kind = EKind::Axis;
		Condition.Axis = Axis;
		Condition.Threshold = Threshold;
		return Add(std::move(Condition));
	}

	FPadBindings::FId FPadBindings::AddMenuWay(EPadButton Way, EPadAxis Axis, float Threshold)
	{
		const FId Made = AddAxis(Axis, Threshold);
		Conditions.back().Kind = EKind::MenuWay;
		Conditions.back().Button = Way;
		return Made;
	}

	FPadBindings::FId FPadBindings::AddOver(EKind Kind, FId Source, int32 Frames)
	{
		FCondition Condition;
		Condition.Kind = Kind;
		Condition.Source = Source;
		Condition.Frames = Frames;
		return Add(std::move(Condition));
	}

	FPadBindings::FId FPadBindings::AddOf(EKind Kind, std::initializer_list<FId> Children)
	{
		FCondition Condition;
		Condition.Kind = Kind;
		Condition.Children = Children;
		return Add(std::move(Condition));
	}

	FPadBindings::FId FPadBindings::AddMotion(std::initializer_list<FId> Steps, std::initializer_list<FMotion::FBreak> Breaks,
		float Facing, int32 FirstWindow)
	{
		FCondition Condition;
		Condition.Kind = EKind::Motion;
		Condition.Motion.Steps = Steps;
		Condition.Motion.Breaks = Breaks;
		Condition.Motion.FirstWindow = FirstWindow;
		Condition.Facing = Facing;
		return Add(std::move(Condition));
	}

	FPadBindings::FPadBindings(const FRefinedParameters& Parameters, const FButtonCodes& Codes, bool bCrossTakes)
	{
		NextStepWindow = Parameters.Int(StepWindow);
		Roots.fill(-1);

		const FId Triangle = AddButton(EPadButton::Triangle), Square = AddButton(EPadButton::Square);
		const FId Circle = AddButton(EPadButton::Circle), Cross = AddButton(EPadButton::Cross);
		const FId PadUp = AddButton(EPadButton::Up), PadRight = AddButton(EPadButton::Right);
		const FId PadDown = AddButton(EPadButton::Down), PadLeft = AddButton(EPadButton::Left);
		const FId LookUp = AddAxis(EPadAxis::RightY, -StickPoints), LookRight = AddAxis(EPadAxis::RightX, StickPoints);
		const FId LookDown = AddAxis(EPadAxis::RightY, StickPoints), LookLeft = AddAxis(EPadAxis::RightX, -StickPoints);
		const FId StickUp = AddAxis(EPadAxis::LeftY, -StickPoints), StickRight = AddAxis(EPadAxis::LeftX, StickPoints);
		const FId StickDown = AddAxis(EPadAxis::LeftY, StickPoints), StickLeft = AddAxis(EPadAxis::LeftX, -StickPoints);
		const FId Options = AddButton(EPadButton::Options), TouchPad = AddButton(EPadButton::TouchPad);
		const FId R1 = AddButton(EPadButton::R1), L1 = AddButton(EPadButton::L1);
		const FId L2 = AddButton(EPadButton::L2), R2 = AddButton(EPadButton::R2);
		const FId L3 = AddButton(EPadButton::L3), R3 = AddButton(EPadButton::R3);
		const FId PadWay = AddOf(EKind::Direction, {PadUp, PadRight, PadDown, PadLeft});
		const FId LookWay = AddOf(EKind::Direction, {LookUp, LookRight, LookDown, LookLeft});
		const FId StickWay = AddOf(EKind::Direction, {StickUp, StickRight, StickDown, StickLeft});

		// The stick and the pad are one, and their eight ways apart: a diagonal, or a way with no other beside it.
		const FId Up = AddOf(EKind::Any, {StickUp, PadUp}), Down = AddOf(EKind::Any, {StickDown, PadDown});
		const FId Left = AddOf(EKind::Any, {StickLeft, PadLeft}), Right = AddOf(EKind::Any, {StickRight, PadRight});
		const FId Way = AddOf(EKind::Direction, {Up, Right, Down, Left});
		const FId MenuUp = AddMenuWay(EPadButton::Up, EPadAxis::LeftY, -StickPoints), MenuDown = AddMenuWay(EPadButton::Down, EPadAxis::LeftY, StickPoints);
		const FId MenuLeft = AddMenuWay(EPadButton::Left, EPadAxis::LeftX, -StickPoints), MenuRight = AddMenuWay(EPadButton::Right, EPadAxis::LeftX, StickPoints);
		const FId UpLeft = AddOf(EKind::All, {Up, Left}), UpRight = AddOf(EKind::All, {Up, Right});
		const FId DownLeft = AddOf(EKind::All, {Down, Left}), DownRight = AddOf(EKind::All, {Down, Right});
		const FId NotUp = AddOver(EKind::Not, Up), NotDown = AddOver(EKind::Not, Down);
		const FId NotLeft = AddOver(EKind::Not, Left), NotRight = AddOver(EKind::Not, Right);
		const FId UpOnly = AddOf(EKind::All, {NotLeft, NotRight, Up, NotDown});
		const FId DownOnly = AddOf(EKind::All, {NotLeft, NotRight, NotUp, Down});
		const FId LeftOnly = AddOf(EKind::All, {Left, NotRight, NotUp, NotDown});
		const FId RightOnly = AddOf(EKind::All, {NotLeft, Right, NotUp, NotDown});

		// The configured buttons. What lies on the button of the guard, the berserk, the absorbing or the release waits for it
		// to be let go soon.
		const std::array<FId, WithR1> ByCode{Circle, Cross, Square, Triangle, L1, R1, L2, R2};
		const auto ButtonOf = [&](uint8 Code) -> std::optional<FId>
		{
			if (Code < WithR1) { return ByCode[Code]; }
			if (Code == TouchPadCode) { return TouchPad; }
			return WhileHeld <= Code && Code < TouchPadCode ? std::optional(ByCode[Code - WhileHeld]) : std::nullopt;
		};
		const auto Shared = [&Codes](std::size_t Action)
		{
			constexpr std::array<std::size_t, 4> Holders{ButtonAction::Guard, ButtonAction::Berserk, ButtonAction::Absorb,
				ButtonAction::Release};
			return std::any_of(Holders.begin(), Holders.end(), [&](std::size_t Holder)
			{
				return Shares(Codes, Codes[Action], Codes[Holder]);
			});
		};
		const auto Pressed = [&](std::size_t Action)
		{
			const FId Button = ButtonOf(Codes[Action]).value_or(Circle);
			return Shared(Action) ? AddOver(EKind::ShortPress, Button) : Button;
		};
		const FId Attack = ButtonOf(Codes[ButtonAction::Attack]).value_or(Square);
		const FId Jump = Pressed(ButtonAction::Jump), Skill = Pressed(ButtonAction::Skill);
		const FId Guard = ButtonOf(Codes[ButtonAction::Guard]).value_or(Attack);
		const FId Evade = ButtonOf(Codes[ButtonAction::Evade]).value_or(R1);
		const uint8 BerserkCode = Codes[ButtonAction::Berserk];
		const FId Berserk = BerserkCode < WhileHeld ? AddOf(EKind::InTurn, {R1, ByCode[BerserkCode - WithR1]})
			: AddOf(EKind::InTurn, {AddOver(EKind::Long, ByCode[BerserkCode - WhileHeld], LongPress)});

		// Her attacks: the attack's button tapped or tapped in a run, held, with down; the guard's held.
		const FId AttackTap = AddOver(EKind::ShortPress, Attack);
		const FId Tap = AddOf(EKind::Any, {AttackTap, AddOver(EKind::Again, Attack)});
		const FId DownAttack = AddOf(EKind::All, {Down, Attack}), DownTap = AddOf(EKind::All, {Down, AttackTap});
		const FId Charge = AddOver(EKind::Long, Guard, LongPress);
		const FId AttackLong = AddOver(EKind::Long, Attack, LongPress), JumpLong = AddOver(EKind::Long, Jump, LongPress);

		// The phozons drawn in and let out: each by its button, or one by the other's, the attack's with it.
		const std::optional<FId> AbsorbButton = ButtonOf(Codes[ButtonAction::Absorb]);
		const std::optional<FId> ReleaseButton = ButtonOf(Codes[ButtonAction::Release]);
		FId Absorb = AbsorbButton.value_or(R1), Release = ReleaseButton.value_or(R1);
		if (!AbsorbButton || !ReleaseButton)
		{
			const FId Either = AbsorbButton ? Absorb : Release;
			const FId With = AddOf(EKind::All, {Either, Attack});
			const FId Without = AddOf(EKind::All, {AddOver(EKind::Not, Attack), Either});
			Absorb = AbsorbButton ? Without : With;
			Release = AbsorbButton ? With : Without;
		}

		const FId Buttons[] = {Triangle, Circle, Cross, Square, PadUp, PadRight, PadDown, PadLeft, PadWay, StickUp,
			StickRight, StickDown, StickLeft, StickWay, LookUp, LookRight, LookDown, LookLeft, LookWay, Options, TouchPad,
			R1, L1, L2, R2, L3, R3, Circle, Cross, Triangle, Square, MenuUp, MenuDown, MenuLeft, MenuRight, PadWay, LookUp, LookDown,
			LookLeft, LookRight, LookWay};
		for (std::size_t Input = 0; Input < std::size(Buttons); ++Input)
		{
			Bind(static_cast<uint8>(Input), Buttons[Input]);
		}
		if (bCrossTakes)
		{
			// What takes in the menus takes on the stage too. A screen that asks for circle itself has circle all the same.
			Bind(ELogicalInput::MenuConfirm, Cross);
			Bind(ELogicalInput::MenuCancel, Circle);
		}
		Bind(ELogicalInput::Square, Attack);
		Bind(ELogicalInput::Cross, Jump);
		Bind(ELogicalInput::Talk, Skill);
		Bind(ELogicalInput::Guard, Guard);
		Bind(ELogicalInput::Berserk, Berserk);
		Bind(ELogicalInput::Dash, Evade);
		Bind(ELogicalInput::Absorb, Absorb);
		Bind(ELogicalInput::AbsorbOther, Release);
		Bind(ELogicalInput::Triangle, Pressed(ButtonAction::ItemRing));
		Bind(ELogicalInput::L1Held, Pressed(ButtonAction::SkillMenu));
		// The right stick pressed shows the map too, and it is what waits when the map's button is shared.
		Bind(ELogicalInput::Map, AddOf(EKind::Any, {ButtonOf(Codes[ButtonAction::Map]).value_or(TouchPad),
			Shared(ButtonAction::Map) ? AddOver(EKind::ShortPress, R3) : R3}));
		Bind(ELogicalInput::Tap, Tap);
		Bind(ELogicalInput::Jump, Jump);
		Bind(ELogicalInput::Charge, Charge);
		Bind(ELogicalInput::DashTap, AddOver(EKind::ShortPress, Evade));
		Bind(ELogicalInput::DropThrough, AddOf(EKind::All, {Jump, Down}));
		Bind(ELogicalInput::DropByTap, AddOver(EKind::ShortPress, Down));
		Bind(ELogicalInput::DownSquare, DownAttack);
		Bind(ELogicalInput::DownSquareAfter, DownTap);
		Bind(ELogicalInput::Glide, AddOver(EKind::Long, Jump, GlidePress));
		Bind(ELogicalInput::Skill, AddOf(EKind::All, {AttackLong, JumpLong}));
		Bind(ELogicalInput::ShotGuard, AddOf(EKind::All, {Down, AttackLong}));
		Bind(ELogicalInput::Up, Up);
		Bind(ELogicalInput::Down, Down);
		Bind(ELogicalInput::Left, Left);
		Bind(ELogicalInput::Right, Right);
		Bind(WayInput, Way);
		Bind(0x44, UpLeft);
		Bind(0x45, UpRight);
		Bind(0x46, DownLeft);
		Bind(0x47, DownRight);
		Bind(0x48, UpOnly);
		Bind(ELogicalInput::DownOnly, DownOnly);
		Bind(0x4A, LeftOnly);
		Bind(0x4B, RightOnly);
		Bind(0x4C, AddOf(EKind::Any, {Up, Down, Left, Right, Triangle, Cross, Square, Circle}));
		Bind(ELogicalInput::MapGlance, AddOf(EKind::Any, {AddAxis(EPadAxis::RightY, -StickPushed),
			AddAxis(EPadAxis::RightX, StickPushed), AddAxis(EPadAxis::RightY, StickPushed),
			AddAxis(EPadAxis::RightX, -StickPushed)}));
		Bind(ELogicalInput::KeepEating, AddOf(EKind::Any, {Circle, AddOver(EKind::Again, Circle)}));
		Bind(ELogicalInput::Pause, Options);
		Bind(ELogicalInput::MenuBack, AddOver(EKind::Repeated, L1));
		Bind(ELogicalInput::MenuNext, AddOver(EKind::Repeated, R1));
		Bind(ELogicalInput::MenuDiscard, AddOf(EKind::All, {Triangle, MenuDown}));

		// The ways a skill can be called: its button alone and with each direction, of the pad and the stick together and
		// of each alone; then the motions of the stick ended by it or by the attack's, to either side.
		Bind(0x53, AddOf(EKind::All, {NotLeft, NotRight, NotUp, NotDown, Skill}));
		Bind(0x54, AddOf(EKind::All, {AddOf(EKind::Any, {LeftOnly, RightOnly}), Skill}));
		Bind(0x55, AddOf(EKind::All, {DownOnly, Skill}));
		Bind(0x56, AddOf(EKind::All, {UpOnly, Skill}));
		Bind(0x57, AddOf(EKind::All, {AddOf(EKind::Any, {PadLeft, PadRight}), Skill}));
		Bind(0x58, AddOf(EKind::All, {PadDown, Skill}));
		Bind(0x59, AddOf(EKind::All, {PadUp, Skill}));
		Bind(0x5A, AddOf(EKind::All, {AddOf(EKind::Any, {StickLeft, StickRight}), Skill}));
		Bind(0x5B, AddOf(EKind::All, {StickDown, Skill}));
		Bind(0x5C, AddOf(EKind::All, {StickUp, Skill}));

		Bind(0x65, AddEitherWay(
			AddMotion({DownOnly, DownLeft, LeftOnly, Skill}, {{Up}, {Right}, {Attack, true}}, -1.0f),
			AddMotion({DownOnly, DownRight, RightOnly, Skill}, {{Up}, {Left}, {Attack, true}}, 1.0f)));
		Bind(0x64, AddEitherWay(
			AddMotion({LeftOnly, UpLeft, UpOnly, Skill}, {{Down}, {Right}, {Attack, true}}, -1.0f),
			AddMotion({RightOnly, UpRight, UpOnly, Skill}, {{Down}, {Left}, {Attack, true}}, 1.0f)));
		Bind(0x62, AddMotion({DownOnly, UpOnly, Skill}, {{Right}, {Left}, {Attack, true}}, 0.0f, SkillFirstWindow));
		Bind(0x63, AddMotion({UpOnly, DownOnly, Skill}, {{Right}, {Left}, {Attack, true}}, 0.0f, SkillFirstWindow));
		Bind(0x66, AddEitherWay(
			AddMotion({RightOnly, DownRight, DownOnly, DownLeft, LeftOnly, Skill}, {{Up}, {Attack, true}}, -1.0f),
			AddMotion({LeftOnly, DownLeft, DownOnly, DownRight, RightOnly, Skill}, {{Up}, {Attack, true}}, 1.0f)));
		Bind(0x60, AddEitherWay(
			AddMotion({DownLeft, LeftOnly, Attack}, {{Right}, {Up}, {Attack, true}, {Skill, true}}, -1.0f),
			AddMotion({DownRight, RightOnly, Attack}, {{Left}, {Up}, {Attack, true}, {Skill, true}}, 1.0f)));
		Bind(0x5F, AddEitherWay(
			AddMotion({UpLeft, UpOnly, Attack}, {{Right}, {Down}, {Attack, true}, {Skill, true}}, -1.0f),
			AddMotion({UpRight, UpOnly, Attack}, {{Left}, {Down}, {Attack, true}, {Skill, true}}, 1.0f)));
		const int32 First = Parameters.Int(UpDownFirstWindow);
		Bind(0x5D, AddMotion({DownOnly, UpOnly, Attack}, {{Right}, {Left}, {Attack, true}, {Skill, true}}, 0.0f, First));
		Bind(0x5E, AddMotion({UpOnly, DownOnly, Attack}, {{Right}, {Left}, {Attack, true}, {Skill, true}}, 0.0f, First));
		Bind(0x61, AddEitherWay(
			AddMotion({RightOnly, DownRight, DownOnly, DownLeft, LeftOnly, Attack}, {{Up}, {Attack, true}, {Skill, true}},
				-1.0f),
			AddMotion({LeftOnly, DownLeft, DownOnly, DownRight, RightOnly, Attack}, {{Up}, {Attack, true}, {Skill, true}},
				1.0f)));
	}

	std::array<float, 2> FPadBindings::Push(const FCondition& Direction) const
	{
		const auto Value = [&](std::size_t Child)
		{
			const FCondition& Condition = Conditions[static_cast<std::size_t>(Direction.Children[Child])];
			return Condition.Holds() ? Condition.Record.Value : 0.0f;
		};
		// Held both ways, down and right are the ones that count.
		const float Up = Value(0), Right = Value(1), Down = Value(2), Left = Value(3);
		return {Right != 0.0f ? Right : 0.0f - Left, Down != 0.0f ? Down : 0.0f - Up};
	}

	bool FPadBindings::PollMotion(FCondition& Condition)
	{
		FMotion& Motion = Condition.Motion;
		const int32 Steps = static_cast<int32>(Motion.Steps.size());
		if (--Motion.Window == 0 && 0 < Motion.Step)
		{
			Motion.Step = Condition.Rank = 0;
		}
		const FId Current = Motion.Steps[static_cast<std::size_t>(Motion.Step)];
		const bool bBroken = std::any_of(Motion.Breaks.begin(), Motion.Breaks.end(), [&](const FMotion::FBreak& Break)
		{
			return Break.What != Current && (!Break.bUntilLastTwo || Motion.Step < Steps - 2)
				&& Conditions[static_cast<std::size_t>(Break.What)].Holds();
		});
		const FCondition& Next = Conditions[static_cast<std::size_t>(Current)];
		const int32 Allowed = Motion.Step == 0 ? Motion.FirstWindow : NextStepWindow;
		if (bBroken)
		{
			Motion.Step = Motion.Window = Condition.Rank = 0;
		}
		else if (Next.Holds() && (Allowed == -1 || Next.Record.HeldTicks <= Allowed))
		{
			++Motion.Step;
			Motion.Window = LongPress;
		}
		Condition.Rank = 0 < Motion.Step ? Condition.Rank + 1 : 0;
		if (Motion.Step < Steps)
		{
			return false;
		}
		Motion.Step = 0;
		return true;
	}

	bool FPadBindings::Poll(FCondition& Condition, const FPadState& Pad, float& Value)
	{
		const FCondition& Source = Conditions[static_cast<std::size_t>(Condition.Source)];
		Value = 1.0f;
		switch (Condition.Kind)
		{
		case EKind::Button:
			Condition.bDropped = Condition.bDropped && Pad.Held(Condition.Button);
			return Pad.Held(Condition.Button) && !Condition.bDropped;
		case EKind::Axis:
		case EKind::MenuWay:
		{
			if (Condition.Kind == EKind::MenuWay && Pad.bByFinger) { return Pad.Points == Condition.Button; }
			const float Pushed = Pad.Axis(Condition.Axis);
			if (Condition.Threshold < 0.0f ? Pushed <= Condition.Threshold : Condition.Threshold <= Pushed)
			{
				Value = std::min(std::abs(Pushed), 1.0f);
				return true;
			}
			return Condition.Kind == EKind::MenuWay && Pad.Held(Condition.Button);
		}
		case EKind::Any:
			for (const FId Child : Condition.Children)
			{
				const FCondition& Each = Conditions[static_cast<std::size_t>(Child)];
				if (Each.Record.bHeld)
				{
					Condition.Facing = Each.Facing;
					Value = Each.Record.Value;
					return true;
				}
			}
			return false;
		case EKind::All:
		case EKind::InTurn:
		{
			int32 Before = 100000;
			Value = 0.0f;
			for (const FId Child : Condition.Children)
			{
				const FLogicalInput& Each = Conditions[static_cast<std::size_t>(Child)].Record;
				if (!Each.bHeld || (Condition.Kind == EKind::InTurn && Before < Each.HeldTicks))
				{
					return false;
				}
				Before = Each.HeldTicks;
				Value = std::max(Value, Each.Value);
			}
			return true;
		}
		case EKind::Not:
			return !Source.Holds();
		case EKind::ShortPress:
			return Source.Record.IsReleased() && Source.Record.LastHeldTicks < LongPress;
		case EKind::Long:
			return Source.Holds() && Condition.Frames <= Source.Record.HeldTicks;
		case EKind::Repeated:
			return Source.Record.IsRepeated();
		case EKind::Again:
			if (Condition.Window < 1)
			{
				Condition.Presses = 0;
			}
			else
			{
				--Condition.Window;
			}
			if (Condition.bDown != Source.Holds())
			{
				Condition.bDown = !Condition.bDown;
				Condition.Window = RunWindow;
				Condition.Presses += Condition.bDown ? 1 : 0;
			}
			return 0 < Condition.Window && RunPresses <= Condition.Presses;
		case EKind::Direction:
		{
			const auto [X, Y] = Push(Condition);
			return X != 0.0f || Y != 0.0f;
		}
		case EKind::Motion:
			return PollMotion(Condition);
		}
		return false;
	}

	void FPadBindings::DropPresses(int32 Within)
	{
		for (FCondition& Condition : Conditions)
		{
			FLogicalInput& Record = Condition.Record;
			// What went down only now was pressed for what comes after, and counts.
			const bool bFresh = Record.bHeld && 1 < Record.HeldTicks && Record.HeldTicks <= Within;
			if (bFresh && Condition.Kind == EKind::Button && EPadButton::Right < Condition.Button)
			{
				Condition.bDropped = true;
				Record = {};
			}
			else if (bFresh)
			{
				Record.HeldTicks = std::max(Record.HeldTicks, LongPress);
			}
			if (Condition.Kind == EKind::Again)
			{
				Condition.Window = Condition.Presses = 0;
				Condition.bDown = false;
			}
		}
	}

	void FPadBindings::Advance(const FPadState& Pad, FLogicalInputs& Inputs)
	{
		const FLogicalInputs::FHeld LetGo = Inputs.TakeIgnoredButtons();
		for (std::size_t Input = 0; Input < Roots.size(); ++Input)
		{
			if (LetGo.test(Input) && 0 <= Roots[Input])
			{
				Conditions[static_cast<std::size_t>(Roots[Input])].Record.bSuppressed = true;
			}
		}
		if (const std::optional<int32> Within = Inputs.TakeDropped())
		{
			DropPresses(*Within);
		}
		for (FCondition& Condition : Conditions)
		{
			float Value = 0.0f;
			const bool bHeld = Poll(Condition, Pad, Value);
			Condition.Record.Advance(bHeld, bHeld ? Value : 0.0f);
		}
		std::array<FPolledInput, FLogicalInputs::Count> Polled;
		for (std::size_t Input = 0; Input < Polled.size(); ++Input)
		{
			if (0 <= Roots[Input])
			{
				const FCondition& Root = Conditions[static_cast<std::size_t>(Roots[Input])];
				int32 Rank = Root.Rank;
				for (const FId Child : Root.Children)
				{
					Rank = std::max(Rank, Conditions[static_cast<std::size_t>(Child)].Rank);
				}
				Polled[Input] = {Root.Record.bHeld, Root.Record.Value, Root.Facing, Rank};
			}
		}
		if (Pad.bGoesBack)
		{
			for (const ELogicalInput Input : {ELogicalInput::MenuCancel, ELogicalInput::Pause})
			{
				FPolledInput& Way = Polled[static_cast<std::size_t>(Input)];
				Way.bHeld = true;
				Way.Value = 1.0f;
			}
		}
		Inputs.Advance(Polled, Push(Conditions[static_cast<std::size_t>(Roots[WayInput])]),
			{Pad.Axis(EPadAxis::RightX), Pad.Axis(EPadAxis::RightY)});
		Inputs.SetStruck(Pad);
	}
}
