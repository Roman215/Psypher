#include "Simulation/Interface/BookReading.h"

#include "Simulation/Sprites/PosedBox.h"

namespace Psypher
{
	namespace
	{
		/** What the shown page does: its paper comes to lie, it is read, and it is turned on or back. */
		constexpr uint16 ComesToLie = 0, BeingRead = 1, TurnsOn = 3, TurnsBack = 5;
		/** The frames before a page turns, and those a book stands as it is put away. */
		constexpr uint32 BeforeTurn = 2, BeforeGone = 2;
	}

	void FBookReading::Begin(FBookPages InBook, const FSpriteAnimationSet* Sprites)
	{
		Pages = std::move(InBook);
		Paper.SetAnimations(Sprites);
		Own = Named(Pages.Paper.Animation);
		Paper.Restart(Own, 1.0f);
		Sequence.SetStep(0, Shows);
	}

	bool FBookReading::Holds() const
	{
		const auto Keeps = [this](int32 Page)
		{
			return 0 <= Page && Page < PageCount() && !Pages.Pages[static_cast<std::size_t>(Page)].Kept.empty();
		};
		return Keeps(Shown) || Keeps(Before);
	}

	std::optional<std::array<std::array<float, 2>, 3>> FBookReading::FrameCorners(int32 Frame) const
	{
		using namespace Simulation;
		const std::optional<FPosedBox> Box = FindPosedBox(Paper.Picture(), ESpriteSpace::World, static_cast<uint32>(Frame));
		if (!Box)
		{
			return std::nullopt;
		}
		constexpr std::size_t First = 0, Under = 1, Across = 3;
		return std::array{Box->Corner(First, EMultiplyAdd::Rounded), Box->Corner(Across, EMultiplyAdd::Rounded),
			Box->Corner(Under, EMultiplyAdd::Rounded)};
	}

	void FBookReading::Turn(int32 To)
	{
		const FBookPage& From = Pages.Pages[static_cast<std::size_t>(Shown)];
		const FBookPage& Next = Pages.Pages[static_cast<std::size_t>(To)];
		const bool bOn = Shown < To;
		if (!Next.Paper.empty())
		{
			Own = Named(Next.Paper);
		}
		const std::string& Turned = bOn ? From.TurnOn : From.TurnBack;
		const int32 Told = Turned.empty() ? -1 : Named(Turned);
		// A paper's turning on and its turning back come after its own animation.
		Paper.Restart(0 <= Told ? Told : Own + (bOn ? 1 : 2), 1.0f);
		++TurnCount;
		Before = Shown;
		Shown = To;
	}

	void FBookReading::Show(const FScreenFrame& Frame)
	{
		using enum ELogicalInput;
		switch (Sequence.Steps()[1])
		{
		case ComesToLie:
			if (Lies())
			{
				Sequence.SetStep(1, BeingRead);
			}
			break;
		case BeingRead:
			if (bEnds)
			{
				Sequence.SetStep(0, Ends);
			}
			else if (0 < Shown && (Frame.Pressed(MenuLeft) || Frame.Pressed(Left) || Frame.Pressed(SquareButton)))
			{
				Sequence.SetStep(1, TurnsBack);
			}
			else if (Shown + 1 < PageCount() && (Frame.Pressed(MenuRight) || Frame.Pressed(Right) || Frame.Pressed(MenuConfirm)))
			{
				Sequence.SetStep(1, TurnsOn);
			}
			break;
		default:
			if (BeforeTurn <= Sequence.Ages()[1])
			{
				Turn(Sequence.Steps()[1] == TurnsOn ? Shown + 1 : Shown - 1);
				Sequence.SetStep(1, ComesToLie);
			}
			break;
		}
	}

	void FBookReading::Logic(const FScreenFrame& Frame)
	{
		Sequence.Update([this, &Frame](ESequencePhase Phase)
		{
			if (Phase != ESequencePhase::Step)
			{
				return true;
			}
			switch (Sequence.Steps()[0])
			{
			case Shows: Show(Frame); break;
			// Put away before it was read.
			case Awaits: bOver = bEnds; break;
			default: bOver = BeforeGone <= Sequence.Ages()[0]; break;
			}
			return true;
		});
		Paper.Pose(Simulation::FMatrix44::Identity(), 0, 0);
	}
}
