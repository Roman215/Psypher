#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicWorld.h"

namespace Psypher::Simulation
{
	namespace
	{
		constexpr FClassicArtFiles FrogArt{"ONMEMORY.MBP", "ONMEMORY.FTP"};
		constexpr FClassicPace FrogPace{{1.0f, 1.0f}, {1.0f, 1.0f}, 1.0f, 0.7f, 32.0f, 1.0f};

		constexpr FClassicSkill FrogLeap{20, 0, 127, 10, 30, 4, 50.0f, {-10.0f, 0.0f}, {-10.0f, -10.0f}, 10, 3, 0x20};
		constexpr FClassicSkill FrogTongue{10, 0, 10, 10, 10, 4, 50.0f, {-10.0f, 0.0f}, {-10.0f, -10.0f}, 10, 3, 0x20};

		/** The animations of her changed body, in the art of what is always at hand. */
		enum EFrogShows : int16
		{
			Sits = 0x03, Croaks = 0x04, TurnsAbout = 0x05, Ducks = 0x06, StaysDown = 0x07, ComesUp = 0x08, ReadiesSitting = 0x09, Readies = 0x0A,
			Rising = 0x0B, Sinking = 0x0C, Lands = 0x0D, LandsDucking = 0x0E, Licks = 0x0F, Reels = 0x10, Flies = 0x11, Falls = 0x12, LandsBack = 0x14,
			RisesAgain = 0x15, Hops = 0x16, RaisesStone = 0x17, HoldsStone = 0x18, LowersStone = 0x19,
			Bites = 0x1A, Chews = 0x1B, IsDone = 0x1C, Drinks = 0x1D, DrinksOn = 0x1E, PutsDown = 0x1F, Plants = 0x20, Pours = 0x21, PoursOut = 0x22, Throws = 0x23, IsFrozen = 0x24
		};

		constexpr float Gravity = 0.7f, MostFall = 32.0f, Slows = 1.0f, ReelSlows = 0.3f;
		constexpr float LeapsOn = 15.0f, LeapsUp = 20.0f, HopsUp = 12.0f;
		/** At the last degree she does as the frog likes: so long it walks then. */
		constexpr int32 LastDegree = 3;
		constexpr uint16 WalksFor = 60;
		constexpr int32 CalmRisen = 180;
	}

	const FClassicPlayer::FMoves& FClassicPlayer::FrogMoves()
	{
		static constexpr FMoves Mine{Sits, Sits, Sits, Sits, {RaisesStone, HoldsStone, LowersStone}, {Sits, Sits}, EFrogShows::Reels,
			{Flies, EFrogShows::Falls, LandsBack, LandsBack, RisesAgain}, IsFrozen,
			{RaisesStone, HoldsStone, LowersStone, HoldsStone, HoldsStone}, {Bites, Chews, IsDone}, EFrogShows::Throws, EFrogShows::PutsDown,
			EFrogShows::PutsDown, EFrogShows::Plants, LowersStone, {EFrogShows::Drinks, EFrogShows::DrinksOn, EFrogShows::DrinksOn},
			{EFrogShows::Pours, PoursOut}, 22, 11, 21, {35.0f, -110.0f}, {}, {RaisesStone, HoldsStone, LowersStone}, HoldsStone, 24};
		return Mine;
	}

	const FClassicPace& FClassicPlayer::Pace() const { return IsFrog() ? FrogPace : OwnPace; }

	void FClassicPlayer::Wears(const FClassicArt& Art, const FClassicIconFiles& Small, bool bLooksLeft)
	{
		UseArt(Art);
		SetIcon(Small);
		Picture.Sprite.SetAnimation(-1, 0.0f, nullptr);
		bOtherWay = bLooksLeft;
	}

	void FClassicPlayer::BecomesFrog()
	{
		Own = {Picture.Sprite.Set, Picture.Picture};
		Wears(World.FindArt(FrogArt), {{"ONMEMORY_ICON.MBS", "ONMEMORY_ICON.FTX"}, OwnIcon.Down}, true);
		Play(Sits);
		Regain(MostPow);
		BreaksOff();
	}

	void FClassicPlayer::IsHerselfAgain()
	{
		Wears(Own, OwnIcon, false);
		BreaksOff();
	}

	void FClassicPlayer::BreaksOff()
	{
		constexpr uint8 FirstHeld = 0x90;
		if (State() < FirstHeld) { SetState(ClassicDoes::Stands); }
	}

	void FClassicPlayer::DoesAsFrog()
	{
		switch (State())
		{
			case ClassicDoes::Stands:
				if (0 < Ailment(EClassicAilment::Dizzy)) { return SetState(ClassicDoes::Reels); }
				return FrogStands();
			case ClassicDoes::Crouches: return FrogDucks();
			case ClassicDoes::Staggers: return FrogStaggers();
			case ClassicDoes::Thrown: return FrogIsThrown();
			default: return Does();
		}
	}

	void FClassicPlayer::FrogStands()
	{
		enum : uint8 { Stays, Turns, Walks, Drops, Strikes, Leaps };
		const bool bByItself = LastDegree <= Ailment(EClassicAilment::Frog);
		if (Part() == Stays)
		{
			Play(Sits);
			Slow(Slows);
			if (bByItself)
			{
				switch (Draw() & 3)
				{
					case 0: Enter(Turns); break;
					case 1: return SetState(ClassicDoes::Crouches);
					case 2: Enter(Strikes); break;
					default: Enter(Walks); break;
				}
			}
			else if (!OnGround()) { Enter(Drops); }
			else if (AsksBag()) { return SetState(ClassicDoes::OpensBag); }
			else if (AsksForBoard()) { return SetState(ClassicDoes::SortsBags); }
			else if (Asks(AskStrike)) { Enter(Strikes); }
			else if (Asks(AskDown)) { return SetState(ClassicDoes::Crouches); }
			else if (Asks(AskJump)) { Enter(Leaps); }
			else if (AsksAhead()) { Enter(Walks); }
			else if (AsksBack()) { Enter(Turns); }
		}
		if (Part() == Turns)
		{
			Slow(Slows);
			if (Begins()) { Face(-Side); }
			Play(TurnsAbout);
			if (AnimationOver()) { Enter(Stays); }
			if (!OnGround()) { Enter(Drops); }
			else if (Asks(AskStrike)) { Enter(Strikes); }
		}
		if (Part() == Walks)
		{
			Play(EFrogShows::Hops);
			Push(Gain(0), MostSpeed(0));
			if (!OnGround()) { Enter(Drops); }
			else if (bByItself)
			{
				if (WalksFor < Steps()) { return Enter(Stays); }
			}
			else if (Asks(AskDown)) { return SetState(ClassicDoes::Crouches); }
			else if (AsksBag()) { return SetState(ClassicDoes::OpensBag); }
			else if (Asks(AskStrike)) { Enter(Strikes); }
			else if (!AsksAhead()) { return Enter(Stays); }
		}
		if (Part() == Strikes)
		{
			Fall(Gravity, MostFall);
			Slow(Slows);
			StrikeWith(FrogTongue);
			Play(Licks);
			if (AnimationOver()) { Enter(Stays); }
			return;
		}
		if (Part() == Drops)
		{
			Play(Sits);
			if (Fall(Gravity, MostFall)) { Enter(Stays); }
			return;
		}
		if (Part() != Leaps || !FrogLeaps(LeapsOn, LeapsUp)) { return; }
		if (Animation() != LandsDucking) { return Enter(Stays); }
		SetState(ClassicDoes::Crouches);
		Enter(1);
		Again();
	}

	void FClassicPlayer::FrogDucks()
	{
		enum : uint8 { GoesDown, Stays, GetsUp, HopsOn, Leaps };
		if (Part() == GoesDown)
		{
			Slow(Slows);
			Play(Ducks);
			if (AnimationOver()) { Enter(Stays); }
			else if (!Asks(AskDown)) { return SetState(ClassicDoes::Stands); }
		}
		if (Part() == Stays)
		{
			Slow(Slows);
			Play(StaysDown);
			if (Begins() && AtHerFeet() != nullptr) { return TakesUp(); }
			if (LastDegree <= Ailment(EClassicAilment::Frog))
			{
				const int32 Likes = Draw() & 3;
				if (1 < Likes) { return SetState(ClassicDoes::Stands); }
				Enter(Likes == 0 ? Leaps : HopsOn);
			}
			else if (!Asks(AskDown)) { Enter(GetsUp); }
			else if (Asks(AskJump)) { Enter(Leaps); }
			else if (Asks(AskStrike)) { Enter(HopsOn); }
		}
		if (Part() == GetsUp)
		{
			Slow(Slows);
			Play(ComesUp);
			if (AnimationOver()) { SetState(ClassicDoes::Stands); }
			return;
		}
		if ((Part() != Leaps && Part() != HopsOn) || !FrogLeaps(LeapsOn, Part() == Leaps ? LeapsUp : HopsUp)) { return; }
		if (Animation() == LandsDucking) { Enter(Stays); }
		else { SetState(ClassicDoes::Stands); }
	}

	bool FClassicPlayer::FrogLeaps(float Across, float Up)
	{
		enum : uint8 { Begun, Rises, Sinks, Ends };
		StrikeWith(FrogLeap);
		if (Beat() == Begun)
		{
			if (BeatBegins()) { Restart(Animation() == Sits || Animation() == Croaks ? ReadiesSitting : Readies); }
			if (AnimationOver()) { EnterBeat(Rises); }
		}
		if (Beat() == Rises)
		{
			if (BeatBegins())
			{
				Play(Rising);
				Push(Across, Across);
				Lift(-Up, Up);
			}
			Fall(Gravity, MostFall);
			if (0.0f < Speed[1]) { EnterBeat(Sinks); }
		}
		if (Beat() == Sinks)
		{
			Play(Sinking);
			if (Fall(Gravity, MostFall)) { EnterBeat(Ends); }
		}
		if (Beat() != Ends) { return false; }
		if (BeatBegins()) { Play(Asks(AskDown) ? LandsDucking : EFrogShows::Lands); }
		Slow(Slows);
		if (!AnimationOver()) { return false; }
		SetAcross(0.0f);
		return true;
	}

	void FClassicPlayer::FrogStaggers()
	{
		if (Begins())
		{
			ThrowByBlow(1.0f, 1.0f, true, true);
			Restart(Moves().Staggers);
		}
		else
		{
			Fall(Gravity, MostFall);
			Slow(ReelSlows);
		}
		if (AnimationOver()) { SetState(ClassicDoes::Stands); }
	}

	void FClassicPlayer::FrogIsThrown()
	{
		enum : uint8 { GoesUp, ComesDown, LiesBack, Rights };
		Stance.bHarmless = Stance.bUnhurt = true;
		if (Part() == GoesUp)
		{
			if (Begins())
			{
				Restart(Flies);
				ThrowByBlow(1.0f, 1.0f, false, true);
			}
			if (AnimationOver()) { Next(); }
		}
		if (Part() == ComesDown)
		{
			if (Begins()) { Restart(EFrogShows::Falls); }
			if (Fall(Gravity, MostFall)) { Next(); }
		}
		if (Part() == LiesBack)
		{
			if (Begins())
			{
				SetAcross(0.0f);
				Restart(LandsBack);
			}
			if (!AnimationOver()) { return; }
			if (FClassicCharacter::IsDead()) { return SetState(ClassicDoes::LiesDead); }
			Next();
		}
		if (Part() != Rights) { return; }
		if (Begins()) { Restart(RisesAgain); }
		if (!AnimationOver()) { return; }
		if (Ailment(EClassicAilment::Dizzy) == 0) { CalmLeft = CalmRisen; }
		SetState(ClassicDoes::Stands);
	}
}
