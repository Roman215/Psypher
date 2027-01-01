#include "Simulation/Classic/ClassicLeavanthan.h"

#include "Simulation/Classic/ClassicItems.h"
#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/StageCameraShake.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		constexpr float Degree = 0.017453292f, Quarter = 1.5707964f, NoLength = 1.1920929e-07f;
		/** He lies behind all that is his but the coils; come out, he is before them. */
		constexpr uint8 BehindHer = 3, BeforeHer = 6, OverAll = 7;
		/** The steps for which she is in his way until he comes out; and those more after he has let her go, and after he has been thrown back. */
		constexpr int32 SeesHerAtMost = 180, LessAfterCatch = -300, LessAfterFall = -180;
		/** What is seen of his pictures by itself: his crown, the egg on it, and how he is hurt, slightly to badly. */
		constexpr int32 TrackOfArmour = 0xD, TrackOfEgg = 0xE, HowManyWounds = 3;
		/** The tracks of the jaws, and of the neck and the breath. */
		constexpr std::size_t OfNeck = 1, OfJaws = 6, OfBreathing = 7;
		constexpr std::size_t AtHead = 0, AtEgg = 1, FirstOfHisCoil = 4;
		enum EPuffs : int32 { EggBreaks = 0x1F, ArmourBreaks, IsWounded, FlashesStruck, FlashesDead };
		constexpr int32 SoundOfFall = 0x25E, SoundOfWound = 0x262;

		/** One that lies over all that is seen: a mist about him, or a flash as he is struck. */
		class FClassicSheet final : public FClassicActor
		{
		public:
			FClassicSheet(FClassicWorld& InWorld, const FClassicArtFiles& Art, int32 Shows, float InLarge, bool bInFlashes)
				: FClassicActor(InWorld), Large(InLarge), bFlashes(bInFlashes)
			{
				Name = "sheet";
				bBody = false;
				bKeepsPlace = true;
				bLeftBe = bFlashes;
				SetLayer(OverAll);
				UseArt(World.FindArt(Art));
				SetAnimation(Shows);
			}

		private:
			void Act() override { bGone = bGone || (bFlashes && (Picture.Sprite.Flags & SpriteFlags::Marked) != 0); }
			/** The mist does not move. */
			int32 PictureSteps() override { return bFlashes ? 1 : 0; }
			void Prepare(bool) override
			{
				constexpr float WithoutZoom = 1.5f;
				// A flash is where the area begins, wherever what is seen is.
				Place = bFlashes && !World.Mends.bFlashesFillView ? FPoint{} : World.Camera;
				const float Seen = World.Zoom <= 0.0f ? WithoutZoom : Large / World.Zoom;
				Scale = {Seen, Seen};
			}

			float Large;
			bool bFlashes;
		};
	}

	void FLeavanthanPull::Draw(const FClassicWorld& World, std::array<float, 2>& At, float& ZoomNow)
	{
		At[0] = World.Around(At[0]);
		To[0] = World.Around(To[0]);
		if (Gone < 1 || Steps < 1) { return; }
		const float S = static_cast<float>(Gone) / static_cast<float>(Steps), Square = S * S, Cube = Square * S;
		const float Share = Square * 3.0f - (Cube + Cube);
		if (bAcross) { At[0] += Share * (To[0] - At[0]); }
		if (bDown) { At[1] += Share * (To[1] - At[1]); }
		if (bZooms) { ZoomNow += Share * (Zoom - ZoomNow); }
	}

	void FLeavanthanPull::GoOn()
	{
		if (std::exchange(bTold, false)) { Gone += Gone < Steps ? 1 : 0; }
		else if (0 < Gone) { --Gone; }
	}

	FClassicLeavanthan::FClassicLeavanthan(FClassicWorld& InWorld, const FClassicFlags& InFlags) : FClassicFoe(InWorld, InFlags, Leavanthans[0])
	{
		bNoShadow = bIsFooting = true;
		Head.Use(World.FindArt(Leavanthans[0].Art));
		SetLayer(BehindHer);
		RestsAnew();
		World.Guide = this;
	}

	FClassicLeavanthan::~FClassicLeavanthan()
	{
		if (World.Guide == this) { World.Guide = nullptr; }
	}

	void FClassicLeavanthan::PutInPlace(FClassicActor& Whom, uint8 Part)
	{
		struct FStands { FPoint At; float Looks; };
		constexpr std::array<FStands, HowManyParts> Places{{{{2600.0f, -4900.0f}, 1.0f}, {{2380.0f, -3800.0f}, -1.0f}, {{2200.0f, -3000.0f}, 1.0f},
			{{2380.0f, -2200.0f}, -1.0f}, {{2200.0f, -1400.0f}, 1.0f}, {{2380.0f, -600.0f}, -1.0f}, {{1645.0f, -122.0f}, 1.0f}, {{1645.0f, -122.0f}, 1.0f},
			{{-1599.0f, -122.0f}, 1.0f}, {{-1599.0f, -122.0f}, 1.0f}, {{88.0f, -122.0f}, 1.0f}}};
		const FStands& Its = Places[Part];
		Whom.Place = Its.At;
		Whom.Face(Its.Looks);
	}

	void FClassicLeavanthan::MakeParts()
	{
		constexpr FClassicArtFiles ArtOfMist{"EFFECT.MBS", "EFFECT.FTX"};
		constexpr int32 MistShows = 8;
		bIsMade = true;
		const auto Makes = [this](uint8 Is) { return static_cast<FPart*>(&World.AddTo(*this, std::make_unique<FPart>(World, Flags, *this, Is))); };
		Mist = &World.AddTo(*this, std::make_unique<FClassicSheet>(World, ArtOfMist, MistShows, 1.0f, false));
		Mist->SetTint({1.0f, 1.0f, 1.0f, 0.0f}, 0);
		Parts[0] = this;
		for (uint8 Is = FPart::FirstCoil; Is <= FPart::LastBelow; ++Is) { Parts[Is] = Makes(Is); }
		for (FPart*& Each : Bolts) { Each = Makes(FPart::Bolt); }
		for (FPart*& Each : Sparks) { Each = Makes(FPart::Spark); }
		for (FPart*& Each : Bullets) { Each = Makes(FPart::Bullet); }
		BackPart = Makes(FPart::Back);
		TailPart = Makes(FPart::Tail);
		SignPart = Makes(FPart::Sign);
		Egg = static_cast<FBox*>(&World.AddTo(*this, std::make_unique<FBox>(World, Flags, *this, false)));
	}

	void FClassicLeavanthan::Do()
	{
		if (!bIsMade) { MakeParts(); }
		FClassicFoe::Do();
	}

	void FClassicLeavanthan::Reflect()
	{
		bGroundless = Stance.bPassesThrough = true;
		Seen[0] = World.Around(Seen[0]);
		SetLayer(BehindHer);
		FClassicCharacter* const She = Her();
		if (She == nullptr) { return; }
		SeesWhereSheIs(*She);
		SeesWhatIsThere();
		SeesMarks();
		ShadesView();
		if (bWhole) { NextAttack(); }
		if (There[0] == HasNoFloors) { Stance.bLaysNoFloors = true; }
		HoldsHerAtEdge(*She);
		if (bWhole) { LosesCrown(); }
		ClearsWhatIsBesideView();
		SlidesHer(*She);
	}

	void FClassicLeavanthan::SeesWhereSheIs(const FClassicCharacter& She)
	{
		constexpr std::array<float, 5> Rows{-4400.0f, -3600.0f, -2800.0f, -2000.0f, -1200.0f};
		constexpr std::array<float, 4> Sides{1200.0f, 1800.0f, 2800.0f, 3400.0f};
		const auto Passed = [](const auto& Of, float At)
		{
			return static_cast<int32>(std::ranges::find_if(Of, [At](float Each) { return !(Each <= At); }) - Of.begin());
		};
		const auto Beneath = std::ranges::find(Parts, static_cast<const FClassicActor*>(She.Bearer));
		const int32 IsOn = She.Bearer == nullptr || Beneath == Parts.end() ? -1 : static_cast<int32>(Beneath - Parts.begin());
		if (IsOn != On)
		{
			OnLongBefore = OnBefore;
			OnBefore = On;
			On = IsOn;
		}
		Row = std::max(Passed(Rows, She.Place[1]), BackRow);
		Column = Passed(Sides, She.Place[0]) + 1;
		if (!She.IsOffGround() || RowStoodIn < Row) { RowStoodIn = Row; }
	}

	void FClassicLeavanthan::SeesWhatIsThere()
	{
		constexpr int32 Tower = FPart::LastCoil + 1, Many = static_cast<int32>(HowManyParts);
		constexpr float OverIt = 100.0f;
		std::array<EThere, HowManyParts> Is{};
		const auto At = [&Is](int32 Which) -> EThere& { return Is[static_cast<std::size_t>(Which)]; };
		for (int32 Which = 0; Which < Tower; ++Which) { At(Which) = Which == On || (Which == 0 && !bWhole) ? IsThere : IsHidden; }
		if (Row == 0) { At(0) = At(1) = IsThere; }
		else
		{
			At(Row) = IsThere;
			const bool bLow = Parts[static_cast<std::size_t>(Row)]->Place[1] - OverIt <= Seen[1];
			if (!bLow) { At(Row - 1) = IsThere; }
			else if (Row != FPart::LastCoil) { At(Row + 1) = IsThere; }
		}
		// Of the two below that lie in the same place the one she is not on is not there.
		if (On == 7) { At(9) = At(10) = IsHidden; }
		else if (On == 8) { At(6) = IsHidden; }
		else if (On == 10) { At(7) = At(8) = IsHidden; }
		for (std::size_t Which = 0; Which < Parts.size(); ++Which) { if (Parts[Which]->IsOutOfSight()) { Is[Which] = IsHidden; } }

		const auto HaveNoFloors = [&Is](int32 End) { for (int32 Which = 0; Which < End; ++Which) { if (Is[static_cast<std::size_t>(Which)] == IsThere) { Is[static_cast<std::size_t>(Which)] = HasNoFloors; } } };
		const bool bEven = (Row & 1) == 0, bStandsOn = Her() != nullptr && !Her()->IsOffGround();
		const bool bRight = Column == 4 && bEven, bLeft = Column == 2 && !bEven;
		for (int32 Which = 0; Which < Many; ++Which)
		{
			if (At(Which) != IsThere) { continue; }
			bool bPasses = false;
			if (!bStandsOn) { bPasses = Which < Tower && Which < Row && !bRight && !bLeft; }
			else if (Tower <= Which) { bPasses = On < Tower; }
			else if (Which < Row) { bPasses = Which < On || (!bRight && !bLeft); }
			else { bPasses = Which == FPart::LastCoil && FPart::LastCoil < On; }
			if (bPasses) { At(Which) = HasNoFloors; }
		}
		HaveNoFloors(BackRow);
		if (IsDead()) { Is.fill(IsThere); }
		if (On < 0) { std::fill(Is.begin() + Tower, Is.end(), IsThere); }
		else { At(On) = IsThere; }
		if (bShakes || bShakesAll)
		{
			const FAttack* const Shaking = bShakes ? FindAttack(Shakes) : nullptr;
			HaveNoFloors(Shaking != nullptr ? Shaking->Left : Tower);
		}
		There = Is;
		for (std::size_t Which = 0; Which < Parts.size(); ++Which) { Parts[Which]->bHidden = Is[Which] == IsHidden; }
	}

	void FClassicLeavanthan::SeesMarks()
	{
		if (SparkCoil < 0) { return; }
		MarksThere = 0;
		if (FPart::LastCoil < SparkCoil) { return; }
		for (; MarksThere < Marks.size(); ++MarksThere)
		{
			const std::size_t Which = MarksThere + (SparkCoil == 0 ? FirstOfHisCoil : 0);
			const std::optional<FPoint> At = Parts[static_cast<std::size_t>(SparkCoil)]->PointOfBox(MarkedPointBox, Which);
			if (!At) { return; }
			Marks[MarksThere] = *At;
		}
	}

	void FClassicLeavanthan::ShadesView()
	{
		struct FShade { float Share; int32 For; };
		constexpr std::array<FShade, 6> Shades{{{0.2f, 60}, {0.4f, 50}, {0.5f, 40}, {0.4f, 40}, {0.25f, 30}, {0.1f, 30}}};
		constexpr FShade Clear{0.0f, 120};
		constexpr float Most = 255.0f;
		const FShade& Its = 0 <= On && On < static_cast<int32>(Shades.size()) ? Shades[static_cast<std::size_t>(On)] : Clear;
		Mist->SetTint({1.0f, 1.0f, 1.0f, std::trunc(Its.Share * Most) / Most}, Its.For);
	}

	void FClassicLeavanthan::RestsAnew()
	{
		constexpr std::array<int32, 8> Rests{600, -1, 360, 180, 420, 360, -1, 480};
		for (std::size_t Which = 0; Which < Rests.size(); ++Which) { Due[Which] = Rests[Which] < 0 ? -1 : Clock + Rests[Which]; }
	}

	void FClassicLeavanthan::NextAttack()
	{
		/** Where each may be: with her at the head's either side, on the way about the tower or beside it, and on the ground. */
		enum EHers : uint8 { HeadRight = 1, OnTheWay = 2, Beside = HeadRight | OnTheWay, OnTower = 4, OnGround = 8, Anywhere = 0xF };
		constexpr std::array<uint8, 8> May{HeadRight, 0, Anywhere, OnTower, HeadRight, OnTower | OnGround, 0, Beside};
		const bool bOnTheWay = Row == 0 ? Column == 2 : Column == ((Row & 1) == 0 ? 4 : 2);
		uint8 Hers = bOnTheWay ? OnTheWay : Row == 0 ? HeadRight : OnTower;
		if (Row != 0 && FPart::LastCoil < On) { Hers = OnGround; }
		std::size_t Next = Tries;
		for (std::size_t Tried = 0; Tried < May.size() && (May[Next] & Hers) == 0; ++Tried) { Next = (Next + 1) % May.size(); }
		const bool bIsBusy = std::ranges::any_of(Attacks, [](const FAttack& Each) { return Each.Is <= SwingsTail && Each.Is != StrikesHerWay && Each.Is != HoldsBack; });
		if (!bIsBusy && 0 <= Due[Next] && Due[Next] <= Clock)
		{
			Tries = (Next + 1) % May.size();
			if ((May[Next] & Hers) != 0) { Begin(static_cast<EAttack>(Next)); }
		}
		++Clock;
	}

	void FClassicLeavanthan::HoldsHerAtEdge(FClassicCharacter& She)
	{
		constexpr float LeftEnd = 1200.0f, RightEnd = 3400.0f, Fastest = 5.0f, LowEnough = -1000.0f;
		constexpr int32 PushesAtMost = 61;
		if (bShakes || bShakesAll || RowStoodIn == FPart::LastCoil || FPart::LastCoil <= Row || Column == 3) { return; }
		const bool bLeft = Column < 3;
		if (bLeft ? She.Place[0] < LeftEnd : RightEnd < She.Place[0])
		{
			She.Place[0] = bLeft ? LeftEnd : RightEnd;
			if (bLeft ? She.Side < 0.0f : 0.0f < She.Side)
			{
				if (Fastest < std::fabs(She.Speed[0])) { She.Speed[0] = She.Speed[0] < 0.0f ? -Fastest : Fastest; }
				if (Pushes < PushesAtMost)
				{
					++Pushes;
					return;
				}
				if (Catch != HasCaught && Catch != HoldsHer && bWhole && !She.IsFirm() && She.Place[1] < LowEnough && She.Speed[0] != 0.0f) { Begin(StrikesHerWay); }
				return;
			}
		}
		Pushes = 0;
	}

	void FClassicLeavanthan::ClearsWhatIsBesideView() const
	{
		for (const auto& Each : World.Listed())
		{
			const FClassicCharacter* const Fights = Each->AsCharacter();
			const bool bIsOoze = Fights != nullptr && Fights->AsFoe() != nullptr && Fights->AsFoe()->Kind() == ClassicFoeKinds::Ooze;
			if ((bIsOoze || Each->AsItem() != nullptr) && Each->Holder == nullptr && Each->IsOutOfSight()) { Each->bGone = true; }
		}
	}

	void FClassicLeavanthan::SlidesHer(FClassicCharacter& She) const
	{
		constexpr float Slides = -1.6f;
		if (She.IsOffGround() || IsDead() || She.Bearer == nullptr || On == 0 || FPart::LastCoil < On) { return; }
		// Its boxes go round the other way when it is mirrored, and she slides the other way.
		const std::size_t First = She.Bearer->Side < 0.0f ? 0 : 1;
		const FPoint& From = She.BearersSide[First], & To = She.BearersSide[1 - First];
		She.Place[0] = Cosf(Atan2f(-(From[1] - To[1]), From[0] - To[0])) * Slides + She.Place[0];
	}

	bool FClassicLeavanthan::Carry(uint8 Number)
	{
		switch (Number)
		{
			case LiesInWait: return LieInWait();
			case ComesOut: return ComeOut();
			case IsThrownBack: return BeThrownBack(true);
			case Falls: return BeThrownBack(false);
			case BitesFromBelow: return Bite(false);
			case BitesFromAbove: return Bite(true);
			case Breathes: return Breathe();
			default: return false;
		}
	}

	bool FClassicLeavanthan::LieInWait()
	{
		bWhole = true;
		Play(Idles);
		PutInPlace(*this, 0);
		if (BackPart->ToldBy != FPart::Nobody || (Row != 2 && Row != 4) || Column != 3) { return false; }
		if (++SeesHerFor < SeesHerAtMost) { return false; }
		SeesHerFor = 0;
		SetState(ComesOut);
		return false;
	}

	bool FClassicLeavanthan::ComeOut()
	{
		enum EDoes : uint8 { IsNew, GoesHisWay, Waits };
		constexpr int32 Soon = 140, Late = 460, AtOnce = -20;
		bWhole = false;
		const FPoint From = Seen;
		SetLayer(BeforeHer);
		if (Beat() == IsNew)
		{
			if (Crown == nullptr) { Crown = static_cast<FBox*>(&World.AddTo(*this, std::make_unique<FBox>(World, Flags, *this, true))); }
			Restart(Idles);
			EnterBeat(GoesHisWay);
			Begin(HoldsBack);
		}
		if (Beat() == GoesHisWay)
		{
			if (BeatBegins()) { Goes(GoesOut); }
			MovesFrom(From);
			if (Path.Goes == IsThrough) { EnterBeat(Waits); }
		}
		if (Beat() != Waits) { return false; }
		if (BeatBegins())
		{
			Goes(StaysThere);
			ActsIn = std::array{Soon, Late, AtOnce}[Pick({1, 2, 1})];
		}
		if (ActsIn <= BeatSteps()) { Press(Pick({5, 2}) == 0 ? GoesUp : GoesDown); }
		if (Presses(GoesUp | GoesDown))
		{
			constexpr int32 NeckIsBack = 1, NeckIsUp = 4;
			const uint8 Was = State();
			if (KeyBegins(NeckIsBack, OfNeck))
			{
				if (Presses(GoesUp)) { SetState(BitesFromBelow); }
				if (Presses(GoesDown)) { SetState(Breathes); }
			}
			if (Presses(GoesUp) && KeyBegins(NeckIsUp, OfNeck)) { SetState(BitesFromAbove); }
			if (State() != Was) { return true; }
		}
		MovesFrom(From);
		return false;
	}

	void FClassicLeavanthan::KeepsHer()
	{
		constexpr float AtMouth = 150.0f;
		Stance.bUnhurt = true;
		FClassicCharacter* const She = Her();
		if (She == nullptr) { return; }
		KeepStill(*She);
		She->bHidden = true;
		She->Side = Side;
		She->Place = {World.Around(Side * AtMouth + Place[0]), Place[1]};
	}

	void FClassicLeavanthan::StrikesHer(EBlow Which)
	{
		if (Her() != nullptr) { StrikeNow(LeavanthanBlows[Which], *Her()); }
	}

	void FClassicLeavanthan::LetsHerGo()
	{
		StrikesHer(LettingGo);
		Begin(Shakes);
		SeesHerFor = LessAfterCatch;
		if (Her() != nullptr) { Her()->bHidden = false; }
		Catch = HasLetGo;
	}

	bool FClassicLeavanthan::Bite(bool bFromAbove)
	{
		enum EDoes : uint8 { IsNew, DrawsNear, Snaps, Misses, CatchesHer, HoldsHerThere, LetsGo, GoesBack };
		constexpr int32 KeysOfSnap = 10, Closes = 0xD, HoldsFor = 300, SqueezesFrom = 60, SqueezesUntil = 120, Every = 12;
		constexpr FCameraShakeWave Shake{0.0f, 4.0f, 4.0f, 0.5f, 10};
		const int32 Later = bFromAbove ? 1 : 0;
		bool bOver = false;
		const auto IsAway = [this] { return Path.Goes == IsThrough || IsOutOfSight(); };
		SetLayer(BeforeHer);
		const FPoint From = Seen;
		if (Beat() == IsNew)
		{
			Restart(bFromAbove ? BitesDown : BitesUp);
			if (BeatBegins()) { Goes(StaysThere); }
		}
		if (Beat() < CatchesHer)
		{
			if (Animation() == BitesUp || Animation() == BitesDown)
			{
				const int32 Bitten = TrackKey(OfJaws) - Later;
				const uint8 Next = Bitten == 0 ? DrawsNear : 0 < Bitten && Bitten <= KeysOfSnap ? Snaps : Misses;
				if (Beat() != Next) { EnterBeat(Next); }
				if (Her() != nullptr && MeetsBody(*Her())) { EnterBeat(CatchesHer); }
			}
			if (Beat() == DrawsNear && BeatBegins()) { Goes(Lunges); }
			if (Beat() == Snaps && BeatBegins()) { Goes(BitesOn); }
			if (Beat() == Misses)
			{
				if (BeatBegins()) { Goes(Retires); }
				bOver = IsAway();
			}
		}
		if (Beat() == CatchesHer)
		{
			if (BeatBegins()) { Goes(Squeezes); }
			KeepsHer();
			StrikesHer(Catching);
			Catch = HasCaught;
			LosesCrown();
			TellsBackToGo();
			Squeezed = -1;
			EnterBeat(HoldsHerThere);
		}
		if (Beat() == HoldsHerThere)
		{
			if (HoldsFor < BeatSteps()) { EnterBeat(LetsGo); }
			else
			{
				if (KeyBegins(Closes - Later, OfJaws)) { Squeezed = 0; }
				KeepsHer();
				if (0 <= Squeezed)
				{
					const int32 For = Squeezed++;
					if (SqueezesFrom <= For && For < SqueezesUntil && (For - SqueezesFrom) % Every == 0)
					{
						StrikesHer(Squeezing);
						ShakeView(Shake);
					}
				}
				Catch = HoldsHer;
			}
		}
		if (Beat() == LetsGo)
		{
			if (BeatBegins()) { LetsHerGo(); }
			else { EnterBeat(GoesBack); }
		}
		if (Beat() == GoesBack)
		{
			if (BeatBegins()) { Goes(Retires); }
			bOver = IsAway();
		}
		if (Beat() != IsNew) { MovesFrom(From); }
		if (bOver) { TellsBackToGo(); }
		return bOver;
	}

	bool FClassicLeavanthan::Breathe()
	{
		enum EDoes : uint8 { DrawsBreath, BreathesAlong, Turns = 3 };
		constexpr int32 LosesIt = 0x1A, NeckIsBack = 1, LastThatStrikes = 3, HotterFrom = 6, ForgetsAfter = 9;
		bool bStrikes = false, bOver = false;
		SetLayer(BeforeHer);
		if (Beat() == DrawsBreath)
		{
			if (BeatBegins())
			{
				bScorched = false;
				BreathMet = BreathGone = 0;
				Restart(BreathesOut);
				Goes(EPath::BreathesAlong);
			}
			if (KeyBegins(LosesIt, OfJaws))
			{
				EnterBeat(EDoes::BreathesAlong);
				LosesCrown();
			}
		}
		if (Beat() == EDoes::BreathesAlong)
		{
			bStrikes = !bScorched && !(Path.Goes == IsThrough && KeyBegins(NeckIsBack, OfNeck));
			if (!bStrikes) { EnterBeat(Turns); }
		}
		if (Beat() == Turns)
		{
			if (BeatBegins())
			{
				Restart(EndsBreath);
				Goes(BreathesAway);
			}
			bStrikes = TrackKey(OfJaws) <= LastThatStrikes;
			if (LastThatStrikes < TrackKey(OfBreathing)) { Stance.bHarmless = true; }
			bOver = Path.Goes == IsThrough || IsOutOfSight();
		}
		MovesFrom(Seen);
		if (ForgetsAfter < BreathGone++) { BreathGone = BreathMet = 0; }
		if (bStrikes)
		{
			StrikeWith(LeavanthanBlows[BreathMet < HotterFrom ? OfBreath : OfHotBreath]);
			Stance.bUnhurt = true;
		}
		if (bOver) { TellsBackToGo(); }
		return bOver;
	}

	void FClassicLeavanthan::ShowsStruck(bool bHard)
	{
		constexpr int32 CoilsWrithe = 0x12;
		Restart(IsStruck);
		if (bHard) { LetsPuffOnView(FlashesStruck); }
		for (std::size_t Which = FPart::FirstCoil; Which <= FPart::LastCoil; ++Which) { static_cast<FPart*>(Parts[Which])->Play(CoilsWrithe); }
	}

	bool FClassicLeavanthan::BeThrownBack(bool bHard)
	{
		enum EDoes : uint8 { IsNew, WrithesWhole, IsFlungBack, Dying, IsOverIt };
		if (!bWhole) { SetLayer(BeforeHer); }
		if (Beat() == IsNew)
		{
			if (BeatBegins() && (Catch == HasCaught || Catch == HoldsHer)) { LetsHerGo(); }
			EnterBeat(IsDead() ? Dying : bWhole ? WrithesWhole : IsFlungBack);
		}
		if (Beat() == WrithesWhole)
		{
			if (BeatBegins())
			{
				ShowsStruck(bHard);
				Begin(SlowsGame, 1);
			}
			if (AnimationOver()) { EnterBeat(IsOverIt); }
		}
		if (Beat() == IsFlungBack)
		{
			if (BeatBegins())
			{
				ShowsStruck(bHard);
				Goes(DrawsBack);
			}
			MovesFrom(Seen);
			if (AnimationOver()) { Play(Idles); }
			if (Path.Goes == IsThrough || IsOutOfSight()) { EnterBeat(IsOverIt); }
		}
		if (Beat() == Dying)
		{
			if (BeatBegins())
			{
				Restart(Dies);
				LetsPuffOnView(FlashesDead);
				LosesEgg();
				LosesCrown();
				Begin(SlowsGame, 0);
				Begin(BlindsHer);
			}
			if (!HasAttack(BlindsHer)) { EnterBeat(IsOverIt); }
		}
		if (Beat() != IsOverIt) { return false; }
		if (!bWhole) { SeesHerFor = LessAfterFall; }
		TellsBackToGo();
		return true;
	}

	void FClassicLeavanthan::TellsBackToGo()
	{
		if (FAttack* const Back = FindAttack(HoldsBack)) { Back->Left = -1; }
	}

	int32 FClassicLeavanthan::LimitOf(int32 Hurt) const
	{
		constexpr std::array<int32, 5> Limits{15, 30, 50, 95, 100};
		return Limits[static_cast<std::size_t>(Hurt)] * MostLife() / 100;
	}

	int32 FClassicLeavanthan::HurtAt(int32 LifeOfHis) const
	{
		int32 Hurt = 0;
		while (Hurt < 4 && LimitOf(Hurt) <= std::max(LifeOfHis, 0)) { ++Hurt; }
		return Hurt;
	}

	int32 FClassicLeavanthan::Bears(const FClassicSkill& With, int32 Comes) const
	{
		if ((With.More & FClassicSkill::TriesLuck) != 0) { return Comes; }
		const int32 Hurt = HurtAt(Life());
		return HurtAt(Life() - Comes) == Hurt ? Comes : Life() - LimitOf(Hurt - 1);
	}

	void FClassicLeavanthan::Struck(FClassicCharacter* By)
	{
		constexpr int32 Sooner = 60;
		constexpr float LeansBy = 15.0f;
		if (State() == ComesOut && ActsIn != 0) { ActsIn -= Sooner; }
		if (Egg != nullptr) { SharesBlowWith(*Egg); }
		if (Crown != nullptr) { SharesBlowWith(*Crown); }
		if (By == nullptr) { return LoseLife(nullptr, NoState); }
		if (By->Skill() == nullptr) { return; }
		if ((By->Skill()->More & FClassicSkill::TriesLuck) == 0) { Stance.bKeepsLast = true; }
		const int32 Before = HurtAt(Life());
		LoseLife(By, NoState);
		const int32 Hurt = HurtAt(Life());
		const bool bIsWorse = Hurt != Before, bThrown = IsDead() || (Hurt < 3 && bIsWorse);
		if (bThrown)
		{
			SetState(IsThrownBack);
			if (IsDead())
			{
				Roars();
				Sounds(SoundOfFall);
			}
			else if (Hurt == 1 || Hurt == 2 || Before == 2 || Before == 3) { Roars(); }
		}
		if (Hurt != 4 && std::exchange(bArmoured, false)) { LetsPuff(ArmourBreaks, AtHead, 0.0f); }
		if ((bIsWorse && bThrown) || IsDead())
		{
			constexpr std::array<int32, 5> WoundsBy{3, 2, 1, 0, 0};
			Wounds = WoundsBy[static_cast<std::size_t>(Hurt)];
			LetsPuff(IsWounded, AtHead, LeansBy);
			Sounds(SoundOfWound);
		}
	}

	void FClassicLeavanthan::Roars()
	{
		constexpr float Reach = 500.0f, Least = 6.0f, MoreThere = 6.0f, OverHer = 100.0f;
		FClassicCharacter* const She = Her();
		if (She == nullptr) { return; }
		StrikeNow(Roar, *She);
		Roar.Throw = {};
		if (const std::optional<FPoint> At = Mark(AtHead))
		{
			const FPoint Way{She->Place[0] - (*At)[0], She->Place[1] - OverHer - (*At)[1]};
			const float Far = std::sqrt(Way[1] * Way[1] + Way[0] * Way[0]);
			const float Fast = Far < Reach ? (Reach - Far) / Reach * MoreThere + Least : Least;
			if (NoLength <= Far) { Roar.Throw = {Way[0] * (Fast / Far), Way[1] * (Fast / Far)}; }
		}
		Begin(ShakesAll);
	}

	void FClassicLeavanthan::HasMet(FClassicCharacter&)
	{
		if (Skill() == &LeavanthanBlows[OfHotBreath])
		{
			BreathMet = 0;
			Begin(Shakes);
			bScorched = true;
			SeesHerFor = LessAfterCatch;
		}
		else if (Skill() == &LeavanthanBlows[OfBreath]) { ++BreathMet; }
		BreathGone = 0;
	}

	void FClassicLeavanthan::IsStruckAt(FBox& Box, bool bCrown)
	{
		if (Box.IsDead())
		{
			if (bCrown && Crown == &Box) { SetState(Falls); }
			if (bCrown) { LosesCrown(); }
			else if (Egg == &Box) { LosesEgg(); }
			Box.Ends();
		}
		Box.SharesBlowWith(*this);
		for (FBox* const Each : {Egg, Crown}) { if (Each != nullptr && Each != &Box) { Box.SharesBlowWith(*Each); } }
	}

	void FClassicLeavanthan::LosesEgg()
	{
		if (!std::exchange(bEgg, false)) { return; }
		if (Egg != nullptr) { std::exchange(Egg, nullptr)->Ends(); }
		LetsPuff(EggBreaks, AtEgg, 0.0f);
	}

	void FClassicLeavanthan::LosesCrown()
	{
		if (Crown != nullptr) { std::exchange(Crown, nullptr)->Ends(); }
	}

	void FClassicLeavanthan::LetsPuff(int32 Shows, std::size_t AtMark, float LeansBy)
	{
		const std::optional<FPoint> At = Mark(AtMark);
		if (!At) { return; }
		FClassicEffect& Its = World.Effects.emplace_back();
		Its.Of = this;
		Its.Picture.Use(World.FindArt(Leavanthans[0].Art));
		Its.Picture.Set(Shows);
		Its.Picture.Look = Picture.Look;
		Its.Picture.Sprite.Colours[1] = Its.Picture.Sprite.ColourTargets[1] = Picture.Sprite.Colours[1];
		Its.Picture.Sprite.DisplayList = static_cast<uint8>(World.GroundLayer + BeforeHer);
		Its.Place = {Side * ((*At)[0] - Place[0]) + Place[0], (*At)[1] - Place[1] + Place[1]};
		Its.bMirrored = Side < 0.0f;
		if (LeansBy != 0.0f) { Its.Turn = Between(-LeansBy, LeansBy) * Degree; }
	}

	void FClassicLeavanthan::LetsPuffOnView(int32 Shows)
	{
		constexpr float Large = 0.6666667f;
		World.AddTo(*this, std::make_unique<FClassicSheet>(World, Leavanthans[0].Art, Shows, Large, true));
	}

	int32 FClassicLeavanthan::Shown(int32 Index) const
	{
		constexpr std::array<int32, 4> OutOfTower{8, 9, 10, 11};
		if (Index < Idles || Idles + 4 <= Index) { return Index; }
		return bWhole ? (Index - Idles) * 2 : OutOfTower[static_cast<std::size_t>(Index - Idles)];
	}

	void FClassicLeavanthan::AnimationSet()
	{
		FClassicFoe::AnimationSet();
		bHeadShown = bWhole;
		// Whole, each of his has another for the head after it.
		if (bWhole) { Head.Set(Animation() + 1); }
	}

	void FClassicLeavanthan::ShowsTracks()
	{
		FSprite& Its = bWhole ? Head.Sprite : Picture.Sprite;
		Its.ShowTrack(TrackOfArmour, bArmoured);
		Its.ShowTrack(TrackOfEgg, bEgg);
		for (int32 Each = 1; Each <= HowManyWounds; ++Each) { Its.ShowTrack(TrackOfEgg + Each, !bArmoured && Wounds == Each); }
	}

	int32 FClassicLeavanthan::PictureSteps()
	{
		ShowsTracks();
		return FClassicFoe::PictureSteps();
	}

	void FClassicLeavanthan::Prepare(bool bHeld)
	{
		ShowsTracks();
		FClassicFoe::Prepare(bHeld);
	}

	void FClassicLeavanthan::ShowOver(bool bHeld)
	{
		if (bHeadShown) { ShowWith(Head, {}, bHeld); }
	}

	void FClassicLeavanthan::AfterShown()
	{
		FClassicFoe::AfterShown();
		const bool bRests = std::ranges::any_of(Attacks, [](const FAttack& Each) { return Each.bOver && Each.Is < Shakes; });
		std::erase_if(Attacks, [](const FAttack& Each) { return Each.bOver; });
		if (bRests) { RestsAnew(); }
	}

	void FClassicLeavanthan::Goes(EPath Which)
	{
		struct FWay
		{
			int32 Every;
			float Far, From, By;
			std::array<FClassicBend, 3> Bends;
		};
		constexpr float Slow = 0.022222223f, Fast = 0.033333335f, Quick = 0.1f, Anyhow = 99999.0f;
		static constexpr std::array<FWay, Squeezes + 1> Ways{{
			{}, {},
			{2, 300.0f, 0.3f, Slow, {{{{-1000.0f, 0.0f}, {}, 150}, {{0.0f, 0.0f}, {}, 150}, {{-300.0f, -75.0f}, {}, 0}}}},
			{2, Anyhow, 0.2f, Fast, {{{{}, {}, 360}, {{-1200.0f, -1000.0f}, {}, 0}, {}}}},
			{2, 450.0f, 0.3f, Slow, {{{{}, {}, 200}, {{-600.0f, -50.0f}, {}, 758}, {{-300.0f, -200.0f}, {}, 0}}}},
			{2, Anyhow, 0.3f, Slow, {{{{}, {}, 300}, {{-400.0f, -800.0f}, {}, 0}, {}}}},
			{0, 0.0f, 0.0f, 0.0f, {{{{}, {}, 50}, {{-500.0f, 0.0f}, {}, 0}, {}}}},
			{1, 300.0f, 0.2f, Fast, {{{{}, {}, 60}, {{-800.0f, 100.0f}, {}, 90}, {{121.22223f, -61.213882f}, {}, 0}}}},
			{2, 300.0f, 0.2f, Fast, {{{{}, {}, 360}, {{-1200.0f, -1000.0f}, {}, 0}, {}}}},
			{2, 150.0f, 0.2f, Quick, {{{{}, {}, 600}, {}, {}}}},
		}};
		constexpr float Rises = 200.0f;
		const FWay& Way = Ways[Which];
		if (0 < Way.Every)
		{
			Lag.Every = Way.Every;
			Lag.Calls = 0;
			Lag.Off = {};
			Lag.Far = Way.Far;
			Lag.From = Way.From;
			Lag.By = Way.By;
		}
		Path.Bends = Way.Bends;
		Path.Calls = Path.Gone = 0;
		Path.Goes = Which == StaysThere ? Still : HasBegun;
		if (Which == GoesOut)
		{
			Lag.Middle = Seen;
			Path.At = Path.Bends[0].At;
			SwaysAnew();
		}
		else if (Which != StaysThere)
		{
			Path.Bends[0].At = Path.At;
			if (Which == Squeezes) { Path.Bends[1].At = {Path.At[0] + 0.0f, Path.At[1] - Rises}; }
		}
	}

	void FClassicLeavanthan::SwaysAnew()
	{
		Sway.At = {};
		Sway.Calls = Sway.Gone = 0;
		const bool bUp = (Draw() & 1) != 0;
		SwaysTo({}, bUp);
	}

	void FClassicLeavanthan::SwaysTo(const FPoint& From, bool bUp)
	{
		constexpr float Least = 30.0f, Most = 200.0f, Within = 1.0471976f;
		constexpr int32 Lasts = 120;
		const float Far = Between(Least, Most);
		const float Angle = Between(Within, -Within) + (bUp ? -Quarter : Quarter);
		Sway.Bends = {{{From, {}, Lasts}, {{Cosf(Angle) * Far, Sinf(Angle) * Far}, {}, 0}}};
	}

	FClassicActor::FPoint FClassicLeavanthan::NextWay()
	{
		const int32 Every = std::max(Lag.Every, 1);
		if (Lag.Calls % Every == 0)
		{
			const FPoint Middle{World.Around(Lag.Middle[0]), Lag.Middle[1]};
			const FPoint Way{Seen[0] - Middle[0], Seen[1] - Middle[1]};
			const float Length = std::sqrt(Way[1] * Way[1] + Way[0] * Way[0]), Share = Length / Lag.Far;
			const float By = Lag.From < Share ? Lag.By * ((Share - Lag.From) / (1.0f - Lag.From) + 1.0f) : Lag.By;
			const float Goes = NoLength <= Length ? Length * By / Length : 0.0f;
			Lag.Middle = {Middle[0] + Way[0] * Goes, Middle[1] + Way[1] * Goes};
			Lag.Off = {Lag.Middle[0] - Seen[0], Lag.Middle[1] - Seen[1]};
			const auto LengthOf = [](const auto& Bends)
			{
				int32 All = 0;
				for (const FClassicBend& Each : Bends) { All += Each.Steps; }
				return All;
			};
			if (Path.Goes != Still)
			{
				const int32 All = LengthOf(Path.Bends);
				Path.Gone = std::min({Path.Gone + Every, All, Path.Calls});
				Path.At = PlaceOnCurve(Path.Bends, Path.Gone);
				Path.Goes = Path.Gone < All ? OnItsWay : IsThrough;
			}
			const int32 All = LengthOf(Sway.Bends);
			Sway.Gone = std::min({Sway.Gone + Every, All, Sway.Calls});
			Sway.At = PlaceOnCurve(Sway.Bends, Sway.Gone);
			if (All <= Sway.Gone)
			{
				const FPoint Last = Sway.Bends[1].At;
				SwaysTo(Last, 0.0f < Last[1]);
				Sway.Calls = -1;
				Sway.Gone = 0;
			}
		}
		++Lag.Calls;
		++Path.Calls;
		++Sway.Calls;
		return {Lag.Off[0] + Path.At[0] + Sway.At[0], Lag.Off[1] + Path.At[1] + Sway.At[1]};
	}

	void FClassicLeavanthan::MovesFrom(const FPoint& From)
	{
		const FPoint Off = NextWay();
		Place = {World.Around(From[0] + Off[0]), From[1] + Off[1]};
	}

	void FClassicLeavanthan::LeadsCamera(FPoint& At, float& Zoom)
	{
		constexpr float Usual = 0.6666667f;
		const FClassicCharacter* const She = Her();
		if (She == nullptr) { return; }
		const FPoint Hers = She->Place;
		if (bIsMade)
		{
			PullsToSide(Hers);
			if (Catch != HasCaught && Catch != HoldsHer)
			{
				PullsToPart(Hers);
				if (bWhole) { PullsToNext(Hers); }
			}
			if (IsDead())
			{
				constexpr FPoint AtHim{-75.0f, -20.0f};
				constexpr float Near = 0.6f;
				constexpr int32 In = 60;
				ToHead.Tell({AtHim[0] * Side + Place[0], AtHim[1] + Place[1]}, Near, In);
			}
		}
		At = Hers;
		Zoom = Usual;
		const auto ForAll = [this](const auto& Does)
		{
			Does(AtEdge);
			for (FLeavanthanPull& Each : ToParts) { Does(Each); }
			for (FLeavanthanPull& Each : ToNext) { Does(Each); }
			Does(ToHead);
		};
		ForAll([this, &At, &Zoom](FLeavanthanPull& Each) { Each.Draw(World, At, Zoom); });
		ForAll([](FLeavanthanPull& Each) { Each.GoOn(); });
		if (!(0.0f < Zoom)) { Zoom = 1.0f; }
		if (Catch == HasCaught || Catch == HoldsHer) { return; }
		Seen = At;
		SeenZoom = Zoom;
	}

	void FClassicLeavanthan::PullsToSide(const FPoint& Hers)
	{
		constexpr float Beside = 830.0f;
		constexpr int32 In = 30;
		if (bShakes || bShakesAll || FPart::LastCoil <= Row || RowStoodIn == FPart::LastCoil || Column == 0 || Column == 3) { return; }
		const auto OnTower = [](int32 Part) { return 0 <= Part && Part < FPart::LastCoil; };
		const int32 By = OnTower(On) ? On : OnTower(OnBefore) ? OnBefore : OnLongBefore;
		if (By < 0) { return; }
		const bool bRight = 3 < Column;
		const int32 Which = bRight ? (By + 1) & ~1 : By | 1;
		if (FPart::LastCoil < Which) { return; }
		const FClassicActor& Coil = *Parts[static_cast<std::size_t>(Which == 0 ? 2 : Which)];
		const float Edge = Beside * Coil.Side + Coil.Place[0];
		AtEdge.Tell({bRight ? std::min(Hers[0], Edge) : std::max(Hers[0], Edge), Hers[1]}, 1.0f, In);
	}

	void FClassicLeavanthan::PullsToPart(const FPoint& Hers)
	{
		constexpr float Near = 0.6666667f, OverIt = -250.0f, Steep = 0.34906584f, SteepOfHis = 0.2617994f;
		constexpr int32 In = 20;
		if (On < 0 || ((Column == 1 || Column == 5) && Row != FPart::LastCoil)) { return; }
		int32 Which = Row == FPart::LastCoil && FPart::LastCoil < On ? static_cast<int32>(FPart::LastBelow) : Row;
		if (On < Row) { Which = On; }
		if (Which < On && Which < FPart::LastCoil) { return; }
		const FClassicActor& Its = *Parts[static_cast<std::size_t>(Which)];
		const float Angle = Which == 0 ? SteepOfHis : Which == FPart::LastBelow ? 0.0f : Steep;
		const float Y = Tanf(Angle * Its.Side) * (Its.Place[0] - Hers[0]) + ((Which == 0 ? 0.0f : OverIt) + Its.Place[1]);
		if (Hers[1] < Y) { return; }
		FLeavanthanPull& Pull = ToParts[static_cast<std::size_t>(Which)];
		Pull.Tell({Hers[0], Y}, Near, In);
		Pull.bAcross = Pull.bDown = Pull.bZooms = true;
	}

	void FClassicLeavanthan::PullsToNext(const FPoint& Hers)
	{
		struct FNext { FPoint Off; float Near, Within; };
		constexpr std::array<FNext, 3> Nexts{{{{0.0f, 0.0f}, 0.8f, 400.0f}, {{830.0f, -550.0f}, 0.8f, 350.0f}, {{1000.0f, -300.0f}, 0.6666667f, 450.0f}}};
		constexpr float OverHer = 100.0f;
		constexpr int32 In = 30;
		if (On < 0 || Column == 1 || Column == 5 || (Column == 3 && Row != 0) || BackRow == Row) { return; }
		constexpr int32 Below = FPart::LastCoil + 1;
		int32 Which = Row;
		if (Row == FPart::LastCoil)
		{
			if (On == FPart::LastCoil) { Which = Column == 4 ? Below : Row; }
			else if (On != FPart::LastCoil - 1) { Which = Column == 4 ? Below : -1; }
		}
		else if (Column == ((Row & 1) == 0 ? 2 : 4)) { ++Which; }
		if (Which < 0 || (Which < On && Which < FPart::LastCoil)) { return; }
		const FNext& Next = Nexts[Which == Below ? 2 : Which == 0 ? 0 : 1];
		const FClassicActor& Its = *Parts[static_cast<std::size_t>(Which == Below ? static_cast<int32>(FPart::LastBelow) : Which)];
		const FPoint GoesTo{Next.Off[0] * Its.Side + Its.Place[0], Next.Off[1] + Its.Place[1]};
		const FPoint Way{GoesTo[0] - Hers[0], GoesTo[1] - Hers[1]};
		if (Next.Within < std::sqrt(Way[1] * Way[1] + Way[0] * Way[0])) { return; }
		FLeavanthanPull& Pull = ToNext[static_cast<std::size_t>(On)];
		Pull.Tell({GoesTo[0], std::min(Hers[1] - OverHer, GoesTo[1])}, Next.Near, In);
		Pull.bAcross = Pull.bZooms = true;
	}

	std::unique_ptr<FClassicFoe> MakeClassicLeavanthan(FClassicWorld& World, const FClassicFlags& Flags) { return std::make_unique<FClassicLeavanthan>(World, Flags); }
}
