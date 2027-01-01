#pragma once

#include "CoreMinimal.h"
#include "Presentation/FramePlan.h"

/** What the core's plan of a frame holds, as the engine's shaders and passes take it. */
inline FVector4f NumbersOf(const Psypher::Presentation::FNumbers4& From) { return FVector4f(From[0], From[1], From[2], From[3]); }
inline FIntRect RectOf(const Psypher::Presentation::FPixelBox& Box) { return FIntRect(Box.Left, Box.Top, Box.Right, Box.Bottom); }
