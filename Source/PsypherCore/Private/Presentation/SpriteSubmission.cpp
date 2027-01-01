#include "Presentation/SpriteSubmission.h"

#include <algorithm>

namespace Psypher::Presentation
{
	namespace
	{
		using namespace Simulation;

		FSpriteDrawItem MakeItem(const FSprite& Sprite, const FSpriteTrack& Track, const FSpriteLook& Look, uint32 Picture)
		{
			FSpriteDrawItem Item;
			Item.Animation = Sprite.Set;
			Item.Picture = Picture;
			Item.World = Track.World;
			Item.Colour = {Track.Colour.R, Track.Colour.G, Track.Colour.B, Track.Colour.A};
			Item.OtherColour = {Track.KeyColour.R, Track.KeyColour.G, Track.KeyColour.B};
			Item.Extent = Track.FrameBounds;
			Item.Frames = Track.Frames;
			Item.Progress = {Track.Time, Track.TimeSquared, Track.TimeCubed};
			Item.HiddenLayers = Look.HiddenLayers;
			Item.bRunsOn = Look.bRunsOn;
			Item.bWhole = Look.bWhole;
			Item.FogSwitch = Look.FogAmount != 0 || Look.FogBlend != 0 ? Look.FogSwitch : uint8{0};
			Item.FogAmount = Look.FogAmount;
			Item.FogBlend = Look.FogBlend;
			Item.FogColours = Look.FogColours;
			Item.FogScale = Look.FogScale;
			Item.FrameMode = Track.FrameMode;
			Item.Blend = Look.Blend != 0 ? Look.Blend : Track.KeyBlend;
			Item.ToneSwitch = Look.ToneSwitch;
			if (Look.ToneSwitch == 1)
			{
				Item.ToneCurves = Look.ToneCurves;
			}
			Item.Grey = Look.Grey;
			Item.Mask = Look.Mask;
			Item.Source = {.Sprite = Sprite.Number, .Track = Track.Index, .Sequence = Track.Sequence, .Key = Track.Start + Track.Key,
				.bMovesOn = Track.MoveMode != 0, .bEveryStep = Track.TimeStep <= 1, .Placed = Sprite.Matrix};

			const uint32 Flags = Sprite.Flags;
			if ((Flags & SpriteFlags::KeepPartGrouping) == 0
				&& ((Flags & SpriteFlags::StraightParts) != 0 || (Track.KeyFlags & SpriteKeyFlags::DrawPartsStraight) != 0))
			{
				Item.Flags |= SpriteDrawFlags::Separate;
			}
			if ((Flags & SpriteFlags::ColourMatrix) != 0)
			{
				Item.Flags |= SpriteDrawFlags::ColourMatrix;
				Item.ColourPreset = Look.ColourPreset;
				Item.ColourMatrix = Look.ColourMatrix;
				Item.ColourScales = Look.ColourScales;
			}
			if ((Flags & SpriteFlags::SecondPicture) != 0)
			{
				Item.Flags |= SpriteDrawFlags::SecondPicture;
				Item.SecondPicture = Look.SecondPicture;
			}
			if ((Flags & SpriteFlags::SeparateParts) != 0) { Item.Flags |= SpriteDrawFlags::SeparateAlso; }
			if ((Flags & SpriteFlags::ForceGroup) != 0) { Item.Flags |= SpriteDrawFlags::AlwaysGroup; }
			if ((Flags & SpriteFlags::FogOnAdding) != 0) { Item.Flags |= SpriteDrawFlags::FogOnAdding; }
			return Item;
		}

		void PutOn(const FCostume& Costume, FSpriteDrawItem& Item)
		{
			Item.Animation = Costume.Drawn;
			for (const FSpriteFrame*& Frame : Item.Frames)
			{
				Frame = &Costume.Drawn->Frames[static_cast<std::size_t>(Frame - Costume.Of->Frames.data())];
				const std::array<float, 4>& Bounds = Frame->Bounds;
				Item.Extent = {std::min(Item.Extent[0], Bounds[0]), std::min(Item.Extent[1], Bounds[1]), std::max(Item.Extent[2], Bounds[2]),
					std::max(Item.Extent[3], Bounds[3])};
			}
			Item.Flags |= SpriteDrawFlags::SecondPicture;
			Item.SecondPicture = Costume.Textures;
		}
	}

	uint32 QueueSpriteDraws(FDisplayList& List, const FSprite& Sprite, const FSpriteLook& Look, uint32 Picture)
	{
		constexpr uint32 Unseen = SpriteFlags::NotPlayable | SpriteFlags::Hidden | SpriteFlags::Undrawn;
		if (Sprite.Set == nullptr || Sprite.Animation < 0 || (Sprite.Flags & Unseen) != 0)
		{
			return 0;
		}
		uint32 Queued = 0;
		for (const FSpriteTrack& Track : Sprite.Tracks)
		{
			const FSpriteFrame* Frame = Track.Frames[1];
			if ((Track.Flags & (SpriteTrackFlags::Stopped | SpriteTrackFlags::Hidden)) != 0 || Frame == nullptr
				|| Frame->Parts == 0 || Track.Colour.A == 0 || (Track.KeyFlags & SpriteKeyFlags::NoDisplayItem) != 0)
			{
				continue;
			}
			FSpriteDrawItem Item = MakeItem(Sprite, Track, Look, Picture);
			if (List.Costume && List.Costume->Of == Sprite.Set) { PutOn(*List.Costume, Item); }
			Queued += List.QueueSprite(Track, Sprite.Flags, std::move(Item)) ? 1 : 0;
		}
		return Queued;
	}
}
