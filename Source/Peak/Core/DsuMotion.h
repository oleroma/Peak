// Motion over the network in the cemuhook "DSU" protocol, which phone and pad tools serve on UDP port 26760.
// Packet layout: https://github.com/v1993/cemuhook-protocol
//
// That document leaves the directions of the motion axes open. They follow DS4Windows (UdpServer.cs with
// DS4Sixaxis.cs), which turns the DualShock 4's own readings, the frame of GyroAim.h, into packets, and
// Dolphin (DualShockUDPClient.cpp), which names the same directions when it reads them:
//   acceleration: all three axes negated, so a level controller at rest reads -1 on y
//   gyro pitch:   positive tilts the front up          = +x here
//   gyro yaw:     positive turns right, clockwise      = -y here
//   gyro roll:    positive rolls right, clockwise      = -z here
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "PadReports.h"

namespace PeakCore
{
constexpr uint16_t DsuVersion = 1001;
constexpr size_t DsuHeaderSize = 20; // with the message type, which the length field counts as payload
constexpr size_t DsuDataSize = 100;
constexpr size_t DsuMaxRequestSize = 28;
constexpr int DsuSlots = 4;
/** After this long without motion the stream counts as gone and another source may take over. */
constexpr double DsuFreshSeconds = 0.5;
/** Buttons are let go sooner. A server that sends them repeats its state far more often than this. */
constexpr double DsuReleaseSeconds = 0.25;

enum class DsuMessage : uint32_t { None = 0, Version = 0x100000, Ports = 0x100001, Data = 0x100002 };

inline uint32_t DsuRead32(const uint8_t* p)
{
	return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8)
		| (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}
inline void DsuWrite32(uint8_t* p, uint32_t v)
{
	for (int i = 0; i < 4; ++i)
	{
		p[i] = static_cast<uint8_t>((v >> (8 * i)) & 0xFFu);
	}
}
inline double DsuReadFloat(const uint8_t* p)
{
	const uint32_t bits = DsuRead32(p);
	float value = 0.0f;
	std::memcpy(&value, &bits, sizeof(value));
	return static_cast<double>(value);
}

/** The usual CRC32 (zlib, Ethernet) of a packet whose own checksum field, bytes 8 to 11, counts as zero. */
inline uint32_t DsuCrc(const uint8_t* data, size_t size)
{
	uint32_t crc = 0xFFFFFFFFu;
	for (size_t i = 0; i < size; ++i)
	{
		crc ^= i >= 8 && i < 12 ? 0u : data[i];
		for (int bit = 0; bit < 8; ++bit)
		{
			crc = (crc >> 1) ^ ((crc & 1u) ? 0xEDB88320u : 0u);
		}
	}
	return ~crc;
}

/** Fills in everything but the payload after the message type, which must be in place already. */
inline void DsuSeal(uint8_t* packet, size_t size, const char* magic, uint32_t senderId, DsuMessage type)
{
	std::memcpy(packet, magic, 4);
	DsuWrite32(packet + 4, static_cast<uint32_t>(DsuVersion) | (static_cast<uint32_t>(size - 16) << 16));
	DsuWrite32(packet + 12, senderId);
	DsuWrite32(packet + 16, static_cast<uint32_t>(type));
	DsuWrite32(packet + 8, DsuCrc(packet, size));
}

struct DsuRequest
{
	std::array<uint8_t, DsuMaxRequestSize> Bytes{};
	size_t Size = 0;
};

/** Asks for the version, for all four slots, or for data from every controller. Data stops unless asked for again. */
inline DsuRequest MakeDsuRequest(DsuMessage type, uint32_t clientId)
{
	DsuRequest request;
	uint8_t* payload = request.Bytes.data() + DsuHeaderSize;
	request.Size = DsuHeaderSize;
	if (type == DsuMessage::Ports)
	{
		DsuWrite32(payload, DsuSlots);
		for (int slot = 0; slot < DsuSlots; ++slot)
		{
			payload[4 + slot] = static_cast<uint8_t>(slot);
		}
		request.Size += 8;
	}
	else if (type == DsuMessage::Data)
	{
		request.Size += 8; // all zero: no filter by slot or address
	}
	DsuSeal(request.Bytes.data(), request.Size, "DSUC", clientId, type);
	return request;
}

/** Checks a packet from a server and tells what it is. None means damaged or foreign. */
inline DsuMessage CheckDsuReply(const uint8_t* data, size_t size)
{
	if (size < DsuHeaderSize || std::memcmp(data, "DSUS", 4) != 0)
	{
		return DsuMessage::None;
	}
	const uint32_t versionAndLength = DsuRead32(data + 4);
	const size_t whole = 16 + (versionAndLength >> 16);
	if ((versionAndLength & 0xFFFFu) > DsuVersion || whole < DsuHeaderSize || whole > size
		|| DsuCrc(data, whole) != DsuRead32(data + 8))
	{
		return DsuMessage::None;
	}
	const DsuMessage type = static_cast<DsuMessage>(DsuRead32(data + 16));
	const bool known = type == DsuMessage::Version || type == DsuMessage::Ports
		|| (type == DsuMessage::Data && whole >= DsuDataSize);
	return known ? type : DsuMessage::None;
}

struct DsuPacket
{
	uint32_t ServerId = 0;
	uint32_t Counter = 0;
	uint64_t TimeUs = 0;
	int Slot = 0;
	bool Connected = false;
	Vec3 GyroDegPerSec; // in the frame of GyroAim.h
	Vec3 AccelG{0, 1, 0};
	PadState Pad; // buttons, sticks and triggers only
};

/** The buttons, sticks and triggers of a data packet. The letters in the protocol stand where Nintendo has them. */
inline PadState ReadDsuPad(const uint8_t* data)
{
	static constexpr PadButton First[8] = {PadShare, PadL3, PadR3, PadOptions, PadUp, PadRight, PadDown, PadLeft};
	static constexpr PadButton Second[8] = {PadL2, PadR2, PadL1, PadR1, PadTriangle, PadCircle, PadCross, PadSquare};
	PadState pad;
	for (size_t bit = 0; bit < 8; ++bit)
	{
		pad.Buttons |= (data[36] >> bit) & 1 ? First[bit] : 0u;
		pad.Buttons |= (data[37] >> bit) & 1 ? Second[bit] : 0u;
	}
	pad.Buttons |= data[39] ? PadTouch : 0u;
	if (data[40] | data[41] | data[42] | data[43]) // all zero comes from motion servers that leave the sticks out
	{
		const auto stick = [](uint8_t v) { return v == 128 ? 0.0 : Clamp((v - 127.5) / 127.5, -1.0, 1.0); };
		pad.LeftX = stick(data[40]);
		pad.LeftY = stick(data[41]);
		pad.RightX = stick(data[42]);
		pad.RightY = stick(data[43]);
	}
	// A server without analog triggers only sets the button.
	const auto trigger = [](uint8_t v, bool pressed) { return v == 0 && pressed ? 1.0 : v / 255.0; };
	pad.RightTrigger = trigger(data[54], (pad.Buttons & PadR2) != 0);
	pad.LeftTrigger = trigger(data[55], (pad.Buttons & PadL2) != 0);
	return pad;
}

inline bool SamePadInput(const PadState& a, const PadState& b)
{
	return a.Buttons == b.Buttons && a.LeftX == b.LeftX && a.LeftY == b.LeftY && a.RightX == b.RightX && a.RightY == b.RightY
		&& a.LeftTrigger == b.LeftTrigger && a.RightTrigger == b.RightTrigger;
}

/** Something is pressed or clearly moved, so somebody plays with it. */
inline bool IsPadTouched(const PadState& p)
{
	constexpr double moved = 0.25;
	return p.Buttons != 0 || p.LeftTrigger > moved || p.RightTrigger > moved || std::hypot(p.LeftX, p.LeftY) > moved
		|| std::hypot(p.RightX, p.RightY) > moved;
}

inline bool ParseDsuData(const uint8_t* data, size_t size, DsuPacket& out)
{
	if (CheckDsuReply(data, size) != DsuMessage::Data || data[20] >= DsuSlots)
	{
		return false;
	}
	double motion[6];
	for (size_t i = 0; i < 6; ++i)
	{
		motion[i] = DsuReadFloat(data + 76 + 4 * i);
		// Far beyond any sensor. Written so that NaN fails too: one would poison the aim for good.
		if (!(std::fabs(motion[i]) < 10000.0))
		{
			return false;
		}
	}
	out.ServerId = DsuRead32(data + 12);
	out.Slot = data[20];
	out.Connected = data[31] != 0;
	out.Counter = DsuRead32(data + 32);
	out.TimeUs = static_cast<uint64_t>(DsuRead32(data + 68)) | (static_cast<uint64_t>(DsuRead32(data + 72)) << 32);
	out.AccelG = {-motion[0], -motion[1], -motion[2]};
	out.GyroDegPerSec = {motion[3], -motion[4], -motion[5]};
	out.Pad = ReadDsuPad(data);
	return true;
}

/** Turns the packets of one controller into samples whose times add up, whatever the network did to them. */
class DsuStream
{
public:
	/** False when the packet adds no time: a repeat, a latecomer, or gyro news between two timestamps. */
	bool Feed(const DsuPacket& p, MotionSample& out)
	{
		const int64_t step = static_cast<int64_t>(p.TimeUs - LastUs);
		if (!Started || p.ServerId != ServerId || step < -RestartUs || step > GapUs)
		{
			// First contact, a restarted server, or a hole in which the motion is unknown: no time passes.
			Started = true;
			ServerId = p.ServerId;
			Accept(p);
			out = {p.GyroDegPerSec, p.AccelG, 0.0};
			return true;
		}
		if (step < 0)
		{
			return false; // overtaken on the way; the packet that overtook it covered its time
		}
		if (step == 0)
		{
			// The protocol moves the timestamp with the accelerometer only, so a faster gyro sends several
			// packets per timestamp. Their mean is applied as soon as the time they span is known.
			const bool repeat = static_cast<int32_t>(p.Counter - LastCounter) <= 0 || Length(p.GyroDegPerSec - LastGyro) <= 0.0;
			if (!repeat)
			{
				HeldGyro += p.GyroDegPerSec;
				++Held;
				LastCounter = p.Counter;
				LastGyro = p.GyroDegPerSec;
			}
			return false;
		}
		out.GyroDegPerSec = (HeldGyro + p.GyroDegPerSec) * (1.0 / (Held + 1));
		out.AccelG = p.AccelG;
		out.DeltaSeconds = static_cast<double>(step) * 1e-6;
		Accept(p);
		return true;
	}

private:
	static constexpr int64_t GapUs = 100000;     // the longest step GyroAim integrates
	static constexpr int64_t RestartUs = 500000; // no packet is this late, so the clock was set back

	void Accept(const DsuPacket& p)
	{
		LastUs = p.TimeUs;
		LastCounter = p.Counter;
		LastGyro = p.GyroDegPerSec;
		HeldGyro = {};
		Held = 0;
	}

	uint64_t LastUs = 0;
	uint32_t ServerId = 0;
	uint32_t LastCounter = 0;
	Vec3 LastGyro, HeldGyro;
	int Held = 0;
	bool Started = false;
};

/** Follows one controller of a server that may serve four, and moves on only when that one falls silent. */
class DsuMotion
{
public:
	bool Feed(const DsuPacket& p, double nowSeconds, MotionSample& out)
	{
		if (!p.Connected || p.Slot < 0 || p.Slot >= DsuSlots
			|| (p.Slot != Active && Active >= 0 && nowSeconds - LastSeconds < DsuFreshSeconds)
			|| !Streams[static_cast<size_t>(p.Slot)].Feed(p, out))
		{
			return false;
		}
		Active = p.Slot;
		LastSeconds = nowSeconds;
		return true;
	}

	/** Whether the packet is from the controller being followed. Its buttons count even when its motion is old news. */
	bool Follows(const DsuPacket& p) const { return p.Connected && p.Slot == Active; }

private:
	std::array<DsuStream, DsuSlots> Streams;
	double LastSeconds = 0.0;
	int Active = -1;
};
}
