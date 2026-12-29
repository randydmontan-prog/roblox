// Headless checks for the simulation core. No Unreal needed: see run_tests.sh.
#include "../Source/ApexGT/Core/ApexDriver.h"
#include "../Source/ApexGT/Core/ApexGame.h"
#include "../Source/ApexGT/Core/ApexSynth.h"
#include "../Source/ApexGT/Core/ApexMesh.h"
#include "../Source/ApexGT/Core/ApexShowroom.h"
#include "../Source/ApexGT/Core/ApexHub.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <set>
using namespace apex;

static int failures = 0;
static void check(bool ok, const char* name, double value, double lo, double hi)
{
	printf("%s  %-46s %9.3f   (expected %g .. %g)\n", ok ? "PASS" : "FAIL", name, value, lo, hi);
	if (!ok) ++failures;
}
static void within(const char* name, double v, double lo, double hi) { check(std::isfinite(v) && v >= lo && v <= hi, name, v, lo, hi); }

static void flatGround(Vehicle& v)
{
	for (auto& g : v.ground) { g.point = Vec3(0, 0, 0); g.normal = Vec3(0, 0, 1); g.valid = true; g.surface = Surface::Asphalt; }
}
static Vehicle flatCar()
{
	Vehicle v;
	v.placeAt({0, 0, 0}, {1, 0, 0}, {0, 0, 1});
	flatGround(v);
	return v;
}
// Mirrors the Unreal layer: ground sampled once per frame, then a batch of substeps.
static void groundFromTrack(Vehicle& v, const Track& t, int& hint)
{
	hint = t.nearest(v.body.pos.x, v.body.pos.y, hint);
	for (int i = 0; i < 4; ++i)
	{
		const Vec3 a = v.body.pos + v.body.rot.rotate(v.wheelAnchor(i));
		const TrackPoint p = t.sample(a.x, a.y, hint);
		v.ground[i] = {Vec3(a.x, a.y, p.height), p.normal, p.surface, true};
	}
}

static void tyreTests()
{
	puts("\n-- tyre");
	TireModel m;
	within("curve(1) is the peak", m.curve(1.0), 0.9999, 1.0001);
	within("curve falls past the peak: curve(4)", m.curve(4.0), 0.6, 0.97);
	auto steady = [&](double kappa, double tanA) {
		TireState s; s.surfaceTemp = s.coreTemp = 90;
		const double vx = 40;
		for (int i = 0; i < 400; ++i) { m.update(s, vx, -tanA * vx, vx * (1 + kappa), 3500, -0.052, 1, 24, 0.001); s.surfaceTemp = s.coreTemp = 90; }
		return s;
	};
	const double pureY = steady(0, m.p.peakSlipAngle).fy, both = steady(0.08, m.p.peakSlipAngle).fy;
	within("pure lateral mu at peak", pureY / 3500, 1.45, 1.65);
	within("combined slip cuts lateral force (ratio)", both / pureY, 0.6, 0.95);
	within("mu falls with load: mu(7000)/mu(3500)", m.peakMu(7000, 90, 0, -.052, 1) / m.peakMu(3500, 90, 0, -.052, 1), 0.85, 0.97);
}

static void carTests()
{
	puts("\n-- car on flat tarmac");
	{
		Vehicle v = flatCar();
		v.input.brake = 1;
		for (int i = 0; i < 600; ++i) v.advance(1 / 60.0);
		within("parked: drift after 10 s (m)", std::hypot(v.body.pos.x, v.body.pos.y), 0, 0.02);
		within("parked: height (m)", v.body.pos.z, 0.43, 0.45);
		double load = 0; for (auto& w : v.wheel) load += w.load;
		within("parked: tyre load / weight", load / (v.p.mass * kGravity), 0.99, 1.01);
	}
	{
		// 10% side slope, brakes on: must not creep.
		Vehicle v; const Vec3 n = Vec3(0, -0.1, 1).norm();
		v.placeAt({0, 0, 0}, {1, 0, 0}, n);
		for (auto& g : v.ground) { g.normal = n; g.valid = true; }
		v.input.brake = 1;
		for (int i = 0; i < 600; ++i) v.advance(1 / 60.0);
		within("parked on 10% bank: creep in 10 s (m)", std::hypot(v.body.pos.x, v.body.pos.y), 0, 0.15);
	}
	double t100 = 0, t200 = 0, top = 0;
	{
		Vehicle v = flatCar();
		v.input.throttle = 1;
		for (int i = 0; i < 60 * 70; ++i)
		{
			v.advance(1 / 60.0);
			if (!t100 && v.speedKmh() > 100) t100 = (i + 1) / 60.0;
			if (!t200 && v.speedKmh() > 200) t200 = (i + 1) / 60.0;
		}
		top = v.speedKmh();
		within("0-100 km/h (s)", t100, 2.8, 4.0);
		within("0-200 km/h (s)", t200, 8.0, 12.0);
		within("top speed (km/h)", top, 270, 300);
		within("top speed uses gear", v.gear, 6, 6);
		within("straight-line stability: sideways drift (m)", std::fabs(v.body.pos.y), 0, 1.0);
	}
	for (int abs = 1; abs >= 0; --abs)
	{
		Vehicle v = flatCar();
		v.assists.abs = abs;
		v.input.throttle = 1;
		while (v.speedKmh() < 200) v.advance(1 / 60.0);
		v.input.throttle = 0; v.input.brake = 1;
		for (int i = 0; i < 4; ++i) v.wheel[i].tire.surfaceTemp = v.wheel[i].tire.coreTemp = 90;
		const double x0 = v.body.pos.x;
		double tm = 0;
		while (v.speedKmh() > 2 && tm < 20) { v.advance(1 / 60.0); tm += 1 / 60.0; }
		within(abs ? "200-0 km/h with ABS (m)" : "200-0 km/h wheels locked (m)", v.body.pos.x - x0, 85, abs ? 125 : 160);
	}
	for (double spd : {80.0, 200.0})
	{
		// Constant speed, steering wound on slowly: record peak lateral g.
		Vehicle v = flatCar();
		v.body.vel = Vec3(spd / 3.6, 0, 0);
		for (auto& w : v.wheel) { w.omega = spd / 3.6 / v.p.wheelRadius; w.tire.surfaceTemp = w.tire.coreTemp = 90; }
		v.gear = spd > 150 ? 4 : 2; v.engineOmega = 700;
		double peak = 0;
		for (int i = 0; i < 60 * 9; ++i)
		{
			v.input.steer = std::min(v.usefulSteerLimit() / v.p.maxSteer, i / 540.0);
			v.input.throttle = saturate((spd - v.speedKmh()) * 0.2);
			for (auto& w : v.wheel) w.tire.surfaceTemp = w.tire.coreTemp = 90;
			v.advance(1 / 60.0);
			peak = std::max(peak, std::fabs(v.accelLat) / kGravity);
		}
		if (spd < 100) within("peak cornering g at 80 km/h", peak, 1.35, 1.75);
		else within("peak cornering g at 200 km/h (downforce)", peak, 1.75, 2.5);
	}
	{
		// Same manoeuvre at 30 and 144 fps must agree.
		double y[2]; int k = 0;
		for (double fps : {30.0, 144.0})
		{
			Vehicle v = flatCar();
			v.body.vel = Vec3(40, 0, 0);
			for (auto& w : v.wheel) w.omega = 40 / v.p.wheelRadius;
			v.gear = 3; v.engineOmega = 600; v.input.steer = 0.12; v.input.throttle = 0.4;
			for (int i = 0; i < int(3 * fps); ++i) v.advance(1 / fps);
			y[k++] = v.body.pos.y;
		}
		within("frame-rate independence: 30 vs 144 fps (m)", std::fabs(y[0] - y[1]), 0, 0.25);
		within("positive steer turns right (+Y)", y[0], 5, 100);
	}
	{
		Vehicle v = flatCar(); v.wetness = 1; v.input.throttle = 1;
		while (v.speedKmh() < 100) v.advance(1 / 60.0);
		const double x0 = v.body.pos.x; v.input.throttle = 0; v.input.brake = 1;
		for (int i = 0; i < 1200 && v.speedKmh() > 2; ++i) v.advance(1 / 60.0);
		within("100-0 km/h in the wet (m)", v.body.pos.x - x0, 38, 70);
	}
}

static void trackTests(const Track& t)
{
	printf("\n-- circuit: %s\n", t.info.name);
	within("length (m)", t.length, 3000, 6000);
	double minR = 1e9, turn = 0, maxLine = 0, vmin = 1e9, vmax = 0, minSep = 1e9, zlo = 1e9, zhi = -1e9, grade = 0;
	for (int i = 0; i < t.count(); ++i)
	{
		const TrackNode& n = t.at(i);
		minR = std::min(minR, 1 / std::max(1e-9, std::fabs(n.curvature)));
		turn += n.curvature * t.step;
		maxLine = std::max(maxLine, std::fabs(n.line));
		vmin = std::min(vmin, n.speed); vmax = std::max(vmax, n.speed);
		zlo = std::min(zlo, n.pos.z); zhi = std::max(zhi, n.pos.z);
		grade = std::max(grade, std::fabs(t.at(i + 1).pos.z - n.pos.z) / t.step);
		for (int j = i + 60; j < t.count() && j < i + t.count() - 60; j += 2)
			minSep = std::min(minSep, std::hypot(n.pos.x - t.at(j).pos.x, n.pos.y - t.at(j).pos.y));
	}
	within("tightest radius clears the barriers (m)", minR, t.barrier() + 5, 60);
	within("closed clockwise loop: total turn (rad)", turn, 2 * kPi - .1, 2 * kPi + .1);
	within("closest approach between straights (m)", minSep, 2 * t.barrier() + 6, 1e4);
	within("racing line stays on the road (m)", maxLine, 3, t.halfWidth - 1.3);
	within("slowest corner (km/h)", vmin * 3.6, 50, 130);
	within("fastest point (km/h)", vmax * 3.6, 210, 290);
	within("elevation change (m)", zhi - zlo, 4, 60);
	within("steepest grade", grade, 0.01, 0.12);
	Vec3 f, u;
	const Vec3 p = t.pointAt(1234, 3.0, &f, &u);
	const TrackPoint q = t.sample(p.x, p.y);
	within("sample inverts pointAt: s", q.s, 1233.8, 1234.2);
	within("sample inverts pointAt: lateral", q.lateral, 2.95, 3.05);
	within("sample inverts pointAt: height error", std::fabs(q.height - p.z), 0, 0.02);
	printf("      planned lap %.2f s\n", t.plannedLapTime());
}

static double soloLap(const Track& t, double skill, double wet, double& worst, int laps, std::ofstream* csv)
{
	Vehicle v; Driver d; d.skill = skill; v.assists.stability = true; v.wetness = wet;
	Vec3 f, u; const Vec3 p = t.pointAt(t.length - 40, 0, &f, &u);
	v.placeAt(p, f, u);
	RaceEntry e; int hint = -1; worst = 0;
	for (int i = 0; i < 60 * 200 * laps && e.lap < laps; ++i)
	{
		groundFromTrack(v, t, hint);
		const TrackPoint h = t.sample(v.body.pos.x, v.body.pos.y, hint);
		e.update(t, h, i / 60.0, 1 / 60.0);
		worst = std::max(worst, std::fabs(h.lateral));
		v.input = d.update(t, v, h, {}, 1 / 60.0);
		v.advance(1 / 60.0);
		if (csv && i % 6 == 0)
			*csv << i / 60.0 << ',' << h.s << ',' << h.lateral << ',' << v.speedKmh() << ',' << t.at(h.index).speed * 3.6 << ',' << v.input.throttle << ',' << v.input.brake << ',' << v.input.steer << ',' << v.gear << ',' << v.rpm() << ',' << v.accelLat / kGravity << ',' << v.accelLong / kGravity << ',' << v.wheel[RL].tire.surfaceTemp << ',' << v.wheel[RL].tire.wear << ',' << v.wheel[FL].brakeTemp << '\n';
	}
	return e.lap >= laps ? e.lastLap : 1e9;
}

static void raceTests(const Track& t, int id)
{
	printf("\n-- AI laps and race: %s\n", t.info.name);
	std::ofstream csv(std::string("lap") + char('0' + id) + ".csv");
	csv << "t,s,lat,kmh,plan,thr,brk,steer,gear,rpm,latg,longg,tyreT,wear,brakeT\n";
	double worst;
	const double fast = soloLap(t, 1.0, 0, worst, 2, &csv);
	within("skill 1.00 flying lap (s)", fast, 60, 130);
	within("skill 1.00 stays within track limits (m)", worst, 0, t.halfWidth + 1.0);
	const double slow = soloLap(t, 0.88, 0, worst, 2, nullptr);
	within("skill 0.88 is slower by (s)", slow - fast, 3, 20);
	const double wet = soloLap(t, 0.95, 1, worst, 2, nullptr);
	within("full wet lap (s)", wet, fast + 5, 190);
	within("full wet stays off the barriers (m)", worst, 0, t.barrier() - 1);

	// 8-car race. No contact solver here (Chaos does that), so overlap time is a
	// measure of how well the drivers avoid each other by themselves.
	const int N = 8;
	std::vector<Vehicle> v(N); std::vector<Driver> d(N); std::vector<RaceEntry> e(N);
	std::vector<int> hint(N, -1); std::vector<TrackPoint> h(N); std::vector<int> gridPos(N);
	for (int i = 0; i < N; ++i)
	{
		Vec3 f, u; const Vec3 p = t.pointAt(t.length - 12 - 9.0 * i, i & 1 ? 2.8 : -2.8, &f, &u);
		v[i].placeAt(p, f, u);
		v[i].assists.stability = true;
		d[i].skill = 0.87 + 0.018 * i; // fastest at the back, to force overtaking
	}
	int resets = 0, overlap = 0, frames = 0;
	const int laps = 3;
	for (; frames < 60 * 600; ++frames)
	{
		for (int i = 0; i < N; ++i) { groundFromTrack(v[i], t, hint[i]); h[i] = t.sample(v[i].body.pos.x, v[i].body.pos.y, hint[i]); }
		bool done = true;
		for (int i = 0; i < N; ++i)
		{
			e[i].update(t, h[i], frames / 60.0, 1 / 60.0);
			if (e[i].lap >= laps) e[i].finished = true; else done = false;
		}
		if (done) break;
		for (int i = 0; i < N; ++i)
		{
			std::vector<Rival> r; v[i].slipstream = 0;
			for (int j = 0; j < N; ++j) if (j != i)
			{
				double gap = h[j].s - h[i].s;
				if (gap > t.length / 2) gap -= t.length;
				if (gap < -t.length / 2) gap += t.length;
				if (std::fabs(gap) > 80) continue;
				r.push_back({gap, h[j].lateral, v[j].speed});
				v[i].slipstream = std::max(v[i].slipstream, slipstreamFactor(gap, h[j].lateral - h[i].lateral, v[i].speed));
				if (j > i && std::fabs(gap) < 4.4 && std::fabs(h[j].lateral - h[i].lateral) < 1.9) ++overlap;
			}
			v[i].input = d[i].update(t, v[i], h[i], r, 1 / 60.0);
			if (d[i].wantsReset) { ++resets; if (std::getenv("TRACE")) printf("reset car %d t=%.1f s=%.0f lat=%.1f\n", i, frames / 60.0, h[i].s, h[i].lateral);
				Vec3 f, u; const Vec3 q = t.pointAt(h[i].s, 0, &f, &u); v[i].placeAt(q, f, u); }
			v[i].advance(1 / 60.0);
		}
	}
	int finished = 0, passes = 0;
	for (int i = 0; i < N; ++i)
	{
		finished += e[i].finished;
		for (int j = i + 1; j < N; ++j) passes += e[j].finishTime < e[i].finishTime;
	}
	within("8-car, 3-lap race: finishers", finished, N, N);
	within("cars needing recovery", resets, 0, 0);
	within("net overtakes by quicker cars behind", passes, 4, 28);
	within("car-pair overlap (s, whole race)", overlap / 60.0, 0, 10);
	within("race time (s)", frames / 60.0, 180, 500);
}

static void rulesTests(const Track& t)
{
	puts("\n-- race rules");
	RaceEntry e; TrackPoint p;
	double s = t.length - 30; double tm = 0;
	auto go = [&](double to, double lat = 0) { const double dir = to > s ? 1 : -1; int laps = 0; while ((to - s) * dir > 0) { s += dir; double w = std::fmod(s, t.length); if (w < 0) w += t.length; p.s = w; p.lateral = lat; tm += .02; laps += e.update(t, p, tm, .02); } return laps; };
	within("crossing the line from the grid is not a lap", go(t.length + 50), 0, 0);
	within("a full lap counts", go(2 * t.length + 50), 1, 1);
	within("lap time (s)", e.lastLap, t.length * .02 - .5, t.length * .02 + .5);
	go(2 * t.length - 50);
	within("reversing over the line and back earns nothing", go(2 * t.length + 60), 0, 0);
	go(2 * t.length + 200, 9.5);
	within("cutting invalidates the lap", e.lapValid, 0, 0);
}

static void streetTests(const Track& t)
{
	puts("\n-- street systems");
	double sp[2];
	for (int n = 0; n < 2; ++n)
	{
		Vehicle v = flatCar(); v.input.throttle = 1; v.input.nitro = n;
		for (int i = 0; i < 60 * 8; ++i) v.advance(1 / 60.0);
		sp[n] = v.speedKmh();
		if (n) within("nitrous tank empties", v.nitro, 0, 0);
	}
	within("nitrous gain after 8 s (km/h)", sp[1] - sp[0], 15, 60);
	{
		Garage stock, full; full.cash = 1000000; int bought = 0;
		for (int p = 0; p < Garage::PartCount; ++p) while (full.buy(p)) ++bought;
		within("upgrades available", bought, 15, 15);
		double tm[2]; int k = 0;
		for (Garage* g : {&stock, &full})
		{
			Vehicle v; g->apply(v, false); v.placeAt({0, 0, 0}, {1, 0, 0}, {0, 0, 1}); flatGround(v); v.input.throttle = 1; int i = 0;
			while (v.speedKmh() < 200) { v.advance(1 / 60.0); ++i; }
			tm[k++] = i / 60.0;
		}
		within("full upgrades: 0-200 gain (s)", tm[0] - tm[1], 1.0, 5.0);
	}
	{
		// Arcade drift: flick with the handbrake, hold throttle and steering.
		Vehicle v; Garage().apply(v, true); v.placeAt({0, 0, 0}, {1, 0, 0}, {0, 0, 1}); flatGround(v);
		v.body.vel = Vec3(28, 0, 0); for (auto& w : v.wheel) w.omega = 28 / v.p.wheelRadius; v.gear = 2; v.engineOmega = 700;
		v.assists.tractionControl = false; v.nitro = 0.2;
		StyleScore st; double held = 0, worst = 0;
		for (int i = 0; i < 60 * 5; ++i)
		{
			v.input = DriverInput(); v.input.steer = 0.7; v.input.throttle = i < 25 ? 0.2 : 0.9; v.input.handbrake = i < 25;
			v.advance(1 / 60.0); st.update(v, {}, 0, true, 1 / 60.0);
			const double a = std::fabs(v.driftAngle) * 180 / kPi; worst = std::max(worst, a); if (a > 10) held += 1 / 60.0;
		}
		st.bank();
		within("arcade drift: time held in a 5 s slide (s)", held, 3, 5);
		within("arcade drift: worst angle, no spin (deg)", worst, 15, 65);
		within("arcade drift: speed kept (km/h)", v.speedKmh(), 45, 130);
		within("arcade drift: points", st.total, 300, 20000);
		within("drifting refills nitrous", v.nitro, 0.3, 1);
	}
	// Pursuit: a quick player versus one that parks.
	for (int parked = 0; parked < 2; ++parked)
	{
		const int C = 3; Vehicle v[C + 1]; CopDriver cop[C]; Driver pl; pl.skill = 1.0; Pursuit pu; int hint[C + 1]; TrackPoint h[C + 1];
		for (int i = 0; i <= C; ++i) { Vec3 f, u; const Vec3 p = t.pointAt(i ? 150 - 14.0 * i : 170, i ? (i & 1 ? 2.5 : -2.5) : 0, &f, &u); v[i].placeAt(p, f, u); hint[i] = -1; v[i].assists.stability = true; }
		double closest = 1e9; int stuck = 0;
		for (int fr = 0; fr < 60 * 60 && (pu.state == Pursuit::State::Chasing || pu.state == Pursuit::State::Cooldown); ++fr)
		{
			for (int i = 0; i <= C; ++i) { groundFromTrack(v[i], t, hint[i]); h[i] = t.sample(v[i].body.pos.x, v[i].body.pos.y, hint[i]); }
			double nearest = 1e9; std::vector<Rival> none;
			for (int i = 1; i <= C; ++i)
			{
				double gap = h[0].s - h[i].s; if (gap > t.length / 2) gap -= t.length; if (gap < -t.length / 2) gap += t.length;
				nearest = std::min(nearest, (v[i].body.pos - v[0].body.pos).len());
				v[i].input = cop[i - 1].update(t, v[i], h[i], {gap, h[0].lateral, v[0].speed}, none, pu.heat, 1 / 60.0);
				stuck += std::fabs(h[i].lateral) > t.barrier();
			}
			closest = std::min(closest, nearest);
			v[0].input = pl.update(t, v[0], h[0], none, 1 / 60.0);
			if (parked && fr > 60 * 8) { v[0].input = DriverInput(); v[0].input.brake = 1; }
			for (auto& c : v) c.advance(1 / 60.0);
			pu.update(v[0].speed, nearest, 1 / 60.0);
		}
		if (parked) within("parked player gets busted (state)", int(pu.state), int(Pursuit::State::Busted), int(Pursuit::State::Busted));
		else within("quick player still free after 60 s (state)", int(pu.state), 0, 2);
		within("police get close (m)", closest, 0, 40);
		within("police leave the circuit (frames)", stuck, 0, 0);
	}
}

// Full events through the same Session class the game uses, collisions included.
// The "player" is steered by the AI so every mode can be played to its end.
static void sessionTests(int map)
{
	printf("\n-- full events: %s\n", Track::make(map).info.name);
	for (int m = 0; m < int(GameMode::Count); ++m)
	{
		EventSetup e; e.map = map; e.mode = GameMode(m); e.laps = 2;
		Session s; s.begin(e); Driver d; d.skill = 0.97; bool bad = false; double t = 0, wall = 0; int cops = 0;
		for (; t < 260 && s.state != Session::State::Finished; t += 1 / 60.0)
		{
			const CarSlot& p = s.player();
			DriverInput in = d.update(s.track, p.v, p.here, {}, 1 / 60.0);
			in.steer *= p.v.p.maxSteer / std::max(0.05, p.v.usefulSteerLimit());
			if (s.setup.mode == GameMode::Pursuit && s.clock > 70) { in = DriverInput(); in.brake = 1; }
			s.think(in, 1 / 60.0); s.moveAndCollide(1 / 60.0);
			if (d.wantsReset) s.recoverPlayer();
			int live = 0;
			for (const CarSlot& c : s.cars) { const Vec3& q = c.v.body.pos; if (!std::isfinite(q.x + q.y + q.z)) bad = true; if (c.active) wall = std::max(wall, std::fabs(c.here.lateral) - s.track.barrier()); live += c.police && c.active; }
			cops = std::max(cops, live);
		}
		char b[80]; const char* n = modeName(e.mode);
		snprintf(b, sizeof b, "%s: numerically sound", n); within(b, bad, 0, 0);
		snprintf(b, sizeof b, "%s: furthest through a wall (m)", n); within(b, wall, -20, 0.5);
		if (e.mode != GameMode::TimeTrial) { snprintf(b, sizeof b, "%s: reaches an ending (s)", n); within(b, t, 30, 259); }
		if (e.mode == GameMode::Circuit) { snprintf(b, sizeof b, "%s: finishing position", n); within(b, s.position, 1, 8); snprintf(b, sizeof b, "%s: prize money", n); within(b, s.reward, 300, 8000); }
		if (e.mode == GameMode::Pursuit) { snprintf(b, sizeof b, "%s: units on the road", n); within(b, cops, 2, 6); snprintf(b, sizeof b, "%s: stopping means busted", n); within(b, int(s.pursuit.state), 3, 3); }
		if (e.mode == GameMode::TimeTrial) { snprintf(b, sizeof b, "%s: laps counted", n); within(b, s.player().entry.lap, 1, 4); }
	}
}

/** A clean, quick driver must be able to win a chase, in reasonable time, on every map. */
static void chaseTests(int map)
{
	EventSetup e; e.map = map; e.mode = GameMode::Pursuit; Session s; s.begin(e);
	Driver d; d.skill = .95; double t = 0; const double dt = 1 / 60.0;
	for (; t < 300 && s.state != Session::State::Finished; t += dt)
	{
		const DriverInput in = s.state == Session::State::Running ? d.update(s.track, s.player().v, s.player().here, {}, dt) : DriverInput();
		s.think(in, dt); s.moveAndCollide(dt);
	}
	within("clean chase ends in escape (state)", int(s.pursuit.state), int(Pursuit::State::Escaped), int(Pursuit::State::Escaped));
	within("clean chase length (s)", t, 45, 270);
}

/** Every car's engine is audible, close in loudness to the others and never clips. */
static void voiceTests()
{
	for (int c = 0; c < kCarModels; ++c)
	{
		CarSynth s(48000); SynthTargets t; t.engine = carModel(c).engine; t.rpm = float(6500 * carModel(c).redline / 9100); t.load = 1;
		std::vector<float> b(48000); s.render(b.data(), 48000, 1, t);
		double rms = 0, pk = 0; for (size_t i = 9600; i < b.size(); ++i) { rms += b[i] * b[i]; pk = std::max(pk, double(std::fabs(b[i]))); }
		char n[80]; snprintf(n, sizeof n, "%s: engine loudness", carModel(c).name); within(n, std::sqrt(rms / 38400), .30, .48);
		snprintf(n, sizeof n, "%s: engine peak", carModel(c).name); within(n, pk, .4, .98);
	}
}

static void synthTests()
{
	puts("\n-- audio");
	CarSynth s(48000); std::vector<float> all; SynthTargets t; double cpu = 0;
	for (int b = 0; b < 48000 * 8 / 512; ++b)
	{
		const double u = b * 512 / 48000.0;
		t.rpm = float(u < 1 ? 1500 : 4000 + 5000 * std::fmod((u - 1) / 1.6, 1.0)); t.load = u < 1 ? 0.f : 1.f; t.speed = float(u * 9);
		t.squeal = u > 6.5 ? 0.7f : 0.f;
		float buf[512]; s.render(buf, 512, 1, t); all.insert(all.end(), buf, buf + 512);
	}
	(void)cpu;
	double pk = 0, rms = 0, dc = 0; int clip = 0;
	for (float f : all) { pk = std::max(pk, double(std::fabs(f))); rms += f * f; dc += f; clip += std::fabs(f) >= 0.999f; }
	within("peak level", pk, 0.3, 1.0);
	within("rms level", std::sqrt(rms / all.size()), 0.08, 0.5);
	within("dc offset", std::fabs(dc / all.size()), 0, 0.01);
	within("clipped samples (%)", 100.0 * clip / all.size(), 0, 0.1);
	std::ofstream w("engine.wav", std::ios::binary);
	auto u32 = [&](uint32_t v) { w.write(reinterpret_cast<char*>(&v), 4); }; auto u16 = [&](uint16_t v) { w.write(reinterpret_cast<char*>(&v), 2); };
	const uint32_t n = uint32_t(all.size() * 2);
	w << "RIFF"; u32(36 + n); w << "WAVEfmt "; u32(16); u16(1); u16(1); u32(48000); u32(96000); u16(2); u16(16); w << "data"; u32(n);
	for (float f : all) u16(uint16_t(int16_t(f * 32000)));
}

#include "mesh_tests.inl"
#include "hub_tests.inl"

// Usage: core_tests            everything
//        core_tests core       car, rules, street systems, audio
//        core_tests map N      one circuit
int main(int argc, char** argv)
{
	const bool all = argc < 2;
	if (all || !strcmp(argv[1], "hub")) hubTests();
	if (all || !strcmp(argv[1], "core"))
	{
		const Track t = Track::apexRidge();
		tyreTests(); carTests(); rulesTests(t); streetTests(t); synthTests(); voiceTests(); carMeshTests(); garageTests();
	}
	for (int i = 0; i < Track::kMapCount; ++i)
		if (all || (argc > 2 && !strcmp(argv[1], "map") && atoi(argv[2]) == i))
		{
			const Track k = Track::make(i);
			trackTests(k); raceTests(k, i); sessionTests(i); chaseTests(i); circuitMeshTests(k, i);
		}
	printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
	return failures ? 1 : 0;
}
