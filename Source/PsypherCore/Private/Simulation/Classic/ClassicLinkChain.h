#pragma once

#include "Simulation/Classic/ClassicCharacter.h"

#include <array>
#include <memory>
#include <vector>

namespace Psypher::Simulation
{
	/**
	 * The chain Velvet lets out of her hand: link by link, each turned to the next foe before her, and back again. It strikes as
	 * she does, and hangs from her hand as she is drawn.
	 */
	class FClassicLinkChain final : public FClassicActor
	{
	public:
		enum EDoes : uint8 { Hangs, GoesOut, ComesBack };
		static constexpr std::size_t MostLinks = 0x20;
		/** The state of hers it is out in; in any other it is gone. */
		static constexpr uint8 WhileShe = 8;

		FClassicLinkChain(FClassicWorld& InWorld, FClassicCharacter& InHer, std::weak_ptr<const void> InPresence, const FClassicArt& Art);

		bool IsFull() const { return MostLinks <= Links.size(); }
		bool IsIn() const { return Links.empty(); }
		/** Where its last link is (it is in: none). */
		std::optional<FPoint> Tip() const { return IsIn() ? std::nullopt : std::optional(Links.back().At); }
		/** Her hand is there as she is drawn. */
		void MovesWith(const FPoint& Hand);

	private:
		using FCorners = std::array<FPoint, 4>;
		struct FLink
		{
			FPoint At{};
			float Angle = 0.0f;
			/** It is a short one: half as long. */
			bool bShort = false;
			/** Where it lies, and the tip it has as the last of them. */
			FCorners Box{}, Tip{};
		};

		void Act() override;
		void Prepare(bool bHeld) override;

		void Grows();
		/** Another link straight on; true once it is by the goal, or there is room for no other. */
		bool GoesStraight();
		/** The same, turned to the goal. */
		bool TurnsToGoal(const FPoint& Goal);
		void FindGoals();
		void ForgetGoals();
		void Lays();
		bool IsNearGoal(const FPoint& At, const FPoint& Goal) const;

		FClassicCharacter& Her;
		/** She is there still. */
		std::weak_ptr<const void> Presence;
		std::vector<FLink> Links;
		/** Where it is to go one after another, and how many of them it has reached; whom they are of, each once. */
		std::vector<FPoint> Goals;
		std::size_t Reached = 0;
		std::vector<const FClassicActor*> Met;
		/** Links still to go straight on. */
		int32 GoesOnFor = 0;
	};
}
