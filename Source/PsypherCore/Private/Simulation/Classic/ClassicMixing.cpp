#include "Simulation/Classic/ClassicMixing.h"

#include "Simulation/Classic/ClassicFlags.h"
#include "Simulation/Classic/ClassicItemActors.h"
#include "Simulation/Classic/ClassicLessons.h"
#include "Simulation/Classic/ClassicTrophies.h"
#include "Simulation/Classic/ClassicWorld.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr FClassicArtFiles InterfaceArt{"INTERFACE.MBS", "INTERFACE.FTX"};
		/** The views its frame and its other drawings are in, and the layer of the screen's that what is made stands on. */
		constexpr uint8 FrameView = 0x2E, PicturesView = 0x30, MadeOn = 0x2F;
		/** The frame as it opens, stands and closes; to the left each has one of its own, and is turned about as well. */
		using FSides = std::array<std::string_view, 2>;
		constexpr FSides FrameOpens{"MM_1", "MM_1R"}, FrameStands{"MM_2", "MM_2R"}, FrameCloses{"MM_3", "MM_3R"};
		constexpr std::string_view HoldingShows = "MM_F_2", TellingShows = "MM_F_1", MixingShows = "MM_F_4";
		/** The mark in the mixing's drawing at which the things are mixed. */
		constexpr std::size_t MixesOnTrack = 1;
		constexpr int32 MixesAt = 0xB;
		/** How far to the side of it the phial stands, and what is made; how much of the way the phial still has to go it keeps
		 * each step. */
		constexpr float Apart = 140.0f, Slides = 0.8f;
		/** A mix lets go phozons by its degree. */
		constexpr float PhozonsMiddle = 12.136364f, PhozonsBend = -0.2037037f, PhozonsMost = 32.34091f;

		constexpr int32 PhialsFrom = 26, Hundred = 100, Ten = 10;
		/** The first mix, by its item: the rest follow it in the order of their letters. */
		constexpr uint16 FirstMix = 0x22, MixesEnd = 0x3C;
		/** A recipe is known by the flag so far on from the mix it makes. */
		constexpr int32 KnownFrom = 0x24;

		/** A recipe: the last figure of what is in the phial, the item mixed with it, and the mix they make. */
		struct FRecipe
		{
			int32 Figure;
			uint16 With;
			uint16 Makes;
		};
		constexpr FRecipe Recipes[] = {{0, 0x14, 0x22}, {6, 0x17, 0x22}, {8, 0x17, 0x23}, {0, 0x18, 0x24}, {4, 0x14, 0x25}, {8, 0x15, 0x26},
			{6, 0x16, 0x27}, {8, 0x40, 0x28}, {0, 0x15, 0x29}, {4, 4, 0x29}, {4, 7, 0x29}, {4, 10, 0x29}, {4, 0xE, 0x29}, {6, 0x18, 0x2A},
			{2, 0x40, 0x2B}, {4, 0x16, 0x2C}, {4, 0x17, 0x2D}, {6, 0x14, 0x2D}, {4, 0x18, 0x2E}, {2, 0x14, 0x2F}, {2, 0x16, 0x30}, {2, 0x15, 0x31},
			{2, 0x17, 0x31}, {6, 0x40, 0x32}, {8, 0x16, 0x33}, {0, 0x17, 0x34}, {6, 0x15, 0x35}, {2, 0x18, 0x36}, {4, 0x15, 0x36}, {8, 0x14, 0x37},
			{0, 0x16, 0x38}, {8, 0x18, 0x39}, {0, 0x47, 0x3A}, {2, 0x47, 0x3A}, {4, 0x47, 0x3A}, {6, 0x47, 0x3A}, {8, 0x47, 0x3A}, {0, 0x40, 0x3B}};

		FClassicMixed PhialOf(uint32 Number)
		{
			FClassicMixed Made{*FClassicCarried::Of(ClassicItem::Phial), static_cast<int32>(Number)};
			Made.Made.Number = static_cast<uint8>(Number + PhialsFrom);
			return Made;
		}

		bool IsOver(const FClassicPicture& Picture) { return (Picture.Sprite.Flags & SpriteFlags::Marked) != 0; }

		int32 KeyOf(const FClassicPicture& Picture, std::size_t Track)
		{
			const std::vector<FSpriteTrack>& Tracks = Picture.Sprite.Tracks;
			return Track < Tracks.size() ? Tracks[Track].Start + Tracks[Track].Key : 0;
		}

		int32 PhozonsOf(int32 Degree)
		{
			const float Off = PhozonsMiddle - static_cast<float>(Degree);
			return static_cast<int32>(Off * Off * PhozonsBend + PhozonsMost);
		}
	}

	std::optional<FClassicMixed> MixClassic(const FClassicCarried& Phial, const FClassicCarried& With, const FClassicFlags& Flags,
		const FClassicLessons* Lessons)
	{
		if (!Phial.IsPhial()) { return std::nullopt; }
		const int32 In = Phial.MixesBy(), Its = With.MixesBy();
		if (With.IsPhial())
		{
			if (Lessons != nullptr && Lessons->BarsPhials() && (In == Its || Lessons->IsPhialBarred(In) || Lessons->IsPhialBarred(Its)))
			{
				return std::nullopt;
			}
			return PhialOf(static_cast<uint32>(Its * In % Hundred));
		}
		const FRecipe* Recipe = std::ranges::find_if(Recipes, [&](const FRecipe& Each) { return Each.Figure == In % Ten && Each.With == With.Item; });
		if (Recipe == std::end(Recipes)) { return PhialOf(static_cast<uint32>(0 <= With.Mix() ? Its * In : Its + In) % Hundred); }
		const bool bKnown = FirstMix <= Recipe->Makes && Recipe->Makes < MixesEnd && Flags.Bit(Recipe->Makes + KnownFrom);
		if (!bKnown) { return PhialOf(static_cast<uint32>(Its + In) % Hundred); }
		return FClassicMixed{*FClassicCarried::Of(Recipe->Makes), -1, Recipe->Makes - FirstMix, In / Ten};
	}

	FClassicMixing::FClassicMixing(FClassicWorld& InWorld, const FPoint& InAt, bool bInLeft) : World(InWorld), At(InAt), bLeft(bInLeft)
	{
		Drawn.Frame.Use(World.FindArt(InterfaceArt));
		Drawn.Frame.Sprite.DisplayList = FrameView;
		if (bLeft) { Drawn.Frame.Sprite.Flags |= SpriteFlags::MirrorX; }
	}

	float FClassicMixing::FirstAt(bool bLeft) { return bLeft ? -Apart : Apart; }

	void FClassicMixing::Hold(std::size_t Which, FClassicBags& Bags, bool bPlacesKept)
	{
		FClassicBag& Bag = Bags.Now();
		const std::size_t Place = Bag.Chosen();
		const std::optional<FClassicCarried> Taken = Bag.TakeOut(Place, bPlacesKept);
		if (!Taken) { return; }
		Held[Which] = FHeld{*Taken, Bags.Opened(), Place, Which == 0 ? -FirstAt(bLeft) : 0.0f};
	}

	void FClassicMixing::Before(const FClassicCarried* What)
	{
		Seen.reset();
		if (What == nullptr) { return; }
		Seen = *What;
		if (!bTold) { Told[1] = What->MixesBy(); }
	}

	void FClassicMixing::Mix(const FClassicMixed& With)
	{
		if (State == EState::Mixes) { return; }
		bTold = true;
		Into = With;
		State = EState::Mixes;
		bEntered = false;
	}

	void FClassicMixing::PutBack(FClassicBags& Bags, bool bPlacesKept)
	{
		for (std::optional<FHeld>& Each : Held)
		{
			if (Each) { Bags.Bag(Each->Bag).PutBack(Each->What, Each->Place, bPlacesKept); }
			Each.reset();
		}
		State = EState::Closes;
		bEntered = false;
	}

	void FClassicMixing::Step(const FClassicFlags& Flags, const std::optional<FPoint>& Follows, uint8 Layer)
	{
		bTells = true;
		if (Follows) { At = *Follows; }
		for (EState Was = State;; Was = State)
		{
			Run(Flags, Layer);
			if (State == Was) { break; }
			bEntered = false;
		}
		for (std::optional<FHeld>& Each : Held)
		{
			if (!Each) { continue; }
			Each->Off *= Slides;
			if (std::fabs(Each->Off) < 1.0f) { Each->Off = 0.0f; }
		}
		// Its drawings go on as they are drawn, after all else.
		Drawn.Frame.Sprite.Step(nullptr);
		for (std::optional<FClassicPicture>* Each : {&Drawn.Holding, &Drawn.Telling, &Drawn.Mixing})
		{
			if (*Each) { (*Each)->Sprite.Step(nullptr); }
		}
	}

	void FClassicMixing::Run(const FClassicFlags& Flags, uint8 Layer)
	{
		const bool bBegins = !std::exchange(bEntered, true);
		switch (State)
		{
			case EState::Opens:
				ChangeFrame(FrameOpens);
				if (IsOver(Drawn.Frame)) { State = EState::Holds; }
				return;
			case EState::Holds:
				ChangeFrame(FrameStands);
				if (Held[0]) { State = EState::Comes; }
				return;
			case EState::Comes:
				if (bBegins) { Made(Drawn.Holding, HoldingShows); }
				State = EState::Shows;
				return;
			case EState::Shows:
				if (bBegins) { Made(Drawn.Telling, TellingShows); }
				return Shows(Flags);
			case EState::Mixes:
				if (bBegins)
				{
					if (Held[1]) { Held[1]->bMixed = true; }
					Drawn.Telling.reset();
					Made(Drawn.Mixing, MixingShows);
				}
				if (!bMixed && KeyOf(*Drawn.Mixing, MixesOnTrack) == MixesAt)
				{
					Drawn.Holding.reset();
					bMixed = true;
					Product = &FClassicItem::Mixed(World, Flags, Into->Made, {At[0] + FirstAt(bLeft), At[1]}, MadeOn);
					for (std::optional<FHeld>& Each : Held) { Each.reset(); }
					// What the lesson of mixing waits for is taken up next.
					if (World.Lessons != nullptr && World.Lessons->Waits(ClassicLesson::Mixes))
					{
						World.Lessons->Dropped = Product;
						World.Lessons->Pass(ClassicLesson::Mixes);
					}
				}
				if (bMixed && IsOver(*Drawn.Mixing)) { State = EState::Closes; }
				if (Product != nullptr) { HoldsMade(); }
				return;
			case EState::Closes:
				if (bBegins)
				{
					for (std::optional<FHeld>& Each : Held) { Each.reset(); }
					Told = {-1, -1};
				}
				ChangeFrame(FrameCloses);
				if (!IsOver(Drawn.Frame))
				{
					if (Product != nullptr) { HoldsMade(); }
					return;
				}
				if (Product != nullptr)
				{
					const FPoint Beside{At[0] + FirstAt(bLeft), At[1]};
					const bool bByRecipe = 0 <= Into->Letter;
					Product->ComesDown(World.FromScreen ? World.FromScreen(Beside) : Beside, Layer, bByRecipe ? PhozonsOf(Into->Degree) : 0);
					if (bByRecipe && World.Trophies != nullptr) { World.Trophies->Mix(Into->Degree); }
					Product = nullptr;
				}
				State = EState::Gone;
				return;
			case EState::Gone: return;
		}
	}

	void FClassicMixing::Shows(const FClassicFlags& Flags)
	{
		int32 First = Held[0] ? Held[0]->What.MixesBy() : 0, Second = 0;
		bool bAsLetter = false;
		if (!Seen) { bTells = false; }
		else
		{
			Second = Seen->MixesBy();
			if (Held[0] && Held[0]->What.IsPhial())
			{
				// What they would make: a phial's number, or the letter of a mix; nothing where they do not mix.
				const std::optional<FClassicMixed> Mixed = MixClassic(Held[0]->What, *Seen, Flags, World.Lessons);
				bAsLetter = Mixed && 0 <= Mixed->Letter;
				First = !Mixed ? -1 : bAsLetter ? Mixed->Letter : Mixed->Number;
			}
		}
		if (bTold) { return; }
		Told = {First, Second};
		bLetter = bAsLetter;
	}

	void FClassicMixing::HoldsMade()
	{
		Product->Place = {At[0] + FirstAt(bLeft), At[1]};
		Product->bHidden = true;
	}

	void FClassicMixing::ChangeFrame(const std::array<std::string_view, 2>& Sides)
	{
		Drawn.Frame.Change(Drawn.Frame.Sprite.FindAnimation(Sides[bLeft ? 1 : 0]));
	}

	FClassicPicture& FClassicMixing::Made(std::optional<FClassicPicture>& Picture, std::string_view Animation) const
	{
		FClassicPicture& Shown = Picture.emplace();
		Shown.Use(World.FindArt(InterfaceArt));
		Shown.Sprite.DisplayList = PicturesView;
		if (bLeft) { Shown.Sprite.Flags |= SpriteFlags::MirrorX; }
		Shown.Set(Shown.Sprite.FindAnimation(Animation));
		return Shown;
	}
}
