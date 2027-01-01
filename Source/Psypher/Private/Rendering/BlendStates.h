#pragma once

#include "CoreMinimal.h"
#include "RHIFwd.h"

/** The GPU's state for one of the framework's blend modes (Psypher::Presentation::BlendForMode): colour, then alpha. */
FRHIBlendState* BlendStateOf(int32 Mode);

/** The states of a text's and a shape's blend: over, adding, subtracting (a shape's alpha the other way round); any
 * other mode blends every factor to zero. */
FRHIBlendState* TextBlendState(int32 Mode);
FRHIBlendState* ShapeBlendState(int32 Mode);
