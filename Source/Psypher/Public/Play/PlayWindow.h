#pragma once

#include "CoreMinimal.h"
#include "Simulation/Interface/GameWindow.h"

class FViewport;
class UGameInstance;

/** The game's window as the options show and change it, by the engine's own settings, which it opens by the next time too. */
class FPlayWindow final : public Psypher::IGameWindow
{
public:
	explicit FPlayWindow(const UGameInstance& InGame);

	virtual Psypher::FWindowShape Shape() const override;
	virtual int32 Displays() const override;
	virtual std::vector<Psypher::FWindowSize> Sizes(Psypher::EWindowMode Mode, int32 Display) const override;
	virtual Psypher::FWindowSize Free(int32 Display) const override;
	virtual void Take(const Psypher::FWindowShape& Shape) override;
	virtual Psypher::FWindowPace Pace() const override;
	virtual void Take(const Psypher::FWindowPace& Pace) override;
	virtual std::optional<Psypher::EGraphicsApi> Graphics() const override;
	virtual void DrawBy(Psypher::EGraphicsApi Api) override;

private:
	const FViewport* Viewport() const;

	const UGameInstance& Game;
	/** The sizes the displays can be set to, asked for once: it takes a while, and the list is made anew as the window is drawn larger. */
	std::vector<Psypher::FWindowSize> Modes;
};
