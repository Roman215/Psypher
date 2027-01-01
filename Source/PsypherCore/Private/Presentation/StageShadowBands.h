#pragma once

#include "Presentation/DisplayList.h"
#include "Presentation/StageShadow.h"

namespace Psypher::Presentation::StageShadow
{
	using FColumn = std::array<FShapeVertex, 4>;

	void QueueBands(FDisplayList& List, std::span<FColumn> Columns, const Simulation::FMatrix44& Matrix,
		const FStageShadowMaterial& Material, bool Fade);
	void QueueJoinedBands(FDisplayList& List, const FColumn& Left, const FColumn& Right,
		const FStageShadowFloor& Floor, const Simulation::FMatrix44& Matrix, const FStageShadowMaterial& Material);
}
