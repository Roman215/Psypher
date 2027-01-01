#include "CaptureVideo.h"

#include "HAL/FileManager.h"
#include "Misc/Paths.h"

namespace
{
	constexpr int32 FramesPerSecond = 60;
	/** The most bits a video holds, its container's own share left out of the 20 MB; and its sound's a second. */
	constexpr int64 MostBits = 19'000'000LL * 8, SoundBits = 192'000;
}

bool FCaptureVideo::Start(const FString& Encoder, const FString& File, FIntPoint Size, int32 FrameCount,
	int32 PicturesEach)
{
	// The rate is held below the one that would fill the video, over any two seconds: the buffer may hold as much again.
	constexpr int32 BufferSeconds = 2;
	const int32 Seconds = FMath::DivideAndRoundUp(FMath::Max(FrameCount, 1), FramesPerSecond);
	const int64 Rate = (MostBits - SoundBits * Seconds) / (Seconds + BufferSeconds) / 1000;
	Program = Encoder;
	Whole = FPaths::ConvertRelativePathToFull(File);
	Pictures = FPaths::GetBaseFilename(Whole, false) + TEXT(".pictures.mp4");
	Sound = FPaths::GetBaseFilename(Whole, false) + TEXT(".sound.pcm");
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(Whole), true);
	SoundFile.Reset(IFileManager::Get().CreateFileWriter(*Sound));
	void* Read = nullptr;
	if (!SoundFile || !FPlatformProcess::CreatePipe(Read, Frames, true))
	{
		return false;
	}
	const FString Arguments = FString::Printf(TEXT("-y -loglevel error -f rawvideo -pix_fmt bgra -s %dx%d -r %d000/1001 -i - ")
		TEXT("-c:v libx264 -preset slow -crf 16 -maxrate %lldk -bufsize %lldk -pix_fmt yuv420p \"%s\""),
		Size.X, Size.Y, FramesPerSecond * PicturesEach, Rate, Rate * BufferSeconds, *Pictures);
	Process = FPlatformProcess::CreateProc(*Encoder, *Arguments, false, true, true, nullptr, 0, nullptr, nullptr, Read);
	// The encoder holds its own end of the pipe now; ours would keep it from ever seeing the last frame.
	FPlatformProcess::ClosePipe(Read, nullptr);
	if (!Process.IsValid())
	{
		FPlatformProcess::ClosePipe(nullptr, Frames);
		Frames = nullptr;
	}
	return Process.IsValid();
}

bool FCaptureVideo::Add(const TArray<FColor>& Pixels)
{
	const uint8* Data = reinterpret_cast<const uint8*>(Pixels.GetData());
	int32 Left = Pixels.Num() * static_cast<int32>(sizeof(FColor));
	while (0 < Left)
	{
		int32 Written = 0;
		if (!FPlatformProcess::WritePipe(Frames, Data, Left, &Written) || Written <= 0)
		{
			return false;
		}
		Data += Written;
		Left -= Written;
	}
	return true;
}

bool FCaptureVideo::AddSound(std::span<const float> Stereo)
{
	TArray<int16> Samples;
	Samples.Reserve(static_cast<int32>(Stereo.size()));
	for (const float Sample : Stereo)
	{
		Samples.Add(static_cast<int16>(FMath::RoundToInt(FMath::Clamp(Sample, -1.0f, 1.0f) * 32767.0f)));
	}
	SoundFile->Serialize(Samples.GetData(), Samples.Num() * static_cast<int64>(sizeof(int16)));
	return !SoundFile->IsError();
}

bool FCaptureVideo::Join()
{
	const FString Arguments = FString::Printf(TEXT("-y -loglevel error -i \"%s\" -f s16le -ar 48000 -ac 2 -i \"%s\" ")
		TEXT("-c:v copy -c:a aac -b:a %lld -movflags +faststart \"%s\""), *Pictures, *Sound, SoundBits, *Whole);
	int32 Code = 1;
	const bool bJoined = FPlatformProcess::ExecProcess(*Program, *Arguments, &Code, nullptr, nullptr) && Code == 0;
	if (bJoined)
	{
		IFileManager::Get().Delete(*Pictures);
		IFileManager::Get().Delete(*Sound);
	}
	return bJoined;
}

bool FCaptureVideo::Finish()
{
	if (!Process.IsValid())
	{
		return true;
	}
	FPlatformProcess::ClosePipe(nullptr, Frames);
	Frames = nullptr;
	FPlatformProcess::WaitForProc(Process);
	int32 Code = 1;
	FPlatformProcess::GetProcReturnCode(Process, &Code);
	FPlatformProcess::CloseProc(Process);
	const bool bHeard = SoundFile->Close();
	SoundFile.Reset();
	return Code == 0 && bHeard && Join();
}
