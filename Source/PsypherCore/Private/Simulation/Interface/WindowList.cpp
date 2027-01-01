#include "Simulation/Interface/WindowList.h"

#include "Simulation/PortOptions.h"
#include "Text/PortLines.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <tuple>

namespace Psypher
{
	namespace
	{
		/** The size a window is first given in a mode: the one nearest the game's own picture, of its shape and clear of the desktop's bars
		 * where there is such a one. */
		FWindowSize FirstSize(const std::vector<FWindowSize>& Sizes, const FWindowSize& Free)
		{
			constexpr FWindowSize Own{1920, 1080};
			const auto Nearest = std::ranges::min_element(Sizes, {}, [&](const FWindowSize& Size)
			{
				const bool bOther = Size.Width * Own.Height != Size.Height * Own.Width;
				return std::tuple(!Size.FitsIn(Free), bOther, std::abs(Size.Width - Own.Width) + std::abs(Size.Height - Own.Height));
			});
			return Nearest != Sizes.end() ? *Nearest : FWindowSize{};
		}

		/** The limits there are to choose from, none before them all: the game's own steps, half of them, and the usual displays' rates. */
		constexpr std::array FrameLimits{0, 30, 60, 75, 90, 120, 144, 165, 240};

		/** What is chosen among its like, the smaller first, put there where it is one of its own. */
		template <typename T>
		void PutAmong(std::vector<T>& Ones, const T& Own)
		{
			if (const auto Place = std::ranges::lower_bound(Ones, Own); Place == Ones.end() || *Place != Own) { Ones.insert(Place, Own); }
		}

		template <typename T>
		int32 PlaceAmong(const std::vector<T>& Ones, const T& One) { return static_cast<int32>(std::ranges::find(Ones, One) - Ones.begin()); }
	}

	void FWindowList::Read(IGameWindow* InWindow, const FPortOptions& Options, const FTextLanguages& InLanguages)
	{
		Window = InWindow;
		bCounts = Options.bFrameCounter;
		bPauses = Options.bPausesInBackground;
		bSounds = Options.bSoundInBackground;
		Languages = InLanguages;
		Language = Options.Language;
		Listed = {EItem::Language};
		if (Window != nullptr)
		{
			if (Window->Files() != nullptr) { Listed.insert(Listed.end(), {EItem::GameFiles, EItem::Log}); }
			if (1 < Window->Displays()) { Listed.push_back(EItem::Display); }
			if (Window->HasFrame()) { Listed.push_back(EItem::Mode); }
			Listed.insert(Listed.end(), {EItem::Size, EItem::VerticalSync, EItem::FrameLimit, EItem::FrameCounter});
			if (Window->Graphics()) { Listed.push_back(EItem::Graphics); }
			Stood = {};
			Follow();
			Pace = Window->Pace();
			Limits.assign(FrameLimits.begin(), FrameLimits.end());
			PutAmong(Limits, Pace.Most);
		}
		if (Window == nullptr || Window->HasFrame()) { Listed.insert(Listed.end(), {EItem::Pauses, EItem::Sounds}); }
		Listed.push_back(EItem::Defaults);
	}

	void FWindowList::Hand(FPortOptions& Into) const
	{
		Into.Language = Language;
		Into.bFrameCounter = bCounts;
		Into.bPausesInBackground = bPauses;
		Into.bSoundInBackground = bSounds;
	}

	int32 FWindowList::Title() const { return PortLine::Window; }

	void FWindowList::Follow()
	{
		if (IDeviceFiles* const Files = Window != nullptr ? Window->Files() : nullptr)
		{
			if (const std::optional<EPutFile> Put = Files->TakePut()) { LogPut = *Put != EPutFile::Left ? Put : std::nullopt; }
		}
		// A window put away has no size.
		if (const FWindowShape Now = Window != nullptr ? Window->Shape() : Stood; Now != Stood && 0 < Now.Size.Width && 0 < Now.Size.Height)
		{
			Stood = Now;
			Choose(Now.Mode, Now.Display);
		}
	}

	void FWindowList::Choose(EWindowMode Mode, int32 Display)
	{
		Sizes = Window->Sizes(Mode, Display);
		std::ranges::sort(Sizes);
		if (Mode == Stood.Mode && Display == Stood.Display) { Chosen.Size = Stood.Size; }
		else if (Mode != Chosen.Mode || std::ranges::find(Sizes, Chosen.Size) == Sizes.end())
		{
			// Another display may have no room for the size there was.
			Chosen.Size = FirstSize(Sizes, Window->Free(Display));
		}
		Chosen.Mode = Mode;
		Chosen.Display = Display;
		// One drawn to a size of its own is among them.
		PutAmong(Sizes, Chosen.Size);
	}

	void FWindowList::Keep(const FWindowPace& Wanted)
	{
		if (Pace == Wanted) { return; }
		Pace = Wanted;
		Window->Take(Pace);
	}

	bool FWindowList::ChoosesPicture() const { return Window != nullptr && Window->Enlarges() && Chosen.Mode == EWindowMode::FullScreen; }

	int32 FWindowList::PictureOf(const std::vector<FWindowSize>& Offered, int32 MostLines)
	{
		const auto Now = std::ranges::find(Offered, MostLines, &FWindowSize::Height);
		return static_cast<int32>((Now != Offered.end() ? Now : Offered.end() - 1) - Offered.begin());
	}

	int32 FWindowList::LineOf(int32 Place) const
	{
		switch (ItemAt(Place))
		{
		case EItem::Language: return PortLine::Language;
		case EItem::GameFiles: return PortLine::GameFiles;
		case EItem::Log: return PortLine::SaveLog;
		case EItem::Display: return PortLine::Display;
		case EItem::Mode: return PortLine::WindowMode;
		case EItem::Size: return PortLine::WindowSize;
		case EItem::VerticalSync: return PortLine::VerticalSync;
		case EItem::FrameLimit: return PortLine::FrameLimit;
		case EItem::FrameCounter: return PortLine::FrameCounter;
		case EItem::Graphics: return PortLine::GraphicsApi;
		case EItem::Pauses: return PortLine::PausesInBackground;
		case EItem::Sounds: return PortLine::SoundInBackground;
		default: return PortLine::Defaults;
		}
	}

	int32 FWindowList::HelpOf(int32 Place) const
	{
		switch (ItemAt(Place))
		{
		case EItem::Language: return PortLine::LanguageHelp;
		case EItem::GameFiles: return PortLine::GameFilesHelp;
		case EItem::Log: return PortLine::SaveLogHelp;
		case EItem::Display: return PortLine::DisplayHelp;
		case EItem::Mode: return PortLine::WindowModeHelp;
		case EItem::Size: return ChoosesPicture() ? PortLine::PictureSizeHelp : PortLine::WindowSizeHelp;
		case EItem::VerticalSync: return PortLine::VerticalSyncHelp;
		case EItem::FrameLimit: return PortLine::FrameLimitHelp;
		case EItem::FrameCounter: return PortLine::FrameCounterHelp;
		case EItem::Graphics: return PortLine::GraphicsApiHelp;
		case EItem::Pauses: return PortLine::PausesInBackgroundHelp;
		case EItem::Sounds: return PortLine::SoundInBackgroundHelp;
		default: return PortLine::DefaultsHelp;
		}
	}

	FListValue FWindowList::Value(int32 Place) const
	{
		const auto Words = [](int32 Now, int32 Choices, int32 Line)
		{
			return FListValue{.Shown = FListValue::EShown::Words, .Value = Now, .Count = Choices, .Line = Line};
		};
		const auto Switch = [&Words](bool bOn) { return Words(bOn ? 1 : 0, 2, bOn ? PortLine::On : PortLine::Off); };
		switch (ItemAt(Place))
		{
		case EItem::Language:
		{
			const ELanguage Now = Languages.Of(Language);
			return Words(PlaceAmong(Languages.Offered, Now), static_cast<int32>(Languages.Offered.size()), PortLine::FirstLanguage + static_cast<int32>(Now));
		}
		case EItem::Log:
			return LogPut ? FListValue{.Shown = FListValue::EShown::Told, .Line = *LogPut == EPutFile::Done ? PortLine::ExportDone : PortLine::ExportFailed} : FListValue{};
		case EItem::Display: return Words(Chosen.Display, std::max(Window->Displays(), Chosen.Display + 1), NumberLine::Of(Chosen.Display + 1));
		case EItem::Mode:
			return Words(static_cast<int32>(Chosen.Mode), static_cast<int32>(EWindowMode::Count),
				PortLine::FirstWindowMode + static_cast<int32>(Chosen.Mode));
		case EItem::Size:
		{
			if (ChoosesPicture())
			{
				const std::vector<FWindowSize> Offered = Pictures();
				const int32 Now = PictureOf(Offered, Pace.MostLines);
				return Words(Now, static_cast<int32>(Offered.size()), SizeLine::Of(Offered[static_cast<std::size_t>(Now)]));
			}
			const int32 Line = SizeLine::Of(Chosen.Size);
			if (Chosen.Mode == EWindowMode::FullScreen)
			{
				return {.Shown = FListValue::EShown::Told, .Line = Line};
			}
			return Words(PlaceAmong(Sizes, Chosen.Size), static_cast<int32>(Sizes.size()), Line);
		}
		case EItem::VerticalSync: return Switch(Pace.bVerticalSync);
		case EItem::FrameLimit:
			return Words(PlaceAmong(Limits, Pace.Most), static_cast<int32>(Limits.size()), Pace.Most == 0 ? PortLine::Off : NumberLine::Of(Pace.Most));
		case EItem::FrameCounter: return Switch(bCounts);
		case EItem::Graphics:
		{
			const int32 Now = static_cast<int32>(Window->Graphics().value_or(EGraphicsApi::DirectX12));
			return Words(Now, static_cast<int32>(EGraphicsApi::Count), PortLine::FirstGraphicsApi + Now);
		}
		case EItem::Pauses: return Switch(bPauses);
		case EItem::Sounds: return Switch(bSounds);
		default: return {};
		}
	}

	void FWindowList::Change(int32 Place, int32 Side)
	{
		const FListValue Now = Value(Place);
		if (!Now.HasOn(Side))
		{
			return;
		}
		const int32 Next = Now.Value + Side;
		switch (ItemAt(Place))
		{
		case EItem::Language: Language = Languages.Offered[static_cast<std::size_t>(Next)]; break;
		case EItem::Display:
			Choose(Chosen.Mode, Next);
			Window->Take(Chosen);
			break;
		case EItem::Mode:
			Choose(static_cast<EWindowMode>(Next), Chosen.Display);
			Window->Take(Chosen);
			break;
		case EItem::Size:
			if (ChoosesPicture())
			{
				const int32 Lines = Pictures()[static_cast<std::size_t>(Next)].Height;
				Keep({Pace.bVerticalSync, Pace.Most, Lines < Chosen.Size.Height ? Lines : 0});
				break;
			}
			Chosen.Size = Sizes[static_cast<std::size_t>(Next)];
			Window->Take(Chosen);
			break;
		case EItem::VerticalSync: Keep({Next != 0, Pace.Most, Pace.MostLines}); break;
		case EItem::FrameLimit: Keep({Pace.bVerticalSync, Limits[static_cast<std::size_t>(Next)], Pace.MostLines}); break;
		case EItem::FrameCounter: bCounts = Next != 0; break;
		case EItem::Graphics: Window->DrawBy(static_cast<EGraphicsApi>(Next)); break;
		case EItem::Pauses: bPauses = Next != 0; break;
		case EItem::Sounds: bSounds = Next != 0; break;
		default: break;
		}
	}

	void FWindowList::Take(int32 Place)
	{
		switch (ItemAt(Place))
		{
		case EItem::GameFiles: Window->Files()->PickGames(); break;
		case EItem::Log: Window->Files()->PutLog(); break;
		default: SetBack(); break;
		}
	}

	void FWindowList::SetBack()
	{
		// The language stays, for whoever has chosen one may not read the one there was; and so do the display, and what draws the game: the
		// other may not start on this computer.
		const FPortOptions AsNew;
		bCounts = AsNew.bFrameCounter;
		bPauses = AsNew.bPausesInBackground;
		bSounds = AsNew.bSoundInBackground;
		if (Window == nullptr) { return; }
		Keep(Window->PaceAsNew());
		if (Chosen.Mode != FWindowShape{}.Mode)
		{
			Choose(FWindowShape{}.Mode, Chosen.Display);
			Window->Take(Chosen);
		}
	}
}
