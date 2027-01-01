#include "Games/GameFiles.h"
#include "Games/RefinedSpriteResource.h"
#include "Games/RefinedStageScene.h"

namespace Psypher
{
	FRefinedStageScene::FOutfit FRefinedStageScene::ReadHerDress(const FGameFiles& Files)
	{
		const auto AssetsOf = [](int32 Form)
		{
			FCharacterFields Fields;
			Fields.ObjType = 2;
			Fields.VariType = Form;
			return RefinedActorAssets(Fields);
		};
		const FRefinedActorAssets *const Hers = AssetsOf(PlayerCharacter::Gwendolyn), *const AtHome = AssetsOf(PlayerCharacter::GwendolynInDress);
		const auto Armour = Animations.Load(Files, *Hers, EKept::ForScene);
		// Its drawings alone: what she sounds like goes by her own.
		const auto Dress = LoadRefinedSprite(Files, AtHome->Animation, "");
		const auto Picture = ScenePictures.Load(Files, Hers->Picture, EKept::ForScene), DressPicture = ScenePictures.Load(Files, AtHome->Picture, EKept::ForScene);
		if (!Armour || !Dress || !Picture || !DressPicture) { return {}; }
		auto Dressed = Presentation::DressGwendolyn(**Armour, ScenePictures.Sets[*Picture], *Dress, ScenePictures.Sets[*DressPicture]);
		FOutfit Outfit;
		if (!Dressed || Outfit.Costume.Textures.size() <= Dressed->HeadTexture) { return {}; }
		const uint32 Head = ScenePictures.Put("(her head from behind)", {std::move(Dressed->HeadBehind)});
		Outfit.Dressed = std::make_unique<Presentation::FDressedSprites>(std::move(*Dressed));
		Outfit.Costume.Of = *Armour;
		Outfit.Costume.Drawn = &Outfit.Dressed->Sprites;
		for (uint8 Texture = 0; Texture < Outfit.Dressed->HeadTexture; ++Texture)
		{
			const bool bHers = Texture < Outfit.Dressed->DressTexture;
			Outfit.Costume.Textures[Texture] = {bHers ? *Picture : *DressPicture, bHers ? Texture : Texture - Outfit.Dressed->DressTexture};
		}
		Outfit.Costume.Textures[Outfit.Dressed->HeadTexture] = {Head, 0};
		return Outfit;
	}

	void FRefinedStageScene::FollowOutfit(const FGameFiles& Files)
	{
		constexpr std::size_t HerPart = GameFlag::FirstPart + static_cast<std::size_t>(PlayerCharacter::Gwendolyn);
		const bool bHasDress = RoundMemory.Progress.PrefixFlags.test(HerPart) || (Game != nullptr && Game->bTough());
		List.Costume.reset();
		if (StageObjects) { StageObjects->Objects().Screens.bHasDress = bHasDress; }
		if (!bHasDress || !Round.Options.Port.bGwendolynsDress || Round.Character != PlayerCharacter::Gwendolyn)
		{
			return;
		}
		if (!HerDress) { HerDress = ReadHerDress(Files); }
		if (HerDress->Dressed) { List.Costume = HerDress->Costume; }
	}
}
