#pragma once

#include "Simulation/Classic/ClassicActor.h"
#include "Simulation/Classic/ClassicItems.h"

#include <array>
#include <optional>
#include <string_view>

namespace Psypher::Simulation
{
	class FClassicFlags;
	class FClassicItem;
	class FClassicLessons;
	class FClassicWorld;

	/** What a phial mixed with another thing makes: a phial of another number, or a mix by a recipe she knows. */
	struct FClassicMixed
	{
		FClassicCarried Made;
		/** The number in the phial made (a mix: -1); the mix's letter from 0 (a phial: -1), and the degree it is made at. */
		int32 Number = -1;
		int32 Letter = -1;
		int32 Degree = 0;
	};

	/** What two things mixed make (none: the first is no phial, or they do not mix). Two phials always mix: only numbers that a
	 * lesson bars keep them apart, and then two of one number as well. */
	PSYPHERCORE_API std::optional<FClassicMixed> MixClassic(const FClassicCarried& Phial, const FClassicCarried& With, const FClassicFlags& Flags,
		const FClassicLessons* Lessons = nullptr);

	/**
	 * Where she mixes, beside her hand on the screen: the phial she took stands at one side of it and what she takes next in its
	 * middle, and the two go into what they make. That is held unseen beside it until it has closed, and falls into the world then.
	 * Its drawings set its time.
	 */
	class PSYPHERCORE_API FClassicMixing
	{
	public:
		using FPoint = std::array<float, 2>;
		/** Its frame comes; the first thing comes into it; what would be made is shown; they mix; its frame goes; it is gone. Each
		 * goes on into the next in the same step. */
		enum class EState : uint8 { Opens, Holds, Comes, Shows, Mixes, Closes, Gone };
		/** A thing it holds, the bag and the place it was taken from, and how far off its place it is drawn: the first comes out of
		 * the middle. Mixed, it is no longer drawn. */
		struct FHeld
		{
			FClassicCarried What;
			std::size_t Bag = 0, Place = 0;
			float Off = 0.0f;
			bool bMixed = false;
		};
		/** Its drawings: the frame; what shows that things are held; what the numbers stand on; what shows the mixing. */
		struct FPictures
		{
			FClassicPicture Frame;
			std::optional<FClassicPicture> Holding, Telling, Mixing;
		};

		/** At a place on the screen from its middle, opening to her left or right. */
		FClassicMixing(FClassicWorld& InWorld, const FPoint& InAt, bool bInLeft);

		/** The chosen thing of the open bag taken out to be held: first the phial, then what goes with it. */
		void Hold(std::size_t Which, FClassicBags& Bags, bool bPlacesKept);
		/** What lies before her (nothing: null): its number is shown. */
		void Before(const FClassicCarried* What);
		/** It mixes what it holds into what they make. */
		void Mix(const FClassicMixed& With);
		/** What it holds goes back into the bags, and it closes. */
		void PutBack(FClassicBags& Bags, bool bPlacesKept);
		/** A step: where it is now if it follows her hand (it does not: it stays), and the layer that what is made comes down on. */
		void Step(const FClassicFlags& Flags, const std::optional<FPoint>& Follows, uint8 Layer);

		EState Now() const { return State; }
		bool IsGone() const { return State == EState::Gone; }
		const FPoint& Place() const { return At; }
		bool IsLeft() const { return bLeft; }
		/** Where the first thing stands from its place. */
		static float FirstAt(bool bLeft);
		const std::array<std::optional<FHeld>, 2>& Holds() const { return Held; }
		const FPictures& Pictures() const { return Drawn; }
		/** The two numbers shown (none: -1), the first a mix's letter instead where Letters says so; and whether they are seen. */
		const std::array<int32, 2>& Figures() const { return Told; }
		bool TellsLetter() const { return bLetter; }
		bool TellsFigures() const { return bTells; }

	private:
		void Run(const FClassicFlags& Flags, uint8 Layer);
		void Shows(const FClassicFlags& Flags);
		/** It stands at its side, unseen. */
		void HoldsMade();
		/** The frame's drawing, of those to her right and to her left. */
		void ChangeFrame(const std::array<std::string_view, 2>& Sides);
		FClassicPicture& Made(std::optional<FClassicPicture>& Picture, std::string_view Animation) const;

		FClassicWorld& World;
		EState State = EState::Opens;
		bool bEntered = false;
		FPoint At;
		bool bLeft;
		FPictures Drawn;
		std::array<std::optional<FHeld>, 2> Held;
		std::optional<FClassicCarried> Seen;
		std::array<int32, 2> Told{-1, -1};
		bool bLetter = false;
		bool bTells = true;
		/** The numbers stay as they are once it mixes. */
		bool bTold = false;
		std::optional<FClassicMixed> Into;
		/** It has mixed what it held (the drawing of its mixing has come to its mark). */
		bool bMixed = false;
		FClassicItem* Product = nullptr;
	};
}
