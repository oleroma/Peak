// What happens to a body after it is hit: bleeding, blood pressure, breathing, consciousness and function.
// Rates are real where that plays well. Bleeding and dying are quicker than in reality, so that a fight ends in seconds.
// One bullet through the brain kills at once, and one through the heart, a lung, the aorta or the upper spine within seconds.
#pragma once

#include <algorithm>
#include <vector>

#include "Anatomy.h"
#include "Tuning.h"

namespace PeakCore
{
/** Scales what follows from a hit. Where a bullet goes and what it tears stays as it is. */
namespace WoundTuning
{
inline Tuned Bleeding{"Damage", "Bleeding", 1.0, 0.0, 4.0, 0.1, "x", "How fast every wound loses blood."};
inline Tuned Limbs{"Damage", "Hurt arms and legs", 1.0, 0.0, 3.0, 0.1, "x", "How much a hit there takes from walking and aiming."};
inline Tuned Pain{"Damage", "Pain", 1.0, 0.0, 3.0, 0.1, "x", "Slows and shakes whoever was hit."};
inline Tuned Heart{"Damage", "Lives after the heart", 3.0, 0.5, 15.0, 0.5, "s", "Also after the aorta."};
inline Tuned Lung{"Damage", "Lives after a lung", 7.0, 0.5, 30.0, 0.5, "s"};
}

enum class CauseOfDeath { None, BrainDestroyed, BloodLoss, HeartFailure, Suffocation, Fall };

struct Wound
{
	Zone Where = Zone::Thorax;
	double External = 0.0; // ml/s at normal blood pressure
	double Internal = 0.0; // cannot be reached with a bandage
	bool Arterial = false;
	bool Treated = false;
};

/** Everything the character controller needs to know about the state of the body. */
struct Function
{
	double MoveSpeed = 1.0;     // multiplier
	bool CanSprint = true;
	bool CanStand = true;       // otherwise sitting on the floor, still able to shoot
	double Limp = 0.0;          // 0..1
	double LimpSide = 0.0;      // -1 left leg, 1 right leg
	double SwayDeg = 0.25;      // aim wander
	double Handling = 1.0;      // recoil control, reload and aiming speed
	double LeanLimit = 1.0;     // share of the full lean
	double LeanSpeed = 1.0;
	double Vision = 1.0;        // 1 clear, 0 black
	bool Conscious = true;
	bool Alive = true;
};

class Physiology
{
public:
	static constexpr double FullBloodMl = 5000.0;
	static constexpr double BrainSurvivalSeconds = 25.0; // minutes in reality
	static constexpr double CannotWaitMlPerSec = 8.0;    // bleeding faster than this comes before getting up
	static constexpr double LegsCarry = 0.3;             // the better leg has to be above this to stand on

	const std::vector<Wound>& Wounds() const { return WoundList; }
	double BloodMl() const { return Blood; }
	double Oxygen() const { return OxygenLevel; }
	double PainLevel() const { return Pain; }
	double Pressure() const { return PressureFactor() * 93.0; } // mean arterial, mmHg
	bool Alive() const { return Cause == CauseOfDeath::None; }
	bool Conscious() const { return Alive() && Awake; }
	/** Hit in the chest: out of the fight, with seconds to live. */
	bool Dying() const { return Alive() && Mortal != CauseOfDeath::None; }
	/** What it was, or what it will be within seconds. */
	CauseOfDeath Death() const { return Alive() ? Mortal : Cause; }
	bool Treating() const { return TreatIndex >= 0; }
	/** A shot or broken leg that nobody has bandaged yet: it keeps the body on the floor. */
	bool LegWoundOpen() const
	{
		return std::any_of(WoundList.begin(), WoundList.end(), [](const Wound& w)
		{
			return !w.Treated && IsLeg(w.Where);
		});
	}
	double TreatmentProgress() const { return Treating() ? 1.0 - TreatLeft / TreatDuration : 0.0; }
	double LimbDamage(Zone limb) const { return Muscle[LimbIndex(limb)]; }
	bool Broken(Zone limb) const { return Fracture[LimbIndex(limb)]; }

	double HeartRate() const
	{
		if (!Alive())
		{
			return 0.0;
		}
		const double loss = 1.0 - Blood / FullBloodMl;
		return std::min(68.0 + 70.0 * Exertion + 85.0 * Ramp(loss, 0.08, 0.35) + 20.0 * Pain + 25.0 * Adrenaline, 190.0);
	}

	double BleedingMlPerSec() const
	{
		double total = 0.0;
		for (const Wound& w : WoundList)
		{
			total += w.External + w.Internal;
		}
		return total * PressureFactor() * WoundTuning::Bleeding;
	}

	/** The part of the bleeding that leaves the body and can be seen. */
	double ExternalBleedingMlPerSec() const
	{
		double total = 0.0;
		for (const Wound& w : WoundList)
		{
			total += w.External;
		}
		return total * PressureFactor() * WoundTuning::Bleeding;
	}

	void ApplyGunshot(const TissueTrack& t)
	{
		if (!t.Hit || !Alive())
		{
			return;
		}
		Adrenaline = 1.0;
		CancelTreatment();
		Wound wound;
		wound.Where = t.EntryZone;
		double flesh = 0.0;
		for (int i = 0; i < static_cast<int>(Zone::Count); ++i)
		{
			const Zone zone = static_cast<Zone>(i);
			const double damage = t.ZoneDamage[i];
			flesh += damage;
			if (IsLimb(zone))
			{
				Muscle[LimbIndex(zone)] = std::min(Muscle[LimbIndex(zone)] + damage * 0.035 * WoundTuning::Limbs, 1.0);
			}
			else if (zone == Zone::Abdomen || zone == Zone::Pelvis)
			{
				Core = std::max(Core - damage * 0.03, 0.0);
			}
		}
		wound.External = Clamp(flesh * 0.05, 0.2, 2.5);
		Pain = std::min(Pain + (0.12 + flesh * 0.015) * WoundTuning::Pain, 1.0);

		const auto vessel = [&](Organ o, double rate, bool internal)
		{
			if (t.Struck(o))
			{
				(internal ? wound.Internal : wound.External) += rate * Severity(t.In(o));
				wound.Arterial = true;
			}
		};
		const auto organ = [&](Organ o, double rate)
		{
			if (t.Struck(o))
			{
				wound.Internal += rate * Severity(t.In(o));
			}
		};
		vessel(Organ::LeftCarotid, 50, false);
		vessel(Organ::RightCarotid, 50, false);
		vessel(Organ::LeftBrachial, 14, false);
		vessel(Organ::RightBrachial, 14, false);
		vessel(Organ::LeftFemoral, 65, false);
		vessel(Organ::RightFemoral, 65, false);
		vessel(Organ::Aorta, 70, true);
		organ(Organ::Heart, 35);
		organ(Organ::LeftLung, 12);
		organ(Organ::RightLung, 12);
		organ(Organ::Liver, 16);
		organ(Organ::Spleen, 12);
		organ(Organ::LeftKidney, 8);
		organ(Organ::RightKidney, 8);
		organ(Organ::Gut, 3);

		if (t.Struck(Organ::Airway))
		{
			Airway = std::max(Airway - 0.7, 0.05);
		}
		Fracture[LimbIndex(Zone::LeftArm)] |= t.Struck(Organ::LeftHumerus);
		Fracture[LimbIndex(Zone::RightArm)] |= t.Struck(Organ::RightHumerus);
		Fracture[LimbIndex(Zone::LeftLeg)] |= t.Struck(Organ::LeftFemur) || t.Struck(Organ::LeftTibia);
		Fracture[LimbIndex(Zone::RightLeg)] |= t.Struck(Organ::RightFemur) || t.Struck(Organ::RightTibia);
		if (t.Struck(Organ::LumbarSpine))
		{
			LegsParalysed = true;
			wound.Internal += 60.0; // nobody walks away from this one, so it does not last long either
		}
		WoundList.push_back(wound);
		OpenLegWound();
		if (t.Struck(Organ::Heart))
		{
			StartDying(CauseOfDeath::HeartFailure, WoundTuning::Heart);
		}
		if (t.Struck(Organ::Aorta))
		{
			StartDying(CauseOfDeath::BloodLoss, WoundTuning::Heart);
		}
		if (t.Struck(Organ::CervicalSpine) || t.Struck(Organ::ThoracicSpine))
		{
			StartDying(CauseOfDeath::Suffocation, 4.0);
		}
		if (t.Struck(Organ::LeftLung) || t.Struck(Organ::RightLung))
		{
			StartDying(CauseOfDeath::Suffocation, WoundTuning::Lung);
		}
		if (t.Struck(Organ::Brain))
		{
			Die(CauseOfDeath::BrainDestroyed);
		}
	}

	void ApplyFall(double metresPerSecond)
	{
		const double severity = Ramp(metresPerSecond, 7.0, 16.0);
		if (severity <= 0.0 || !Alive())
		{
			return;
		}
		Adrenaline = 1.0;
		Pain = std::min(Pain + severity, 1.0);
		for (const Zone leg : {Zone::LeftLeg, Zone::RightLeg})
		{
			Muscle[LimbIndex(leg)] = std::min(Muscle[LimbIndex(leg)] + severity * 0.7, 1.0);
		}
		Fracture[LimbIndex(Zone::RightLeg)] |= severity > 0.25;
		Fracture[LimbIndex(Zone::LeftLeg)] |= severity > 0.45;
		if (severity > 0.25)
		{
			Wound leg; // the break has to be splinted before anyone stands on it
			leg.Where = Zone::RightLeg;
			leg.External = 0.2;
			WoundList.push_back(leg);
		}
		OpenLegWound();
		if (severity > 0.5)
		{
			Wound internal;
			internal.Where = Zone::Abdomen;
			internal.Internal = 20.0 * (severity - 0.5);
			WoundList.push_back(internal);
		}
		if (severity >= 1.0)
		{
			Die(CauseOfDeath::Fall);
		}
	}

	/** Starts on the wound that bleeds most among those hands can reach, or on the leg that keeps the body down if nothing bleeds badly. */
	bool StartTreatment()
	{
		if (!Conscious() || Treating())
		{
			return false;
		}
		double worst = 0.0;
		for (size_t i = 0; i < WoundList.size(); ++i)
		{
			const Wound& w = WoundList[i];
			if (!w.Treated && w.External > worst)
			{
				worst = w.External;
				TreatIndex = static_cast<int>(i);
			}
		}
		if (worst < CannotWaitMlPerSec)
		{
			for (size_t i = 0; i < WoundList.size(); ++i)
			{
				if (!WoundList[i].Treated && IsLeg(WoundList[i].Where))
				{
					TreatIndex = static_cast<int>(i);
					break;
				}
			}
		}
		if (!Treating())
		{
			return false;
		}
		TreatDuration = TreatLeft = WoundList[static_cast<size_t>(TreatIndex)].Arterial ? 7.0 : 5.0;
		return true;
	}
	void CancelTreatment() { TreatIndex = -1; }

	/** Effort is how hard the body works right now, 0 at rest and 1 at a sprint. */
	void Update(double dt, double effort)
	{
		if (!Alive())
		{
			return;
		}
		if (Dying())
		{
			Consciousness = std::max(Consciousness - dt / 1.5, 0.0);
			DyingLeft -= dt;
			if (DyingLeft <= 0.0)
			{
				Die(Mortal);
				return;
			}
		}
		Exertion += (effort - Exertion) * (1.0 - std::exp(-dt / (effort > Exertion ? 6.0 : 18.0)));
		Adrenaline *= std::exp(-dt / 45.0);
		Pain = MoveTowards(Pain, PainFloor(), dt * 0.006);

		Blood = std::max(Blood - BleedingMlPerSec() * dt, 0.0);
		for (Wound& w : WoundList)
		{
			// Small vessels clot by themselves. A torn artery or organ practically does not.
			const double clotSeconds = w.Arterial || w.Internal > 1.0 ? 1800.0 : 140.0;
			const double keep = std::exp(-dt / clotSeconds);
			w.External *= keep;
			w.Internal *= keep;
		}
		UpdateTreatment(dt);
		UpdateOxygen(dt);
		if (!Dying())
		{
			UpdateBrain(dt);
		}
	}

	Function GetFunction() const
	{
		Function f;
		f.Alive = Alive();
		f.Conscious = Conscious();
		const double pain = Pain * (1.0 - 0.7 * Adrenaline);
		const double shock = 1.0 - Ramp(PressureFactor(), 0.4, 1.0);

		const double left = LimbFunction(Zone::LeftLeg), right = LimbFunction(Zone::RightLeg);
		const double worst = std::min(left, right), best = std::max(left, right);
		// A shot leg gives way until it is bandaged. After that the other one carries most of the weight.
		const bool down = LegsParalysed || LegWoundOpen();
		f.CanStand = !down && best > LegsCarry;
		f.MoveSpeed = f.CanStand ? Lerp(0.28, 1.0, 0.75 * worst + 0.25 * best) : 0.14;
		f.MoveSpeed *= (1.0 - 0.25 * pain) * (1.0 - 0.5 * shock);
		f.CanSprint = worst > 0.7 && shock < 0.3 && OxygenLevel > 0.85 && Core > 0.4;
		f.Limp = 1.0 - worst;
		f.LimpSide = std::fabs(left - right) < 0.02 ? 0.0 : (left < right ? -1.0 : 1.0);

		const double support = LimbFunction(Zone::LeftArm), trigger = LimbFunction(Zone::RightArm);
		f.Handling = std::max(0.5 * support + 0.5 * trigger, 0.2) * (1.0 - 0.35 * pain) * (1.0 - 0.4 * shock) * (f.CanStand ? 1.0 : 0.75);
		f.SwayDeg = 0.18 + 0.55 * Exertion + 0.9 * (1.0 - support) + 0.9 * (1.0 - trigger) + 0.8 * pain + 1.4 * shock + 0.12 * Adrenaline + (f.CanStand ? 0.0 : 0.6);
		f.LeanLimit = down ? 0.5 * Core : Lerp(0.35, 1.0, Core) * (1.0 - 0.2 * pain);
		f.LeanSpeed = Lerp(0.3, 1.0, Core) * (1.0 - 0.4 * pain) * (1.0 - 0.4 * shock);
		f.Vision = f.Conscious || Dying() ? Ramp(Consciousness, 0.1, 0.75) : 0.0;
		return f;
	}

private:
	void StartDying(CauseOfDeath cause, double seconds)
	{
		if (Mortal != CauseOfDeath::None)
		{
			DyingLeft = std::min(DyingLeft, seconds);
			return;
		}
		Mortal = cause;
		DyingLeft = seconds;
		Awake = false;
		CancelTreatment();
	}

	static bool IsLeg(Zone z) { return z == Zone::LeftLeg || z == Zone::RightLeg; }
	static bool IsLimb(Zone z) { return z >= Zone::LeftArm && z <= Zone::RightLeg; }
	static int LimbIndex(Zone z) { return static_cast<int>(z) - static_cast<int>(Zone::LeftArm); }
	static double Severity(double cubicCm) { return Lerp(0.6, 1.6, Ramp(cubicCm, 0.0, 12.0)); }

	/** Legs that no longer carry are a wound to bandage, also when no bullet went in there and no single fall broke them. */
	void OpenLegWound()
	{
		if (std::max(LimbFunction(Zone::LeftLeg), LimbFunction(Zone::RightLeg)) <= LegsCarry && !LegWoundOpen())
		{
			Wound leg;
			leg.Where = Zone::RightLeg;
			leg.External = 0.2;
			WoundList.push_back(leg);
		}
	}
	double LimbFunction(Zone limb) const
	{
		const int i = LimbIndex(limb);
		return Clamp(1.0 - Muscle[i] * 0.8 - (Fracture[i] ? 0.75 : 0.0), IsLeg(limb) && LegsSplinted ? 0.35 : 0.0, 1.0);
	}

	double PainFloor() const
	{
		double floor = 0.0;
		for (const Wound& w : WoundList)
		{
			floor += w.Treated ? 0.04 : 0.09;
		}
		for (const bool broken : Fracture)
		{
			floor += broken ? 0.2 : 0.0;
		}
		return std::min(floor, 0.9);
	}

	/** Blood pressure relative to normal. The body compensates for the first 15 percent of blood loss. */
	double PressureFactor() const
	{
		const double loss = 1.0 - Blood / FullBloodMl;
		static constexpr double Curve[][2] = {{0, 1}, {.15, 1}, {.30, .80}, {.40, .52}, {.50, .22}, {.60, 0}};
		double volume = 0.0;
		for (int i = 1; i < 6; ++i)
		{
			if (loss < Curve[i][0])
			{
				volume = Lerp(Curve[i - 1][1], Curve[i][1], Ramp(loss, Curve[i - 1][0], Curve[i][0]));
				break;
			}
		}
		return Alive() ? volume : 0.0;
	}

	void UpdateTreatment(double dt)
	{
		if (!Treating())
		{
			return;
		}
		if (!Awake)
		{
			CancelTreatment();
			return;
		}
		TreatLeft -= dt * std::max(GetFunction().Handling, 0.25);
		if (TreatLeft > 0.0)
		{
			return;
		}
		Wound& w = WoundList[static_cast<size_t>(TreatIndex)];
		// A tourniquet stops a limb almost completely, whatever the number of holes. On the neck and trunk there is only pressure.
		if (IsLimb(w.Where))
		{
			for (Wound& other : WoundList)
			{
				if (other.Where == w.Where && !other.Treated)
				{
					other.External *= 0.005;
					other.Treated = true;
				}
			}
		}
		else
		{
			w.External *= 0.2;
		}
		LegsSplinted |= IsLeg(w.Where);
		w.Treated = true;
		TreatIndex = -1;
	}

	void UpdateOxygen(double dt)
	{
		const double target = Airway >= 0.5 ? Lerp(0.90, 0.98, Airway * 2.0 - 1.0) : 1.8 * Airway;
		OxygenLevel += (target - OxygenLevel) * (1.0 - std::exp(-dt / (target < OxygenLevel ? 35.0 : 10.0)));
	}

	void UpdateBrain(double dt)
	{
		const double delivery = PressureFactor() * OxygenLevel / 0.98;
		// With no circulation a person has around eight seconds before blacking out.
		Consciousness += delivery < 0.6 ? -dt * (0.6 - delivery) / 0.6 / 8.0 : dt * 0.08 * delivery;
		Consciousness = Clamp(Consciousness, 0.0, 1.0);
		Awake = Consciousness > (Awake ? 0.1 : 0.4);
		Anoxia = std::max(Anoxia + (delivery < 0.35 ? dt * (1.0 - delivery / 0.35) : -dt * 0.5), 0.0);
		Blackout = !Awake && delivery < 0.6 ? Blackout + dt : 0.0;
		if (Anoxia > BrainSurvivalSeconds || Blackout > BrainSurvivalSeconds) // nobody comes round from too little blood
		{
			Die(Blood < 0.65 * FullBloodMl ? CauseOfDeath::BloodLoss : CauseOfDeath::Suffocation);
		}
	}

	void Die(CauseOfDeath cause)
	{
		Cause = cause;
		Awake = false;
		Consciousness = 0.0;
		CancelTreatment();
	}

	std::vector<Wound> WoundList;
	double Blood = FullBloodMl;
	double OxygenLevel = 0.98;
	double Consciousness = 1.0;
	double Anoxia = 0.0;
	double Blackout = 0.0;
	double Pain = 0.0;
	double Adrenaline = 0.0;
	double Exertion = 0.0;
	double DyingLeft = 0.0;
	CauseOfDeath Mortal = CauseOfDeath::None;
	double Airway = 1.0;
	double Core = 1.0;
	double Muscle[4] = {};
	bool Fracture[4] = {};
	bool LegsParalysed = false;
	bool LegsSplinted = false;
	bool Awake = true;
	CauseOfDeath Cause = CauseOfDeath::None;
	int TreatIndex = -1;
	double TreatLeft = 0.0;
	double TreatDuration = 1.0;
};
}
