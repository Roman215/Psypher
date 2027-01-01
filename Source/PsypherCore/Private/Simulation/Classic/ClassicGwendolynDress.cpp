#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicWorld.h"

#include <algorithm>
#include <memory>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr FClassicArtFiles Art{"GWENDLYN_D.MBP", "GWENDLYN_D.FTP"};
		constexpr FClassicIconFiles Icon{{"GWENDLYN_ICON.MBS", "GWENDLYN_ICON.FTX"}, -13};

		constexpr FClassicPace DressPace{{2.0f, 2.0f}, {5.0f, 5.0f}, 2.0f, 0.7f, 32.0f, 1.0f};
		constexpr FClassicKind DressKind{.Life = 90, .Firmness = 100, .Unrest = 3, .Halt = 60, .Nature = 5, .Character = 6};
		constexpr float Slows = 1.0f;
		constexpr int16 None = -1;
	}

	/**
	 * Gwendolyn in her dress, as she is at home in some of her chapters: she walks, never runs, looks about her when she is left alone,
	 * and crouches; she does not leap, strike or guard.
	 */
	class FClassicGwendolynDress final : public FClassicPlayer
	{
	public:
		using FClassicPlayer::FClassicPlayer;

	private:
		/** The animations of her art. */
		enum EShows : int16
		{
			Standing = 0x00, Raises = 0x02, SeesUp = 0x03, Lowers = 0x05, GoesDown = 0x06, Crouched = 0x07, GetsUp = 0x09, TurnsRound = 0x0A,
			Walking = 0x0B, StepsBack = 0x0E, OpensHerBag = 0x0F, LooksIntoBag = 0x10, ClosesBag = 0x11, TakesThing = 0x12, HoldsThing = 0x13,
			Bites = 0x15, Chews = 0x16, IsDone = 0x17, Drinks = 0x18, DrinksOn = 0x19, Pours = 0x1A, PoursOut = 0x1B, PutsItDown = 0x1C,
			LooksAside = 0x1E, LooksBack = 0x21, SeesAbout = 0x22, HasSeen = 0x25
		};

		const FMoves& OwnMoves() const override
		{
			static constexpr FMoves Mine{Standing, None, None, None, {None, None, None}, {None, None}, None, {None, None, None, None, None}, None,
				{OpensHerBag, LooksIntoBag, ClosesBag, TakesThing, HoldsThing}, {Bites, Chews, IsDone}, None, None, PutsItDown, None, None,
				{EShows::Drinks, DrinksOn, IsDone}, {EShows::Pours, PoursOut}, 25, 0, 0,
				{50.0f, -176.0f}, {50.0f, -176.0f}, {None, None, None}, None, 24, {None, None, None, None, None}, 2};
			return Mine;
		}
		int32 StoneLooks(int32) const override { return 0; }
		const FTalking& Talking() const override
		{
			static constexpr FMood NoMood{None, None, None, None, None};
			static constexpr FTalking Mine{.Moods{{{Standing, Standing, 1, Standing, None}, {2, 3, 4, 3, 5}, {6, 7, 8, 7, 9}, NoMood, NoMood}},
				.StepsBack = EShows::StepsBack, .TurnsRound = None, .TurnsOnly = None, .TalksToo{{{0x1F, 0x20}, {0x28, 0x29}}}, .Slows = Slows,
				.bShowsWhole = true};
			return Mine;
		}
		/** She is never bid to turn. */
		std::span<const FClassicCommand> Commands() const override { return FClassicPlayer::Commands().first(2); }

		void Does() override;
		void StandsOrGoes();
		void LooksAbout();
		void Crouches();

		enum EStandPart : uint8 { Stays, Turns, Goes };
		enum ECrouchPart : uint8 { IsLowered, IsLow, Rises };
	};

	void FClassicGwendolynDress::Does()
	{
		switch (State())
		{
			case ClassicDoes::Stands: return StandsOrGoes();
			case ClassicDoes::Leaps:
			case ClassicDoes::Crouches: return Crouches();
			case ClassicDoes::Guards:
			case ClassicDoes::Strikes: return SetState(ClassicDoes::Stands);
			default: return FClassicPlayer::Does();
		}
	}

	void FClassicGwendolynDress::LooksAbout()
	{
		constexpr uint16 WaitsFor = 240;
		enum : uint8 { Ahead, First, FirstEnds, Second, SecondEnds, LooksUp, IsUp, ComesBack };
		if (Beat() == Ahead)
		{
			Play(Standing);
			if (WaitsFor < BeatSteps()) { EnterBeat((World.Random.Next() & 1) == 0 ? First : Second); }
			if (Asks(AskUp)) { EnterBeat(LooksUp); }
		}
		const auto Waits = [this](uint8 Which, int16 Shows, bool bToItsEnd, uint8 Then)
		{
			if (Beat() != Which) { return; }
			Play(Shows);
			if (bToItsEnd ? AnimationOver() : WaitsFor < BeatSteps()) { EnterBeat(Then); }
			if (Asks(AskUp)) { EnterBeat(Ahead); }
		};
		Waits(First, LooksAside, false, FirstEnds);
		Waits(FirstEnds, LooksBack, true, Ahead);
		Waits(Second, SeesAbout, false, SecondEnds);
		Waits(SecondEnds, HasSeen, true, Ahead);
		if (Beat() == LooksUp)
		{
			Play(Raises);
			if (AnimationOver()) { EnterBeat(IsUp); }
		}
		if (Beat() == IsUp)
		{
			Play(SeesUp);
			if (!Asks(AskUp)) { EnterBeat(ComesBack); }
		}
		if (Beat() == ComesBack)
		{
			Play(Lowers);
			if (AnimationOver()) { EnterBeat(Ahead); }
		}
	}

	void FClassicGwendolynDress::StandsOrGoes()
	{
		constexpr float Gains = 2.0f, Most = 5.0f;
		const auto IsAtRest = [this]
		{
			ComesToRest();
			Enter(Stays);
		};
		Rest();
		if (Part() == Stays)
		{
			LooksAbout();
			if (AsksBack()) { Enter(Turns); }
			if (AsksAhead()) { Enter(Goes); }
		}
		if (Part() == Turns)
		{
			if (Begins())
			{
				Restart(TurnsRound);
				Face(-Side);
			}
			if (AnimationOver()) { IsAtRest(); }
		}
		else if (Part() == Goes)
		{
			Play(Walking);
			if (!AsksAhead()) { IsAtRest(); }
		}

		if (Asks(AskRight | AskLeft)) { Speed[0] = std::clamp(Speed[0] + (Asks(AskRight) ? Gains : -Gains), -Most, Most); }
		else if (Asks(AskDown)) { SetState(ClassicDoes::Leaps); }
		else if (AsksBag()) { SetState(ClassicDoes::OpensBag); }
		else if (AsksForBoard()) { SetState(ClassicDoes::SortsBags); }
		else { Slow(Slows); }
		if (OnGround() && Speaks())
		{
			Play(Standing);
			SetState(ClassicDoes::Speaks);
		}
	}

	void FClassicGwendolynDress::Crouches()
	{
		constexpr float Gravity = 0.7f, MostFall = 32.0f;
		Rest();
		if (Part() == IsLowered)
		{
			if (Begins())
			{
				TakesUp();
				if (State() != ClassicDoes::Crouches) { return; }
			}
			Play(GoesDown);
			if (AnimationOver()) { Enter(IsLow); }
			else if (!Asks(AskDown)) { SetState(ClassicDoes::Stands); }
		}
		if (Part() == IsLow)
		{
			Play(Crouched);
			if (!Asks(AskDown)) { Enter(Rises); }
		}
		if (Part() == Rises)
		{
			Play(GetsUp);
			if (AnimationOver()) { SetState(ClassicDoes::Stands); }
		}
		Fall(Gravity, MostFall);
		Slow(Slows);
		if (Steps() == 0) { return; }
		if (Asks(AskRight | AskLeft)) { SetState(ClassicDoes::Stands); }
		else if (AsksBag()) { SetState(ClassicDoes::OpensBag); }
	}

	FClassicPlayed ClassicGwendolynDressPlayed()
	{
		return {{Art, Icon.Art}, 0, [](FClassicWorld& World, FClassicPad& Pad, const FClassicFlags& Flags) -> std::unique_ptr<FClassicPlayer>
		{
			auto Made = std::make_unique<FClassicGwendolynDress>(World, Pad, Flags, DressPace, DressKind, Icon);
			Made->UseArt(World.FindArt(Art));
			return Made;
		}};
	}
}
