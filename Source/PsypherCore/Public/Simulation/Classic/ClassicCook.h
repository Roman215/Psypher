#pragma once

#include "Simulation/Classic/ClassicActor.h"
#include "Simulation/Classic/ClassicCast.h"

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

namespace Psypher::Simulation
{
	class FClassicBags;
	class FClassicFlags;
	class FClassicPlayer;
	struct FClassicCarried;

	/** The two kitchens there are: the restaurant's and the café's. */
	enum class EClassicKitchen : uint8 { Restaurant, Cafe };

	/** A recipe of a kitchen's menu. */
	struct FClassicRecipe
	{
		/** What is given in its place and put in her bags (none: 0). */
		uint16 Gives;
		/** The recipe item that teaches it once she comes in with it, and the one that eating it often enough teaches (none: 0). */
		uint16 TaughtBy;
		uint16 Teaches;
		/** How she eats it: not at all (0), or in one of three ways. */
		uint8 Eats;
		/** The recipe (by its place, from 1) that teaches this one once it has been eaten so often (none: 0). */
		uint8 After;
		int16 Often;
		/** The life it mends; what it adds to the most of hers for good, by how often she has had it; the life's experience in it. */
		int16 Mends;
		int16 Grows;
		int16 Experience;
		/** Its name, the line told as what it gives is given, and its picture on the menu. */
		int16 Name;
		int16 GivenLine;
		int16 Picture;
		/** The dish as it is served, half eaten and eaten (none: -1). */
		std::array<int16, 3> Dishes;
		/** What it takes: items, and a coin of a kind for each of those (none: 0). */
		std::array<uint16, 6> Takes;
	};

	/** What one of the kitchens' actors is drawn from, by the name a script makes it under. */
	struct FClassicCookeryArt
	{
		std::string_view Name;
		FClassicArtFiles Art;
	};

	/** A kitchen's recipes, in the order of its menu. */
	PSYPHERCORE_API std::span<const FClassicRecipe> ClassicRecipes(EClassicKitchen Kitchen);
	/** What one of the kitchens' actors is drawn from (none of that name: null). */
	PSYPHERCORE_API const FClassicArtFiles* FindClassicCookeryArt(std::string_view Name);
	/** The bit that says a recipe was learnt, and the word that counts how often it was eaten. */
	PSYPHERCORE_API int32 ClassicRecipeLearnt(EClassicKitchen Kitchen, std::size_t Recipe);
	PSYPHERCORE_API int32 ClassicRecipeEaten(EClassicKitchen Kitchen, std::size_t Recipe);
	/** She may have a recipe: nothing teaches it, or it was learnt. */
	PSYPHERCORE_API bool KnowsClassicRecipe(const FClassicFlags& Flags, EClassicKitchen Kitchen, std::size_t Recipe);
	/** One of an item in her bags, no less than whole (none: null). */
	PSYPHERCORE_API const FClassicCarried* FindWholeClassicItem(const FClassicBags& Bags, uint16 Item);

	/** Where a kitchen's menu was left, for the next time it opens while she is there. */
	struct FClassicKitchenKept
	{
		int32 Page = 0;
		int32 Row = 0;
	};

	/** A dish a cook brings: carried in the cook's hand or on the table, served, half eaten or eaten as the menu has it. */
	class PSYPHERCORE_API FClassicDish final : public FClassicActor
	{
	public:
		FClassicDish(FClassicWorld& InWorld, EClassicKitchen InKitchen);

		/** What it is (none: it is not seen). */
		const FClassicRecipe* Recipe = nullptr;
		/** Who carries it (nobody: null), and whether it is in their hand still. */
		const FClassicActor* Carrier = nullptr;
		bool bCarried = false;
		/** It goes once it is eaten. */
		bool bGoes = false;

		/** Served, half eaten, eaten: as the menu has it, and drawn so. */
		int32 Phase() const { return Eaten; }
		void ShowPhase();

	protected:
		void Act() override;

	private:
		EClassicKitchen Kitchen;
		int32 Eaten = 0;
	};

	/** The table of a kitchen's room, and the café's chair, which takes the looks of who sits on it. */
	class PSYPHERCORE_API FClassicFurniture final : public FClassicActor
	{
	public:
		/** `bChair`: it is the café's chair, not a table; `bOwnLayer`: it keeps the layer it was made on until somebody is played. */
		FClassicFurniture(FClassicWorld& InWorld, bool bInChair, bool bInOwnLayer);

	protected:
		void Act() override;

	private:
		bool bChair;
		bool bOwnLayer;
	};

	/**
	 * The cook of a kitchen: greets her as she sits down, teaches what she has learnt, shows the menu, goes off to cook what
	 * she chose and brings it, or what it gives; once she has eaten asks whether she will have more, and sees her off.
	 */
	class PSYPHERCORE_API FClassicCook final : public FClassicActor
	{
	public:
		/** What it does, by the game's own numbers. */
		enum EDoes : uint8
		{
			Greets = 0,
			ComesBack = 1,
			Offers = 2,
			Cooks = 3,
			Feeds = 4,
			Fetches = 5,
			Gives = 6,
			AsksMore = 7,
			AsksToLeave = 8,
			SeesOff = 9,
			Done = 10
		};
		/** How she was served: not yet, a dish eaten, a thing given, and she leaves. */
		enum class EServed : uint8 { Not, Ate, Given, Leaves };

		FClassicCook(FClassicWorld& InWorld, FClassicFlags& InFlags, EClassicKitchen InKitchen);

		EClassicKitchen Kitchen() const { return Own; }
		/** What she chose (none yet: null), and the dish of it there is (none: null). */
		const FClassicRecipe* Chosen() const { return Recipe; }
		FClassicDish* Dish() const { return Dishes[Current]; }
		/** It is still saying something, as its voice lasts. */
		bool IsSaying() const { return bSaying; }

	protected:
		void Act() override;

	private:
		/** Its voice and the words said with it, in a balloon so far aside from it; it shows that it talks unless told. */
		void Say(int32 Voice, int32 Message, float Off = -100.0f, bool bTalks = true);
		void Speaks();
		/** Its voice stops, and what it says goes. */
		void Hushes();
		/** Turned that way by an animation; true once it is. */
		bool TurnsWith(float Towards, int32 Turning);
		/** The camera stays still, from now on as it is told. */
		void HoldsCamera(std::optional<float> X);
		FClassicPlayer* Her() const;
		/** What is learnt as she comes in: recipes by the recipe items she brings, and by what she has eaten often enough. */
		bool TeachesBrought();
		bool TeachesEaten();
		/** A dish made in the link in use, carried by it (none was made: null). */
		FClassicDish* MakeDish();
		/** The other link's dish goes. */
		void ClearsOther();
		bool AsksCancel() const;
		void FadesOut(EServed How);
		bool IsDark() const;

		void Greet();
		void ComeBack();
		void Offer();
		void Cook();
		void Feed();
		void Fetch();
		void Give();
		void SeeOff();

		FClassicFlags& Flags;
		EClassicKitchen Own;
		FClassicKitchenKept Kept;
		const FClassicRecipe* Recipe = nullptr;
		std::array<FClassicDish*, 2> Dishes{};
		std::size_t Current = 0;
		EServed Served = EServed::Not;
		/** The life's experience still to be learnt from the last meal. */
		int32 ToLearn = 0;
		/** Its voice is asked for, its words not yet said; and it says them still. */
		bool bVoiceAsked = false;
		bool bSaying = false;
		int32 Words = 0;
		FPoint WordsAt{};
	};

	/** One of the kitchens' actors by the name a script makes it under, with its number (none of that name: null). */
	PSYPHERCORE_API std::unique_ptr<FClassicActor> MakeClassicCookery(FClassicWorld& World, FClassicFlags& Flags, std::string_view Name,
		int32 Number);
}
