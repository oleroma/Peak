// Tests for the DSU (cemuhook) motion protocol: bytes on the wire in, yaw, pitch and lean out.
#include <limits>
#include <vector>

#include <string>

#include "Check.h"
#include "DsuMotion.h"
#include "PhoneFlow.h"

using namespace PeakCore;

using Bytes = std::vector<uint8_t>;

/** Accelerometer x, y, z, then gyro pitch, yaw, roll, exactly as they stand in the packet. */
struct WireMotion
{
	double Values[6] = {0, -1, 0, 0, 0, 0};
};

static void Reseal(Bytes& packet)
{
	DsuWrite32(packet.data() + 8, DsuCrc(packet.data(), packet.size()));
}

static Bytes MakeData(uint32_t counter, uint64_t timeUs, const WireMotion& motion = {}, uint32_t server = 7, uint8_t slot = 0)
{
	Bytes packet(DsuDataSize);
	packet[20] = slot;
	packet[21] = 2;
	packet[31] = 1;
	DsuWrite32(packet.data() + 32, counter);
	DsuWrite32(packet.data() + 68, static_cast<uint32_t>(timeUs & 0xFFFFFFFFu));
	DsuWrite32(packet.data() + 72, static_cast<uint32_t>(timeUs >> 32));
	for (size_t i = 0; i < 6; ++i)
	{
		const float value = static_cast<float>(motion.Values[i]);
		uint32_t bits = 0;
		std::memcpy(&bits, &value, sizeof(bits));
		DsuWrite32(packet.data() + 76 + 4 * i, bits);
	}
	DsuSeal(packet.data(), packet.size(), "DSUS", server, DsuMessage::Data);
	return packet;
}

static DsuPacket Parsed(const Bytes& bytes)
{
	DsuPacket packet;
	EXPECT(ParseDsuData(bytes.data(), bytes.size(), packet));
	return packet;
}

static void TestChecksum()
{
	// zlib's value for eight characters, just short of the field that counts as zero.
	const char* text = "12345678";
	EXPECT(DsuCrc(reinterpret_cast<const uint8_t*>(text), 8) == 0x9AE0DAAFu);
	// A version request computed with Python's zlib: covers the header and the skipped field.
	const DsuRequest version = MakeDsuRequest(DsuMessage::Version, 0x12345678u);
	const uint8_t wanted[20] = {'D', 'S', 'U', 'C', 0xE9, 0x03, 0x04, 0x00, 0xC9, 0xBC, 0x7B, 0xB7,
		0x78, 0x56, 0x34, 0x12, 0x00, 0x00, 0x10, 0x00};
	EXPECT(version.Size == sizeof(wanted));
	EXPECT(std::memcmp(version.Bytes.data(), wanted, sizeof(wanted)) == 0);
}

static void TestRequests()
{
	const DsuRequest ports = MakeDsuRequest(DsuMessage::Ports, 1);
	EXPECT(ports.Size == 28);
	EXPECT(ports.Bytes[6] == 12 && ports.Bytes[7] == 0); // message type, count and four slots
	EXPECT(DsuRead32(ports.Bytes.data() + 16) == 0x100001u);
	EXPECT(DsuRead32(ports.Bytes.data() + 20) == 4u);
	EXPECT(ports.Bytes[24] == 0 && ports.Bytes[27] == 3);
	const DsuRequest data = MakeDsuRequest(DsuMessage::Data, 1);
	EXPECT(data.Size == 28);
	EXPECT(DsuRead32(data.Bytes.data() + 16) == 0x100002u);
	EXPECT(DsuRead32(data.Bytes.data() + 20) == 0u && DsuRead32(data.Bytes.data() + 24) == 0u);
	EXPECT(DsuRead32(data.Bytes.data() + 8) == DsuCrc(data.Bytes.data(), data.Size));
	// Our own requests must not pass for a server's answers.
	EXPECT(CheckDsuReply(data.Bytes.data(), data.Size) == DsuMessage::None);
}

static void TestRoundTrip()
{
	const uint64_t time = 0x0000000512345678u;
	Bytes bytes = MakeData(42, time, {{0.25, -0.5, 0.75, 10.0, 20.0, -30.5}}, 0xCAFEF00Du, 2);
	const DsuPacket p = Parsed(bytes);
	EXPECT(p.ServerId == 0xCAFEF00Du && p.Counter == 42 && p.TimeUs == time && p.Slot == 2 && p.Connected);
	EXPECT_NEAR(Length(p.AccelG - Vec3(-0.25, 0.5, -0.75)), 0, 1e-9);
	EXPECT_NEAR(Length(p.GyroDegPerSec - Vec3(10.0, -20.0, 30.5)), 0, 1e-9);
	bytes.resize(120); // padding after the declared length is ignored
	EXPECT(CheckDsuReply(bytes.data(), bytes.size()) == DsuMessage::Data);

	Bytes version(22);
	version[20] = 0xE9;
	version[21] = 0x03;
	DsuSeal(version.data(), version.size(), "DSUS", 7, DsuMessage::Version);
	EXPECT(CheckDsuReply(version.data(), version.size()) == DsuMessage::Version);
	DsuPacket none;
	EXPECT(!ParseDsuData(version.data(), version.size(), none));
}

static void TestMalformed()
{
	const Bytes good = MakeData(1, 1000);
	DsuPacket p;
	for (size_t size = 0; size < good.size(); ++size)
	{
		const Bytes cut(good.begin(), good.begin() + static_cast<std::ptrdiff_t>(size)); // its own block, for sanitizers
		EXPECT(!ParseDsuData(cut.data(), cut.size(), p));
	}
	for (size_t i = 0; i < good.size(); ++i)
	{
		Bytes flipped = good;
		flipped[i] = static_cast<uint8_t>(flipped[i] ^ 0x10);
		EXPECT(!ParseDsuData(flipped.data(), flipped.size(), p));
	}
	const auto rejects = [&](auto&& change)
	{
		Bytes bad = good;
		change(bad);
		Reseal(bad);
		EXPECT(!ParseDsuData(bad.data(), bad.size(), p));
	};
	rejects([](Bytes& b) { b[4] = 0xEA; });              // a later protocol version
	rejects([](Bytes& b) { b[6] = 0xFF; b[7] = 0xFF; }); // claims to be longer than it is
	rejects([](Bytes& b) { b[6] = 0; });                 // claims to have no message type
	rejects([](Bytes& b) { b[20] = 4; });                // no such slot
	for (const float value : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), -1e6f})
	{
		for (size_t at = 76; at < 100; at += 4)
		{
			rejects([&](Bytes& b) { std::memcpy(b.data() + at, &value, 4); });
		}
	}
	// A short packet that declares its length honestly is still no data packet.
	Bytes brief(60);
	DsuSeal(brief.data(), brief.size(), "DSUS", 7, DsuMessage::Data);
	EXPECT(!ParseDsuData(brief.data(), brief.size(), p));
}

static void TestTimestamps()
{
	const auto gyro = [](double pitch) { return WireMotion{{0, -1, 0, pitch, 0, 0}}; };
	DsuStream stream;
	MotionSample s;
	EXPECT(stream.Feed(Parsed(MakeData(1, 1000000)), s));
	EXPECT_NEAR(s.DeltaSeconds, 0, 0);
	EXPECT(stream.Feed(Parsed(MakeData(2, 1001000, gyro(5))), s));
	EXPECT_NEAR(s.DeltaSeconds, 0.001, 1e-12);
	EXPECT_NEAR(s.GyroDegPerSec.x, 5, 1e-9);
	EXPECT(!stream.Feed(Parsed(MakeData(2, 1001000, gyro(5))), s)); // the same packet twice

	// Number 4 overtakes 3: the time is counted once.
	EXPECT(stream.Feed(Parsed(MakeData(4, 1003000)), s));
	EXPECT_NEAR(s.DeltaSeconds, 0.002, 1e-12);
	EXPECT(!stream.Feed(Parsed(MakeData(3, 1002000)), s));
	EXPECT(stream.Feed(Parsed(MakeData(5, 1004000)), s));
	EXPECT_NEAR(s.DeltaSeconds, 0.001, 1e-12);

	// Nobody knows how the phone moved during a long hole, so it must not turn the view.
	EXPECT(stream.Feed(Parsed(MakeData(6, 3004000, gyro(300))), s));
	EXPECT_NEAR(s.DeltaSeconds, 0, 0);
	EXPECT(stream.Feed(Parsed(MakeData(7, 3005000)), s));
	EXPECT_NEAR(s.DeltaSeconds, 0.001, 1e-12);

	// Restarts: a clock set back, and a new server whose clock happens to be close.
	EXPECT(stream.Feed(Parsed(MakeData(1, 500)), s));
	EXPECT_NEAR(s.DeltaSeconds, 0, 0);
	EXPECT(stream.Feed(Parsed(MakeData(1, 1500, {}, 8)), s));
	EXPECT_NEAR(s.DeltaSeconds, 0, 0);
	EXPECT(stream.Feed(Parsed(MakeData(2, 2500, {}, 8)), s));
	EXPECT_NEAR(s.DeltaSeconds, 0.001, 1e-12);
}

static void TestTimestampsOfTheAccelerometerOnly()
{
	// Four gyro packets per timestamp. The angle must match the sum of all of them.
	DsuStream stream;
	double angle = 0, wanted = 0;
	uint32_t counter = 0;
	for (int step = 0; step < 200; ++step)
	{
		for (int i = 0; i < 4; ++i)
		{
			const double rate = 40.0 * std::sin(++counter * 0.02);
			MotionSample s;
			if (stream.Feed(Parsed(MakeData(counter, 1000000u + static_cast<uint64_t>(step) * 5000u, {{0, -1, 0, rate, 0, 0}})), s))
			{
				angle += s.GyroDegPerSec.x * s.DeltaSeconds;
			}
			wanted += counter > 1 && counter <= 797 ? rate * 0.00125 : 0.0; // the last three still wait for their time
		}
	}
	EXPECT_NEAR(angle, wanted, 0.01);
}

static void TestSlots()
{
	DsuMotion motion;
	MotionSample s;
	EXPECT(motion.Feed(Parsed(MakeData(1, 1000, {}, 7, 1)), 10.0, s));
	EXPECT(!motion.Feed(Parsed(MakeData(1, 1000, {}, 7, 0)), 10.1, s)); // a second pad must not mix in
	EXPECT(motion.Feed(Parsed(MakeData(2, 2000, {}, 7, 1)), 10.2, s));
	EXPECT(motion.Feed(Parsed(MakeData(2, 2000, {}, 7, 0)), 11.0, s)); // the first one is gone
	Bytes unplugged = MakeData(3, 3000);
	unplugged[31] = 0;
	Reseal(unplugged);
	EXPECT(!motion.Feed(Parsed(unplugged), 11.1, s));
}

/** Drives GyroAim with raw packets of one constant rotation, starting level. Values are what the wire says. */
struct WirePad
{
	DsuMotion Motion;
	GyroAim Aim;
	double Yaw = 0, Pitch = 0, Lean = 0;
	uint32_t Counter = 0;

	WirePad()
	{
		Aim.Settings.YawSensitivity = Aim.Settings.PitchSensitivity = Aim.Settings.LeanSensitivity = 1.0;
		Aim.Settings.LeanDeadzoneDeg = 0.0;
		Send({}); // level: the wire reads -1 on y
	}
	void Send(const WireMotion& wire)
	{
		++Counter;
		MotionSample s;
		if (Motion.Feed(Parsed(MakeData(Counter, Counter * 1000u, wire)), Counter * 0.001, s))
		{
			const GyroOutput o = Aim.Update(s, true);
			Yaw += o.YawDeltaDeg;
			Pitch += o.PitchDeltaDeg;
			Lean = o.LeanTargetDeg;
		}
	}
};

static void TestAxes()
{
	// The signs here are Dolphin's names for the raw numbers, not derived from our own conversion:
	// +pitch "Pitch Up", +yaw "Yaw Right", +roll "Roll Right", +y "Accel Down", +x "Accel Left", +z "Accel Forward".
	constexpr int steps = 400; // 0.4 s at 50 degrees a second
	WirePad turn;
	for (int i = 0; i < steps; ++i) { turn.Send({{0, -1, 0, 0, 50, 0}}); }
	EXPECT_NEAR(turn.Yaw, 20, 0.3);
	EXPECT_NEAR(turn.Pitch, 0, 0.1);
	EXPECT_NEAR(turn.Lean, 0, 0.1);

	// At rest the sensor feels the push upwards. With the front raised by a, that push points a forward of the
	// controller's own up, so "forward" (+z on the wire) grows. A wrong sign would fight the gyro and show here.
	WirePad tilt;
	for (int i = 1; i <= steps; ++i)
	{
		const double a = i * 0.05 * DegToRad;
		tilt.Send({{0, -std::cos(a), std::sin(a), 50, 0, 0}});
	}
	EXPECT_NEAR(tilt.Pitch, 20, 0.3);
	EXPECT_NEAR(tilt.Yaw, 0, 0.1);
	EXPECT_NEAR(tilt.Lean, 0, 0.1);
	EXPECT_NEAR(Length(tilt.Aim.GravityUp() - Vec3(0, std::cos(20 * DegToRad), -std::sin(20 * DegToRad))), 0, 0.01);

	// Rolled right, the push upwards points to the controller's left, which is +x on the wire.
	WirePad roll;
	for (int i = 1; i <= steps; ++i)
	{
		const double a = i * 0.05 * DegToRad;
		roll.Send({{std::sin(a), -std::cos(a), 0, 0, 0, 50}});
	}
	EXPECT_NEAR(roll.Lean, 20, 0.3);
	EXPECT_NEAR(roll.Yaw, 0, 0.1);
	EXPECT_NEAR(roll.Pitch, 0, 0.1);
	// Gravity alone agrees: held there for ten seconds, the lean stays.
	for (int i = 0; i < 10000; ++i)
	{
		roll.Send({{std::sin(20 * DegToRad), -std::cos(20 * DegToRad), 0, 0, 0, 0}});
	}
	EXPECT_NEAR(roll.Lean, 20, 0.1);
}

/** Two packets made by GyroPhone's own server code: flat and still, then rolling right at 90 degrees a second. */
static void TestGyroPhonePackets()
{
	const char* const flat = "44535553e9035400f6060970a8b2bd53020010000002020147500000000105010200000000000000808080800000000000000000000000000000000000000000000000001d0400000000000000000080000080bf00000080000000000000008000000080";
	const char* const rolling = "44535553e90354007f7c702ea8b2bd53020010000002020147500000000105010300000000000000808080800000000000000000000000000000000000000000000000003a0800000000000000000080000080bf0000008000000000000000800000b442";
	const auto bytes = [](const std::string& hex)
	{
		Bytes out;
		for (size_t i = 0; i + 1 < hex.size(); i += 2)
		{
			out.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
		}
		return out;
	};
	const DsuPacket still = Parsed(bytes(flat)), turn = Parsed(bytes(rolling));
	EXPECT_NEAR(still.AccelG.y, 1, 1e-6);
	EXPECT_NEAR(Length(still.GyroDegPerSec), 0, 1e-6);
	EXPECT_NEAR(turn.GyroDegPerSec.z, -90, 1e-4);
	EXPECT_NEAR(turn.GyroDegPerSec.x, 0, 1e-6);
	EXPECT(turn.TimeUs - still.TimeUs == 1053);

	// Its Peak preset, with the phone lying still: nothing pressed, then the ratchet held and the trigger pulled.
	const DsuPacket neutral = Parsed(bytes("44535553e903540007fd840781f1243602001000000202014750000000010501000000000000000080808080000000000000000000000000000000000000000000000000000000000000000000000080000080bf00000080000000000000008000000080"));
	const DsuPacket pressed = Parsed(bytes("44535553e90354007401e9aa81f1243602001000000202014750000000010501010000000006000080808080000000000000000000ffff00000000000000000000000000000000000000000000000080000080bf00000080000000000000008000000080"));
	EXPECT(!IsPadTouched(neutral.Pad));
	EXPECT(pressed.Pad.Buttons == (PadL1 | PadR2));
	EXPECT(pressed.Pad.RightTrigger == 1 && pressed.Pad.LeftTrigger == 0);
	EXPECT(std::hypot(pressed.Pad.LeftX, pressed.Pad.LeftY) == 0);
}

/** Bit and byte places from the protocol's description, with a button on the phone for each. */
static void TestPhonePad()
{
	const auto pad = [](auto&& change)
	{
		Bytes b = MakeData(1, 1000);
		b[40] = b[41] = b[42] = b[43] = 128;
		change(b);
		Reseal(b);
		return Parsed(b).Pad;
	};
	EXPECT(!IsPadTouched(pad([](Bytes&) {})));
	EXPECT(!IsPadTouched(pad([](Bytes& b) { b[40] = b[41] = b[42] = b[43] = 0; }))); // a server without sticks
	const uint32_t first[8] = {PadLeft, PadDown, PadRight, PadUp, PadOptions, PadR3, PadL3, PadShare};
	const uint32_t second[8] = {PadSquare, PadCross, PadCircle, PadTriangle, PadR1, PadL1, PadR2, PadL2};
	for (int i = 0; i < 8; ++i)
	{
		const uint8_t mask = static_cast<uint8_t>(0x80 >> i);
		EXPECT(pad([&](Bytes& b) { b[36] = mask; }).Buttons == first[i]);
		EXPECT(pad([&](Bytes& b) { b[37] = mask; }).Buttons == second[i]);
	}
	EXPECT(pad([](Bytes& b) { b[39] = 1; }).Buttons == PadTouch);
	const PadState sticks = pad([](Bytes& b) { b[40] = 255; b[41] = 255; b[42] = 0; b[43] = 0; });
	EXPECT(sticks.LeftX == 1 && sticks.LeftY == 1 && sticks.RightX == -1 && sticks.RightY == -1);
	EXPECT(IsPadTouched(sticks) && !SamePadInput(sticks, PadState()));
	const PadState analog = pad([](Bytes& b) { b[54] = 255; b[55] = 51; });
	EXPECT(analog.RightTrigger == 1);
	EXPECT_NEAR(analog.LeftTrigger, 0.2, 1e-9);
	EXPECT(pad([](Bytes& b) { b[37] = 0x02; }).RightTrigger == 1); // only the button
	EXPECT(pad([](Bytes& b) { b[37] = 0x02; b[54] = 102; }).RightTrigger < 0.5);

	// A press between two motion timestamps is no motion, but still a press.
	DsuMotion motion;
	MotionSample sample;
	const DsuPacket p = Parsed(MakeData(1, 1000));
	EXPECT(!motion.Follows(p));
	EXPECT(motion.Feed(p, 0.0, sample));
	EXPECT(!motion.Feed(p, 0.001, sample) && motion.Follows(p));
}

/** How evenly the view turns while the hand does: the greatest change of its speed from one picture to the next, against the speed, and how much was lost and how late it is. */
struct Evenness
{
	double Jolt = 0.0, Lost = 0.0, LateMs = 0.0;
};
static Evenness Turned(bool even, double sampleMs, double burstMs, double drift, double fps)
{
	GyroTuning::Even.Set(even);
	PhoneFlow flow;
	Evenness out;
	double turned = 0.0, next = 0.0, late = 0.0;
	int count = 0, pictures = 0, sent = 0;
	unsigned dice = 7;
	const auto roll = [&dice] { dice = dice * 1664525u + 1013904223u; return (dice >> 8) / 16777216.0; };
	std::deque<double> air; // when each sample arrives
	double floor = 0.0;
	for (double now = 0.0; now < 12.0; now += 1.0 / fps * (.9 + .2 * roll()), ++pictures)
	{
		for (; next <= now; next += sampleMs * .001)
		{
			// The radio sleeps and then sends all at once.
			const double wakes = burstMs > 0.0 ? std::ceil(next / (burstMs * .001)) * burstMs * .001 : next;
			floor = std::max(floor, 100.0 + wakes * (1.0 + drift) + .001 * roll());
			air.push_back(floor);
			++sent;
		}
		for (; !air.empty() && air.front() <= 100.0 + now; air.pop_front())
		{
			flow.Feed({{0, 90, 0}, {0, 1, 0}, count++ == 0 ? 0.0 : sampleMs * .001}, air.front());
		}
		const double before = turned;
		flow.Play(100.0 + now, [&](const MotionSample& s, bool) { turned += s.GyroDegPerSec.y * s.DeltaSeconds; });
		const double step = turned - before;
		if (now > 3.0)
		{
			out.Jolt = std::max(out.Jolt, std::fabs(step - 90.0 / fps) / (90.0 / fps));
			late += now * 90.0 - turned;
		}
	}
	out.LateMs = late / (pictures * .75) / 90.0 * 1000.0;
	// The hand stops. What was taken to go on is made up for by then.
	const double stops = 100.0 + std::max(12.0, floor - 100.0);
	for (int i = 1; i <= 600; ++i)
	{
		flow.Feed({{0, 0, 0}, {0, 1, 0}, .001}, stops + i * .001);
		if (i % 10 == 0)
		{
			flow.Play(stops + i * .001, [&](const MotionSample& s, bool) { turned += s.GyroDegPerSec.y * s.DeltaSeconds; });
		}
	}
	flow.Play(1000.0, [&](const MotionSample& s, bool) { turned += s.GyroDegPerSec.y * s.DeltaSeconds; });
	out.Lost = std::fabs((count - 1) * sampleMs * .09 - turned);
	GyroTuning::Even.Reset();
	return out;
}

static void TestEvenFlow()
{
	for (const double burst : {0.0, 12.0, 25.0, 36.0})
	{
		for (const double sample : {2.5, 5.0, 10.0})
		{
			const Evenness raw = Turned(false, sample, burst, 0.0, 95.0), flow = Turned(true, sample, burst, 5e-5, 95.0);
			std::printf("samples each %4.1f ms, bursts %2.0f ms: jolt %3.0f%% -> %3.0f%%, late %4.1f -> %4.1f ms\n", sample, burst, raw.Jolt * 100, flow.Jolt * 100, raw.LateMs, flow.LateMs);
			EXPECT(flow.Jolt < .3);
			EXPECT(flow.Lost < .01 && raw.Lost < .01);
			EXPECT(flow.LateMs < burst + sample + 12.0);
		}
	}
	// The phone goes silent in the middle of a turn: all that it sent is played, and he turns a little further, as the hand most likely did.
	PhoneFlow flow;
	double turned = 0.0;
	const auto add = [&](const MotionSample& s, bool turns) { turned += turns ? s.GyroDegPerSec.y * s.DeltaSeconds : 0.0; };
	for (int i = 0; i < 50; ++i)
	{
		flow.Feed({{0, 100, 0}, {0, 1, 0}, i == 0 ? 0.0 : .005}, 10.0 + i * .005);
	}
	flow.Play(10.25, add);
	flow.Play(10.35, add);
	EXPECT(turned > 24.4 && turned < 26.5);
	const double then = turned;
	flow.Feed({{0, 100, 0}, {0, 1, 0}, 0.0}, 14.0);
	flow.Feed({{0, 100, 0}, {0, 1, 0}, .005}, 14.005);
	flow.Play(14.1, add);
	flow.Play(14.2, add);
	EXPECT(turned > then + .4 && turned < then + 2.0);

	// The phone's clock stood still for a while, so everything seems late from then on. After a moment it is even again.
	// And a line that was blocked for two seconds and then brings all of it neither turns him round nor plays it slowly.
	PhoneFlow other;
	double farthest = 0.0, least = 1e9, most = 0.0;
	turned = 0.0;
	int sent = 0;
	for (int picture = 0; picture < 1000; ++picture)
	{
		const double now = 50.0 + picture * .01;
		for (; sent * .001 < picture * .01; ++sent)
		{
			const double at = sent * .001;
			if (at < 2.0 || (at > 2.4 && (at < 5.0 || at > 7.0)))
			{
				other.Feed({{0, 100, 0}, {0, 1, 0}, sent == 0 ? 0.0 : .001}, 50.0 + at);
			}
			else if (at >= 5.0 && at + .0011 > 7.0)
			{
				for (int i = 0; i < 2000; ++i)
				{
					other.Feed({{0, 100, 0}, {0, 1, 0}, .001}, 50.0 + at);
				}
			}
		}
		const double before = turned;
		other.Play(now, add);
		const double step = turned - before, t = picture * .01;
		farthest = std::max(farthest, step);
		if ((t > 3.2 && t < 4.95) || t > 7.8)
		{
			least = std::min(least, step);
			most = std::max(most, step);
		}
	}
	std::printf("a picture turns 1.0 when even: %.2f to %.2f, at most %.1f after a blocked line\n", least, most, farthest);
	EXPECT(least > .9 && most < 1.1);
	EXPECT(farthest < 8.0);

	// A hotspot's line: once a second nothing for 60 to 100 ms. A hand that swings to and fro still turns the view evenly.
	PhoneFlow gaps;
	sent = 0;
	turned = 0.0;
	double plain = 0.0, last = 0.0, lastPlain = 0.0, worst = 0.0, worstPlain = 0.0;
	const auto speed = [](double t) { return 100.0 * std::sin(t * 2.0 * Pi * .7); };
	for (int picture = 0; picture < 2000; ++picture)
	{
		const double t = picture * .01, before = turned, beforePlain = plain;
		for (; sent * .001 < t; ++sent)
		{
			const double at = sent * .001, second = std::floor(at), into = at - second;
			if (t - second < .5 + .06 + .01 * std::fmod(second, 5.0) && into >= .5)
			{
				break;
			}
			gaps.Feed({{0, speed(at), 0}, {0, 1, 0}, sent == 0 ? 0.0 : .001}, 80.0 + t);
			plain += speed(at) * .001;
		}
		gaps.Play(80.0 + t, add);
		const double step = turned - before, stepPlain = plain - beforePlain;
		if (picture > 100)
		{
			worst = std::max(worst, std::fabs(step - last));
			worstPlain = std::max(worstPlain, std::fabs(stepPlain - lastPlain));
		}
		last = step;
		lastPlain = stepPlain;
	}
	std::printf("gaps of 60 to 100 ms: the step from picture to picture changes by %.2f degrees at most (%.2f as it comes), ends %.2f off\n",
		worst, worstPlain, turned - plain);
	EXPECT(worst < worstPlain * .12);
	EXPECT(std::fabs(turned - plain) < 6.0);
}

int main()
{
	TestPhonePad();
	TestGyroPhonePackets();
	TestChecksum();
	TestRequests();
	TestRoundTrip();
	TestMalformed();
	TestTimestamps();
	TestTimestampsOfTheAccelerometerOnly();
	TestSlots();
	TestAxes();
	TestEvenFlow();
	return Report();
}
