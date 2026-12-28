// One complete event: grid, countdown, rules for each mode, AI, police, rewards.
// Hosts (the Unreal game mode, the browser preview, the tests) call think() once per
// frame, move the cars, then read state back for rendering.
#pragma once
#include "ApexStreet.h"

namespace apex
{
struct EventSetup
{
	int map = 1;
	GameMode mode = GameMode::Circuit;
	int opponents = 7;
	int laps = 3;
	double difficulty = 0.6; // 0..1
	double wetness = 0;
	bool arcade = true;
	bool manualGears = false;
	Garage garage;
	CarLook look;
};

struct CarSlot
{
	Vehicle v;
	Driver ai;
	CopDriver cop;
	bool player = false, police = false, active = true;
	RaceEntry entry;
	TrackPoint here;
	int hint = -1;
	int number = 0;
	CarLook look;
	double assistSteer = 0;
	uint32_t teleports = 0; // bumped whenever the rules move the car directly
	double duty = 0;   // seconds a police unit has left before it breaks off
	double impact = 0; // last collision strength, m/s; decays, drives sound and shake
};

class Session
{
public:
	enum class State : uint8_t { Countdown, Running, Finished };

	EventSetup setup;
	Track track;
	std::vector<CarSlot> cars; // [0] is the player
	State state = State::Countdown;
	double clock = 0;          // seconds since the lights went out; negative before
	StyleScore style;
	Pursuit pursuit;
	int position = 1, reward = 0;
	double nearestCop = 1e9;
	static constexpr double kDriftTime = 120;

	void begin(const EventSetup& s)
	{
		setup = s;
		track = Track::make(s.map);
		cars.clear();
		style = StyleScore();
		pursuit = Pursuit();
		sent = 0;
		state = State::Countdown;
		clock = -4.0;
		reward = 0;
		finishers = 0;
		nearestCop = 1e9;
		const bool racers = s.mode == GameMode::Circuit;
		const int n = racers ? std::max(0, s.opponents) : 0;
		const int cops = s.mode == GameMode::Pursuit ? 6 : 0;
		cars.resize(size_t(1 + n + cops));
		Rng g(uint32_t(s.map * 977 + 31));
		for (size_t i = 0; i < cars.size(); ++i)
		{
			CarSlot& c = cars[i];
			c.player = i == 0;
			c.police = int(i) > n;
			c.number = c.player ? 7 : 10 + int(i) * 7;
			c.look = c.player ? s.look : CarLook::rival(int(i), c.police);
			c.v.wetness = s.wetness;
			if (c.player)
			{
				s.garage.apply(c.v, s.arcade, s.look[CarLook::Model]);
				c.v.assists.autoGears = !s.manualGears;
				c.v.assists.stability = false;
			}
			else
			{
				Garage().apply(c.v, false, c.look[CarLook::Model]);
				c.v.gripScale *= s.arcade ? 1.06 : 1.0;
				c.v.assists.stability = true;
				c.ai.skill = lerpd(0.86, 0.985, s.difficulty) + g.range(-0.018, 0.018);
				c.ai.aggression = g.range(0.3, 0.9);
				if (c.police) { c.v.enginePower = 1.12; c.active = false; }
			}
			// The player starts last in races: room to overtake is the fun part.
			const int slot = racers ? (c.player ? n : int(i) - 1) : 0;
			resetTo(c, track.length - 12.0 - 9.0 * slot, racers ? (slot & 1 ? 2.8 : -2.8) : 0.0);
			c.hint = -1;
			locate(c);
		}
	}

	CarSlot& player() { return cars[0]; }
	const CarSlot& player() const { return cars[0]; }

	/** Rules and decisions for this frame. `raw` is the player's input, -1..1 / 0..1. */
	void think(const DriverInput& raw, double dt)
	{
		for (CarSlot& c : cars) if (c.active) { locate(c); c.impact *= std::exp(-dt * 5.0); }
		clock += dt;
		if (state == State::Countdown && clock >= 0) state = State::Running;
		const bool go = state != State::Countdown;

		if (setup.mode == GameMode::Pursuit && state == State::Running) runPursuit(dt);

		for (size_t i = 0; i < cars.size(); ++i)
		{
			CarSlot& c = cars[i];
			if (!c.active) continue;
			const std::vector<Rival> around = rivalsOf(i);
			DriverInput in;
			if (!go) { in.brake = 1; if (c.player) in.throttle = raw.throttle; }
			else if (c.player && !c.entry.finished) in = shapeInput(c, raw, dt);
			else if (c.police)
			{
				const CarSlot& p = cars[0];
				in = c.cop.update(track, c.v, c.here, {gapTo(c, p), p.here.lateral, p.v.speed}, around, pursuit.heat, dt);
				if (c.duty <= 0) { in.throttle = std::min(in.throttle, c.v.speed > 14 ? 0.0 : 0.3); in.nitro = false; }
				if (c.cop.wantsReset && distance(c, p) > 60) c.active = false; // despawn, dispatch sends another
				if (state == State::Finished) { in = DriverInput(); in.brake = 1; }
			}
			else
			{
				in = c.ai.update(track, c.v, c.here, around, dt);
				if (c.ai.wantsReset) resetTo(c, c.here.s, 0);
				if (c.entry.finished) in.throttle *= 0.55; // cool-down lap
				// Opponents spend nitrous on the straights.
				in.nitro = !c.entry.finished && in.throttle > 0.95 && std::fabs(track.at(c.here.index + 25).lineCurvature) < 0.002 && c.v.nitro > 0.25;
			}
			c.v.input = in;
			if (go && !c.police && c.entry.update(track, c.here, clock, dt) && setup.mode == GameMode::Circuit && c.entry.lap >= setup.laps)
			{
				c.entry.finished = true;
				++finishers;
				if (c.player) finish(finishers);
			}
		}
		updatePosition();
		if (state != State::Running) return;

		CarSlot& p = cars[0];
		style.update(p.v, rivalsOf(0), p.here.lateral, std::fabs(p.here.lateral) < track.halfWidth + 1.5, dt);
		if (setup.mode == GameMode::Drift && clock >= kDriftTime) { style.bank(); finish(1); }
	}

	/** Put a car back on the road, stationary, facing the right way. */
	void resetTo(CarSlot& c, double s, double lateral)
	{
		Vec3 f, u;
		const Vec3 p = track.pointAt(s, lateral, &f, &u);
		c.v.placeAt(p, f, u);
		++c.teleports;
		c.hint = -1;
	}
	/** Police units still to be dealt with; outlast them all and the chase is won. */
	static constexpr int kUnits = 9;
	int unitsLeft() const
	{
		int n = kUnits - sent;
		for (const CarSlot& c : cars) n += c.police && c.active && c.duty > 0;
		return n;
	}
	void recoverPlayer() { resetTo(cars[0], cars[0].here.s, clampd(cars[0].here.lateral, -3.0, 3.0)); style.crash(); }

	/** Ground planes under each wheel, from the analytic track surface. */
	void sampleGround(CarSlot& c) const
	{
		for (int i = 0; i < 4; ++i)
		{
			const Vec3 a = c.v.body.pos + c.v.body.rot.rotate(c.v.wheelAnchor(i));
			const TrackPoint q = track.sample(a.x, a.y, c.hint);
			c.v.ground[i] = {Vec3(a.x, a.y, q.height), q.normal, q.surface, true};
		}
	}

	/** Call when a car hits something, with the closing speed in m/s. */
	void onImpact(CarSlot& c, double closing)
	{
		if (closing < 1.0) return;
		c.impact = std::max(c.impact, closing);
		if (closing > 4.0)
		{
			c.v.damage = std::min(1.0, c.v.damage + (closing - 4.0) * (setup.arcade ? 0.006 : 0.018));
			if (c.player) style.crash();
		}
	}

	/** Physics for hosts without their own engine. Unreal uses Chaos instead. */
	void moveAndCollide(double dt)
	{
		for (CarSlot& c : cars) if (c.active) { sampleGround(c); c.v.advance(dt); }
		for (size_t i = 0; i < cars.size(); ++i)
			for (size_t j = i + 1; j < cars.size(); ++j)
				if (cars[i].active && cars[j].active) collidePair(cars[i], cars[j]);
		for (CarSlot& c : cars) if (c.active) collideWalls(c);
	}

	double gapTo(const CarSlot& a, const CarSlot& b) const
	{
		double g = b.here.s - a.here.s;
		if (g > track.length * 0.5) g -= track.length;
		if (g < -track.length * 0.5) g += track.length;
		return g;
	}

private:
	int finishers = 0;
	double dispatch = 0;
	int sent = 0;

	static double distance(const CarSlot& a, const CarSlot& b) { return (a.v.body.pos - b.v.body.pos).len(); }
	void locate(CarSlot& c)
	{
		c.hint = track.nearest(c.v.body.pos.x, c.v.body.pos.y, c.hint);
		c.here = track.sample(c.v.body.pos.x, c.v.body.pos.y, c.hint);
	}

	std::vector<Rival> rivalsOf(size_t i)
	{
		std::vector<Rival> out;
		CarSlot& me = cars[i];
		me.v.slipstream = 0;
		for (size_t j = 0; j < cars.size(); ++j)
		{
			if (j == i || !cars[j].active) continue;
			const double gap = gapTo(me, cars[j]);
			if (std::fabs(gap) > 90) continue;
			me.v.slipstream = std::max(me.v.slipstream, slipstreamFactor(gap, cars[j].here.lateral - me.here.lateral, me.v.speed));
			if (me.police && j == 0) continue; // the target is handled separately
			out.push_back({gap, cars[j].here.lateral, cars[j].v.speed});
		}
		return out;
	}

	/** Speed-sensitive steering, plus self-aligning help in arcade mode. */
	DriverInput shapeInput(CarSlot& c, const DriverInput& raw, double dt) const
	{
		DriverInput in = raw;
		const double limit = c.v.usefulSteerLimit() / c.v.p.maxSteer;
		double want = clampd(raw.steer, -1.0, 1.0) * std::min(1.0, limit * (raw.handbrake > 0.1 ? 1.6 : 1.0));
		if (setup.arcade && c.v.speed > 8) // counter-steer with the slide
			want = clampd(want + 0.75 * c.v.driftAngle / c.v.p.maxSteer, -1.0, 1.0);
		const double rate = std::fabs(want) < std::fabs(c.assistSteer) ? 6.5 : 4.0;
		c.assistSteer += clampd(want - c.assistSteer, -rate * dt, rate * dt);
		in.steer = c.assistSteer;
		return in;
	}

	void updatePosition()
	{
		position = 1;
		for (size_t i = 1; i < cars.size(); ++i)
		{
			if (cars[i].police) continue;
			const bool ahead = cars[i].entry.finished != cars[0].entry.finished ? cars[i].entry.finished
				: cars[i].entry.finished ? cars[i].entry.finishTime < cars[0].entry.finishTime : cars[i].entry.progress > cars[0].entry.progress;
			position += ahead;
		}
	}

	void finish(int place)
	{
		style.bank();
		state = State::Finished;
		position = place;
		if (setup.mode == GameMode::Circuit) reward = raceReward(place, int(cars.size()), style.total, cars[0].entry.warnings == 0);
		else if (setup.mode == GameMode::Drift) reward = int(style.total * 0.25);
		else if (setup.mode == GameMode::Pursuit) reward = pursuit.payout() + int(style.total * 0.10);
	}

	void runPursuit(double dt)
	{
		CarSlot& p = cars[0];
		nearestCop = 1e9;
		int live = 0;
		for (CarSlot& c : cars)
		{
			if (!c.police || !c.active) continue;
			const double d = distance(c, p);
			c.duty -= dt;
			if (d > 420) { c.active = false; continue; }
			nearestCop = std::min(nearestCop, d);
			++live;
		}
		pursuit.update(p.v.speed, nearestCop, dt);
		dispatch -= dt;
		// Reinforcements arrive from behind while the chase is hot, none while escaping.
		if (clock > 1.5 && sent < kUnits && live < pursuit.unitsWanted() && dispatch <= 0 && pursuit.state == Pursuit::State::Chasing)
			for (CarSlot& c : cars)
				if (c.police && !c.active)
				{
					const double back = 45.0 + 12.0 * live;
					const double speed = std::min(p.v.speed + 4.0, track.pointSpeed(p.here.s - back));
					resetTo(c, p.here.s - back, live & 1 ? 2.5 : -2.5);
					c.v.body.vel = c.v.body.rot.rotate({speed, 0, 0});
					for (WheelState& w : c.v.wheel) w.omega = speed / c.v.p.wheelRadius;
					c.v.damage = 0;
					c.active = true;
					c.duty = 38.0;
					locate(c);
					++sent;
					dispatch = 6.0;
					break;
				}
		if (pursuit.state == Pursuit::State::Escaped || pursuit.state == Pursuit::State::Busted) finish(1);
	}

	void impulse(CarSlot& c, const Vec3& at, const Vec3& j) const
	{
		c.v.body.vel += j * (1.0 / c.v.p.mass);
		const Vec3 up = c.v.body.rot.rotate({0, 0, 1});
		c.v.body.angVel += up * (up.dot((at - c.v.body.pos).cross(j)) / c.v.p.inertia.z);
	}
	void collideWalls(CarSlot& c)
	{
		for (int k = 0; k < 4; ++k)
		{
			const Vec3 at = c.v.body.pos + c.v.body.rot.rotate({k < 2 ? 2.25 : -2.25, k & 1 ? 0.95 : -0.95, 0});
			const TrackPoint q = track.sample(at.x, at.y, c.hint);
			const double pen = std::fabs(q.lateral) - track.barrier();
			if (pen <= 0) continue;
			const TrackNode& n = track.at(q.index);
			const Vec3 inward = Vec3(-n.ty, n.tx, 0) * -signd(q.lateral);
			const Vec3 r = at - c.v.body.pos;
			const Vec3 vel = c.v.body.vel + c.v.body.angVel.cross(r);
			const double vn = vel.dot(inward);
			c.v.body.pos += inward * pen;
			if (vn >= 0) continue;
			const double rn = r.cross(inward).z;
			const double j = -1.25 * vn / (1.0 / c.v.p.mass + rn * rn / c.v.p.inertia.z);
			const Vec3 tang = (vel - inward * vn).norm();
			impulse(c, at, inward * j - tang * (0.18 * j));
			onImpact(c, -vn);
		}
	}
	void collidePair(CarSlot& a, CarSlot& b)
	{
		if (distance(a, b) > 6) return;
		for (double fa : {1.35, 0.0, -1.35}) for (double fb : {1.35, 0.0, -1.35})
		{
			const Vec3 pa = a.v.body.pos + a.v.body.rot.rotate({fa, 0, 0}), pb = b.v.body.pos + b.v.body.rot.rotate({fb, 0, 0});
			Vec3 d = pb - pa; d.z = 0;
			const double pen = 1.94 - d.len();
			if (pen <= 0 || d.len() < 1e-6) continue;
			const Vec3 n = d.norm();
			a.v.body.pos += n * (-0.5 * pen); b.v.body.pos += n * (0.5 * pen);
			const Vec3 at = (pa + pb) * 0.5, ra = at - a.v.body.pos, rb = at - b.v.body.pos;
			const double vn = (b.v.body.vel + b.v.body.angVel.cross(rb) - a.v.body.vel - a.v.body.angVel.cross(ra)).dot(n);
			if (vn >= 0) continue;
			const double ca = ra.cross(n).z, cb = rb.cross(n).z;
			const double j = -1.2 * vn / (1 / a.v.p.mass + 1 / b.v.p.mass + ca * ca / a.v.p.inertia.z + cb * cb / b.v.p.inertia.z);
			impulse(a, at, n * -j); impulse(b, at, n * j);
			onImpact(a, -vn); onImpact(b, -vn);
		}
	}
};
} // namespace apex
