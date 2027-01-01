#include "Presentation/GroupBuffer.h"

namespace Psypher::Presentation
{
	namespace
	{
		constexpr float ByteScale = 0.003921569f;
		/** The window the clear's corners are pixels of: the PS4's buffers', whatever the screen's size. */
		constexpr std::array<float, 2> ClearWindow = {1920.0f, 1080.0f};

		/** The box's corners in the clip space and in the surface read, as the framework computes each. */
		std::array<FGroupVertex, 4> BoxQuad(const std::array<int16, 4>& Box, float ScreenWidth, float ScreenHeight,
			FTextureSize Surface)
		{
			const float AcrossScale = 1.0f / static_cast<float>(Surface.Width);
			const float DownScale = 1.0f / static_cast<float>(Surface.Height);
			const float HalfWidth = ScreenWidth * 0.5f;
			const float HalfHeight = ScreenHeight * 0.5f;
			const float AcrossClip = 1.0f / HalfWidth;
			const float DownClip = 1.0f / HalfHeight;
			const auto [Left, Top, Right, Bottom] = Box;
			const float X0 = (static_cast<float>(Left) - HalfWidth) * AcrossClip;
			const float Y0 = -((static_cast<float>(Top) - HalfHeight) * DownClip);
			const float X1 = (static_cast<float>(Right) - HalfWidth) * AcrossClip;
			const float Y1 = -((static_cast<float>(Bottom) - HalfHeight) * DownClip);
			const float U0 = AcrossScale * static_cast<float>(Left);
			const float U1 = AcrossScale * static_cast<float>(Right);
			const float V0 = DownScale * static_cast<float>(Top);
			const float V1 = DownScale * static_cast<float>(Bottom);
			return {{{{X0, Y0}, {U0, V0}}, {{X1, Y0}, {U1, V0}}, {{X1, Y1}, {U1, V1}}, {{X0, Y1}, {U0, V1}}}};
		}
	}

	FGroupClear BeginGroupAdding(const std::array<int16, 4>& Box)
	{
		const auto [Left, Top, Right, Bottom] = Box;
		const float X0 = static_cast<float>(Left);
		const float Y0 = static_cast<float>(Top);
		const float X1 = static_cast<float>(Right);
		const float Y1 = static_cast<float>(Bottom);
		return {{{{X0, Y0}, {X1, Y0}, {X1, Y1}, {X0, Y1}}}, ClearWindow};
	}

	FGroupCopy BeginGroupOver(const std::array<int16, 4>& Box, float ScreenWidth, float ScreenHeight, FTextureSize Scene)
	{
		return {BoxQuad(Box, ScreenWidth, ScreenHeight, Scene)};
	}

	FGroupLay EndGroup(const std::array<int16, 4>& Box, uint8 Alpha, int32 Blend, float ScreenWidth, float ScreenHeight,
		FTextureSize Buffer)
	{
		return {BoxQuad(Box, ScreenWidth, ScreenHeight, Buffer), static_cast<float>(Alpha) * ByteScale,
			BlendForMode(Blend)};
	}
}
