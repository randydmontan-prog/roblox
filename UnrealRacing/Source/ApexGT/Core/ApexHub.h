// Tidewater Row: the waterfront hub between events. Shops to dress in, a cafe, an arcade
// and a hoop, with the garage at one end. Original design; one walkable quay, sea at +Y.
// Everything a host needs is here: geometry, solid blocks, walking, camera, and the rules
// of each activity. Hosts read input, draw, and show the menus.
#pragma once
#include "ApexAvatar.h"
#include <algorithm>
#include <string>

namespace apex
{
/** Press when the lights go green, not before. */
struct ReactionGame
{
	enum State { Off, Staging, Go, Done };
	static constexpr int kFee = 25;
	int state = Off, prize = 0; double clock = 0, green = 0, time = 0; bool foul = false;

	bool start(int& cash, double random01) { if (state == Staging || state == Go || cash < kFee) return false; cash -= kFee; state = Staging; clock = 0; green = 2.0 + 2.2 * random01; prize = 0; foul = false; time = 0; return true; }
	/** Amber lamps lit so far, 0..3. */
	int ambers() const { return state == Staging ? std::max(0, std::min(3, int(clock / .55))) : state == Off ? 0 : 3; }
	static int payout(double seconds) { return seconds < .200 ? 250 : seconds < .260 ? 120 : seconds < .340 ? 60 : seconds < .450 ? 25 : 0; }
	void update(double dt) { if (state == Staging || state == Go) clock += dt; if (state == Staging && clock >= green) state = Go; if (state == Go && clock > green + 1.5) { state = Done; time = 1.5; } }
	void press(int& cash)
	{
		if (state == Staging) { state = Done; foul = true; }
		else if (state == Go) { state = Done; time = clock - green; prize = payout(time); cash += prize; }
	}
};

/** Five throws. The needle swings; release it inside the band. */
struct HoopGame
{
	enum State { Off, Aim, Fly, Done };
	static constexpr int kFee = 25, kShots = 5; static constexpr double kFlight = 1.05, kIdeal = .74;
	int state = Off, shot = 0, made = 0, prize = 0; double clock = 0, power = 0, miss = 0; bool scored = false;

	bool start(int& cash) { if (state == Aim || state == Fly || cash < kFee) return false; cash -= kFee; *this = HoopGame(); state = Aim; return true; }
	/** Half width of the band: smaller with every throw. */
	double band() const { return .085 - .011 * shot; }
	/** Needle, 0..1, quicker with every throw. */
	double needle() const { const double q = std::fmod(clock * (.62 + .10 * shot), 2.0); return q < 1 ? q : 2 - q; }
	void release() { if (state != Aim) return; power = needle(); miss = power - kIdeal; scored = std::fabs(miss) <= band(); state = Fly; clock = 0; }
	void update(double dt, int& cash)
	{
		if (state != Aim && state != Fly) return;
		clock += dt; if (state != Fly || clock < kFlight + .75) return;
		made += scored; ++shot; clock = 0;
		if (shot < kShots) { state = Aim; return; }
		state = Done; prize = made * 20 + (made == kShots ? 100 : 0); cash += prize;
	}
};

class Hub
{
public:
	enum Spot { Clothes, Studio, Cafe, Arcade, Court, GarageDoor, RaceBoard, SpotCount };
	struct Place { const char* name; const char* action; double x, y, reach; double sx, sy, yaw; }; // the last three: where the player stands to use it
	static const Place& place(int s)
	{
		static const Place p[] = {
			{"Threadline", "Browse clothes", -2.0, -2.6, 3.4, -2.0, -3.3, kPi / 2}, {"Clean Cut", "Change your look", 9.0, -2.9, 2.6, 9.0, -3.2, kPi / 2},
			{"Night Shift Coffee", "Order a drink", 16.5, -.9, 2.2, 16.5, -.6, -kPi / 2}, {"Replay Arcade", "Play the reaction lights", -15.0, -3.0, 2.8, -15.0, -4.45, -kPi / 2},
			{"Quay Court", "Shoot hoops", 17.6, 9.0, 2.0, 17.6, 9.0, 0}, {"Garage", "Work on your car", -22.0, 8.0, 3.0, -21.5, 8.0, kPi}, {"Race board", "Pick an event", 3.5, 12.6, 2.2, 3.5, 11.6, kPi / 2}};
		return p[s];
	}
	struct Block { double x0, y0, x1, y1, top; };
	struct Drink { const char* name; const char* note; int price, boost; };
	static constexpr int kDrinks = 3;
	static const Drink& drink(int i) { static const Drink d[] = {{"Iced coffee", "Next event pays 10% more", 15, 10}, {"Mango fizz", "Next event pays 15% more", 30, 15}, {"Double shot", "Next event pays 25% more", 60, 25}}; return d[i]; }
	static bool order(int i, Wardrobe& w, int& cash) { if (i < 0 || i >= kDrinks || cash < drink(i).price || w.boost >= drink(i).boost) return false; cash -= drink(i).price; w.boost = drink(i).boost; return true; }

	static constexpr double kX = 24, kSea = 17, kDeep = -8; // half length, quay edge, back wall
	static Vec3 carSpot() { return {-17.5, 8.0, 0}; }
	static constexpr double kCarYaw = .42;
	static Vec3 ring() { return {22.55, 9, 3.05}; }

	struct Light { Vec3 at; int colour; double power; };
	/** Lamps worth a real light: shop interiors first, then the quay. */
	static const std::vector<Light>& lights()
	{
		static const std::vector<Light> l = {{{-5.5, -3.8, 3.0}, 0xFFE8CC, 1}, {{1.5, -3.8, 3.0}, 0xFFE8CC, 1}, {{9, -3.6, 3.0}, 0xFFF0DE, 1}, {{16.5, -3.2, 2.9}, 0xFFC88C, .9}, {{-15, -3.6, 2.9}, 0xB07CFF, .9}, {{-18, 12, 4.2}, 0xFFC489, 1.1}, {{-4, 13, 4.2}, 0xFFC489, 1.1}, {{10, 13, 4.2}, 0xFFC489, 1.1}, {{19, 6, 5.0}, 0xFFE0BC, 1.3}};
		return l;
	}

	struct Person { Outfit look; double x, y, yaw; int act; };
	static constexpr int kKeepers = 4;
	/** People who stay put; the first four run the shops. */
	static const std::vector<Person>& people()
	{
		static const std::vector<Person> l = [] {
			std::vector<Person> p; auto add = [&](int seed, double x, double y, double yaw, int act) { p.push_back({Outfit::stranger(seed), x, y, yaw, act}); };
			add(3, 3.45, -5.4, 2.5, Motion::Serve); add(8, 10.9, -5.2, 2.3, Motion::Stand); add(12, 16.5, -3.35, kPi / 2, Motion::Serve); add(5, -11.4, -5.6, 2.2, Motion::Talk);
			add(21, -7.3, 6.2, .3, Motion::Talk); add(14, -6.0, 6.7, kPi + .4, Motion::Stand); add(17, 9.05, 14.35, -kPi / 2, Motion::Sit); add(27, 13.1, 3.6, .5, Motion::Drink); add(30, 20.6, 14.0, -2.2, Motion::Cheer);
			return p;
		}();
		return l;
	}
	/** Someone who stays put, as one mesh in their pose. */
	static Mesh standing(int i) { const Person& p = people()[size_t(i)]; Motion m; m.act = p.act; m.t = i * 2.3; return Avatar::figure(p.look, m); }
	static constexpr int kWalkers = 2;
	static Outfit walker(int i) { return Outfit::stranger(i ? 33 : 24); }

	static const std::vector<Block>& blocks()
	{
		static const std::vector<Block> b = [] {
			std::vector<Block> l = {
				{-kX - 1, kSea - .25, kX + 1, kSea + 1, 1.1}, {-kX - 1, -9, -kX, kSea, 9}, {kX, -9, kX + 1, kSea, 7}, {-kX, -9, kX, kDeep, 14},     // edges
				{-24, -8, -20.2, 0, 14}, {-9.9, -8, -8.9, 0, 14}, {4.9, -8, 5.9, 0, 14}, {12.0, -8, 13.0, 0, 14}, {20.2, -8, 24, 0, 14},           // walls between shops
				{-20.2, -.28, -17.6, 0, 14}, {-12.4, -.28, -9.9, 0, 14}, {-8.9, -.28, -6.2, 0, 14}, {2.2, -.28, 4.9, 0, 14}, {5.9, -.28, 7.4, 0, 14}, {10.6, -.28, 12.0, 0, 14}, // shop fronts beside the openings
				{13.0, -2.55, 20.2, -1.55, 1.1}, {13.0, -8, 20.2, -4.2, 2.4},                                                                         // cafe counter and back bar
				{2.6, -6.2, 4.4, -5.75, 1.05}, {-6.3, -6.55, -2.7, -5.75, 1.5}, {-1.6, -6.55, 2.0, -5.75, 1.5}, {-8.9, -7.95, 4.9, -7.45, 2.4}, {-8.9, -6.6, -8.3, -1.2, 2.2}, // clothing store
				{5.9, -8, 12.0, -6.75, 2.2}, {6.5, -5.4, 7.5, -4.3, 1.1}, {8.5, -5.4, 9.5, -4.3, 1.1},                                               // barber
				{-20.2, -8, -9.9, -6.6, 2.1}, {-15.55, -6.2, -14.45, -5.05, 1.9}, {-20.2, -6.6, -19.2, -1.6, 2.1},                                     // arcade
				{2.6, 13.0, 4.4, 13.4, 2.4}, {-19.95, 6.2, -15.05, 9.8, 1.3}, {kX - .6, 8.8, kX, 9.2, 5}};
			for (const Vec3& t : trees()) l.push_back({t.x - .75, t.y - .75, t.x + .75, t.y + .75, .5});
			for (const Vec3& t : lamps()) l.push_back({t.x - .12, t.y - .12, t.x + .12, t.y + .12, 4});
			for (const Vec3& t : benches()) l.push_back({t.x - .95, t.y - .1, t.x + .95, t.y + .55, .9});
			for (const Vec3& t : tables()) l.push_back({t.x - .42, t.y - .42, t.x + .42, t.y + .42, .8});
			for (const Person& p : people()) l.push_back({p.x - .24, p.y - .24, p.x + .24, p.y + .24, 1.7});
			return l;
		}();
		return b;
	}
	static const std::vector<Vec3>& trees() { static const std::vector<Vec3> l = {{-21.5, 14, 0}, {-11, 13.6, 0}, {-3.5, 14.2, 0}, {14.0, 14.2, 0}}; return l; }
	static const std::vector<Vec3>& lamps() { static const std::vector<Vec3> l = {{-16, 15.9, 0}, {-7, 15.9, 0}, {1, 15.9, 0}, {11.8, 15.9, 0}, {21, 15.9, 0}}; return l; }
	static const std::vector<Vec3>& benches() { static const std::vector<Vec3> l = {{-14, 14.4, 0}, {-.8, 14.4, 0}, {8.6, 14.4, 0}}; return l; }
	static const std::vector<Vec3>& tables() { static const std::vector<Vec3> l = {{14.2, 2.2, 0}, {17.6, 2.4, 0}, {20.6, 2.0, 0}}; return l; }

	// ---- The visit ----------------------------------------------------------------------
	double x = -13.5, y = 4.5, yaw = .6, speed = 0, phase = 0, clock = 0, camYaw = .5, camPitch = -.12, camDistance = 3.6, sinceLook = 9;
	int act = Motion::Stand, busy = -1; double actClock = 0; // busy: the spot in use, or -1
	ReactionGame lights3; HoopGame hoop;
	Rng dice{20261};
	double walk[kWalkers] = {0, 21};
	double camAt = 3.6;

	static bool blocked(double px, double py, double r) { for (const Block& b : blocks()) { const double dx = px - clampd(px, b.x0, b.x1), dy = py - clampd(py, b.y0, b.y1); if (dx * dx + dy * dy < r * r) return true; } return false; }
	/** Pushes a circle out of everything solid. */
	static void settle(double& px, double& py, double r)
	{
		for (int pass = 0; pass < 4; ++pass) for (const Block& b : blocks())
		{
			const double qx = clampd(px, b.x0, b.x1), qy = clampd(py, b.y0, b.y1), dx = px - qx, dy = py - qy, d = std::sqrt(dx * dx + dy * dy);
			if (d >= r) continue;
			if (d > 1e-9) { px = qx + dx / d * r; py = qy + dy / d * r; continue; }
			const double e[] = {px - b.x0, b.x1 - px, py - b.y0, b.y1 - py}; const int k = int(std::min_element(e, e + 4) - e);
			if (k == 0) px = b.x0 - r; else if (k == 1) px = b.x1 + r; else if (k == 2) py = b.y0 - r; else py = b.y1 + r;
		}
	}
	/** Spot in reach, or -1. */
	int nearest() const { int best = -1; double d = 1e9; for (int i = 0; i < SpotCount; ++i) { const Place& p = place(i); const double q = std::hypot(p.x - x, p.y - y) / p.reach; if (q < 1 && q < d) { d = q; best = i; } } return best; }
	void use(int s)
	{
		if (s < 0 || s >= SpotCount) return;
		const Place& p = place(s); busy = s; x = p.sx; y = p.sy; yaw = p.yaw; speed = 0; act = s == Court ? Motion::Shoot : s == Clothes || s == Studio ? Motion::Present : Motion::Stand; actClock = 0;
		lights3 = ReactionGame(); hoop = HoopGame(); lookYaw = 0; lookUp = 0; zoom = 1;
	}
	void leave() { busy = -1; act = Motion::Stand; camYaw = yaw; sinceLook = 0; }
	void emote(int a) { if (busy < 0) { act = a; actClock = 0; } }

	double lookYaw = 0, lookUp = 0, zoom = 1; // orbit while trying things on
	void look(double dYaw, double dPitch) { if (busy >= 0) { lookYaw += dYaw; lookUp = clampd(lookUp + dPitch, -.35, .5); } else { camYaw = std::remainder(camYaw + dYaw, 2 * kPi); camPitch = clampd(camPitch + dPitch, -.75, .35); sinceLook = 0; } }

	/** Move by a stick: `ahead` away from the camera, `right` across it, each -1..1. */
	void update(double dt, double ahead, double right, bool run, int& cash)
	{
		clock += dt; actClock += dt; sinceLook += dt;
		lights3.update(dt); hoop.update(dt, cash);
		if (busy >= 0) { ahead = right = 0; }
		const double push = std::min(1.0, std::hypot(ahead, right)), want = push * (run ? 4.4 : 1.65);
		speed += (want - speed) * (1 - std::exp(-dt * (want > speed ? 6 : 10)));
		if (push > .05)
		{
			act = Motion::Stand;
			const double to = camYaw + std::atan2(right, ahead), turn = std::remainder(to - yaw, 2 * kPi);
			yaw = std::remainder(yaw + turn * (1 - std::exp(-dt * 9)), 2 * kPi);
			// The camera drifts round behind the walker unless the player is steering it.
			if (sinceLook > 1.2) camYaw = std::remainder(camYaw + std::remainder(yaw - camYaw, 2 * kPi) * std::min(1.0, dt * .9) * std::max(0.0, std::cos(turn * .5)), 2 * kPi);
		}
		if (speed < .02) speed = 0;
		const double ox = x, oy = y, step = speed * dt; const int n = 1 + int(step / .1);
		for (int i = 0; i < n; ++i) { x += std::cos(yaw) * step / n; y += std::sin(yaw) * step / n; settle(x, y, .27); }
		const double moved = std::hypot(x - ox, y - oy); if (dt > 0 && moved < step * .5) speed = std::min(speed, std::max(.0, moved / dt * 1.6));
		phase += moved * Avatar::stepRate(speed); // steps match the ground covered
		for (int i = 0; i < kWalkers; ++i) { const Vec3 w = walkerAt(i); if (std::hypot(w.x - x, w.y - y) > 1.1) walk[i] += dt * 1.25; }
	}
	Motion motion() const { Motion g; g.phase = phase; g.speed = speed; g.t = clock; g.act = act; if (act == Motion::Shoot) g.power = hoop.state == HoopGame::Fly ? saturate(hoop.clock / .16) : 0; return g; }

	/** Strollers follow a loop along the quay. z holds the heading. */
	Vec3 walkerAt(int i) const
	{
		static const std::vector<Vec3> loop = {{-13, 10.8, 0}, {-3, 11.4, 0}, {1.6, 8.6, 0}, {9, 8.4, 0}, {12, 5.8, 0}, {8, 2.6, 0}, {-4, 2.2, 0}, {-12, 2.6, 0}, {-13.6, 6, 0}};
		double total = 0; const size_t n = loop.size(); for (size_t k = 0; k < n; ++k) total += (loop[(k + 1) % n] - loop[k]).len();
		auto at = [&](double s) { s = std::fmod(s, total); for (size_t k = 0;; k = (k + 1) % n) { const Vec3 d = loop[(k + 1) % n] - loop[k]; if (s <= d.len()) return loop[k] + d * (s / d.len()); s -= d.len(); } };
		const Vec3 a = at(walk[i]), b = at(walk[i] + .9); return {a.x, a.y, std::atan2(b.y - a.y, b.x - a.x)};
	}
	Motion walkerMotion(int i) const { Motion g; g.speed = 1.25; g.phase = walk[i] * Avatar::stepRate(g.speed); g.t = clock + 7 * i; return g; }

	struct View { Vec3 at, target; double fov; };
	/** Where the camera belongs now. Pulls in rather than looking through a wall. */
	View view(double dt)
	{
		const double head = 1.42; Vec3 eye, target; double fov = 52;
		if (busy == Court) { target = {21.2, 9, 2.15}; eye = {x - 3.0, y + 1.75, 2.05}; return {eye, target, 50}; }
		if (busy == Arcade) return {{x + 1.25, y + 2.3, 1.85}, {x - .15, y - .9, 1.25}, 48};
		if (busy == Cafe) return {{x + 1.7, y + 2.7, 1.75}, {x - .1, y - 1.2, 1.25}, 50};
		if (busy == RaceBoard) return {{x - 1.2, y - 2.6, 1.8}, {x + .1, y + 1.2, 1.5}, 50};
		if (busy >= 0)
		{
			const double a = yaw + lookYaw + .28, d = 2.95 * zoom, h = busy == Studio ? 1.38 : .98, q = busy == Studio ? 1.45 * std::max(.6, zoom) : d;
			target = {x, y, h}; eye = target + Vec3(std::cos(a) * std::cos(lookUp), std::sin(a) * std::cos(lookUp), std::sin(lookUp) + .10) * q; eye.z = std::max(.25, eye.z); return {eye, target, 40};
		}
		target = {x, y, head}; const Vec3 back(-std::cos(camYaw) * std::cos(camPitch), -std::sin(camYaw) * std::cos(camPitch), -std::sin(camPitch));
		double free = camDistance;
		for (double s = .12; s < camDistance; s += .06)
		{
			const Vec3 q = target + back * s; bool hit = q.z < .15 || std::fabs(q.x) > kX - .15 || q.y < kDeep + .15 || (q.y < 0 && q.z > 3.0);
			for (const Block& b : blocks()) if (b.top > q.z && q.x > b.x0 - .18 && q.x < b.x1 + .18 && q.y > b.y0 - .18 && q.y < b.y1 + .18 && b.x1 - b.x0 + b.y1 - b.y0 > .9) { hit = true; break; }
			if (hit) { free = s - .06; break; }
		}
		camAt = free < camAt ? free : camAt + (free - camAt) * (1 - std::exp(-dt * 3));
		return {target + back * std::max(.10, camAt), target + Vec3(0, 0, .10), fov};
	}
	/** Ball for the hoop game: in the hands, in the air, or dropping through the net. */
	Vec3 ball() const
	{
		if (hoop.state == HoopGame::Off || hoop.state == HoopGame::Done) return {18.9, 7.4, .12};
		if (hoop.state == HoopGame::Aim) return {x + .34, y, 1.30};
		const Vec3 from(x + .22, y, 2.15); const double q = hoop.scored ? 0 : hoop.miss; const Vec3 to = ring() + Vec3(hoop.scored ? 0 : clampd(q * 2.6, -.9, .30) + (q > 0 ? .12 : -.18), hoop.scored ? 0 : .10, .06);
		const double t = std::max(0.0, hoop.clock - .10) / (HoopGame::kFlight - .10);
		if (t <= 1) { Vec3 p = from + (to - from) * t; p.z += 4 * 1.25 * t * (1 - t); return p; }
		const double u = hoop.clock - HoopGame::kFlight, back = hoop.scored ? 0 : -1.6; const double fall = to.z - (hoop.scored ? 2.2 : -.4) * u - 4.9 * u * u;
		return {to.x + back * u, to.y + (hoop.scored ? 0 : .7 * u), std::max(.12, fall)};
	}

	// ---- Geometry -----------------------------------------------------------------------
	/** Neon lettering from single strokes. `n` is the way the sign faces. */
	static void sign(Mesh& m, Mat k, const char* text, const Vec3& centre, const Vec3& n, double tall, double thick)
	{
		// Each letter: strokes separated by spaces, points as column (0-4) and row (0-6).
		static const std::map<char, const char*> font = {{'A', "002640 1232"}, {'B', "00063645443303 334231200"}, {'C', "4536160501103041"}, {'D', "00062644422000"}, {'E', "46060040 0333"}, {'F', "460600 0333"}, {'G', "453616050110304133 23"},
			{'H', "0006 4046 0343"}, {'I', "2026"}, {'K', "0006 460340"}, {'L', "060040"}, {'M', "0006234640"}, {'N', "00064046"}, {'O', "1030414536160501 0110"}, {'P', "00063645443303"}, {'Q', "1030414536160501 0110 2240"}, {'R', "00063645443303 2340"}, {'S', "4536160504134241301001"}, {'T', "0646 2620"}, {'U', "060110304146"}, {'V', "062046"}, {'Y', "062346 2320"}, {'&', "40051626251201104"}};
		const Vec3 right = n.cross(Vec3(0, 0, 1)).norm(); const double w = tall * .58, step = tall * .82; const int count = int(std::string(text).size());
		for (int i = 0; i < count; ++i)
		{
			const auto it = font.find(text[i]); if (it == font.end()) continue;
			const Vec3 o = centre + right * ((i - .5 * (count - 1)) * step - w * .5) - Vec3(0, 0, tall * .5);
			std::vector<Vec3> line; const char* s = it->second;
			auto flush = [&] { if (line.size() > 1) { Avatar::cord(m, k, line, thick, 6); } line.clear(); };
			for (; *s; ++s) { if (*s == ' ' || !s[1] || s[1] == ' ') { flush(); if (*s != ' ' && !s[1]) break; continue; } line.push_back(o + right * ((*s - '0') * .25 * w) + Vec3(0, 0, (s[1] - '0') / 6.0 * tall)); ++s; }
			flush();
		}
	}

	static Mesh place()
	{
		Mesh m; const Vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1); Rng g(4242);
		auto face = [&](Mat k, const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, const Vec3& n) { if ((b - a).cross(c - a).dot(n) > 0) m.quad(k, a, b, c, d); else m.quad(k, a, d, c, b); };
		auto slab = [&](Mat k, double x0, double y0, double x1, double y1, double z) { face(k, {x0, y0, z}, {x1, y0, z}, {x1, y1, z}, {x0, y1, z}, Z); };
		auto solid = [&](Mat k, double x0, double y0, double z0, double x1, double y1, double z1) { m.box(k, {(x0 + x1) * .5, (y0 + y1) * .5, (z0 + z1) * .5}, {(x1 - x0) * .5, (y1 - y0) * .5, (z1 - z0) * .5}); };
		auto beam = [&](Mat k, const Vec3& a, const Vec3& b, double w, double h, Vec3 up) { const Vec3 ax = (b - a).norm(); up = (up - ax * up.dot(ax)).norm(); m.box(k, (a + b) * .5, ax, up.cross(ax), up, {(b - a).len() * .5, w, h}); };

		// Quay: paving, a tram-stop edge of darker stone, court, sea wall and the bay.
		slab(Mat::Paving, -kX, 0, 14.6, kSea - .9, 0); slab(Mat::Paving, 14.6, 0, kX, 3.4, 0); slab(Mat::Paving, 14.6, 14.6, kX, kSea - .9, 0);
		slab(Mat::BikeLane, 14.6, 3.4, kX, 14.6, 0); slab(Mat::Stone, -kX, kSea - .9, kX, kSea, .0);
		for (double y0 : {3.4, 14.5}) slab(Mat::WhiteLine, 14.6, y0, kX, y0 + .08, .004);
		slab(Mat::WhiteLine, 14.6, 3.4, 14.68, 14.58, .004); slab(Mat::WhiteLine, 17.95, 6.6, 18.03, 11.4, .004); for (double y0 : {6.6, 11.32}) slab(Mat::WhiteLine, 18.0, y0, kX, y0 + .08, .004);
		for (int i = 0; i < 40; ++i) { const double a0 = kPi * (.5 + i / 40.0), a1 = kPi * (.5 + (i + 1) / 40.0); const Vec3 c(18.0, 9, .005); face(Mat::WhiteLine, c + Vec3(std::cos(a0), std::sin(a0), 0) * 1.80, c + Vec3(std::cos(a1), std::sin(a1), 0) * 1.80, c + Vec3(std::cos(a1), std::sin(a1), 0) * 1.88, c + Vec3(std::cos(a0), std::sin(a0), 0) * 1.88, Z); }
		face(Mat::Stone, {-40, kSea, 0}, {40, kSea, 0}, {40, kSea, -3}, {-40, kSea, -3}, Y);
		slab(Mat::Water, -700, kSea, 700, 900, -1.5);
		for (int i = 0; i < 25; ++i) { const double px = -kX + 2.0 * i; CityKit::post(m, Mat::Interior, {px, kSea - .18, 0}, .035, .03, 1.04, 8); }
		for (double z : {.35, .68, 1.04}) beam(z > 1 ? Mat::Wood : Mat::Steel, {-kX, kSea - .18, z}, {kX, kSea - .18, z}, z > 1 ? .045 : .012, z > 1 ? .025 : .012, Z);
		for (int i = 0; i < 9; ++i) CityKit::post(m, Mat::Bark, {-21.0 + 5.2 * i, kSea + .9, -3}, .17, .16, 2.7 + .4 * (i % 3), 12);
		// Far shore: low headlands and the lights of the bay.
		for (int i = 0; i < 46; ++i) { const double px = -520 + 23.0 * i + g.range(-7, 7), h = g.range(6, 30) * (i % 9 == 4 ? 1.9 : 1), w = g.range(6, 13), py = 640 + g.range(-25, 25); solid(Mat::Hill, px - w, py - 6, -2, px + w, py + 6, h); for (int k = 0; k < 7; ++k) { const double lx = px + g.range(-w * .8, w * .8), lz = g.range(2, h * .92); solid(Mat::LitWindow, lx - .5, py - 6.1, lz, lx + .5, py - 6.0, lz + 1.1); } }

		// The row: party walls, shop shells, fronts, then two storeys of flats above.
		const double over = 3.35; const double bay[4][2] = {{-20.2, -9.9}, {-8.9, 4.9}, {5.9, 12.0}, {13.0, 20.2}}, gap[4][2] = {{-17.6, -12.4}, {-6.2, 2.2}, {7.4, 10.6}, {13.0, 20.2}};
		const double wall[5][2] = {{-24, -20.2}, {-9.9, -8.9}, {4.9, 5.9}, {12.0, 13.0}, {20.2, 24}}; const Mat front[4] = {Mat::Interior, Mat::PastelCream, Mat::PastelMint, Mat::Brick}, inside[4] = {Mat::Interior, Mat::Building, Mat::PastelMint, Mat::Brick}, floor[4] = {Mat::Asphalt, Mat::Wood, Mat::Stone, Mat::Stone};
		for (const auto& w : wall) solid(Mat::Brick, w[0], kDeep, 0, w[1], 0, over + .9);
		for (int s = 0; s < 4; ++s)
		{
			const double a = bay[s][0], b = bay[s][1], c = gap[s][0], d = gap[s][1], in = -.28;
			slab(floor[s], a, kDeep, b, 0, .002);
			face(inside[s], {a, kDeep, 0}, {b, kDeep, 0}, {b, kDeep, over}, {a, kDeep, over}, Y); face(inside[s], {a + .002, kDeep, 0}, {a + .002, in, 0}, {a + .002, in, over}, {a + .002, kDeep, over}, X); face(inside[s], {b - .002, kDeep, 0}, {b - .002, in, 0}, {b - .002, in, over}, {b - .002, kDeep, over}, X * -1);
			face(s == 0 ? Mat::Interior : Mat::Building, {a, kDeep, over}, {b, kDeep, over}, {b, 0, over}, {a, 0, over}, Z * -1);
			for (int e = 0; e < 2; ++e) // window each side of the opening, on a tiled plinth
			{
				const double u0 = e ? d : a, u1 = e ? b : c; if (u1 - u0 < .3) continue;
				solid(front[s], u0, in, 0, u1, 0, .42); solid(Mat::Steel, u0, in + .02, .42, u1, -.02, .46); solid(front[s], u0, in, over - .35, u1, 0, over);
				for (double x0 : {u0, u1 - .09}) solid(front[s], x0, in, .42, x0 + .09, 0, over - .35);
				face(Mat::Glass, {u0 + .09, -.14, .46}, {u1 - .09, -.14, .46}, {u1 - .09, -.14, over - .35}, {u0 + .09, -.14, over - .35}, Y);
			}
			solid(front[s], a, in, over, b, .10, over + .9); solid(Mat::Stone, a - .1, in, over + .9, b + .1, .22, over + 1.0);
			solid(Mat::Steel, c, in, .0, d, 0, .012);
			// Ceiling light strips and a warm wash over the sign.
			for (int k = 0; k < (s == 1 ? 3 : 2); ++k) { const double px = lerpd(a, b, (k + .5) / (s == 1 ? 3 : 2)); solid(s == 0 ? (k ? Mat::NeonPink : Mat::NeonCyan) : Mat::LampGlow, px - .05, kDeep + .8, over - .05, px + .05, -1.0, over - .02); solid(Mat::Interior, px - .09, kDeep + .7, over - .02, px + .09, -.9, over); }
		}
		{
			// Lettering stands off a dark fascia panel, so it reads by day as well.
			struct Name { const char* text; double x, half; Mat glow; }; const Name names[] = {{"REPLAY", -15.05, 2.1, Mat::NeonCyan}, {"THREADLINE", -2, 3.0, Mat::LampGlow}, {"CLEAN CUT", 8.95, 2.45, Mat::NeonPink}, {"NIGHT SHIFT", 16.6, 2.95, Mat::LampGlow}};
			for (const Name& q : names) { solid(Mat::Interior, q.x - q.half, .10, over + .06, q.x + q.half, .15, over + .84); for (double z : {over + .06, over + .82}) solid(Mat::Steel, q.x - q.half, .10, z, q.x + q.half, .17, z + .02); sign(m, q.glow, q.text, {q.x, .20, over + .45}, Y, .50, .030); }
		}
		for (int storey = 0; storey < 2; ++storey) for (int s = 0; s < 4; ++s)
		{
			static const double cut[5] = {-24, -9.4, 5.4, 12.5, 24}; static const Mat skin[4] = {Mat::Brick, Mat::PastelCream, Mat::PastelPink, Mat::Stone};
			const double a = cut[s], b = cut[s + 1], z0 = over + .9 + storey * 3.55, z1 = z0 + 3.55, mid = (a + b) * .5, h = (b - a) * .5; const WallFrame f({mid, 0, 0}, Y); const int n = std::max(2, int((b - a) / 2.5)); const double w = 2 * h / n;
			for (int k = 0; k < n; ++k)
			{
				const double u0 = -h + k * w, u1 = u0 + w, p = w * .5 - .58, lo = z0 + 1.05, hi = z0 + 2.95;
				CityKit::wall(m, skin[s], f, u0, u0 + p, z0, z1); CityKit::wall(m, skin[s], f, u1 - p, u1, z0, z1); CityKit::wall(m, skin[s], f, u0 + p, u1 - p, z0, lo); CityKit::wall(m, skin[s], f, u0 + p, u1 - p, hi, z1);
				CityKit::window(m, skin[s], s & 1 ? Mat::Building : Mat::Interior, f, u0 + p, u1 - p, lo, hi, .22, g);
				if (s == 1 && storey == 0 && k % 2 == 0) { CityKit::block(m, Mat::Stone, f, u0 + p - .25, u1 - p + .25, lo - .18, lo - .10, 0, .72); for (double q = u0 + p - .2; q < u1 - p + .22; q += .15) CityKit::block(m, Mat::Interior, f, q, q + .02, lo - .10, lo + .75, .68, .70); CityKit::block(m, Mat::Interior, f, u0 + p - .24, u1 - p + .24, lo + .75, lo + .79, .66, .72); }
			}
			if (storey) { CityKit::block(m, Mat::Stone, f, -h, h, z1, z1 + .16, -.1, .26); solid(skin[s], a, -.3, z1 + .16, b, 0, z1 + .75); solid(Mat::Stone, a, -.36, z1 + .75, b, .06, z1 + .84); }
		}
				// Awnings over the two fronts that sell to the street.
		for (int s : {1, 3}) for (int k = 0; k < 22; ++k)
		{
			const double a = lerpd(gap[s][0] - .2, gap[s][1] + .2, k / 22.0), b = lerpd(gap[s][0] - .2, gap[s][1] + .2, (k + 1) / 22.0); const Mat c = k & 1 ? Mat::Building : s == 1 ? Mat::Seat : Mat::KerbRed; const double z = over - .02;
			for (int up = 0; up < 2; ++up) { const double e = up ? .012 : 0; face(c, {a, .10, z + e}, {b, .10, z + e}, {b, 1.35, z - .52 + e}, {a, 1.35, z - .52 + e}, up ? Vec3(0, .4, 1) : Vec3(0, -.4, -1)); face(c, {a, 1.35 + e, z - .52 + e}, {b, 1.35 + e, z - .52 + e}, {b, 1.35 + e, z - .72}, {a, 1.35 + e, z - .72}, up ? Y : Y * -1); }
		}

		// ---- Threadline: rails, shelves of shoes and hats, a counter, two figures in the window.
		const Mat cloth[] = {Mat::KerbRed, Mat::BoardBlue, Mat::PastelMint, Mat::Seat, Mat::PastelPink, Mat::Building, Mat::Interior, Mat::BoardYellow};
		auto rail = [&](double x0, double x1, double py)
		{
			for (double px : {x0, x1}) { CityKit::post(m, Mat::Steel, {px, py, 0}, .018, .018, 1.50, 10); solid(Mat::Steel, px - .02, py - .28, 0, px + .02, py + .28, .025); }
			beam(Mat::Steel, {x0, py, 1.50}, {x1, py, 1.50}, .014, .014, Z);
			for (int i = 0; i < int((x1 - x0) / .105); ++i)
			{
				const double px = x0 + .10 + .105 * i, len = g.range(.60, .86), wide = g.range(.20, .235), tilt = g.range(-.018, .018); const Mat k = cloth[int(g.next01() * 8) & 7];
				Avatar::cord(m, Mat::Rim, {{px, py, 1.44}, {px, py + .012, 1.525}, {px, py - .012, 1.53}}, .003, 5);
				Avatar::shell(m, k, 14, 18, [&](double u, double a) { const double w = wide * (u < .12 ? lerpd(.22, 1, u / .12) : 1 - .10 * std::sin(u * 3)), e = u < .01 || u > .99 ? .1 : 1; return Vec3(px + tilt * u + (.021 + .006 * std::sin(a * 3 + u * 8)) * std::cos(a) * e, py + w * std::sin(a) * e, 1.45 - len * u + (u < .15 ? -.05 * std::fabs(std::sin(a)) : 0)); });
			}
		};
		rail(-6.2, -2.8, -6.15); rail(-1.5, 1.9, -6.15);
		for (double z : {.45, .95, 1.45, 1.95}) solid(Mat::Wood, -8.9, -7.95, z - .03, 4.9, -7.55, z);
		for (int i = 0; i < 8; ++i) solid(Mat::Interior, -8.88 + 1.955 * i, -7.95, 0, -8.84 + 1.955 * i, -7.55, 2.3);
		{
			const Quat out = Quat::axisAngle(Z, kPi / 2); int n = 0; std::map<std::pair<int, int>, Mesh> stock;
			for (int row = 0; row < 4; ++row) for (int i = 0; i < 24; ++i)
			{
				const double px = -8.55 + .565 * i; if (std::fabs(std::remainder(px + 8.86, 1.955)) < .17) continue;
				const bool hats = row >= 2; const int kind = hats ? 1 + (i / 3 + row) % 5 : (i / 3 + row * 2) % 7, tint = n++ % 8; const Mat main = cloth[(tint * 3 + row) % 8]; if (stock.find({row >= 2, kind}) == stock.end()) stock[{row >= 2, kind}] = Avatar::goods(hats ? Outfit::Hat : Outfit::Shoes, kind, 0);
				if (hats && i % 3 == 1) continue; // breathing space between the hats
				Avatar::append(m, stock[{row >= 2, kind}], {Vec3(px, hats ? -7.74 : -7.78, .45 + .5 * row + (hats ? (kind == 5 ? -.012 : kind == 3 ? -.0 : .0) : 0)), out}, [main](Mat k) { return k == Mat::Hat || k == Mat::Shoe ? main : k == Mat::Sole || k == Mat::TopTrim || k == Mat::Skin ? Mat::Building : k; });
			}
		}
		for (double z : {.6, 1.2, 1.8}) solid(Mat::Wood, -8.9, -6.6, z - .025, -8.45, -1.2, z);
		for (double z : {.6, 1.2, 1.8}) for (int i = 0; i < 11; ++i) for (int k = 0; k < 3 + i % 3; ++k) solid(cloth[(i * 3 + int(z * 5)) % 8], -8.82, -6.45 + .48 * i, z + .035 * k, -8.50, -6.10 + .48 * i, z + .035 * k + .032); // folded stacks
		solid(Mat::Wood, 2.6, -6.2, 0, 4.4, -5.75, 1.0); solid(Mat::Stone, 2.55, -6.25, 1.0, 4.45, -5.70, 1.04); solid(Mat::Interior, 3.7, -6.08, 1.04, 4.0, -5.9, 1.06); m.box(Mat::Interior, {3.85, -6.02, 1.24}, X, Vec3(0, .97, .24), Vec3(0, -.24, .97), {.17, .012, .11});
		solid(Mat::Interior, 4.80, -4.6, .15, 4.86, -3.2, 2.25); face(Mat::Rim, {4.79, -4.53, .22}, {4.79, -3.27, .22}, {4.79, -3.27, 2.18}, {4.79, -4.53, 2.18}, X * -1); // mirror
		slab(Mat::Seat, -3.6, -4.6, -.4, -2.0, .012); slab(Mat::PastelCream, -3.45, -4.45, -.55, -2.15, .016); // rug where you try things on
		for (int k = 0; k < 2; ++k) // window figures
		{
			Outfit f; f.pick[Outfit::Build] = k ? 3 : 1; f.pick[Outfit::Hair] = 0; f.pick[Outfit::Top] = k ? Outfit::Varsity : Outfit::Moto; f.pick[Outfit::Bottoms] = k ? Outfit::Skirt : Outfit::Cargo; f.pick[Outfit::Shoes] = k ? Outfit::HighTops : Outfit::Boots; f.pick[Outfit::Hat] = k ? Outfit::Beanie : Outfit::Fedora;
			Motion pose; pose.act = Motion::Present; const Mat main = k ? Mat::KerbRed : Mat::Interior;
			for (int copy = 0; copy < 1; ++copy) { const double px = k ? 3.4 : -7.5; solid(Mat::Building, px - .45, -1.25, 0, px + .45, -.45, .16); Avatar::append(m, Avatar::figure(f, pose), {Vec3(px, -.85, .16), Quat::axisAngle(Z, kPi / 2 + (k ? .3 : -.3))}, [main, k](Mat q) { return q == Mat::Skin || q == Mat::Lip || q == Mat::Hair || q == Mat::Bark ? Mat::Building : q == Mat::Top || q == Mat::Hat ? main : q == Mat::TopTrim || q == Mat::Sole ? Mat::PastelCream : q == Mat::Bottoms ? (k ? Mat::Seat : Mat::PastelMint) : q == Mat::Shoe ? Mat::Interior : q; }); }
		}
		sign(m, Mat::NeonPink, "HATS & SHOES", {-2, kDeep + .10, 2.75}, Y, .36, .026);

		// ---- Clean Cut: chairs at a mirrored bench, a pole outside.
		solid(Mat::Wood, 5.95, -7.95, .80, 11.95, -7.35, .86);
		for (int k = 0; k < 6; ++k) solid(Mat::Building, 6.0 + .99 * k, -7.93, .10, 6.93 + .99 * k, -7.40, .78);
		for (double px : {7.0, 9.0, 11.0}) { solid(Mat::Interior, px - .62, kDeep + .01, 1.02, px + .62, kDeep + .06, 2.42); face(Mat::Rim, {px - .57, kDeep + .07, 1.07}, {px + .57, kDeep + .07, 1.07}, {px + .57, kDeep + .07, 2.37}, {px - .57, kDeep + .07, 2.37}, Y); solid(Mat::LampGlow, px - .60, kDeep + .06, 2.45, px + .60, kDeep + .11, 2.50); for (int k = 0; k < 6; ++k) CityKit::post(m, cloth[(k * 3 + int(px)) % 8], {px - .4 + .15 * k, -7.72 + .04 * (k % 2), .86}, .032, .028, .14 + .03 * (k % 3), 12); }
		for (double px : {7.0, 9.0})
		{
			CityKit::tube(m, Mat::Rim, {{px, -4.85, 0}, {px, -4.85, .03}, {px, -4.85, .06}, {px, -4.85, .12}, {px, -4.85, .46}}, {.33, .33, .12, .055, .055}, 28);
			Avatar::shell(m, Mat::KerbRed, 14, 24, [&](double u, double a) { const double t = u * kPi, q = std::pow(std::sin(t), .4); return Vec3(px + std::cos(a) * .29 * q, -4.85 + std::sin(a) * .29 * q, .53 - .075 * std::cos(t)); });
			Avatar::shell(m, Mat::KerbRed, 14, 24, [&](double u, double a) { const double t = u * kPi, q = std::pow(std::sin(t), .4); return Vec3(px + std::cos(a) * .27 * q, -4.55 - .07 * std::cos(t) + .10 * std::sin(a) * q, .95 + std::sin(a) * .36 * q); });
			for (int k = -1; k <= 1; k += 2) { solid(Mat::Interior, px + .33 * k - .035, -5.05, .74, px + .33 * k + .035, -4.60, .79); CityKit::post(m, Mat::Rim, {px + .33 * k, -4.65, .50}, .014, .014, .25, 8); }
		}
		for (int i = 0; i < 24; ++i) for (int k = 0; k < 3; ++k) { const double a = 2 * kPi * k / 3; const Mat c[] = {Mat::KerbRed, Mat::Building, Mat::BoardBlue}; for (int q = 0; q < 6; ++q) { const double a0 = a + q * kPi / 9 + i * .26, a1 = a0 + kPi / 9, z0 = 1.6 + .035 * i, z1 = z0 + .035; auto on = [&](double w, double z) { return Vec3(5.4 + std::cos(w) * .085, .24 + std::sin(w) * .085, z); }; face(c[k], on(a0, z0), on(a1, z0), on(a1 + .26, z1), on(a0 + .26, z1), Vec3(std::cos(a0), std::sin(a0), 0)); } }
		for (double z : {1.54, 2.44}) CityKit::tube(m, Mat::Rim, {{5.4, .24, z}, {5.4, .24, z + .02}, {5.4, .24, z + .06}, {5.4, .24, z + .08}}, {.02, .11, .11, .04}, 20);

		// ---- Night Shift: counter, machine, cakes, back bar and stools.
		solid(Mat::Wood, 13.0, -2.45, 0, 20.2, -1.65, 1.02); solid(Mat::Stone, 13.0, -2.55, 1.02, 20.2, -1.55, 1.07); for (int k = 0; k < 48; ++k) solid(Mat::Interior, 13.05 + .15 * k, -1.655, .06, 13.07 + .15 * k, -1.640, .98);
		solid(Mat::Steel, 14.2, -2.42, 1.07, 15.1, -1.95, 1.50); solid(Mat::Interior, 14.25, -1.96, 1.14, 15.05, -1.90, 1.30); for (double px : {14.45, 14.85}) { CityKit::tube(m, Mat::Rim, {{px, -1.90, 1.34}, {px, -1.80, 1.34}}, {.032, .032}, 12); beam(Mat::Interior, {px, -1.80, 1.33}, {px, -1.66, 1.32}, .012, .012, Z); }
		solid(Mat::Building, 18.0, -2.4, 1.07, 19.6, -1.75, 1.10); for (int k = 0; k < 10; ++k) Avatar::ball(m, k % 3 ? Mat::Wood : Mat::PastelPink, {18.13 + .148 * k, -2.05 + .12 * (k % 2), 1.14}, {.058, .058, .042}, 12); face(Mat::Glass, {17.98, -1.73, 1.08}, {19.62, -1.73, 1.08}, {19.62, -1.73, 1.45}, {17.98, -1.73, 1.45}, Y); face(Mat::Glass, {17.98, -1.73, 1.45}, {19.62, -1.73, 1.45}, {19.62, -2.42, 1.45}, {17.98, -2.42, 1.45}, Z);
		solid(Mat::Wood, 13.0, -8, 0, 20.2, -4.2, .95); solid(Mat::Stone, 13.0, -8, .95, 20.2, -4.15, 1.0); solid(Mat::Brick, 13.0, -8, 1.0, 20.2, -4.55, over);
		for (double z : {1.55, 2.05}) { solid(Mat::Wood, 13.2, -4.55, z - .03, 20.0, -4.28, z); for (int k = 0; k < 30; ++k) CityKit::post(m, cloth[(k * 5 + int(z * 4)) % 8], {13.4 + .222 * k, -4.41, z}, .045, k % 4 ? .045 : .02, .13 + .05 * (k % 3), 12); }
		for (int k = 0; k < 4; ++k) { const double px = 14.0 + 1.75 * k; CityKit::post(m, Mat::Interior, {px, -2.0, 2.35}, .006, .006, 1.0, 6); CityKit::tube(m, Mat::Steel, {{px, -2.0, 2.36}, {px, -2.0, 2.30}, {px, -2.0, 2.18}}, {.03, .08, .19}, 24); Avatar::ball(m, Mat::LampGlow, {px, -2.0, 2.20}, {.05, .05, .05}, 12); }
		for (int k = 0; k < 4; ++k) { const double px = 13.9 + 1.3 * k + (k > 1 ? 1.6 : 0); CityKit::tube(m, Mat::Interior, {{px, -1.05, 0}, {px, -1.05, .02}, {px, -1.05, .04}, {px, -1.05, .70}}, {.20, .20, .025, .025}, 20); CityKit::tube(m, Mat::Wood, {{px, -1.05, .70}, {px, -1.05, .74}, {px, -1.05, .74}}, {.18, .18, 0}, 20); }
		sign(m, Mat::NeonPink, "COFFEE", {16.6, -4.48, 2.72}, Y, .38, .024);
		for (const Vec3& t : tables()) CityKit::cafe(m, t, X, Y, t.x < 15 ? Mat::KerbRed : t.x < 19 ? Mat::PastelCream : Mat::Seat);

		// ---- Replay: rows of cabinets, and the reaction machine in the middle.
		auto cabinet = [&](const Vec3& o, double turn, Mat body, Mat glow)
		{
			const Quat q = Quat::axisAngle(Z, turn); const Vec3 f = q.rotate(X), r = q.rotate(Y); // faces f
			auto at = [&](double a, double b, double c) { return o + f * a + r * b + Z * c; };
			m.box(body, at(-.06, 0, .45), f, r, Z, {.32, .33, .45}); m.box(body, at(-.20, 0, 1.36), f, r, Z, {.18, .33, .47});
			const Vec3 tilt = (f * .93 + Z * .36).norm(), rise = (Z * .93 - f * .36).norm(); m.box(Mat::Interior, at(.03, 0, 1.33), tilt, r, rise, {.03, .29, .25});
			// On screen: a night road running to a setting sun, or a rank of little ships.
			const Vec3 c = at(.03, 0, 1.33) + tilt * .031; auto dot = [&](Mat k, double a, double b, double w, double h) { m.box(k, c + r * a + rise * b, tilt, r, rise, {.002, w, h}); };
			if (glow == Mat::NeonPink)
			{
				for (int e = 0; e < 6; ++e) dot(Mat::NeonCyan, 0, -.01 - .18 * (e + 1) * (e + 1) / 36.0, .25, .0022); 
				for (int e = -4; e <= 4; ++e) beam(Mat::NeonCyan, c + r * (.018 * e) - rise * .01, c + r * (.0625 * e) - rise * .19, .0018, .0018, tilt);
				for (int e = 0; e < 6; ++e) dot(Mat::LampGlow, 0, .008 + .017 * e, .085 * std::sqrt(1 - e * e / 36.0), .0055);
			}
			else for (int row = 0; row < 4; ++row) for (int col = -3; col <= 3; ++col) { const Mat k = row & 1 ? Mat::LampGlow : Mat::NeonCyan; const double a = .066 * col, b = .155 - .062 * row; dot(k, a, b, .009, .012); for (int e = -1; e <= 1; e += 2) { dot(k, a + .015 * e, b - .006, .006, .008); dot(k, a + .010 * e, b + .017, .004, .004); } if (row == 3 && col == 0) dot(Mat::NeonPink, .02, -.165, .022, .009); }
			m.box(Mat::Interior, at(.16, 0, .96), (f * .97 - Z * .24).norm(), r, (Z * .97 + f * .24).norm(), {.17, .32, .03}); m.box(glow, at(.0, 0, 1.76), f, r, Z, {.05, .30, .07});
			CityKit::post(m, Mat::Rim, at(.17, -.18, .985), .009, .009, .09, 8); Avatar::ball(m, Mat::KerbRed, at(.17, -.18, 1.085), {.022, .022, .022}, 10); for (int e = 0; e < 4; ++e) CityKit::post(m, cloth[e * 2 % 8], at(.15 + .05 * (e & 1), .02 + .07 * e, .982), .017, .015, .018, 12);
			for (int e = -1; e <= 1; e += 2) m.box(glow, at(.262, .325 * e, .45), f, r, Z, {.004, .006, .42});
		};
		const Mat skins[] = {Mat::Seat, Mat::KerbRed, Mat::Interior, Mat::BoardYellow, Mat::BoardBlue};
		for (int k = 0; k < 9; ++k) cabinet({-18.6 + .98 * k, -7.30, 0}, kPi / 2, skins[k % 5], k & 1 ? Mat::NeonPink : Mat::NeonCyan);
		for (int k = 0; k < 4; ++k) cabinet({-19.75, -5.9 + 1.12 * k, 0}, 0, skins[(k + 2) % 5], k & 1 ? Mat::NeonCyan : Mat::NeonPink);
		solid(Mat::Interior, -15.55, -6.1, 0, -14.45, -5.10, .92); solid(Mat::BoardYellow, -15.5, -5.10, .30, -14.5, -5.06, .80); m.box(Mat::Interior, {-15, -5.85, 1.75}, {.22, .09, .85}); // a start-light tree
		for (int k = 0; k < 4; ++k) for (int e = -1; e <= 1; e += 2) CityKit::tube(m, k == 3 ? Mat::Interior : Mat::BoardYellow, {{-15 + .105 * e, -5.77, 2.38 - .30 * k}, {-15 + .105 * e, -5.72, 2.38 - .30 * k}, {-15 + .105 * e, -5.72, 2.38 - .30 * k}}, {.085, .085, 0}, 20);
		CityKit::tube(m, Mat::KerbRed, {{-15, -5.42, .92}, {-15, -5.42, .99}, {-15, -5.42, 1.02}, {-15, -5.42, 1.02}}, {.12, .12, .09, 0}, 28);
		sign(m, Mat::NeonPink, "PLAY", {-12.4, kDeep + .08, 2.65}, Y, .52, .030);

		// ---- Garage at the west end: brick hall with a steel door.
		solid(Mat::Brick, -kX - .4, 0, 0, -kX, 5.2, 6.4); solid(Mat::Brick, -kX - .4, 10.8, 0, -kX, kSea, 6.4); solid(Mat::Brick, -kX - .4, 5.2, 3.7, -kX, 10.8, 6.4); solid(Mat::Stone, -kX - .5, 0, 6.4, -kX + .14, kSea, 6.6);
		for (int k = 0; k < 20; ++k) solid(k & 1 ? Mat::Steel : Mat::Building, -kX - .22 - .015 * (k & 1), 5.2, .02 + .182 * k, -kX - .16, 10.8, .195 + .182 * k);
		for (double y0 : {5.1, 10.74}) solid(Mat::BoardYellow, -kX - .1, y0, 0, -kX + .05, y0 + .16, 3.7);
		solid(Mat::Interior, -kX - .1, 5.1, 3.62, -kX + .08, 10.9, 3.86);
		sign(m, Mat::NeonPink, "GARAGE", {-kX + .10, 8, 4.75}, X, .72, .040); CarMesh::mark(m, {-kX + .10, 13.4, 3.4}, X, .8, .03, Mat::NeonPink, Mat::NeonCyan);
		for (double y0 : {5.25, 10.67}) slab(Mat::YellowLine, -kX, y0, -14.6, y0 + .10, .004);

		// ---- Court wall at the east end, with the hoop.
		solid(Mat::Concrete, kX, 0, 0, kX + .4, kSea, 5.6); for (int k = 0; k < 12; ++k) face(k % 3 == 0 ? Mat::PastelPink : k % 3 == 1 ? Mat::PastelMint : Mat::Seat, {kX - .004, 3.4 + .933 * k, .0}, {kX - .004, 3.4 + .933 * (k + 1), 0}, {kX - .004, 3.4 + .933 * (k + 1), 1.9 + 1.5 * std::fabs(std::sin(k * .9 + 1.0))}, {kX - .004, 3.4 + .933 * k, 1.9 + 1.5 * std::fabs(std::sin(k * .9))}, X * -1);
		sign(m, Mat::NeonCyan, "QUAY COURT", {kX - .08, 9, 4.95}, X * -1, .52, .034);
		beam(Mat::Steel, {kX, 9, 3.55}, {kX - .88, 9, 3.45}, .05, .05, Z); beam(Mat::Steel, {kX, 9, 2.7}, {kX - .88, 9, 3.3}, .035, .035, Z);
		{
			const double bx = kX - .95; solid(Mat::Building, bx - .02, 8.1, 2.95, bx + .02, 9.9, 4.0); for (double e : {8.70, 9.265}) solid(Mat::KerbRed, bx - .03, e, 3.10, bx - .02, e + .035, 3.55); for (double z : {3.10, 3.52}) solid(Mat::KerbRed, bx - .03, 8.70, z, bx - .02, 9.30, z + .035);
			std::vector<Vec3> rim; const Vec3 c = ring(); for (int i = 0; i <= 28; ++i) rim.push_back(c + Vec3(std::cos(2 * kPi * i / 28), std::sin(2 * kPi * i / 28), 0) * .232); Avatar::cord(m, Mat::KerbRed, rim, .011, 8); m.box(Mat::KerbRed, {bx - .12, 9, 3.03}, {.12, .06, .02});
			for (int i = 0; i < 12; ++i) for (int e = -1; e <= 1; e += 2) { std::vector<Vec3> cordage; for (int k = 0; k <= 5; ++k) { const double a = 2 * kPi * i / 12 + e * k * .27, r = .228 - .115 * std::sin(k / 5.0 * 1.35), z = -.02 - .082 * k; cordage.push_back(c + Vec3(std::cos(a) * r, std::sin(a) * r, z)); } Avatar::cord(m, Mat::Building, cordage, .0032, 4); }
		}

		// ---- Quay furniture: race board, trees in planters, lamps, benches, strings of bulbs.
		solid(Mat::Interior, 2.6, 13.05, .55, 4.4, 13.25, 2.45); for (double px : {2.75, 4.25}) CityKit::post(m, Mat::Interior, {px, 13.15, 0}, .05, .05, .6, 10); solid(Mat::LampGlow, 2.65, 13.02, 2.38, 4.35, 13.05, 2.43);
		{ const WallFrame f({3.5, 13.05, 0}, Y * -1); for (int k = 0; k < 3; ++k) { const double u = -.80 + .55 * k; { // each circuit drawn from its real centre line
				const Track t = Track::make(k); double lo[2] = {1e9, 1e9}, hi[2] = {-1e9, -1e9}; for (const TrackNode& q : t.nodes) { lo[0] = std::min(lo[0], q.pos.x); hi[0] = std::max(hi[0], q.pos.x); lo[1] = std::min(lo[1], q.pos.y); hi[1] = std::max(hi[1], q.pos.y); }
				const double fit = std::min(.42 / (hi[0] - lo[0]), .86 / (hi[1] - lo[1])); std::vector<Vec3> line; for (int i = 0; i <= 90; ++i) { const Vec3& q = t.nodes[size_t(i % 90) * t.nodes.size() / 90].pos; line.push_back(f.at(u + .25 + (q.x - (lo[0] + hi[0]) * .5) * fit, 1.76 + (q.y - (lo[1] + hi[1]) * .5) * fit, .012)); }
				CityKit::block(m, Mat::Seat, f, u, u + .50, 1.25, 2.28, 0, .004); Avatar::cord(m, k == 0 ? Mat::NeonCyan : k == 1 ? Mat::NeonPink : Mat::LampGlow, line, .008, 5);
			} CityKit::block(m, k == 0 ? Mat::NeonCyan : k == 1 ? Mat::NeonPink : Mat::BoardYellow, f, u, u + .5, 1.12, 1.18, 0, .012); } sign(m, Mat::LampGlow, "RACE", {3.5, 13.03, .86}, Y * -1, .26, .012); }
		for (const Vec3& t : trees())
		{
			CityKit::tube(m, Mat::Stone, {t + Z * 0, t + Z * .42, t + Z * .46, t + Z * .46, t + Z * .38, t + Z * .38}, {.74, .74, .72, .62, .60, 0}, 28); CityKit::tube(m, Mat::Dirt, {t + Z * .39, t + Z * .40}, {.61, 0}, 20);
			TrackMesh::palm(m, t + Z * .3, g.range(5.4, 7.2), g);
		}
		std::vector<Vec3> high;
		for (const Vec3& t : lamps()) { CityKit::tube(m, Mat::Interior, {t, t + Z * .3, t + Z * .34, t + Z * 4.2}, {.09, .08, .045, .035}, 14); CityKit::tube(m, Mat::Interior, {t + Z * 4.18, t + Z * 4.20, t + Z * 4.24, t + Z * 4.25}, {.04, .11, .11, .02}, 16); CityKit::tube(m, Mat::Interior, {t + Z * 4.47, t + Z * 4.48, t + Z * 4.55, t + Z * 4.60}, {.02, .20, .16, .02}, 16); Avatar::ball(m, Mat::LampGlow, t + Z * 4.36, {.13, .13, .13}, 16); high.push_back(t + Z * 4.15); }
		for (size_t i = 0; i < high.size(); ++i) for (int e = 0; e < 2; ++e)
		{
			const Vec3 a = high[i], b(a.x + (e ? 4.4 : -4.4), .20, 4.75); std::vector<Vec3> wire; for (int k = 0; k <= 24; ++k) { const double t = k / 24.0; Vec3 p = a + (b - a) * t; p.z -= 4 * .75 * t * (1 - t); wire.push_back(p); if (k % 2 == 1) { CityKit::post(m, Mat::Interior, p - Z * .05, .012, .012, .04, 6); Avatar::ball(m, Mat::LampGlow, p - Z * .08, {.028, .028, .036}, 8); } }
			Avatar::cord(m, Mat::Interior, wire, .006, 5);
		}
		for (const Vec3& t : benches()) CityKit::bench(m, t, X, Y);
		for (double px : {-9.3, 5.6, 12.6}) CityKit::bin(m, {px, .9, 0});
		for (double px : {-19.0, -11.2, 11.3}) CityKit::planter(m, {px, .65, 0}, X, g);
		m.finish(); return m;
	}
	static Mesh ballMesh()
	{
		Mesh m; Avatar::ball(m, Mat::BikeLane, {}, {.12, .12, .12}, 24);
		for (int k = 0; k < 3; ++k) { std::vector<Vec3> l; for (int i = 0; i <= 24; ++i) { const double a = 2 * kPi * i / 24, c = std::cos(a) * .1205, s = std::sin(a) * .1205; l.push_back(k == 0 ? Vec3(c, s, 0) : k == 1 ? Vec3(c, 0, s) : Vec3(0, c, s)); } Avatar::cord(m, Mat::Interior, l, .0016, 4); }
		m.finish(); return m;
	}
};
} // namespace apex
