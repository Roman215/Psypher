#pragma once

#include "CoreMinimal.h"
#include "HAL/PlatformProcess.h"

#include <span>

/**
 * A capture's frames as a video, at the game's own pace: each handed to ffmpeg as it is drawn, its sound kept beside the
 * video and joined to it at the end. However long it is, it stays small enough to be sent to someone (below 20 MB).
 */
class FCaptureVideo
{
public:
	~FCaptureVideo() { Finish(); }

	/** Starts the encoder on a file of so many of the game's frames, each so many pictures; whatever was there is written over. */
	bool Start(const FString& Encoder, const FString& File, FIntPoint Size, int32 FrameCount, int32 PicturesEach);
	bool Started() const { return Process.IsValid(); }
	bool Add(const TArray<FColor>& Pixels);
	/** A frame's sound: 48,000 Hz stereo, left and right by turns. */
	bool AddSound(std::span<const float> Stereo);
	/** Closes the video and waits for it to be whole; false when the encoder could not make it. */
	bool Finish();

private:
	/** The pictures and the sound made one file. */
	bool Join();

	FString Program, Whole, Pictures, Sound;
	TUniquePtr<FArchive> SoundFile;
	FProcHandle Process;
	void* Frames = nullptr;
};
