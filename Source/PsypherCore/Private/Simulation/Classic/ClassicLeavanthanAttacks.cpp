#include "Simulation/Classic/ClassicFade.h"
#include "Simulation/Classic/ClassicLeavanthan.h"
#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Simulation
{
	namespace
	{
		using FPoint = FClassicActor::FPoint;

		constexpr float Degree = 0.017453292f;
		constexpr std::size_t AtMouth = 3;

		template <typename TBends>
		int32 StepsOf(const TBends& Bends)
		{
			int32 All = 0;
			for (const FClassicBend& Each : Bends) { All += Each.Steps; }
			return All;
		}

		/** Where a line from one place to another comes nearest to a third. */
		FPoint FootOn(const FPoint& From, const FPoint& To, const FPoint& Of)
		{
			const FPoint Way{To[0] - From[0], To[1] - From[1]}, Off{Of[0] - From[0], Of[1] - From[1]};
			const float Share = (Off[0] * Way[0] + Off[1] * Way[1]) / (Way[0] * Way[0] + Way[1] * Way[1]);
			return {Way[0] * Share + From[0], Way[1] * Share + From[1]};
		}
	}

	bool FClassicLeavanthan::HasAttack(uint8 Which) const
	{
		return std::ranges::any_of(Attacks, [Which](const FAttack& Each) { return Each.Is == Which; });
	}

	FClassicLeavanthan::FAttack* FClassicLeavanthan::FindAttack(uint8 Which)
	{
		const auto Found = std::ranges::find(Attacks, Which, &FAttack::Is);
		return Found == Attacks.end() ? nullptr : &*Found;
	}

	void FClassicLeavanthan::Begin(EAttack Which, int32 With)
	{
		constexpr uint8 WithSign = 4;
		if ((Which < WithSign && SignPart->ToldBy != FPart::Nobody) || HasAttack(Which)) { return; }
		Attacks.push_back({.Is = Which, .With = With});
	}

	void FClassicLeavanthan::HasMetHerBy(uint8 Attack)
	{
		if (FAttack* const It = FindAttack(Attack)) { ++It->Met; }
	}

	void FClassicLeavanthan::AfterTurns(bool bHeld)
	{
		// They go on whoever stands still, while the game is paused too, unless that is mended.
		if (Her() == nullptr || (bHeld && World.Mends.bAttacksWait)) { return; }
		for (std::size_t Which = 0; Which < Attacks.size(); ++Which)
		{
			FAttack& It = Attacks[Which];
			if (It.bOver) { continue; }
			if (It.Is == SlowsGame || It.Is == BlindsHer) { World.ShutWindows(); }
			Run(It);
			++It.Gone;
		}
	}

	void FClassicLeavanthan::Run(FAttack& It)
	{
		switch (It.Is)
		{
			case RainsBolts: return RainBolts(It);
			case StrikesHerWay: return StrikeHerWay(It);
			case StrikesARow: return StrikeARow(It);
			case RaisesSparks: return RaiseSparks(It);
			case SpitsBullets: return SpitBullets(It);
			case DropsBullets: return DropBullets(It);
			case HoldsBack: return HoldBack(It);
			case SwingsTail: return SwingTail(It);
			case Shakes:
			case ShakesAll: return Shake(It);
			case SlowsGame: return SlowGame(It);
			default: return BlindHer(It);
		}
	}

	bool FClassicLeavanthan::HasSigned(FAttack& It)
	{
		if (It.Enters()) { SignPart->Tell(It.Is); }
		return SignPart->Beat() == FPart::GoesOut;
	}

	template <std::size_t N>
	bool FClassicLeavanthan::IsSpent(const FAttack& It, const std::array<FPart*, N>& Those) const
	{
		return std::ranges::none_of(Those, [&It](const FPart* Each) { return Each->IsBusyFor(It.Is); }) && SignPart->ToldBy != It.Is;
	}

	template <std::size_t N>
	std::size_t FClassicLeavanthan::FirstWaiting(const std::array<FPart*, N>& Those)
	{
		return static_cast<std::size_t>(std::ranges::find_if(Those, [](const FPart* Each) { return Each->IsWaiting(); }) - Those.begin());
	}

	void FClassicLeavanthan::RainBolts(FAttack& It)
	{
		enum EStep : uint8 { Signs, LetsThem, Ends };
		constexpr int32 HowMany = 3, Every = 40;
		constexpr float Apart = 70.0f, More = 25.0f, Leans = 5.0f, Far = 1e6f, OverHer = 100.0f;
		constexpr FPoint FromHim{100.0f, -400.0f};
		if (It.Step == Signs && HasSigned(It))
		{
			It.Left = HowMany;
			It.Enter(LetsThem);
		}
		if (It.Step == LetsThem)
		{
			if (It.Left == 0 || 0 < It.Met) { It.Enter(Ends); }
			else if (const std::size_t Free = FirstWaiting(Bolts); It.Gone % Every == 0 && Free < Bolts.size())
			{
				FPart& Bolt = *Bolts[Free];
				Bolt.Tell(It.Is);
				const FPoint Hers{Her()->Place[0], Her()->Place[1] - OverHer}, From{Place[0] + FromHim[0], Place[1] + FromHim[1]};
				const float Angle = (Between(-Leans, Leans) + static_cast<float>(HowMany - It.Left) * Apart * 0.5f - More) * Degree;
				Bolt.PutAt(FootOn(From, {From[0] - Tanf(Angle) * Far, From[1] + Far}, Hers));
				Bolt.Tilt = Angle;
				Bolt.Face(EitherSide());
				--It.Left;
			}
		}
		if (It.Step == Ends && IsSpent(It, Bolts)) { It.bOver = true; }
	}

	void FClassicLeavanthan::StrikeHerWay(FAttack& It)
	{
		enum EStep : uint8 { Signs, LetsThem, Ends };
		constexpr int32 HowMany = 1, Every = 120;
		constexpr float OverHer = 100.0f, Ahead = 4.0f, LeansLeast = -97.0f, LeansMost = -83.0f;
		if (It.Step == Signs && HasSigned(It))
		{
			It.Left = HowMany;
			It.Enter(LetsThem);
		}
		if (It.Step == LetsThem)
		{
			if (It.Left == 0 || 0 < It.Met) { It.Enter(Ends); }
			else if (It.Gone % Every == 0)
			{
				if (const std::size_t Free = FirstWaiting(Bolts); Free < Bolts.size())
				{
					FPart& Bolt = *Bolts[Free];
					const FClassicCharacter& She = *Her();
					Bolt.Tell(It.Is);
					Bolt.PutAt({She.Place[0] + She.Speed[0] * Ahead, She.Place[1] - OverHer + She.Speed[1] * Ahead});
					Bolt.Face(EitherSide());
					Bolt.Tilt = Between(LeansLeast, LeansMost) * Degree;
				}
				--It.Left;
			}
		}
		if (It.Step == Ends && IsSpent(It, Bolts)) { It.bOver = true; }
	}

	void FClassicLeavanthan::StrikeARow(FAttack& It)
	{
		enum EStep : uint8 { Signs, LetsThem, Ends };
		constexpr int32 HowMany = 5, InMiddle = 3, Every = 45;
		constexpr float Apart = 200.0f, Leans = 5.0f;
		if (It.Step == Signs && HasSigned(It))
		{
			It.Left = HowMany;
			RowFrom = Her()->Place;
			RowWay = EitherSide();
			It.Enter(LetsThem);
		}
		if (It.Step == LetsThem)
		{
			if (It.Left == 0 || 0 < It.Met) { It.Enter(Ends); }
			else if (const std::size_t Free = FirstWaiting(Bolts); It.Gone % Every == 0 && Free < Bolts.size())
			{
				FPart& Bolt = *Bolts[Free];
				Bolt.Tell(It.Is);
				Bolt.PutAt({static_cast<float>(InMiddle - It.Left) * Apart * RowWay + RowFrom[0], RowFrom[1] + (Her()->Place[1] - RowFrom[1])});
				Bolt.Tilt = Between(Leans, -Leans) * Degree;
				Bolt.Face(EitherSide());
				--It.Left;
			}
		}
		if (It.Step == Ends && IsSpent(It, Bolts)) { It.bOver = true; }
	}

	void FClassicLeavanthan::RaiseSparks(FAttack& It)
	{
		enum EStep : uint8 { Signs, FindsCoil, LetsThem, Ends, IsOver };
		constexpr int32 WaitsForMarks = 60, Every = 30;
		if (It.Step == Signs)
		{
			if (It.bEnters) { SparkAt.fill(-1); }
			if (HasSigned(It)) { It.Enter(FindsCoil); }
		}
		if (It.Step == FindsCoil)
		{
			if (SparkCoil < 0)
			{
				SparkCoil = On;
				return;
			}
			const int32 Many = static_cast<int32>(MarksThere);
			if (FPart::FirstCoil <= SparkCoil && SparkCoil <= FPart::LastCoil && (Many != 0 || It.Gone < WaitsForMarks))
			{
				if (Many == 0) { return; }
				// On the way to the next coil those at its far end are left out.
				const bool bOnTheWay = Column == ((SparkCoil & 1) != 0 ? 4 : 2);
				It.Left = bOnTheWay ? Many / 2 + 1 : Many;
				It.Enter(LetsThem);
			}
			else { It.Enter(Ends); }
		}
		if (It.Step == LetsThem)
		{
			if (It.Left == 0) { It.Enter(Ends); }
			else if (const std::size_t Free = FirstWaiting(Sparks); It.Gone % Every == 0 && Free < Sparks.size())
			{
				SparkAt[Free] = It.Left - 1;
				Sparks[Free]->Tell(It.Is);
				Sparks[Free]->Face(EitherSide());
				--It.Left;
			}
		}
		if (It.Step == Ends && IsSpent(It, Sparks))
		{
			It.Enter(IsOver);
			SparkCoil = -1;
		}
		for (std::size_t Which = 0; Which < Sparks.size(); ++Which)
		{
			const std::size_t At = static_cast<std::size_t>(SparkAt[Which]);
			if (Sparks[Which]->IsBusyFor(It.Is) && At < Marks.size()) { Sparks[Which]->PutAt(Marks[At]); }
		}
		if (It.Step == IsOver) { It.bOver = true; }
	}

	std::vector<int32> FClassicLeavanthan::ShuffledSpots(uint32 Bits)
	{
		std::vector<int32> Those;
		for (int32 Spot = 0; Bits >> Spot != 0; ++Spot) { if ((Bits >> Spot & 1) != 0) { Those.push_back(Spot); } }
		const int32 Many = static_cast<int32>(Those.size());
		for (int32 Which = 0; Which < Many; ++Which)
		{
			const int32 Other = (Which + 1 + Draw() % (Many - 1)) % Many;
			std::swap(Those[static_cast<std::size_t>(Which)], Those[static_cast<std::size_t>(Other)]);
		}
		return Those;
	}

	float FClassicLeavanthan::AnyQuarter()
	{
		constexpr int32 Quarter = 90, Half = 45;
		return static_cast<float>(Draw() % 4 * Quarter + Half) * Degree;
	}

	void FClassicLeavanthan::BulletsFly(uint8 For, const FPoint& First, const FPoint& Apart, int32 InARow)
	{
		for (std::size_t Which = 0; Which < Bullets.size(); ++Which)
		{
			FPart& Bullet = *Bullets[Which];
			if (!Bullet.IsBusyFor(For) || Bullet.Beat() != FPart::Strikes) { continue; }
			FBends& Way = BulletWays[Which];
			Way[1].At = {World.Around(First[0] + static_cast<float>(Bullet.Spot % InARow) * Apart[0]), First[1] + static_cast<float>(Bullet.Spot / InARow) * Apart[1]};
			Way[0].At[0] += static_cast<float>(TruncateToInt32(World.CameraWentRound));
			const int32 Gone = Bullet.BeatSteps() + 1;
			if (Gone < StepsOf(Way)) { Bullet.PutAt(PlaceOnCurve(Way, Gone)); }
			else { Bullet.EnterBeat(FPart::Swells); }
		}
	}

	void FClassicLeavanthan::SpitBullets(FAttack& It)
	{
		enum EStep : uint8 { IsNew, Spits, Fly, Ends };
		constexpr uint32 Grid = 0x2888A2A;
		constexpr int32 HowMany = 4, Every = 15, Lasts = 250, LastsMore = 20, InARow = 7;
		constexpr float Slowest = 1500.0f, Fastest = 3000.0f, Up = 25.0f, Leans = 30.0f, ComesBy = 1000.0f;
		constexpr FPoint First{385.7143f, 252.0f}, Apart{128.57143f, 168.0f};
		if (It.Step == IsNew)
		{
			It.Left = HowMany;
			Spots = ShuffledSpots(Grid);
			It.Enter(Spits);
		}
		if (It.Step == Spits)
		{
			if (It.Left * Every <= It.Gone) { It.Enter(Fly); }
			else if (const std::size_t Free = FirstWaiting(Bullets); It.Gone % Every == 0 && Free < Bullets.size())
			{
				Bullets[Free]->Tell(It.Is);
				Bullets[Free]->Spot = Spots[static_cast<std::size_t>(It.Gone / Every)];
				const float Fast = Between(Slowest, Fastest);
				const float Rises = (Between(Leans, -Leans) + Up) * Degree, Comes = AnyQuarter();
				FBends& Way = BulletWays[Free];
				Way = {};
				Way[0] = {Mark(AtMouth).value_or(FPoint{}), {Fast * Cosf(Rises), Fast * Sinf(Rises)}, Lasts + Draw() % LastsMore};
				Way[1].Goes = {Cosf(Comes) * ComesBy, Sinf(Comes) * ComesBy};
			}
		}
		if (It.Step == Fly && std::ranges::none_of(Bullets, [&It](const FPart* Each) { return Each->IsBusyFor(It.Is); })) { It.Enter(Ends); }
		if (It.Step < Ends) { BulletsFly(It.Is, {Seen[0] - First[0], Seen[1] - First[1]}, Apart, InARow); }
		else { It.bOver = true; }
	}

	void FClassicLeavanthan::DropBullets(FAttack& It)
	{
		enum EStep : uint8 { IsNew, Fly, Ends };
		constexpr uint32 Grid = 0xDEFEE;
		constexpr int32 HowMany = 6, Lasts = 130, Later = 30, LastsMore = 60, InARow = 5;
		constexpr float Beside = 600.0f, LeavesBy = 2000.0f, ComesBy = 100.0f;
		constexpr FPoint FromView{0.0f, -800.0f}, First{360.0f, 268.8f}, Apart{180.0f, 134.4f};
		if (It.Step == IsNew)
		{
			Spots = ShuffledSpots(Grid);
			for (int32 Which = 0; Which < HowMany; ++Which)
			{
				const std::size_t Free = FirstWaiting(Bullets);
				if (Free == Bullets.size()) { break; }
				FBends& Way = BulletWays[Free];
				Way = {};
				Way[0].At = {Between(Beside, -Beside) + (Seen[0] + FromView[0]), Seen[1] + FromView[1]};
				Way[0].Steps = Draw() % LastsMore + Lasts + Later * Which;
				const float Off = AnyQuarter(), In = AnyQuarter();
				Way[0].Goes = {Sinf(Off) * LeavesBy, Cosf(Off) * LeavesBy};
				Way[1].Goes = {Sinf(In) * ComesBy, Cosf(In) * ComesBy};
				Bullets[Free]->Tell(It.Is);
				Bullets[Free]->Spot = Spots[static_cast<std::size_t>(Which)];
			}
			It.Enter(Fly);
		}
		if (It.Step == Fly && std::ranges::none_of(Bullets, [&It](const FPart* Each) { return Each->IsBusyFor(It.Is); })) { It.Enter(Ends); }
		if (It.Step < Ends) { BulletsFly(It.Is, {Seen[0] - First[0], Seen[1] - First[1]}, Apart, InARow); }
		else { It.bOver = true; }
	}

	void FClassicLeavanthan::HoldBack(FAttack& It)
	{
		enum EStep : uint8 { IsNew, Comes, Stays, GoesOff, Ends };
		constexpr FPoint Outside{1800.0f, -800.0f}, Beside{550.0f, -550.0f}, Away{1800.0f, -200.0f};
		constexpr float Fast = 500.0f, Down = -1000.0f, Lowest = -200.0f, Straight = 90.0f;
		constexpr int32 ComesFor = 60, SettlesFor = 50, LeavesFor = 120, Heights = 5, Apart = 100;
		if (It.Step == IsNew)
		{
			BackRow = Row;
			It.Left = 0;
			It.Enter(Comes);
		}
		const FClassicActor& Coil = *Parts[static_cast<std::size_t>(BackRow)];
		const float Looks = Coil.Side;
		const FPoint Its = Coil.Place;
		BackPart->bHidden = It.Step == Stays && !(Row == On && Row == BackRow);
		if (It.Step == Comes)
		{
			if (It.Enters())
			{
				BackPart->Tilt = (Straight - Looks * Straight) * Degree;
				BackPart->Face(-1.0f);
				BackPart->Tell(It.Is);
				const float Height = static_cast<float>(Draw() % Heights * Apart) + Lowest + Beside[1];
				BackWay = {{{{Its[0] + Looks * Outside[0], Its[1] + Outside[1]}, {Looks * -Fast, Down}, ComesFor},
					{{Its[0] + Looks * Beside[0], Its[1] + Height}, {Looks * -Fast, 0.0f}, SettlesFor},
					{{Its[0] + Looks * Beside[0], Its[1] + Beside[1]}, {}, 0}, {}}};
			}
			if (It.Gone + 1 < StepsOf(BackWay)) { BackPart->PutAt(PlaceOnCurve(BackWay, It.Gone + 1)); }
			else { It.Enter(Stays); }
		}
		if (It.Step == Stays && (It.Left == -1 || IsDead())) { It.Enter(GoesOff); }
		if (It.Step == GoesOff)
		{
			if (It.Enters())
			{
				BackWay = {};
				BackWay[0] = {BackPart->Place, {}, LeavesFor};
				BackWay[1].At = {Its[0] + Looks * Away[0], Its[1] + Away[1]};
			}
			if (It.Gone + 1 < StepsOf(BackWay)) { BackPart->PutAt(PlaceOnCurve(BackWay, It.Gone + 1)); }
			else { It.Enter(Ends); }
			if (BackPart->IsOutOfSight() || Row != On || (Row != BackRow && RowStoodIn != BackRow)) { It.Enter(Ends); }
		}
		if (It.Step != Ends) { return; }
		BackRow = -1;
		BackPart->TellToGo();
		It.bOver = true;
	}

	void FClassicLeavanthan::SwingTail(FAttack& It)
	{
		constexpr float OverHer = 50.0f, Share = 0.06666667f, Most = 1e6f, NoLength = 1.1920929e-07f;
		const float Height = Her()->Place[1] - OverHer;
		if (It.Enters())
		{
			TailPart->Tell(It.Is);
			TailPart->Face(EitherSide());
			TailPart->PutInView(false);
		}
		if (TailPart->IsWaiting()) { It.bOver = true; }
		const FPoint From{World.Around(TailPart->Place[0]), TailPart->Place[1]};
		const FPoint Way{World.Around(Seen[0]) - From[0], (Place[1] <= Height ? Seen[1] : Height) - From[1]};
		const float Length = std::sqrt(Way[1] * Way[1] + Way[0] * Way[0]), Goes = std::min(Length * Share, Most);
		if (NoLength <= Length) { TailPart->PutAt({From[0] + Way[0] * (Goes / Length), From[1] + Way[1] * (Goes / Length)}); }
		else { TailPart->PutAt(From); }
	}

	void FClassicLeavanthan::Shake(FAttack& It)
	{
		constexpr int32 AllCoils = FPart::LastCoil + 1;
		const bool bAll = It.Is == ShakesAll;
		bool& bIsOn = bAll ? bShakesAll : bShakes;
		if (It.Enters())
		{
			bIsOn = true;
			const bool bFarther = Column == 3 || (Column < 3 ? (Row & 1) == 0 : (Row & 1) != 0);
			It.Left = bAll ? AllCoils : std::min(Row + (bFarther ? 2 : 1), AllCoils);
			return SeesWhatIsThere();
		}
		const bool bIsOffCoils = On < 0 || FPart::LastCoil < On, bIsPast = !bAll && It.Left <= Row;
		if ((!bIsOffCoils && !bIsPast) || Her()->IsOffGround()) { return; }
		bIsOn = false;
		It.bOver = true;
	}

	void FClassicLeavanthan::SlowGame(FAttack& It)
	{
		/** How fast the game goes at first; how much slower in each step, and the slowest; then how much faster in each; and when. */
		struct FSlows { float To, Slowest, Slower, Faster; int32 For; };
		constexpr std::array<FSlows, 2> All{{{0.5f, 0.33f, 0.992f, 0.996f, 240}, {0.75f, 0.4f, 0.98f, 0.95f, 90}}};
		enum EStep : uint8 { IsNew, GoesSlower, ComesBack };
		const FSlows& With = All[static_cast<std::size_t>(It.With)];
		const int32 Gone = It.Gone;
		if (It.Step == IsNew)
		{
			World.Pace = With.To;
			It.Enter(GoesSlower);
		}
		const float Is = World.Pace;
		float Pace = 1.0f;
		if (It.Step == GoesSlower)
		{
			Pace = std::max(Is * With.Slower, With.Slowest);
			if (With.For <= Gone) { It.Enter(ComesBack); }
		}
		if (It.Step == ComesBack)
		{
			Pace = Is / With.Faster;
			if (1.0f <= Pace)
			{
				Pace = 1.0f;
				It.bOver = true;
			}
		}
		World.Pace = Pace;
	}

	void FClassicLeavanthan::BlindHer(FAttack& It)
	{
		using FShade = std::array<uint8, 4>;
		enum EStep : uint8 { Waits, Whitens, IsWhite, Darkens, Ends };
		constexpr FShade Glow{0xFF, 0xFF, 0xC4, 0}, White{0xFF, 0xFF, 0xFF, 0xFF}, Black{0, 0, 0, 0xFF};
		constexpr int32 WaitsFor = 540, WhitensFor = 360, StaysFor = 30, DarkensFor = 70;
		FClassicFade* const Screen = World.Screen;
		if (Screen == nullptr)
		{
			It.bOver = true;
			return;
		}
		const auto Fades = [Screen](const FShade& From, const FShade& Goes, int32 For)
		{
			Screen->To(From, 1);
			Screen->To(From, 0);
			Screen->To(Goes, For);
		};
		if (It.Step == Waits && WaitsFor <= It.Gone) { It.Enter(Whitens); }
		if (It.Step == Whitens)
		{
			if (It.Enters()) { Fades(Glow, White, WhitensFor); }
			if (Screen->Over()) { It.Enter(IsWhite); }
		}
		if (It.Step == IsWhite && StaysFor <= It.Gone) { It.Enter(Darkens); }
		if (It.Step == Darkens)
		{
			if (It.Enters()) { Fades(White, Black, DarkensFor); }
			if (Screen->Over()) { It.Enter(Ends); }
		}
		if (It.Step != Ends) { return; }
		Screen->To({}, 1);
		It.bOver = true;
	}
}
