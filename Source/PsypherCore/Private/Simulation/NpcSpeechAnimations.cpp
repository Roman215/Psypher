#include "Simulation/NpcSpeechAnimations.h"

#include "Data/NpcSpeechAnimationData.h"
#include "Formats/ItemTree.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace Psypher
{
	const FNpcSpeechAnimations* FNpcSpeechAnimations::For(const FCharacterFields& Character)
	{
		if (!Character.Npc) { return nullptr; }
		const auto Key = std::pair{Character.ObjType, Character.VariType};
		const auto Id = [](const FNpcSpeechAnimations& Profile) { return std::pair{Profile.Type, Profile.Variant}; };
		const auto It = std::ranges::lower_bound(Profiles, Key, {}, Id);
		return It != std::end(Profiles) && Id(*It) == Key ? It : nullptr;
	}

	const FNpcSpeechAnimations& FNpcSpeechAnimations::Plain()
	{
		static constexpr FNpcSpeechAnimations Profile(-1, 0, ENpcTalkMode::None, 0.0f, 1.0f, 0.0f, {}, {});
		return Profile;
	}

	const FNpcSpeechAnimations& FNpcSpeechAnimations::OfMerchant(ENpcTalkMode Mode)
	{
		static constexpr auto With = [](ENpcTalkMode How)
		{
			return FNpcSpeechAnimations(-1, 0, How, 0.0f, 1.0f, 0.0f, {}, {});
		};
		static constexpr FNpcSpeechAnimations Keeping = With(ENpcTalkMode::KeepTime), Restarting = With(ENpcTalkMode::Restart),
			Changing = With(ENpcTalkMode::Transition);
		return Mode == ENpcTalkMode::Restart ? Restarting : Mode == ENpcTalkMode::Transition ? Changing : Keeping;
	}

	int32 FNpcSpeechAnimations::Resolve(int32 Request, float Facing, bool Cornelius) const
	{
		if (Request >= 10000) { return -1; }
		if (Request < 192) { return Request; }
		if (Type == 11 && Request == 224 && Cornelius) { return 32; }
		const auto Map = Facing < 0 && !Left.empty() ? Left : Default;
		const auto Index = static_cast<std::size_t>(Request - 192);
		return Index < Map.size() ? Map[Index] : Request;
	}
}
