#pragma once

#include "Simulation/Classic/ClassicActor.h"
#include "Simulation/Classic/ClassicKitchen.h"

#include <array>

namespace Psypher::Simulation { class FClassicFlags; }

namespace Psypher::Presentation
{
	class FDisplayList;

	/**
	 * A kitchen's menu as it is drawn: its ground, each row's picture (faded while it is not known), the pointer, the page and
	 * the pages, and whether she has each ingredient shown. It slides with the menu. It tells the menu what only its drawing knows.
	 */
	class FClassicKitchenView final : public Simulation::IClassicKitchenLooks
	{
	public:
		/** `InArt`: the menu's own art. */
		PSYPHERCORE_API explicit FClassicKitchenView(const Simulation::FClassicArt& InArt) : Art(InArt) {}

		PSYPHERCORE_API void Draw(FDisplayList& List, const Simulation::FClassicKitchen& Kitchen, const Simulation::FClassicFlags& Flags);
		bool IsPointerOver(int32 Animation) const override;

	private:
		using FPoint = std::array<float, 2>;
		static constexpr std::size_t Rows = static_cast<std::size_t>(Simulation::FClassicKitchen::Rows);

		void Show(FDisplayList& List, Simulation::FClassicPicture& Picture, int32 Animation, const FPoint& At, uint32 View, uint8 Alpha = 255);

		Simulation::FClassicArt Art;
		Simulation::FClassicPicture Ground, Recipe, Pointer, Pages, Page;
		std::array<Simulation::FClassicPicture, Rows> Pictures, Marks;
	};
}
