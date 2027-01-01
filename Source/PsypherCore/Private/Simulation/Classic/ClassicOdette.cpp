#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWaves.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <array>
#include <memory>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		/** What Odette strikes with, in the order it is written down. */
		enum EOdetteBlow : uint8 { OfCall, OfWeapon, OfSpider, OfChange, OfSpiderBelow };
		constexpr float Radian = 0.017453292f, NoEnd = 1e6f;
	}

	class FClassicOdette;

	/** What Odette strikes with away from her: the weapon she lets go along the ground, the spider that comes up under whom she is after, and a mine that lets a ghoul out. */
	class FClassicOdetteThing final : public FClassicFoe
	{
	public:
		enum EPart : uint8 { IsAway, IsWeapon, IsSpider, IsMine };

		FClassicOdetteThing(FClassicWorld& World, const FClassicFlags& Flags, FClassicOdette& InOf) : FClassicFoe(World, Flags, ItsKind), Of(InOf)
		{
			constexpr FClassicIconFiles OdetteIcon{{"ODET_ICON.MBS", "ODET_ICON.FTX"}, -9};
			SetIcon(OdetteIcon);
			SetMeets(PlayersBody, FoesBody);
		}

		bool IsAbout() const { return Part() != IsAway; }
		void GoesAs(EPart What)
		{
			Rest();
			ShadeIcon({});
			bHidden = false;
			bNoShadow = bNear = true;
			Enter(What);
		}
		/** Off at an angle over its way ahead. */
		void IsThrown(float Angle, float Fast)
		{
			Push(Cosf(Angle) * Fast, NoEnd);
			Lift(Sinf(Angle) * Fast, NoEnd);
			TurnToFlight();
		}

	private:
		static constexpr FClassicFoeKind ItsKind{0, {100, 100, 10, 60, 13, 0}, {"ODET.MBS", "ODET.FTX"}};
		enum EShows : int16 { MineFlies = 0x32, MineBursts = 0x33, WeaponGoes = 0x38, SpiderComes = 0x3A };

		bool Carry(uint8) override { return false; }
		void Choose() override {}
		void Do() override;
		void BeMine();

		FClassicOdette& Of;
	};

	/**
	 * Odette, the queen of the netherworld: with lamps that let ghouls out about her she calls dogs and creeps, sends her weapon along the
	 * ground and a spider under her; as a spider she runs, bites and mends, and dancing she strews mines. A penitente or two walk about her.
	 */
	class FClassicOdette final : public FClassicFoe
	{
	public:
		FClassicOdette(FClassicWorld& World, const FClassicFlags& Flags) : FClassicFoe(World, Flags, Odettes[0])
		{
			constexpr uint8 LayerOverGround = 3;
			constexpr int32 SteadyLong = 600;
			constexpr float Shade = 100.0f / 255.0f;
			ShadeIcon({Shade, Shade, Shade, 1.0f});
			Press(FallsDown | SlowsDown | SlowsAloft);
			SetLayer(LayerOverGround);
			SetMeets(PlayersBody, FoesBody);
			SteadyTime = SteadyLong;
			for (FClassicPicture* const Each : Pictures) { Each->Use(World.FindArt(Odettes[0].Art)); }
			Skirt.Set(ShowsSkirt);
		}

		std::span<FClassicPicture* const> Under() override { return Pictures; }

		/** A foe of hers of a kind and variant, unless there are as many as there may be of those one sends (null). */
		FClassicFoe* LetsOut(uint16 Kind, int32 Variant);
		/** How many mines there are. */
		int32 Mines = 0;

	private:
		enum EPosture : uint8 { IsWoman, IsSpider, Dances };
		enum EMove : uint8 { FightsHer, StaysThere, Turns, GoesThere, BecomesSpider, BeginsDance, Staggers, IsThrown, CallsOne, CallsCreeps, SendsWeapon, SendsSpider };
		enum EPart : uint8
		{
			LooksAtHer, Decides, Strikes, ChangesToSpider, ChangesToDance, CallsOneNow, CallsCreepsNow, SendsWeaponNow, SendsSpiderNow, LooksAgain, GoesNear,
			AsSpider, Runs, WaitsMending, StrewsMines,
		};
		enum EShows : int16
		{
			ShowsMoon = 0x05, ShowsSkirt, Standing, StandingElse, LampGoesOutAhead = 0x0D, LampGoesOutOver, LampGoesOutAnywhere, TurningRound = 0x11, Reeling = 0x17, FallsBack,
			GetsUp, DiesAsWoman = 0x1B, Changing = 0x20, ChangingBack, SpiderRuns, SpiderBacks, SpiderTurns, SpiderMends, SpiderMendEnds, SpiderReels, SpiderDies,
			CallingOne = 0x2E, CallingCreeps, DanceBegins, Dancing, DanceEnds = 0x34, DanceTurns, SendingWeapon = 0x37, SendingSpider = 0x39, SpiderIsBack = 0x3B, IsFrozen,
		};
		/** The lamps on her skirt that are lit: one over her, one ahead, or any other. */
		enum ELamp : uint8 { NoLamp, LampOver, LampAhead, LampElsewhere };
		/** Whom she sends: one of the ghouls, creeps, or a penitente. */
		struct FSends
		{
			FClassicGenerator *Ghouls = nullptr, *Creeps = nullptr, *Penitentes = nullptr;
		};

		void Do() override;
		void Reflect() override;
		void Choose() override { SetState(FightsHer); }
		bool Carry(uint8 Number) override;
		void Struck(FClassicCharacter* By) override { Hurt(By, Staggers, IsThrown); }
		void ShowsFrozen() override { Play(IsFrozen); }
		void ShowUnder(bool bHeld) override;
		/** The lamp that was lit goes out. */
		void LampGoesOut();

		/** The next part of her plan, with nothing pressed for the last one. */
		void GoesOnTo(uint8 Number)
		{
			Enter(Number);
			Release(~static_cast<uint32>(Lasting));
		}
		/** One made is put beside her. */
		void PutBeside(FClassicActor& One, const FPoint& Off) const
		{
			One.Face(Side);
			One.Place = {Side * Off[0] + Place[0], Off[1] + Place[1]};
		}
		void WaitsYet() { WaitsFor = std::max(WaitsFor - 1, 0); }

		bool FightHer();
		void Decide(float Off);
		void ChooseBlow(float Off);
		/** On her way to whom she is after, or away from them, when they are ahead and not so far off as she would have it. */
		void KeepsOff(float Off, bool bAhead, float Near);
		void RunAbout(float Off, bool bAhead);

		bool Stay();
		void HoldLamps();
		void StrewMine();
		bool Go();
		bool Change(EPosture To);
		bool Stagger();
		bool FallDown();
		bool SendWeapon();
		bool SendSpider();
		bool CallOne();
		bool CallCreeps();

		EPosture Posture = IsWoman;
		FSends Sends;
		FClassicOdetteThing *Weapon = nullptr, *Spider = nullptr;
		FClassicPicture Moon, Skirt;
		std::array<FClassicPicture*, 2> Pictures{&Moon, &Skirt};
		bool bMoon = false, bSkirt = false;
		ELamp Lamp = NoLamp, LampWas = NoLamp;
		/** The steps until a lamp can let a ghoul out again. */
		int32 LampRests = 0;
		/** Which of its turns her dance is at, and for how long she waits or goes on. */
		int32 Turn12 = 0;
		int32 WaitsFor = 0;
		/** She rises and sinks as she goes: how far on that is, and how deep. */
		int32 Swayed = 0;
		float Sways = 0.0f;
	};

	void FClassicOdetteThing::Do()
	{
		if (Part() == IsAway)
		{
			if (Begins())
			{
				Rest();
				Fade = 1.0f;
				ShadeIcon({});
				bNear = bNoShadow = bHidden = true;
			}
			Stance.bUntouched = true;
		}
		if (Part() == IsWeapon)
		{
			constexpr uint8 LayerOfWeapon = 2;
			constexpr int32 GoesFor = 301;
			constexpr float Pushed = 0.3f, Most = 5.0f, Fades = 0x1.6c16c2p-8f, Red = 40.0f / 255.0f;
			StrikeWith(OdetteBlows[OfWeapon]);
			bGroundless = true;
			if (Begins())
			{
				ShadeIcon({1.0f, Red, Red, 1.0f});
				bNoShadow = false;
				Restart(WeaponGoes);
				SetLayer(LayerOfWeapon);
			}
			if (Steps() < GoesFor) { Push(Pushed, Most); }
			else if (FadeAway(Fades)) { Enter(IsAway); }
		}
		if (Part() == IsSpider)
		{
			constexpr uint8 LayerOfSpider = 3;
			StrikeWith(OdetteBlows[OfSpiderBelow]);
			if (Begins())
			{
				Restart(SpiderComes);
				SetLayer(LayerOfSpider);
				ShadeIcon({0.0f, 0.0f, 0.0f, 1.0f});
			}
			else if (AnimationOver())
			{
				Enter(IsAway);
				return;
			}
		}
		if (Part() == IsMine) { BeMine(); }
	}

	void FClassicOdetteThing::BeMine()
	{
		enum : uint8 { Flies, Bursts };
		if (Beat() == Flies)
		{
			constexpr uint8 LayerOfMine = 4;
			constexpr int32 FliesFor = 90;
			constexpr float Slower = 0.98f;
			if (BeatBegins())
			{
				SetLayer(LayerOfMine);
				Restart(MineFlies);
				++Of.Mines;
			}
			if (FliesFor <= BeatSteps() || Landed()) { EnterBeat(Bursts); }
			Speed = {Speed[0] * Slower, Speed[1] * Slower};
		}
		if (Beat() != Bursts) { return; }
		if (BeatBegins())
		{
			Restart(MineBursts);
			Rest();
		}
		if (KeyBegins(1))
		{
			const int32 IfLanded = Landed() ? 3 : 0;
			struct FLet { uint16 Kind; int32 Variant; };
			static constexpr FLet Lets[]{{ClassicFoeKinds::GhoulBird, 1}, {ClassicFoeKinds::GhoulFish, 1}, {ClassicFoeKinds::GhoulDog, 4}};
			const FLet& One = Lets[Pick({1, 0, IfLanded})];
			if (FClassicFoe* const Out = Of.LetsOut(One.Kind, One.Variant))
			{
				Out->Face(Side);
				Out->Place = Place;
			}
		}
		if (AnimationOver())
		{
			LeaveAtOnce(0, 0);
			--Of.Mines;
		}
	}

	void FClassicOdette::Do()
	{
		if (Weapon == nullptr)
		{
			const auto Make = [this] { return static_cast<FClassicOdetteThing*>(&World.AddTo(*this, std::make_unique<FClassicOdetteThing>(World, Flags, *this))); };
			Weapon = Make();
			Spider = Make();
			const auto Send = [this](uint16 Kind, int32 AtOnce, int32 Variant)
			{
				FClassicSending Sending;
				Sending.Kind = Kind;
				Sending.Variants = {Variant, 0};
				Sending.All = -1;
				Sending.AtOnce = AtOnce;
				Sending.bFirstWaits = Sending.bOnlyWhenTold = true;
				return static_cast<FClassicGenerator*>(&World.AddTo(*this, std::make_unique<FClassicGenerator>(World, Flags, Sending)));
			};
			Sends = {Send(ClassicFoeKinds::GhoulDog, 3, 0), Send(ClassicFoeKinds::Creeps, 4, 0), Send(ClassicFoeKinds::Penitente, 2, 1)};
		}
		FClassicFoe::Do();
	}

	FClassicFoe* FClassicOdette::LetsOut(uint16 Kind, int32 Variant)
	{
		FClassicGenerator& From = Kind == ClassicFoeKinds::Creeps ? *Sends.Creeps : *Sends.Ghouls;
		From.SendsNow(Kind, Variant);
		return From.SendOneNow();
	}

	void FClassicOdette::Reflect()
	{
		constexpr float WholeTurn = 360.0f, HalfOfThem = 180.0f, Deeper = 0.1f, Deepest = 8.0f;
		constexpr int32 LastOfSway = 0xB3;
		bMoon = bSkirt = false;
		Lamp = NoLamp;
		if (FClassicFoe* const Lit = Sends.Penitentes->SendOneNow())
		{
			constexpr int32 Least = 200, Farther = 200;
			const float Off = static_cast<float>(Draw() % Farther + Least) * SideOf(0.0f);
			PutBeside(*Lit, {(Draw() & 1) != 0 ? -Off : Off, 0.0f});
			Lit->Face(Lit->SideOf(HerX()));
			// It follows her.
			Lit->Owner = this;
		}
		bNear = Stance.bHeavy = bFloats = true;
		Place[1] = Ground - (Cosf(static_cast<float>(Swayed) / HalfOfThem * WholeTurn * Radian) - 1.0f) * Sways;
		if ((Animation() == Standing || Animation() == StandingElse || Animation() == Dancing) && Speed[0] != 0.0f)
		{
			Sways = std::min(Deepest, Sways + Deeper);
			Swayed = Swayed < LastOfSway ? Swayed + 1 : 0;
			return;
		}
		Sways -= Deeper;
		if (Sways < 0.0f)
		{
			Sways = 0.0f;
			Swayed = 0;
		}
	}

	void FClassicOdette::ShowUnder(bool bHeld)
	{
		const auto Show = [&](FClassicPicture& One, int32 Shows, bool bIsShown)
		{
			if (bIsShown)
			{
				One.Change(Shows);
				ShowWith(One, {}, bHeld);
				return;
			}
			// It goes on by a step before it is shown the first time too.
			One.Set(Shows);
			One.bDue = true;
		};
		Show(Moon, ShowsMoon, bMoon);
		Show(Skirt, ShowsSkirt, bSkirt);
		if (Lamp == NoLamp) { LampGoesOut(); }
		LampWas = Lamp;
	}

	void FClassicOdette::LampGoesOut()
	{
		if (LampWas == NoLamp) { return; }
		FClassicEffect Out;
		Out.Of = this;
		Out.Place = Place;
		Out.bMirrored = Side < 0.0f;
		Out.bEndsAtMark = true;
		Out.Picture.Use(World.FindArt(Odettes[0].Art));
		Out.Picture.Set(LampWas == LampElsewhere ? LampGoesOutAnywhere : LampWas == LampAhead ? LampGoesOutAhead : LampGoesOutOver);
		Out.Picture.Sprite.DisplayList = Layer;
		World.Effects.push_back(std::move(Out));
	}

	bool FClassicOdette::Carry(uint8 Number)
	{
		switch (Number)
		{
			case FightsHer: return FightHer();
			case StaysThere: return Stay();
			case Turns:
				MoveBy(OdetteMoves);
				if (Posture == IsSpider) { StrikeWith(OdetteBlows[OfSpider]); }
				return TurnsAbout(Posture == Dances ? DanceTurns : Posture == IsSpider ? SpiderTurns : TurningRound);
			case GoesThere: return Go();
			case BecomesSpider: return Change(IsSpider);
			case BeginsDance: return Change(Dances);
			case Staggers: return Stagger();
			case IsThrown: return FallDown();
			case CallsOne: return CallOne();
			case CallsCreeps: return CallCreeps();
			case SendsWeapon: return SendWeapon();
			case SendsSpider: return SendSpider();
			default: return false;
		}
	}

	void FClassicOdette::Decide(float Off)
	{
		constexpr float Little = 0.33f, Half = 0.66f, Near = 300.0f, Far = 900.0f;
		if (Posture != IsWoman)
		{
			// She may stay as she is for a while, before she is a woman again.
			const int32 GoesOn = WaitsFor != 0 ? 15 : 0;
			const bool bEnds = Pick({GoesOn, 1}) == 1;
			if (Posture == IsSpider) { Enter(bEnds ? ChangesToSpider : WaitsMending); }
			else { Enter(bEnds ? ChangesToDance : StrewsMines); }
			return;
		}
		constexpr int32 WaitsAtLeast = 30, More = 30;
		WaitsFor = WaitsAtLeast + Draw() % More;
		static constexpr uint8 Goes[]{LooksAgain, ChangesToSpider, ChangesToDance, Strikes};
		const float Left = ShareOfLife();
		const int32 Nearer = Off < Far ? 1 : 0;
		std::size_t Which = 0;
		if (Left < Little) { Which = Off < Near ? Pick({1, 4, 3, 8}) : Pick({1, Nearer * 2 + 3, Nearer + 3, 4}); }
		else if (Left < Half) { Which = Off < Near ? Pick({1, 1, 0, 4}) : Pick({1, Nearer + 1, 2, Nearer * 2}); }
		else { Which = Off < Near ? Pick({1, 0, 0, 2}) : Pick({3 - Nearer, 0, 1, Nearer}); }
		Enter(Goes[Which]);
	}

	void FClassicOdette::ChooseBlow(float Off)
	{
		constexpr float Near = 300.0f, Far = 900.0f, Reach = 600.0f;
		const int32 Nearby = Off < Near ? 3 : 1, Within = IsWithin(Reach, Reach) ? 1 : Off < Near ? 3 : Off < Far ? 1 : 0;
		static constexpr uint8 Goes[]{CallsOneNow, CallsCreepsNow, SendsWeaponNow, SendsSpiderNow};
		Enter(Goes[Pick({Nearby, 3, Weapon->IsAbout() ? 0 : 3, Within})]);
	}

	void FClassicOdette::KeepsOff(float Off, bool bAhead, float Near)
	{
		constexpr float Far = 600.0f;
		if (!Begins() || !bAhead || (Near <= Off && Off <= Far)) { return; }
		Hold(Far < Off ? WayAhead() : WayBack());
	}

	void FClassicOdette::RunAbout(float Off, bool bAhead)
	{
		constexpr float Near = 800.0f, Far = 1200.0f;
		int32 Goes = 0, Backs = 0;
		if (Off <= Near)
		{
			if (IsWithin(Near, 0.0f))
			{
				Goes = 3;
				Backs = 12;
			}
		}
		else if (bAhead)
		{
			Goes = Off <= Far ? 11 : 13;
			Backs = 16 - 1 - Goes;
		}
		switch (Pick({1, Goes, Backs}))
		{
			case 0: Enter(WaitsMending); break;
			case 1:
				Enter(Runs);
				Hold(WayAhead());
				break;
			default:
				Enter(Runs);
				Hold(WayBack());
				break;
		}
	}

	bool FClassicOdette::FightHer()
	{
		const float Off = OffHer();
		const bool bAhead = 0.0f < SideOf(HerX()) * Side;
		if (Part() == LooksAtHer)
		{
			TurnsToHer(LooksAtHer);
			if (Carry(Turns)) { GoesOnTo(Decides); }
		}
		if (Part() == Decides) { Decide(Off); }
		if (Part() == Strikes)
		{
			if (Posture != IsWoman)
			{
				Enter(Strikes);
				return false;
			}
			ChooseBlow(Off);
		}
		if (Part() == ChangesToSpider && Carry(BecomesSpider))
		{
			if (Posture == IsWoman) { return true; }
			constexpr int32 StaysSo = 300;
			WaitsFor = StaysSo;
			GoesOnTo(AsSpider);
		}
		if (Part() == ChangesToDance && Carry(BeginsDance))
		{
			if (Posture == IsWoman) { return true; }
			constexpr int32 DancesFor = 300;
			WaitsFor = DancesFor;
			GoesOnTo(StrewsMines);
		}
		struct FAfter { uint8 Part; uint8 Move; int32 Waits; };
		static constexpr FAfter Blows[]{{CallsOneNow, CallsOne, 60}, {CallsCreepsNow, CallsCreeps, 60}, {SendsWeaponNow, SendsWeapon, 120}, {SendsSpiderNow, SendsSpider, 180}};
		for (const FAfter& Each : Blows)
		{
			if (Part() != Each.Part || !Carry(Each.Move)) { continue; }
			WaitsFor = Each.Waits;
			GoesOnTo(LooksAgain);
		}
		if (Part() == LooksAgain)
		{
			TurnsToHer(LooksAgain);
			if (Carry(Turns)) { GoesOnTo(GoesNear); }
		}
		if (Part() == GoesNear)
		{
			constexpr float Near = 250.0f;
			KeepsOff(Off, bAhead, Near);
			const bool bOver = Carry(GoesThere);
			WaitsYet();
			return bOver || WaitsFor == 0;
		}
		if (Part() == AsSpider) { RunAbout(Off, bAhead); }
		if (Part() == Runs)
		{
			constexpr int32 AtMost = 300, MayStopEvery = 60, StopsOnceIn = 3;
			const int32 Gone = Steps();
			if (Presses(AnyWay) && (AtMost <= Gone || (MayStopEvery <= Gone && Gone % MayStopEvery == 0 && Draw() % StopsOnceIn == 0))) { Hold(0); }
			if (Carry(GoesThere)) { GoesOnTo(WaitsMending); }
		}
		if (Part() == WaitsMending)
		{
			constexpr int32 AtLeast = 60;
			WaitsYet();
			const bool bOver = Carry(StaysThere);
			return !bAhead || (bOver && (WaitsFor == 0 || AtLeast <= Steps()));
		}
		if (Part() == StrewsMines)
		{
			constexpr float Near = 450.0f;
			constexpr int32 AtLeast = 30;
			KeepsOff(Off, bAhead, Near);
			WaitsYet();
			Carry(StaysThere);
			return !bAhead || WaitsFor == 0 || AtLeast <= Steps();
		}
		return false;
	}

	void FClassicOdette::HoldLamps()
	{
		constexpr int32 LitOver = 8, LitAhead = 1, LitAheadToo = 0x0E, RestsFor = 60;
		constexpr float Ahead = 700.0f, Behind = 200.0f;
		bMoon = bSkirt = true;
		const int32 Shown = TrackKeyOf(Skirt.Sprite, 0);
		Lamp = Shown == LitAhead || Shown == LitAheadToo ? LampAhead : Shown == LitOver ? LampOver : LampElsewhere;
		if (LampRests != 0)
		{
			--LampRests;
			return;
		}
		if (Lamp == LampElsewhere) { return; }
		if (IsWithin(Ahead, Behind))
		{
			struct FLet { uint16 Kind; int32 Variant; };
			static constexpr FLet Lets[]{{ClassicFoeKinds::GhoulBird, 2}, {ClassicFoeKinds::GhoulFish, 2}, {ClassicFoeKinds::GhoulBird, 3}};
			if (const std::size_t Which = Pick({7, 1, 4, 2}); Which != 0)
			{
				if (FClassicFoe* const Out = LetsOut(Lets[Which - 1].Kind, Lets[Which - 1].Variant)) { PutBeside(*Out, {}); }
			}
		}
		LampRests = RestsFor;
	}

	void FClassicOdette::StrewMine()
	{
		constexpr std::size_t OfHands = 3;
		constexpr int32 Room = 3, Round = 12;
		if (!KeyBegins(6, OfHands) && !KeyBegins(8, OfHands) && !KeyBegins(2, OfHands) && !KeyBegins(4, OfHands)) { return; }
		struct FThrow { float Angle, Fast; };
		static constexpr FThrow Throws[]{{-0x1.657184p-1f, 6.0f}, {0x1.1740bp+1f, 10.0f}, {}, {}, {0x1.eb7c16p-1f, 10.0f}, {0x1.0c1524p+2f, 5.5f}, {}, {},
			{0.0f, 6.0f}, {0x1.657184p+1f, 5.5f}, {}, {}};
		const FThrow& How = Throws[Turn12];
		if (How.Fast != 0.0f && Sends.Ghouls->StillThere() + Mines < Room)
		{
			constexpr FPoint FromHand{180.0f, -300.0f};
			auto& Mine = static_cast<FClassicOdetteThing&>(World.AddTo(*this, std::make_unique<FClassicOdetteThing>(World, Flags, *this)));
			Mine.Owner = this;
			Mine.GoesAs(FClassicOdetteThing::IsMine);
			PutBeside(Mine, FromHand);
			Mine.IsThrown(How.Angle, How.Fast);
		}
		Turn12 = (Turn12 + 1) % Round;
	}

	bool FClassicOdette::Stay()
	{
		bool bOver = false;
		if (Posture == IsSpider)
		{
			constexpr int32 MendsEvery = 60;
			constexpr float Mends = 0.04f;
			StrikeWith(OdetteBlows[OfSpider]);
			if (BeatBegins()) { Play(SpiderMends); }
			else
			{
				if (BeatSteps() % MendsEvery == 0) { Mend(std::max(1, TruncateToInt32(static_cast<float>(MostLife()) * Mends)), false); }
				bOver = AnimationOver();
			}
		}
		else if (Posture == IsWoman)
		{
			constexpr int32 ElseOnceIn = 5;
			if (!BeatBegins()) { bOver = AnimationOver(); }
			else if (Animation() == StandingElse) { Play(AnimationOver() ? Standing : StandingElse); }
			else { Play(Animation() == Standing && AnimationOver() && Draw() % ElseOnceIn == 0 ? StandingElse : Standing); }
			HoldLamps();
		}
		else
		{
			if (!BeatBegins()) { bOver = AnimationOver(); }
			else
			{
				if (Animation() != Dancing) { Turn12 = 0; }
				Play(Dancing);
			}
			if (Presses(AnyWay)) { GoBy(OdetteMoves); }
			StrewMine();
			bMoon = true;
		}
		MoveBy(OdetteMoves);
		return bOver;
	}

	bool FClassicOdette::Go()
	{
		enum : uint8 { SetsOff, Begun, GoesAhead, GoesBack, IsOver };
		constexpr int32 StopsAt = 10;
		bGrips = true;
		if (Posture == IsWoman)
		{
			if (Stay()) { return true; }
			if (Presses(AnyWay)) { GoBy(OdetteMoves); }
			return false;
		}
		StrikeWith(OdetteBlows[OfSpider]);
		if (Beat() == SetsOff)
		{
			if (!BeatBegins())
			{
				if (AnimationOver()) { EnterBeat(Begun); }
			}
			else if (Animation() == SpiderMends) { Play(SpiderMendEnds); }
			else { EnterBeat(Begun); }
		}
		const uint32 Way = Presses() & AnyWay;
		if (Beat() == Begun)
		{
			if (Way == 0) { return true; }
			EnterBeat(Way == WayAhead() ? GoesAhead : GoesBack);
		}
		if (Beat() == GoesAhead)
		{
			if (BeatBegins()) { Restart(SpiderRuns); }
			if (Way != WayAhead() && KeyBegins(StopsAt)) { EnterBeat(IsOver); }
			Stride(OdetteSpiderAhead);
		}
		if (Beat() == GoesBack)
		{
			if (BeatBegins()) { Restart(SpiderBacks); }
			if (Way != WayBack() && AnimationOver()) { EnterBeat(IsOver); }
			Stride(OdetteSpiderBack);
		}
		MoveBy(OdetteMoves);
		return Beat() == IsOver;
	}

	bool FClassicOdette::Change(EPosture To)
	{
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins())
			{
				if (Posture == Dances) { Play(DanceEnds); }
				else if (Posture == IsSpider) { Play(Animation() == SpiderMends ? SpiderMendEnds : ChangingBack); }
				else { Play(To == Dances ? DanceBegins : Changing); }
			}
			else if (AnimationOver())
			{
				if (Posture == IsSpider && Animation() == SpiderMendEnds)
				{
					Play(ChangingBack);
					return false;
				}
				Posture = Posture == IsWoman ? To : IsWoman;
				bOver = true;
			}
			constexpr std::size_t OfBody = 2;
			constexpr int32 SoftFrom = 5;
			if (Animation() == ChangingBack && SoftFrom <= TrackKey(OfBody)) { Stance.bHarmless = true; }
		}
		if (To == IsSpider)
		{
			constexpr int32 StrikesFrom = 0x0B, StrikesUntil = 0x10;
			const int32 At = TrackKey(1);
			StrikeWith(OdetteBlows[Posture == IsWoman && StrikesFrom <= At && At < StrikesUntil ? OfChange : OfSpider]);
		}
		else { bMoon = true; }
		MoveBy(OdetteMoves);
		return bOver;
	}

	bool FClassicOdette::Stagger()
	{
		enum : uint8 { Begun, AsWoman, AsItsBody };
		constexpr float Throws = 0.3f;
		bool bOver = false;
		if (Beat() == Begun)
		{
			EnterBeat(Posture == IsSpider ? AsItsBody : AsWoman);
			Posture = IsWoman;
		}
		if (BeatBegins())
		{
			FaceStriker();
			ThrowByBlow(Throws, Throws, true, true, {Throws, Throws});
			Restart(Beat() == AsWoman ? Reeling : SpiderReels);
		}
		else { bOver = AnimationOver(); }
		if (Beat() == AsWoman) { bMoon = true; }
		else { Stance.bHarmless = true; }
		MoveBy(OdetteMoves);
		return bOver;
	}

	bool FClassicOdette::FallDown()
	{
		enum : uint8 { Begun, Falls, StandsUp, Dies, SpiderFalls, SpiderDiesNow };
		constexpr float Throws = 0.3f;
		bool bOver = false;
		if (Beat() == Begun)
		{
			const bool bDead = Life() < 1;
			EnterBeat(Posture == IsSpider ? (bDead ? SpiderDiesNow : SpiderFalls) : bDead ? Dies : Falls);
			Posture = IsWoman;
		}
		const auto FallsBy = [&](EShows With)
		{
			FaceStriker();
			ThrowByBlow(Throws, Throws, true, true, {Throws, Throws});
			Restart(With);
		};
		if (Beat() == Falls)
		{
			if (BeatBegins()) { FallsBy(FallsBack); }
			else if (AnimationOver()) { EnterBeat(StandsUp); }
			bMoon = true;
		}
		if (Beat() == StandsUp)
		{
			if (BeatBegins()) { Restart(GetsUp); }
			else { bOver = AnimationOver(); }
			bMoon = true;
		}
		if (Beat() == SpiderFalls)
		{
			if (BeatBegins()) { FallsBy(SpiderReels); }
			else { bOver = AnimationOver(); }
		}
		if (Beat() == Dies || Beat() == SpiderDiesNow)
		{
			if (BeatBegins()) { Restart(Beat() == Dies ? DiesAsWoman : SpiderDies); }
			else
			{
				bOver = AnimationOver();
				if (bOver) { SetState(StaysDead); }
			}
		}
		MoveBy(OdetteMoves);
		return bOver;
	}

	bool FClassicOdette::CallOne()
	{
		constexpr int32 CallsAt = 1;
		constexpr std::size_t OfHand = 2;
		constexpr FPoint AheadOfHer{220.0f, 0.0f};
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins()) { Restart(CallingOne); }
			if (KeyBegins(CallsAt, OfHand))
			{
				constexpr int32 DigsItselfIn = 4;
				const bool bDog = Pick({3, 1}) == 0;
				if (FClassicFoe* const Out = bDog ? LetsOut(ClassicFoeKinds::GhoulDog, DigsItselfIn) : LetsOut(ClassicFoeKinds::Creeps, RaisedCreeps))
				{
					if (!bDog) { RaiseClassicCreeps(*Out); }
					PutBeside(*Out, AheadOfHer);
				}
			}
			bOver = AnimationOver();
		}
		bMoon = true;
		MoveBy(OdetteMoves);
		return bOver;
	}

	bool FClassicOdette::CallCreeps()
	{
		constexpr int32 CallsAt = 0x0F, First = -300, Apart = 500, Room = 4;
		constexpr float Strewn = 100.0f, Under = 200.0f;
		StrikeWith(OdetteBlows[OfCall]);
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins()) { Restart(CallingCreeps); }
			if (KeyBegins(CallsAt, 1))
			{
				const int32 Many = Room - Sends.Creeps->StillThere();
				for (int32 Each = 0; Each < Many; ++Each)
				{
					FClassicFoe* const Out = LetsOut(ClassicFoeKinds::Creeps, RaisedCreeps);
					if (Out == nullptr) { continue; }
					PutBeside(*Out, {static_cast<float>(TruncateToInt32(Between(-Strewn, Strewn)) + First + Each * Apart), Under});
				}
			}
			bOver = AnimationOver();
		}
		bMoon = true;
		MoveBy(OdetteMoves);
		return bOver;
	}

	bool FClassicOdette::SendWeapon()
	{
		constexpr int32 LetsGoAt = 6;
		constexpr std::size_t OfHand = 2;
		StrikeWith(OdetteBlows[OfWeapon]);
		bool bOver = false;
		if (Beat() == 0)
		{
			if (BeatBegins()) { Restart(SendingWeapon); }
			bOver = AnimationOver();
			if (KeyBegins(LetsGoAt, OfHand))
			{
				Weapon->GoesAs(FClassicOdetteThing::IsWeapon);
				PutBeside(*Weapon, {});
			}
		}
		bMoon = true;
		MoveBy(OdetteMoves);
		return bOver;
	}

	bool FClassicOdette::SendSpider()
	{
		enum : uint8 { LetsItGo, Waits, IsUnderHer, IsBack };
		constexpr int32 WaitsFirst = 90;
		StrikeWith(OdetteBlows[OfCall]);
		bool bOver = false;
		if (Beat() == LetsItGo)
		{
			if (BeatBegins()) { Restart(SendingSpider); }
			else if (AnimationOver()) { EnterBeat(Waits); }
		}
		if (Beat() == Waits && WaitsFirst <= BeatSteps()) { EnterBeat(IsUnderHer); }
		if (Beat() == IsUnderHer)
		{
			if (BeatBegins())
			{
				Spider->GoesAs(FClassicOdetteThing::IsSpider);
				PutBeside(*Spider, {});
				if (const FClassicCharacter* const She = Her()) { Spider->Place = {She->Place[0], She->Ground}; }
			}
			if (!Spider->IsAbout()) { EnterBeat(IsBack); }
		}
		if (Beat() == IsBack)
		{
			if (BeatBegins()) { Restart(SpiderIsBack); }
			bOver = AnimationOver();
		}
		MoveBy(OdetteMoves);
		return bOver;
	}

	std::unique_ptr<FClassicFoe> MakeClassicOdette(FClassicWorld& World, const FClassicFlags& Flags) { return std::make_unique<FClassicOdette>(World, Flags); }
}
