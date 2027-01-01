#include "Formats/PictureOpacity.h"

#include "Formats/BlockPixels.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	namespace
	{
		/** The pixels a square goes across and down: a block, the least that is stored together. */
		constexpr int32 SquareSide = 4;

		constexpr int32 SquaresOver(int32 Pixels) { return (Pixels + SquareSide - 1) / SquareSide; }

		/** The squares a read touches one way, the last too: past an edge of the picture it goes on at the other, so there may be two runs. */
		struct FTouched
		{
			struct FRun
			{
				int32 First = 0, Last = 0;
			};
			std::array<FRun, 2> Runs;
			std::size_t Count = 0;

			FTouched(float From, float To, int32 Pixels)
			{
				const float Size = static_cast<float>(Pixels);
				int32 First = static_cast<int32>(std::floor(From * Size)) - 1, Last = static_cast<int32>(std::floor(To * Size)) + 1;
				if (Pixels <= Last - First)
				{
					First = 0;
					Last = Pixels - 1;
				}
				if (First < 0 || Pixels <= Last)
				{
					const int32 Within = (First % Pixels + Pixels) % Pixels;
					Last += Within - First;
					First = Within;
				}
				Add(First, std::min(Last, Pixels - 1));
				if (Pixels <= Last) { Add(0, Last - Pixels); }
			}

		private:
			void Add(int32 First, int32 Last) { Runs[Count++] = {First / SquareSide, Last / SquareSide}; }
		};
	}

	FPictureOpacity::FPictureOpacity(const FTexture& Given)
	{
		const FTexture& Texture = Given.Instead ? *Given.Instead : Given;
		const std::size_t Across = LevelElements(Texture.Format, Texture.Width, 0), Down = LevelElements(Texture.Format, Texture.Height, 0);
		const std::size_t Size = ElementBytes(Texture.Format), Pixels = ElementPixels(Texture.Format);
		if (Texture.Levels.empty() || Texture.Width == 0 || Texture.Height == 0 || Texture.Levels.front().size() < Across * Down * Size)
		{
			return;
		}
		Width = static_cast<int32>(Texture.Width);
		Height = static_cast<int32>(Texture.Height);
		const std::span<const uint8> Stored = Texture.Levels.front();
		Columns = SquaresOver(Width);
		const std::size_t Over = static_cast<std::size_t>(Columns), Rows = static_cast<std::size_t>(SquaresOver(Height));
		Opaque.assign(Over * Rows, 1);
		for (std::size_t Row = 0; Row < Down; ++Row)
		{
			for (std::size_t Column = 0; Column < Across; ++Column)
			{
				uint8& Square = Opaque[Row * Pixels / SquareSide * Over + Column * Pixels / SquareSide];
				if (Square != 0 && !IsElementOpaque(Texture.Format, Stored.subspan((Row * Across + Column) * Size, Size))) { Square = 0; }
			}
		}
		for (std::size_t Row = Rows - 1; 0 < Row--;)
		{
			uint8* const Here = &Opaque[Row * Over];
			const uint8* const Below = Here + Over;
			for (std::size_t Column = Over - 1; 0 < Column--;)
			{
				if (Here[Column] != 0) { Here[Column] = static_cast<uint8>(std::min(1 + std::min({Here[Column + 1], Below[Column], Below[Column + 1]}), 0xFF)); }
			}
		}
	}

	bool FPictureOpacity::IsOpaque(const std::array<float, 4>& Edges) const
	{
		// Past these no whole number holds a pixel's place for certain.
		constexpr float Farthest = 1024.0f;
		if (Opaque.empty() || !std::ranges::all_of(Edges, [](float Edge) { return std::fabs(Edge) < Farthest; }))
		{
			return false;
		}
		const FTouched Across(Edges[0], Edges[2], Width), Down(Edges[1], Edges[3], Height);
		for (std::size_t Row = 0; Row < Down.Count; ++Row)
		{
			for (std::size_t Column = 0; Column < Across.Count; ++Column)
			{
				if (!AreOpaque(Across.Runs[Column].First, Down.Runs[Row].First, Across.Runs[Column].Last, Down.Runs[Row].Last))
				{
					return false;
				}
			}
		}
		return true;
	}

	bool FPictureOpacity::AreOpaque(int32 Left, int32 Top, int32 Right, int32 Bottom) const
	{
		// As few as cover them all, the last of a way laid back over the one before it.
		const int32 Side = std::min({Right - Left + 1, Bottom - Top + 1, 0xFF});
		for (int32 Row = Top; Row <= Bottom; Row += Side)
		{
			for (int32 Column = Left; Column <= Right; Column += Side)
			{
				const int32 Square = std::min(Row, Bottom - Side + 1) * Columns + std::min(Column, Right - Side + 1);
				if (Opaque[static_cast<std::size_t>(Square)] < Side)
				{
					return false;
				}
			}
		}
		return true;
	}
}
