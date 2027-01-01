#include "Games/GameFiles.h"
#include "Games/RefinedStageScene.h"
#include "Games/RefinedSpriteResource.h"
#include "Presentation/GwendolynsDress.h"
#include "Simulation/Objects/StageExits.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Sprites/Sprite.h"
#include "Simulation/Story/GameSave.h"
#include "Support/GameFiles.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <set>

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Tests;

namespace
{
	struct FTwoDresses
	{
		FSpriteAnimationSet Armour, Dress;
		std::vector<FTexture> ArmourTextures, DressTextures;
	};

	FTwoDresses BothOf(const FFoundRelease& Found)
	{
		const auto AssetsOf = [](int32 Form)
		{
			FCharacterFields Fields;
			Fields.ObjType = 2;
			Fields.VariType = Form;
			return *RefinedActorAssets(Fields);
		};
		const FRefinedActorAssets Hers = AssetsOf(PlayerCharacter::Gwendolyn), AtHome = AssetsOf(PlayerCharacter::GwendolynInDress);
		TResult<FGameFiles> Opened = FGameFiles::Open(Found, ELanguage::English);
		REQUIRE(Opened);
		REQUIRE_FALSE(Opened->BindMode(EArchiveSet::Refined));
		// Their drawings alone, without their sounds.
		auto Armour = LoadRefinedSprite(*Opened, Hers.Animation, ""), Dress = LoadRefinedSprite(*Opened, AtHome.Animation, "");
		auto ArmourTextures = Opened->ReadPictures(Hers.Picture), DressTextures = Opened->ReadPictures(AtHome.Picture);
		REQUIRE(Armour);
		REQUIRE(Dress);
		REQUIRE(ArmourTextures);
		REQUIRE(DressTextures);
		return {std::move(*Armour), std::move(*Dress), std::move(*ArmourTextures), std::move(*DressTextures)};
	}

	/** Every step of every animation, with the tracks that are drawn. */
	template <typename FTell>
	void PlayAll(const FSpriteAnimationSet& Set, FTell&& Tell)
	{
		constexpr int32 Longest = 400;
		Simulation::FSprite Sprite;
		Sprite.Set = &Set;
		Sprite.Flags = Simulation::SpriteFlags::Playing;
		for (std::size_t Animation = 0; Animation < Set.Animations.size(); ++Animation)
		{
			if (!Sprite.SetAnimation(static_cast<int32>(Animation), 0.0f, nullptr)) { continue; }
			for (int32 Step = 0; Step < Longest; ++Step)
			{
				Sprite.Pose();
				std::vector<const Simulation::FSpriteTrack*> Drawn;
				for (const Simulation::FSpriteTrack& Track : Sprite.Tracks)
				{
					if ((Track.Flags & Simulation::SpriteTrackFlags::Stopped) == 0 && Track.Frames[1] != nullptr && (Track.KeyFlags & SpriteKeyFlags::NoDisplayItem) == 0)
					{
						Drawn.push_back(&Track);
					}
				}
				Tell(Set.Animations[Animation].Name, Step, Drawn);
				Sprite.Step(nullptr);
			}
		}
	}
}

TEST_CASE("Gwendolyn's dress is worn over all she does in her armour", "[Presentation][GameData][Dress]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	const FTwoDresses Both = BothOf(Found);
	const auto Made = DressGwendolyn(Both.Armour, Both.ArmourTextures, Both.Dress, Both.DressTextures);
	REQUIRE(Made);
	const FSpriteAnimationSet& Dressed = Made->Sprites;
	REQUIRE(Dressed.Frames.size() == Both.Armour.Frames.size());
	CHECK(Dressed.Keys.size() == Both.Armour.Keys.size());
	for (const FSpriteFrame& Frame : Dressed.Frames) { REQUIRE(Frame.FirstPart + Frame.Parts <= Dressed.Parts.size()); }
	for (const FSpritePart& Part : Dressed.Parts)
	{
		REQUIRE(Part.TextureCoordinates < Dressed.TextureFans.size());
		REQUIRE(Part.Positions < Dressed.PositionFans.size());
		REQUIRE(Part.Colours < Dressed.ColourFans.size());
		REQUIRE(Part.Texture <= Made->HeadTexture);
	}

	// Wherever a bodice of hers is seen there is one gown, and none beside; nothing is left of her skirt, nor of wings that are not
	// spread; and a shield held from within has an arm.
	std::map<uint32, std::size_t> Cuts;
	for (const FSpritePart& Part : Both.Dress.Parts)
	{
		if ((Part.Flags & SpritePartFlags::Untextured) == 0) { Cuts[Part.Id] = Both.Armour.TextureFans.size() + Part.TextureCoordinates; }
	}
	constexpr uint32 GownPiece = 1022, FirstBodice = 40, LastBodice = 49, FirstSkirt = 70, LastSkirt = 79;
	const auto IndexOf = [&Both](const FSpriteFrame* Frame) { return static_cast<std::size_t>(Frame - Both.Armour.Frames.data()); };
	const auto Count = [](const FSpriteAnimationSet& Set, std::size_t Frame, auto&& Is)
	{
		const auto Parts = std::span(Set.Parts).subspan(Set.Frames[Frame].FirstPart, Set.Frames[Frame].Parts);
		return std::ranges::count_if(Parts, [&Is](const FSpritePart& Part) { return (Part.Flags & (SpritePartFlags::Hidden | SpritePartFlags::Untextured)) == 0 && Is(Part); });
	};
	const auto IsWing = [](const FSpritePart& Part) { return (1010 <= Part.Id && Part.Id <= 1018) || (1030 <= Part.Id && Part.Id <= 1033); };
	const auto IsHeld = [](const FSpritePart& Part) { return 121 <= Part.Id && Part.Id <= 123; };
	const auto IsSleeve = [&Cuts](const FSpritePart& Part) { return Part.TextureCoordinates == Cuts[56] || Part.TextureCoordinates == Cuts[57]; };
	const auto EndOf = [&Dressed](const FSpritePart& Part)
	{
		// The two corners at the wrist: the lowest of the picture's.
		const FSpritePointFan &Pixels = Dressed.TextureFans[Part.TextureCoordinates], &Points = Dressed.PositionFans[Part.Positions];
		const float Lowest = std::ranges::max(Pixels, {}, &FSpritePoint::Y).Y;
		FSpritePoint Sum;
		for (std::size_t Corner = 1; Corner <= 4; ++Corner)
		{
			if (Pixels[Corner].Y == Lowest) { Sum = {Sum.X + Points[Corner].X * 0.5f, Sum.Y + Points[Corner].Y * 0.5f}; }
		}
		return Sum;
	};
	constexpr std::ptrdiff_t Spread = 3;
	constexpr float AtHand = 45.0f;
	std::set<std::string> Wrong, Armless;
	std::set<std::pair<std::size_t, std::size_t>> Blended;
	PlayAll(Both.Armour, [&](const std::string& Name, int32 Step, const std::vector<const Simulation::FSpriteTrack*>& Drawn)
	{
		std::ptrdiff_t Bodices = 0, Gowns = 0, Skirts = 0, Wings = 0;
		std::vector<std::array<float, 2>> Shields, Wrists;
		float Waist = 0.0f, Hem = std::numeric_limits<float>::lowest();
		for (const Simulation::FSpriteTrack* const Track : Drawn)
		{
			const std::size_t Frame = IndexOf(Track->Frames[1]);
			Bodices += Count(Both.Armour, Frame, [](const FSpritePart& Part) { return FirstBodice <= Part.Id && Part.Id <= LastBodice; }) != 0 ? 1 : 0;
			Gowns += Count(Dressed, Frame, [&](const FSpritePart& Part) { return Part.TextureCoordinates == Cuts[GownPiece]; });
			Skirts += Count(Dressed, Frame, [&](const FSpritePart& Part) { return Part.Texture < Made->DressTexture && FirstSkirt <= Part.Id && Part.Id <= LastSkirt; });
			Wings += Count(Dressed, Frame, IsWing);
			for (const FSpritePart& Part : std::span(Dressed.Parts).subspan(Dressed.Frames[Frame].FirstPart, Dressed.Frames[Frame].Parts))
			{
				if ((Part.Flags & (SpritePartFlags::Hidden | SpritePartFlags::Untextured)) != 0) { continue; }
				if (Part.TextureCoordinates == Cuts[GownPiece])
				{
					for (const FSpritePoint Point : Dressed.PositionFans[Part.Positions]) { Hem = std::max(Hem, Simulation::TransformPoint(Track->World, Point.X, Point.Y)[1]); }
				}
				if (FirstBodice <= Part.Id && Part.Id <= LastBodice && Part.TextureCoordinates != Cuts[GownPiece])
				{
					const FSpritePoint Middle = Dressed.PositionFans[Part.Positions][0];
					Waist = Simulation::TransformPoint(Track->World, Middle.X, Middle.Y)[1];
				}
				const bool bSleeve = IsSleeve(Part);
				if (!bSleeve && !(IsHeld(Part) && Part.Texture < Made->DressTexture)) { continue; }
				const FSpritePoint Point = bSleeve ? EndOf(Part) : Dressed.PositionFans[Part.Positions][0];
				const auto [X, Y] = Simulation::TransformPoint(Track->World, Point.X, Point.Y);
				(bSleeve ? Wrists : Shields).push_back({X, Y});
			}
			if (Track->FrameMode != 0)
			{
				for (const std::size_t Other : {0u, 2u, 3u}) { Blended.emplace(Frame, IndexOf(Track->Frames[Other])); }
			}
		}
		if (Gowns != Bodices || Skirts != 0 || (0 < Wings && Wings < Spread))
		{
			Wrong.insert(Name + ", step " + std::to_string(Step));
		}
		// As she comes out of her roll on one leg her gown is down again, and low blows have no wings.
		constexpr int32 OnOneLeg = 28, Out = 41;
		if (Name == "N_AVOID" && OnOneLeg <= Step && Step < Out && Hem < Waist + 40.0f) { Wrong.insert("gown up in " + Name + ", step " + std::to_string(Step)); }
		if (Name == "CC_ATTACK_A" && Wings != 0) { Wrong.insert("wings in " + Name); }
		for (const auto& Shield : Shields)
		{
			const auto IsNear = [&](const auto& Wrist) { return std::hypot(Wrist[0] - Shield[0], Wrist[1] - Shield[1]) < AtHand; };
			if (Bodices != 0 && std::ranges::none_of(Wrists, IsNear)) { Armless.insert(Name + ", step " + std::to_string(Step)); }
		}
	});
	CAPTURE(Wrong, Armless);
	CHECK(Wrong.empty());
	CHECK(Armless.empty());

	// Frames that blend into each other do so part by part: where they had the same pieces at the same numbers they have them still.
	const auto CutsOf = [](const FSpriteAnimationSet& Set, std::size_t Of)
	{
		std::vector<std::size_t> Out;
		for (std::size_t Part = 0; Part < Set.Frames[Of].Parts; ++Part) { Out.push_back(Set.Parts[Set.Frames[Of].FirstPart + Part].TextureCoordinates); }
		return Out;
	};
	std::vector<std::pair<std::size_t, std::size_t>> Apart;
	for (const auto& [Frame, Other] : Blended)
	{
		if (CutsOf(Both.Armour, Frame) == CutsOf(Both.Armour, Other) && CutsOf(Dressed, Frame) != CutsOf(Dressed, Other)) { Apart.emplace_back(Frame, Other); }
	}
	CAPTURE(Apart);
	CHECK(100 < Blended.size());
	CHECK(Apart.empty());

	const auto Pixels = Made->HeadBehind.Levels.at(0);
	CHECK(Pixels.size() == static_cast<std::size_t>(Made->HeadBehind.Width) * Made->HeadBehind.Height * 4);

	// Of drawings that are not known nothing is made.
	FSpriteAnimationSet Other = Both.Dress;
	Other.Parts.resize(1);
	CHECK_FALSE(DressGwendolyn(Both.Armour, Both.ArmourTextures, Other, Both.DressTextures));
	CHECK_FALSE(DressGwendolyn(Both.Dress, Both.DressTextures, Both.Dress, Both.DressTextures));
}

TEST_CASE("Gwendolyn wears her dress on a stage where the player has earned it and asks for it", "[Presentation][GameData][Dress]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr int32 Valentine = 1;
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const EPlatform Platform = ReleasePlatform(Found.Release);
	const auto Stage = [&](int32 Character, bool bAsks)
	{
		FStageRound Round;
		Round.Character = Character;
		Round.Number = Valentine;
		Round.Options.Port.bGwendolynsDress = bAsks;
		auto Loaded = FRefinedStageScene::LoadMapStage(*Files, Platform, RoundFile(Character, Valentine), {}, Round);
		REQUIRE(Loaded);
		REQUIRE_FALSE((*Loaded)->AddPlayerAt(*Files, Platform, Character, {}));
		return std::move(*Loaded);
	};
	struct FDrawn
	{
		std::size_t Own = 0, Dressed = 0;
	};
	const auto Draw = [&](FRefinedStageScene& Scene)
	{
		REQUIRE_FALSE(Scene.GoOn(*Files, Platform));
		while (Scene.StoryScenes() != nullptr || Scene.ShowsCard())
		{
			Scene.PassOverScenes();
			(void)Scene.Tick({});
			REQUIRE_FALSE(Scene.GoOn(*Files, Platform));
		}
		const FDisplayFrame Frame = Scene.Tick({});
		const FSpriteAnimationSet* const Hers = Scene.Player()->Sprite().Set;
		FDrawn Out;
		for (const auto& View : Frame.Views())
		{
			for (const FDisplayItem& Item : View.Items)
			{
				const auto* const Sprite = std::get_if<FSpriteDrawItem>(&Item);
				if (Sprite == nullptr || Sprite->Source.Sprite != Scene.Player()->Sprite().Number) { continue; }
				if (Sprite->Animation == Hers)
				{
					++Out.Own;
					continue;
				}
				++Out.Dressed;
				// What it names is there: its frames in its own drawings, its pictures among the scene's.
				for (const FSpriteFrame* const Shown : Sprite->Frames)
				{
					REQUIRE(Sprite->Animation->Frames.data() <= Shown);
					REQUIRE(Shown < Sprite->Animation->Frames.data() + Sprite->Animation->Frames.size());
				}
				REQUIRE((Sprite->Flags & SpriteDrawFlags::SecondPicture) != 0);
				for (const FSpritePart& Part : std::span(Sprite->Animation->Parts).subspan(Sprite->Frames[1]->FirstPart, Sprite->Frames[1]->Parts))
				{
					const FTextureReference& Picture = Sprite->SecondPicture[Part.Texture];
					REQUIRE(Picture.Set < Scene.Pictures().Sets.size());
					REQUIRE(static_cast<std::size_t>(Picture.Index) < Scene.Pictures().Sets[Picture.Set].size());
				}
			}
		}
		return Out;
	};

	const auto Asks = Stage(PlayerCharacter::Gwendolyn, true);
	CHECK(Draw(*Asks).Dressed == 0);
	CHECK_FALSE(Asks->Objects()->Objects().Screens.bHasDress);
	Asks->Objects()->Objects().Exits->Memory.Progress.PrefixFlags.set(GameFlag::FirstPart + PlayerCharacter::Gwendolyn);
	(void)Draw(*Asks);
	const FDrawn Worn = Draw(*Asks);
	CHECK(0 < Worn.Dressed);
	CHECK(Worn.Own == 0);
	CHECK(Asks->Objects()->Objects().Screens.bHasDress);

	const auto IsAsked = [&](int32 Character, bool bAsks)
	{
		const auto Scene = Stage(Character, bAsks);
		Scene->Objects()->Objects().Exits->Memory.Progress.PrefixFlags.set(GameFlag::FirstPart + PlayerCharacter::Gwendolyn);
		(void)Draw(*Scene);
		const FDrawn Drawn = Draw(*Scene);
		CHECK(0 < Drawn.Own);
		return 0 < Drawn.Dressed;
	};
	CHECK_FALSE(IsAsked(PlayerCharacter::Gwendolyn, false));
	CHECK_FALSE(IsAsked(PlayerCharacter::Cornelius, true));
}
