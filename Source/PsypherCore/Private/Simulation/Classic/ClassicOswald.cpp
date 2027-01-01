#include "Simulation/Classic/ClassicCast.h"
#include "Simulation/Classic/ClassicLessons.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicShots.h"
#include "Simulation/Classic/ClassicSwing.h"
#include "Simulation/Classic/ClassicWorld.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr FClassicArtFiles Art{"OSWALD.MBP", "OSWALD.FTP"}, TableArt{"OSWALD_EAT.MBP", "OSWALD_EAT.FTP"};
		constexpr FClassicIconFiles SignFiles{{"OSWALD_ICON.MBS", "OSWALD_ICON.FTX"}, -13};

		constexpr FClassicPace OswaldPace{{2.0f, 1.0f}, {10.0f, 12.0f}, 2.0f, 0.7f, 32.0f, 0.3f};

		constexpr FClassicKind OswaldKind{.Life = 90, .Firmness = 100, .Unrest = 3, .Halt = 60, .Nature = 5, .Character = 0x37};

		using FSkill = FClassicSkill;
		constexpr FSkill First{8, 4, 0, 4, 4, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 2, 0x15};
		constexpr FSkill Second{14, 4, 0, 4, 4, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 5, 0x15};
		constexpr FSkill Third{20, 4, 0, 4, 4, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 8, 0x15};
		constexpr FSkill Last{40, 4, 180, 20, 20, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 13, 0x15, 0x21};
		constexpr FSkill AirFirst{10, 4, 0, 8, 8, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 2, 0x15};
		constexpr FSkill AirSecond{12, 4, 0, 8, 8, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 5, 0x15};
		constexpr FSkill AirThird{16, 4, 0, 8, 8, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 8, 0x15};
		constexpr FSkill Dive{15, 0, 30, 4, 4, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 13, 0x15, 0x21};
		constexpr FSkill LowFirst{10, 0xC, 0, 15, 4, 0, 100.0f, {}, {}, 30, 0x15, 0x81};
		constexpr FSkill LowSecond{10, 0xC, 120, 30, 4, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 0, 0x15, 0x81};
		constexpr FSkill Upward{6, 4, 40, 8, 8, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 5, 0x15};
		/** The same in his rage, which take nothing of his power but what that takes. */
		constexpr FSkill WildFirst{22, 4, 5, 8, 8, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 0, 0x1E, 0x1};
		constexpr FSkill WildSecond{26, 4, 5, 8, 8, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 0, 0x1E, 0x21};
		constexpr FSkill WildThird{20, 4, 10, 8, 8, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 0, 0x1E, 0x1};
		constexpr FSkill WildLast{28, 4, 10, 8, 8, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 0, 0x1E, 0x21};
		constexpr FSkill WildAirFirst{40, 4, 0, 8, 8, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 0, 0x1E, 0x1};
		constexpr FSkill WildAirSecond{48, 4, 0, 8, 8, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 0, 0x1E, 0x21};
		constexpr FSkill WildAirThird{50, 4, 0, 8, 8, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 0, 0x1E, 0x1};
		constexpr FSkill WildAirLast{42, 4, 0, 8, 8, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 0, 0x1E, 0x21};
		constexpr FSkill WildLowFirst{10, 4, 0, 8, 4, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 0, 0x1E, 0x80};
		constexpr FSkill WildLowSecond{10, 4, 120, 8, 4, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 0, 0x1E, 0x80};
		constexpr FSkill WildUpward{18, 4, 120, 8, 8, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 0, 0x1E};
		/** What breaks out of him as his rage begins. */
		constexpr FSkill Outburst{0, 4, 120, 8, 8, 0, 100.0f, {-5.0f, 0.0f}, {-5.0f, -20.0f}, 0, 0x1E};

		constexpr float Gravity = 0.7f, MostFall = 32.0f, MostFallStriking = 20.0f;
		/** Going he slows by so much a step; wild he gathers pace by so much, and slows by more. */
		constexpr float Slows = 0.7f, WildGains = 3.0f, WildMost = 14.0f, WildSlows = 4.0f, WildRunGains = 1.0f, WildRunMost = 16.0f;
		constexpr float Leap = 16.0f, LeapMost = 32.0f, TurnsLeap = 0.7f;
		/** The way that is asked carries him along in the air, beside his speed: more by so much each step, to so much. */
		constexpr float DriftGains = 0.4f, MostDrift = 8.0f;
		constexpr float DiveSinks = 1.0f, DiveSpeed = 20.0f, DiveSlows = 0.3f;
		/** How his last blow leaps down, and how far ahead: with the way ahead held farther. */
		constexpr float LastFalls = 32.0f, LastGoes = 16.0f, LastGoesFar = 32.0f;
		/** Where what he swings by next hangs, as a row that began wild ends without that. */
		constexpr float HangsAhead = 200.0f;
		constexpr float StrikeSlows = 0.2f, LowReach = 30.0f, LowPushes = 15.0f, LowSlowsWild = 0.3f, LastPushes = 10.0f;
		/** With the quicker blows: the step from which each may be broken off whatever it met. */
		constexpr int32 UpBreaksFrom = 0x28, LowBreaksFrom = 0x28, WildLowBreaksFrom = 0x1E;
		/** His power is gone in so many steps of his rage; how long he gathers it; and lets it go. */
		constexpr float RageLasts = 180.0f;
		constexpr uint16 GathersFor = 0x1E, LetsGoAfter = 0x14, LetsGoAt = 10;
		constexpr int32 BurstsAt = 0x1E;
		/** The guard's button held so long is the guard, while it is the strike's too. */
		constexpr int32 HeldLong = 0x14;
		/** The aura he had goes out where he is in so many steps, from full light to half. */
		constexpr int32 AuraShows = 0x4B, AuraLeaves = 90, AuraGains = 8, FullLight = 255;
		constexpr std::array<uint8, 3> TrailColour{255, 0, 0};
		constexpr uint8 TrailSeen = 0x7F;
		constexpr int32 TrailInterval = 3;
	}

	/**
	 * Oswald, the shadow knight: he leaps twice and dives, strikes four blows of which the last brings him down from above, and has
	 * no guard: his strike held calls up his rage, in which he is quicker and nothing throws him off, until his power is gone.
	 */
	class FClassicOswald final : public FClassicPlayer
	{
	public:
		FClassicOswald(FClassicWorld& InWorld, FClassicPad& InPad, const FClassicFlags& InFlags)
			: FClassicPlayer(InWorld, InPad, InFlags, OswaldPace, OswaldKind, SignFiles)
		{
			const FClassicArt Mine = World.FindArt(Art);
			UseArt(Mine);
			for (FClassicPicture* Each : Beneath) { Each->Use(Mine); }
			Aura.Set(AuraShows);
			Trail.emplace();
			Trail->Colour = TrailColour;
			Trail->Interval = TrailInterval;
			Trail->Opacity = TrailSeen;
		}

		std::span<FClassicPicture* const> Under() override { return Beneath; }

	private:
		/** The animations of his art. */
		enum EShows : int16
		{
			Stands = 0x01, TurnsRound = 0x02, SetsOut = 0x05, Walking = 0x06, Running = 0x07, StopsWalk = 0x08, StopsRun = 0x09,
			GoesDown = 0x0A, Crouched = 0x0B, GetsUp = 0x0D, TurnsLow = 0x0E, Springs = 0x0F, SpringsLow = 0x10, GoesUp = 0x11, Tips = 0x12,
			ComesDown = 0x13, LandsOn = 0x14, LandsLow = 0x15, SpringsAgain = 0x16, GoesUpAgain = 0x17, TipsAgain = 0x18,
			StrikesFirst = 0x19, StrikesSecond = 0x1A, StrikesThird = 0x1B, SwingsUp = 0x1C, SwingsDown = 0x1D, FirstHook = 0x1E, SecondHook = 0x1F,
			EndsRow = 0x20, AirStrikesFirst = 0x21, AirStrikesSecond = 0x22, AirStrikesThird = 0x23, ReadiesDive = 0x24, Dives = 0x25, EndsDive = 0x26,
			LooksUp = 0x27, SeesUp = 0x28, StrikesUp = 0x29, StrikesLow = 0x2A, LowEndsLow = 0x2B, LowEnds = 0x2C,
			Staggers = 0x2D, FliesBack = 0x2E, FallsBack = 0x2F, LandsBack = 0x30, LiesBack = 0x31, RisesAgain = 0x32,
			OpensHisBag = 0x33, LooksIntoBag = 0x34, ClosesBag = 0x35, HoldsThing = 0x36, Bites = 0x38, Chews = 0x39, IsDone = 0x3A,
			Drinks = 0x3B, DrinksOn = 0x3C, ThrowsIt = 0x3D, PutsItDown = 0x3E, PlantsSeed = 0x3F, Pours = 0x40, PoursOut = 0x41,
			RaisesStone = 0x42, HoldsStone = 0x43, HoldsStoneUp = 0x45, CastsSpell = 0x46, LowersStone = 0x47,
			GathersRage = 0x48, BreaksOut = 0x49, LetsRageBe = 0x4A, IsFrozen = 0x4C, SpentOut = 0x4D, SpentEnds = 0x4E, CalmsDown = 0x4F, LetsRageGo = 0x70,
			WildLow = 0x6E, WildLastBlow = 0x68, WildAirLastBlow = 0x6D,
			LeapsForLast = 0x92, FallsForLast = 0x93, LandsLast = 0x94, LastHook = 0x95, StepsBack = 0x9B
		};
		static constexpr uint8 EndsRage = 8;

		const FMoves& OwnMoves() const override
		{
			static constexpr FMoves Mine{EShows::Stands, ComesDown, LandsOn, LandsLow, {RaisesStone, HoldsStone, LowersStone}, {SpentOut, SpentEnds},
				EShows::Staggers, {FliesBack, FallsBack, LandsBack, LiesBack, RisesAgain}, IsFrozen,
				{OpensHisBag, LooksIntoBag, ClosesBag, HoldsThing, HoldsThing}, {Bites, Chews, IsDone}, ThrowsIt, PutsItDown, PutsItDown, PlantsSeed, ClosesBag,
				{EShows::Drinks, EShows::DrinksOn, IsDone}, {EShows::Pours, PoursOut}, 7, 1, 10,
				{67.0f, -184.0f}, {67.0f, -184.0f}, {RaisesStone, HoldsStoneUp, LowersStone}, CastsSpell, 43,
				{GoesDown, Crouched, GetsUp, GetsUp, TurnsLow}, 8};
			return Mine;
		}
		FPoint PhozonsGoTo() const override { return {25.0f * Side + Place[0], Place[1] - 112.0f}; }
		int32 StoneLooks(int32 Level) const override
		{
			static constexpr std::array<int32, 6> From{0, 8, 12, 19, 26, 34};
			return static_cast<int32>(std::ranges::upper_bound(From, Level) - From.begin());
		}
		int32 HoldsFor(int32 Animation) const override;
		int32 Shown(int32 Index) const override;
		const FDining* Dining() const override
		{
			static constexpr FDining Mine{{0x7E, 0x7D, 0x7E, 0x7F, 0x82}, 0x83, 0x84, {{{0x85, 0x86, 0x87}, {0x88, 0x89, 0x8A}, {0x8B, 0x8C, 0x8D}}},
				{0x81, -1, 3, 4, 0x7D, 0x7E}, TableArt};
			return &Mine;
		}
		const FTalking& Talking() const override
		{
			static constexpr FTalking Mine{{{{0x75, 0x75, 0x76, 0x75, -1}, {0x77, 0x78, 0x79, 0x78, 0x7A}, {0x7B, 0x7C, 0x7D, 0x7C, 0x7E},
				{0x7F, 0x80, 0x81, 0x80, 0x82}, {0x7F, 0x80, 0x81, 0x80, 0x82}}}, StepsBack, TurnsRound, -1, EShows::Stands};
			return Mine;
		}
		int32 StopsBy(int32 Now) const override { return Now == Running ? StopsRun : Now == Walking ? StopsWalk : -1; }

		bool IsBerserk() const override { return bWild; }
		EClassicButton GuardsBy() const override { return EClassicButton::OswaldHolds; }

		void Does() override;
		void HasDone() override;
		void Struck(FClassicCharacter* By) override
		{
			if (bWild) { StaysSteady(); }
			FClassicPlayer::Struck(By);
			if (State() == ClassicDoes::Thrown) { LeavesRage(); }
		}
		void Move() override
		{
			FClassicPlayer::Move();
			Swing.Carry(*this);
		}
		void Prepare(bool bHeld) override;
		void ShowOver(bool bHeld) override
		{
			FClassicPlayer::ShowOver(bHeld);
			Trail->Follow(bTrails, MarkedPoint(), Layer);
		}

		void StandsOrGoes();
		void Goes();
		/** Another gait from where the one he has is. */
		void ChangesGait(int32 Index);
		void Walks();
		/** Asked to strike he turns to it, upward or not. */
		void TurnsToStrike();
		void Leaps();
		void InTheAir();
		void StrikesInAir();
		void DivesDown();
		void StrikesOnGround();
		/** What a blow comes to, and the parts that follow it. */
		void Takes(EBlow Comes, uint8 Over, uint8 Follows);
		void StrikesLast();
		void EndsRowTamed();
		void StrikesFromLow();
		void EndsLow();
		void CallsUpRage();
		void CoolsDown();
		/** His rage is over, its aura left behind. */
		void LeavesRage();
		/** He leaves an image of himself behind him three times as he strikes wild. */
		void LeavesImages(int32 Index)
		{
			if (bWild && !IsUnder(ClassicCharm::Unseen)) { FClassicShadow::Follow(World, Flags, *this, Shown(Index), nullptr); }
		}
		void IgnoresStrikes()
		{
			Pad.Ignore(EClassicButton::Strike);
			Pad.Ignore(GuardsBy());
		}
		void StrikesUpward()
		{
			SetState(ClassicDoes::Strikes);
			Enter(PartUpward);
		}
		void HoldsView() const
		{
			if (World.Fight != nullptr) { World.Fight->HoldViewsHeight(); }
		}
		void LetsViewBack() const
		{
			if (World.Fight != nullptr) { World.Fight->LetViewBack(); }
		}

		enum EStandPart : uint8 { Stays, Turns = 2, GoesOn };
		enum ELeapPart : uint8 { Readies, Airborne, TouchesDown, AloftFirst, AloftSecond, AloftThird, AloftLast, Diving, DiveLands };
		enum EAirBeat : uint8 { Rises, TipsOver, Sinks, LeapsAgain, RisesAnew, TipsAnew, SinksAnew };
		enum EStrikePart : uint8 { Chooses, PartUpward, PartFirst, PartSecond, PartThird, PartWildLast, LeapsUp, FallsDown, Lands, PartEnds, PartStands = 0xFF };

		bool bWild = false;
		bool bRuns = false;
		bool bTrails = false;
		bool bShowsAura = false;
		float Drift = 0.0f;
		int32 AuraLight = 0;
		int32 LeftAuraFor = 0;
		FClassicSwing Swing;
		FClassicPicture Aura, LeftAura;
		std::array<FClassicPicture*, 3> Beneath{&LeftAura, &Aura, &Swing.Picture};
	};

	int32 FClassicOswald::HoldsFor(int32 Animation) const
	{
		struct FHold { int16 Of; int16 Steps; };
		static constexpr FHold Holds[] = {{StopsWalk, 5}, {StopsRun, 0xB}, {GetsUp, 0xB}, {TurnsLow, 0xD}, {LandsOn, 0xF}, {LandsLow, 5},
			{StrikesFirst, 0x1B}, {StrikesSecond, 0x1E}, {StrikesThird, 0x1F}, {SwingsDown, 0x3E}, {AirStrikesFirst, 0x19}, {AirStrikesSecond, 0x1E},
			{AirStrikesThird, 0x1B}, {EndsDive, 0x24}, {StrikesUp, 0x28}, {StrikesLow, 0x32}, {EShows::Staggers, 0x10}, {RisesAgain, 0x12}, {ClosesBag, 0xA},
			{IsDone, 0x3E}, {ThrowsIt, 0x20}, {PutsItDown, 0x14}, {PlantsSeed, 0x23}, {PoursOut, 0xA}, {CastsSpell, 0x2A}, {LowersStone, 0xB},
			{LetsRageBe, 0xC}, {0x50, 3}, {0x53, 5}, {0x54, 3}, {0x55, 0x14}, {0x5C, 6}, {0x61, 5}, {0x65, 0x10}, {0x66, 0x11}, {0x67, 0xF},
			{WildLastBlow, 0x19}, {0x6A, 0x14}, {0x6B, 0x12}, {0x6C, 0x12}, {WildAirLastBlow, 0x16}, {WildLow, 0x26}, {0x6F, 0x13}, {LetsRageGo, 0x18}};
		const FHold* const Found = std::ranges::find(Holds, Animation, [](const FHold& Each) { return static_cast<int32>(Each.Of); });
		return Found != std::end(Holds) ? Found->Steps : 0;
	}

	int32 FClassicOswald::Shown(int32 Index) const
	{
		if (IsFrog()) { return Index; }
		const int32 Now = Animation();
		if ((Index == EShows::Stands || Index == GoesDown) && !bWild && Now == StrikesLow) { Index = Index == GoesDown ? LowEndsLow : LowEnds; }
		else if (Index == Springs && Now == Crouched) { Index = SpringsLow; }
		// Each as he shows it wild (none of its own: 0).
		static constexpr std::array<int16, 0x30> Wild{0, 0x4F, 0x50, 0, 0x59, 0x58, 0x5A, 0x5B, 0x5C, 0x5C, 0x51, 0x52, 0x52, 0x54, 0x53, 0x5D,
			0, 0x5E, 0x5F, 0x60, 0x61, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0, 0, 0, 0,
			0x69, 0x6A, 0x6B, 0x6C, 0, 0, 0, 0, 0, 0x6F, 0x6E, 0, 0, 0x55, 0x56, 0x57};
		const bool bOther = bWild && 0 <= Index && Index < static_cast<int32>(Wild.size()) && Wild[static_cast<std::size_t>(Index)] != 0;
		return bOther ? Wild[static_cast<std::size_t>(Index)] : Index;
	}

	void FClassicOswald::Does()
	{
		bShowsAura = false;
		switch (State())
		{
			case ClassicDoes::Stands:
				if (IsSpent() || 0 < Ailment(EClassicAilment::Dizzy)) { break; }
				return StandsOrGoes();
			case ClassicDoes::Leaps: return Leaps();
			case ClassicDoes::Crouches: return CrouchesAsMost();
			case ClassicDoes::StrikesLow: return StrikesFromLow();
			case ClassicDoes::Guards: return CallsUpRage();
			case ClassicDoes::Strikes: return StrikesOnGround();
			case EndsRage: return CoolsDown();
			default: break;
		}
		FClassicPlayer::Does();
	}

	void FClassicOswald::HasDone()
	{
		if (IsFrog()) { bShowsAura = false; }
		bTrails = bWild && !IsUnder(ClassicCharm::Unseen);
		if (!bWild) { return; }
		if (World.Lessons == nullptr || !World.Lessons->IsHeldBack(ClassicHeld::Pause)) { Spend(MostPow / RageLasts, true); }
		if (IsSpent()) { LeavesRage(); }
	}

	void FClassicOswald::LeavesRage()
	{
		if (!std::exchange(bWild, false)) { return; }
		LeftAura.Set(AuraShows);
		LeftAuraFor = AuraLeaves;
	}

	void FClassicOswald::Prepare(bool bHeld)
	{
		FClassicPlayer::Prepare(bHeld);
		const auto Shows = [this, bHeld](FClassicPicture& Which, int32 Light)
		{
			Which.Sprite.Colours[0].A = Which.Sprite.ColourTargets[0].A = static_cast<uint8>(Light);
			ShowAlone(Which, Place, false, bHeld);
		};
		if (bShowsAura)
		{
			AuraLight = std::min(AuraLight + AuraGains, FullLight);
			Shows(Aura, AuraLight);
		}
		if (0 < LeftAuraFor)
		{
			Shows(LeftAura, FullLight - (AuraLeaves - LeftAuraFor) * FullLight / (AuraLeaves * 2));
			if (!bHeld) { --LeftAuraFor; }
		}
		if (Swing.bOn) { ShowAlone(Swing.Ready(), Swing.Hook, Side < 0.0f, bHeld); }
	}

	void FClassicOswald::ChangesGait(int32 Index)
	{
		FSprite& Sprite = Picture.Sprite;
		if (Sprite.Tracks.empty()) { return Play(Index); }
		const int32 KeyNow = Sprite.Tracks.front().Key, Gone = Sprite.Tracks.front().Duration - LeftOfKey();
		Play(Index);
		Sprite.RestoreTrackKey(KeyNow);
		for (int32 Step = 0; Step < Gone; ++Step) { Sprite.Step(nullptr); }
	}

	void FClassicOswald::Walks()
	{
		const bool bDown = Asks(AskDown);
		const int32 Way = bDown ? 0 : Asks(AskRight) ? 1 : Asks(AskLeft) ? -1 : 0;
		if (Way == 0)
		{
			Slow(bWild ? WildSlows : Slows);
			return;
		}
		// Running to the left he gathers pace more slowly, but comes to more of it.
		const bool bLeftRun = Way < 0 && Gait == 1;
		const float Gains = !bWild ? Gain(Gait) : bLeftRun ? WildRunGains : WildGains;
		const float Most = !bWild ? MostSpeed(Gait) : bLeftRun ? WildRunMost : WildMost;
		Speed[0] = std::clamp(static_cast<float>(Way) * Gains + Speed[0], -Most, Most);
	}

	void FClassicOswald::TurnsToStrike()
	{
		if (TapsWithUp()) { StrikesUpward(); }
		else if ((Asks(AskStrike) || (!SharesStrike() && Pad.Held(GuardsBy()))) && OnGround()) { SetState(ClassicDoes::Guards); }
	}

	void FClassicOswald::Goes()
	{
		enum : uint8 { Starts, IsGoing, Stops };
		if (Beat() == Starts)
		{
			Play(SetsOut);
			if (AnimationOver()) { EnterBeat(IsGoing); }
			if (!AsksAhead())
			{
				ComesToRest();
				return Enter(Stays);
			}
		}
		if (Beat() == IsGoing)
		{
			if (BeatBegins()) { bRuns = false; }
			const bool bFast = MostSpeed(0) <= std::fabs(Speed[0]);
			Gait = bFast ? 1 : 0;
			if (bFast != bRuns) { ChangesGait(bFast ? Running : Walking); }
			else { Play(bFast ? Running : Walking); }
			bRuns = bFast;
			if (!AsksAhead()) { EnterBeat(Stops); }
		}
		if (Beat() != Stops) { return; }
		if (BeatBegins())
		{
			ComesToRest();
			Play(Animation() == Running ? StopsRun : StopsWalk);
		}
		if (AnimationOver()) { Enter(Stays); }
	}

	void FClassicOswald::StandsOrGoes()
	{
		enum : uint8 { Ahead, Raises, SeesAbove };
		if (Part() == Stays)
		{
			if (Beat() == Ahead)
			{
				if (BeatBegins()) { Play(EShows::Stands); }
				if (AnimationOver()) { Play(EShows::Stands); }
				if (!bWild && Asks(AskUp)) { EnterBeat(Raises); }
			}
			if (Beat() == Raises)
			{
				Play(LooksUp);
				if (AnimationOver()) { EnterBeat(SeesAbove); }
			}
			if (Beat() == SeesAbove)
			{
				Play(SeesUp);
				if (!Asks(AskUp)) { EnterBeat(Ahead); }
			}
			if (AsksAhead()) { Enter(GoesOn); }
			if (AsksBack()) { Enter(Turns); }
		}
		if (Part() == Turns)
		{
			if (Begins())
			{
				if (bWild) { SetAcross(0.0f); }
				Face(-Side);
				Play(TurnsRound);
			}
			if (AnimationOver())
			{
				ComesToRest();
				Enter(Stays);
			}
			Slow(bWild ? WildSlows : Slows);
		}
		if (Part() == GoesOn) { Goes(); }

		const bool bGoing = Part() == GoesOn;
		if (!OnGround()) { return SetState(ClassicDoes::Falls); }
		if (!bWild) { Rest(); }
		Walks();
		if (Asks(AskJump)) { SetState(ClassicDoes::Leaps); }
		if (Asks(AskDown)) { SetState(ClassicDoes::Crouches); }
		TurnsToStrike();
		if (bWild) { return; }
		if (Asks(AskStone)) { SetState(ClassicDoes::DrawsIn); }
		if (!bGoing)
		{
			if (AsksBag()) { SetState(ClassicDoes::OpensBag); }
			if (AsksBoard()) { SetState(ClassicDoes::SortsBags); }
			if (AsksRing()) { SetState(ClassicDoes::ChoosesSpell); }
		}
		if (Speaks()) { SetState(ClassicDoes::Speaks); }
	}

	void FClassicOswald::InTheAir()
	{
		if (Beat() == Rises)
		{
			Play(GoesUp);
			if (0.0f < Speed[1]) { EnterBeat(TipsOver); }
		}
		if (Beat() == TipsOver)
		{
			Play(Tips);
			if (AnimationOver()) { EnterBeat(Sinks); }
		}
		if (Beat() == Sinks) { Play(ComesDown); }
		if (Beat() == LeapsAgain)
		{
			if (BeatBegins())
			{
				for (const auto& [Asking, Way] : {std::pair{AskRight, 1.0f}, std::pair{AskLeft, -1.0f}})
				{
					if (!Asks(Asking)) { continue; }
					Face(Way);
					Speed[0] = std::fabs(Speed[0]) * (TurnsLeap * Way);
				}
				SetDown(0.0f);
				Lift(-Leap, LeapMost);
			}
			Play(SpringsAgain);
			if (AnimationOver()) { EnterBeat(RisesAnew); }
		}
		if (Beat() == RisesAnew)
		{
			Play(GoesUpAgain);
			if (0.0f < Speed[1]) { EnterBeat(TipsAnew); }
		}
		if (Beat() == TipsAnew)
		{
			Play(TipsAgain);
			if (AnimationOver()) { EnterBeat(SinksAnew); }
		}
		if (Beat() == SinksAnew) { Play(ComesDown); }

		if (Fall(Gravity, MostFall))
		{
			Speed[0] += Drift;
			return Enter(TouchesDown);
		}
		Place[0] = Drift + Place[0];
		if (Beat() < LeapsAgain && Asks(AskJump)) { EnterBeat(LeapsAgain); }
		for (const auto& [Asking, Way] : {std::pair{AskLeft, -1.0f}, std::pair{AskRight, 1.0f}})
		{
			if (!Asks(Asking)) { continue; }
			Face(Way);
			Drift = std::clamp(DriftGains * Way + Drift, -MostDrift, MostDrift);
		}
		if (Asks(AskStrike) && !IsSpent()) { Enter(AloftFirst); }
	}

	void FClassicOswald::StrikesInAir()
	{
		struct FAirBlow
		{
			EShows Strikes;
			const FSkill &Skill, &Wild;
			FDrive Drives[2];
			int32 Haste;
		};
		static constexpr FAirBlow Row[] = {
			{AirStrikesFirst, AirFirst, WildAirFirst, {{EDrive::Thrust, 6, -1}, {EDrive::Thrust, 6, -1}}, 8},
			{AirStrikesSecond, AirSecond, WildAirSecond, {{EDrive::Ease, 0, 4}, {EDrive::Thrust, 5, -1}}, 8},
			{AirStrikesThird, AirThird, WildAirThird, {{EDrive::Ease, 0, 5}, {EDrive::Thrust, 6, -1}}, 10}};
		uint8 At = AloftFirst;
		for (const FAirBlow& Each : Row)
		{
			if (Part() == At)
			{
				if (Begins())
				{
					if (At == AloftFirst) { BeginsAirBlows(); }
					LeavesImages(Each.Strikes);
				}
				Drive(Each.Drives);
				const EBlow Comes = BlowInAir(Each.Strikes, bWild ? Each.Wild : Each.Skill, Each.Haste);
				if (Comes == EBlow::Over)
				{
					Enter(Airborne);
					return EnterBeat(SinksAnew);
				}
				if (Comes == EBlow::Next) { Enter(At + 1); }
			}
			++At;
		}
	}

	void FClassicOswald::DivesDown()
	{
		if (Part() == AloftLast)
		{
			if (Begins()) { LeavesImages(WildAirLastBlow); }
			if (bWild)
			{
				if (BlowInAir(WildAirLastBlow, WildAirLast, -1) == EBlow::Over)
				{
					Enter(Airborne);
					EnterBeat(SinksAnew);
				}
				return;
			}
			Stance.bPassesThrough = true;
			Fall(Gravity, DiveSinks);
			Play(ReadiesDive);
			if (AnimationOver())
			{
				SetAcross(0.0f);
				SetDown(0.0f);
				Enter(Diving);
				for (const auto& [Asking, Way] : {std::pair{AskRight, 1.0f}, std::pair{AskLeft, -1.0f}})
				{
					if (!Asks(Asking)) { continue; }
					Face(Way);
					Push(DiveSpeed, DiveSpeed);
				}
			}
		}
		if (Part() == Diving)
		{
			if (BeatBegins())
			{
				Spend(static_cast<float>(Dive.Pow));
				TriesLuck(Dive);
			}
			Stance.bPassesThrough = true;
			StrikeWith(Dive);
			Play(Dives);
			Lift(DiveSpeed, DiveSpeed);
			Push(DiveSpeed, DiveSpeed);
			if (OnGround())
			{
				Enter(DiveLands);
				SetAcross(0.0f);
				SetDown(0.0f);
			}
		}
		if (Part() != DiveLands) { return; }
		StrikeWith(Dive);
		Play(EndsDive);
		Slow(DiveSlows);
		if (AnimationOver()) { SetState(ClassicDoes::Stands); }
	}

	void FClassicOswald::Leaps()
	{
		if (Part() == Readies)
		{
			if (Begins()) { Play(Springs); }
			if (!AnimationOver()) { return; }
			if (Asks(AskLeft)) { Face(-1.0f); }
			if (Asks(AskRight)) { Face(1.0f); }
			Drift = 0.0f;
			Speed[1] = 0.0f;
			Lift(-Leap, Leap);
			Enter(Airborne);
		}
		bMeetsFloors = true;
		if (Part() == Airborne) { InTheAir(); }
		if (Part() == TouchesDown) { return SetState(ClassicDoes::Lands); }
		if (AloftFirst <= Part() && Part() < AloftLast) { StrikesInAir(); }
		if (AloftLast <= Part()) { DivesDown(); }
	}

	void FClassicOswald::Takes(EBlow Comes, uint8 Over, uint8 Follows)
	{
		const auto GoesTo = [this](uint8 Which)
		{
			if (Which == PartStands) { SetState(ClassicDoes::Stands); }
			else { Enter(Which); }
		};
		switch (Comes)
		{
			case EBlow::GoesOn: break;
			case EBlow::Over: GoesTo(Over); break;
			case EBlow::Next: GoesTo(Follows); break;
			case EBlow::Guard: SetState(ClassicDoes::Guards); break;
			case EBlow::Leap: SetState(ClassicDoes::Leaps); break;
			case EBlow::Crouch: SetState(ClassicDoes::Crouches); break;
			case EBlow::Up: Enter(PartUpward); break;
		}
	}

	void FClassicOswald::StrikesLast()
	{
		if (Part() == LeapsUp)
		{
			if (Begins())
			{
				SetAcross(0.0f);
				SetDown(0.0f);
				Play(LeapsForLast);
				Swing.Begin(*this, LastHook);
				Swing.bHangsAcross = Swing.bHangsDown = true;
			}
			if (AnimationOver()) { Enter(FallsDown); }
		}
		if (Part() == FallsDown)
		{
			if (Begins())
			{
				Speed = {Side * (AsksAhead() ? LastGoesFar : LastGoes), LastFalls};
				Play(FallsForLast);
			}
			Stance.bPassesThrough = bMeetsFloors = true;
			HoldsView();
			if (OnGround())
			{
				LetsViewBack();
				Stop();
				Enter(Lands);
			}
		}
		if (Part() != Lands) { return; }
		Play(LandsLast);
		StrikeWith(Last);
		FBlow Ends{-1, &Last, true};
		Ends.bKeepsFacing = true;
		Takes(Blow(Ends), PartStands, PartStands);
	}

	void FClassicOswald::EndsRowTamed()
	{
		enum : uint8 { SwingsOver, ComesOver };
		bMeetsFloors = true;
		HoldsView();
		if (Beat() == SwingsOver)
		{
			if (BeatBegins())
			{
				if (Pad.Held(EClassicButton::Right)) { Face(1.0f); }
				if (Pad.Held(EClassicButton::Left)) { Face(-1.0f); }
				SetAcross(0.0f);
				SetDown(0.0f);
				Play(SwingsUp);
				Swing.Begin(*this, FirstHook);
				Swing.bHangsAcross = Swing.bHangsDown = true;
			}
			if (!AnimationOver()) { return; }
			SetAcross(0.0f);
			SetDown(0.0f);
			Play(SwingsDown);
			Swing.Begin(*this, SecondHook);
			Swing.Hook[0] += Side * HangsAhead;
			if (const std::optional<float> Floor = World.Floors.At(World.Within(Swing.Hook[0]))) { Swing.Hook[1] = *Floor; }
			Swing.bHangsDown = true;
			EnterBeat(ComesOver);
		}
		StrikeWith(Last);
		FBlow Ends{-1, &Last, true};
		Ends.bKeepsFacing = true;
		Takes(Blow(Ends), PartStands, PartFirst);
		if (!AnimationOver()) { return; }
		LetsViewBack();
		if (const std::optional<float> Floor = World.Floors.At(World.Within(Place[0]))) { Place[1] = *Floor; }
	}

	void FClassicOswald::StrikesOnGround()
	{
		static constexpr FDrive UpDrives[] = {{EDrive::Slow, 0, 0xE}, {EDrive::Thrust, 0xF, -1}};
		static constexpr FDrive FirstDrives[] = {{EDrive::Slow, 0, 7}, {EDrive::Thrust, 8, 0xC}, {EDrive::Ease, 0xD, -1}};
		static constexpr FDrive NextDrives[] = {{EDrive::Slow, 0, 7}, {EDrive::Thrust, 8, 0xB}, {EDrive::Ease, 0xC, -1}};
		struct FRowBlow
		{
			EShows Strikes;
			const FSkill &Skill, &Wild;
			std::span<const FDrive> Drives;
		};
		static constexpr FRowBlow Row[] = {{StrikesFirst, First, WildFirst, FirstDrives}, {StrikesSecond, Second, WildSecond, NextDrives},
			{StrikesThird, Third, WildThird, NextDrives}};

		if (Asks(AskStrike)) { Unrest += 2; }
		if (Part() == Chooses) { Enter(Pad.Held(EClassicButton::Up) ? PartUpward : PartFirst); }
		if (Part() == PartUpward)
		{
			Drive(UpDrives);
			const FSkill& Skill = bWild ? WildUpward : Upward;
			StrikeWith(Skill);
			Slow(StrikeSlows);
			Fall(Gravity, MostFallStriking);
			const bool bQuick = IsQuick();
			const EBlow Comes = Blow({StrikesUp, &Skill, true, false, bQuick ? UpBreaksFrom : -1, true});
			if (Comes != EBlow::GoesOn && (!bQuick || Comes == EBlow::Up)) { SetState(ClassicDoes::Stands); }
			else { Takes(Comes, PartStands, PartSecond); }
			if (State() != ClassicDoes::Strikes) { return; }
		}
		uint8 At = PartFirst;
		for (const FRowBlow& Each : Row)
		{
			if (Part() == At)
			{
				if (!bWild) { Drive(Each.Drives); }
				else
				{
					if (Begins()) { LeavesImages(Each.Strikes); }
					Slow(StrikeSlows);
				}
				const FSkill& Skill = bWild ? Each.Wild : Each.Skill;
				StrikeWith(Skill);
				Fall(Gravity, MostFallStriking);
				FBlow Struck{Each.Strikes, &Skill, true, true};
				Struck.bFollowsFoe = true;
				Takes(Blow(Struck), PartEnds, At != PartThird ? At + 1 : bWild ? PartWildLast : LeapsUp);
				if (State() != ClassicDoes::Strikes || Part() == PartUpward) { return; }
			}
			++At;
		}
		if (LeapsUp <= Part() && Part() <= Lands) { return StrikesLast(); }
		if (Part() == PartWildLast)
		{
			Slow(StrikeSlows);
			if (!bWild) { return EndsRowTamed(); }
			if (Begins()) { LeavesImages(WildLastBlow); }
			StrikeWith(WildLast);
			Fall(Gravity, MostFallStriking);
			FBlow Ends{WildLastBlow, &WildLast, true};
			Ends.Pushes = LastPushes;
			return Takes(Blow(Ends), PartStands, PartFirst);
		}
		if (Part() != PartEnds) { return; }
		Slow(StrikeSlows);
		Play(EndsRow);
		if (AnimationOver()) { SetState(ClassicDoes::Stands); }
	}

	void FClassicOswald::StrikesFromLow()
	{
		static constexpr FDrive Drives[] = {{EDrive::Slow, 0, 6}, {EDrive::Rush, 7, 0x12, 0.3f}, {EDrive::Ease, 0x13, 0x27}, {EDrive::Slow, 0x28, -1}};
		constexpr std::size_t SwordTrack = 4, WildSwordTrack = 5;
		constexpr int32 FirstGoneAt = 5, WildFirstGoneAt = 1;
		Stance.bStrikesLow = true;
		Reaches = LowReach;
		if (Part() != 0) { return EndsLow(); }
		Fall(OswaldPace.Gravity, OswaldPace.MostFall);
		const bool bQuick = IsQuick();
		const FSkill* Skill = nullptr;
		if (bWild)
		{
			Slow(LowSlowsWild);
			Skill = Animation() == WildLow && WildFirstGoneAt < TrackKey(WildSwordTrack) ? &WildLowSecond : &WildLowFirst;
			StrikeWith(*Skill);
		}
		else
		{
			Skill = Animation() == StrikesLow && FirstGoneAt < TrackKey(SwordTrack) ? &LowSecond : &LowFirst;
			StrikeWith(*Skill);
			Drive(Drives);
			if (bQuick)
			{
				Play(StrikesLow);
				if (AnimationOver()) { return Enter(1); }
			}
		}
		FBlow Low{StrikesLow, Skill, true, false, !bQuick ? -1 : bWild ? WildLowBreaksFrom : LowBreaksFrom};
		Low.bFollowsFoe = true;
		Low.bLow = true;
		Low.Pushes = bWild || !bQuick ? LowPushes : 0.0f;
		switch (Blow(Low))
		{
			case EBlow::GoesOn: break;
			case EBlow::Over: SetState(ClassicDoes::Stands); break;
			case EBlow::Next:
			case EBlow::Guard: SetState(ClassicDoes::Guards); break;
			case EBlow::Leap: SetState(ClassicDoes::Leaps); break;
			case EBlow::Crouch:
				if (bWild || !bQuick) { SetState(ClassicDoes::Crouches); }
				else if (Asks(AskStrike) && !IsSpent()) { Enter(1); }
				break;
			case EBlow::Up:
				if (bQuick) { StrikesUpward(); }
				break;
		}
	}

	void FClassicOswald::EndsLow()
	{
		enum : uint8 { Chooses, StaysLow, GetsUpAgain };
		const bool bQuick = IsQuick();
		if (bQuick) { ForgetMet(); }
		Fall(OswaldPace.Gravity, OswaldPace.MostFall);
		Slow(1.0f);
		if (Beat() == Chooses) { EnterBeat(Pad.Held(EClassicButton::Down) ? StaysLow : GetsUpAgain); }
		if (Beat() == StaysLow)
		{
			Play(LowEndsLow);
			if (AnimationOver()) { CrouchesAgain(1); }
		}
		else if (Beat() == GetsUpAgain)
		{
			Play(LowEnds);
			if (AnimationOver()) { SetState(ClassicDoes::Stands); }
		}
		if (!bQuick || IsSpent()) { return; }
		const ETurn To = TurnsTo(0);
		if (To == ETurn::Strikes && Asks(AskDown)) { Enter(0); }
		else if (To != ETurn::Walks && To != ETurn::Crouches) { TurnTo(To); }
	}

	void FClassicOswald::CallsUpRage()
	{
		enum : uint8 { Waits, Gathers, Bursts = 3, LetsBe, HasIt };
		if (!OnGround()) { Play(ComesDown); }
		if (!Fall(Gravity, MostFallStriking)) { return; }
		Slow(Slows);
		if (Part() == Waits)
		{
			if (Begins()) { Play(Animation() == Running ? StopsRun : Animation() == Walking ? StopsWalk : EShows::Stands); }
			if (AnimationOver()) { Play(EShows::Stands); }
			const bool bHolds = Pad.Held(GuardsBy());
			if (SharesStrike() ? Pad.Held(GuardsBy(), HeldLong) : bHolds) { Enter(bWild ? HasIt : Gathers); }
			else if (!bHolds)
			{
				if (!SharesStrike()) { Pad.Ignore(EClassicButton::Strike); }
				SetState(ClassicDoes::Strikes);
			}
			if (IsSpent())
			{
				IgnoresStrikes();
				SetState(ClassicDoes::Stands);
			}
			if (State() != ClassicDoes::Guards) { return; }
		}
		if (Part() == Gathers)
		{
			bShowsAura = true;
			if (Begins()) { Play(GathersRage); }
			if (GathersFor < Steps()) { Enter(Bursts); }
			if (IsSpent() || !Pad.Held(SharesStrike() ? EClassicButton::Strike : GuardsBy())) { Enter(LetsBe); }
		}
		if (Part() == LetsBe)
		{
			Play(LetsRageBe);
			if (AnimationOver())
			{
				IgnoresStrikes();
				return SetState(ClassicDoes::Stands);
			}
		}
		if (Part() == Bursts)
		{
			StrikeWith(Outburst);
			if (AnimationSteps() == BurstsAt) { ShowsCast(Middle()); }
			Play(BreaksOut);
			if (AnimationOver())
			{
				bWild = true;
				SetState(ClassicDoes::Stands);
				PassLesson(ClassicLesson::Rages);
				IgnoresStrikes();
				return;
			}
		}
		if (Part() == HasIt)
		{
			IgnoresStrikes();
			SetState(EndsRage);
		}
	}

	void FClassicOswald::CoolsDown()
	{
		enum : uint8 { Stills, LetsGo };
		Slow(Slows);
		if (Beat() == Stills)
		{
			Play(CalmsDown);
			if (LetsGoAfter < BeatSteps()) { EnterBeat(LetsGo); }
		}
		if (Beat() != LetsGo) { return; }
		Play(LetsRageGo);
		if (BeatSteps() == LetsGoAt) { LeavesRage(); }
		if (AnimationOver()) { SetState(ClassicDoes::Stands); }
	}

	std::unique_ptr<FClassicPlayer> MakeClassicOswald(FClassicWorld& World, FClassicPad& Pad, const FClassicFlags& Flags)
	{
		return std::make_unique<FClassicOswald>(World, Pad, Flags);
	}

	FClassicPlayed ClassicOswaldPlayed()
	{
		constexpr int16 WalksOn = 0x06;
		return {{Art, SignFiles.Art, TableArt}, WalksOn, MakeClassicOswald};
	}
}
