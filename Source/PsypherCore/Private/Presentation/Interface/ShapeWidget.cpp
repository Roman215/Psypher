#include "Presentation/Interface/ShapeWidget.h"

#include "Presentation/DisplayList.h"
#include "Presentation/ShapeDraw.h"

#include <array>

namespace Psypher::Presentation
{
	void FBoxWidget::DrawOwn(FDisplayList& List, const FPlaced& At)
	{
		const std::array<float, 2> Half{Size[0] * 0.5f, Size[1] * 0.5f};
		const std::array<FShapeVertex, 2> Corners{
			FShapeVertex{{-Half[0], -Half[1], 0.0f}, Colour.Now}, FShapeVertex{{Half[0], Half[1], 0.0f}, Colour.Now}};
		FShapeDrawItem Item;
		Item.World = At.World;
		Item.Kind = static_cast<uint32>(EShapeKind::Rectangles);
		Item.Vertices = Corners;
		List.Queue(static_cast<uint32>(At.View), At.Layer, 0, Item);
	}

	void FPictureWidget::DrawOwn(FDisplayList& List, const FPlaced& At)
	{
		const std::array<float, 2> Half{Size[0] * 0.5f, Size[1] * 0.5f};
		const std::array<FShapeVertex, 2> Corners{
			FShapeVertex{{-Half[0], -Half[1], 0.0f}, At.Colour, {0.0f, 0.0f}}, FShapeVertex{{Half[0], Half[1], 0.0f}, At.Colour, Texels}};
		FShapeDrawItem Item;
		Item.World = At.World;
		Item.Kind = static_cast<uint32>(EShapeKind::Rectangles);
		Item.Flags = ShapeDrawFlags::Bilinear;
		Item.Blend = Blend;
		Item.Vertices = Corners;
		Item.Texture = FTextureReference{Picture, Index};
		List.Queue(static_cast<uint32>(At.View), At.Layer, 0, Item);
	}
}
