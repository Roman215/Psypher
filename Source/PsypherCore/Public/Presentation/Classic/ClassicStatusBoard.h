#pragma once

#include "Presentation/Classic/ClassicFigures.h"
#include "Presentation/Classic/ClassicPanels.h"
#include "Simulation/Classic/ClassicActor.h"

#include <array>
#include <string>
#include <vector>

namespace Psypher::Simulation
{
	class FClassicPad;
	class FClassicPlayer;
}

namespace Psypher::Presentation
{
	/**
	 * The board that tells how the one who is played stands: her levels and what is left to the next, her life and what her stone
	 * holds, how long she has been played, her coins, and what she wears, all beside herself. It slides in from the left and out
	 * again; nothing changes behind it but the time.
	 */
	class FClassicStatusBoard
	{
	public:
		struct FWhose
		{
			Simulation::FClassicPlayer& Her;
			/** By the book that is her own; what she had over from her battles. */
			int32 Book = 0, Over = 0;
			/** The steps she has been played, which go on (null: they are not told). */
			const uint64* Steps = nullptr;
		};

		/** `InThings`: the art of what she wears and of her coins. */
		PSYPHERCORE_API FClassicStatusBoard(const FClassicPen& InPen, const Simulation::FClassicArt& InThings, const FWhose& Whose);

		PSYPHERCORE_API void Step(const Simulation::FClassicPad& Pad);
		PSYPHERCORE_API void Draw(FDisplayList& List);

		/** All behind it stands still: from the moment it begins to come. */
		bool HoldsAll() const { return Phase != EPhase::Waits; }
		bool IsOpen() const { return Phase == EPhase::Open; }
		bool IsGone() const { return Phase == EPhase::Gone; }
		/** What its numbers say, one after another; and what she wears (it is nothing: empty). */
		PSYPHERCORE_API std::vector<std::string> Told() const;
		const std::string& Wears() const { return Worn; }

	private:
		enum class EPhase : uint8 { Waits, Comes, Open, Goes, Gone };
		static constexpr std::size_t Coins = 5;

		void Enter(EPhase Next);
		void Tell(float X, float Y, std::string_view Text, float Size);
		void TellTime();

		FClassicPen Pen;
		Simulation::FClassicArt Things;
		const uint64* Steps;
		EPhase Phase = EPhase::Waits;
		/** The steps it has been in its phase, and how far to the side it is. */
		int32 Taken = 0;
		float Aside = 0.0f;

		Simulation::FSprite Ground, Name;
		std::array<Simulation::FClassicPicture, Coins> CoinsShown;
		/** She herself as she stands, and how much higher she is. */
		Simulation::FClassicPicture Herself;
		Simulation::FClassicArt HerArt;
		int32 Stands = 0;
		float Higher = 0.0f;
		/** What she wears, how it looks (none: -1), and its name. */
		Simulation::FClassicPicture Thing;
		int32 ThingLooks = -1;
		std::string Worn;
		FClassicPen::FWords Words;

		struct FLine
		{
			std::array<float, 2> At;
			FClassicFigures Figures;
		};
		std::vector<FLine> Lines;
		std::size_t TimeLine = 0;
	};
}
