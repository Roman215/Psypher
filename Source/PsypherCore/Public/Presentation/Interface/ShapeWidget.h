#pragma once

#include "Presentation/Interface/Widget.h"

namespace Psypher::Presentation
{
	/** A part that is a filled box about its place, in its own colour whatever its carrier's. */
	class FBoxWidget final : public FWidget
	{
	public:
		explicit FBoxWidget(const std::array<float, 2>& InSize) : Size(InSize) {}

		std::array<float, 2> Size;

	protected:
		PSYPHERCORE_API void DrawOwn(FDisplayList& List, const FPlaced& At) override;
	};

	/** A picture as it is laid out for the screen, of so many texels, drawn over a box about its place. */
	class FPictureWidget final : public FWidget
	{
	public:
		explicit FPictureWidget(const std::array<float, 2>& InSize) : Size(InSize) {}

		std::array<float, 2> Size;
		std::array<float, 2> Texels{1920.0f, 1080.0f};
		/** How it is laid over what is drawn: 0 over it, 1 added to it. */
		int32 Blend = 0;
		/** The scene's set it is out of, and which texture of it. */
		uint32 Picture = 0;
		int32 Index = 0;

	protected:
		PSYPHERCORE_API void DrawOwn(FDisplayList& List, const FPlaced& At) override;
	};
}
