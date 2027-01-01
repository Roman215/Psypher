#include "Simulation/Classic/ClassicPlayer.h"

#include "Data/ClassicGrowthData.h"
#include "Foundation/SaveArchive.h"
#include "Input/HeartBeat.h"
#include "Simulation/Classic/ClassicCast.h"
#include "Simulation/Classic/ClassicChat.h"
#include "Simulation/Classic/ClassicFlags.h"
#include "Simulation/Classic/ClassicItemActors.h"
#include "Simulation/Classic/ClassicLessons.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicShots.h"
#include "Simulation/Classic/ClassicSeller.h"
#include "Simulation/Classic/ClassicTalker.h"
#include "Simulation/Classic/ClassicTrophies.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Psypher::Simulation
{
	namespace
	{
		/** The word that says a blow may be broken off whatever it met, and the one that makes her power last. */
		constexpr int32 QuickBlows = 0x1A8, LastingPow = 0x1AA;
		/** How near she may stand to one she talks with, of what both stand out from their places. */
		constexpr float TalksApart = 0.9f;

		/** How she falls in most of what she does, and how the air or the ground slows her. */
		constexpr float Gravity = 0.7f, MostFall = 32.0f;
		constexpr float HangGravity = 0.1f, HangMost = 4.0f;
		/** As she is drawn when nothing tints her. */
		constexpr FClassicActor::FColour Seen{1.0f, 1.0f, 1.0f, 1.0f};

		/** Her power as it comes back each step, by itself and as she comes to; what a button pressed adds then. */
		constexpr float PowBack = 1.1111112f, PowBackSpent = 0.33333334f, PowPressed = 0.8333333f;
		constexpr int32 PowWaits = 60;
		constexpr float GuardTakes = 0.1f;
		constexpr float LastingShare = 0.25f;

		constexpr int32 MostHeld = 20, HeldLong = 20, HeldLongQuick = 5;
		/** The least haste with which the next blow follows; how long down is held for crouching, or let go against it. */
		constexpr int32 FollowsFrom = 10, CrouchHeld = 20, CrouchLeft = 10;
		/** The steps within which the strike let go strikes, while its button is the guard's too. */
		constexpr uint16 TapWithin = 10;
		constexpr float LandedMost = 12.0f;
		constexpr std::array<float, 2> LandedSlowing{1.0f, 0.3f};
		/** How fast a blow takes her ahead from a stand, how fast when she slides into it, and how she slows after. */
		constexpr float Thrusts = 10.0f, SlidesAhead = 15.0f, Eased = 0.3f;
		/** How fast one takes her that rushes ahead, and with the way ahead held. */
		constexpr float Rushes = 12.0f, RushesOn = 13.0f;

		/** What being struck gives her power; how long nothing strikes her once she has risen, and until when she is safe of it. */
		constexpr float PowStruck = 30.0f;
		constexpr int32 CalmRisen = 180, CalmUntil = 30;
		constexpr float StaggerSlows = 0.5f, ThrownSlows = 0.3f, GuardThrows = 1.5f;
		/** How long she lies thrown, and dead until it is told; what each strike pressed meanwhile adds to her unrest. */
		constexpr uint16 LiesFor = 0x1F, DeadFor = 60;
		constexpr int32 UnrestPressed = 2;

		/** How near a foe ahead is struck at, and from how far on she goes along with any. */
		constexpr int32 NearestFrom = 1000000;
		constexpr float StrikesAt = 300.0f, GoesAlong = 20.0f, SinksTo = 0.1f;
		constexpr int32 ApartAnyway = 150;

		/** What a phozon gives her power and her experience; what her stone has of one, by the hundreds in it, and more when it is easy. */
		constexpr float PowOfPhozon = 20.0f, StoredMoreWhenEasy = 1.5f;
		constexpr int32 LearntOfPhozon = 10, MostLearnt = 99999999;
		constexpr int32 LastLevel = static_cast<int32>(std::size(ClassicGrowthData::ExperienceToReach)) - 1;
		constexpr std::array<uint8, 20> StoredOfPhozon{10, 9, 8, 7, 7, 7, 6, 6, 6, 5, 5, 5, 4, 4, 4, 3, 3, 3, 2, 2};
		/** What her stone can hold: so much more every fifth level. */
		constexpr int32 Hundred = 100, LevelsToHundred = 5, HoldsMoreWhenEasy = 200, HoldsAtMost = 1000;
		constexpr int32 SaysHundredMore = 0x745, SaysStoneChanged = 0x72E;

		/** Little life and little power, and how often each is heard. */
		constexpr int32 SoundOfLife = 0x160, SoundOfPow = 0x161;
		constexpr float VeryLittle = 0.1f, Little = 0.3f;

		constexpr uint8 LayerOfHers = 5;
		/** How she sets out: with so many bags of so many places each. */
		constexpr int32 BagsAtFirst = 2;
		constexpr std::size_t PlacesOfEach = 8;

		/** What lies so far ahead of her is at her feet, so far off by the square of it across and down. */
		constexpr float BeforeHer = 4.0f, AtFeetAcross = 50.0f * 50.0f, AtFeetDown = 80.0f * 80.0f;
		constexpr int32 SoundOfCoin = 0x123, SoundOfTaking = 0x165, SaysNoRoom = 3;

		/** What a scene has her do in a talk. */
		constexpr FClassicCommand Talk[] = {{"TALK_START", ClassicDoes::TalkStart, false, false}, {"TALK_END", ClassicDoes::TalkEnd, false, false},
			{"TURNSWITCH", ClassicDoes::TurnsToGoal, false, false}};
		/** How fast she steps back from one too near to talk with. */
		constexpr float StepsBackBy = -0.3f;
		/** Where a talk's scene has her turn to, and how near it she need not. */
		constexpr float TalksGoal = 0.0f, NearGoal = 70.0f;
	}

	FClassicPlayer::FClassicPlayer(FClassicWorld& InWorld, FClassicPad& InPad, const FClassicFlags& InFlags, const FClassicPace& InPace,
		const FClassicKind& InKind, const FClassicIconFiles& InIcon)
		: FClassicCharacter(InWorld, InFlags, InKind), Pad(InPad), OwnPace(InPace), OwnIcon(InIcon)
	{
		Name = "player";
		SetIcon(OwnIcon);
		SetTeam(EClassicTeam::Player);
		SetLayer(LayerOfHers);
		SetState(ClassicDoes::ComesIn);
		for (int32 Count = 0; Count < BagsAtFirst; ++Count) { Bags.Add(PlacesOfEach); }
		DrawsLuck();
	}

	void FClassicPlayer::DrawsLuck()
	{
		/** One in how many it is, by the blows in her row. */
		static constexpr std::pair<int32, uint32> OneIn[] = {{100, 1}, {90, 2}, {80, 3}, {70, 4}, {60, 5}, {50, 6}, {40, 8}, {30, 10}, {20, 16}};
		constexpr uint32 AtMost = 32;
		const int32 Row = World.Fight != nullptr ? World.Fight->Chain() : 0;
		const auto Found = std::ranges::find_if(OneIn, [Row](const auto& Each) { return Each.first <= Row; });
		const auto Drawn = static_cast<int32>(World.Luck.Next() % (Found != std::end(OneIn) ? Found->second : AtMost));
		LuckIn = LuckIn != 0 ? std::min(LuckIn, Drawn) : Drawn;
	}

	void FClassicPlayer::TriesLuck(const FClassicSkill& Of)
	{
		if ((Of.More & FClassicSkill::TriesLuck) == 0) { return; }
		if (LuckIn != 0)
		{
			--LuckIn;
			return;
		}
		FClassicLuck::Strike(World, Flags, *this);
		DrawsLuck();
	}

	bool FClassicPlayer::IsQuick() const { return Flags.Word(QuickBlows) != 0; }
	EClassicButton FClassicPlayer::GuardsBy() const { return EClassicButton::StrikeHeld; }

	int32 FClassicPlayer::GuardWord() const
	{
		constexpr int32 Third = 2;
		const EClassicButton By = GuardsBy();
		return ClassicWord::GuardButton(By == EClassicButton::StrikeHeld ? 0 : Third + static_cast<int32>(By) - static_cast<int32>(EClassicButton::MercedesHolds));
	}

	bool FClassicPlayer::SharesStrike() const { return Flags.Word(GuardWord()) == ClassicWord::AsTheStrike; }
	int32 FClassicPlayer::StrikeHaste() const { return bSpent ? 0 : Pad.Haste(EClassicButton::Strike); }

	bool FClassicPlayer::HoldsUpward() const
	{
		return IsQuick() && !bSpent && Pad.Held(EClassicButton::Up) && Pad.Held(EClassicButton::Strike);
	}

	bool FClassicPlayer::TapsUpward() const
	{
		return (SharesStrike() || !Asks(AskStrikeHeld)) && TapsWithUp();
	}

	bool FClassicPlayer::TapsWithUp() const
	{
		return IsQuick() && Asks(AskStrike) && StrikeHeld < HeldLongQuick && Pad.Held(EClassicButton::Up);
	}

	void FClassicPlayer::Restart(int32 Animation)
	{
		if (0 <= Animation) { SetAnimation(Shown(Animation)); }
	}

	void FClassicPlayer::Play(int32 Index)
	{
		if (0 <= Index && Animation() != Shown(Index)) { Restart(Index); }
	}

	void FClassicPlayer::Ask()
	{
		FClassicCharacter::Ask();
		bDrawsPhozons = bFloats = bFindsTalk = false;
		Bags.LieTogether(World.Mends.ItemsTogether);
	}

	bool FClassicPlayer::IsInTalk() const
	{
		constexpr uint8 First = 0xA4, FirstOfScenes = 0xF0, LastOfScenes = 0xF5;
		constexpr uint32 Which = 0xCCF, Count = 12;
		const uint32 Off = static_cast<uint32>(State()) - First;
		return (First <= State() && Off < Count && (Which >> Off & 1) != 0) || (FirstOfScenes <= State() && State() <= LastOfScenes);
	}

	void FClassicPlayer::Listen()
	{
		Asked = 0;
		const auto Hears = [this](bool bIt, EAsk Which) { if (bIt) { Asked |= Which; } };
		Hears(Pad.Held(EClassicButton::Down), AskDown);
		Hears(Pad.Held(EClassicButton::Right), AskRight);
		Hears(Pad.Held(EClassicButton::Left), AskLeft);
		Hears(Pad.Held(EClassicButton::Up), AskUp);
		// Who shoots has no guard; held down, the strike draws her bow, and she asks for that herself.
		const bool bHolds = !HasShots() && Pad.Held(GuardsBy());
		if (SharesStrike())
		{
			Hears(bHolds && (!IsQuick() || OnGround()), AskStrike);
			StrikeHeld = bHolds ? std::min(StrikeHeld + 1, MostHeld) : 0;
		}
		Hears(1 <= StrikeHaste(), AskStrike);
		Hears(bHolds, AskStrikeHeld);
		Hears(Pad.Pressed(EClassicButton::Jump), AskJump);
		Hears(Pad.Held(EClassicButton::Stone), AskStone);

		constexpr int32 MoreByPress = 13, MostStruggle = 100, GivesUpAfter = 20;
		const bool bPressed = Pad.Pressed(EClassicButton::Strike);
		Struggling = bPressed ? std::min(Struggling + MoreByPress, MostStruggle) : Struggling - 1;
		SinceStruggle = bPressed ? 0 : SinceStruggle + 1;
		if (Struggling < 1 || GivesUpAfter <= SinceStruggle)
		{
			Struggling = 0;
			SinceStruggle = GivesUpAfter;
		}
	}

	void FClassicPlayer::ForgetStrikes()
	{
		Pad.ForgetPresses(EClassicButton::Strike);
		Pad.ForgetPresses(GuardsBy());
	}

	void FClassicPlayer::ForgetAsked()
	{
		ForgetStrikes();
		Asked &= static_cast<uint16>(~(AskStrike | AskStrikeHeld));
	}

	void FClassicPlayer::Do()
	{
		Rises();
		WillDo();
		if (IsFrog()) { DoesAsFrog(); }
		else { Does(); }
		HasDone();
		// Unseen, nothing meets her, and she is drawn as one dark shape; once the charm is gone she comes to light again.
		constexpr int32 SeenAgainIn = 30;
		const bool bWasUnseen = std::exchange(bUnseen, IsUnder(ClassicCharm::Unseen));
		uint32& Drawing = Picture.Sprite.Flags;
		Drawing = bUnseen ? Drawing | SpriteFlags::ForceGroup : Drawing & ~SpriteFlags::ForceGroup;
		if (bUnseen) { Stance.bUntouched = Stance.bUnhurt = Stance.bPassesThrough = true; }
		else if (bWasUnseen) { SetTint(Seen, SeenAgainIn); }
		if (!IsFirstRound() || World.HoldsOthers()) { return; }
		Warn();
		if (Spared != 0) { --Spared; }
		if (Ailment(EClassicAilment::Freeze) != 0) { return; }
		TakesCoins();
		if (!FClassicCharacter::IsDead())
		{
			if (!IsBerserk()) { Recover(); }
			Weathers();
		}
	}

	void FClassicPlayer::Weathers()
	{
		constexpr uint32 Often = 120, Bared = 30;
		if ((World.Fight != nullptr && !World.Fight->GroundWears()) || IsUnder(ClassicCharm::Unseen))
		{
			Spared = SparedFor;
			return;
		}
		if (Spared != 0) { return; }
		// A hundredth of her life now and then, never the last of it: the more often under the draught that keeps off the other.
		if (World.Area == ClassicArea::Volcano && !IsUnder(ClassicCharm::Cools) && !IsUnder(ClassicWorn::WardsFire)
			&& World.Frame % (IsUnder(ClassicCharm::Warms) ? Bared : Often) == 0)
		{
			Wither();
		}
		if (World.Area == ClassicArea::Snow && !IsUnder(ClassicCharm::Warms) && !IsUnder(ClassicWorn::WardsIce)
			&& World.Frame % (IsUnder(ClassicCharm::Cools) ? Bared : Often) == 0)
		{
			Wither();
		}
	}

	FClassicItem* FClassicPlayer::AtHerFeet() const
	{
		FClassicItem* Nearest = nullptr;
		float Least = Boundless;
		const float At = World.Around(BeforeHer * Side + Place[0]);
		for (const auto& Actor : World.Listed())
		{
			FClassicItem* Item = Actor->AsItem();
			if (Item == nullptr || Item->bGone || Item->bHidden || !Item->MayBeTaken()) { continue; }
			const float Across = At - World.Around(Item->Place[0]), Down = Place[1] - Item->Place[1];
			if (!(Across * Across < std::min(Least, AtFeetAcross)) || !(Down * Down < AtFeetDown)) { continue; }
			Least = Across * Across;
			Nearest = Item;
		}
		return Nearest;
	}

	FClassicPlayer::ETaken FClassicPlayer::Take(FClassicItem& Item)
	{
		const FClassicCarried& What = Item.What();
		if (What.How() == EClassicUse::Read || What.Item == ClassicItem::Map)
		{
			// What is read is not carried: she reads it there, on her feet.
			if (IsOffGround()) { return ETaken::Later; }
			Reading = &Item;
			Item.HeldBy(this);
			SetState(ClassicDoes::Reads);
			return ETaken::Taken;
		}
		if (FindClassicItem(What.Item)->Kind == ClassicItemKind::Coin)
		{
			if (World.Played != this || !Purse.Put(What.Number)) { return ETaken::Taken; }
			const bool bMoney = What.Number == FClassicPurse::Ones || What.Number == FClassicPurse::Tens;
			const ERewardRate Rate = World.Mends.Rewards.Of(bMoney ? EReward::Money : EReward::Coins);
			for (int32 Times = CoinsTaken.Of(1, Rate); 1 < Times && Purse.Put(What.Number); --Times) {}
			Sounds(SoundOfCoin);
		}
		else
		{
			FClassicCarried Taken = What;
			Taken.bAloft = !Item.bStands;
			if (!Bags.Put(Taken)) { return ETaken::NoRoom; }
		}
		Item.bGone = true;
		return ETaken::Taken;
	}

	void FClassicPlayer::TakesUp()
	{
		FClassicItem* Item = AtHerFeet();
		if (Item == nullptr) { return; }
		const ETaken Taken = Take(*Item);
		if (Taken == ETaken::NoRoom)
		{
			if (World.Fight != nullptr) { World.Fight->Said(SaysNoRoom); }
		}
		else if (Taken == ETaken::Taken)
		{
			if (World.Lessons != nullptr) { World.Lessons->Took(*Item); }
			if (World.Sounds != nullptr) { World.Sounds->Play(SoundOfTaking); }
		}
	}

	void FClassicPlayer::PassLesson(int32 Number) const
	{
		if (World.Lessons != nullptr) { World.Lessons->Pass(Number); }
	}

	void FClassicPlayer::TakesCoins()
	{
		if (State() == InScene) { return; }
		FClassicItem* Item = AtHerFeet();
		if (Item != nullptr && FindClassicItem(Item->What().Item)->Kind == ClassicItemKind::Coin) { Take(*Item); }
	}

	void FClassicPlayer::Frozen()
	{
		Rises();
		Play(Moves().Frozen);
		TumblesAbout();
		if (IsFirstRound()) { Warn(); }
	}

	void FClassicPlayer::Rises()
	{
		// Before she has come to any ground she counts as on it.
		if (std::exchange(bComesNew, false)) { bStands = true; }
		if (!IsFirstRound() || CalmLeft < 1 || World.HoldsOthers()) { return; }
		bBlinks = CalmUntil <= --CalmLeft;
		if (bBlinks) { Calm = CalmLeft; }
	}

	void FClassicPlayer::Warn() const
	{
		const float Left = static_cast<float>(Life()), Whole = static_cast<float>(MostLife());
		if (0.0f < Left && Left <= Whole * Little) { Heard(SoundOfLife, Left <= Whole * VeryLittle ? 60 : 120); }
		WarnOfPow();
	}

	void FClassicPlayer::WarnOfPow() const
	{
		if (bSpent || PowLeft <= MostPow * Little) { Heard(SoundOfPow, bSpent || PowLeft <= MostPow * VeryLittle ? 30 : 60); }
	}

	void FClassicPlayer::Heard(int32 Number, uint32 Every) const
	{
		if (World.Sounds != nullptr && World.Frame % Every == 0) { World.Sounds->Play(Number); }
	}

	bool FClassicPlayer::AnyPressed() const { return Pad.AnyPressed(); }

	void FClassicPlayer::AilmentBegins(EClassicAilment Which)
	{
		if (Which == EClassicAilment::Paralysis && this == World.Played) { PowLeft = 0.0f; }
		if (Which == EClassicAilment::Frog) { BecomesFrog(); }
	}

	void FClassicPlayer::AilmentEnds(EClassicAilment Which)
	{
		if (Which == EClassicAilment::Frog) { IsHerselfAgain(); }
	}

	void FClassicPlayer::Struck(FClassicCharacter* By)
	{
		const FClassicSkill* With = By != nullptr ? By->Skill() : nullptr;
		const bool bStrikesTheCalm = With != nullptr && (With->More & FClassicSkill::StrikesTheCalm) != 0;
		if (bStrikesTheCalm) { Calm = 0; }
		else if (Stance.bUntouched || Stance.bUnhurt) { return; }
		if (!bGuards) { Regain(PowStruck); }
		if (World.Played == this && World.Fight != nullptr) { World.Fight->WasStruck(); }
		// Orbs about her take a blow for her, but one that strikes the calm too.
		if (FClassicCharm* Orbs = By != nullptr && !bStrikesTheCalm ? CharmOf(ClassicCharm::Orbs) : nullptr)
		{
			static_cast<FClassicOrbs*>(Orbs)->TakeBlow(*By);
			if (With != nullptr) { Calm = With->Calm; }
		}
		else
		{
			// Held fast, she is hurt where she is held.
			Hurt(By, OnGround() && State() != ClassicDoes::IsHeld ? ClassicDoes::Staggers : NoState, ClassicDoes::Thrown);
			if (0 < Ailment(EClassicAilment::Dizzy) && !OnGround()) { SetState(ClassicDoes::Thrown); }
		}
		if (State() == ClassicDoes::Staggers || State() == ClassicDoes::Thrown) { LosesIt(By); }
		if (IsDead()) { World.SlowDown(); }
	}

	void FClassicPlayer::HasMet(FClassicCharacter& Whom)
	{
		if (World.Played == this && World.Fight != nullptr && Whom.IsFoes() && !Whom.IsChest()) { World.Fight->Met(Whom); }
	}

	void FClassicPlayer::IsLetGo(float Towards)
	{
		Face(Towards);
		SetAcross(0.0f);
		SetDown(0.0f);
		SetState(ClassicDoes::Thrown);
	}

	void FClassicPlayer::Does()
	{
		switch (State())
		{
			case ClassicDoes::Stands: SetState(0 < Ailment(EClassicAilment::Dizzy) ? ClassicDoes::Reels : ClassicDoes::ComesTo); break;
			case ClassicDoes::Falls: FallsDown(); break;
			case ClassicDoes::Lands: LandsAgain(); break;
			case ClassicDoes::OpensBag: OpensBag(); break;
			case ClassicDoes::Pays: OpensBag(FClassicItemRing::EMode::Pays); break;
			case ClassicDoes::Sells: OpensBag(FClassicItemRing::EMode::Sells); break;
			case InScene: Stop(); break;
			case ClassicDoes::AtSeller:
				Play(Moves().Stands);
				SetAcross(0.0f);
				(void)Fall(Gravity, MostFall);
				break;
			case ClassicDoes::Eats: Eats(); break;
			case ClassicDoes::Drinks: Drinks(); break;
			case ClassicDoes::Pours: Pours(); break;
			case ClassicDoes::Throws: Throws(); break;
			case ClassicDoes::PutsDown: PutsDown(); break;
			case ClassicDoes::Plants: Plants(); break;
			case ClassicDoes::PutsOn: PutsOn(); break;
			case ClassicDoes::Reads: Reads(); break;
			case ClassicDoes::TakesBag: TakesBag(); break;
			case ClassicDoes::SortsBags: SortsBags(); break;
			case ClassicDoes::Dines: Dines(); break;
			case ClassicDoes::DrawsIn: DrawsPhozonsIn(); break;
			case ClassicDoes::ChoosesSpell: ChoosesSpell(); break;
			case ClassicDoes::Casts: Casts(); break;
			case ClassicDoes::Rests: Rests(); break;
			case ClassicDoes::ComesTo: ComesToHerself(); break;
			case ClassicDoes::ComesIn: IsPutDown(); break;
			case ClassicDoes::Reels: IsDizzy(); break;
			case ClassicDoes::LiesDead: LiesDead(); break;
			case ClassicDoes::Staggers: Staggers(); break;
			case ClassicDoes::Thrown: IsThrown(); break;
			case ClassicDoes::IsHeld: IsHeldFast(); break;
			case ClassicDoes::Speaks: ComesToTalk(); break;
			case ClassicDoes::TalkStart:
			case ClassicDoes::TalkEnd: TalksInMood(State() == ClassicDoes::TalkStart); break;
			case ClassicDoes::TurnsToGoal: TurnsToTalksGoal(); break;
			case ClassicDoes::TalkIsOver: EndsTalk(); break;
			default: break;
		}
	}

	void FClassicPlayer::Spend(float Amount, bool bWhole)
	{
		if (bSpent) { return; }
		PowLeft = bWhole || Flags.Word(LastingPow) == 0 ? PowLeft - Amount : Amount * -LastingShare + PowLeft;
		if (PowLeft <= 0.0f)
		{
			bSpent = true;
			PowLeft = 0.0f;
		}
	}

	void FClassicPlayer::Regain(float Amount)
	{
		if (Flags.Word(LastingPow) != 0 && !IsBerserk()) { Amount += Amount; }
		Amount += PowLeft;
		if (MostPow <= Amount) { bSpent = false; }
		PowLeft = std::min(Amount, MostPow);
	}

	void FClassicPlayerKept::Exchange(FSaveArchive& Archive)
	{
		for (int32* Number : {&Life, &LifeLevel, &StrengthLevel, &Experience, &LifeExperience, &Stock, &Fed}) { Archive.Within(*Number, 0, MostLearnt); }
		for (FAils& Ail : Ailments)
		{
			Archive.Value(Ail.Degree);
			Archive.Value(Ail.Left);
		}
		Bags.Exchange(Archive);
		Purse.Exchange(Archive);
	}

	FClassicPlayerKept FClassicPlayer::Keep() const
	{
		FClassicPlayerKept Kept{Life(), LifeLevel(), StrengthLevel(), Learnt, LifeLearnt, Stored, Fed, {}, Bags, Purse};
		for (std::size_t Index = 0; Index < Kept.Ailments.size(); ++Index)
		{
			const auto Which = static_cast<EClassicAilment>(Index);
			Kept.Ailments[Index] = {static_cast<uint8>(Ailment(Which)), LeftOf(Which)};
		}
		return Kept;
	}

	void FClassicPlayer::PutBack(const FClassicPlayerKept& Kept)
	{
		constexpr float Least = 0.3f;
		Fed = Kept.Fed;
		SetLevels(Kept.LifeLevel, Kept.StrengthLevel);
		Learnt = Kept.Experience;
		LifeLearnt = Kept.LifeExperience;
		Stored = Kept.Stock;
		Bags = Kept.Bags;
		Purse = Kept.Purse;
		LifeLeft = std::min(Kept.Life, MostLife());
		for (std::size_t Index = 0; Index < Kept.Ailments.size(); ++Index)
		{
			const FClassicPlayerKept::FAils& Ail = Kept.Ailments[Index];
			if (Ail.Degree == 0) { continue; }
			const auto Which = static_cast<EClassicAilment>(Index);
			SetAilment(Which, Ail.Degree);
			SetLeftOf(Which, Ail.Left);
		}
		LifeLeft = std::max(LifeLeft, TruncateToInt32(static_cast<float>(MostLife()) * Least));
		// What she wears she puts on again, as from the area's beginning.
		if (FClassicCarried* Thing = Bags.Worn())
		{
			Thing->bWorn = false;
			Wear(*Thing, {});
		}
	}

	const FClassicPlayed* FindClassicPlayed(int32 Book)
	{
		static const std::array Played{ClassicGwendolynPlayed(), ClassicCorneliusPlayed(), ClassicMercedesPlayed(), ClassicOswaldPlayed(), ClassicVelvetPlayed()};
		const bool bKnown = 0 <= Book && Book < static_cast<int32>(Played.size()) && Played[static_cast<std::size_t>(Book)].Make != nullptr;
		return bKnown ? &Played[static_cast<std::size_t>(Book)] : nullptr;
	}

	const FClassicPlayed* FindClassicPlayed(std::string_view Body)
	{
		static const std::array<std::pair<std::string_view, FClassicPlayed>, 3> Bodies{{{"gwendlyn_d", ClassicGwendolynDressPlayed()},
			{"cornelius_noarms_player", ClassicCorneliusUnarmedPlayed()}, {"velbet_noarms_player", ClassicVelvetUnarmedPlayed()}}};
		const auto Found = std::ranges::find_if(Bodies, [Body](const auto& Each) { return HasClassicName(Each.first, Body); });
		return Found != Bodies.end() ? &Found->second : nullptr;
	}

	int32 FClassicPlayer::MostStock() const
	{
		const int32 More = Flags.Word(ClassicWord::Difficulty) == 0 ? HoldsMoreWhenEasy : 0;
		return std::min(StrengthLevel() / LevelsToHundred * Hundred + Hundred + More, HoldsAtMost);
	}

	void FClassicPlayer::TakePhozon(const FPoint& At)
	{
		World.Glint(At);
		Regain(PowOfPhozon);
		HasTakenPhozon();

		const float Share = Flags.Word(ClassicWord::Difficulty) == 0 ? StoredMoreWhenEasy : 1.0f;
		const int32 Hundreds = Stored / Hundred;
		Stored += StockTaken.Of(TruncateToInt32(static_cast<float>(StoredOfPhozon[static_cast<std::size_t>(Hundreds)]) * Share),
			World.Mends.Rewards.Of(EReward::Phozons));
		if (World.Played == this && Hundreds < Stored / Hundred && World.Fight != nullptr) { World.Fight->Said(SaysHundredMore); }
		Stored = std::min(Stored, MostStock());
		if (World.Played != this) { return; }
		if (World.Trophies != nullptr) { World.Trophies->TakePhozon(); }
		int32 Experience = LearntOfPhozon * World.Richness;
		if (IsUnder(ClassicWorn::Phozons)) { Experience += std::max(1, TruncateToInt32(static_cast<float>(Experience) * 0.1f)); }
		Learn(ELearns::Strength, Experience);
	}

	int32 FClassicPlayer::ExperienceOf(int32 Level, int32 Learnt) { return Level == LastLevel ? ClassicGrowthData::ExperienceToReach[LastLevel] : Learnt; }

	float FClassicPlayer::ShareOfLevel(bool bOfLife) const
	{
		const int32 Level = bOfLife ? LifeLevel() : StrengthLevel();
		if (Level == LastLevel) { return 1.0f; }
		const int32 From = ClassicGrowthData::ExperienceToReach[Level], To = ClassicGrowthData::ExperienceToReach[Level + 1];
		return std::clamp(static_cast<float>((bOfLife ? LifeLearnt : Learnt) - From) / static_cast<float>(To - From), 0.0f, 1.0f);
	}

	std::optional<int32> FClassicPlayer::LeftToLearn(bool bOfLife) const
	{
		const int32 Level = bOfLife ? LifeLevel() : StrengthLevel();
		if (Level == LastLevel) { return std::nullopt; }
		return ClassicGrowthData::ExperienceToReach[Level + 1] - (bOfLife ? LifeLearnt : Learnt);
	}

	void FClassicPlayer::Learn(ELearns What, int32 Amount)
	{
		const bool bLife = What == ELearns::Life;
		const auto Level = [this, bLife] { return bLife ? LifeLevel() : StrengthLevel(); };
		int32& Known = bLife ? LifeLearnt : Learnt;
		if (bLife && IsUnder(ClassicCharm::FeedsMore)) { Amount = TruncateToInt32(static_cast<float>(Amount) * 1.3f - 0.5f); }
		Amount = (bLife ? LifeGained : StrengthGained).Of(Amount, World.Mends.Rewards.Of(bLife ? EReward::MostHitPoints : EReward::Experience));
		if (Level() == LastLevel) { return; }
		if (MostLearnt - Known <= Amount)
		{
			Known = MostLearnt;
			return;
		}
		Known += Amount;
		while (Level() < LastLevel && ClassicGrowthData::ExperienceToReach[Level() + 1] <= Known)
		{
			const int32 Looks = StoneLooks(StrengthLevel());
			SetLevels(LifeLevel() + (bLife ? 1 : 0), StrengthLevel() + (bLife ? 0 : 1));
			if (bLife) { LifeLeft = MostLife(); }
			PassLesson(bLife ? ClassicLesson::LifeGrows : ClassicLesson::StrengthGrows);
			if (World.Fight == nullptr) { continue; }
			if (StoneLooks(StrengthLevel()) != Looks) { World.Fight->Said(SaysStoneChanged); }
			World.Fight->Grew(*this, bLife);
		}
	}

	void FClassicPlayer::Recover()
	{
		if (!std::exchange(bRests, false)) { RestsIn = PowWaits; }
		else if (0 < RestsIn) { --RestsIn; }
		else
		{
			if (bSpent && Steps() % FHeartBeat::Every == 0 && World.Fight != nullptr) { World.Fight->HeartBeats(); }
			Regain((IsUnder(ClassicWorn::PowBack) ? 2.0f : 1.0f) * (bSpent ? PowBackSpent : PowBack));
		}
	}

	float FClassicPlayer::Gain(int32 Of) const
	{
		constexpr float Quicker = 1.25f, Most = 2.5f, Least = 0.5f;
		const float Gains = Pace().Gains[Of < 1 ? 0 : 1];
		if (!IsUnder(ClassicWorn::Quicker)) { return Gains; }
		const float Worn = std::min(Most, Gains * Quicker);
		return Worn < Least ? Least : Worn;
	}

	float FClassicPlayer::MostSpeed(int32 Of) const
	{
		constexpr float Quicker = 1.1f, Most = 13.0f;
		const float Fastest = Pace().Most[Of < 1 ? 0 : 1];
		return IsUnder(ClassicWorn::Quicker) ? std::min(Fastest * Quicker, Most) : Fastest;
	}

	bool FClassicPlayer::Walks(float AtLeast)
	{
		if (!Asks(AskLeft | AskRight)) { return false; }
		const float Way = Asks(AskLeft) ? -1.0f : 1.0f;
		if (Speed[0] * Way < AtLeast) { Speed[0] = AtLeast * Way; }
		const float Most = MostSpeed(Gait);
		Speed[0] = std::clamp(Gain(Gait) * Way + Speed[0], -Most, Most);
		return true;
	}

	FClassicPlayer::ETurn FClassicPlayer::TurnsTo(uint8 Barred)
	{
		if (0 < Ailment(EClassicAilment::Freeze) || 0 < Ailment(EClassicAilment::Dizzy)) { return ETurn::None; }
		if (bSpent || AnimationSteps() < HoldsNow()) { return ETurn::None; }
		const bool bHeldBack = World.Lessons != nullptr && World.Lessons->IsHeldBack(ClassicHeld::DrawsIn);
		if ((Barred & BarStone) == 0 && !IsBerserk() && !bHeldBack && Asks(AskStone)) { return ETurn::DrawsIn; }
		if ((Barred & BarBag) == 0 && AsksBag()) { return ETurn::OpensBag; }
		if ((Barred & BarBoard) == 0 && AsksBoard()) { return ETurn::SortsBags; }
		if ((Barred & BarRing) == 0 && AsksRing()) { return ETurn::ChoosesSpell; }
		if ((Barred & BarLeap) == 0 && Asks(AskJump) && OnGround()) { return ETurn::Leaps; }
		if ((Barred & BarStrike) == 0 && OnGround() && AsksToStrike()) { return ETurn::Strikes; }
		if ((Barred & BarCrouch) == 0 && Asks(AskDown) && OnGround()) { return ETurn::Crouches; }
		return (Barred & BarWalk) == 0 && Walks(Pace().Least) ? ETurn::Walks : ETurn::None;
	}

	bool FClassicPlayer::TurnTo(ETurn To)
	{
		switch (To)
		{
			case ETurn::Walks: SetState(ClassicDoes::Stands); break;
			case ETurn::Leaps: SetState(ClassicDoes::Leaps); break;
			case ETurn::Strikes: BeginsStrike(); break;
			case ETurn::Crouches: SetState(ClassicDoes::Crouches); break;
			case ETurn::DrawsIn: SetState(ClassicDoes::DrawsIn); break;
			case ETurn::OpensBag: SetState(ClassicDoes::OpensBag); break;
			case ETurn::SortsBags: SetState(ClassicDoes::SortsBags); break;
			case ETurn::ChoosesSpell: SetState(ClassicDoes::ChoosesSpell); break;
			default: return false;
		}
		return true;
	}

	void FClassicPlayer::FallsDown()
	{
		if (Begins()) { SetDown(0.0f); }
		if (Asks(AskLeft | AskRight)) { Face(Asks(AskRight) ? 1.0f : -1.0f); }
		if (!OnGround()) { Play(Moves().Falls); }
		if (Fall(Pace().Gravity, Pace().MostFall)) { SetState(ClassicDoes::Lands); }
	}

	void FClassicPlayer::LandsAgain()
	{
		enum : uint8 { Comes, Stands, Low };
		if (Beat() == Comes)
		{
			if (BeatBegins())
			{
				Pad.Ignore(EClassicButton::Jump);
				ForgetAsked();
				Struggling = SinceStruggle = 0;
				HasLanded();
			}
			EnterBeat(!bSpent && Asks(AskDown) ? Low : Stands);
		}
		Fall(Gravity, MostFall);
		if (Beat() == Stands)
		{
			Play(Moves().Lands);
			if (AnimationOver())
			{
				SetAcross(0.0f);
				SetState(ClassicDoes::Stands);
			}
			else if (!TurnTo(TurnsTo(BarCrouch))) { Slow(1.0f); }
		}
		else if (Beat() == Low)
		{
			Play(Moves().LandsLow);
			if (AnimationOver())
			{
				SetAcross(0.0f);
				TakesUp();
				SetState(ClassicDoes::Crouches);
				Enter(1);
				Again();
				return;
			}
			const float Slowing = LandedSlowing[AsksAhead() ? 1 : 0];
			if (LandedMost <= std::fabs(Speed[0])) { SetAcross(LandedMost); }
			if (!TurnTo(TurnsTo(BarWalk | BarCrouch))) { Slow(Slowing); }
		}
	}

	void FClassicPlayer::DrawsPhozonsIn()
	{
		enum : uint8 { Raises, Draws, Lowers };
		const auto [Raising, Drawing, Lowering] = Moves().DrawsIn;
		Rest();
		Slow(1.0f);
		Fall(Gravity, MostFall);
		if (Part() == Raises)
		{
			Play(Raising);
			if (AnimationOver()) { Next(); }
			if (!Asks(AskStone))
			{
				SetState(ClassicDoes::Stands);
				return;
			}
		}
		if (Part() == Draws)
		{
			Play(Drawing);
			bDrawsPhozons = true;
			if (!Asks(AskStone)) { Next(); }
		}
		if (Part() == Lowers)
		{
			Play(Lowering);
			if (OverOrTurns()) { SetState(ClassicDoes::Stands); }
		}
	}

	void FClassicPlayer::ComesToHerself()
	{
		Rest();
		Fall(Gravity, MostFall);
		Slow(1.0f);
		if (IsFrog()) { return SetState(ClassicDoes::Stands); }
		if (Part() == 0)
		{
			Play(Moves().Spent[0]);
			if (Asks(AskStone)) { SetState(ClassicDoes::DrawsIn); }
			if (AsksBag()) { SetState(ClassicDoes::OpensBag); }
			if (AsksForBoard()) { SetState(ClassicDoes::SortsBags); }
			if (AsksRing()) { SetState(ClassicDoes::ChoosesSpell); }
			if (Pad.AnyPressed()) { Regain(PowPressed); }
			if (!bSpent) { Next(); }
		}
		if (Part() != 1) { return; }
		Play(Moves().Spent[1]);
		if (AnimationOver()) { SetState(ClassicDoes::Stands); }
	}

	void FClassicPlayer::IsPutDown()
	{
		if (World.Area != ClassicArea::Groundless)
		{
			const std::optional<float> Height = World.Floors.At(World.Within(Place[0]));
			if (!Height) { return; }
			Place[1] = *Height;
			bStands = true;
		}
		SetState(ClassicDoes::Stands);
	}

	bool FClassicPlayer::WalksOut()
	{
		return OnGround() && !Asks(AskDown) && HoldsNow() <= AnimationSteps() && Walks(-Boundless);
	}

	void FClassicPlayer::IsDizzy()
	{
		Slow(1.0f);
		Fall(Gravity, MostFall);
		if (Part() == 0)
		{
			Play(Moves().Spent[0]);
			if (Ailment(EClassicAilment::Dizzy) == 0) { Next(); }
		}
		if (Part() != 1) { return; }
		Play(Moves().Spent[1]);
		if (AnimationOver()) { SetState(ClassicDoes::Stands); }
	}

	void FClassicPlayer::LiesDead()
	{
		if (Begins()) { bFallen = false; }
		Slow(1.0f);
		Fall(Gravity, MostFall);
		if (DeadFor < Steps()) { bFallen = true; }
	}

	void FClassicPlayer::Staggers()
	{
		if (Begins())
		{
			Restart(Moves().Staggers);
			ThrowByBlow(1.0f, 1.0f, true, true);
		}
		else { Slow(StaggerSlows); }
		Fall(Gravity, MostFall);
		if (AnimationOver() || WalksOut()) { SetState(ClassicDoes::Stands); }
	}

	void FClassicPlayer::IsKeptStill()
	{
		bKeptStill = true;
		if (State() != ClassicDoes::IsHeld) { SetState(ClassicDoes::IsHeld); }
	}

	void FClassicPlayer::IsHeldFast()
	{
		Play(Moves().Frozen);
		if (!std::exchange(bKeptStill, false))
		{
			SetState(ClassicDoes::Thrown);
			return;
		}
		Stop();
		// Whatever holds her does so off the ground.
		Stance.bHarmless = Stance.bPassesThrough = bFloats = true;
	}

	void FClassicPlayer::IsThrown()
	{
		enum : uint8 { Flies, Falls, Lands, Lies, Rises };
		const std::array<int16, 5>& Shows = Moves().Thrown;
		Rest();
		Stance.bUntouched = Stance.bUnhurt = Stance.bFirm = true;
		if (Asks(AskStrike)) { Unrest += UnrestPressed; }
		Fall(Gravity, MostFall);
		if (Part() == Flies)
		{
			if (Begins())
			{
				Restart(Shows[Flies]);
				ThrowByBlow(1.0f, 1.0f, false, true);
			}
			Play(Shows[Flies]);
			if (AnimationOver()) { Next(); }
		}
		if (Part() == Falls)
		{
			Play(Shows[Falls]);
			if (OnGround()) { Next(); }
		}
		if (Part() == Lands)
		{
			Slow(ThrownSlows);
			Play(Shows[Lands]);
			if (AnimationOver()) { Next(); }
		}
		if (Part() == Lies)
		{
			Slow(ThrownSlows);
			Play(Shows[Lies]);
			if (Steps() < LiesFor) { return; }
			if (FClassicCharacter::IsDead()) { return SetState(ClassicDoes::LiesDead); }
			Next();
		}
		if (Part() != Rises) { return; }
		Play(Shows[Rises]);
		const bool bDizzy = 0 < Ailment(EClassicAilment::Dizzy);
		if (!AnimationOver() && (bDizzy || !WalksOut())) { return; }
		if (!bDizzy) { CalmLeft = CalmRisen; }
		SetState(ClassicDoes::Stands);
	}

	void FClassicPlayer::FollowFoe(bool bAloft)
	{
		const FClassicCharacter* Nearest = nullptr;
		int32 Least = NearestFrom;
		for (const auto& Actor : World.Listed())
		{
			const FClassicCharacter* Foe = Actor->AsCharacter();
			if (Foe == nullptr || !Foe->IsFoes() || !Foe->CanBeAimedAt() || Foe->IsOffGround() != bAloft) { continue; }
			const float Off = std::fabs(Foe->Place[0] - Place[0]);
			if (!(Off < StrikesAt) || !(0.0f <= Side ? Place[0] < Foe->Place[0] : Foe->Place[0] < Place[0])) { continue; }
			if (Least < TruncateToInt32(Off)) { continue; }
			Least = TruncateToInt32(Off);
			Nearest = Foe;
		}
		if (Nearest != nullptr) { FollowWhere(*Nearest); }
	}

	void FClassicPlayer::FollowWhere(const FClassicCharacter& Foe)
	{
		const auto Apart = [this, &Foe] { return TruncateToInt32(std::fabs(Place[0] - Foe.Place[0])); };
		if (Apart() <= ApartAnyway && Foe.LiesOverTheEnd()) { return; }
		const float Across = Foe.Place[0] - Foe.LastPlace[0], Down = Foe.Place[1] - Foe.LastPlace[1];
		const bool bAhead = Across == 0.0f || (0.0f <= Side ? 0.0f < Across : Across < 0.0f);
		Place[0] = (bAhead ? std::clamp(Across, -GoesAlong, GoesAlong) : 0.0f) + Place[0];
		Place[1] = std::clamp(Down, -GoesAlong, GoesAlong) + Place[1];
		const float Off = static_cast<float>(Apart());
		if (Off < std::fabs(Speed[0])) { SetAcross(Off); }
		if (!OnGround()) { Lift(Place[1] < Foe.Place[1] ? SinksTo : Foe.Place[1] < Place[1] ? -SinksTo : 0.0f); }
	}

	bool FClassicPlayer::IsAtHome() const { return World.Fight != nullptr && World.Fight->IsAtHome(); }

	bool FClassicPlayer::OverOrTurns() { return AnimationOver() || (IsHasty() && TurnTo(TurnsTo(0))); }

	void FClassicPlayer::TurnAside()
	{
		const ETurn To = TurnsTo(0);
		if (To != ETurn::Walks) { TurnTo(To); }
	}

	bool FClassicPlayer::Speaks()
	{
		if (World.bCovered) { return false; }
		const bool bPressed = (Word(ClassicWord::TakeSpeaks) != 0 && Pad.Pressed(EClassicButton::Take)) || Pad.Pressed(EClassicButton::Speak);
		// The sellers first, then the rest of the townsfolk; of each the nearest first.
		struct FNear
		{
			bool bTalks;
			float Off;
			FClassicTalker* Talker;
		};
		std::vector<FNear> Near;
		for (const auto& Actor : World.Listed())
		{
			FClassicCharacter* const Each = Actor->AsCharacter();
			if (FClassicTalker* const Talker = Each != nullptr ? Each->AsTalker() : nullptr)
			{
				const float Across = Place[0] - Talker->Place[0], Down = Place[1] - Talker->Place[1];
				Near.push_back({Talker->AsSeller() == nullptr, std::sqrt(Across * Across + Down * Down), Talker});
			}
		}
		std::ranges::stable_sort(Near, [](const FNear& One, const FNear& Other) { return std::tie(One.bTalks, One.Off) < std::tie(Other.bTalks, Other.Off); });
		for (const FNear& Each : Near)
		{
			if (!Each.Talker->CanBeSpokenTo(*this)) { continue; }
			bFindsTalk = true;
			if (!bPressed)
			{
				Each.Talker->ShowMark();
				return false;
			}
			Each.Talker->SetState(Each.Talker->AsSeller() != nullptr ? FClassicSeller::SpokenTo : FClassicTalker::BeginsTalk);
			HasSpoken();
			return true;
		}
		return Chats(bPressed);
	}

	bool FClassicPlayer::Chats(bool bPressed)
	{
		std::vector<std::pair<float, FClassicChatPlace*>> Near;
		for (const auto& Actor : World.Listed())
		{
			FClassicChatPlace* const At = Actor->AsChatPlace();
			if (At == nullptr || !At->IsHerePlayed()) { continue; }
			const float Across = Place[0] - At->Place[0], Down = Place[1] - At->Place[1];
			Near.emplace_back(std::sqrt(Across * Across + Down * Down), At);
		}
		std::ranges::stable_sort(Near, {}, &std::pair<float, FClassicChatPlace*>::first);
		for (const auto& [Off, At] : Near)
		{
			IClassicChat& Chat = At->Chat();
			// One that is under way counts as somebody to speak to as well, though nobody hears her.
			bFindsTalk = bFindsTalk || !World.Mends.bHintsWhereHeard || !Chat.IsPlaying();
			if (Chat.IsPlaying()) { continue; }
			const bool bHers = Chat.HasHer();
			if (!(bHers ? bPressed : bAtRest))
			{
				if (bHers) { Chat.ShowMarks(); }
				return false;
			}
			HasSpoken();
			TalkMood = Chat.HerMood();
			Chat.Begin();
			return bHers;
		}
		return false;
	}

	float FClassicPlayer::TooNearTalker() const
	{
		for (const auto& Actor : World.Listed())
		{
			FClassicCharacter* const Each = Actor->AsCharacter();
			FClassicTalker* const Talker = Each != nullptr ? Each->AsTalker() : nullptr;
			if (Talker == nullptr || Talker->State() != (Talker->AsSeller() != nullptr ? FClassicSeller::SpokenTo : FClassicTalker::BeginsTalk)) { continue; }
			const float Stops = Side * (FClassicTalker::HerBreadth + Talker->Kind().Breadth) * -TalksApart + Talker->Place[0];
			return Side <= 0.0f ? Side * (Place[0] - Stops) : -(Side * (Stops - Place[0]));
		}
		return 0.0f;
	}

	std::span<const FClassicCommand> FClassicPlayer::Commands() const { return Talk; }

	void FClassicPlayer::ComesToTalk()
	{
		enum : uint8 { Stops, ShowsMood };
		enum : uint8 { Slows, Backs, Settles };
		const std::array<FMood, 5>& Moods = Talking().Moods;
		const int16 Listens = Moods[0].Holds;
		if (World.Talks != nullptr) { World.Talks->ShowPanes(false); }
		if (Part() == Stops)
		{
			if (Beat() == Slows)
			{
				(void)BeatBegins();
				if (!Slow(Talking().Slows))
				{
					const int32 Stopping = StopsBy(Animation());
					if (0 <= Stopping) { Play(Stopping); }
					else if (AnimationOver()) { Play(Listens); }
					return;
				}
				const float Near = TooNearTalker();
				if (Near <= 0.0f) { Enter(ShowsMood); }
				else
				{
					Play(Talking().StepsBack);
					Backing = Near / static_cast<float>(Picture.Sprite.SequenceDuration(Picture.Sprite.Animation));
					EnterBeat(Backs);
				}
			}
			if (Part() == Stops && Beat() == Backs)
			{
				Push(StepsBackBy, Backing);
				if (!AnimationOver()) { return; }
				EnterBeat(Settles);
			}
			if (Part() == Stops && Beat() == Settles)
			{
				if (!Slow(Talking().Slows)) { return; }
				Enter(ShowsMood);
			}
		}
		// Her mood begins from the step after.
		if (Begins()) { return; }
		const FMood& Mood = Moods[std::min<std::size_t>(TalkMood, Moods.size() - 1)];
		if (TalkMood < Moods.size()) { Play(Mood.Begins); }
		if (!AnimationOver() && Animation() != Shown(Listens)) { return; }
		Speed[0] = 0.0f;
		if (TalkMood < Moods.size()) { Play(Mood.Holds); }
		SetState(InScene);
	}

	void FClassicPlayer::TalksInMood(bool bTalks)
	{
		const auto Is = [this](int16 Which) { return Animation() == Shown(Which); };
		const auto GoesOver = [this](int16 To) { ChangeAnimation(Shown(To), Talking().bAnew ? 0.0f : Picture.Sprite.Time); };
		for (const auto& [Holds, Talks] : Talking().TalksToo)
		{
			if (0 <= Holds && Is(bTalks ? Holds : Talks))
			{
				GoesOver(bTalks ? Talks : Holds);
				return SetState(InScene);
			}
		}
		for (const FMood& Mood : Talking().Moods)
		{
			const bool bFrom = &Mood == Talking().Moods.data() && 0 <= Talking().TalksFrom && Is(Talking().TalksFrom);
			if (!(bTalks ? bFrom || Is(Mood.Holds) || Is(Mood.HoldsAgain) : Is(Mood.Talks))) { continue; }
			GoesOver(bTalks ? Mood.Talks : Mood.HoldsAgain);
			break;
		}
		SetState(InScene);
	}

	void FClassicPlayer::TurnsToTalksGoal()
	{
		enum : uint8 { Turns, Ends, Stands };
		const int16 Turning = Talking().TurnsRound;
		if (Part() == Turns)
		{
			if (Begins() && std::fabs(Place[0] - TalksGoal) < NearGoal)
			{
				Enter(Stands);
				return;
			}
			const float Way = std::fabs(Place[0] - TalksGoal) <= 1.0f ? Side : TalksGoal < Place[0] ? -1.0f : 1.0f;
			if (!TurnsRoundTo(Way, Turning)) { return; }
			Enter(Ends);
		}
		if (Part() == Ends)
		{
			if (Begins() && Animation() != Shown(Turning)) { Enter(Stands); }
			else
			{
				if (Animation() == Shown(Turning)) { Play(Talking().TurnsOnly); }
				if (!AnimationOver()) { return; }
				Enter(Stands);
			}
		}
		Play(Moves().Stands);
		SetState(InScene);
	}

	void FClassicPlayer::EndsTalk()
	{
		const bool bFirst = Begins();
		// A talk that holds her keeps her in it, her mood held, for what comes after.
		if (bFirst && std::exchange(bTalkHolds, false)) { return TalksInMood(false); }
		if (bFirst)
		{
			const std::array<FMood, 5>& Moods = Talking().Moods;
			const auto Holding = std::ranges::find_if(Moods, [this](const FMood& Each)
			{ return Animation() == Shown(Each.Holds) || (Talking().bLeavesTalking && Animation() == Shown(Each.Talks)); });
			const bool bLeaves = Holding != Moods.end() && 0 <= Holding->Ends;
			if (bLeaves) { Play(Holding->Ends); }
			if ((bLeaves || Talking().bShowsWhole) && !AnimationOver()) { return; }
		}
		else if (!AnimationOver()) { return; }
		Play(Moves().Stands);
		if (World.Talks != nullptr) { World.Talks->ShowPanes(true); }
		SetState(ClassicDoes::Stands);
	}

	bool FClassicPlayer::TurnsRoundTo(float Way, int32 Turning)
	{
		if (Side != Way)
		{
			Face(Way);
			Restart(Turning);
			return false;
		}
		return Animation() != Shown(Turning) || AnimationOver();
	}

	void FClassicPlayer::Drive(std::span<const FDrive> Table)
	{
		const int32 Gone = Steps();
		for (const FDrive& Each : Table)
		{
			if (Gone < Each.From || (0 <= Each.To && Each.To < Gone)) { continue; }
			if (Each.Kind == EDrive::Slow) { Slow(1.0f); }
			else if (Each.Kind == EDrive::Ease || (Each.Kind == EDrive::Thrust && Gone != Each.From)) { Slow(Eased); }
			else if (Gone != Each.From)
			{
				if (0.0f < Each.Amount) { Slow(Each.Amount); }
			}
			else
			{
				const bool bAhead = Pad.Held(0.0f <= Side ? EClassicButton::Right : EClassicButton::Left);
				if (!bAhead && Each.Kind == EDrive::Thrust) { return; }
				SetAcross(0.0f);
				if (Each.Kind == EDrive::Rush) { AddForward(bAhead ? RushesOn : Rushes); }
				else { AddForward(bAhead && Each.Kind == EDrive::Slide ? SlidesAhead : Thrusts); }
			}
			return;
		}
	}

	FClassicPlayer::EBlow FClassicPlayer::Blow(const FBlow& Of)
	{
		const EBlow Comes = Strikes(Of);
		// Luck is with that blow alone, whoever it met.
		if (FClassicCharm* Lucky = Comes != EBlow::GoesOn ? CharmOf(ClassicCharm::Luck) : nullptr) { Lucky->WearsOff(); }
		return Comes;
	}

	FClassicPlayer::EBlow FClassicPlayer::Strikes(const FBlow& Of)
	{
		const int32 Gone = BeatSteps();
		const bool bWasSpent = bSpent;
		const bool bFromHere = 0 <= Of.BreaksFrom && Of.BreaksFrom <= Gone;
		const bool bBreaks = (Of.bBreaks || bFromHere) && !bWasSpent && (IsQuick() || bHasStruck);
		if (Gone < 2) { bHit = false; }
		else if (Of.bStrikesLate) { StrikeWith(*Of.Skill); }
		if (BeatBegins())
		{
			PassLesson(Of.bUpward ? ClassicLesson::StrikesUp : Of.bLow ? ClassicLesson::StrikesLow : ClassicLesson::Strikes);
			bLeapsNext = false;
			bCrouchesNext = false;
			if (AsksBack()) { SetAcross(0.0f); }
			if (!Of.bKeepsFacing)
			{
				if (Pad.Held(EClassicButton::Right)) { Face(1.0f); }
				if (Pad.Held(EClassicButton::Left)) { Face(-1.0f); }
			}
			if (0.0f < Of.Pushes && AsksAhead()) { Push(Of.Pushes, Of.Pushes); }
			Spend(Of.Skill->Pow);
			TriesLuck(*Of.Skill);
			if (!bSpent && IsUnder(ClassicCharm::Shadows)) { FClassicShadow::Follow(World, Flags, *this, Shown(Of.Animation), Of.Skill); }
			Play(Of.Animation);
			return EBlow::GoesOn;
		}

		if (Of.bFollowsFoe && !bWasSpent && AsksAhead()) { FollowFoe(false); }
		bLeapsNext = bLeapsNext || Asks(AskJump);
		bCrouchesNext = (bCrouchesNext || Pad.Held(EClassicButton::Down, CrouchHeld)) && !Pad.Released(EClassicButton::Down, CrouchLeft);
		const bool bHeldLong = (IsQuick() ? HeldLongQuick : HeldLong) <= StrikeHeld;
		if (!SharesStrike())
		{
			if (bBreaks && Pad.Held(GuardsBy())) { return EBlow::Guard; }
		}
		else if (bHeldLong)
		{
			if (IsQuick() && bBreaks && !Of.bUpward && !bSpent && Pad.Held(EClassicButton::Up)) { return EBlow::Up; }
			if (bFromHere && bBreaks) { return EBlow::Guard; }
		}
		if (bSpent) { bLeapsNext = bCrouchesNext = false; }
		for (const EClassicButton Way : {EClassicButton::Right, EClassicButton::Left, EClassicButton::Down, EClassicButton::Up})
		{
			if (Pad.Pressed(Way)) { Pad.ForgetPresses(EClassicButton::Strike); }
		}

		const bool bOver = AnimationOver();
		if (!bOver && !bFromHere && (!Of.bBreaks || !(bHit || bHitGuard) || bSpent)) { return EBlow::GoesOn; }
		if (!bSpent)
		{
			if (bLeapsNext) { return EBlow::Leap; }
			const bool bToGuard = bHeldLong && IsQuick();
			if (bCrouchesNext && (!bToGuard || GuardsFromCrouch())) { return bToGuard ? EBlow::Guard : EBlow::Crouch; }
			if (Of.bFollowed && !bWasSpent && FollowsFrom <= StrikeHaste()) { return HoldsUpward() ? EBlow::Up : EBlow::Next; }
		}
		return bOver ? EBlow::Over : EBlow::GoesOn;
	}

	FClassicPlayer::EBlow FClassicPlayer::BlowInAir(int32 Animation, const FClassicSkill& Of, int32 Follows, int32 LeavesOut)
	{
		if (bSpent) { Follows = -1; }
		StrikeWith(Of);
		if (BeatBegins())
		{
			Restart(Animation);
			if (bHangs) { LeftOut = LeavesOut; }
			if (Asks(AskLeft)) { Face(-1.0f); }
			if (Asks(AskRight)) { Face(1.0f); }
			Spend(Of.Pow);
			TriesLuck(Of);
			if (!bSpent && IsUnder(ClassicCharm::Shadows)) { FClassicShadow::Follow(World, Flags, *this, Shown(Animation), &Of); }
		}
		else { for (; 0 < LeftOut; --LeftOut) { GoOnShowing(); } }
		if (BeatSteps() < 2) { bHit = bHitGuard = false; }
		const auto IsNext = [&] { return 0 <= Follows && Follows <= StrikeHaste(); };
		if (AnimationOver())
		{
			if (IsNext()) { return EBlow::Next; }
		}
		else
		{
			if (AsksAhead()) { FollowFoe(true); }
			if (bHit || bHitGuard)
			{
				SetAcross(0.0f);
				SetDown(0.0f);
				if (Follows < 0) { bHangs = false; }
				if (IsNext())
				{
					bHangs = true;
					return EBlow::Next;
				}
			}
			const bool bHanging = bHangs && 0.0f <= Speed[1];
			Fall(bHanging ? HangGravity : Gravity, bHanging ? HangMost : MostFall);
			if (!OnGround()) { return EBlow::GoesOn; }
			ForgetStrikes();
		}
		bHangs = false;
		return EBlow::Over;
	}

	void FClassicPlayer::CrouchesAgain(uint8 From)
	{
		SetState(ClassicDoes::Crouches);
		Enter(From);
		Again();
	}

	void FClassicPlayer::CrouchesAsMost()
	{
		enum : uint8 { Lowers, Stays, Rises, RisesEarly, Strikes };
		const auto [Lowering, Low, Rising, RisingEarly, Turning] = Moves().Crouch;
		if (Part() == Lowers)
		{
			if (Steps() == Moves().TakesUpAt)
			{
				TakesUp();
				if (State() != ClassicDoes::Crouches) { return; }
			}
			Play(Lowering);
			if (AnimationOver()) { Enter(Stays); }
			if (!OnGround()) { return SetState(ClassicDoes::Falls); }
			if (!Asks(AskDown) || IsSpent())
			{
				if (RisingEarly == Rising) { return SetState(ClassicDoes::Stands); }
				Enter(RisesEarly);
			}
			else if (Asks(AskStrike)) { Enter(Strikes); }
			Slow(Pace().CrouchSlows);
		}
		if (Part() == Stays)
		{
			if (Begins()) { Play(Low); }
			if (!OnGround()) { return SetState(ClassicDoes::Falls); }
			Rest();
			if (IsSpent() || !Asks(AskDown)) { Enter(Rises); }
			else
			{
				if (TurnsRoundTo(Asks(AskRight) ? 1.0f : Asks(AskLeft) ? -1.0f : Side, Turning)) { Play(Low); }
				const ETurn To = TurnsTo(BarWalk | BarCrouch);
				if (To == ETurn::Strikes && (SharesStrike() || !Asks(AskStrikeHeld))) { Enter(Strikes); }
				else if (TurnTo(To)) { return; }
				else { Slow(Pace().CrouchSlows); }
			}
		}
		if (Part() == Rises || Part() == RisesEarly)
		{
			Play(Part() == Rises ? Rising : RisingEarly);
			if (AnimationOver()) { SetState(ClassicDoes::Stands); }
			else if (!OnGround()) { SetState(ClassicDoes::Falls); }
			else if (!TurnTo(TurnsTo(BarCrouch))) { Slow(Pace().CrouchSlows); }
			return;
		}
		if (Part() == Strikes) { SetState(ClassicDoes::StrikesLow); }
	}

	void FClassicPlayer::BeginsAirBlows()
	{
		Pad.ForgetPresses(EClassicButton::Strike);
		bHangs = false;
	}

	FClassicPlayer::EBlow FClassicPlayer::Guard(const std::array<int16, 7>& Animations)
	{
		enum : uint8 { TakesUp, Raises, Holds, IsStruck, LetsDown, Goes };
		const auto [WhileUp, Raising, Holding, Struck, LettingDown, Ahead, Back] = Animations;
		bGuards = bGuards || !IsQuick() || Pad.Held(EClassicButton::StrikeHeld);
		EBlow Comes = EBlow::GoesOn;
		bool bStrikes = false;
		if (Beat() == TakesUp)
		{
			if (BeatBegins() || AnimationOver()) { Play(WhileUp); }
			const bool bHolds = Pad.Held(EClassicButton::StrikeHeld);
			if (SharesStrike())
			{
				if (BeatSteps() < TapWithin && !Pad.Held(EClassicButton::StrikeHeld, HeldLong)) { bStrikes = !bHolds; }
				else { EnterBeat(Raises); }
			}
			else if (bHolds) { EnterBeat(Raises); }
			else if (!bSpent && Pad.Held(EClassicButton::Strike)) { bStrikes = true; }
			else
			{
				ForgetAsked();
				Comes = EBlow::Over;
			}
		}
		if (Beat() == Raises)
		{
			Play(Raising);
			if (AnimationOver())
			{
				EnterBeat(Holds);
				PassLesson(ClassicLesson::Guards);
			}
			bStrikes = SharesStrike() && !Asks(AskStrike);
		}
		if (bStrikes)
		{
			if (HoldsUpward()) { return EBlow::Up; }
			Comes = EBlow::Next;
		}

		const bool bLetsGo = !Asks(AskStrikeHeld);
		if (Beat() == Holds)
		{
			Play(Holding);
			Spend(GuardTakes);
			if (bLetsGo || bSpent) { EnterBeat(LetsDown); }
			if (Asks(AskStone)) { EnterBeat(LetsDown); }
			if (Asks(AskLeft | AskRight)) { EnterBeat(Goes); }
		}
		if (Beat() == IsStruck)
		{
			if (BeatBegins())
			{
				Play(Struck);
				ThrowByBlow(GuardThrows, GuardThrows, true, true);
				Stance.bUntouched = true;
			}
			if (AnimationOver())
			{
				EnterBeat(Holds);
				Again();
			}
		}
		else if (bMetNow)
		{
			EnterBeat(IsStruck);
			Again();
		}
		else if (Beat() == LetsDown)
		{
			Play(LettingDown);
			if (AnimationOver())
			{
				if (IsQuick())
				{
					Pad.ForgetPresses(EClassicButton::Strike);
					Asked &= static_cast<uint16>(~AskStrike);
				}
				Comes = EBlow::Over;
			}
		}
		if (Beat() == Goes)
		{
			Spend(GuardTakes);
			if (Asks(AskLeft | AskRight))
			{
				const bool bAhead = Asks(AskRight) == (0.0f < Side);
				Play(bAhead ? Ahead : Back);
				Push(bAhead ? 1.0f : -1.0f, 1.0f);
			}
			else { EnterBeat(Holds); }
			if (bLetsGo || bSpent) { EnterBeat(LetsDown); }
		}
		Fall(Gravity, MostFall);
		Slow(0.5f);
		return Comes;
	}
}
