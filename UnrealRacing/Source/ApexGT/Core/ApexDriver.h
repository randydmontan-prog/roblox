// AI driver (racing line, braking points, overtaking, recovery) and race bookkeeping.
#pragma once
#include "ApexTrack.h"
#include "ApexVehicle.h"

namespace apex
{
struct Rival
{
	double gap = 1e9;    // metres ahead (+) or behind (-) along the track
	double lateral = 0;
	double speed = 0;
};

class Driver
{
public:
	double skill = 0.95;      // scales planned speed; 1.0 = the reference plan
	double aggression = 0.5;
	bool wantsReset = false;

	DriverInput update(const Track& t, const Vehicle& v, const TrackPoint& here, const std::vector<Rival>& rivals, double dt)
	{
		DriverInput in;
		const Vec3 fwd = v.body.rot.rotate({1, 0, 0});
		const double speed = std::max(0.0, v.body.vel.dot(fwd));
		const double limit = t.halfWidth - 1.3;

		// --- choose a lateral position: racing line, or alongside slower traffic ---
		double speedCap = 1e9, desired = 0;
		bool passing = false;
		const double lineHere = t.at(here.index).line;
		for (const Rival& r : rivals)
		{
			const double closing = speed - r.speed;
			if (r.gap > 0 && r.gap < 9 + 1.6 * std::max(closing, 0.0) + 0.22 * speed)
			{
				// Take the side with more room; stay committed once alongside.
				double side = r.lateral > 0 ? -1.0 : 1.0;
				if (r.gap < 7 && std::fabs(here.lateral - r.lateral) > 1.6) side = signd(here.lateral - r.lateral);
				desired = clampd(r.lateral + side * 2.9, -limit, limit);
				passing = true;
				const bool overlap = std::fabs(here.lateral - r.lateral) < 2.2;
				if (overlap)
				{
					const double room = std::max(0.0, r.gap - 5.8 - 0.06 * speed);
					speedCap = std::min(speedCap, std::sqrt(r.speed * r.speed + 2 * 7.0 * room * (0.6 + 0.4 * aggression)) + (room > 1.0 ? 1.0 : -2.5));
				}
			}
			else if (std::fabs(r.gap) < 6.0)
			{
				// Side by side: leave a car's width.
				const double dir = signd(here.lateral - r.lateral);
				const double keep = r.lateral + dir * 2.6;
				desired = clampd(dir > 0 ? std::max(keep, lineHere) : std::min(keep, lineHere), -limit, limit);
				passing = true;
			}
		}
		const double wantBias = passing ? desired - lineHere : 0.0;
		bias += clampd(wantBias - bias, -3.2 * dt, 3.2 * dt);

		// --- steering: pure pursuit to a point on that path ---
		const double look = 5.0 + 0.30 * speed;
		const int ahead = std::max(2, int(look / t.step));
		const TrackNode& n = t.at(here.index + ahead);
		const double off = clampd(n.line + bias, -limit, limit);
		const Vec3 aim(n.pos.x - n.ty * off, n.pos.y + n.tx * off, n.pos.z + n.bank * off);
		const Vec3 local = v.body.rot.unrotate(aim - v.body.pos);
		const double d2 = local.x * local.x + local.y * local.y;
		const double kappa = 2.0 * local.y / std::max(d2, 1.0);
		const double under = 0.0010 * speed * speed; // understeer compensation
		double steer = std::atan(kappa * (v.p.wheelbase + under));
		// Counter-steer when the rear steps out.
		const double yaw = v.body.angVel.dot(v.body.rot.rotate({0, 0, 1}));
		steer += clampd((kappa * speed - yaw) * 0.05, -0.12, 0.12);
		const double lim = v.usefulSteerLimit() + 0.03;
		in.steer = clampd(steer, -lim, lim) / v.p.maxSteer;

		// --- speed: minimum of the plan over a short preview ---
		double target = 1e9;
		const double offLine = saturate(std::max(std::fabs(bias), std::fabs(wantBias)) / 2.0);
		for (int k = 0; k <= 3; ++k)
		{
			const TrackNode& q = t.at(here.index + k + int(speed * 0.10 / t.step));
			target = std::min(target, lerpd(q.speed, q.offLineSpeed, offLine));
		}
		const double wetF = std::sqrt(surfaceGrip(Surface::Asphalt, v.wetness));
		target *= skill * wetF * (1.0 - 0.10 * v.damage) * (1.0 - 0.07 * v.slipstream);
		if (std::fabs(here.lateral) > t.halfWidth + 0.6) target = std::min(target, std::max(14.0, speed - 1.0));
		target = std::min(target, speedCap);
		const double err = target - speed;
		in.throttle = saturate(0.35 + err * 0.45);
		if (err < -0.4) { in.throttle = 0; in.brake = saturate((-err - 0.4) * 0.40); }
		// Ease off the power while the tyres are busy steering.
		const double latUse = std::fabs(v.accelLat) / (1.55 * kGravity);
		in.throttle *= clampd(1.35 - 0.55 * latUse, 0.35, 1.0);
		// Rear sliding: breathe off, and more so the further past the peak it is.
		const double rearSat = std::max(v.wheel[RL].tire.saturation, v.wheel[RR].tire.saturation);
		if (speed > 15.0) in.throttle *= clampd(1.9 - 0.8 * rearSat, 0.05, 1.0);

		// --- stuck or facing the wrong way: ask for a recovery ---
		const TrackNode& hereN = t.at(here.index);
		const double facing = fwd.x * hereN.tx + fwd.y * hereN.ty;
		const bool bad = v.speed < 2.5 || facing < 0.0 || std::fabs(here.lateral) > t.barrier() + 2;
		stuck = bad ? stuck + dt : 0.0;
		wantsReset = stuck > 4.0;
		if (wantsReset) { stuck = 0; bias = 0; }
		return in;
	}

private:
	double bias = 0, stuck = 0;
};

/** Lap, sector and position tracking for one car. */
struct RaceEntry
{
	int lap = 0;               // completed laps
	double progress = 0;       // total distance, for ordering
	double lapTime = 0, lastLap = 0, bestLap = 0;
	double sector[3] = {0, 0, 0}, bestSector[3] = {0, 0, 0};
	int nextSector = 0;
	bool lapValid = true, armed = false, finished = false;
	double finishTime = 0;
	int warnings = 0;

	/** Call every frame. Returns true when a lap is completed. */
	bool update(const Track& t, const TrackPoint& at, double raceTime, double dt)
	{
		if (finished) return false;
		const double lapLen = t.length;
		if (!started)
		{
			lastS = at.s;
			started = true;
			base = at.s > lapLen * 0.5 ? -lapLen : 0.0; // gridded behind the line
			progress = base + at.s;
			armed = at.s <= lapLen * 0.5;
		}
		double ds = at.s - lastS;
		const bool wrapFwd = ds < -0.5 * lapLen, wrapBack = ds > 0.5 * lapLen;
		if (wrapFwd) { ds += lapLen; base += lapLen; }
		if (wrapBack) { ds -= lapLen; base -= lapLen; }
		progress = base + at.s;
		lastS = at.s;
		if (armed) lapTime += dt;

		const bool off = std::fabs(at.lateral) > t.halfWidth + t.kerbWidth + 0.9;
		if (off && !wasOff && armed) { lapValid = false; ++warnings; }
		wasOff = off;

		// Sectors have to be crossed in order, so reversing over the line earns nothing.
		if (armed && nextSector < 2 && at.s > lapLen * (nextSector + 1) / 3.0 && at.s < lapLen * (nextSector + 1) / 3.0 + 200.0 && ds > 0)
			closeSector();
		if (wrapFwd)
		{
			if (!armed) { armed = true; startLap(); return false; }
			if (nextSector == 2)
			{
				closeSector();
				lastLap = lapTime;
				if (lapValid && (bestLap <= 0 || lapTime < bestLap)) bestLap = lapTime;
				++lap;
				finishTime = raceTime;
				startLap();
				return true;
			}
		}
		return false;
	}

private:
	bool started = false, wasOff = false;
	double lastS = 0, base = 0, sectorStart = 0;
	void startLap() { lapTime = 0; sectorStart = 0; nextSector = 0; lapValid = true; }
	void closeSector()
	{
		const double st = lapTime - sectorStart;
		sector[nextSector] = st;
		if (bestSector[nextSector] <= 0 || st < bestSector[nextSector]) bestSector[nextSector] = st;
		sectorStart = lapTime;
		++nextSector;
	}
};

/** 0..1 tow from a car `gap` metres ahead and `lateral` metres to the side. */
inline double slipstreamFactor(double gap, double lateral, double speed)
{
	if (gap < 3.0 || gap > 45.0 || speed < 25.0) return 0;
	return (1.0 - gap / 45.0) * saturate(1.0 - std::fabs(lateral) / 2.2);
}
} // namespace apex
