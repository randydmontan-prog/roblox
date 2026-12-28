// Street-racing layer: drift / near-miss scoring, nitrous refill, police pursuit with
// heat, cash and garage upgrades. Pure rules and AI; no Unreal types.
#pragma once
#include "ApexDriver.h"

namespace apex
{
enum class GameMode : uint8_t { Circuit, Pursuit, Drift, TimeTrial, Count };

inline const char* modeName(GameMode m)
{
	static const char* const n[] = {"STREET RACE", "POLICE PURSUIT", "DRIFT ATTACK", "TIME TRIAL"};
	return n[int(m)];
}
inline const char* modeBlurb(GameMode m)
{
	static const char* const n[] = {"Beat the grid. Slipstream, slides and close passes refill nitrous.",
									"Shake off the police. Longer escapes mean more heat and more cash.",
									"Chain slides for points before the clock runs out.",
									"Just you and the clock."};
	return n[int(m)];
}

/** Upgrade levels 0..3 bought with cash. */
struct Garage
{
	enum Part { Engine, Tyres, Nitrous, Brakes, Weight, PartCount };
	int level[PartCount] = {0, 0, 0, 0, 0};
	int cash = 0;

	static const char* partName(int p)
	{
		static const char* const n[] = {"ENGINE", "TYRES", "NITROUS", "BRAKES", "WEIGHT"};
		return n[p];
	}
	int price(int p) const
	{
		static const int base[] = {4000, 3500, 2500, 2000, 3000};
		return level[p] >= 3 ? 0 : base[p] * (level[p] + 1) * (level[p] + 1);
	}
	bool buy(int p)
	{
		if (p < 0 || p >= PartCount || level[p] >= 3 || cash < price(p)) return false;
		cash -= price(p);
		++level[p];
		return true;
	}
	/** Apply to a freshly constructed car. Arcade handling adds grip and holdable drifts. */
	void apply(Vehicle& v, bool arcade) const
	{
		v.enginePower = 1.0 + 0.07 * level[Engine];
		v.gripScale = (1.0 + 0.035 * level[Tyres]) * (arcade ? 1.10 : 1.0);
		v.p.nitroTorque *= 1.0 + 0.15 * level[Nitrous];
		v.p.nitroSeconds *= 1.0 + 0.25 * level[Nitrous];
		v.p.front.brakeTorque *= 1.0 + 0.05 * level[Brakes];
		v.p.rear.brakeTorque *= 1.0 + 0.05 * level[Brakes];
		v.p.mass -= 30.0 * level[Weight];
		v.driftAssist = arcade;
	}
};

/** Points for style, which also trickle nitrous back into the tank. */
struct StyleScore
{
	double total = 0, chain = 0, multiplier = 1;
	double chainTimer = 0;
	int nearMisses = 0;
	double lastBanked = 0;

	void update(Vehicle& v, const std::vector<Rival>& rivals, double lateral, bool onTrack, double dt)
	{
		const double ang = std::fabs(v.driftAngle);
		const bool drifting = onTrack && v.speed > 12.0 && ang > 0.17 && ang < 1.3;
		if (drifting)
		{
			chain += dt * 14.0 * v.speed * saturate(ang / 0.6) * multiplier;
			multiplier = std::min(5.0, multiplier + 0.35 * dt);
			chainTimer = 1.4;
			refill(v, 0.11 * dt);
		}
		if (v.slipstream > 0.3) refill(v, 0.035 * dt);
		missCooldown -= dt;
		for (const Rival& r : rivals)
		{
			const double side = std::fabs(r.lateral - lateral);
			if (missCooldown <= 0 && std::fabs(r.gap) < 2.5 && side > 1.9 && side < 3.0 && std::fabs(v.speed - r.speed) > 6.0)
			{
				++nearMisses;
				chain += 250 * multiplier;
				multiplier = std::min(5.0, multiplier + 0.5);
				chainTimer = 1.4;
				missCooldown = 1.2;
				refill(v, 0.10);
			}
		}
		if (!drifting && chain > 0 && (chainTimer -= dt) <= 0) bank();
	}
	void crash() { chain = 0; multiplier = 1; chainTimer = 0; }
	void bank() { lastBanked = chain; total += chain; chain = 0; multiplier = 1; chainTimer = 0; }
	static void refill(Vehicle& v, double a) { if (!v.nitroActive) v.nitro = std::min(1.0, v.nitro + a); }

private:
	double missCooldown = 0;
};

/** Heat, bust and escape bookkeeping for a chase. */
struct Pursuit
{
	enum class State : uint8_t { Chasing, Cooldown, Escaped, Busted };
	State state = State::Chasing;
	double heat = 1;       // 1..5
	double bust = 0;       // 0..1
	double evade = 0;      // 0..1
	double elapsed = 0;
	bool engaged = false;  // a unit has made contact, so there is something to escape from

	int unitsWanted() const { return std::min(6, 1 + int(heat)); }
	int payout() const { return state == State::Escaped ? int(1500 * heat + 25 * elapsed) : 0; }

	void update(double playerSpeed, double nearestCop, double dt)
	{
		if (state == State::Escaped || state == State::Busted) return;
		elapsed += dt;
		heat = std::min(5.0, 1.0 + elapsed / 40.0);
		const bool pinned = playerSpeed < 5.0 && nearestCop < 14.0 && elapsed > 5.0;
		bust = clampd(bust + (pinned ? dt / 3.5 : -dt / 2.0), 0.0, 1.0);
		engaged = engaged || nearestCop < 90.0;
		const bool clear = engaged && nearestCop > 130.0;
		evade = clampd(evade + (clear ? dt / 12.0 : -dt / 5.0), 0.0, 1.0);
		state = bust >= 1 ? State::Busted : evade >= 1 ? State::Escaped : clear ? State::Cooldown : State::Chasing;
	}
};

/** Police driver: joins the racing line to catch up, then rams, pits or boxes in. */
class CopDriver
{
public:
	Driver road;
	double courage = 0.5; // rises with heat
	bool wantsReset = false;

	DriverInput update(const Track& t, const Vehicle& v, const TrackPoint& here, const Rival& target, const std::vector<Rival>& others, double heat, double dt)
	{
		courage = clampd(0.25 + 0.15 * heat, 0.0, 1.0);
		// Rubber band: units close from far away but never teleport.
		road.skill = clampd(0.90 + 0.02 * heat + 0.0006 * std::max(0.0, target.gap - 30.0), 0.88, 1.06);
		DriverInput in = road.update(t, v, here, others, dt);
		wantsReset = road.wantsReset;
		if (target.gap > 0 && target.gap < 160.0)
		{
			// Arrive at the target's speed rather than sailing past a parked car.
			const double cap = std::sqrt(target.speed * target.speed + 2 * 6.0 * std::max(0.0, target.gap - 7.0)) + 2.0 + 6.0 * courage * saturate(target.speed / 15.0);
			if (v.speed > cap) { in.throttle = 0; in.brake = std::max(in.brake, saturate((v.speed - cap) * 0.25)); }
		}
		const bool close = target.gap > -4.0 && target.gap < 28.0;
		if (close && std::fabs(here.lateral) < t.halfWidth + 1.0)
		{
			// Aim for the rear quarter; brake alongside once past, to box the player in.
			const double side = here.lateral > target.lateral ? 1.0 : -1.0;
			const double aimLat = clampd(target.lateral + side * lerpd(1.6, 0.7, courage), -t.halfWidth + 1.1, t.halfWidth - 1.1);
			const double ahead = std::max(9.0, target.gap + 0.25 * v.speed);
			const Vec3 aim = t.pointAt(here.s + ahead, aimLat);
			const Vec3 l = v.body.rot.unrotate(aim - v.body.pos);
			const double steer = std::atan(2.0 * l.y / std::max(1.0, l.x * l.x + l.y * l.y) * (v.p.wheelbase + 0.001 * v.speed * v.speed));
			const double blend = 0.75;
			in.steer = lerpd(in.steer, clampd(steer / v.p.maxSteer, -1.0, 1.0), blend);
			const double corner = t.at(here.index + int(v.speed * 0.12 / t.step)).offLineSpeed * 0.97;
			const double push = saturate(target.speed / 15.0);
			const double want = std::min(corner, target.speed + (target.gap > 6.5 ? 3.0 + 6.0 * courage * push : push));
			const double e = want - v.speed;
			in.throttle = saturate(0.4 + 0.4 * e);
			in.brake = e < -1.0 ? saturate(-0.35 * (e + 1.0)) : 0.0;
		}
		else if (target.gap <= -4.0 && target.gap > -40.0)
		{
			in.throttle = 0; // overshot: slow and block
			in.brake = target.speed < v.speed ? 0.5 : 0.0;
			if (v.speed < 6.0 || target.speed > v.speed + 3.0) { in.throttle = 0.5; in.brake = 0; }
		}
		return in;
	}
};

/** Prize money: position, style and clean-lap bonuses. */
inline int raceReward(int position, int field, double style, bool cleanBest)
{
	const double base = 2500.0 * std::max(0.15, 1.0 - 0.8 * (position - 1) / std::max(1, field - 1));
	return int(base + style * 0.10 + (cleanBest ? 500 : 0));
}
} // namespace apex
