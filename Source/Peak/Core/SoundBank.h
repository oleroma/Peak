// Everything the game can play, made or loaded once when it starts.
#pragma once

#include <algorithm>
#include <cstddef>
#include <functional>
#include <iterator>
#include <string>
#include <vector>

#include "Echo.h"
#include "Synth.h"

namespace PeakCore
{
/** Every sound of the game. Plan hands out the work, which may be done in any order and side by side. */
struct SoundBank
{
	static constexpr int Guns = static_cast<int>(WeaponId::Count), Stages = static_cast<int>(GunStage::Count), Rooms = static_cast<int>(RoomKind::Count);
	static constexpr int Grounds = static_cast<int>(StepGround::Count), Gaits = static_cast<int>(StepGait::Count), Impacts = static_cast<int>(ImpactKind::Count);
	static constexpr int StepKinds = 5, ShotKinds = 5, Barks = static_cast<int>(Bark::Count), ImpactKinds = 3, BreathKinds = 2, Efforts = 3;
	using Clips = std::vector<Synth::Clip>;

	static constexpr int Men = 6; // with voices of their own: Russian, Chinese, Arabic, and once more

	// From Content/Sounds, see Load. What is missing there is computed.
	Clips Recorded[Guns], RecordedSteps[Grounds][Gaits], RecordedVoices[Men][Barks], RecordedStrains;
	Clips RecordedStone, RecordedCases, RecordedFalls, RecordedDebris, RecordedCries;
	Synth::Clip RecordedWind[2], RecordedCity[2]; // left, right
	Clips Shots[Guns], FarShots[Guns], DistantShots[Guns], GunDrops[Guns], GunTouches[Guns], Handling[Guns], Cases[Guns]; // Handling by stage, and empty where a gun has no such part
	Clips Steps[Grounds][Gaits], Hits[Impacts];
	Clips Cracks, Whizzes, Ricochets, Groans, Creaks, Debris, Sirens, Alarms, BodyFalls, Bandages, Fights, Helicopters, Blasts;
	Clips Voices[Men][Barks];
	Clips Slips, Snaps; // a sole slipping on a slope, and a slab that gives a little under a boot. Empty without recordings
	Clips LiftPulls, LiftStops;
	Clips GuardVolleys, InvaderVolleys; // of the other fight, with the hall they stand in
	RoomAnswer Answers[Rooms]; // ready after Load
	std::vector<int16_t> WindPair, CityPair; // loops, left and right by turns
	Clips Breaths[2][Efforts]; // in, out
	Synth::Clip Thud, Ringing, Music, Heart, Fire, Hum, Tinnitus;

	/** Takes in all recordings, before Plan. Read gives back a file of Content/Sounds by its name without the ending, or an empty clip. */
	template <typename Read>
	int Load(Read&& read)
	{
		static constexpr const char* GunNames[] = {"M4A1", "AKM", "MP5A3", "Glock17", "M870"};
		static constexpr const char* GroundNames[] = {"Concrete", "Carpet", "Wood", "Metal", "Glass", "Rubble"};
		static constexpr const char* GaitNames[] = {"Creep", "Walk", "Run", "Land"};
		static constexpr const char* BarkNames[] = {"Contact", "Order", "Moving", "Reloading", "Doubt", "ManDown", "Hurt", "Dying"};
		static_assert(std::size(GunNames) == Guns && std::size(GroundNames) == Grounds && std::size(GaitNames) == Gaits && std::size(BarkNames) == Barks);
		int count = 0;
		const auto takes = [&](Clips& to, const std::string& name)
		{
			to.clear();
			for (int take = 1; take <= 9; ++take)
			{
				Synth::Clip clip = read(name + "_" + std::to_string(take));
				if (clip.empty())
				{
					break;
				}
				to.push_back(std::move(clip));
				++count;
			}
		};
		for (int gun = 0; gun < Guns; ++gun)
		{
			takes(Recorded[gun], GunNames[gun]);
		}
		for (int ground = 0; ground < Grounds; ++ground)
		{
			for (int gait = 0; gait < Gaits; ++gait)
			{
				takes(RecordedSteps[ground][gait], std::string("Step_") + GroundNames[ground] + "_" + GaitNames[gait]);
			}
		}
		for (int man = 0; man < Men; ++man)
		{
			for (int bark = 0; bark < Barks; ++bark)
			{
				takes(RecordedVoices[man][bark], std::string("Voice_") + BarkNames[bark] + "_" + std::to_string(man + 1));
			}
		}
		takes(RecordedStrains, "Strain");
		takes(RecordedStone, "Hit_Stone");
		takes(RecordedCases, "Case");
		takes(RecordedFalls, "BodyFall");
		takes(RecordedDebris, "Debris");
		takes(RecordedCries, "Cry");
		const auto pair = [&](Synth::Clip (&to)[2], const std::string& name)
		{
			to[0] = read(name + "_L");
			to[1] = read(name + "_R");
			const bool both = !to[0].empty() && !to[1].empty();
			count += both ? 2 : 0;
			return both;
		};
		pair(RecordedWind, "Wind");
		pair(RecordedCity, "City");
		static constexpr const char* RoomNames[] = {"Closet", "Room", "Corridor", "Hall", "Stairwell"};
		for (int room = 0; room < Rooms; ++room)
		{
			const RoomKind kind = static_cast<RoomKind>(room);
			Synth::Clip ears[2];
			const bool measured = room < static_cast<int>(std::size(RoomNames)) && pair(ears, std::string("Room_") + RoomNames[room]);
			const RoomAnswer& stairs = Answers[static_cast<int>(RoomKind::Stairwell)]; // comes before the shaft
			Answers[room] = measured ? RoomAnswer::Measured(ears[0], ears[1]) : kind == RoomKind::Shaft ? RoomAnswer::Shaft(stairs) : RoomAnswer::Computed(kind);
		}
		takes(Slips, "Slip");
		takes(Snaps, "Crack");
		takes(LiftPulls, "LiftPull");
		takes(LiftStops, "LiftStop");
		return count;
	}

	std::vector<std::function<void()>> Plan()
	{
		std::vector<std::function<void()>> jobs;
		const auto one = [&jobs](Synth::Clip& to, auto make) { jobs.push_back([&to, make] { to = make(); }); };
		const auto fill = [&one](Clips& to, int count, auto make)
		{
			to.resize(static_cast<size_t>(count)); // now, or the jobs would write to clips that have moved
			for (int n = 0; n < count; ++n)
			{
				one(to[static_cast<size_t>(n)], [make, n] { return make(static_cast<uint64_t>(n) + 1); });
			}
		};
		one(Music, [] { return Synth::PartyMusic(); }); // the longest first, or everybody waits for it at the end
		fill(Sirens, 2, [](uint64_t seed) { return Synth::Siren(seed); });
		const auto loop = [&jobs](std::vector<int16_t>& to, const Synth::Clip (&real)[2], double loudness, auto make)
		{
			jobs.push_back([&to, &real, loudness, make]
			{
				if (!real[0].empty() && !real[1].empty())
				{
					to = Echo::Pair(Synth::Even(real[0], loudness), Synth::Even(real[1], loudness));
					return;
				}
				const Synth::Clip left = make();
				Synth::Clip right = left; // another stretch of the same wind
				std::rotate(right.begin(), right.begin() + static_cast<std::ptrdiff_t>(right.size() / 2), right.end());
				to = Echo::Pair(left, right);
			});
		};
		loop(WindPair, RecordedWind, WindLoudness, [] { return Synth::Wind(); });
		loop(CityPair, RecordedCity, CityLoudness, [] { return Synth::CityRoar(); });
		one(Ringing, [] { return Synth::Ringing(); });
		fill(Alarms, 2, [](uint64_t seed) { return Synth::CarAlarm(seed); });
		one(Fire, [] { return Synth::FireLoop(); });
		// A recording where there is one, as loud as what it stands in for.
		const auto instead = [&fill](Clips& to, const Clips& real, int otherwise, auto make)
		{
			fill(to, real.empty() ? otherwise : static_cast<int>(real.size()), [&real, make](uint64_t seed)
			{
				return real.empty() ? make(seed) : Synth::Even(real[static_cast<size_t>(seed - 1)], Synth::Loudness(make(1)));
			});
		};
		const auto strain = [this, &fill](Clips& to, double level, int otherwise, auto make)
		{
			const Clips& real = RecordedStrains;
			fill(to, real.empty() ? otherwise : static_cast<int>(real.size()), [&real, level, make](uint64_t seed)
			{
				return real.empty() ? make(seed) : Synth::Level(real[static_cast<size_t>(seed - 1)], level);
			});
		};
		strain(Groans, 0.5, 2, [](uint64_t seed) { return Synth::Groan(seed); });
		fill(Helicopters, 1, [](uint64_t seed) { return Synth::Helicopter(seed); });
		fill(Fights, 2, [](uint64_t seed) { return Synth::FarFight(seed); });
		fill(Blasts, 2, [](uint64_t seed) { return Synth::Blast(seed); });
		for (int n = 0; n < Barks; ++n)
		{
			for (int man = 0; man < Men; ++man)
			{
				const Clips& real = RecordedVoices[man][n];
				// Two real cries, each for one man alone.
				const size_t cry = static_cast<size_t>(man / 3);
				const bool cries = static_cast<Bark>(n) == Bark::Hurt && man % 3 == 0 && cry < RecordedCries.size() && !real.empty();
				fill(Voices[man][n], real.empty() ? 2 : static_cast<int>(real.size()) + (cries ? 1 : 0), [this, &real, cry, man, n](uint64_t seed)
				{
					return !real.empty() && seed > real.size() ? Synth::Even(RecordedCries[cry], Synth::CallLoudness(static_cast<Bark>(n))) : real.empty() ? Synth::Voice(static_cast<Bark>(n), seed + 2 * static_cast<uint64_t>(man)) : Synth::Even(real[static_cast<size_t>(seed - 1)], Synth::CallLoudness(static_cast<Bark>(n)));
				});
			}
		}
		instead(BodyFalls, RecordedFalls, 3, [](uint64_t seed) { return Synth::BodyFall(seed); });
		fill(Bandages, 3, [](uint64_t seed) { return Synth::Bandage(seed); });
		strain(Creaks, 0.8, 4, [](uint64_t seed) { return Synth::Creak(seed); });
		instead(Debris, RecordedDebris, 3, [](uint64_t seed) { return Synth::Debris(seed); });
		one(Thud, [] { return Synth::Thud(1); });
		one(Hum, [] { return Synth::Hum(); });
		one(Tinnitus, [] { return Synth::Tinnitus(); });
		one(Heart, [] { return Synth::Heartbeat(); });
		for (int n = 0; n < Guns; ++n)
		{
			const WeaponId id = static_cast<WeaponId>(n);
			const Cartridge& round = GetWeapon(id).Round;
			const double joules = 0.5 * round.MassKg * round.Projectiles * round.MuzzleVelocity * round.MuzzleVelocity;
			fill(DistantShots[n], 1, [joules, id](uint64_t) { return Synth::DistantShot(joules, static_cast<uint64_t>(id) + 1); });
			fill(Shots[n], ShotKinds, [this, n, id](uint64_t seed)
			{
				const Clips& real = Recorded[n];
				return real.empty() ? Synth::Shot(VoiceOf(id), seed) : Synth::Dress(real[static_cast<size_t>(seed - 1) % real.size()], VoiceOf(id), seed);
			});
			fill(FarShots[n], 3, [id](uint64_t seed) { return Synth::FarShot(VoiceOf(id), seed); });
			fill(GunTouches[n], 3, [id](uint64_t seed) { return Synth::GunTouch(id, seed); });
			fill(GunDrops[n], 2, [id](uint64_t seed) { return Synth::GunDrop(id, seed); });
			instead(Cases[n], id == WeaponId::M870 ? NoClips : RecordedCases, 3, [id](uint64_t seed) { return Synth::CaseDrop(id, seed); });
			fill(Handling[n], Stages, [id](uint64_t seed) { return Synth::Handling(id, static_cast<GunStage>(seed - 1), 1); });
		}
		for (int ground = 0; ground < Grounds; ++ground)
		{
			for (int gait = 0; gait < Gaits; ++gait)
			{
				const Clips& real = RecordedSteps[ground][gait];
				fill(Steps[ground][gait], real.empty() ? StepKinds : static_cast<int>(real.size()), [&real, ground, gait](uint64_t seed)
				{
					const StepGround floor = static_cast<StepGround>(ground);
					const StepGait way = static_cast<StepGait>(gait);
					return real.empty() ? Synth::Footstep(floor, way, seed) : Synth::Even(real[static_cast<size_t>(seed - 1)], Synth::StepLoudness(floor, way));
				});
			}
		}
		for (int n = 0; n < Impacts; ++n)
		{
			instead(Hits[n], static_cast<ImpactKind>(n) == ImpactKind::Stone ? RecordedStone : NoClips, ImpactKinds, [n](uint64_t seed) { return Synth::Impact(static_cast<ImpactKind>(n), seed); });
		}
		fill(Cracks, 3, [](uint64_t seed) { return Synth::Pass(true, seed); });
		fill(Whizzes, 3, [](uint64_t seed) { return Synth::Pass(false, seed); });
		fill(Ricochets, 3, [](uint64_t seed) { return Synth::Ricochet(seed); });
		for (int n = 0; n < Efforts; ++n)
		{
			const double effort = static_cast<double>(n) / (Efforts - 1);
			fill(Breaths[0][n], BreathKinds, [effort](uint64_t seed) { return Synth::Breath(true, effort, seed); });
			fill(Breaths[1][n], BreathKinds, [effort](uint64_t seed) { return Synth::Breath(false, effort, seed); });
		}
		// The company's men fire two and two, calm and aimed. The invaders hold the trigger down.
		fill(GuardVolleys, 5, [this](uint64_t seed) { return Volley(WeaponId::M4A1, seed, seed % 2 == 0 ? 2 : 1, 2, 2, 0.17); });
		fill(InvaderVolleys, 6, [this](uint64_t seed) { return Volley(WeaponId::AKM, seed, 1, 4, 11, 0.1); });
		return jobs;
	}

	// The loudest 60 ms of the two endless sounds, see Synth::Loudness. PeakSound turns them down as walls close in.
	static constexpr double WindLoudness = 0.10, CityLoudness = 0.06;

private:
	inline static const Clips NoClips;

	/** Somebody shooting in a hall some floors away: more of the hall than of the gun. The walls between are PeakSound's work. */
	Synth::Clip Volley(WeaponId id, uint64_t seed, int groups, int fewest, int most, double gap) const
	{
		Random rng(seed * 911 + static_cast<uint64_t>(id));
		const Clips& real = Recorded[static_cast<int>(id)];
		std::vector<double> wave(static_cast<size_t>(3 * Synth::Rate), 0.0);
		double at = 0.0;
		size_t end = 0;
		for (int group = 0; group < groups; ++group)
		{
			for (int n = 0, rounds = fewest + rng.Index(most - fewest + 1); n < rounds; ++n)
			{
				const uint64_t take = seed * 31 + static_cast<uint64_t>(n);
				const Synth::Clip shot = real.empty() ? Synth::Shot(VoiceOf(id), take) : Synth::Dress(real[take % real.size()], VoiceOf(id), take);
				const size_t start = static_cast<size_t>(at * Synth::Rate);
				const double loud = rng.Range(0.4, 0.55);
				for (size_t i = 0; i < shot.size() && start + i < wave.size(); ++i)
				{
					wave[start + i] += loud * shot[i];
					end = std::max(end, start + i + 1);
				}
				at += gap * rng.Range(0.94, 1.12);
			}
			at += rng.Range(0.45, 0.8);
		}
		Synth::Clip dry;
		for (size_t i = 0; i < end; ++i)
		{
			dry.push_back(static_cast<int16_t>(Clamp(wave[i], -32000.0, 32000.0)));
		}
		const StereoClip hall = Echo::Fold(dry, Answers[static_cast<int>(RoomKind::Hall)]);
		std::vector<double> out(std::max(dry.size(), hall.Samples.size() / 2), 0.0);
		for (size_t i = 0; i < out.size(); ++i)
		{
			out[i] = (i < dry.size() ? 0.35 * dry[i] : 0.0) + (2 * i + 1 < hall.Samples.size() ? hall.Gain * (hall.Samples[2 * i] + 0.5 * hall.Samples[2 * i + 1]) : 0.0);
		}
		return Synth::Finish(out, 0.9, 30.0);
	}
};
}
