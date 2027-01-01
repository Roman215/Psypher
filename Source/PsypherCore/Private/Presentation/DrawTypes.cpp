#include "Presentation/DrawTypes.h"

namespace Psypher::Presentation
{
	std::array<float, 16> ClipTransform(const Simulation::FMatrix44& World, const FDrawView& View)
	{
		const Simulation::FMatrix44 Product = Simulation::Multiply(World, View.Clip);
		std::array<float, 16> Transform{};
		for (std::size_t Row = 0; Row < 4; ++Row)
		{
			for (std::size_t Column = 0; Column < 4; ++Column)
			{
				Transform[4 * Column + Row] = Product.Rows[Row][Column];
			}
		}
		return Transform;
	}
}
