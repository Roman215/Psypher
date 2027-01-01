#pragma once

#include "Simulation/RefinedScene.h"

namespace Psypher
{
	struct FSceneInteraction
	{
		std::optional<uint32> CurrentSwitch;
		bool ConversationStarted = false, InteractionActive = false, PlayerExitRequested = false;
		bool HasInteractionPrompt = false;
	};

	/** The switch alternates between a waiting page and the conversation at page zero.
	 * Page actions are delivered synchronously so actor and speech ownership change in order. */
	class ISceneSwitchPages
	{
	public:
		virtual bool Playing() const = 0;
		virtual void StartPage(uint16 Index, bool PositionActors) = 0;
		virtual void EndPage(bool KeepSpeech) = 0;
		virtual void RewindPage() = 0;

	protected:
		~ISceneSwitchPages() = default;
	};

	class PSYPHERCORE_API FSceneSwitchCycle
	{
	public:
		explicit FSceneSwitchCycle(uint32 Id) : SceneId(Id) {}
		bool InConversation() const { return Conversation; }
		bool AdvancePending() const { return Advance; }

		/** A switch action on a stopped scene attempts a start. Otherwise it latches a phase change. */
		void Request(ISceneSwitchPages& Pages, const FSceneScript& Script, FSceneInteraction& Interaction);
		/** After the page and its skip pass. A suspended or preparing scene does not reach this point. */
		void FinishPass(ISceneSwitchPages& Pages, const FSceneScript& Script, FSceneInteraction& Interaction,
			bool PastPageEnd, bool CancelPressed);
		void Release(FSceneInteraction& Interaction) const;

	private:
		void Start(ISceneSwitchPages& Pages, const FSceneScript& Script, FSceneInteraction& Interaction,
			bool PositionActors);
		uint32 SceneId;
		bool Conversation = false, Advance = false;
	};
}
