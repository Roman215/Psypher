#include "Presentation/Classic/ClassicKitchenView.h"

#include "Presentation/SpriteSubmission.h"
#include "Presentation/ViewDraw.h"
#include "Simulation/Classic/ClassicFlags.h"

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		/** The views it is drawn in: the menu, and the ingredients over it. */
		constexpr uint32 MenuView = 0x3B, IngredientsView = 0x3C;
		/** Its animations: the restaurant's ground and the café's, the heading; the pages, and the page, from their firsts. */
		constexpr int32 RestaurantGround = 6, CafeGround = 5, Heading = 7, FirstPages = 0x15, FirstPage = 0x1F;
		/** The marks of an ingredient she has and of one she has not. */
		constexpr int32 HasMark = 0xF, LacksMark = 0x12;
		/** All is drawn so far right on the wide screen; the rows are so far apart; one not known is so faint. */
		constexpr float Wide = 100.0f, RowsApart = 30.0f;
		constexpr uint8 Faint = 0x30;
	}

	bool FClassicKitchenView::IsPointerOver(int32 Animation) const
	{
		return Pointer.Sprite.Set == nullptr || (Pointer.Sprite.Animation == Animation && Pointer.Over());
	}

	void FClassicKitchenView::Show(FDisplayList& List, FClassicPicture& Picture, int32 Animation, const FPoint& At, uint32 View, uint8 Alpha)
	{
		if (Picture.Sprite.Set == nullptr) { Picture.Use(Art); }
		Picture.Change(Animation);
		Picture.Sprite.Matrix = FMatrix44::Identity();
		Picture.Sprite.Matrix.Rows[3] = {At[0], At[1], 0.0f, 1.0f};
		Picture.Sprite.DisplayList = static_cast<uint8>(View);
		Picture.Sprite.Colours[0] = {255, 255, 255, Alpha};
		Picture.Pose(false);
		QueueSpriteDraws(List, Picture.Sprite, Picture.Look, Picture.Picture);
	}

	void FClassicKitchenView::Draw(FDisplayList& List, const FClassicKitchen& Kitchen, const FClassicFlags& Flags)
	{
		if (Art.Animations == nullptr || Kitchen.IsGone()) { return; }
		FMatrix44 Slid = FMatrix44::Identity();
		Slid.Rows[3] = {Kitchen.Slide(), 0.0f, 0.0f, 1.0f};
		SetView(List.Settings[MenuView], Slid);
		SetView(List.Settings[IngredientsView], Slid);

		Show(List, Ground, Kitchen.Kitchen() == EClassicKitchen::Cafe ? CafeGround : RestaurantGround, {Wide, 0.0f}, MenuView);
		for (std::size_t Row = 0; Row < Rows; ++Row)
		{
			const FClassicRecipe* const Of = Kitchen.RecipeOf(static_cast<int32>(Row));
			if (Of == nullptr) { break; }
			const bool bKnown = KnowsClassicRecipe(Flags, Kitchen.Kitchen(), static_cast<std::size_t>(Kitchen.First()) + Row);
			Show(List, Pictures[Row], Of->Picture, {Wide, RowsApart * static_cast<float>(Row)}, MenuView, bKnown ? 255 : Faint);
		}
		Show(List, Pointer, Kitchen.Pointer(), {Wide, RowsApart * static_cast<float>(Kitchen.Row())}, MenuView);
		Show(List, Page, FirstPage + Kitchen.Page(), {Wide, 0.0f}, MenuView);
		Show(List, Pages, FirstPages + Kitchen.Pages(), {Wide, 0.0f}, MenuView);
		Show(List, Recipe, Heading, {Wide, 0.0f}, MenuView);
		const auto& Ingredients = Kitchen.Ingredients();
		for (std::size_t Slot = 0; Slot < Ingredients.size(); ++Slot)
		{
			const FClassicKitchen::FIngredient& Each = Ingredients[Slot];
			if (Each.Mark == FClassicKitchen::EMark::None) { continue; }
			Show(List, Marks[Slot], Each.Mark == FClassicKitchen::EMark::Has ? HasMark : LacksMark, Each.At, IngredientsView);
		}
	}
}
