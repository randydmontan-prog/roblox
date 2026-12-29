// The pieces a car is made of: lamps, brakes, engine, gearbox, suspension, exhaust, cooling, pipes and wiring.
// All original designs. Positions are metres with the ground at zero; `cg` moves them to the car's own origin.
// Included by ApexMesh.h.
#pragma once

#include <algorithm>
#include <map>
#include <string>

namespace apex
{
/** Turned, boxed, bent and bolted shapes that every part is built from. */
class Shop
{
public:
	using Profile = std::vector<std::pair<double, double>>;
	/** Turned part about the line from `a` along unit `d`: profile is (distance, radius). Each step keeps its crisp edge. */
	static void turn(Mesh& m, Mat k, const Vec3& a, const Vec3& d, const Profile& f, int seg = 20)
	{
		MeshPart& p = m[k];
		const Vec3 x = (std::fabs(d.z) > .7 ? Vec3(1, 0, 0) - d * d.x : Vec3(0, 0, 1) - d * d.z).norm(), y = d.cross(x);
		for (size_t s = 0; s + 1 < f.size(); ++s)
		{
			const double dt = f[s + 1].first - f[s].first, dr = f[s + 1].second - f[s].second, l = std::hypot(dt, dr);
			if (l < 1e-9) continue;
			const int base = int(p.v.size()); p.n.resize(p.v.size());
			for (int e = 0; e < 2; ++e) for (int j = 0; j <= seg; ++j)
			{
				const double q = 2 * kPi * j / seg; const Vec3 out = x * std::cos(q) + y * std::sin(q);
				p.add(a + d * f[s + size_t(e)].first + out * f[s + size_t(e)].second, double(j) / seg, e); p.n.push_back((out * dt - d * dr) * (1 / l));
			}
			for (int j = 0; j < seg; ++j)
			{
				const int q = base + j, w = seg + 1;
				if (f[s].second > 1e-9) p.tri(q, q + 1, q + w);
				if (f[s + 1].second > 1e-9) p.tri(q + 1, q + w + 1, q + w);
			}
		}
	}
	static void rod(Mesh& m, Mat k, const Vec3& a, const Vec3& b, double r, int seg = 12) { const double l = (b - a).len(); turn(m, k, a, (b - a) * (1 / l), {{0, 0}, {0, r}, {l, r}, {l, 0}}, seg); }
	/** Box with bevelled edges. Axes must be right-handed. */
	static void block(Mesh& m, Mat k, const Vec3& c, const Vec3& ax, const Vec3& ay, const Vec3& az, const Vec3& h, double bevel)
	{
		const Vec3 axis[3] = {ax, ay, az}; const double half[3] = {h.x, h.y, h.z}, b = std::min(bevel, .9 * std::min(h.x, std::min(h.y, h.z)));
		// The corner of face `f` nearest the box corner with signs s.
		auto at = [&](int f, const int* s) { Vec3 q = c; for (int i = 0; i < 3; ++i) q += axis[i] * (s[i] * (half[i] - (i == f ? 0 : b))); return q; };
		auto put = [&](Vec3 a, Vec3 bb, Vec3 cc, Vec3 d) { if ((bb - a).cross(cc - a).dot((a + cc) * .5 - c) < 0) std::swap(bb, d); m.quad(k, a, bb, cc, d); };
		for (int f = 0; f < 3; ++f) for (int g = -1; g <= 1; g += 2)
		{
			const int u = (f + 1) % 3, v = (f + 2) % 3; int s[3]; s[f] = g; Vec3 q[4];
			for (int i = 0; i < 4; ++i) { s[u] = i == 1 || i == 2 ? 1 : -1; s[v] = i > 1 ? 1 : -1; q[i] = at(f, s); }
			put(q[0], q[1], q[2], q[3]);
			for (int e = -1; e <= 1; e += 2) { s[u] = e; s[v] = -1; const Vec3 a = at(f, s), b2 = at(u, s); s[v] = 1; put(a, at(f, s), at(u, s), b2); }
		}
		for (int i = 0; i < 8; ++i)
		{
			const int s[3] = {i & 1 ? 1 : -1, i & 2 ? 1 : -1, i & 4 ? 1 : -1}; Vec3 q[3] = {at(0, s), at(1, s), at(2, s)};
			if ((q[1] - q[0]).cross(q[2] - q[0]).dot(q[0] - c) < 0) std::swap(q[1], q[2]);
			MeshPart& p = m[k]; const int n = p.add(q[0], 0, 0); p.add(q[1], b, 0); p.add(q[2], 0, b); p.tri(n, n + 1, n + 2);
		}
	}
	static void block(Mesh& m, Mat k, const Vec3& c, const Vec3& h, double bevel) { block(m, k, c, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, h, bevel); }
	/** Hex-headed bolt on its washer; `n` is the way the head faces. */
	static void bolt(Mesh& m, const Vec3& at, const Vec3& n, double r, Mat k = Mat::Steel) { turn(m, k, at, n, {{0, r * 1.55}, {r * .3, r * 1.55}, {r * .3, 0}}, 12); turn(m, k, at, n, {{r * .3, r * 1.12}, {r * 1.2, r * 1.12}, {r * 1.4, r * .9}, {r * 1.4, 0}}, 6); }
	/** Points along a smooth bend through the given ones. */
	static std::vector<Vec3> bend(const std::vector<Vec3>& c, int per = 6)
	{
		std::vector<Vec3> out; const int n = int(c.size()); auto at = [&](int i) { return c[size_t(std::clamp(i, 0, n - 1))]; };
		for (int i = 0; i + 1 < n; ++i) for (int k = 0; k < per; ++k)
		{
			const double t = double(k) / per; const Vec3 a = at(i - 1), b = at(i), d = at(i + 1), e = at(i + 2);
			out.push_back((b * 2 + (d - a) * t + (a * 2 - b * 5 + d * 4 - e) * (t * t) + (b * 3 - a - d * 3 + e) * (t * t * t)) * .5);
		}
		out.push_back(c.back()); return out;
	}
	static void pipe(Mesh& m, Mat k, const std::vector<Vec3>& c, double r, int seg = 10, int per = 6) { const auto b = bend(c, per); CityKit::tube(m, k, b, std::vector<double>(b.size(), r), seg); }
	/** Corrugated hose, bellows or boot from radius r0 to r1. */
	static void bellows(Mesh& m, Mat k, const Vec3& a, const Vec3& b, double r0, double r1, int folds, int seg = 16)
	{
		const double l = (b - a).len(); Profile f; for (int i = 0; i <= folds * 2; ++i) { const double t = i / (folds * 2.0), r = lerpd(r0, r1, t); f.push_back({l * t, i & 1 ? r * .80 : r}); }
		turn(m, k, a, (b - a) * (1 / l), f, seg);
	}
	static void spring(Mesh& m, Mat k, const Vec3& a, const Vec3& b, double R, double wire, double turns, int seg = 8)
	{
		const double l = (b - a).len(); const Vec3 d = (b - a) * (1 / l), x = (std::fabs(d.z) > .7 ? Vec3(1, 0, 0) - d * d.x : Vec3(0, 0, 1) - d * d.z).norm(), y = d.cross(x);
		std::vector<Vec3> c; const int n = int(turns * 18); for (int i = 0; i <= n; ++i) { const double q = 2 * kPi * turns * i / n, t = double(i) / n, s = saturate((t - .06) / .88); c.push_back(a + d * (l * s) + (x * std::cos(q) + y * std::sin(q)) * R); }
		CityKit::tube(m, k, c, std::vector<double>(c.size(), wire), seg);
	}
	/** Flat belt round a set of pulleys (centre and radius, all in one plane facing `n`). */
	static void belt(Mesh& m, Mat k, const std::vector<std::pair<Vec3, double>>& wheel, const Vec3& n, double width)
	{
		const Vec3 x = n.cross(Vec3(0, 0, 1)).norm(), y = x.cross(n) * -1; const Vec3 o = wheel[0].first; struct P { double x, y; }; std::vector<P> pts;
		for (const auto& w : wheel) for (int i = 0; i < 40; ++i) { const double a = 2 * kPi * i / 40; const Vec3 q = w.first - o + (x * std::cos(a) + y * std::sin(a)) * w.second; pts.push_back({q.dot(x), q.dot(y)}); }
		std::sort(pts.begin(), pts.end(), [](const P& a, const P& b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });
		std::vector<P> hull; auto turnOf = [](const P& a, const P& b, const P& c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); };
		for (int pass = 0; pass < 2; ++pass) { const size_t from = hull.size(); for (const P& q : pts) { while (hull.size() >= from + 2 && turnOf(hull[hull.size() - 2], hull.back(), q) <= 0) hull.pop_back(); hull.push_back(q); } hull.pop_back(); std::reverse(pts.begin(), pts.end()); }
		for (size_t i = 0; i < hull.size(); ++i)
		{
			const P a = hull[i], b = hull[(i + 1) % hull.size()]; const Vec3 p = o + x * a.x + y * a.y, q = o + x * b.x + y * b.y, t = (q - p).norm();
			m.box(k, (p + q) * .5, t, n.cross(t), n, {(q - p).len() * .5 + .001, .0022, width * .5});
		}
	}
	/** Stroke lettering: columns 0-4 and rows 0-6 per letter. */
	static const std::map<char, const char*>& font()
	{
		static const std::map<char, const char*> f = {{'A', "002640 1232"}, {'B', "00063645443303 334231200"}, {'C', "4536160501103041"}, {'D', "00062644422000"}, {'E', "46060040 0333"}, {'F', "460600 0333"}, {'G', "453616050110304133 23"},
			{'H', "0006 4046 0343"}, {'I', "2026"}, {'J', "46413010 1001"}, {'K', "0006 460340"}, {'L', "060040"}, {'M', "0006234640"}, {'N', "00064046"}, {'O', "1030414536160501 0110"}, {'P', "00063645443303"}, {'Q', "1030414536160501 0110 2240"}, {'R', "00063645443303 2340"}, {'S', "4536160504134241301001"}, {'T', "0646 2620"}, {'U', "060110304146"}, {'V', "062046"},
			{'W', "0610233046"}, {'X', "0046 0640"}, {'Y', "062346 2320"}, {'Z', "06460040"}, {'&', "40051626251201104"}, {'0', "1030414536160501 0110"}, {'1', "152620"}, {'2', "0516364500 0040"}, {'3', "0646234241301001"}, {'4', "30360242"}, {'5', "460603334241301001"}, {'8', "13334435361605041302011030414233"}, {'/', "0046"}, {'-', "0343"}};
		return f;
	}
	/** Lettering on any surface: `at` maps text space (across, up) in metres to a place on it. */
	static void letters(Mesh& m, Mat k, const std::string& text, double tall, double thick, const std::function<Vec3(double, double)>& at, int seg = 4)
	{
		const double w = tall * .58, step = tall * .84;
		for (size_t i = 0; i < text.size(); ++i)
		{
			const auto it = font().find(text[i]); if (it == font().end()) continue;
			const double o = (double(i) - .5 * (double(text.size()) - 1)) * step - w * .5; std::vector<Vec3> line;
			auto flush = [&] { if (line.size() > 1) CityKit::tube(m, k, line, std::vector<double>(line.size(), thick), seg); line.clear(); };
			for (const char* s = it->second; *s; ++s) { if (*s == ' ' || !s[1] || s[1] == ' ') { flush(); if (*s != ' ' && !s[1]) break; continue; } line.push_back(at(o + (*s - '0') * .25 * w, ((s[1] - '0') / 6.0 - .5) * tall)); ++s; }
			flush();
		}
	}
	/** Skin laid over part of a surface grid, leaving out cells the picker refuses. */
	template <class Pos, class Keep> static void cover(Mesh& m, Mat k, const Pos& pos, double i0, double i1, double j0, double j1, int nu, int nv, bool flip, const Keep& keep, double lift = 0)
	{
		MeshPart& p = m[k]; std::vector<int> id(size_t((nu + 1) * (nv + 1)), -1); const double di = (i1 - i0) / nu, dj = (j1 - j0) / nv;
		auto vert = [&](int a, int b) {
			int& s = id[size_t(a * (nv + 1) + b)]; if (s >= 0) return s;
			const double i = i0 + di * a, j = j0 + dj * b; const Vec3 du = pos(std::min(i1, i + di), j) - pos(std::max(i0, i - di), j), dv = pos(i, std::min(j1, j + dj)) - pos(i, std::max(j0, j - dj));
			const Vec3 n = (du.cross(dv) * (flip ? -1 : 1)).norm(); p.n.resize(p.v.size()); s = p.add(pos(i, j) + n * lift, double(a) / nu, double(b) / nv); p.n.push_back(n); return s;
		};
		for (int a = 0; a < nu; ++a) for (int b = 0; b < nv; ++b)
		{
			if (!keep(i0 + di * (a + .5), j0 + dj * (b + .5))) continue;
			const int q = vert(a, b), r = vert(a + 1, b), s = vert(a + 1, b + 1), t = vert(a, b + 1);
			if (flip) { p.tri(q, t, r); p.tri(t, s, r); } else { p.tri(q, r, t); p.tri(t, r, s); }
		}
	}
	static void append(Mesh& to, const Mesh& from, const Vec3& by = {})
	{
		for (int k = 0; k < kMatCount; ++k)
		{
			const MeshPart& f = from.part[k]; MeshPart& t = to.part[k]; if (f.idx.empty()) continue; const int base = int(t.v.size());
			t.n.resize(t.v.size()); for (size_t i = 0; i < f.v.size(); ++i) { t.add(f.v[i] + by, f.uv[2 * i], f.uv[2 * i + 1]); t.n.push_back(i < f.n.size() ? f.n[i] : Vec3()); }
			for (int i : f.idx) t.idx.push_back(base + i);
		}
	}

	// ---- Lamps ------------------------------------------------------------------------
	/** Projector lamp: finned heat sink, chrome bowl, shutter, glass lens and trim ring. `f` is the way it shines. */
	static void projector(Mesh& m, const Vec3& c, const Vec3& f, double r, bool ring = true)
	{
		turn(m, Mat::Chrome, c, f, {{.10 * r, r * 1.02}, {-.35 * r, r * .92}, {-.95 * r, r * .62}, {-1.15 * r, r * .30}, {-1.15 * r, 0}}, 32);      // bowl, seen from inside
		turn(m, Mat::Interior, c, f, {{-1.3 * r, r * .72}, {-.4 * r, r * 1.0}, {.10 * r, r * 1.10}}, 24);
		for (int i = 0; i < 6; ++i) turn(m, Mat::Cast, c, f, {{(-1.95 + .12 * i) * r, 0}, {(-1.95 + .12 * i) * r, r * .62}, {(-1.90 + .12 * i) * r, r * .62}, {(-1.90 + .12 * i) * r, 0}}, 16); // heat sink
		turn(m, Mat::HeadLight, c, f, {{-.72 * r, r * .30}, {-.60 * r, r * .26}, {-.56 * r, 0}}, 20);                                          // emitter
		turn(m, Mat::Interior, c, f, {{-.62 * r, r * .30}, {-.62 * r, r * .56}, {-.52 * r, r * .56}, {-.52 * r, r * .30}}, 24);                 // shutter ring
		Profile lens{{-.20 * r, 0}, {-.20 * r, r * .62}}; for (int i = 0; i <= 7; ++i) { const double a = kPi * .5 * i / 7; lens.push_back({(-.14 + .42 * std::sin(a)) * r, r * .62 * std::cos(a)}); }
		turn(m, Mat::Lens, c, f, lens, 28);
		turn(m, Mat::Steel, c, f, {{-.24 * r, r * .62}, {-.24 * r, r * .74}, {-.10 * r, r * .74}, {-.06 * r, r * .68}, {-.10 * r, r * .62}}, 32);  // lens clamp
		if (ring) turn(m, Mat::Rim, c, f, {{.02 * r, r * 1.02}, {.02 * r, r * 1.14}, {.12 * r, r * 1.14}, {.17 * r, r * 1.08}, {.10 * r, r * 1.02}}, 36);
	}
	/** One LED in its own square chrome cup. */
	static void led(Mesh& m, Mat glow, const Vec3& c, const Vec3& f, const Vec3& side, double hu, double hv, double deep)
	{
		const Vec3 up = f.cross(side); auto at = [&](double u, double v, double w) { return c + side * (u * hu) + up * (v * hv) + f * w; };
		const double s[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
		for (int i = 0; i < 4; ++i)
		{
			const double *a = s[i], *b = s[(i + 1) % 4]; m.quad(Mat::Chrome, at(a[0], a[1], 0), at(b[0], b[1], 0), at(b[0] * .45, b[1] * .45, -deep), at(a[0] * .45, a[1] * .45, -deep));
			m.quad(Mat::Interior, at(b[0], b[1], 0), at(a[0], a[1], 0), at(a[0] * 1.12, a[1] * 1.12, .0004), at(b[0] * 1.12, b[1] * 1.12, .0004));
		}
		m.quad(glow, at(-.45, -.45, -deep), at(.45, -.45, -deep), at(.45, .45, -deep), at(-.45, .45, -deep));
	}
};

/** Everything under the bodywork. */
class CarParts
{
public:
	enum Boost { None, Turbo, TwinTurbo, Blower };
	struct Engine
	{
		int cylinders; double bank;       // degrees from upright; 0 is in line, 90 flat
		double x, pitch, lean;            // crank centre, bore spacing, tilt of an in-line engine
		int boost; bool across, rear;     // sits sideways; sits behind the seats
		const char* name;
		int banks() const { return bank > 0 ? 2 : 1; }
		int per() const { return cylinders / banks(); }
		double half() const { return .5 * per() * pitch + .03; }
	};
	/** Set by each car's own layout. */
	static const Engine& engine(int model)
	{
		static const Engine e[kCarModels] = {
			{8, 45, 1.20, .104, 0, None, false, false, "4.4 litre V8, dry sump"},
			{4, 0, 1.40, .092, 12, Turbo, true, false, "2.0 litre four, turbo, sideways, four-wheel drive"},
			{8, 45, 1.24, .112, 0, Blower, false, false, "6.2 litre V8, supercharged"},
			{6, 0, 1.24, .094, 14, TwinTurbo, false, false, "3.0 litre straight six, twin turbo"},
			{10, 45, -.74, .098, 0, None, false, true, "5.2 litre V10, mid mounted"},
			{6, 90, -1.44, .118, 0, None, false, true, "4.0 litre flat six, rear mounted"},
			{6, 0, 1.22, .092, 10, Turbo, false, false, "3.0 litre straight six, turbo"}};
		return e[model < 0 || model >= kCarModels ? 0 : model];
	}
	struct Fit { double front, rear, nose, tail, cg, track, towerF, towerR; }; // axles and ends of the body, true positions
	static double crankZ(const Engine& e) { return e.bank > 80 ? .315 : .270; }

private:
	Mesh& m; const Fit& c; const Engine& e;
	const Vec3 X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1};
	Vec3 U, S; // along the crank towards the pulleys, and to its left
	CarParts(Mesh& mesh, const Fit& fit, const Engine& eng) : m(mesh), c(fit), e(eng) { U = e.across ? Y : e.rear ? X * -1 : X; S = Z.cross(U); }
	Vec3 P(double x, double y, double z) const { return {x, y, z - c.cg}; }
	Vec3 crank() const { return P(e.x, 0, crankZ(e)); }
	struct Bank { Vec3 o, up, side; double off; }; // crank line, the way the bores point, outwards to the exhaust, stagger
	Bank bankOf(int b) const { const double s = b ? -1 : 1, a = (e.bank > 0 ? e.bank : e.lean) * kPi / 180; return {crank(), S * (s * std::sin(a)) + Z * std::cos(a), S * (s * std::cos(a)) - Z * std::sin(a), e.bank > 0 ? s * .010 : 0}; }
	double bore(const Bank& b, int i) const { return (i - .5 * (e.per() - 1)) * e.pitch + b.off; }
	/** Bevelled block in the engine's own directions. */
	void lump(Mat k, const Vec3& at, const Vec3& up, const Vec3& h, double bevel) { Shop::block(m, k, at, U, up.cross(U), up, h, bevel); }

	void outside()
	{
		const Vec3 o = crank(); const double L = e.half(); const bool flat = e.bank > 80; const Vec3 front = o + U * L, back = o - U * L;
		// Crankcase, ribs, and sump with its cooling fins and drain plug.
		lump(Mat::Cast, o, Z, {L, .115, .082}, .018); for (int i = 0; i <= e.per(); ++i) lump(Mat::Cast, o + U * (-L + .012 + (2 * L - .024) * i / e.per()), Z, {.006, .121, .066}, .003);
		lump(Mat::Cast, o - Z * .098, Z, {L * .96, .105, .030}, .014); for (int i = 0; i < 14; ++i) lump(Mat::Cast, o + U * (L * .85 * (i / 6.5 - 1)) - Z * .130, Z, {.0022, .090, .007}, .001);
		Shop::bolt(m, o - U * L * .7 + S * .108 - Z * .100, S, .008);
		for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 9; ++i) Shop::bolt(m, o + U * (L * .9 * (i / 4.0 - 1)) + S * (.109 * s) - Z * .074, S * s, .0038);

		std::vector<Vec3> merge; // where each bank's exhaust collects
		for (int b = 0; b < e.banks(); ++b)
		{
			const Bank k = bankOf(b); auto at = [&](double u, double up, double side) { return k.o + U * u + k.up * up + k.side * side; };
			const double deck = .215, head = .300, cover = .352, kL = L - .012;
			lump(Mat::Cast, at(k.off, .5 * (.07 + deck), 0), k.up, {kL, .072, .5 * (deck - .07)}, .012);
			for (int i = 0; i <= e.per(); ++i) for (int s = -1; s <= 1; s += 2) lump(Mat::Cast, at(k.off - kL + .008 + (2 * kL - .016) * i / e.per(), .145, .073 * s), k.up, {.005, .007, .062}, .002);
			lump(Mat::Steel, at(k.off, deck + .001, 0), k.up, {kL + .001, .080, .0022}, .0008);                       // head gasket
			lump(Mat::Cast, at(k.off, .5 * (deck + .003 + head), 0), k.up, {kL, .079, .5 * (head - deck - .003)}, .010);
			lump(Mat::Rubber, at(k.off, head + .002, 0), k.up, {kL + .001, .083, .0025}, .001);                      // cover gasket
			lump(Mat::Caliper, at(k.off, .5 * (head + cover) + .002, 0), k.up, {kL, .081, .5 * (cover - head)}, .017); // cam cover, painted
			for (int r = -1; r <= 1; r += 2) for (int j = 0; j < 3; ++j) lump(Mat::Caliper, at(k.off, cover + .003, r * (.036 + .013 * j)), k.up, {kL * .90, .0022, .0028}, .001);
			for (int s = -1; s <= 1; s += 2) for (int i = 0; i <= e.per(); ++i) Shop::bolt(m, at(k.off - kL + .012 + (2 * kL - .024) * i / e.per(), head + .012, .083 * s), k.up, .0042);
			lump(Mat::Interior, at(k.off, cover + .003, 0), k.up, {kL * .93, .019, .004}, .002);
			for (int i = 0; i < e.per(); ++i)
			{
				const double u = bore(k, i);
				// Coil on its plug, with its connector and lead.
				Shop::turn(m, Mat::Interior, at(u, cover, 0), k.up, {{0, .017}, {.012, .017}, {.014, .013}, {.030, .012}, {.032, 0}}, 14); lump(Mat::Interior, at(u + .017, cover + .020, 0), k.up, {.012, .008, .008}, .002);
				Shop::bolt(m, at(u - .021, cover + .006, 0), k.up, .003); Shop::pipe(m, Mat::Rubber, {at(u + .029, cover + .020, 0), at(u + .040, cover + .024, -.012), at(u + .040, cover + .010, -.030)}, .0032, 6, 4);
				// Exhaust port, its flange, studs, and the start of the primary pipe.
				const Vec3 port = at(u, .252, .079); Shop::block(m, Mat::Steel, port + k.side * .005, U, k.up.cross(U), k.up, {.034, .005, .021}, .004);
				for (int s = -1; s <= 1; s += 2) Shop::bolt(m, port + k.side * .010 + U * (.027 * s), k.side, .004);
			}
			Shop::pipe(m, Mat::Interior, {at(k.off - kL * .9, cover + .012, -.034), at(0, cover + .014, -.034), at(k.off + kL * .9, cover + .012, -.034), at(kL + .03, cover - .03, -.05)}, .0065, 8, 5); // wiring loom
			// Primaries sweep down and back into a collector.
			const Vec3 away = e.rear ? X * -1 : e.across ? X * -1 : X * -1; Vec3 join = flat ? at(0, .20, .165) : at(0, .06, .185); join += away * (e.across ? .10 : (L * .55)); if (e.across) join.z = -c.cg + .20;
			for (int i = 0; i < e.per(); ++i)
			{
				const Vec3 a = at(bore(k, i), .252, .088), n = k.side; const Vec3 spread = (Z * (i & 1 ? .016 : -.016) + (away.cross(Z)) * ((i & 2 ? .016 : -.016)));
				Shop::pipe(m, Mat::Chrome, {a, a + n * .036, a * .45 + (join + spread) * .55 + n * .034, join + spread, join + spread + away * .05}, .0165, 12, 5);
			}
			Shop::turn(m, Mat::Steel, join + away * .035, away, {{0, .040}, {.02, .042}, {.10, .029}, {.13, .029}}, 20); merge.push_back(join + away * .165);
			// Lambda sensor and its lead.
			Shop::turn(m, Mat::Steel, join + away * .10 + Z * .02, Z, {{0, .009}, {.03, .009}, {.03, .006}, {.045, .006}, {.045, 0}}, 8); Shop::pipe(m, Mat::Rubber, {join + away * .10 + Z * .064, join + away * .06 + Z * .12, at(-.5 * L, .30, .06)}, .003, 6, 5);
			// Fuel rail and injectors on the inlet side.
			Shop::rod(m, Mat::Rim, at(k.off - kL * .92, .300, -.104), at(k.off + kL * .92, .300, -.104), .0095, 12);
			for (int i = 0; i < e.per(); ++i) { const Vec3 a = at(bore(k, i), .298, -.104), d = (k.up * -.75 + k.side * .66).norm(); Shop::turn(m, Mat::Interior, a, d, {{0, .009}, {.020, .009}, {.020, .0065}, {.036, .0065}}, 10); lump(Mat::BoardBlue, a + d * .014 - k.side * .010, k.up, {.006, .007, .005}, .001); }
			Shop::turn(m, Mat::Interior, at(-kL * .55 * (b ? -1 : 1), cover, .048), k.up, {{0, .020}, {.010, .020}, {.012, .026}, {.024, .026}, {.026, .022}, {.026, 0}}, 10); // oil filler
		}

		// Inlet: plenum, runners, throttle, and air filter.
		const Bank k0 = bankOf(0); const Vec3 inn = e.bank > 0 ? Vec3() : k0.side * -1;
		Vec3 plenum = e.bank > 0 ? o + Z * (flat ? .215 : .330) : o + k0.up * .285 + inn * .195; const double pz = e.boost == Blower ? .034 : .040;
		lump(e.boost == Blower ? Mat::Cast : Mat::Carbon, plenum, Z, {L * .92, e.bank > 0 ? .066 : .048, pz}, .020);
		if (e.boost != Blower) for (int i = 0; i < 7; ++i) lump(Mat::Carbon, plenum + U * (L * .8 * (i / 3.0 - 1)) + Z * pz, Z, {.004, .044, .003}, .0015);
		for (int b = 0; b < e.banks(); ++b) for (int i = 0; i < e.per(); ++i)
		{
			const Bank k = bankOf(b); const double u = bore(k, i); const Vec3 a = k.o + U * u + k.up * .262 - k.side * .076, z = e.bank > 0 ? plenum + U * u + S * (b ? -.052 : .052) : plenum + U * u - inn * .036;
			Shop::pipe(m, Mat::Cast, {a, a - k.side * .030 + Z * .010, z - Z * .012 + (z - a) * -.10, z}, .0185, 12, 4);
		}
		Vec3 mouth = plenum + (e.across ? U : X) * (L * .92); const Vec3 md = e.across ? U : X; double span = L * .92;
		if (e.rear) { mouth = plenum + X * span; }
		if (e.boost == Blower)
		{
			// Twin-screw supercharger in the vee, ribbed, with its own drive.
			const Vec3 q = plenum + Z * .066; lump(Mat::Cast, q, Z, {L * .86, .078, .040}, .024); for (int i = 0; i < 11; ++i) lump(Mat::Cast, q + U * (L * .74 * (i / 5.0 - 1)), Z, {.0035, .084, .043}, .0015);
			Shop::turn(m, Mat::Cast, q + U * (L * .86), U, {{0, .048}, {.05, .044}, {.05, 0}}, 24); mouth = q - U * (L * .86);
			Shop::letters(m, Mat::Rim, "MORROW", .030, .0022, [&](double u, double v) { return q + Z * .0445 - U.cross(Z) * 0 + S * (-u) + U * v; });
		}
		else
		{
			Shop::turn(m, Mat::Cast, mouth, md, {{0, .046}, {.012, .046}, {.012, .038}, {.050, .038}, {.050, .044}, {.058, .044}, {.058, .032}, {.020, .032}, {.020, 0}}, 24); // throttle body
			for (int i = 0; i < 4; ++i) { const double a = kPi * (.25 + .5 * i); Shop::bolt(m, mouth + md * .012 + (Z * std::cos(a) + md.cross(Z) * std::sin(a)) * .041, md, .0032); }
		}
		// Air filter and trunking; boosted engines breathe through the turbo instead.
		if (e.boost == None)
		{
			const Vec3 a = mouth + md * .055, f = e.rear ? P(e.x + L + .10, .0, std::min(.66, a.z + c.cg + .02)) : P(std::min(c.nose - .42, e.x + L + .24), .30, .56);
			Shop::pipe(m, Mat::Interior, {a, a + md * .05, (a + f) * .5 + Z * .010, f}, .037, 16, 6); filter(f, e.rear ? Y : (Y * .9 + X * .3).norm());
		}
		// Front drive: crank, water pump, alternator, air-conditioning and tensioner on one belt.
		const Vec3 f = front + U * .034; lump(Mat::Cast, front + U * .004 + Z * .06, Z, {.012, .095, .150}, .010); for (int i = 0; i < 10; ++i) { const double a = 2 * kPi * i / 10; Shop::bolt(m, front + U * .016 + Z * (.06 + .135 * std::cos(a)) + S * (.083 * std::sin(a)), U, .0036); }
		auto pulley = [&](const Vec3& at, double r, bool smooth) {
			Shop::Profile q{{-.012, 0}, {-.012, r + .003}, {-.010, r + .003}}; if (!smooth) for (int i = 0; i < 5; ++i) { q.push_back({-.010 + .004 * i, r}); q.push_back({-.008 + .004 * i, r - .0022}); } q.push_back({.010, r}); q.push_back({.012, r + .003}); q.push_back({.012, r * .82}); q.push_back({.004, r * .72}); q.push_back({.004, r * .30}); q.push_back({.014, r * .28}); q.push_back({.014, 0});
			Shop::turn(m, Mat::Rim, at, U, q, 32); Shop::bolt(m, at + U * .014, U, .006);
		};
		const Vec3 pump = f + Z * (flat ? .10 : .155), alt = f + S * .150 + Z * (flat ? .06 : .115), ac = f - S * .145 - Z * .015, ten = f - S * .075 + Z * .075;
		pulley(f, .066, false); pulley(pump, .044, false); pulley(alt, .027, false); pulley(ac, .046, false); pulley(ten, .026, true);
		Shop::belt(m, Mat::Rubber, {{f, .067}, {pump, .045}, {alt, .028}, {ac, .047}}, U, .022);
		// Alternator with its slotted ends and windings; compressor; pump housing.
		Shop::turn(m, Mat::Cast, alt - U * .020, U * -1, {{0, 0}, {0, .046}, {.030, .056}, {.082, .056}, {.105, .046}, {.105, 0}}, 24); for (int i = 0; i < 16; ++i) { const double a = 2 * kPi * i / 16; const Vec3 r = S * std::cos(a) + Z * std::sin(a); m.box(Mat::Copper, alt - U * .075 + r * .0555, U, r.cross(U) * -1, r, {.018, .0035, .0012}); }
		Shop::turn(m, Mat::Cast, ac - U * .016, U * -1, {{0, 0}, {0, .044}, {.02, .050}, {.05, .050}, {.05, .044}, {.13, .044}, {.13, 0}}, 24); Shop::turn(m, Mat::Cast, pump - U * .010, U * -1, {{0, 0}, {0, .040}, {.030, .058}, {.045, .058}}, 24);
		// Oil filter, dipstick, starter motor, mounts and earth strap.
		Shop::turn(m, Mat::BoardBlue, o - S * .115 - U * L * .35 - Z * .05, S * -1, {{0, 0}, {0, .034}, {.006, .038}, {.075, .038}, {.082, .032}, {.084, 0}}, 20);
		const Vec3 dip = o + S * .118 + U * L * .55; Shop::pipe(m, Mat::Steel, {dip - Z * .05, dip + Z * .05 + S * .03, dip + Z * .20 + S * .055}, .0045, 8, 5); Shop::turn(m, Mat::BoardYellow, dip + Z * .20 + S * .055, Z, {{0, .008}, {.012, .008}, {.014, .013}, {.022, .013}, {.022, 0}}, 12);
		Shop::turn(m, Mat::Interior, back - S * .115 - Z * .035 + U * .01, U, {{0, 0}, {0, .036}, {.13, .036}, {.14, .030}, {.14, 0}}, 18); Shop::turn(m, Mat::Steel, back - S * .115 + Z * .012 + U * .02, U, {{0, 0}, {0, .018}, {.09, .018}, {.09, 0}}, 14);
		for (int s = -1; s <= 1; s += 2) { const Vec3 q = o + S * (.155 * s) - Z * .035; lump(Mat::Steel, q, Z, {.035, .040, .006}, .002); Shop::turn(m, Mat::Rubber, q + S * (.030 * s) - Z * .036, Z, {{0, .030}, {.012, .024}, {.022, .030}, {.030, .030}}, 16); Shop::bolt(m, q + S * (.030 * s) + Z * .006, Z, .007); }
		// Bellhousing.
		Shop::turn(m, Mat::Cast, back, U * -1, {{0, 0}, {0, .150}, {.014, .150}, {.020, .142}, {.110, .098}, {.125, .098}}, 28); for (int i = 0; i < 10; ++i) { const double a = 2 * kPi * (i + .5) / 10; Shop::bolt(m, back - U * .014 + (Z * std::cos(a) + S * std::sin(a)) * .143, U * -1, .004); }

		if (e.boost == Turbo || e.boost == TwinTurbo)
			for (int t = 0; t < (e.boost == TwinTurbo ? 2 : 1); ++t)
			{
				const Vec3 side = k0.side; const Vec3 q = o + side * .235 + Z * .135 + U * (e.boost == TwinTurbo ? (t ? -.15 : .13) : .02); turbo(q, U, side, e.boost == TwinTurbo ? .82 : 1.0);
				// Down to the collector, up to the filter, and out to the intercooler.
				Shop::pipe(m, Mat::Steel, {q - U * .03 - Z * .055, q - U * .03 - Z * .11, merge[0] + X * .02 + Z * .02}, .026, 14, 6);
				const Vec3 ic = P(c.nose - .24, (t ? -1 : 1) * .30, .27), intake = P(c.nose - .46, .36 - (t ? .16 : 0), .55); Shop::pipe(m, Mat::Interior, {q + U * .085, q + U * .14, (q + intake) * .5 + Z * .10, intake}, .029, 14, 7); if (t == 0) filter(intake, X);
				const Vec3 out = q + U * .055 + side * .03 - Z * .06; Shop::pipe(m, Mat::Rim, {out, out - Z * .05 + side * .01, P(c.nose - .42, ic.y * 1.25, .20), ic}, .023, 14, 7);
			}
		if (e.boost == Turbo || e.boost == TwinTurbo) { const Vec3 ic = P(c.nose - .24, -.33, .27), a = mouth + md * .055; Shop::pipe(m, Mat::Rim, {a, a + md * .05, P(c.nose - .40, -.40, .42), P(c.nose - .32, -.40, .29), ic}, .028, 14, 7); }
		if (e.boost == Blower) filterRun(mouth - U * .0, U * -1);
	}
	void filterRun(const Vec3& a, const Vec3& d) { const Vec3 f = P(std::min(c.nose - .46, e.x + e.half() + .22), .33, .56); Shop::pipe(m, Mat::Interior, {a, a + d * .045, a + d * .05 + S * .13 + Z * -.01, a + S * .225 - d * .10 + Z * -.05, f - X * .10, f}, .036, 16, 6); filter(f, X); }
	/** Pleated cone filter with its clamp. */
	void filter(const Vec3& at, const Vec3& d)
	{
		Shop::turn(m, Mat::Steel, at - d * .012, d, {{0, .042}, {.012, .042}, {.012, .039}}, 24); Shop::turn(m, Mat::Rubber, at, d, {{0, .040}, {0, .062}, {.014, .062}}, 24);
		const Vec3 x = (std::fabs(d.z) > .7 ? X : Z), a = (x - d * d.dot(x)).norm(), b = d.cross(a); MeshPart& p = m[Mat::KerbRed]; const int base = int(p.v.size()), n = 72;
		for (int i = 0; i <= n; ++i) { const double q = 2 * kPi * i / n, r = i & 1 ? .82 : 1; const Vec3 w = a * std::cos(q) + b * std::sin(q); p.add(at + d * .014 + w * (.060 * r), i, 0); p.add(at + d * .130 + w * (.044 * r), i, 1); }
		for (int i = 0; i < n; ++i) { const int q = base + 2 * i; p.tri(q, q + 2, q + 1); p.tri(q + 2, q + 3, q + 1); }
		Shop::turn(m, Mat::Rubber, at + d * .130, d, {{0, .046}, {.012, .046}, {.016, .040}, {.016, 0}}, 24);
	}
	/** Turbocharger: two snails on a common shaft, with wheels you can see into. */
	void turbo(const Vec3& q, const Vec3& ax, const Vec3& side, double s)
	{
		const Vec3 up = side.cross(ax).norm();
		auto snail = [&](const Vec3& at, Mat k, double R, double r0, double r1, double dir) { std::vector<Vec3> p; std::vector<double> r; for (int i = 0; i <= 28; ++i) { const double t = i / 28.0, a = dir * 2 * kPi * t; p.push_back(at + (up * std::cos(a) + side * std::sin(a)) * (R * (1 - .10 * t))); r.push_back(lerpd(r1, r0, t)); } CityKit::tube(m, k, p, r, 14); };
		snail(q + ax * (.050 * s), Mat::Cast, .050 * s, .008 * s, .026 * s, 1); snail(q - ax * (.040 * s), Mat::Disc, .046 * s, .010 * s, .027 * s, -1);
		Shop::turn(m, Mat::Cast, q + ax * (.030 * s), ax, {{0, 0}, {0, .055 * s}, {.020 * s, .055 * s}, {.034 * s, .036 * s}, {.060 * s, .036 * s}, {.060 * s, .031 * s}, {.022 * s, .031 * s}, {.022 * s, 0}}, 28);
		for (int i = 0; i < 12; ++i) { const double a = 2 * kPi * i / 12; const Vec3 r = up * std::cos(a) + side * std::sin(a), t = ax.cross(r); const Vec3 tw = (t + ax * .8).norm(); m.box(Mat::Rim, q + ax * (.062 * s) + r * (.018 * s), r, tw, r.cross(tw), {.011 * s, .007 * s, .0006}); } Shop::turn(m, Mat::Rim, q + ax * (.052 * s), ax, {{0, .008 * s}, {.018 * s, .006 * s}, {.024 * s, .004 * s}, {.026 * s, 0}}, 12);
		Shop::rod(m, Mat::Cast, q - ax * (.030 * s), q + ax * (.032 * s), .030 * s, 20); Shop::turn(m, Mat::Disc, q - ax * (.050 * s), ax * -1, {{0, .050 * s}, {.018 * s, .040 * s}, {.040 * s, .034 * s}, {.040 * s, .029 * s}, {.010 * s, .029 * s}, {.010 * s, 0}}, 28);
		for (int i = 0; i < 6; ++i) { const double a = 2 * kPi * i / 6; Shop::bolt(m, q + ax * (.050 * s) + (up * std::cos(a) + side * std::sin(a)) * (.046 * s), ax, .0032); }
		Shop::rod(m, Mat::Rim, q + ax * (.02 * s) + up * (.075 * s), q + ax * (.065 * s) + up * (.075 * s), .022 * s, 18); Shop::rod(m, Mat::Steel, q + ax * (.02 * s) + up * (.075 * s), q - ax * (.055 * s) + up * (.062 * s), .0028, 6); // wastegate actuator
		Shop::pipe(m, Mat::Steel, {q + up * .03, q + up * .06 - side * .02, q + up * .05 - side * .11}, .005, 8, 5); Shop::pipe(m, Mat::Steel, {q - up * .03, q - up * .07 - side * .03, q - up * .10 - side * .12}, .007, 8, 5); // oil feed and drain
	}

	void moving()
	{
		const Vec3 o = crank(); const double L = e.half(); const int n = e.per(), pins = n; static constexpr double kThrow = .043, kRod = .128;
		// Crank: main journals, webs with counterweights, pins.
		const double order4[4] = {0, 180, 180, 0}, order4x[4] = {0, 90, 270, 180}, order6[6] = {0, 120, 240, 240, 120, 0}, order5[5] = {0, 144, 288, 72, 216}, order3[3] = {0, 120, 240};
		auto angle = [&](int i) { return kPi / 180 * ((n == 4 ? (e.bank > 0 ? order4x[i] : order4[i]) : n == 6 ? order6[i] : n == 5 ? order5[i] : order3[i % 3]) + 25); };
		auto turnTo = [&](double a) { return Z * std::cos(a) + S * std::sin(a); };
		for (int i = 0; i <= pins; ++i) Shop::rod(m, Mat::Rim, o + U * ((i - .5 * n) * e.pitch - .012), o + U * ((i - .5 * n) * e.pitch + .012), .027, 20);
		for (int i = 0; i < pins; ++i)
		{
			const double u = (i - .5 * (n - 1)) * e.pitch; const Vec3 r = turnTo(angle(i)), pin = o + U * u + r * kThrow;
			Shop::rod(m, Mat::Rim, pin - U * (e.pitch * .30), pin + U * (e.pitch * .30), .0235, 18);
			for (int s = -1; s <= 1; s += 2) { const Vec3 w = o + U * (u + s * e.pitch * .32); Shop::block(m, Mat::Steel, w + r * .020, U, r.cross(U), r, {.0062, .032, .052}, .004); Shop::turn(m, Mat::Steel, w - r * .026 - U * .0062, U, {{0, 0}, {0, .054}, {.0124, .054}, {.0124, 0}}, 24); }
			for (int b = 0; b < e.banks(); ++b)
			{
				const Bank k = bankOf(b); const double off = e.bank > 0 ? (b ? -.011 : .011) : 0; const Vec3 big = pin + U * off; const double along = r.dot(k.up) * kThrow, acrossB = r.dot(k.side) * kThrow;
				const Vec3 small = o + U * (u + off) + k.up * (along + std::sqrt(kRod * kRod - acrossB * acrossB)); const Vec3 d = (small - big).norm(), w = d.cross(U);
				// Rod: big end with its cap bolts, I-section shank, small end.
				Shop::turn(m, Mat::Rim, big - U * .010, U, {{0, .024}, {0, .034}, {.020, .034}, {.020, .024}}, 24); for (int s = -1; s <= 1; s += 2) { Shop::block(m, Mat::Rim, big + w * (.033 * s), U, w * -1, d, {.009, .008, .022}, .003); Shop::bolt(m, big + w * (.033 * s) - d * .022, d * -1, .004); }
				Shop::block(m, Mat::Rim, (big + d * .030 + small - d * .012) * .5, U, d.cross(U), d, {.0035, .010, .5 * (kRod - .042)}, .001); for (int s = -1; s <= 1; s += 2) Shop::block(m, Mat::Rim, (big + d * .030 + small - d * .012) * .5 + w * (.010 * s), U, d.cross(U), d, {.0085, .0026, .5 * (kRod - .042)}, .001);
				Shop::turn(m, Mat::Rim, small - U * .011, U, {{0, .0115}, {0, .0165}, {.022, .0165}, {.022, .0115}}, 18); Shop::rod(m, Mat::Chrome, small - U * .032, small + U * .032, .0105, 14);
				// Piston: skirt, three ring grooves with their rings, dished crown.
				Shop::turn(m, Mat::Cast, small - k.up * .020, k.up, {{0, .037}, {0, .0425}, {.030, .0425}, {.030, .0390}, {.0325, .0390}, {.0325, .0425}, {.0365, .0425}, {.0365, .0390}, {.0390, .0390}, {.0390, .0425}, {.0430, .0425}, {.0430, .0390}, {.0452, .0390}, {.0452, .0425}, {.0520, .0425}, {.0535, .0410}, {.0535, .0300}, {.0500, .0240}, {.0500, 0}}, 32);
				for (double z : {.0302, .0367, .0432}) Shop::turn(m, Mat::Chrome, small - k.up * (.020 - z), k.up, {{0, .0390}, {0, .0432}, {.0020, .0432}, {.0020, .0390}}, 32);
			}
		}
		// Valve gear: two cams a bank, lobes, followers, springs and four valves a cylinder.
		for (int b = 0; b < e.banks(); ++b)
		{
			const Bank k = bankOf(b);
			for (int s = -1; s <= 1; s += 2)
			{
				const Vec3 axis = k.o + k.up * .318 + k.side * (.040 * s), lean = (k.up + k.side * (.24 * s)).norm();
				Shop::rod(m, Mat::Rim, axis - U * (L - .01), axis + U * (L + .012), .0105, 14); Shop::turn(m, Mat::Steel, axis + U * (L + .004), U, {{0, .012}, {0, .036}, {.010, .036}, {.010, .012}}, 28); for (int i = 0; i < 26; ++i) { const double a = 2 * kPi * i / 26; const Vec3 r = Z * std::cos(a) + S * std::sin(a); m.box(Mat::Steel, axis + U * (L + .009) + r * .0375, U, r.cross(U), r, {.004, .0022, .0026}); }
				for (int i = 0; i < n; ++i) for (int v = -1; v <= 1; v += 2)
				{
					const Vec3 at = axis + U * (bore(k, i) + .017 * v); const Vec3 r = turnTo(angle(i) * .5 + (s > 0 ? 1.9 : 0) + b); Shop::rod(m, Mat::Rim, at - U * .006, at + U * .006, .0165, 18); Shop::rod(m, Mat::Rim, at - U * .006 + r * .010, at + U * .006 + r * .010, .0105, 14);
					const Vec3 top = at - lean * .019, seat = top - lean * .088; Shop::turn(m, Mat::Steel, top - lean * .012, lean, {{0, .0125}, {.010, .0135}, {.012, .0135}, {.012, 0}}, 16);
					Shop::spring(m, Mat::Chrome, top - lean * .046, top - lean * .012, .0095, .0014, 5, 5); Shop::turn(m, Mat::Rim, seat, lean, {{0, 0}, {0, .0155}, {.0025, .0160}, {.010, .0045}, {.012, .0030}, {.084, .0030}}, 18);
				}
			}
			// Timing chain round both cam sprockets and the crank.
			const Vec3 f = U * (L + .009); Shop::belt(m, Mat::Interior, {{k.o + f, .026}, {k.o + k.up * .318 + k.side * .040 + f, .038}, {k.o + k.up * .318 - k.side * .040 + f, .038}}, U, .007);
		}
		Shop::turn(m, Mat::Steel, o + U * (L + .004), U, {{0, 0}, {0, .025}, {.010, .025}, {.010, 0}}, 20);
		// Flywheel with its starter ring, clutch cover with fingers.
		const Vec3 fw = o - U * (L + .022); Shop::turn(m, Mat::Steel, fw, U * -1, {{0, 0}, {0, .118}, {.014, .118}, {.014, .095}}, 40); for (int i = 0; i < 80; ++i) { const double a = 2 * kPi * i / 80; const Vec3 r = Z * std::cos(a) + S * std::sin(a); m.box(Mat::Steel, fw - U * .007 + r * .120, U, r.cross(U), r, {.006, .0024, .003}); }
		Shop::turn(m, Mat::Cast, fw - U * .014, U * -1, {{0, .100}, {.008, .100}, {.030, .078}, {.030, .040}}, 36); for (int i = 0; i < 18; ++i) { const double a = 2 * kPi * i / 18; const Vec3 r = Z * std::cos(a) + S * std::sin(a); m.box(Mat::Steel, fw - U * .043 + r * .040, U, r.cross(U), r, {.0012, .0048, .020}); }
	}

	/** One corner of the car: wishbones, upright, damper, steering or toe link, drive shaft, hose. */
	void corner(bool front, int s, bool driven)
	{
		const double wx = front ? c.front : c.rear, y = s, hz = .345, tk = c.track; auto Q = [&](double x, double yy, double z) { return P(wx + x, y * yy, z); }; const Vec3 out = Y * y;
		const Vec3 low = Q(0, tk - .165, .205), top = Q(-.012, tk - .195, .515);
		// Upright, hub flange and wheel bearing.
		Shop::block(m, Mat::Cast, Q(-.004, tk - .185, .36), X, Y, Z, {.030, .018, .150}, .008); Shop::block(m, Mat::Cast, Q(-.075, tk - .185, .30), X, Y, Z, {.060, .010, .020}, .006);
		Shop::turn(m, Mat::Cast, Q(0, tk - .215, hz), out, {{0, .034}, {0, .064}, {.045, .070}, {.062, .062}, {.062, 0}}, 28); Shop::turn(m, Mat::Steel, Q(0, tk - .150, hz), out, {{0, .070}, {.012, .070}, {.012, .032}, {.030, .032}, {.030, 0}}, 28);
		auto arm = [&](const Vec3& ball, double inner, double z, double spread, double r) {
			for (int k = -1; k <= 1; k += 2) { const Vec3 a = Q(spread * k, inner, z), d = (ball - a).norm(); Shop::rod(m, Mat::Steel, a, ball - d * .02, r, 14); Shop::turn(m, Mat::Rubber, a - X * .024, X, {{0, .007}, {0, .021}, {.048, .021}, {.048, .007}}, 18); Shop::turn(m, Mat::Steel, a - X * .020, X, {{0, .021}, {0, .026}, {.040, .026}, {.040, .021}}, 18); Shop::bolt(m, a + X * .024, X, .007); Shop::bolt(m, a - X * .024, X * -1, .007); }
			const Vec3 a = Q(spread * .42, lerpd(inner, tk - .17, .42), lerpd(z, ball.z + c.cg, .42)), b = Q(-spread * .42, lerpd(inner, tk - .17, .42), lerpd(z, ball.z + c.cg, .42)); Shop::rod(m, Mat::Steel, a, b, r * .7, 10);
			Shop::turn(m, Mat::Cast, ball - Z * .018, Z, {{0, 0}, {0, .020}, {.024, .022}, {.030, .014}, {.044, .010}, {.044, 0}}, 18); Shop::turn(m, Mat::Rubber, ball + Z * .006, Z, {{0, .020}, {.007, .017}, {.012, .019}, {.018, .011}}, 16);
		};
		arm(low, .335, .190, .155, .0125); arm(top, .400, .470, .120, .0095);
		// Coil-over: adjuster, body with its threaded perch, shaft, bump rubber, spring, top mount.
		const Vec3 foot = Q(front ? .030 : -.040, tk - .275, .225), crown = Q(front ? .010 : -.030, .470, front ? c.towerF : c.towerR), d = (crown - foot).norm(); const double l = (crown - foot).len();
		Shop::turn(m, Mat::Steel, foot - X * .018, X, {{0, .006}, {0, .017}, {.036, .017}, {.036, .006}}, 16); Shop::turn(m, Mat::Rim, foot, d, {{.012, .012}, {.030, .024}, {l * .56, .024}, {l * .56, .021}, {l * .58, .012}, {l * .58, 0}}, 22);
		for (int i = 0; i < 12; ++i) Shop::turn(m, Mat::Rim, foot + d * (l * .20 + .0060 * i), d, {{0, .0240}, {.0030, .0256}, {.0060, .0240}}, 18); Shop::rod(m, Mat::Chrome, foot + d * (l * .56), crown, .0085, 14); Shop::turn(m, Mat::BoardYellow, foot + d * (l * .84), d, {{0, .012}, {.004, .018}, {.018, .015}, {.024, .019}, {.040, .016}}, 16);
		Shop::turn(m, Mat::Cast, foot + d * (l * .33), d, {{0, .024}, {0, .044}, {.008, .044}, {.008, .024}}, 24); Shop::spring(m, Mat::Caliper, foot + d * (l * .33 + .012), foot + d * (l * .955), .038, .0062, 6.5, 10);
		Shop::turn(m, Mat::Cast, crown - d * .014, d, {{0, .010}, {0, .046}, {.012, .050}, {.022, .044}, {.026, .020}, {.026, 0}}, 24); for (int i = 0; i < 3; ++i) { const double a = 2 * kPi * i / 3; Shop::bolt(m, crown + d * .010 + (X * std::cos(a) + d.cross(X) * std::sin(a)) * .034, d, .0045); } Shop::turn(m, Mat::KerbRed, crown + d * .012, d, {{0, .009}, {.014, .009}, {.014, 0}}, 12);
		const Vec3 res = foot + d * (l * .20) - X * .055; Shop::rod(m, Mat::Rim, res, res + d * .13, .017, 16); Shop::pipe(m, Mat::Rubber, {res, res - d * .03 + X * .02, foot + d * .035}, .005, 8, 5); // remote reservoir
		// Steering arm and track rod, or toe link, with a bellows on the rack end.
		const Vec3 knuckle = Q(-.130, tk - .185, .300), rack = Q(-.130, .300, .285); Shop::rod(m, Mat::Steel, rack, knuckle, .0080, 12); Shop::turn(m, Mat::Steel, knuckle - Z * .014, Z, {{0, 0}, {0, .015}, {.024, .015}, {.030, .008}, {.036, .008}, {.036, 0}}, 14); Shop::rod(m, Mat::Rim, knuckle + (rack - knuckle).norm() * .03, knuckle + (rack - knuckle).norm() * .07, .0115, 6);
		if (front) Shop::bellows(m, Mat::Rubber, rack - out * .02, rack + (knuckle - rack).norm() * .10, .027, .014, 7);
		// Anti-roll bar end and drop link.
		const Vec3 lk = Q(.120, tk - .300, .235), barEnd = Q(.165, tk - .330, .400); Shop::rod(m, Mat::Steel, lk, barEnd, .0055, 10); for (const Vec3& q : {lk, barEnd}) m.ellipsoid(Mat::Interior, q, {.012, .012, .012}, 12);
		if (driven)
		{
			const Vec3 a = Q(front && e.across ? -.02 : 0, .155, .300), b = Q(0, tk - .235, hz), v = (b - a).norm(); const double w = (b - a).len(); Shop::rod(m, Mat::Steel, a + v * .05, b - v * .05, .0135, 14);
			Shop::bellows(m, Mat::Rubber, a + v * .02, a + v * .10, .044, .017, 5, 20); Shop::bellows(m, Mat::Rubber, b - v * .02, b - v * .11, .046, .017, 5, 20); Shop::turn(m, Mat::Steel, a - v * .015, v, {{0, 0}, {0, .048}, {.035, .048}, {.035, .040}}, 24); Shop::turn(m, Mat::Steel, a + v * (w - .03), v, {{0, .040}, {.012, .049}, {.05, .049}, {.05, 0}}, 24); Shop::turn(m, Mat::Steel, a + v * .097, v, {{0, .0175}, {.006, .0195}, {.012, .0175}}, 14);
		}
		// Brake pipe along the arm, then the flexible hose; wheel speed sensor lead.
		Shop::pipe(m, Mat::Copper, {Q(.18, .32, .24), Q(.10, .40, .26), Q(.06, .46, .33)}, .0030, 6, 6); Shop::pipe(m, Mat::Rubber, {Q(.06, .46, .33), Q(.075, .53, .40), Q(.075, tk - .23, .43), Q(.055, tk - .19, .40)}, .0065, 8, 6); Shop::turn(m, Mat::Rim, Q(.06, .455, .325), Vec3(0, y * .65, .76).norm(), {{0, 0}, {0, .009}, {.018, .009}, {.018, 0}}, 6);
		Shop::pipe(m, Mat::Rubber, {Q(-.02, tk - .20, .42), Q(-.05, .52, .45), Q(-.10, .43, .40), Q(-.17, .33, .30)}, .0028, 6, 6);
	}

	void running()
	{
		const double mid = .5 * (c.front + c.rear), nose = c.nose, tail = c.tail; const bool all = e.across; // the hatch drives all four
		// Floor, sills, tunnel, bulkheads and cross members.
		const double f0 = c.front - .46, f1 = c.rear + .46; Shop::block(m, Mat::Carbon, P(.5 * (f0 + f1), 0, .128), {.5 * (f0 - f1), .70, .006}, .003);
		for (int s = -1; s <= 1; s += 2) { Shop::block(m, Mat::Steel, P(.5 * (f0 + f1), .735 * s, .185), {.5 * (f0 - f1), .050, .058}, .010); for (int i = 0; i < 9; ++i) Shop::turn(m, Mat::Interior, P(lerpd(f1 + .08, f0 - .08, i / 8.0), .7855 * s, .185), Y * s, {{0, .022}, {.0006, .022}, {.0006, 0}}, 16); }
		for (int i = 0; i < 4; ++i) Shop::block(m, Mat::Steel, P(lerpd(f1 + .03, f0 - .03, i / 3.0), 0, .152), {.022, .69, .018}, .005);
		for (int a = 0; a < 2; ++a)
		{
			const double th = (a ? c.towerR : c.towerF) + .016, wx = a ? c.rear : c.front, dir = a ? -1 : 1, end = a ? tail + .22 : nose - .20;
			for (int s = -1; s <= 1; s += 2)
			{
				// Rails to the crash boxes, suspension towers, tie bars.
				Shop::block(m, Mat::Steel, P(.5 * (wx - dir * .46 + end), .365 * s, .400), {.5 * std::fabs(end - wx + dir * .46), .030, .045}, .008); Shop::block(m, Mat::Rim, P(end + dir * .035, .365 * s, .400), {.055, .040, .050}, .008); for (int i = 0; i < 4; ++i) Shop::block(m, Mat::Rim, P(end + dir * (.004 + .020 * i), .365 * s, .400), {.004, .044, .054}, .002);
				Shop::block(m, Mat::Steel, P(wx - dir * .13, .405 * s,  .5 * (.41 + th)), {.012, .045, .5 * (th - .41)}, .004); Shop::block(m, Mat::Steel, P(wx + dir * .13, .405 * s, .5 * (.41 + th)), {.012, .045, .5 * (th - .41)}, .004); Shop::block(m, Mat::Steel, P(wx, .445 * s, (a ? c.towerR : c.towerF) + .022), {.140, .068, .008}, .003); corner(a == 0, s, a == 1 || all);
				Shop::block(m, Mat::Steel, P(wx, .330 * s, .185), {.19, .030, .022}, .006);
			}
			for (double x : {-.17, .17}) Shop::block(m, Mat::Steel, P(wx + x, 0, .172), {.024, .330, .020}, .006);
			Shop::pipe(m, Mat::Steel, {P(wx + .165, -(c.track - .33), .400), P(wx + .195, -.42, .345), P(wx + .205, -.30, .235), P(wx + .205, .30, .235), P(wx + .195, .42, .345), P(wx + .165, c.track - .33, .400)}, .0100, 12, 5); for (int s = -1; s <= 1; s += 2) Shop::block(m, Mat::Rubber, P(wx + .205, .235 * s, .235), {.018, .016, .020}, .006);
			// Bumper beam with its foam.
			for (int i = 0; i < 10; ++i) { const double y0 = -.62 + .124 * i, y1 = y0 + .124; auto bx = [&](double y) { return end + dir * (.105 - .16 * y * y); }; const Vec3 p = P(bx(y0), y0, .420), q = P(bx(y1), y1, .420), ay = (q - p).norm(); Shop::block(m, Mat::Rim, (p + q) * .5, ay.cross(Z), ay, Z, {.020, .0635, .048}, .005); }
		}
		// Steering: rack, pinion and column with its joints.
		const double rx = c.front - .130; Shop::rod(m, Mat::Cast, P(rx, -.28, .285), P(rx, .28, .285), .024, 20); Shop::turn(m, Mat::Cast, P(rx, -.20, .270), Vec3(-.45, 0, .89).norm(), {{0, 0}, {0, .030}, {.075, .030}, {.085, .016}, {.085, 0}}, 18); Shop::rod(m, Mat::Interior, P(rx + .035, .02, .285), P(rx + .035, .20, .285), .036, 20);
		const Vec3 c0 = P(rx - .040, -.20, .350), c1 = P(rx - .20, -.29, .475), c2 = P(rx - .44, -.34, .64); Shop::rod(m, Mat::Steel, c0, c1, .0095, 12); Shop::rod(m, Mat::Steel, c1, c2, .0105, 12); for (const Vec3& q : {c0, c1}) { Shop::block(m, Mat::Steel, q, {.017, .010, .010}, .003); Shop::block(m, Mat::Steel, q, {.010, .017, .010}, .003); }
		// Radiator pack: core, tanks, fans, shroud, hoses; oil cooler behind the left duct; intercooler when boosted.
		const double rad = nose - .30; core(P(rad, 0, .380), .36, .150, .020); for (int s = -1; s <= 1; s += 2) Shop::block(m, Mat::Interior, P(rad, .385 * s, .380), {.026, .026, .160}, .010); Shop::turn(m, Mat::Interior, P(rad - .004, .385, .540), Z, {{0, .016}, {.010, .016}, {.012, .024}, {.024, .024}, {.024, 0}}, 12);
		for (int s = -1; s <= 1; s += 2)
		{
			const Vec3 f = P(rad - .046, .180 * s, .380); Shop::turn(m, Mat::Interior, f, X, {{-.022, .146}, {-.022, .152}, {.020, .152}, {.020, .142}, {-.022, .142}}, 36); Shop::turn(m, Mat::Interior, f, X * -1, {{-.016, .030}, {.022, .030}, {.026, .026}, {.026, 0}}, 20);
			for (int i = 0; i < 9; ++i) { const double a = 2 * kPi * i / 9; const Vec3 r = Y * std::cos(a) + Z * std::sin(a), t = X.cross(r), w = (t + X * .55).norm(); m.box(Mat::Interior, f + r * .083, r, w, r.cross(w), {.055, .021, .0014}); } 
			for (int i = 0; i < 4; ++i) { const double a = kPi * (.25 + .5 * i); const Vec3 r = Y * std::cos(a) + Z * std::sin(a); m.box(Mat::Interior, f - X * .026 + r * .085, r, X.cross(r), X, {.060, .004, .003}); }
		}
		core(P(rad - .02, .64, .30), .070, .080, .018); if (e.boost == Turbo || e.boost == TwinTurbo) { core(P(nose - .24, 0, .27), .28, .060, .028); for (int s = -1; s <= 1; s += 2) Shop::block(m, Mat::Rim, P(nose - .24, .305 * s, .27), {.030, .028, .064}, .014); }
		const Vec3 o = crank(); const Vec3 w0 = o + U * (e.half() + .02) + Z * .17, w1 = o + U * (e.half() + .02) + S * .07 - Z * .03;
		if (!e.rear) { Shop::pipe(m, Mat::Rubber, {P(rad - .02, .385, .50), P(rad - .10, .40, .52), (w0 + P(rad - .10, .30, .54)) * .5, w0}, .0185, 14, 6); Shop::pipe(m, Mat::Rubber, {P(rad - .02, -.385, .27), P(rad - .10, -.38, .25), (w1 + P(rad - .10, -.25, .22)) * .5, w1}, .0185, 14, 6); }
		else for (int s = -1; s <= 1; s += 2) Shop::pipe(m, Mat::Rim, {P(rad - .02, .385 * s, s > 0 ? .50 : .27), P(rad - .10, .33 * s, .25), P(c.front - .30, .27 * s, .155), P(mid, .27 * s, .150), P(e.x + e.half() + .16, .24 * s, .170), (s > 0 ? w0 : w1) + X * .06, s > 0 ? w0 : w1}, .0175, 14, 6);

		// Gearbox and final drive.
		const Vec3 bell = o - U * (e.half() + .125);
		if (e.across)
		{
			gearcase(bell - U * .015, U * -1, .23, .088); diffcase(P(c.front - .02, 0, .300)); diffcase(P(c.rear, 0, .300)); prop(P(c.front - .13, 0, .285), P(c.rear + .13, 0, .285));
		}
		else if (e.rear)
		{
			const double dx = c.rear, from = bell.x, d = dx > from ? 1 : -1; const double len = std::max(.34, std::fabs(dx - from) + .16); gearcase(P(from, 0, crankZ(e)), X * d, len, .098); diffcase(P(dx, 0, .300));
		}
		else { prop(bell, P(c.rear + .52, 0, .272)); gearcase(P(c.rear + .52, 0, .272), X * -1, .40, .096); diffcase(P(c.rear, 0, .300)); }

		// Exhaust: from each collector to a catalyst, resonator, muffler and tail pipes.
		for (int s = -1; s <= 1; s += 2)
		{
			const Bank k = bankOf(e.banks() == 2 && s * S.y < 0 ? 1 : 0); const double L = e.half(); Vec3 j = (e.bank > 80 ? k.o + k.up * .20 + k.side * .165 : k.o + k.up * .06 + k.side * .185) - X * (e.across ? .265 : L * .55 + .165); if (e.across) j.z = -c.cg + .20;
			const Vec3 tip = P(tail + .15, .30 * s, .400), box = P(tail + .36, .30 * s, .360);
			if (e.rear) { Shop::pipe(m, Mat::Steel, {j, j - X * .05, box + X * .22 + Y * (.02 * s), box + X * .10}, .029, 16, 6); }
			else
			{
				if (e.banks() == 1 && s < 0) { Shop::pipe(m, Mat::Steel, {P(c.front - 1.02, .15, .175), P(c.front - 1.10, .02, .172), P(c.front - 1.22, -.15, .175)}, .027, 14, 6); }
				const Vec3 a = e.banks() == 1 && s < 0 ? P(c.front - 1.22, -.15, .175) : P(c.front - .72, .15 * s, .175); if (e.banks() == 2 || s > 0) { Shop::pipe(m, Mat::Steel, {j, j - X * .05, a + X * .10, a}, .027, 16, 6); can(a, X * -1, .17, .052, Mat::Rim); Shop::pipe(m, Mat::Steel, {a - X * .17, P(mid, .15 * s, .175)}, .027, 14, 2); } else Shop::pipe(m, Mat::Steel, {a, P(mid, -.15, .175)}, .027, 14, 2);
				can(P(mid, .15 * s, .175), X * -1, .26, .046, Mat::Steel); Shop::pipe(m, Mat::Steel, {P(mid - .26, .15 * s, .175), P(c.rear + .50, .17 * s, .172), P(c.rear + .20, .235 * s, .165), P(c.rear - .05, .235 * s, .165), P(c.rear - .28, .28 * s, .27), box + X * .10}, .027, 16, 6);
			}
			Shop::block(m, Mat::Steel, box, {.105, .150, .062}, .040); for (int i = 0; i < 3; ++i) Shop::block(m, Mat::Steel, box + X * (.055 * (i - 1)), {.005, .1525, .0645}, .036); Shop::pipe(m, Mat::Steel, {box - X * .10, box - X * .14 + Z * .012, tip}, .032, 16, 5);
			for (int i = -1; i <= 1; i += 2) { Shop::pipe(m, Mat::Rubber, {box + X * (.06 * i) + Z * .062, box + X * (.06 * i) + Z * .095 + Y * .012, box + X * (.06 * i) + Z * .12}, .007, 8, 4); }
		}

		// Fuel cell with straps, pump, filler neck; battery; fluids; brake servo; fuses; nitrous.
		const double tx = e.rear ? c.front - .32 : c.rear + .28; const double th = e.rear ? .085 : .060; Shop::block(m, Mat::Interior, P(tx, 0, .235), {.135, .235, th}, .025); for (int s = -1; s <= 1; s += 2) Shop::block(m, Mat::Steel, P(tx, .13 * s, .235), {.138, .013, th + .003}, .024); Shop::turn(m, Mat::Rim, P(tx, 0, .235 + th), Z, {{0, .046}, {.006, .046}, {.006, .020}, {.018, .020}, {.018, 0}}, 24); for (int i = 0; i < 8; ++i) { const double a = 2 * kPi * i / 8; Shop::bolt(m, P(tx + .038 * std::cos(a), .038 * std::sin(a), .241 + th), Z, .0030); }
		Shop::pipe(m, Mat::Interior, {P(tx, .20, .235 + th), P(tx - .03, .32, .40), P(c.rear + (e.rear ? 1.2 : -.02), .47, .60)}, .024, 14, 6);
		for (int i = 0; i < 2; ++i) Shop::pipe(m, i ? Mat::KerbRed : Mat::Copper, {P(tx, .06 + .02 * i, .24 + th), P(tx + (e.rear ? -.2 : .2), .10 + .02 * i, .165), P(mid, .10 + .02 * i, .150), P(e.x - (e.rear ? -.30 : .34), .12 + .02 * i, .175), o + S * .10 + Z * .16}, .0045, 8, 6);
		const double bx = e.rear ? c.front + .27 : c.front - .28, by = e.rear ? -.20 : -.47; // under the bonnet
		Shop::block(m, Mat::Interior, P(bx, by, .50), {.085, .060, .075}, .006); Shop::block(m, Mat::Rubber, P(bx, by, .578), {.087, .062, .006}, .003); for (int s = -1; s <= 1; s += 2) { Shop::turn(m, Mat::Steel, P(bx + .055 * s, by, .584), Z, {{0, .008}, {.014, .007}, {.014, 0}}, 12); Shop::block(m, s > 0 ? Mat::KerbRed : Mat::Interior, P(bx + .055 * s, by, .594), {.015, .012, .006}, .003); Shop::pipe(m, s > 0 ? Mat::KerbRed : Mat::Rubber, {P(bx + .055 * s, by + .012, .594), P(bx + .055 * s, by + .06, .585), P(bx + .03 * s, by + .08, .46), P(bx, by + .10, .30)}, .0065, 8, 6); }
		const double sx = c.front - .40; Shop::turn(m, Mat::Interior, P(sx - .02, -.34, .60), X, {{0, 0}, {0, .098}, {.016, .108}, {.034, .098}, {.060, .050}, {.060, 0}}, 32); Shop::rod(m, Mat::Cast, P(sx + .04, -.34, .60), P(sx + .17, -.34, .60), .020, 16); Shop::block(m, Mat::LitPlastic, P(sx + .11, -.34, .648), {.050, .026, .022}, .010); Shop::turn(m, Mat::BoardYellow, P(sx + .11, -.34, .670), Z, {{0, .018}, {.012, .018}, {.012, 0}}, 12);
		for (int i = 0; i < 4; ++i) Shop::pipe(m, Mat::Copper, {P(sx + .06 + .025 * i, -.32, .60), P(sx + .06 + .025 * i, -.30, .56), P(sx + .02, -.27 + .01 * i, .40), P(sx, -.24 + .012 * i, .20), P(i < 2 ? c.front + .10 : mid, -.22 + .012 * i, .150), P((i < 2 ? c.front : c.rear) + .18, (i & 1 ? .32 : -.32), .24)}, .0030, 6, 6);
		Shop::block(m, Mat::LitPlastic, P(sx + .02, .42, .56), {.075, .055, .070}, .018); Shop::turn(m, Mat::BoardBlue, P(sx + .02, .42, .628), Z, {{0, .020}, {.014, .020}, {.014, 0}}, 12); Shop::block(m, Mat::Interior, P(sx + .02, .30, .600), {.080, .042, .026}, .006); for (int i = 0; i < 8; ++i) Shop::block(m, i % 3 ? Mat::KerbRed : Mat::BoardYellow, P(sx - .045 + .018 * i, .30, .628), {.006, .012, .005}, .001);
		const Vec3 n0 = P(e.rear ? c.front + .30 : c.rear - .30, e.rear ? .18 : .10, e.rear ? .50 : .46); Shop::turn(m, Mat::BoardBlue, n0 - Y * .20, Y, {{0, 0}, {0, .040}, {.012, .056}, {.30, .056}, {.335, .030}, {.35, .018}, {.35, 0}}, 28); Shop::turn(m, Mat::Rim, n0 + Y * .15, Y, {{0, .017}, {.030, .017}, {.030, .010}, {.045, .010}, {.045, 0}}, 14); Shop::turn(m, Mat::KerbRed, n0 + Y * .165, X, {{0, .006}, {.026, .006}, {.026, .017}, {.036, .017}, {.036, 0}}, 14); for (double y : {-.12, .05}) Shop::turn(m, Mat::Steel, n0 + Y * y, Y, {{0, .0565}, {0, .0590}, {.016, .0590}, {.016, .0565}}, 28);
		Shop::pipe(m, Mat::Steel, {n0 + Y * .195, P(n0.x + (e.rear ? -.1 : .1), .30, .30), P(mid, .19, .150), o + S * .12 + Z * .10}, .0042, 8, 6);
		// Main loom down the sill, split conduit with its clips, and the engine computer.
		Shop::pipe(m, Mat::Interior, {P(sx + .02, .34, .585), P(sx - .02, .45, .40), P(f0 - .06, .60, .160), P(mid, .62, .152), P(f1 + .06, .60, .160), P(c.rear + .16, .47, .40), P(tail + .30, .46, .50), P(tail + .24, .20, .52), P(tail + .24, -.46, .52)}, .0100, 10, 7); for (int i = 0; i < 7; ++i) Shop::block(m, Mat::Steel, P(lerpd(f1 + .14, f0 - .14, i / 6.0), .62, .152), {.006, .015, .013}, .002);
		Shop::block(m, Mat::Rim, P(sx - .055, .10, .56), {.012, .085, .060}, .004); for (int i = 0; i < 9; ++i) Shop::block(m, Mat::Rim, P(sx - .040, .10 - .068 + .017 * i, .56), {.006, .0022, .052}, .001);
	}
	/** Radiator core: rows of flat tubes with folded fins between. */
	void core(const Vec3& at, double hy, double hz, double hx)
	{
		const int rows = std::max(4, int(hz / .0085)); for (int i = 0; i <= rows; ++i) m.box(Mat::Rim, at + Z * (hz * (2.0 * i / rows - 1)), {hx, hy, .0016});
		const int fins = std::max(8, int(hy / .0045)); for (int i = 0; i <= fins; ++i) m.box(Mat::Cast, at + Y * (hy * (2.0 * i / fins - 1)), {hx * .85, .0004, hz});
		for (int s = -1; s <= 1; s += 2) m.box(Mat::Cast, at + Z * ((hz + .006) * s), {hx + .002, hy, .005});
	}
	void gearcase(const Vec3& a, const Vec3& d, double l, double r)
	{
		Shop::turn(m, Mat::Cast, a, d, {{0, 0}, {0, r}, {.012, r}, {.012, r * .92}, {l * .55, r * .86}, {l * .55, r * .96}, {l * .55 + .014, r * .96}, {l * .55 + .014, r * .80}, {l * .94, r * .66}, {l, r * .50}, {l, 0}}, 28);
		const Vec3 x = d.cross(Z).norm(); for (int i = 0; i < 12; ++i) { const double q = 2 * kPi * i / 12; const Vec3 w = Z * std::cos(q) + x * std::sin(q); m.box(Mat::Cast, a + d * (l * .29) + w * (r * .92), d, w.cross(d), w, {l * .25, .0024, .006}); if (i % 2) Shop::bolt(m, a + d * (l * .55 + .014) + w * (r * .89), d, .0038); }
		Shop::block(m, Mat::Interior, a + d * (l * .34) + Z * (r * .98), d, Z.cross(d), Z, {.055, .038, .014}, .005); for (int i = 0; i < 3; ++i) Shop::rod(m, Mat::Steel, a + d * (l * .34 - .03 + .03 * i) + Z * (r + .012), a + d * (l * .34 - .03 + .03 * i) + Z * (r + .034), .007, 10); Shop::pipe(m, Mat::Rubber, {a + d * (l * .34) + Z * (r + .034), a + d * (l * .2) + Z * (r + .05) + x * .04, a + x * (r + .01) + Z * .04}, .004, 6, 5);
		Shop::bolt(m, a + d * (l * .4) - Z * (r * .90), Z * -1, .008);
	}
	void diffcase(const Vec3& at)
	{
		m.ellipsoid(Mat::Cast, at, {.105, .092, .088}, 24); for (int i = 0; i < 9; ++i) Shop::turn(m, Mat::Cast, at + Y * (.018 * (i - 4) - .0018), Y, {{0, .060}, {0, .100 - .0012 * (i - 4) * (i - 4)}, {.0036, .100 - .0012 * (i - 4) * (i - 4)}, {.0036, .060}}, 24);
		for (int s = -1; s <= 1; s += 2) { Shop::turn(m, Mat::Cast, at + Y * (.080 * s), Y * s, {{0, .062}, {.026, .058}, {.026, .050}, {.050, .046}, {.050, 0}}, 24); for (int i = 0; i < 6; ++i) { const double a = 2 * kPi * i / 6; Shop::bolt(m, at + Y * (.106 * s) + (X * std::cos(a) + Z * std::sin(a)) * .054, Y * s, .0035); } }
	}
	void prop(const Vec3& a, const Vec3& b)
	{
		const double l = (b - a).len(); const Vec3 d = (b - a) * (1 / l); Shop::turn(m, Mat::Carbon, a, d, {{.045, 0}, {.045, .034}, {l - .045, .034}, {l - .045, 0}}, 24);
		for (int e2 = 0; e2 < 2; ++e2) { const Vec3 q = e2 ? b : a, n = e2 ? d * -1 : d; Shop::turn(m, Mat::Steel, q, n, {{0, 0}, {0, .046}, {.010, .046}, {.010, .028}, {.050, .030}, {.060, .036}, {.070, .036}}, 24); for (int i = 0; i < 4; ++i) { const double w = kPi * (.25 + .5 * i); Shop::bolt(m, q + n * .010 + (Y * std::cos(w) + d.cross(Y) * std::sin(w)) * .038, n, .0045); } }
	}
	void can(const Vec3& a, const Vec3& d, double l, double r, Mat k) { Shop::turn(m, k, a, d, {{0, .027}, {.028, r}, {l - .028, r}, {l, .027}}, 24); for (double t : {.030, l - .034}) Shop::turn(m, Mat::Steel, a + d * t, d, {{0, r}, {0, r + .003}, {.005, r + .003}, {.005, r}}, 24); }

public:
	/** Floor, suspension, steering, gearbox, exhaust, cooling, fuel, pipes and wiring. */
	static Mesh chassis(const Fit& fit, int model) { Mesh m; CarParts(m, fit, engine(model)).running(); m.finish(); return m; }
	/** The engine as you see it. */
	static Mesh motor(const Fit& fit, int model) { Mesh m; CarParts(m, fit, engine(model)).outside(); m.finish(); return m; }
	/** Crank, rods, pistons, cams, valves, chain, flywheel and clutch. */
	static Mesh internals(const Fit& fit, int model) { Mesh m; CarParts(m, fit, engine(model)).moving(); m.finish(); return m; }
};
} // namespace apex
