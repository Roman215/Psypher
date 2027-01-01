#pragma once

#include "Presentation/DisplayList.h"
#include "Presentation/SceneDialoguePage.h"

#include <functional>

namespace Psypher::Tests
{
	class FDialoguePasses final : public ITaskDispatch
	{
	public:
		FDialoguePasses(Presentation::FSceneDialoguePage& Page, Presentation::FSceneBalloonTasks& Balloons,
			Presentation::ISceneDialogueStage& Stage, const Presentation::FSceneDialogueText& Text, bool UiFirst)
			: Page(Page), Balloons(Balloons), Stage(Stage), Text(Text)
		{
			if (UiFirst) { Ui = Tree.Create(Tree.Root()); }
			Actor = Tree.Create(Tree.Root());
			Scene = Tree.Create(Actor);
			if (!UiFirst) { Ui = Tree.Create(Tree.Root()); }
		}

		void OnTaskEvent(FTaskTree&, FTaskId Task, ETaskEvent Event) override
		{
			if (Task == Actor && Event == ETaskEvent::Logic && ActorLogic) { ActorLogic(); }
			if (Task == Actor && Event == ETaskEvent::Draw && ActorDraw) { ActorDraw(); }
			if (Task == Actor && Event == ETaskEvent::Final && ActorFinal) { ActorFinal(); }
			if (Task == Scene && Event == ETaskEvent::Logic) { Running = Page.UpdateTask(Held, Skip); }
			if (Task == Ui) { Balloons.RunPass(Event, List, Stage, 1, Text.Style, 17, Text.Arithmetic); }
		}

		Presentation::FDisplayFrame Frame(FTaskFrame Passes, bool Hold, bool Press)
		{
			Balloons.RemoveEnded();
			Held = Hold;
			Skip = Press;
			Tree.Update(*this, Passes);
			return List.FinishFrame();
		}

		bool Running = true;
		std::function<void()> ActorLogic, ActorDraw, ActorFinal;

	private:
		Presentation::FSceneDialoguePage& Page;
		Presentation::FSceneBalloonTasks& Balloons;
		Presentation::ISceneDialogueStage& Stage;
		const Presentation::FSceneDialogueText& Text;
		FTaskTree Tree;
		FTaskId Actor, Scene, Ui;
		Presentation::FDisplayList List;
		bool Held = false, Skip = false;
	};
}
