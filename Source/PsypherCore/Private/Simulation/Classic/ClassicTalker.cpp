#include "Simulation/Classic/ClassicTalker.h"

#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicTalkerData.h"
#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Math/Matrix44.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr FClassicArtFiles InterfaceArt{"INTERFACE.MBS", "INTERFACE.FTX"};
		constexpr FClassicArtFiles MemoryArt{"ONMEMORY.MBP", "ONMEMORY.FTP"};
		constexpr std::string_view MarkAnimation = "TOLK_01";
		constexpr int32 CoinAnimation = 0x263, CoinsApart = 3;
		/** The mark is drawn over all the stage. */
		constexpr uint8 MarkView = 0x26;
		/** How far its mark goes toward being seen, or not, in a drawing; it is fully seen from half of all on. */
		constexpr int32 MarkFades = 16, MarkSeenFrom = 128;
		/** The angles of where she is about it that put it in a mood: above or below it, before it or behind. */
		constexpr float MoodFrom = 20.0f, Behind = 90.0f, Degrees = 57.295776f;
		/** The box of art that a body speaks from. */
		constexpr uint32 SpeakerBox = 0x20;
		constexpr float Gravity = 0.7f, MostFall = 32.0f;
		/** How long it stands before it may set out on a stroll. */
		constexpr int32 StandsFor = 120;
		/** Its strolls: how far each goes, how long it stands first, and whether it turns as it stops wherever it is. */
		struct FStroll
		{
			float Distance;
			int32 Waits;
			bool bTurns;
		};
		constexpr uint8 FirstStroll = 3;
		constexpr FStroll Rambles[] = {{600.0f, 80, false}, {487.0f, 107, false}, {323.0f, 153, false}, {608.0f, 80, true},
			{316.0f, 102, true}};
		/** The numbers all of them share: it stands, sets out, walks, stops, turns; begins, holds and ends a mood; in a talk it
		 * talks, says nothing, moves its own mouth, begins to talk. */
		namespace Shared
		{
			constexpr int32 Stands = 0xC0, SetsOut = 0xC1, Walks = 0xC2, Stops = 0xC3, Turns = 0xC4;
			constexpr int32 HoldsMood = 0xC5, BeginsMood = 0xC9, EndsMood = 0xCD;
			constexpr int32 Talking = 0xD1, Silent = 0xD6, Mouth = 0xDB, BeginsTalking = 0xE0;
			constexpr int32 Moods = 5;
		}
		/** A talk that gives it no mood of its own. */
		constexpr uint8 NoMood = 0xFF;
		/** The brigand's stop from the first half of its stride, and from the other. */
		constexpr int32 StopsEarly = 4, StopsLate = 5, HalfStride = 8;
		/** What its body shows in a talk: a mouth of its own over it; its animations from the same time on; its animations;
		 * its animations, with the talk's beginning led into unless it already talked. */
		enum EMouth : uint8 { MouthOver = 1, KeepsTime = 2, Plain = 3, LedInto = 4 };
		constexpr uint8 CoinOn = 8, CoinOff = 9;
		constexpr uint16 Meril = 0x11D, Milis = 0x11E;
		constexpr FClassicCommand Talk[] = {{"TALK_START", FClassicTalker::TalkStart, true, false},
			{"TALK_END", FClassicTalker::TalkEnd, true, false}};
		constexpr FClassicCommand TalkAndCoins[] = {{"TALK_START", FClassicTalker::TalkStart, true, false},
			{"TALK_END", FClassicTalker::TalkEnd, true, false}, {"COIN_ON", CoinOn, false, false}, {"COIN_OFF", CoinOff, false, false}};
		const FClassicKind TalkerBody{};
		constexpr std::array<int16, FClassicTalkerKind::Numbered> NoneLeftward{};

		bool HasCoins(uint16 Kind) { return Kind == Meril || Kind == Milis; }
	}

	const FClassicTalkerKind* FindClassicTalker(std::string_view Name)
	{
		const auto Found = std::ranges::find_if(ClassicTalkerData::Kinds, [Name](const FClassicTalkerKind& Kind) { return HasClassicName(Kind.Name, Name); });
		return Found == std::ranges::end(ClassicTalkerData::Kinds) ? nullptr : &*Found;
	}

	std::unique_ptr<FClassicTalker> MakeClassicTalker(FClassicWorld& World, const FClassicFlags& Flags, const FClassicTalkerKind& Kind)
	{
		return std::make_unique<FClassicTalker>(World, Flags, Kind);
	}

	FClassicTalker::FClassicTalker(FClassicWorld& InWorld, const FClassicFlags& InFlags, const FClassicTalkerKind& InKind)
		: FClassicCharacter(InWorld, InFlags, TalkerBody), OwnKind(InKind)
	{
		UseArt(World.FindArt(InKind.Art));
		SetLayer(InKind.Layer);
		bOtherWay = (InKind.Looks & 0x10) != 0;
		bNoShadow = (InKind.Looks & 0x80) != 0;
		Mark.Use(World.FindArt(InterfaceArt));
		Mark.Change(Mark.Sprite.FindAnimation(MarkAnimation));
		if (InKind.Mouth == MouthOver) { OwnMouth.Use(World.FindArt(InKind.Art)); }
		if (HasCoins(InKind.Number)) { HeldCoin.Use(World.FindArt(MemoryArt)); }
	}

	void FClassicTalker::Settle(float InRadius, std::string InTalk, std::string InWords)
	{
		Home = Place[0];
		Within = InRadius;
		TalkScene = std::move(InTalk);
		TalkWords = std::move(InWords);
		bByScript = true;
	}

	std::span<const FClassicCommand> FClassicTalker::Commands() const
	{
		if (HasCoins(OwnKind.Number)) { return TalkAndCoins; }
		return Talk;
	}

	int32 FClassicTalker::AnimationOf(int32 Number) const
	{
		const int32 Index = Number - Shared::Stands;
		if (Index < 0 || static_cast<int32>(FClassicTalkerKind::Numbered) <= Index) { return Number; }
		const bool bLeftward = Side < 0.0f && OwnKind.Leftward != NoneLeftward;
		const int16 Own = (bLeftward ? OwnKind.Leftward : OwnKind.Animations)[static_cast<std::size_t>(Index)];
		return Own < 0 ? Number : Own;
	}

	void FClassicTalker::AnimateMood(int32 None, int32 First)
	{
		if (Feels < Shared::Moods) { Animate(Feels == 0 ? None : First + Feels - 1); }
	}

	bool FClassicTalker::CanBeSpokenTo(const FClassicCharacter& By) const
	{
		if (!bByScript) { return false; }
		// It is not behind her.
		if (By.Place[0] < Place[0] && By.Side < 0.0f) { return false; }
		if (Place[0] < By.Place[0] && 0.0f < By.Side) { return false; }
		const float Its = World.bGoesRound ? GoRound(Place[0], By.Place[0], World.Width) : Place[0];
		if (!(std::fabs(By.Place[0] - Its) < HerBreadth + OwnKind.Breadth)) { return false; }
		// One that strolls nowhere, its radius below nothing, is spoken to only face to face.
		return 0.0f <= Within || Side * By.Side != 1.0f;
	}

	uint8 FClassicTalker::MoodFor() const
	{
		const auto SpeaksFrom = [](const FClassicActor& Of)
		{
			const FSprite& Sprite = Of.Picture.Sprite;
			if (Of.bHidden) { return FPoint{}; }
			for (std::size_t Index = 0; Index < Sprite.BoxesUsed && Index < Sprite.Boxes.size(); ++Index)
			{
				const FSpriteBoxResult& Box = Sprite.Boxes[Index];
				if (Box.Box.Kind != SpeakerBox || Sprite.Tracks.size() <= Box.Track) { continue; }
				const float X = (Box.Corners[0].X + Box.Corners[2].X) * 0.5f, Y = (Box.Corners[0].Y + Box.Corners[2].Y) * 0.5f;
				return TransformPoint(Sprite.Tracks[Box.Track].World, X, Y);
			}
			return FPoint{};
		};
		const FPoint Hers = World.Played != nullptr ? SpeaksFrom(*World.Played) : FPoint{}, Own = SpeaksFrom(*this);
		std::array<float, 2> Way{Hers[0] - Own[0], Hers[1] - Own[1]};
		if (Side < 0.0f) { Way[0] = -Way[0]; }
		const float Angle = -Atan2f(-Way[1], Way[0]) * Degrees;
		if (Angle < -Behind) { return 4; }
		if (Behind < Angle) { return 3; }
		if (MoodFrom < Angle && Angle < Behind) { return 2; }
		return -Behind < Angle && Angle < -MoodFrom ? 1 : 0;
	}

	void FClassicTalker::Do()
	{
		if (Picture.Sprite.Animation < 0) { Animate(Shared::Stands); }
		(void)Fall(Gravity, MostFall);
		LeavesOnCancel();
		if (HasCoins(OwnKind.Number) && (State() == CoinOn || State() == CoinOff))
		{
			bHoldsCoin = State() == CoinOn;
			if (bHoldsCoin) { Coin = Key.Integers[0]; }
			SetState(InScene);
			return;
		}
		switch (State())
		{
		case Idle: Stands(); break;
		case TalkIsOver:
			if (World.Talks != nullptr) { World.Talks->ShowPanes(true); }
			SetState(Idle);
			break;
		case BeginsTalk: BeginTalk(); break;
		case TalkStart:
		case TalkEnd:
			HearsTalk(State() == TalkStart);
			break;
		default:
			if (FirstStroll <= State() && State() < FirstStroll + std::size(Rambles))
			{
				const FStroll& Stroll = Rambles[State() - FirstStroll];
				Strolls(Stroll.Distance, Stroll.Waits, Stroll.bTurns);
			}
			break;
		}
	}

	void FClassicTalker::LeavesOnCancel()
	{
		if (Steps() == 0 || !bByScript || !InStory() || World.Talks == nullptr || World.Played == nullptr) { return; }
		if (const FClassicPlayer* Her = World.Played->AsPlayer(); Her != nullptr && Her->Buttons().Pressed(EClassicButton::Cancel))
		{
			World.Talks->LeaveTalk();
		}
	}

	void FClassicTalker::HearsTalk(bool bStarts)
	{
		Talks = bStarts ? 1 : 2;
		SetState(InScene);
	}

	void FClassicTalker::Choose()
	{
		if (Within <= 0.0f) { SetState(Idle); }
		else { SetState(ClassicTalkerData::Strolls[static_cast<std::size_t>(Draw() & 15)]); }
	}

	void FClassicTalker::Stands()
	{
		if (Begins())
		{
			AnimateMood(Shared::Stands, Shared::EndsMood);
			Feels = 0;
		}
		if (AnimationOver()) { Animate(Shared::Stands); }
		if (0.0f < Within && StandsFor < Steps()) { Choose(); }
	}

	void FClassicTalker::Strolls(float Distance, int32 Waits, bool bTurns)
	{
		const float Slows = OwnKind.Pace[1];
		bool bSetsOut = false;
		if (Part() == 0)
		{
			if (0 < Feels) { Enter(2); }
			else
			{
				if (Begins())
				{
					Feels = 0;
					Animate(Shared::Stands);
				}
				(void)Slow(Slows);
				if (Waits < Steps()) { bSetsOut = true; }
				else if (const uint8 Now = StateBefore() == InScene ? 0 : MoodFor(); Now != 0 && Now != Feels)
				{
					Feels = Now;
					Enter(1);
				}
			}
		}
		if (Part() == 1)
		{
			if (Begins()) { AnimateMood(Shared::Stands, Shared::BeginsMood); }
			(void)Slow(Slows);
			if (AnimationOver()) { Enter(2); }
		}
		if (Part() == 2)
		{
			if (Begins()) { AnimateMood(Shared::Stands, Shared::HoldsMood); }
			(void)Slow(Slows);
			const uint8 Now = MoodFor();
			if (Waits < Steps() || Feels != Now) { Enter(3); }
		}
		if (Part() == 3)
		{
			if (Begins())
			{
				AnimateMood(Shared::Stands, Shared::EndsMood);
				Feels = 0;
			}
			(void)Slow(Slows);
			if (AnimationOver())
			{
				Feels = 0;
				Animate(Shared::Stands);
				if (Waits < Steps()) { bSetsOut = true; }
			}
		}
		if (bSetsOut) { Enter(4); }
		if (Part() == 4) { Walks(Distance); }
		if (Part() == 5)
		{
			Turns();
			if (AnimationOver())
			{
				Choose();
				return;
			}
		}
		if (Part() == 6 && Stops(bTurns))
		{
			Choose();
			return;
		}
		if (Part() == 7)
		{
			Turns();
			if (AnimationOver()) { Choose(); }
		}
	}

	bool FClassicTalker::IsAstray() const
	{
		const float Off = Place[0] - World.Around(Home);
		return (Side < 0.0f && Off < -Within) || (0.0f < Side && Within < Off);
	}

	bool FClassicTalker::IsAtEnd() const
	{
		if (!World.Bounds || World.bGoesRound) { return false; }
		return (Place[0] < (*World.Bounds)[0] && Side < 0.0f) || (0.0f < Side && (*World.Bounds)[2] < Place[0]);
	}

	void FClassicTalker::Walks(float Distance)
	{
		const float Gain = OwnKind.Pace[0], Most = OwnKind.Pace[2];
		if (Begins())
		{
			Feels = 0;
			Animate(Shared::SetsOut);
		}
		if (OwnKind.Leftward != NoneLeftward)
		{
			// It goes only in its stride, which it takes up anew each time.
			if (Picture.Sprite.Animation == AnimationOf(Shared::Walks)) { Push(Gain, Most); }
			if (!AnimationOver()) { return; }
		}
		else
		{
			Push(Gain, Most);
			if (!AnimationOver() && Picture.Sprite.Animation != AnimationOf(Shared::Walks))
			{
				if (IsAtEnd()) { Enter(5); }
				return;
			}
		}
		Animate(Shared::Walks);
		if (IsAstray() || Distance / Most < static_cast<float>(Steps())) { Enter(6); }
		if (IsAtEnd()) { Enter(5); }
	}

	bool FClassicTalker::Stops(bool bTurns)
	{
		const float Slows = OwnKind.Pace[1];
		if (OwnKind.Leftward != NoneLeftward)
		{
			if (Begins() && Picture.Sprite.Animation == AnimationOf(Shared::Walks)) { Animate(TrackKey() < HalfStride ? StopsEarly : StopsLate); }
			(void)Slow(Slows);
			if (!AnimationOver()) { return false; }
		}
		else
		{
			Animate(Shared::Stops);
			(void)Slow(Slows);
			if (0.0f < std::fabs(Speed[0]) && !AnimationOver()) { return false; }
		}
		if (!bTurns && !IsAstray()) { return true; }
		Enter(7);
		return false;
	}

	void FClassicTalker::Turns()
	{
		if (Begins() && Side != 0.0f)
		{
			Face(-Side);
			SetAnimation(AnimationOf(Shared::Turns));
		}
		(void)Slow(OwnKind.Pace[1]);
	}

	void FClassicTalker::BeginTalk()
	{
		FClassicCharacter* const Her = World.Played;
		const float Slows = OwnKind.Pace[1];
		if (Part() == 0)
		{
			(void)Slow(Slows);
			if (Begins())
			{
				if (World.Talks != nullptr && World.Talks->Ready(*this, TalkScene, TalkWords, false))
				{
					TalkMood = World.Talks->MoodOf(Name);
					if (FClassicPlayer* const Player = Her != nullptr ? Her->AsPlayer() : nullptr) { Player->TalkMood = World.Talks->MoodOf("player"); }
				}
				const int32 Now = Picture.Sprite.Animation;
				if (Now == AnimationOf(Shared::Walks) || Now == AnimationOf(Shared::SetsOut)) { Animate(Shared::Stops); }
			}
			if (Picture.Sprite.Animation == AnimationOf(Shared::Stops))
			{
				if (!AnimationOver() && Picture.Sprite.Animation != AnimationOf(Shared::Walks)) { return; }
				Feels = 0;
				Animate(Shared::Stands);
			}
			Enter(1);
		}
		if (Part() == 1)
		{
			(void)Slow(Slows);
			if (AnimationOf(Shared::Turns) != AnimationOf(Shared::Stands))
			{
				// It turns to her unless it faces her already.
				if (Her != nullptr && Her->Side != 0.0f && Side != -Her->Side)
				{
					Face(-Her->Side);
					SetAnimation(AnimationOf(Shared::Turns));
					return;
				}
				if (Picture.Sprite.Animation == AnimationOf(Shared::Turns) && !AnimationOver()) { return; }
			}
			Enter(2);
		}
		if (Part() == 2)
		{
			if (Begins())
			{
				Animate(Shared::Stands);
				Feels = 0;
				Stop();
			}
			if (Her == nullptr || Her->State() != InScene) { return; }
			Enter(3);
		}
		if (Part() == 3)
		{
			if (!Begins()) { return; }
			if (World.Talks != nullptr) { World.Talks->ShowPanes(false); }
			Enter(4);
		}
		if (Part() == 4)
		{
			if (Begins() && Feels == TalkMood)
			{
				AnimateMood(Shared::Stands, Shared::HoldsMood);
				Enter(7);
				return;
			}
			if (Feels != 0 && Picture.Sprite.Animation != AnimationOf(Shared::Stands)) { Enter(5); }
			else
			{
				Feels = 0;
				Animate(Shared::Stands);
				Enter(6);
			}
		}
		if (Part() == 5)
		{
			if (Begins())
			{
				AnimateMood(Shared::Stands, Shared::EndsMood);
				Feels = 0;
			}
			if (!AnimationOver() && Picture.Sprite.Animation != AnimationOf(Shared::Stands)) { return; }
			Enter(6);
		}
		if (Part() == 6)
		{
			if (Begins())
			{
				if (TalkMood != NoMood) { Feels = TalkMood; }
				AnimateMood(Shared::Stands, Shared::BeginsMood);
			}
			if (!AnimationOver() && Picture.Sprite.Animation != AnimationOf(Shared::Stands)) { return; }
			AnimateMood(Shared::Stands, Shared::HoldsMood);
			Enter(7);
		}
		if (Part() == 7)
		{
			if (World.Talks != nullptr) { World.Talks->PlayTalk(); }
			SetState(InScene);
		}
	}

	void FClassicTalker::ShowsTalk()
	{
		if (State() != InScene || Shared::Moods <= Feels) { return; }
		const int32 Now = Picture.Sprite.Animation;
		const auto IsAny = [this, Now](int32 First)
		{
			for (int32 Number = First; Number < First + Shared::Moods; ++Number)
			{
				if (Now == AnimationOf(Number)) { return true; }
			}
			return false;
		};
		switch (OwnKind.Mouth)
		{
		case LedInto:
			if (Talks == 2)
			{
				if (IsAny(Shared::Talking)) { Animate(Shared::Silent + Feels); }
				Talks = 0;
				return;
			}
			if (Talks != 1) { return; }
			if (TalkBegun == 0)
			{
				// Unless it talked already, its talk is led into from where it was.
				if (!IsAny(Shared::Silent) && !IsAny(Shared::Talking))
				{
					const int32 Kept = TrackKey();
					Animate(Shared::BeginsTalking + Feels);
					Picture.Sprite.RestoreTrackKey(Kept);
					TalkBegun = 1;
					return;
				}
				TalkBegun = 2;
			}
			else if (TalkBegun == 1)
			{
				if (!AnimationOver()) { return; }
				TalkBegun = 2;
			}
			else if (TalkBegun != 2) { return; }
			Animate(Shared::Talking + Feels);
			Talks = 0;
			return;
		case Plain:
			if (Talks == 2) { Animate(Shared::Silent + Feels); }
			else if (Talks == 1) { Animate(Shared::Talking + Feels); }
			else { return; }
			Talks = 0;
			return;
		case KeepsTime:
			if (Talks == 2) { ChangeAnimation(AnimationOf(Shared::Silent + Feels), Picture.Sprite.Time); }
			else if (Talks == 1) { ChangeAnimation(AnimationOf(Shared::Talking + Feels), Picture.Sprite.Time); }
			else { return; }
			Talks = 0;
			return;
		default: return;
		}
	}

	void FClassicTalker::Prepare(bool bHeld)
	{
		FClassicCharacter::Prepare(bHeld);
		// It is drawn behind her.
		if (World.Played != nullptr) { Layer = static_cast<uint8>(World.Played->Layer - 1); }
	}

	void FClassicTalker::ShowUnder(bool) { ShowsTalk(); }

	void FClassicTalker::ShowOver(bool bHeld)
	{
		if (OwnKind.Mouth == MouthOver && State() == InScene && Talks == 1 && OwnMouth.Sprite.Set != nullptr && Feels < Shared::Moods)
		{
			OwnMouth.Change(AnimationOf(Shared::Mouth + Feels));
			ShowWith(OwnMouth, std::nullopt, bHeld);
		}
		Marked = Marked < MarkGoal ? std::min(Marked + MarkFades, MarkGoal) : std::max(Marked - MarkFades, MarkGoal);
		if (0 < Marked && Mark.Sprite.Set != nullptr)
		{
			const float Share = std::min(static_cast<float>(Marked) / static_cast<float>(MarkSeenFrom), 1.0f);
			const auto Alpha = static_cast<uint8>(TruncateToInt32(Share * 255.0f));
			Mark.Sprite.Colours[0] = Mark.Sprite.ColourTargets[0] = {255, 255, 255, Alpha};
			Mark.Sprite.ColourFades[0] = 0;
			ShowAlone(Mark, {Place[0], Place[1] + OwnKind.MarkHeight}, false, bHeld);
			Mark.Sprite.DisplayList = MarkView;
		}
		MarkGoal = 0;
		if (bHoldsCoin && HeldCoin.Sprite.Set != nullptr)
		{
			if (const std::optional<FPoint> At = MarkedPoint())
			{
				HeldCoin.Change(CoinAnimation + CoinsApart * Coin);
				ShowAlone(HeldCoin, *At, false, bHeld);
			}
		}
	}
}
