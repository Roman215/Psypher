#include "Simulation/Classic/ClassicCook.h"

#include "Simulation/Classic/ClassicFade.h"
#include "Simulation/Classic/ClassicFlags.h"
#include "Simulation/Classic/ClassicKitchen.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicShop.h"
#include "Simulation/Classic/ClassicTrophies.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicCookData.h"

#include <algorithm>

namespace Psypher::Simulation
{
	namespace
	{
		/** Where each kitchen keeps whether a recipe was learnt, and how often one was eaten. */
		constexpr std::array<int32, 2> LearntFrom{0x240, 0x262}, EatenFrom{0x140, 0x162};
		/** The bit that says a recipe item was read is so far below its number. */
		constexpr int32 ReadBelow = 0x62;
		constexpr float Gravity = 0.7f, MostFall = 32.0f;
		/** Its animations: standing, saying something, turning to the kitchen, going there, coming back with a dish, setting
		 * it down and going back to its place; and coming back with what is given. */
		constexpr int32 Stands = 0xE, Talks = 0xF, Turns = 0x3B, SetsOff = 0x13, Goes = 0x14, Brings = 0x1A, Stops = 0x1B,
			Serves = 0x1C, LetsGo = 0x1E, GoesBack = 0x1F, StopsWithIt = 0x15;
		/** Its voices and their words, by what it says. */
		struct FLine
		{
			int32 Voice, Message;
		};
		constexpr FLine Welcome{0x1D0, 0x53B}, LearntBrought{0x1D5, 0x53C}, LearntEaten{0x1D6, 0x53D}, ReadyLine{0x1D1, 0x53E},
			ChosenLine{0x1D2, 0x540}, ServedLine{0x1D3, 0x541}, Farewell{0x1D4, 0x543}, More{0x1D7, 0x542};
		/** Its balloons stand so far from it, but one a little further aside. */
		constexpr float Aside = -100.0f, FurtherAside = -150.0f, Above = -250.0f;
		/** Whether she will leave. */
		constexpr int32 AsksLeave = 0x544;
		/** Where it waits while the camera stands, where it stands after a meal or a gift, and how far it goes to the kitchen. */
		constexpr float Waits = 420.0f, StandsAfterMeal = 380.0f, StandsAfterGift = 350.0f, AtKitchen = 740.0f, CameraAt = 300.0f;
		constexpr float Pushes = 0.2f, MostPace = 3.0f;
		/** It cooks so long, and the sound as it reaches the kitchen. */
		constexpr int32 CooksFor = 90, ReachesKitchen = 0x15B;
		/** What is given is told so long at most; the café gives this each time besides. */
		constexpr int32 TellsGift = 361;
		constexpr uint16 CafeGivesToo = 99;
		/** Where her bags' option keeps each thing in its place. */
		constexpr int32 PlacesKept = 0x1A4;
		/** Her life's most grows by a meal, up to so much in all. */
		constexpr int32 MostFed = 9999;
		/** Where a dish stands on the table, when nobody carries it. */
		constexpr std::array<float, 2> OnTable{300.0f, 63.0f}, OnCafeTable{300.0f, 62.0f};
		constexpr std::array<uint8, 4> Black{0, 0, 0, 255}, Clear{0, 0, 0, 0};
		constexpr int32 FadesFor = 25;

		std::size_t IndexOf(EClassicKitchen Kitchen) { return static_cast<std::size_t>(Kitchen); }

		/** The kitchen's actors by the names the scripts make them under. */
		constexpr std::string_view CookOfRestaurant = "cook_restaurant", CookOfCafe = "cook_cafe", DishOfRestaurant = "cook_restaurant_dish",
			DishOfCafe = "cook_cafe_dish", CafeFurniture = "area36obj", RestaurantFurniture = "area37obj";

		/** The café's chair as it looks with each who sits on it, by their kind. */
		constexpr std::array<std::pair<int32, int32>, 5> ChairFor{{{6, 1}, {0x16, 2}, {0x1F, 3}, {0x37, 4}, {0x42, 5}}};
	}

	std::span<const FClassicRecipe> ClassicRecipes(EClassicKitchen Kitchen)
	{
		if (Kitchen == EClassicKitchen::Cafe) { return ClassicCookData::Cafe; }
		return ClassicCookData::Restaurant;
	}

	const FClassicArtFiles* FindClassicCookeryArt(std::string_view Name)
	{
		const auto Found = std::ranges::find_if(ClassicCookData::Arts, [Name](const FClassicCookeryArt& Each) { return HasClassicName(Each.Name, Name); });
		return Found == ClassicCookData::Arts.end() ? nullptr : &Found->Art;
	}

	int32 ClassicRecipeLearnt(EClassicKitchen Kitchen, std::size_t Recipe) { return LearntFrom[IndexOf(Kitchen)] + static_cast<int32>(Recipe); }

	int32 ClassicRecipeEaten(EClassicKitchen Kitchen, std::size_t Recipe) { return EatenFrom[IndexOf(Kitchen)] + static_cast<int32>(Recipe); }

	bool KnowsClassicRecipe(const FClassicFlags& Flags, EClassicKitchen Kitchen, std::size_t Recipe)
	{
		const std::span<const FClassicRecipe> All = ClassicRecipes(Kitchen);
		if (All.size() <= Recipe) { return false; }
		const FClassicRecipe& Of = All[Recipe];
		return (Of.TaughtBy == 0 && Of.After == 0) || Flags.Bit(ClassicRecipeLearnt(Kitchen, Recipe));
	}

	const FClassicCarried* FindWholeClassicItem(const FClassicBags& Bags, uint16 Item)
	{
		const FClassicItemRecord* const Record = FindClassicItem(Item);
		if (Record == nullptr) { return nullptr; }
		for (const FClassicBag& Bag : Bags.All())
		{
			for (std::size_t Place = 0; Place < Bag.Places(); ++Place)
			{
				const std::optional<FClassicCarried>& Held = Bag.At(Place);
				if (Held && Held->Item == Item && Record->Grade <= Held->Grade) { return &*Held; }
				if (const FClassicCarried* const Under = Bag.Under(Place); Under != nullptr && Under->Item == Item && Record->Grade <= Under->Grade) { return Under; }
			}
		}
		return nullptr;
	}

	std::unique_ptr<FClassicActor> MakeClassicCookery(FClassicWorld& World, FClassicFlags& Flags, std::string_view Name, int32 Number)
	{
		std::unique_ptr<FClassicActor> Made;
		if (HasClassicName(Name, CookOfRestaurant)) { Made = std::make_unique<FClassicCook>(World, Flags, EClassicKitchen::Restaurant); }
		else if (HasClassicName(Name, CookOfCafe)) { Made = std::make_unique<FClassicCook>(World, Flags, EClassicKitchen::Cafe); }
		else if (HasClassicName(Name, CafeFurniture)) { Made = std::make_unique<FClassicFurniture>(World, Number == 1, false); }
		else if (HasClassicName(Name, RestaurantFurniture)) { Made = std::make_unique<FClassicFurniture>(World, false, true); }
		if (Made != nullptr) { Made->UseArt(World.FindArt(*FindClassicCookeryArt(Name))); }
		return Made;
	}

	FClassicDish::FClassicDish(FClassicWorld& InWorld, EClassicKitchen InKitchen) : FClassicActor(InWorld), Kitchen(InKitchen)
	{
		bBody = false;
		bFloats = true;
		bNoShadow = true;
		bHidden = true;
		SetLayer(4);
		UseArt(World.FindArt(*FindClassicCookeryArt(InKitchen == EClassicKitchen::Cafe ? DishOfCafe : DishOfRestaurant)));
	}

	void FClassicDish::ShowPhase()
	{
		if (World.Kitchens != nullptr && World.Kitchens->Kitchen() != nullptr) { Eaten = World.Kitchens->Kitchen()->DishPhase; }
		if (Recipe != nullptr && 0 <= Recipe->Dishes[static_cast<std::size_t>(Eaten)]) { ChangeAnimation(Recipe->Dishes[static_cast<std::size_t>(Eaten)]); }
	}

	void FClassicDish::Act()
	{
		enum : uint8 { IsServed, IsEaten };
		bHidden = Recipe == nullptr;
		if (World.Played != nullptr) { Layer = static_cast<uint8>(World.Played->Layer + 1); }
		if (Recipe == nullptr) { return; }
		switch (State())
		{
		case IsServed:
			ShowPhase();
			if (Phase() == 2) { SetState(IsEaten); }
			break;
		case IsEaten:
			if (bGoes) { bGone = true; }
			break;
		default: break;
		}
		if (bCarried && Carrier != nullptr) { Place = Carrier->MarkedPoint().value_or(FPoint{}); }
		else { Place = Kitchen == EClassicKitchen::Cafe ? OnCafeTable : OnTable; }
		Stop();
	}

	FClassicFurniture::FClassicFurniture(FClassicWorld& InWorld, bool bInChair, bool bInOwnLayer)
		: FClassicActor(InWorld), bChair(bInChair), bOwnLayer(bInOwnLayer)
	{
		bBody = false;
		bFloats = true;
		bNoShadow = true;
		if (bOwnLayer) { SetLayer(2); }
		SetAnimation(0);
	}

	void FClassicFurniture::Act()
	{
		if (World.Played != nullptr) { Layer = World.Played->Layer; }
		if (bOwnLayer) { return; }
		if (!bChair)
		{
			ChangeAnimation(0);
			return;
		}
		const int32 Body = World.Played != nullptr ? World.Played->Character() : 0;
		const auto For = std::ranges::find(ChairFor, Body, &std::pair<int32, int32>::first);
		if (For != ChairFor.end()) { ChangeAnimation(For->second); }
	}

	FClassicCook::FClassicCook(FClassicWorld& InWorld, FClassicFlags& InFlags, EClassicKitchen InKitchen)
		: FClassicActor(InWorld), Flags(InFlags), Own(InKitchen)
	{
		// It goes off into its kitchen, past where the room may be walked.
		bLeavesArea = true;
		SetLayer(4);
		World.bServes = true;
	}

	FClassicPlayer* FClassicCook::Her() const { return World.Played != nullptr ? World.Played->AsPlayer() : nullptr; }

	void FClassicCook::Say(int32 Voice, int32 Message, float Off, bool bTalks)
	{
		if (World.Talks != nullptr) { World.Talks->Voice(Voice); }
		bVoiceAsked = bSaying = true;
		Words = Message;
		WordsAt = {Off, Above};
		if (bTalks) { ChangeAnimation(Talks); }
	}

	void FClassicCook::Speaks()
	{
		if (bVoiceAsked)
		{
			if (World.Talks != nullptr && !World.Talks->IsVoiceReady()) { return; }
			if (World.Talks != nullptr) { World.Talks->Says(*this, WordsAt, Words); }
			bVoiceAsked = false;
			return;
		}
		if (bSaying && (World.Talks == nullptr || !World.Talks->IsVoiced())) { bSaying = false; }
	}

	void FClassicCook::Hushes()
	{
		bVoiceAsked = bSaying = false;
		if (World.Talks != nullptr) { World.Talks->Hush(); }
	}

	void FClassicCook::HoldsCamera(std::optional<float> X)
	{
		FClassicActor* const Camera = World.Find("camera");
		if (Camera == nullptr) { return; }
		if (Camera->State() != InScene) { Camera->SetState(InScene); }
		if (X) { Camera->Place[0] = *X; }
	}

	bool FClassicCook::TeachesBrought()
	{
		FClassicPlayer* const Diner = Her();
		const std::span<const FClassicRecipe> All = ClassicRecipes(Own);
		bool bAny = false;
		for (std::size_t Index = 0; Index < All.size(); ++Index)
		{
			const FClassicRecipe& Each = All[Index];
			const int32 Learnt = ClassicRecipeLearnt(Own, Index);
			if (Each.TaughtBy == 0 || Flags.Bit(Learnt)) { continue; }
			// A recipe she has read is known at once; else one she carries, whole, is given up for it.
			if (!Flags.Bit(Each.TaughtBy - ReadBelow))
			{
				const FClassicCarried* const Brought = Diner != nullptr ? FindWholeClassicItem(Diner->Bags, Each.TaughtBy) : nullptr;
				if (Brought == nullptr) { continue; }
				Diner->Bags.TakeOut(*Brought, Flags.Word(PlacesKept) != 0);
			}
			Flags.SetBit(Learnt, true);
			bAny = true;
		}
		return bAny;
	}

	bool FClassicCook::TeachesEaten()
	{
		const std::span<const FClassicRecipe> All = ClassicRecipes(Own);
		bool bAny = false;
		for (std::size_t Index = 0; Index < All.size(); ++Index)
		{
			const FClassicRecipe& Each = All[Index];
			const int32 Learnt = ClassicRecipeLearnt(Own, Index);
			if (Each.After == 0 || Flags.Bit(Learnt)) { continue; }
			if (Flags.Word(ClassicRecipeEaten(Own, Each.After - 1u)) < Each.Often) { continue; }
			Flags.SetBit(Learnt, true);
			if (Each.Teaches != 0)
			{
				Flags.SetBit(Each.Teaches - ReadBelow, true);
				if (World.Trophies != nullptr) { World.Trophies->FindText(); }
			}
			bAny = true;
		}
		return bAny;
	}

	FClassicDish* FClassicCook::MakeDish()
	{
		auto& Made = static_cast<FClassicDish&>(World.Add(std::make_unique<FClassicDish>(World, Own)));
		Made.Recipe = Recipe;
		Made.Carrier = this;
		Made.bCarried = true;
		Dishes[Current] = &Made;
		return &Made;
	}

	void FClassicCook::ClearsOther()
	{
		FClassicDish*& Other = Dishes[Current ^ 1u];
		if (Other != nullptr) { Other->bGoes = true; }
		Other = nullptr;
	}

	bool FClassicCook::AsksCancel() const { return World.Kitchens != nullptr && World.Kitchens->Pad().Pressed(EClassicButton::Cancel); }

	void FClassicCook::FadesOut(EServed How)
	{
		Served = How;
		if (World.Screen != nullptr) { World.Screen->To(Black, FadesFor); }
	}

	bool FClassicCook::IsDark() const { return World.Screen == nullptr || World.Screen->Over(); }

	bool FClassicCook::TurnsWith(float Towards, int32 Turning)
	{
		if ((Side < 0.0f) != (Towards < 0.0f))
		{
			Face(Towards);
			SetAnimation(Turning);
			return false;
		}
		return Animation() != Turning || AnimationOver();
	}

	void FClassicCook::Act()
	{
		HoldsCamera(std::nullopt);
		Speaks();
		if (World.Kitchens != nullptr && Her() != nullptr)
		{
			switch (State())
			{
			case Greets: Greet(); break;
			case ComesBack: ComeBack(); break;
			case Offers: Offer(); break;
			case Cooks: Cook(); break;
			case Feeds: Feed(); break;
			case Fetches: Fetch(); break;
			case Gives: Give(); break;
			case AsksMore:
				if (BeatBegins()) { Say(More.Voice, More.Message); }
				else if (!bSaying)
				{
					ChangeAnimation(Stands);
					SetState(Offers);
				}
				break;
			case AsksToLeave:
				if (BeatBegins() && World.Shops != nullptr) { World.Shops->Ask(AsksLeave); }
				if (World.Shops == nullptr) { break; }
				switch (World.Shops->Answer())
				{
				case IClassicShops::EAnswer::Yes: SetState(SeesOff); break;
				case IClassicShops::EAnswer::No: SetState(Offers); break;
				default: break;
				}
				break;
			case SeesOff: SeeOff(); break;
			default: break;
			}
		}
		(void)Fall(Gravity, MostFall);
	}

	void FClassicCook::Greet()
	{
		enum : uint8 { Welcomes, LearntBy, LearntOf, ReadyFor };
		FClassicPlayer& Diner = *Her();
		HoldsCamera(CameraAt);
		switch (Part())
		{
		case Welcomes:
			if (BeatBegins())
			{
				Place = {Waits, 0.0f};
				ChangeAnimation(Stands);
				Diner.Dine(0, Own);
			}
			if (BeatSteps() == 100) { Say(Welcome.Voice, Welcome.Message); }
			if (!bSaying)
			{
				ChangeAnimation(Stands);
				if (Diner.DiningPart() == 1) { Enter(LearntBy); }
			}
			break;
		case LearntBy:
			if (BeatBegins())
			{
				if (!TeachesBrought())
				{
					Enter(LearntOf);
					return;
				}
				Say(LearntBrought.Voice, LearntBrought.Message);
			}
			if (!bSaying)
			{
				ChangeAnimation(Stands);
				Enter(LearntOf);
			}
			break;
		case LearntOf:
			if (BeatBegins())
			{
				if (!TeachesEaten())
				{
					Enter(ReadyFor);
					return;
				}
				Say(LearntEaten.Voice, LearntEaten.Message, FurtherAside);
			}
			if (!bSaying)
			{
				ChangeAnimation(Stands);
				Enter(ReadyFor);
			}
			break;
		case ReadyFor:
			if (BeatBegins()) { Say(ReadyLine.Voice, ReadyLine.Message); }
			if (!bSaying)
			{
				ChangeAnimation(Stands);
				SetState(Offers);
			}
			break;
		default: break;
		}
	}

	void FClassicCook::ComeBack()
	{
		FClassicPlayer& Diner = *Her();
		if (Part() == 0)
		{
			if (Beat() == 0 && IsDark()) { EnterBeat(1); }
			if (Beat() != 1) { return; }
			if (BeatBegins())
			{
				Hushes();
				Place[0] = Served == EServed::Given ? StandsAfterGift : Served == EServed::Ate ? StandsAfterMeal : Waits;
				Stop();
				Face(-1.0f);
				ChangeAnimation(Stands);
				Diner.Dine(1, Own);
				if (World.Screen != nullptr)
				{
					World.Screen->To(Black, 0);
					World.Screen->To(Clear, FadesFor);
				}
			}
			if (!IsDark()) { return; }
			if (Served == EServed::Ate && ToLearn != 0) { Diner.LearnsOfLife(std::exchange(ToLearn, 0)); }
			Served = EServed::Not;
			Enter(1);
			return;
		}
		if (2 < BeatSteps() && !World.Kitchens->TellsGrowth()) { SetState(AsksMore); }
	}

	void FClassicCook::Offer()
	{
		if (Part() == 0)
		{
			if (Beat() == 0)
			{
				if (BeatBegins()) { World.Kitchens->OpenKitchen(Own, Kept); }
				const FClassicKitchen* const Menu = World.Kitchens->Kitchen();
				if (Menu != nullptr && !Menu->IsGone()) { return; }
				Recipe = Menu != nullptr ? Menu->Chosen() : nullptr;
				if (Recipe == nullptr)
				{
					SetState(AsksToLeave);
					return;
				}
				EnterBeat(1);
			}
			if (BeatBegins()) { Say(ChosenLine.Voice, ChosenLine.Message); }
			if (!bSaying)
			{
				ChangeAnimation(Stands);
				Enter(1);
			}
			return;
		}
		if (Served == EServed::Not && AsksCancel()) { FadesOut(Recipe->Gives != 0 ? EServed::Given : EServed::Ate); }
		if (Served != EServed::Not && IsDark())
		{
			SetState(Served == EServed::Given ? Gives : Feeds);
			return;
		}
		switch (Beat())
		{
		case 0:
			if (TurnsWith(1.0f, Turns)) { EnterBeat(1); }
			break;
		case 1:
			Push(Pushes, MostPace);
			ChangeAnimation(SetsOff);
			if (AnimationOver()) { EnterBeat(2); }
			break;
		case 2:
			Push(Pushes, MostPace);
			ChangeAnimation(Goes);
			if (AtKitchen < Place[0])
			{
				Stop();
				Face(-1.0f);
				if (World.Sounds != nullptr) { World.Sounds->Play(ReachesKitchen); }
				SetState(Recipe->Gives != 0 ? Fetches : Cooks);
			}
			break;
		default: break;
		}
	}

	void FClassicCook::Cook()
	{
		enum : uint8 { Cooking, Brought, Stopping, Serving, LettingGo, GoingBack };
		if (Served == EServed::Not && AsksCancel()) { FadesOut(EServed::Ate); }
		if (Served != EServed::Not && IsDark())
		{
			SetState(Feeds);
			return;
		}
		FClassicPlayer& Diner = *Her();
		if (Part() == 1)
		{
			if (Begins())
			{
				if (Recipe->Eats == 0)
				{
					SetState(Feeds);
					return;
				}
				Diner.Dine(static_cast<uint8>(3 + Recipe->Eats), Own);
			}
			if (Diner.DiningPart() == 3) { SetState(Feeds); }
			return;
		}
		switch (Beat())
		{
		case Cooking:
			if (CooksFor < BeatSteps()) { EnterBeat(Brought); }
			break;
		case Brought:
			if (BeatBegins()) { MakeDish(); }
			Face(-1.0f);
			Push(Pushes, MostPace);
			ChangeAnimation(Brings);
			if (Place[0] < StandsAfterMeal) { EnterBeat(Stopping); }
			break;
		case Stopping:
			(void)Slow(0.3f);
			ChangeAnimation(Stops);
			if (AnimationOver())
			{
				Stop();
				EnterBeat(Serving);
			}
			break;
		case Serving:
			if (BeatBegins())
			{
				ChangeAnimation(Serves);
				Say(ServedLine.Voice, ServedLine.Message, Aside, false);
			}
			if (!bSaying) { EnterBeat(LettingGo); }
			break;
		case LettingGo:
			ChangeAnimation(LetsGo);
			if (AnimationOver())
			{
				ClearsOther();
				EnterBeat(GoingBack);
			}
			break;
		case GoingBack:
			(void)Slow(0.4f);
			ChangeAnimation(GoesBack);
			if (KeyBegins(3)) { Push(-3.0f, Boundless); }
			if (KeyBegins(0) && Dish() != nullptr) { Dish()->bCarried = false; }
			if (AnimationOver())
			{
				ChangeAnimation(0);
				Enter(1);
			}
			break;
		default: break;
		}
	}

	void FClassicCook::Feed()
	{
		FClassicPlayer& Diner = *Her();
		FClassicKitchen* const Menu = World.Kitchens->Kitchen();
		if (Part() == 0)
		{
			ClearsOther();
			if (Menu != nullptr) { Menu->DishPhase = 2; }
			FClassicDish* Made = Dish() != nullptr ? Dish() : MakeDish();
			Made->bCarried = false;
			Made->ShowPhase();
			Current ^= 1u;
			Enter(1);
			return;
		}
		if (Steps() < 2) { return; }
		const std::size_t Index = static_cast<std::size_t>(Recipe - ClassicRecipes(Own).data());
		const int32 Often = Flags.Word(ClassicRecipeEaten(Own, Index));
		const int32 Grows = Often == 0 ? 0 : TruncateToInt32(static_cast<float>((Often < 11 ? Often + 17 : 27) * Recipe->Grows) / 18.0f + 0.5f);
		Diner.Feed(Grows, Recipe->Mends, MostFed);
		ToLearn = Recipe->Experience;
		if (Recipe->Eats != 0 && World.Trophies != nullptr) { World.Trophies->Eat(); }
		if (Served == EServed::Ate)
		{
			SetState(ComesBack);
			return;
		}
		if (ToLearn != 0) { Diner.LearnsOfLife(std::exchange(ToLearn, 0)); }
		SetState(AsksMore);
	}

	void FClassicCook::Fetch()
	{
		enum : uint8 { Leaves, Returns, Halts, Hands };
		if (Served == EServed::Not && AsksCancel()) { FadesOut(EServed::Given); }
		if (Served != EServed::Not && IsDark())
		{
			SetState(Gives);
			return;
		}
		switch (Beat())
		{
		case Leaves: EnterBeat(Returns); break;
		case Returns:
			Face(-1.0f);
			Push(Pushes, MostPace);
			ChangeAnimation(Goes);
			if (Place[0] < StandsAfterGift) { EnterBeat(Halts); }
			break;
		case Halts:
			(void)Slow(0.3f);
			ChangeAnimation(StopsWithIt);
			if (AnimationOver())
			{
				Stop();
				EnterBeat(Hands);
			}
			break;
		case Hands:
			if (BeatBegins()) { Say(ServedLine.Voice, ServedLine.Message); }
			else if (!bSaying)
			{
				ChangeAnimation(Stands);
				SetState(Gives);
			}
			break;
		default: break;
		}
	}

	void FClassicCook::Give()
	{
		FClassicPlayer& Diner = *Her();
		if (Begins())
		{
			if (Served == EServed::Given) { Place[0] = StandsAfterGift; }
			else if (Served == EServed::Ate) { Place[0] = StandsAfterMeal; }
			Stop();
			Face(-1.0f);
			ChangeAnimation(Stands);
			if (World.Screen != nullptr) { World.Screen->To(Clear, 0); }
			if (const std::optional<FClassicCarried> Gift = Recipe->Gives != 0 ? FClassicCarried::Of(Recipe->Gives) : std::nullopt)
			{
				(void)Diner.Bags.Put(*Gift);
				if (Own == EClassicKitchen::Cafe)
				{
					if (const std::optional<FClassicCarried> Too = FClassicCarried::Of(CafeGivesToo)) { (void)Diner.Bags.Put(*Too); }
				}
			}
		}
		World.Kitchens->Say(Recipe->GivenLine);
		const FClassicPad& Pad = World.Kitchens->Pad();
		if (Pad.Pressed(EClassicButton::Cancel) || Pad.Pressed(EClassicButton::Take) || TellsGift <= Steps())
		{
			SetState(Served == EServed::Given ? ComesBack : AsksMore);
		}
	}

	void FClassicCook::SeeOff()
	{
		FClassicPlayer& Diner = *Her();
		if (Served == EServed::Not && AsksCancel()) { FadesOut(EServed::Leaves); }
		const bool bFaded = Served != EServed::Not && IsDark();
		if (bFaded) { Hushes(); }
		if (Begins())
		{
			World.Kitchens->CloseKitchen();
			Diner.Dine(7, Own);
			Say(Farewell.Voice, Farewell.Message);
		}
		else if (!bSaying) { ChangeAnimation(Stands); }
		if (bFaded || Diner.State() != ClassicDoes::Dines)
		{
			(void)World.Kitchens->LeaveByFirstWay();
			SetState(Done);
		}
	}
}
