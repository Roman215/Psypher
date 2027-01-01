#include "Simulation/Classic/ClassicWorld.h"

#include "Simulation/Classic/ClassicCharacter.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr int32 MostRounds = 101;
		/** The layers from this one on are the interface's: what is there has no place in the area. */
		constexpr uint8 InterfaceLayers = 0x2D;
		constexpr FClassicArtFiles EffectArt{"EFFECT.MBS", "EFFECT.FTX"};
		/** The most effects at once for a blow to have one, and how far over the ground's layer it lies. */
		constexpr std::size_t MostMarks = 30;
		constexpr uint8 MarkLayer = 5;

		/** Brought back to the end it has gone past (its sides, only where places do not go round), and stopped there; at the left one it is known to
		 * have been, unless it floats. */
		void KeepWithin(FClassicActor& Actor, const std::array<float, 4>& Bounds, bool bGoesRound)
		{
			for (std::size_t Axis = bGoesRound ? 1 : 0; Axis < 2; ++Axis)
			{
				const float Kept = std::min(std::max(Actor.Place[Axis], Bounds[Axis]), Bounds[Axis + 2]);
				const bool bAtLeft = Axis == 0 && Kept == Bounds[0] && !Actor.bFloats;
				if (Kept == Actor.Place[Axis] && !bAtLeft) { continue; }
				Actor.Place[Axis] = Kept;
				Actor.Speed[Axis] = 0.0f;
				Actor.bAtEnd = Actor.bAtEnd || bAtLeft;
			}
		}

		/** In five bunches about the middle, each ray so much beside its bunch by chance. */
		void SpreadRays(std::span<float> Rays, FLibraryRand& Random)
		{
			constexpr float Apart = 1.2566371f, Eighth = 0.7853982f;
			for (std::size_t Index = 0; Index < Rays.size(); ++Index)
			{
				const float Beside = static_cast<float>(Random.Next() & 31) * Eighth / 31.0f - Eighth * 0.5f;
				Rays[Index] = Beside + static_cast<float>(Index / 5) * Apart;
			}
		}

		char Lowered(char Letter) { return 'A' <= Letter && Letter <= 'Z' ? static_cast<char>(Letter - 'A' + 'a') : Letter; }
	}

	float GoRound(float X, float About, float Width)
	{
		const float Half = Width * 0.5f;
		if (!(0.0f < Half)) { return X; }
		int32 Rounds = 0;
		float Off = X - About;
		do
		{
			if (Off <= Half) { break; }
			X -= Width;
			++Rounds;
			Off = X - About;
		} while (Rounds < MostRounds);
		do
		{
			if (-Half <= Off) { break; }
			X = Width + X;
			++Rounds;
			Off = X - About;
		} while (Rounds < MostRounds);
		return X;
	}

	float FClassicWorld::Around(float X) const { return bGoesRound ? GoRound(X, View[0], Width) : X; }

	float FClassicWorld::Within(float X) const
	{
		if (!(0.0f < Width)) { return X; }
		while (X < 0.0f) { X = Width + X; }
		while (Width <= X) { X -= Width; }
		return X;
	}

	FClassicActor& FClassicWorld::Add(std::unique_ptr<FClassicActor> Actor)
	{
		if (bAfterAll) { return *Born.emplace_back(std::move(Actor)); }
		FClassicActor& Newcomer = *Cast.emplace_back(std::move(Actor));
		InOrderMade.push_back(&Newcomer);
		Newcomer.ComesToBe();
		return Newcomer;
	}

	FClassicActor& FClassicWorld::AddTo(FClassicActor& Of, std::unique_ptr<FClassicActor> Actor)
	{
		Actor->Parent = &Of;
		Actor->Story = Of.Story;
		auto After = std::find_if(Cast.begin(), Cast.end(), [&](const auto& Other) { return Other.get() == &Of; });
		if (After != Cast.end()) { ++After; }
		const auto IsUnder = [&Of](const FClassicActor* Other)
		{
			while (Other != nullptr && Other != &Of) { Other = Other->Parent; }
			return Other != nullptr;
		};
		while (After != Cast.end() && IsUnder((*After)->Parent)) { ++After; }
		// One come among those who had their turn already waits for the next step.
		if (After - Cast.begin() <= static_cast<std::ptrdiff_t>(TurnOf)) { ++TurnOf; }
		InOrderMade.push_back(Actor.get());
		return **Cast.insert(After, std::move(Actor));
	}

	FClassicActor* FClassicWorld::Find(std::string_view Name) const
	{
		const auto Found = std::find_if(Cast.begin(), Cast.end(), [Name](const auto& Actor)
		{
			return !Actor->bGone && std::ranges::equal(Actor->Name, Name, {}, Lowered, Lowered);
		});
		return Found == Cast.end() ? nullptr : Found->get();
	}

	void FClassicWorld::Clear()
	{
		ForgetLeft(std::numeric_limits<std::size_t>::max());
		for (const auto& Actor : Cast)
		{
			if (const FClassicCharacter* Gone = Actor->AsCharacter()) { Strikes.Forget(*Gone); Solids.Forget(*Gone); }
		}
		Played = nullptr;
		InOrderMade.clear();
		Cast.clear();
		Born.clear();
		Effects.clear();
		Glints.clear();
		Rings.clear();
		bOthersHeld = bLetsGo = bAllHeld = bHerToo = bLeftOut = bWindowsShut = bCovered = false;
		HeldFor = -1;
		Pace = PaceNow = 1.0f;
		PaceLeft = 0.0f;
		Slowed.reset();
		FrostLights = FrostShone = 0;
	}

	std::optional<FClassicEffect> FClassicWorld::MakeEffect(int32 Number) const
	{
		constexpr uint8 Drawings[] = {0x27, 0x28, 0x29, 0x2A, 0x61, 0x62, 0x47, 0x30, 0x58, 7, 8, 9, 10, 0x6E, 0x6F, 0x71, 0x72,
			0x73, 0x31, 0x32, 0x70};
		if (Number < 0 || static_cast<int32>(std::size(Drawings)) <= Number) { return {}; }
		return EffectOf(Drawings[Number]);
	}

	std::optional<std::array<float, 2>> FClassicWorld::PlaceOf(uint64 Voice) const
	{
		const auto Actor = std::ranges::find_if(Cast, [Voice](const auto& Each) { return Each->Picture.Voice == Voice; });
		if (Actor != Cast.end()) { return (*Actor)->Place; }
		const auto Effect = std::ranges::find_if(Effects, [Voice](const FClassicEffect& Each) { return Each.Picture.Voice == Voice; });
		return Effect != Effects.end() ? std::optional(Effect->Place) : std::nullopt;
	}

	void FClassicEffect::FadeLight(bool bIn, int32 In)
	{
		constexpr std::size_t OfLight = 2;
		constexpr FSpriteColour Unseen{255, 255, 255, 0}, Seen{255, 255, 255, 255};
		Picture.Sprite.Colours[OfLight] = bIn ? Unseen : Seen;
		Picture.Sprite.ColourTargets[OfLight] = bIn ? Seen : Unseen;
		Picture.Sprite.ColourFades[OfLight] = static_cast<int16>(In);
	}

	FClassicEffect FClassicWorld::EffectOf(int32 Animation) const
	{
		FClassicEffect Made;
		Made.Picture.Use(FindArt(EffectArt));
		Made.Picture.Set(Animation);
		return Made;
	}

	FClassicEffect FClassicEffect::ImageOf(const FClassicActor& Whom, int32 Waits, float Middle, bool bFirstLook)
	{
		constexpr int32 Adds = 1;
		FClassicEffect Made;
		Made.Of = &Whom;
		Made.Picture = Whom.Picture;
		Made.Picture.Voice = 0;
		Made.Picture.bDue = false;
		Made.Picture.Look = {};
		Made.Picture.Look.Blend = Adds;
		FSprite& Sprite = Made.Picture.Sprite;
		Sprite.Colours.fill({255, 255, 255, 255});
		Sprite.ColourTargets = Sprite.Colours;
		Sprite.ColourFades.fill(0);
		Sprite.DisplayList = Whom.Layer;
		Made.Place = Whom.Place;
		Made.bMirrored = Whom.Side < 0.0f;
		Made.Closing = FClosing{-Waits, Whom.Place[1], Whom.Place[1] - Middle, bFirstLook};
		return Made;
	}

	void FClassicWorld::CloseIn(FClassicEffect& Effect, bool bHeld)
	{
		constexpr float Largest = 3.0f, Shrinks = 2.0f;
		FClassicEffect::FClosing& Its = *Effect.Closing;
		Effect.bHidden = Its.Drawn < 0;
		if (!Effect.bHidden)
		{
			const float Gone = static_cast<float>(Its.Drawn) / static_cast<float>(FClassicEffect::FClosing::Lasts);
			// About its middle, not the place it stands on.
			Effect.Larger = Largest - Gone * Shrinks;
			Effect.Place[1] = Its.Stood + Its.Over * (Effect.Larger - 1.0f);
			const auto Part = [Gone](float From) { return static_cast<uint8>(TruncateToInt32(Gone * (255.0f - From) + From)); };
			const uint8 Seen = static_cast<uint8>(TruncateToInt32(Gone * Gone * 255.0f));
			constexpr float Least = 55.0f, Less = 155.0f;
			FSprite& Sprite = Effect.Picture.Sprite;
			Sprite.Colours[0] = Its.bFirstLook ? FSpriteColour{Part(Least), Part(Less), 255, Seen} : FSpriteColour{255, Part(Less), Part(Least), Seen};
			Sprite.ColourTargets[0] = Sprite.Colours[0];
		}
		if (!bHeld) { ++Its.Drawn; }
	}

	FClassicEffect* FClassicWorld::FindAilment(const FClassicActor& Of, EClassicAilment Which)
	{
		const auto Found = std::ranges::find_if(Effects, [&](const FClassicEffect& Each) { return Each.Of == &Of && Each.Ail == Which; });
		return Found == Effects.end() ? nullptr : &*Found;
	}

	FClassicEffect* FClassicWorld::MarkBlow(EClassicMark Which)
	{
		if (MostMarks <= static_cast<std::size_t>(std::ranges::count_if(Effects, [](const FClassicEffect& Each) { return Each.Of == nullptr; }))) { return nullptr; }
		std::optional<FClassicEffect> Made = MakeEffect(static_cast<int32>(Which));
		Made->Picture.Sprite.DisplayList = static_cast<uint8>(GroundLayer + MarkLayer);
		return &Effects.emplace_back(std::move(*Made));
	}

	uint16 FClassicWorld::NumberOf(const FClassicSkill& Skill) const
	{
		const auto Found = std::ranges::find(Drawn, &Skill, &std::pair<const FClassicSkill*, uint16>::first);
		return Found == Drawn.end() ? Skill.Number : Found->second;
	}

	uint16 FClassicWorld::DrawNumber(const FClassicSkill& Skill)
	{
		constexpr uint16 Stones = 0x10, Swords = 0x15, Bolts = 0x1E;
		const uint16 Number = NumberOf(Skill);
		if (Number != Stones && Number != Swords && Number != Bolts) { return Number; }
		const uint32 Any = static_cast<uint32>(Random.Next()) + (Number == Swords ? Frame : 0);
		const uint16 First = Number == Stones ? 0xC : Number == Swords ? 0x12 : 0x1B;
		Drawn.emplace_back(&Skill, static_cast<uint16>(First + Any % 3));
		return Drawn.back().second;
	}

	FMersenneTwister FClassicWorld::NewLuck()
	{
		constexpr uint32 First = 12345678;
		FMersenneTwister Luck;
		Luck.Seed(First);
		return Luck;
	}

	void FClassicWorld::Glint(const std::array<float, 2>& At)
	{
		constexpr uint32 Apart = 5;
		constexpr float Beside = 32.0f;
		if (!Glints.empty() && Glints.back().Age < Apart) { return; }
		const float Across = static_cast<float>(Random.Next() & 63u) - Beside;
		const float Down = static_cast<float>(Random.Next() & 63u) - Beside;
		Glints.push_back({{Across + At[0], Down + At[1]}});
	}

	void FClassicWorld::Step(bool bHeld)
	{
		++Frame;
		bWindowsShut = bWindowsShut && bHeld;
		if (!bHeld && 0.0f < Pace) { PaceNow = Pace; }
		if (!bHeld && 0 <= HeldFor && HeldFor-- == 0) { LetOthersGo(); }
		const bool bWereHeld = bOthersHeld;
		const auto Stands = [&](FClassicActor& Actor)
		{
			return bHeld || bLeftOut || (bHalted && Actor.bBody) || StandsForHer(Actor, bWereHeld, false);
		};
		for (const auto& Actor : Cast)
		{
			const FClassicCharacter* const Fights = Actor->AsCharacter();
			if (!Stands(Actor->DrawnWith != nullptr ? *Actor->DrawnWith : *Actor) && (Fights == nullptr || !Fights->IsGripped())) { Actor->GoOnShowing(); }
		}
		for (std::unique_ptr<FClassicActor>& Made : std::exchange(Born, {}))
		{
			InOrderMade.push_back(Made.get());
			Cast.emplace_back(std::move(Made))->ComesToBe();
		}
		// These two fade whatever else is held.
		if (Spark) { ++Spark->Age; }
		std::erase_if(Glints, [](FClassicGlint& Each) { return FClassicGlint::Lasts < ++Each.Age; });
		if (!bHeld && !bWereHeld) { std::erase_if(Rings, [](FClassicRing& Each) { return Each.Lasts() < ++Each.Age; }); }
		for (TurnOf = 0; TurnOf < Cast.size(); ++TurnOf)
		{
			ForgetLeft(TurnOf);
			FClassicActor& Actor = *Cast[TurnOf];
			if (Actor.IsOver()) { continue; }
			FClassicCharacter* Fights = Actor.AsCharacter();
			// In its own step only her hold, as it was when the step began, stands one.
			const bool bStands = Stands(Actor), bStays = bStands || (Fights != nullptr && Fights->IsGripped());
			if (Actor.bGone && Actor.Lingers != 0)
			{
				if (!bHeld) { --Actor.Lingers; }
				continue;
			}
			if (Fights != nullptr) { Fights->BeginStep(bStays); }
			if (Fights != nullptr && !bStands) { Fights->Listen(); }
			Actor.Step(bStays);
			if (Fights != nullptr && !bStays) { Fights->EndStep(); }
			if (Fights != nullptr && !bHeld && !bWereHeld) { Fights->Suffer(); }
		}
		if (Guide != nullptr) { Guide->AfterTurns(bHeld || bWereHeld); }
		if (Played != nullptr && !bHeld && !(bWereHeld && bHerToo))
		{
			bAfterAll = true;
			Played->AfterAll();
			bAfterAll = false;
		}
		if (Slowed && !bHeld) { ++*Slowed; }
		ForgetLeft(Cast.size());
		std::erase_if(Effects, [](const FClassicEffect& Effect)
		{
			return (Effect.Of != nullptr && Effect.Of->IsOver()) || (Effect.With != nullptr && Effect.With->IsOver());
		});
		for (const auto& Actor : Cast)
		{
			const FClassicCharacter* Gone = Actor->IsOver() ? Actor->AsCharacter() : nullptr;
			if (Gone == nullptr) { continue; }
			if (Played == Gone) { Played = nullptr; }
			for (const auto& Other : Cast)
			{
				if (FClassicCharacter* Fights = Other->AsCharacter()) { Fights->Forget(*Gone); }
			}
		}
		std::erase_if(InOrderMade, [](const FClassicActor* Actor) { return Actor->IsOver(); });
		std::size_t Turn = 0;
		for (auto& Actor : Cast)
		{
			if (!Actor->IsOver()) { ++Turn; }
			else { Left.push_back({std::move(Actor), Turn}); }
		}
		std::erase_if(Cast, [](const auto& Actor) { return Actor == nullptr || Actor->IsOver(); });
	}

	void FClassicWorld::StepSlowing()
	{
		if (!Slowed) { return; }
		constexpr int32 Waits = 2, Slowest = 60, Rises = 30;
		constexpr float Least = 0.2f, More = 0.8f;
		const int32 Gone = *Slowed - Waits;
		if (Gone < 0) { return; }
		const int32 Risen = std::max(Gone - Slowest, 0);
		Pace = Risen < Rises ? static_cast<float>(Risen) * More / static_cast<float>(Rises) + Least : 1.0f;
		if (Risen == Rises) { Slowed.reset(); }
	}

	void FClassicWorld::GoOnByPace()
	{
		// Asked twice a step, and only its second answer holds the actors: at half the pace they never stand.
		for (int32 Asked = 0; Asked < 2; ++Asked)
		{
			PaceLeft += PaceNow;
			const float Whole = std::trunc(PaceLeft);
			PaceLeft -= Whole;
			bLeftOut = Whole < 1.0f;
		}
	}

	void FClassicWorld::EndThoseUnder(const FClassicActor& Ended)
	{
		for (const auto& Actor : Cast)
		{
			if (Actor->Parent != &Ended) { continue; }
			Actor->Parent = nullptr;
			Actor->bGone = true;
			Actor->Lingers = 0;
			EndThoseUnder(*Actor);
		}
	}

	void FClassicWorld::ForgetLeft(std::size_t Before)
	{
		const auto First = std::ranges::find_if(Left, [Before](const FLeft& Each) { return Before < Each.Turn; });
		for (auto Each = Left.begin(); Each != First; ++Each)
		{
			EndThoseUnder(*Each->Actor);
			const FClassicCharacter* const Gone = Each->Actor->AsCharacter();
			if (Gone == nullptr) { continue; }
			// What it struck with, the wall and the charm it was, are there in the step it goes in.
			Strikes.Forget(*Gone);
			Solids.Forget(*Gone);
			for (const auto& Actor : Cast)
			{
				if (Actor->Bearer == Gone) { Actor->Bearer = nullptr; }
				if (FClassicCharacter* Fights = Actor->AsCharacter()) { Fights->ForgetLeft(*Gone); }
			}
		}
		Left.erase(Left.begin(), First);
	}

	std::optional<std::array<float, 2>> FClassicWorld::InTheWay(FClassicActor& Of, const std::array<float, 2>& From, const std::array<float, 2>& To, uint32 Kinds) const
	{
		const std::optional<std::array<float, 2>> Floor = Floors.Crossed(From, To);
		const FClassicCharacter* const Fights = Of.AsCharacter();
		if (Of.bFloats || (Fights != nullptr && !Fights->IsHeldBySolids())) { return Floor; }
		const std::optional<std::array<float, 2>> Solid = Solids.Crossed(From, Floor.value_or(To), Kinds, Fights);
		return Solid ? Solid : Floor;
	}

	int32 FClassicWorld::CountMotes() const
	{
		const auto Going = std::ranges::count_if(Left, [](const FLeft& Each) { return Each.Actor->Mote.has_value(); });
		return static_cast<int32>(Going + std::ranges::count_if(Cast, [](const auto& Actor) { return Actor->Mote.has_value(); }));
	}

	void FClassicWorld::MeetBlows()
	{
		std::vector<FClassicCharacter*> Fighters;
		for (FClassicActor* const Actor : InOrderMade)
		{
			if (FClassicCharacter* Fights = Actor->AsCharacter()) { Fighters.push_back(Fights); }
		}
		std::vector<FClassicCharacter*> InColumns = Fighters;
		std::ranges::stable_sort(InColumns, {}, &FClassicCharacter::InColumnsSince);
		for (FClassicCharacter* Each : Fighters) { Each->PushApart(InColumns); }
		for (FClassicCharacter* Each : Fighters)
		{
			if (Each != Played) { Each->MeetBlows(); }
		}
		// What the struck let go has its turn with them: the first, in which it is let pass.
		for (FClassicActor* const Actor : InOrderMade)
		{
			FClassicCharacter* const Fights = Actor->AsCharacter();
			if (Fights != nullptr && std::ranges::find(Fighters, Fights) == Fighters.end()) { Fights->MeetBlows(); }
		}
		if (Played != nullptr) { Played->MeetBlows(); }
	}

	void FClassicWorld::Settle(bool bHeld)
	{
		for (FClassicActor* const Actor : InOrderMade)
		{
			if (Actor->bKeepsPlace || InterfaceLayers <= Actor->Layer) { continue; }
			Actor->Place[0] = Around(Actor->Place[0]);
			if (bGoesRound) { Actor->LastPlace[0] = GoRound(Actor->LastPlace[0], Actor->Place[0], Width); }
		}
		// What was laid out stays for the next step in which anybody is met or stands on anything: not while others are held, she who holds
		// them no more than they.
		if (bHeld || bLeftOut || bOthersHeld) { return; }
		for (FClassicStrikes* Laid : {&Strikes, &Solids})
		{
			Laid->SetWidth(Width);
			Laid->TurnOver();
		}
		MeetBlows();
		for (FClassicActor* const Actor : InOrderMade)
		{
			// Who did not step, or is held in another's grip or hand, is neither on the ground nor off it: it stays what it was.
			const FClassicCharacter* Fights = Actor->AsCharacter();
			if (bHalted && Actor->bBody)
			{
				Actor->FollowsBearer();
				continue;
			}
			if ((Fights != nullptr && Fights->IsGripped()) || Actor->Holder != nullptr) { continue; }
			// The ground is the one of the whole step across where it had come to, before the area's ends held it.
			const float Where = std::trunc(Within(Actor->Place[0]));
			Actor->bAtEnd = false;
			if (Bounds && !bTellsStory && Actor->bBody && !Actor->bLeavesArea) { KeepWithin(*Actor, *Bounds, bGoesRound); }
			Actor->Settle(Where);
		}
	}

	void FClassicWorld::Show(bool bHeld)
	{
		for (const auto& Actor : Cast)
		{
			FClassicCharacter* Fights = Actor->AsCharacter();
			const bool bStays = bHeld || bLeftOut || StandsForHer(*Actor, bOthersHeld, bAllHeld);
			Actor->Show(bStays);
			// Those who go on while she is held lay out nothing either.
			if (Fights != nullptr && !bStays && !(bOthersHeld && bHerToo)) { Fights->LayBoxes(); }
		}
		if (!bHeld) { StepSlowing(); }
		bHalted = std::exchange(bHaltAsked, false);
		if (std::exchange(bLetsGo, false)) { bOthersHeld = bHerToo = false; }
		if (!bHeld) { GoOnByPace(); }
		for (const auto& Actor : Cast)
		{
			const FClassicActor& With = Actor->DrawnWith != nullptr ? *Actor->DrawnWith : *Actor;
			const bool bGoesOn = !bOthersHeld || (bHerToo && With.bGoesOnHeld);
			if (FClassicCharacter* Fights = Actor->AsCharacter()) { Fights->TakeUpBlow(bHeld || bHalted || !bGoesOn, bLeftOut); }
		}
		struct FRaised final : ISpriteEvents
		{
			FRaised(IClassicSounds* InSounds, FClassicEffect& InOf) : Sounds(InSounds), Of(InOf) {}
			void OnSpriteEvent(const FSpriteEventValues& Values) override
			{
				if (Sounds == nullptr) { return; }
				if (Values[2] == ClassicKeySound::Plays) { Sounds->PlayOf(Of.Picture, Of.Place, static_cast<int32>(Values[3])); }
				else if (Values[2] == ClassicKeySound::Ends) { Sounds->Stop(Of.Picture.Voice); }
			}

			IClassicSounds* Sounds;
			FClassicEffect& Of;
		};
		std::erase_if(Effects, [this](FClassicEffect& Effect)
		{
			if (Effect.Closing) { return FClassicEffect::FClosing::Lasts < Effect.Closing->Drawn; }
			if (!Effect.Picture.bDue) { return false; }
			if (0 < Effect.Drawings && --Effect.Drawings == 0) { return true; }
			if (0 < Effect.Shines)
			{
				if (Effect.Shines == FClassicEffect::GoesOutIn) { Effect.FadeLight(false, FClassicEffect::GoesOutIn); }
				if (--Effect.Shines == 0) { return true; }
			}
			FRaised Raised(Sounds, Effect);
			if (std::exchange(Effect.bNew, false)) { Effect.Picture.Sprite.Step(&Raised); }
			Effect.Picture.Advance(&Raised);
			return Effect.bEndsAtMark && (Effect.Picture.Sprite.Flags & SpriteFlags::Marked) != 0;
		});
		for (FClassicEffect& Effect : Effects)
		{
			if (Effect.Closing) { CloseIn(Effect, bHeld); }
			if (Effect.bOnView)
			{
				Effect.Place = View;
				Effect.Larger = 1.0f / Zoom;
			}
			if (Effect.With != nullptr)
			{
				Effect.Place = {Effect.With->Place[0] + Effect.Off[0], Effect.With->Place[1] + Effect.Off[1]};
				Effect.Turn = Effect.With->Turn + Effect.TurnedMore;
			}
			FSprite& Sprite = Effect.Picture.Sprite;
			Sprite.Matrix = ScaleRotateZXY({Effect.bMirrored ? -Effect.Larger : Effect.Larger, Effect.Larger * Effect.Taller}, {0.0f, 0.0f, Effect.Turn});
			Sprite.Matrix.Rows[3] = {Around(Effect.Place[0]), Effect.Place[1], 0.0f, 1.0f};
			Effect.Picture.Pose(bHeld || Effect.Closing.has_value() || (bOthersHeld && !Effect.bRunsHeld));
			Effect.Picture.bShown = !Effect.bHidden;
		}
		if (Spark)
		{
			if (std::exchange(Spark->bNew, false)) { SpreadRays(Spark->Rays, Random); }
			// In its last step it is seen no more, and yet no other was let go.
			if (FClassicSpark::Glows < Spark->Age) { Spark.reset(); }
		}
	}
}
