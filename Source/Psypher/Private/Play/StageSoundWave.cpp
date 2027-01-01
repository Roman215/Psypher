#include "Play/StageSoundWave.h"

#include "Games/RefinedStageScene.h"
#include "Sound/SoundQueue.h"

UStageSoundWave::UStageSoundWave(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	NumChannels = 2;
	SetSampleRate(Psypher::FRefinedStageScene::MixRate);
	Duration = INDEFINITELY_LOOPING_DURATION;
	bLooping = true;
	// The engine's own default takes 85 ms at a time, which every sound would wait through before it is heard.
	NumSamplesToGeneratePerCallback = ChunkFrames * NumChannels;
	// The game goes on while its sound is turned all the way down.
	VirtualizationMode = EVirtualizationMode::PlayWhenSilent;
	bCanProcessAsync = true;
}

void UStageSoundWave::SetQueue(std::shared_ptr<Psypher::FSoundQueue> InQueue)
{
	Queue = MoveTemp(InQueue);
}

int32 UStageSoundWave::OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples)
{
	OutAudio.Reset();
	OutAudio.AddZeroed(NumSamples * sizeof(int16));
	if (Queue)
	{
		Queue->Take(std::span<Psypher::int16>(reinterpret_cast<Psypher::int16*>(OutAudio.GetData()), NumSamples));
	}
	return NumSamples;
}
