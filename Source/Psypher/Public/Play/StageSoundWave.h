#pragma once

#include "CoreMinimal.h"
#include "Sound/SoundWaveProcedural.h"

#include <memory>

#include "StageSoundWave.generated.h"

namespace Psypher
{
	class FSoundQueue;
}

/** The game's sound as the engine's mixer plays it: 48,000 Hz stereo, taken from the queue the game's steps fill, for as
 * long as the wave plays. */
UCLASS()
class PSYPHER_API UStageSoundWave final : public USoundWaveProcedural
{
	GENERATED_BODY()

public:
	/** The frames taken at a time: a hundredth of a second, so that what the game mixes is soon heard. */
	static constexpr int32 ChunkFrames = 512;

	UStageSoundWave(const FObjectInitializer& ObjectInitializer);

	/** What it plays; set before it starts. */
	void SetQueue(std::shared_ptr<Psypher::FSoundQueue> InQueue);

	virtual int32 OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples) override;

private:
	std::shared_ptr<Psypher::FSoundQueue> Queue;
};
