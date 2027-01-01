#pragma once

#include <optional>

namespace Psypher::Simulation
{
	/** What the picture shows of an area: the place in its middle across, and how far it goes on the screen, in the units of a view at its
	 * own scale. The game is played by the view the original has, which a wider picture shows more beside. */
	struct FClassicSight
	{
		static constexpr float Usual = 800.0f;
		float X = 0.0f, Across = Usual;
	};

	/** A picture that goes with the view: where the view is far off all at once, the picture goes on as it went and comes up with it within a
	 * moment. What is played knows the view alone. */
	class FClassicGlide
	{
	public:
		/** The view is there across, a step on, and shows the area so large; places go round so far (0: they do not). `bGlides`: else it is cut
		 * to where it goes at once. */
		PSYPHERCORE_API void Step(float Place, float Width, float Zoom, bool bGlides);
		/** Nothing is seen, or nothing glides. */
		void Rest() { *this = {}; }
		/** How far the picture's middle still is from the view's. */
		float Aside() const { return Behind; }

	private:
		std::optional<float> Last;
		float Behind = 0.0f, Pace = 0.0f;
		/** How far the view went on the screen in a step as it goes, and how far in the last one. */
		float Goes = 0.0f, Went = 0.0f;
	};
}
