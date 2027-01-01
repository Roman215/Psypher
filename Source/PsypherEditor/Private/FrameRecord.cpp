#include "FrameRecord.h"

#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Presentation/GpuState.h"
#include "Presentation/GroupBuffer.h"
#include "Presentation/SpriteDraw.h"
#include "Presentation/ViewDraw.h"

#include <charconv>
#include <span>
#include <string>
#include <string_view>

DEFINE_LOG_CATEGORY_STATIC(LogFrameRecord, Log, All);

namespace
{
	namespace Draw = Psypher::Presentation;

	// The framework's surfaces as the record numbers them: the renderer's first offscreen buffer (the group buffer),
	// the frame's own; a surface read as a texture is 0x100 more. A game picture's texture is 0x10000 + its set * 0x100
	// + its index.
	constexpr int32 GroupSurface = 0;
	constexpr int32 FrameSurface = 4;
	constexpr int32 SurfaceTexture = 0x100;
	constexpr uint32 PictureTexture = 0x10000;

	constexpr uint32 PrimitiveSetup = 0x240;
	constexpr uint32 FanPrimitive = 5;
	constexpr uint32 QuadPrimitive = 0x13;
	constexpr uint32 FanIndices = 6;
	constexpr uint32 GroupCorners = 4;
	/** The group clear's blend word as far as the framework builds it: its other bits are whatever its stack held. */
	constexpr uint32 GroupClearBlendBits = 0x20001FFF;

	// A vertex buffer descriptor's fourth word for each element the draws stream: its channel selects, number format
	// and data format, as the framework's buffer set-up makes them.
	constexpr uint32 TwoFloats = 4 | 5 << 3 | 0 << 6 | 1 << 9 | 7 << 12 | 11 << 15;
	constexpr uint32 FourFloats = 4 | 5 << 3 | 6 << 6 | 7 << 9 | 7 << 12 | 14 << 15;
	constexpr uint32 FourBytes = 4 | 5 << 3 | 6 << 6 | 7 << 9 | 4 << 12 | 10 << 15;

	void Append(std::string& Out, float Value)
	{
		char Buffer[32];
		const auto Result = std::to_chars(Buffer, Buffer + sizeof(Buffer), Value);
		Out.append(Buffer, Result.ptr);
	}

	void Append(std::string& Out, int64 Value)
	{
		Out += std::to_string(Value);
	}

	template <typename T>
	void List(std::string& Out, std::span<const T> Values)
	{
		Out += '[';
		for (std::size_t Index = 0; Index < Values.size(); ++Index)
		{
			if (Index != 0)
			{
				Out += ',';
			}
			if constexpr (std::is_floating_point_v<T>)
			{
				Append(Out, Values[Index]);
			}
			else
			{
				Append(Out, static_cast<int64>(Values[Index]));
			}
		}
		Out += ']';
	}

	void Matrix(std::string& Out, const Psypher::Simulation::FMatrix44& M)
	{
		std::array<float, 16> Values{};
		for (std::size_t Row = 0; Row < 4; ++Row)
		{
			for (std::size_t Column = 0; Column < 4; ++Column)
			{
				Values[Row * 4 + Column] = M.Rows[Row][Column];
			}
		}
		List<float>(Out, Values);
	}

	void Hex(std::string& Out, std::span<const uint8> Bytes)
	{
		static constexpr char Digits[] = "0123456789abcdef";
		Out += '"';
		for (const uint8 Byte : Bytes)
		{
			Out += Digits[Byte >> 4];
			Out += Digits[Byte & 15];
		}
		Out += '"';
	}

	template <typename T>
	std::span<const uint8> BytesOf(std::span<const T> Values)
	{
		return {reinterpret_cast<const uint8*>(Values.data()), Values.size_bytes()};
	}

	/** The port's draws as a list of events, each a list: its name, then numbers, byte strings and lists. */
	class FEvents
	{
	public:
		std::string Text = "[";

		FEvents& Begin(std::string_view Name)
		{
			if (Text.size() > 1)
			{
				Text += ",\n";
			}
			Text += "[\"";
			Text += Name;
			Text += '"';
			return *this;
		}

		FEvents& Number(int64 Value)
		{
			Text += ',';
			Append(Text, Value);
			return *this;
		}

		FEvents& Bytes(std::span<const uint8> Value)
		{
			Text += ',';
			Hex(Text, Value);
			return *this;
		}

		FEvents& Floats(std::span<const float> Values)
		{
			return Bytes(BytesOf(Values));
		}

		void End()
		{
			Text += ']';
		}

		void Single(std::string_view Name, int64 Value)
		{
			Begin(Name).Number(Value).End();
		}

		void Constants(uint32 Stage, uint32 Slot, std::span<const float> Values)
		{
			Begin("constants").Number(Stage).Number(Slot).Floats(Values).End();
		}

		void Texture(uint32 Stage, uint32 Slot, int64 Texture, const Draw::FSampler& Sampler)
		{
			Begin("texture").Number(Stage).Number(Slot).Number(Texture).End();
			const std::array<uint32, 4> Words = {static_cast<uint32>(Sampler.U) | static_cast<uint32>(Sampler.V) << 3
					| (Sampler.Texels ? 0x8000u : 0u),
				0x00FFF000u, Sampler.Bilinear ? 0x01500000u : 0x01000000u, 0u};
			Begin("sampler").Number(Stage).Number(Slot).Bytes(BytesOf<uint32>(Words)).End();
		}

		void Shaders(uint32 Vertex, uint32 Pixel)
		{
			Begin("reset").End();
			Single("vertex_shader", Vertex);
			Single("pixel_shader", Pixel);
		}

		/** Vertex streams: each its element's descriptor word, the vertex count and the elements' bytes packed. */
		void Streams(std::span<const std::pair<uint32, std::vector<uint8>>> Streams, uint32 Count)
		{
			Begin("streams").Number(2).Number(0);
			Text += ",[";
			for (std::size_t Index = 0; Index < Streams.size(); ++Index)
			{
				Text += Index == 0 ? "[" : ",[";
				Append(Text, static_cast<int64>(Streams[Index].first));
				Text += ',';
				Append(Text, static_cast<int64>(Count));
				Text += ',';
				Hex(Text, Streams[Index].second);
				Text += ']';
			}
			Text += ']';
			End();
		}
	};

	uint32 BlendWord(const Draw::FBlendState& State)
	{
		const auto Equation = [](const Draw::FBlendEquation& E) {
			return static_cast<uint32>(E.Source) | static_cast<uint32>(E.Function) << 5
				| static_cast<uint32>(E.Destination) << 8;
		};
		return Equation(State.Colour) | Equation(State.Alpha) << 16 | (State.SeparateAlpha ? 1u << 29 : 0u)
			| (State.Enabled ? 1u << 30 : 0u);
	}

	uint32 DepthWord(const Draw::FDepthState& State)
	{
		return (State.Test ? 2u : 0u) | (State.Write ? 4u : 0u) | static_cast<uint32>(State.Compare) << 4;
	}

	int64 TextureNumber(const Draw::FTextureReference& Texture)
	{
		return PictureTexture + Texture.Set * 0x100 + static_cast<uint32>(Texture.Index);
	}

	std::vector<uint8> FloatBytes(std::initializer_list<float> Values)
	{
		std::vector<uint8> Out(Values.size() * sizeof(float));
		std::memcpy(Out.data(), Values.begin(), Out.size());
		return Out;
	}

	void GroupBegin(FEvents& Events, const Draw::FSpriteGroup& Group)
	{
		if (Group.Adding)
		{
			const Draw::FGroupClear Clear = Draw::BeginGroupAdding(Group.Box);
			Events.Single("target", GroupSurface);
			Events.Single("primitive", QuadPrimitive);
			Events.Single("depth", 0);
			Events.Single("blend", BlendWord(Draw::GroupClearBlend) & GroupClearBlendBits);
			Events.Shaders(23, 51);
			Events.Constants(2, 0, Clear.Window);
			Events.Constants(1, 1, std::array<float, 4>{});
			Events.Single("primitive", FanPrimitive);
			std::vector<uint8> Corners;
			for (const auto& Corner : Clear.Corners)
			{
				const auto Bytes = FloatBytes({Corner[0], Corner[1]});
				Corners.insert(Corners.end(), Bytes.begin(), Bytes.end());
			}
			const std::array<std::pair<uint32, std::vector<uint8>>, 1> Streams = {{{TwoFloats, Corners}}};
			Events.Streams(Streams, GroupCorners);
			Events.Begin("index_size").End();
			Events.Single("draw", GroupCorners);
			return;
		}
		const Draw::FGroupCopy Copy = Draw::BeginGroupOver(Group.Box, FrameRecord::ScreenWidth, FrameRecord::ScreenHeight,
			{FrameRecord::ScreenWidth, FrameRecord::ScreenHeight});
		Events.Single("wait", FrameSurface);
		Events.Single("target", GroupSurface);
		Events.Shaders(22, 58);
		Events.Single("depth", 0);
		Events.Single("blend", BlendWord(Draw::GroupCopyBlend));
		Events.Texture(1, 0, SurfaceTexture + FrameSurface, {});
		Events.Single("primitive_setup", PrimitiveSetup);
		Events.Single("primitive", FanPrimitive);
		std::vector<uint8> Positions, Texels;
		for (const Draw::FGroupVertex& Vertex : Copy.Vertices)
		{
			const auto P = FloatBytes({Vertex.Position[0], Vertex.Position[1]});
			const auto T = FloatBytes({Vertex.Texel[0], Vertex.Texel[1]});
			Positions.insert(Positions.end(), P.begin(), P.end());
			Texels.insert(Texels.end(), T.begin(), T.end());
		}
		const std::array<std::pair<uint32, std::vector<uint8>>, 2> Streams = {{{TwoFloats, Positions}, {TwoFloats, Texels}}};
		Events.Streams(Streams, GroupCorners);
		Events.Single("draw", GroupCorners);
	}

	void GroupEnd(FEvents& Events, const Draw::FSpriteGroup& Group)
	{
		const Draw::FGroupLay Lay = Draw::EndGroup(Group.Box, Group.Alpha, Group.Blend, FrameRecord::ScreenWidth,
			FrameRecord::ScreenHeight, {FrameRecord::ScreenWidth, FrameRecord::ScreenHeight});
		Events.Single("wait", GroupSurface);
		Events.Single("target", FrameSurface);
		Events.Shaders(20, 50);
		Events.Single("blend", BlendWord(Lay.Blend));
		Events.Texture(1, 0, SurfaceTexture + GroupSurface, {});
		Events.Single("primitive", FanPrimitive);
		std::vector<uint8> Positions, Colours, Texels;
		for (const Draw::FGroupVertex& Vertex : Lay.Vertices)
		{
			const auto P = FloatBytes({Vertex.Position[0], Vertex.Position[1]});
			const auto C = FloatBytes({1.0f, 1.0f, 1.0f, Lay.Alpha});
			const auto T = FloatBytes({Vertex.Texel[0], Vertex.Texel[1]});
			Positions.insert(Positions.end(), P.begin(), P.end());
			Colours.insert(Colours.end(), C.begin(), C.end());
			Texels.insert(Texels.end(), T.begin(), T.end());
		}
		const std::array<std::pair<uint32, std::vector<uint8>>, 3> Streams = {
			{{TwoFloats, Positions}, {FourFloats, Colours}, {TwoFloats, Texels}}};
		Events.Streams(Streams, GroupCorners);
		Events.Single("draw", GroupCorners);
	}

	/** A part's stream as the GPU reads it from the animation's own records. */
	std::pair<uint32, std::vector<uint8>> PartStream(const Psypher::FSpriteAnimationSet& Set, const Draw::FSpriteStream& Stream)
	{
		std::vector<uint8> Bytes;
		switch (Stream.Table)
		{
		case Draw::ESpriteStream::Colours:
			for (const Psypher::FSpriteColour& Colour : Set.ColourFans.at(Stream.Record))
			{
				Bytes.insert(Bytes.end(), {Colour.R, Colour.G, Colour.B, Colour.A});
			}
			return {FourBytes, Bytes};
		case Draw::ESpriteStream::Positions:
		case Draw::ESpriteStream::TextureCoordinates:
		{
			const auto& Fans = Stream.Table == Draw::ESpriteStream::Positions ? Set.PositionFans : Set.TextureFans;
			for (const Psypher::FSpritePoint& Point : Fans.at(Stream.Record))
			{
				const auto P = FloatBytes({Point.X, Point.Y});
				Bytes.insert(Bytes.end(), P.begin(), P.end());
			}
			return {TwoFloats, Bytes};
		}
		}
		return {TwoFloats, Bytes};
	}

	void SpriteDraws(FEvents& Events, const Draw::FSpriteDrawItem& Item, const Draw::FDrawView& View,
		const Psypher::FScenePictures& Pictures)
	{
		const Draw::FTextureSizes Sizes = [&Pictures](const Draw::FTextureReference& Texture) -> Draw::FTextureSize {
			if (Texture.Set >= Pictures.Sets.size() || Texture.Index < 0
				|| static_cast<std::size_t>(Texture.Index) >= Pictures.Sets[Texture.Set].size())
			{
				return {};
			}
			const Psypher::FTexture& Picture = Pictures.Sets[Texture.Set][static_cast<std::size_t>(Texture.Index)];
			return {Picture.Width, Picture.Height};
		};
		const Draw::FSpriteDraw Drawn = Draw::DrawSprite(Item, View, Item.Animation->Parts, Sizes);
		if (Drawn.Group)
		{
			GroupBegin(Events, *Drawn.Group);
		}
		if (Drawn.Visible)
		{
			Events.Single("primitive_setup", PrimitiveSetup);
			Events.Single("depth", DepthWord({true, false, Draw::EDepthCompare::Always}));
		}
		for (const Draw::FSpritePartDraw& Part : Drawn.Parts)
		{
			Events.Shaders(Part.VertexShader, Part.PixelShader);
			for (const Draw::FSpriteTextureBinding& Binding : Part.Textures)
			{
				Events.Texture(1, Binding.Slot, TextureNumber(Binding.Texture), {.Bilinear = Binding.Bilinear});
			}
			Events.Constants(2, 0, Part.Transform);
			Events.Constants(2, 7, Part.MaterialColour);
			if (Part.TextureSize)
			{
				Events.Constants(2, 5, *Part.TextureSize);
			}
			if (Part.MaskRectangle)
			{
				Events.Constants(2, 6, *Part.MaskRectangle);
			}
			if (Part.Fog)
			{
				Events.Constants(1, 1, *Part.Fog);
			}
			if (Part.ColourMatrix)
			{
				Events.Constants(1, 2, *Part.ColourMatrix);
			}
			if (Part.Grey)
			{
				Events.Constants(1, 3, std::span<const float>(&*Part.Grey, 1));
			}
			if (Part.ToneCurves)
			{
				Events.Constants(1, 4, *Part.ToneCurves);
			}
			Events.Single("blend", BlendWord(Draw::BlendForMode(Part.Blend)));
			Events.Single("primitive", FanPrimitive);
			std::vector<std::pair<uint32, std::vector<uint8>>> Streams;
			for (const Draw::FSpriteStream& Stream : Part.Streams)
			{
				Streams.push_back(PartStream(*Item.Animation, Stream));
			}
			Events.Streams(Streams, FanIndices);
			Events.Begin("index_size").End();
			Events.Single("draw", FanIndices);
		}
		if (Drawn.Group)
		{
			GroupEnd(Events, *Drawn.Group);
		}
	}

	std::size_t IndexOf(const std::vector<std::unique_ptr<Psypher::FSpriteAnimationSet>>& Sets,
		const Psypher::FSpriteAnimationSet* Set)
	{
		for (std::size_t Index = 0; Index < Sets.size(); ++Index)
		{
			if (Sets[Index].get() == Set)
			{
				return Index;
			}
		}
		return Sets.size();
	}

	void SpriteItem(std::string& Out, const Draw::FSpriteDrawItem& Item, std::size_t Animation)
	{
		Out += "{\"kind\":\"sprite\",\"animation\":";
		Append(Out, static_cast<int64>(Animation));
		Out += ",\"picture\":";
		Append(Out, static_cast<int64>(Item.Picture));
		Out += ",\"world\":";
		Matrix(Out, Item.World);
		Out += ",\"colour\":";
		List<uint8>(Out, Item.Colour);
		Out += ",\"other\":";
		List<uint8>(Out, Item.OtherColour);
		Out += ",\"extent\":";
		List<float>(Out, Item.Extent);
		std::array<int64, 4> Frames{};
		for (std::size_t Index = 0; Index < 4; ++Index)
		{
			Frames[Index] = Item.Frames[Index] == nullptr ? -1 : Item.Frames[Index] - Item.Animation->Frames.data();
		}
		Out += ",\"frames\":";
		List<int64>(Out, Frames);
		Out += ",\"progress\":";
		List<float>(Out, Item.Progress);
		Out += ",\"hidden\":";
		Append(Out, static_cast<int64>(Item.HiddenLayers));
		Out += ",\"fog\":";
		List<uint8>(Out, std::array<uint8, 3>{Item.FogSwitch, Item.FogAmount, Item.FogBlend});
		Out += ",\"fog_colours\":[";
		List<uint8>(Out, Item.FogColours[0]);
		Out += ',';
		List<uint8>(Out, Item.FogColours[1]);
		Out += "],\"fog_scale\":";
		Append(Out, Item.FogScale);
		Out += ",\"mode\":";
		Append(Out, static_cast<int64>(Item.FrameMode));
		Out += ",\"blend\":";
		Append(Out, static_cast<int64>(Item.Blend));
		Out += ",\"flags\":";
		Append(Out, static_cast<int64>(Item.Flags));
		Out += ",\"tone\":";
		Append(Out, static_cast<int64>(Item.ToneSwitch));
		Out += ",\"curves\":[";
		for (std::size_t Curve = 0; Curve < 2; ++Curve)
		{
			const Draw::FSpriteToneCurve& Tone = Item.ToneCurves[Curve];
			Out += Curve == 0 ? "{\"points\":[" : ",{\"points\":[";
			for (std::size_t Point = 0; Point < 6; ++Point)
			{
				if (Point != 0)
				{
					Out += ',';
				}
				List<uint8>(Out, Tone.Points[Point]);
			}
			Out += "],\"strength\":";
			Append(Out, Tone.Strength);
			Out += ",\"channels\":";
			Append(Out, static_cast<int64>(Tone.Channels));
			Out += '}';
		}
		Out += "],\"grey\":";
		Append(Out, static_cast<int64>(Item.Grey));
		Out += ",\"preset\":";
		Append(Out, static_cast<int64>(Item.ColourPreset));
		Out += ",\"matrix\":[";
		for (std::size_t Row = 0; Row < 3; ++Row)
		{
			if (Row != 0)
			{
				Out += ',';
			}
			List<float>(Out, Item.ColourMatrix[Row]);
		}
		Out += "],\"scales\":";
		List<float>(Out, Item.ColourScales);
		Out += ",\"mask\":";
		if (Item.Mask)
		{
			Out += "{\"set\":";
			Append(Out, static_cast<int64>(Item.Mask->Texture.Set));
			Out += ",\"index\":";
			Append(Out, static_cast<int64>(Item.Mask->Texture.Index));
			Out += ",\"rectangle\":";
			List<float>(Out, std::array<float, 4>{Item.Mask->X, Item.Mask->Y, Item.Mask->Width, Item.Mask->Height});
			Out += '}';
		}
		else
		{
			Out += "null";
		}
		Out += ",\"second\":[";
		for (std::size_t Index = 0; Index < Item.SecondPicture.size(); ++Index)
		{
			if (Index != 0)
			{
				Out += ',';
			}
			List<int64>(Out, std::array<int64, 2>{Item.SecondPicture[Index].Set, Item.SecondPicture[Index].Index});
		}
		Out += "]}";
	}

	const char* KindOf(const Draw::FDisplayItem& Item)
	{
		switch (Item.index())
		{
		case 1: return "text";
		case 2: return "shape";
		case 3: return "scissor";
		case 4: return "target";
		case 5: return "snapshot";
		case 6: return "screen";
		default: return "sprite";
		}
	}

	void SettingsJson(std::string& Out, const Draw::FViewSettings& Settings)
	{
		Out += "{\"projection\":";
		Matrix(Out, Settings.Projection);
		Out += ",\"view\":";
		Matrix(Out, Settings.View);
		Out += ",\"viewport\":";
		Matrix(Out, Settings.Viewport);
		Out += ",\"clip\":";
		Matrix(Out, Settings.Clip);
		Out += ",\"pixels\":";
		Matrix(Out, Settings.Pixels);
		Out += ",\"rectangle\":";
		List<float>(Out, Settings.Rectangle);
		Out += ",\"flags\":";
		Append(Out, static_cast<int64>(Settings.Flags));
		Out += ",\"order\":";
		Append(Out, static_cast<int64>(Settings.Order));
		Out += '}';
	}

	bool Save(const std::string& Text, const FString& Path)
	{
		if (FFileHelper::SaveStringToFile(FString(UTF8_TO_TCHAR(Text.c_str())), *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
		{
			return true;
		}
		UE_LOG(LogFrameRecord, Error, TEXT("Could not write %s"), *Path);
		return false;
	}
}

bool FrameRecord::WriteFrame(const Draw::FDisplayFrame& Frame, const Psypher::FRefinedStageScene& Scene, const FString& Stem)
{
	std::string Items = "{\"screen\":[1920,1080],\"animations\":[";
	const auto& AnimationFiles = Scene.AnimationFiles();
	for (std::size_t Index = 0; Index < AnimationFiles.size(); ++Index)
	{
		Items += Index == 0 ? "\"" : ",\"";
		Items += AnimationFiles[Index];
		Items += '"';
	}
	Items += "],\"pictures\":[";
	const auto& PicturePaths = Scene.Pictures().Paths;
	for (std::size_t Index = 0; Index < PicturePaths.size(); ++Index)
	{
		Items += Index == 0 ? "\"" : ",\"";
		Items += PicturePaths[Index];
		Items += '"';
	}
	Items += "],\"views\":[";
	FEvents Events;
	bool FirstView = true;
	for (const Draw::FDisplayView& View : Frame.Views())
	{
		Items += FirstView ? "\n{\"settings\":" : ",\n{\"settings\":";
		FirstView = false;
		SettingsJson(Items, View.Settings);
		Items += ",\"items\":[";
		const Draw::FViewBegin Begin = Draw::BeginView(View.Settings);
		if (Begin.Viewport)
		{
			const auto& V = *Begin.Viewport;
			Events.Begin("viewport").Number(V[0]).Number(V[1]).Number(V[2]).Number(V[3]).End();
		}
		if (Begin.ClearScreen)
		{
			Events.Begin("clear_screen").Bytes(Begin.ClearColour).End();
		}
		const Draw::FDrawView DrawView = Draw::DrawViewOf(View.Settings, static_cast<float>(ScreenWidth),
			static_cast<float>(ScreenHeight));
		bool FirstItem = true;
		for (const Draw::FDisplayItem& Item : View.Items)
		{
			if (!FirstItem)
			{
				Items += ',';
			}
			FirstItem = false;
			const Draw::FSpriteDrawItem* Sprite = std::get_if<Draw::FSpriteDrawItem>(&Item);
			if (Sprite == nullptr || Sprite->Animation == nullptr)
			{
				Items += "{\"kind\":\"";
				Items += KindOf(Item);
				Items += "\"}";
				continue;
			}
			SpriteItem(Items, *Sprite, IndexOf(Scene.AnimationSets(), Sprite->Animation));
			SpriteDraws(Events, *Sprite, DrawView, Scene.Pictures());
		}
		Items += "]}";
	}
	Items += "]}\n";
	Events.Text += "]\n";
	return Save(Items, Stem + TEXT(".items.json")) && Save(Events.Text, Stem + TEXT(".draws.json"));
}

bool FrameRecord::WriteSceneFiles(const Psypher::FRefinedStageScene& Scene, const Psypher::FGameFiles& Files, const FString& Folder)
{
	std::vector<std::string> Paths = Scene.AnimationFiles();
	Paths.insert(Paths.end(), Scene.Pictures().Paths.begin(), Scene.Pictures().Paths.end());
	for (const std::string& Path : Paths)
	{
		// The place of a picture the scene has dropped.
		if (Path.empty())
		{
			continue;
		}
		auto Bytes = Files.Read(Path);
		// A picture the port makes itself (the keyboard's keys) is in no archive: a frame that draws it is not compared.
		if (!Bytes)
		{
			UE_LOG(LogFrameRecord, Warning, TEXT("%s"), UTF8_TO_TCHAR(Bytes.Error().Message.c_str()));
			continue;
		}
		const FString Target = FPaths::Combine(Folder, UTF8_TO_TCHAR(Path.c_str()));
		TArray<uint8> Data(Bytes->data(), static_cast<int32>(Bytes->size()));
		if (!FFileHelper::SaveArrayToFile(Data, *Target))
		{
			UE_LOG(LogFrameRecord, Error, TEXT("Could not write %s"), *Target);
			return false;
		}
	}
	return true;
}
