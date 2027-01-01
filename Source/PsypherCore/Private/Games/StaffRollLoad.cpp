#include "Games/StaffRollLoad.h"

#include "Formats/StaffRoll.h"
#include "Games/RefinedStageSound.h"
#include "Simulation/Pace.h"

#include <array>
#include <string_view>

namespace Psypher
{
	using namespace Presentation;

	TResult<FStaffRollView> LoadStaffRoll(const FGameFiles& Files, FScenePictures& Pictures, FSceneAnimations& Animations,
		FRefinedStageSound* Heard, bool bWhole, bool bMayLeave)
	{
		/** The whole roll has a music of its own; how long one takes unheard. */
		constexpr int32 WholeRollMusic = 413, UnheardRoll = 14400;
		const std::array<std::string_view, 2> SetFiles{"GUI/REHD_StaffRoll.mbs", bWhole ? "GUI/REHD_Fin3.mbs" : "GUI/REHD_Fin2.mbs"};
		const std::array<std::string_view, 2> PictureFiles{"GUI/HD_StaffRoll.ftx", bWhole ? "GUI/HD_Fin3.ftx" : "GUI/HD_Fin2.ftx"};
		std::array<FSpriteSheet, 2> Art;
		for (std::size_t Index = 0; Index < Art.size(); ++Index)
		{
			const auto Set = Animations.Load(Files, SetFiles[Index]);
			if (!Set) { return Set.Error(); }
			const auto Picture = Pictures.Load(Files, PictureFiles[Index]);
			if (!Picture) { return Picture.Error(); }
			Art[Index].Sprites = *Set;
			Art[Index].Picture = *Picture;
		}
		const auto Bytes = Files.Read(bWhole ? "StaffRoll/RE_StaffRoll_Complete.txt" : "StaffRoll/RE_StaffRoll_True.txt");
		if (!Bytes) { return Bytes.Error(); }
		const auto Names = ReadStaffRollLines(*Bytes);
		if (!Names) { return Names.Error(); }

		int32 Steps = UnheardRoll;
		if (Heard != nullptr)
		{
			FRefinedSound& Sound = Heard->Owner();
			if (bWhole) { Sound.PlayMusic(WholeRollMusic, 0); }
			constexpr float Thousand = 1000.0f;
			const int32 Left = Sound.MusicLength() - (bWhole ? 0 : static_cast<int32>(Sound.MusicTime()));
			Steps = Simulation::TruncateToInt32(static_cast<float>(Left) / Thousand * Simulation::StepsPerSecond);
		}
		return FStaffRollView::Make(Art[0], Art[1], *Names, bWhole, Steps, bMayLeave);
	}
}
