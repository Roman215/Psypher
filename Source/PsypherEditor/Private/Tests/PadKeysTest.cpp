#include "Input/PadKeys.h"
#include "Misc/AutomationTest.h"
#include "Slate/SceneViewport.h"
#include "UnrealClient.h"

#if WITH_DEV_AUTOMATION_TESTS

using Psypher::EPadAxis;
using Psypher::EPadButton;

namespace
{
	/** What a viewport hands on of a pad's sticks, taken as the game's viewport takes it. */
	class FStickClient final : public FViewportClient
	{
	public:
		virtual bool InputAxis(const FInputKeyEventArgs& Args) override
		{
			Keys.Push(Args.Key, Args.AmountDepressed);
			return true;
		}

		FPadKeys Keys;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPadKeysTest, "Psypher.Input.PadKeys",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPadKeysTest::RunTest(const FString&)
{
	FPadKeys Keys;
	Keys.Press(EKeys::Gamepad_FaceButton_Bottom);
	Keys.Release(EKeys::Gamepad_FaceButton_Bottom);
	TestTrue(TEXT("A press let go between two steps is held for one"), Keys.Take().Held(EPadButton::Cross));
	TestFalse(TEXT("and for no more"), Keys.Take().Held(EPadButton::Cross));

	Keys.Press(EKeys::K);
	Keys.Press(EKeys::BackSpace);
	Keys.Take();
	Keys.Release(EKeys::K);
	TestTrue(TEXT("A button two keys hold stays held until both are let go"), Keys.Take().Held(EPadButton::Circle));
	Keys.Release(EKeys::BackSpace);
	TestFalse(TEXT("then no longer"), Keys.Take().Held(EPadButton::Circle));

	Keys.Press(EKeys::A);
	const Psypher::FPadState Left = Keys.Take();
	TestEqual(TEXT("A key of a stick's pushes it all the way, however often it was pressed"), Left.Axis(EPadAxis::LeftX), -1.0f);
	TestTrue(TEXT("It is told as struck, and the keyboard as what is played with"),
		Left.Struck == Psypher::KeyNamed("A") && Left.Device == Psypher::EButtonStyle::Keyboard);
	Keys.Press(EKeys::D);
	const Psypher::FPadState Both = Keys.Take();
	TestEqual(TEXT("Two ways at once are none"), Both.Axis(EPadAxis::LeftX), 0.0f);
	TestTrue(TEXT("and a key held is struck but once"), Both.Struck == Psypher::KeyNamed("D") && Keys.Take().Struck == Psypher::NoKey);

	Psypher::FKeyBindings Given;
	Given.Give(Psypher::PadControl::Of(EPadButton::Cross), Psypher::KeyNamed("LeftMouseButton"));
	Keys.SetBindings(Given);
	TestEqual(TEXT("Keys given anew let go of what was held"), Keys.Take().Axis(EPadAxis::LeftX), 0.0f);
	Keys.Press(EKeys::LeftMouseButton);
	TestTrue(TEXT("and the mouse may hold a button"), Keys.Take().Held(EPadButton::Cross));
	Keys.Release(EKeys::LeftMouseButton);

	Keys.Press(EKeys::Gamepad_LeftShoulder);
	TestTrue(TEXT("A pad with no name shows Xbox's buttons"), Keys.Take().Device == Psypher::EButtonStyle::Xbox);
	Keys.Release(EKeys::Gamepad_LeftShoulder);

	Psypher::FPadButtons OnPad;
	OnPad.Give(EPadButton::R1, EPadButton::Square);
	Keys.SetBindings(Given, OnPad);
	Keys.Press(EKeys::Gamepad_FaceButton_Left);
	const Psypher::FPadState Moved = Keys.Take();
	TestTrue(TEXT("A button given to another is that one"), Moved.Held(EPadButton::R1) && !Moved.Held(EPadButton::Square));
	TestTrue(TEXT("and is told as itself where one is asked for, once"), Moved.StruckButton == EPadButton::Square && !Keys.Take().StruckButton);
	Keys.SetBindings(Given);
	TestTrue(TEXT("What was held is let go as they change"), Keys.Take().Buttons.none());

	const FKey Reset[] = {EKeys::Gamepad_LeftShoulder, EKeys::Gamepad_RightShoulder, EKeys::Gamepad_Special_Left, EKeys::Gamepad_Special_Right};
	for (const FKey& Each : Reset)
	{
		TestFalse(TEXT("Some of the reset's buttons ask for nothing"), Keys.TakeReset());
		Keys.Press(Each);
		Keys.Take();
	}
	TestTrue(TEXT("All four at once ask for the reset"), Keys.TakeReset());
	Keys.Take();
	TestFalse(TEXT("and held on, for no other"), Keys.TakeReset());
	Keys.Release(EKeys::Gamepad_Special_Left);
	Keys.Take();
	Keys.Press(EKeys::Gamepad_Special_Left);
	Keys.Take();
	TestTrue(TEXT("until one has been let go and pressed again"), Keys.TakeReset());
	Keys.ReleaseAll();

	Keys.Push(EKeys::Gamepad_LeftY, 1.0f);
	TestEqual(TEXT("A stick pushed up points up, where the game's axis is the less"), Keys.Take().Axis(EPadAxis::LeftY), -1.0f);

	// As they come from a pad, through the engine's viewport: every stick up is up, and right is right.
	FStickClient Client;
	const TSharedRef<FSceneViewport> Viewport = MakeShared<FSceneViewport>(&Client, nullptr);
	for (const auto& [Key, Axis, Way] : {std::tuple{EKeys::Gamepad_LeftX, EPadAxis::LeftX, 1.0f}, {EKeys::Gamepad_LeftY, EPadAxis::LeftY, -1.0f},
		{EKeys::Gamepad_RightX, EPadAxis::RightX, 1.0f}, {EKeys::Gamepad_RightY, EPadAxis::RightY, -1.0f}})
	{
		Viewport->OnAnalogValueChanged(FGeometry(), FAnalogInputEvent(Key, FModifierKeysState(), INPUTDEVICEID_NONE, false, 0, 0, 1.0f));
		TestEqual(*FString::Printf(TEXT("%s pushed up or right"), *Key.ToString()), Client.Keys.Take().Axis(Axis), Way);
	}

	Keys.Press(EKeys::J);
	Keys.ReleaseAll();
	const Psypher::FPadState Rest = Keys.Take();
	TestTrue(TEXT("Everything let go at once"), Rest.Buttons.none() && Rest.Axis(EPadAxis::LeftY) == 0.0f);
	return true;
}

#endif
