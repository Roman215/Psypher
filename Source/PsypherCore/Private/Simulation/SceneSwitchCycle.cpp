#include "Simulation/SceneSwitchCycle.h"

namespace Psypher
{
	void FSceneSwitchCycle::Start(ISceneSwitchPages& Pages, const FSceneScript& Script,
		FSceneInteraction& Interaction, bool PositionActors)
	{
		if (Conversation && !Script.Pages.empty()) { Interaction.CurrentSwitch = SceneId; }
		const uint16 Index = Conversation ? 0 : 1;
		if (Index >= Script.Pages.size())
		{
			Conversation = !Conversation;
			return;
		}
		Pages.StartPage(Index, PositionActors);
	}

	void FSceneSwitchCycle::Request(ISceneSwitchPages& Pages, const FSceneScript& Script, FSceneInteraction& Interaction)
	{
		if (Pages.Playing()) { Advance = true; }
		else { Start(Pages, Script, Interaction, true); }
	}

	void FSceneSwitchCycle::FinishPass(ISceneSwitchPages& Pages, const FSceneScript& Script,
		FSceneInteraction& Interaction, bool PastPageEnd, bool CancelPressed)
	{
		if (Conversation)
		{
			const bool KeepSpeech = Interaction.ConversationStarted || PastPageEnd || Interaction.CurrentSwitch != SceneId;
			if (!KeepSpeech && !CancelPressed) { return; }
			Interaction.ConversationStarted = false;
			Interaction.InteractionActive = false;
			Pages.EndPage(KeepSpeech);
			Conversation = false;
			Start(Pages, Script, Interaction, false);
		}
		else if (Advance)
		{
			Pages.EndPage(false);
			Interaction.CurrentSwitch = SceneId;
			Advance = false;
			Conversation = true;
			Start(Pages, Script, Interaction, true);
		}
		else if (PastPageEnd) { Pages.RewindPage(); }
	}

	void FSceneSwitchCycle::Release(FSceneInteraction& Interaction) const
	{
		if (Interaction.CurrentSwitch == SceneId) { Interaction.CurrentSwitch.reset(); }
	}
}
