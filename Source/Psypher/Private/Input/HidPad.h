#pragma once

#if PLATFORM_WINDOWS

#include "CoreMinimal.h"
#include "Input/HidGamepads.h"
#include "Input/SwitchGamepads.h"

#include "Windows/AllowWindowsPlatformTypes.h"
#include "Windows/WindowsHWrapper.h"
#include <hidsdi.h>
#include "Windows/HideWindowsPlatformTypes.h"

#include <span>
#include <vector>

/** A HID gamepad open for reading and writing, overlapped. */
class FHidPad
{
public:
	/** Opens the HID device at Path if it is a gamepad the port reads (not XInput's), a Switch gamepad set up; null otherwise. Any thread. */
	static TUniquePtr<FHidPad> Open(const FString& Path);

	~FHidPad();

	const FString& Path() const { return DevicePath; }
	const FString& Name() const { return DeviceName; }

	/** Its name, vendor and product numbers, as the log names it. */
	FString Description() const;

	/** Starts reading its reports, unless a read is already under way; false if it cannot. On the thread that reads them. */
	bool StartReading();

	/** Reads the reports that arrived since the last call into Reading; false once the gamepad has gone. Now in seconds. */
	bool Read(Psypher::FGamepadReading& Reading, double Now);

	/** Turns its large motor from now on, of 255 (0: it rests): told to those the port knows how to, as they are read. */
	void Shake(uint8 Strength) { Shaking = Strength; }

private:
	friend class FHidPadSwitchLink;

	/** An axis or the hat of a gamepad read through its HID description, and its logical range. */
	struct FHidValue
	{
		USAGE Usage = 0;
		USHORT Collection = 0;
		LONG Minimum = 0;
		LONG Maximum = 0;
		USHORT BitSize = 0;
	};

	FHidPad() = default;

	/** The report that turns its motor so (none: the port does not know how). */
	std::vector<uint8> ShakingReport(uint8 Strength);
	/** Its motor told what it is to do, unless it does that already. */
	void SendShaking(double Now);
	bool IsWriting();
	bool BeginWrite(std::span<const uint8> Report);
	bool WriteNow(std::span<const uint8> Report, uint32 Milliseconds);
	std::span<const uint8> ReadNow(uint32 Milliseconds);
	void SetUpSwitch();
	void Interpret(TConstArrayView<uint8> Report, Psypher::FGamepadReading& Reading);
	bool TakeControls(TConstArrayView<uint8> Report);
	void FindValues();

	FString DevicePath;
	FString DeviceName;
	USHORT VendorId = 0;
	USHORT ProductId = 0;
	HANDLE Handle = INVALID_HANDLE_VALUE;
	Psypher::EHidGamepadModel Model = Psypher::EHidGamepadModel::Other;
	bool bBluetooth = false;
	bool bAdapter = false;
	PHIDP_PREPARSED_DATA Preparsed = nullptr;
	TArray<FHidValue> Values;
	TArray<USAGE> Usages;
	Psypher::FHidControls Controls;
	Psypher::FSwitchSticks Sticks;
	double LastReport = 0.0;
	double LastKeptOnUsb = 0.0;
	/** How its motor is to turn, how it was told to last, when, and how many reports have told it. */
	uint8 Shaking = 0, ShakingSent = 0, ShakesSent = 0;
	double LastShaken = 0.0;
	TArray<uint8> ReadBuffer;
	TArray<uint8> WriteBuffer;
	int32 OutputLength = 0;
	OVERLAPPED ReadOverlapped{};
	OVERLAPPED WriteOverlapped{};
	bool bReading = false;
	bool bWriting = false;
};

/** The gamepads among the HID devices present, but those already open. Any thread. */
TArray<TUniquePtr<FHidPad>> FindHidPads(const TSet<FString>& Open);

#endif
