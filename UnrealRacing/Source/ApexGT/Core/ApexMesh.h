// Procedural geometry: GT car, wheels, circuit, terrain and trackside scenery.
// Output is plain triangle lists grouped by material. Winding: cross(b-a, c-a) points
// outward in component maths (the Unreal wrapper flips it to Unreal's convention).
#pragma once
#include "ApexTrack.h"
#include <functional>

namespace apex
{
enum class Mat : uint8_t
{
	Paint, Accent, Carbon, Glass, HeadLight, TailLight, Rim, Rubber, Disc, Caliper,
	Asphalt, WhiteLine, KerbRed, Grass, Gravel, Concrete, Steel, Foliage, Bark,
	Seat, Building, Window, BoardBlue, BoardYellow, TyreWall,
	Sidewalk, Sand, Rock, Water, PastelPink, PastelMint, PastelCream, NeonPink, NeonCyan, LampGlow, LitWindow, Cactus,
	Count
};
constexpr int kMatCount = int(Mat::Count);

struct MeshPart
{
	std::vector<Vec3> v, n;
	std::vector<double> uv; // pairs
	std::vector<double> shade; // per-vertex darkening, 0..1; empty means none
	std::vector<int> idx;
	int add(const Vec3& p, double u, double w) { v.push_back(p); uv.push_back(u); uv.push_back(w); return int(v.size()) - 1; }
	void tri(int a, int b, int c) { idx.push_back(a); idx.push_back(b); idx.push_back(c); }
};

struct Mesh
{
	MeshPart part[kMatCount];
	MeshPart& operator[](Mat m) { return part[int(m)]; }

	/** Flat quad, corners counter-clockwise seen from outside in component maths. */
	void quad(Mat m, const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d)
	{
		MeshPart& p = (*this)[m];
		const double w = (b - a).len(), h = (d - a).len();
		const int i = p.add(a, 0, 0);
		p.add(b, w, 0); p.add(c, w, h); p.add(d, 0, h);
		p.tri(i, i + 1, i + 2); p.tri(i, i + 2, i + 3);
	}
	/** Oriented box from centre, axes (unit, right-handed in component maths) and half sizes. */
	void box(Mat m, const Vec3& c, const Vec3& ax, const Vec3& ay, const Vec3& az, const Vec3& h)
	{
		const Vec3 x = ax * h.x, y = ay * h.y, z = az * h.z;
		quad(m, c - x - y + z, c + x - y + z, c + x + y + z, c - x + y + z);
		quad(m, c - x + y - z, c + x + y - z, c + x - y - z, c - x - y - z);
		quad(m, c + x - y - z, c + x + y - z, c + x + y + z, c + x - y + z);
		quad(m, c - x + y - z, c - x - y - z, c - x - y + z, c - x + y + z);
		quad(m, c + x + y - z, c - x + y - z, c - x + y + z, c + x + y + z);
		quad(m, c - x - y - z, c + x - y - z, c + x - y + z, c - x - y + z);
	}
	void box(Mat m, const Vec3& c, const Vec3& h) { box(m, c, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, h); }

	/** Surface of revolution about the Y axis through `c`. Profile: (y, radius), solid on the left walking +y. */
	void lathe(Mat m, const Vec3& c, const std::vector<std::pair<double, double>>& prof, int seg, double a0 = 0, double a1 = 2 * kPi)
	{
		MeshPart& p = (*this)[m];
		const int base = int(p.v.size()), k = int(prof.size());
		for (int i = 0; i <= seg; ++i)
		{
			const double a = lerpd(a0, a1, double(i) / seg);
			for (int j = 0; j < k; ++j)
				p.add(c + Vec3(std::cos(a) * prof[size_t(j)].second, prof[size_t(j)].first, std::sin(a) * prof[size_t(j)].second), 4.0 * i / seg, prof[size_t(j)].first);
		}
		for (int i = 0; i < seg; ++i)
			for (int j = 0; j + 1 < k; ++j)
			{
				const int q = base + i * k + j;
				p.tri(q, q + 1, q + k); p.tri(q + 1, q + k + 1, q + k);
			}
	}
	void ellipsoid(Mat m, const Vec3& c, const Vec3& r, int seg = 14)
	{
		MeshPart& p = (*this)[m];
		const int base = int(p.v.size()), rows = seg / 2;
		for (int i = 0; i <= rows; ++i)
			for (int j = 0; j <= seg; ++j)
			{
				const double t = kPi * i / rows, a = 2 * kPi * j / seg;
				p.add(c + Vec3(r.x * std::sin(t) * std::cos(a), r.y * std::sin(t) * std::sin(a), r.z * std::cos(t)), double(j) / seg, double(i) / rows);
			}
		for (int i = 0; i < rows; ++i)
			for (int j = 0; j < seg; ++j)
			{
				const int q = base + i * (seg + 1) + j;
				p.tri(q, q + seg + 1, q + 1); p.tri(q + 1, q + seg + 1, q + seg + 2);
			}
	}
	/**
	 * Smooth-shaded grid with a material per triangle. pos() is evaluated at fractional
	 * coordinates too: triangles straddling a material edge are split `refine` times, so
	 * livery lines, glass edges and wheel arches come out crisp without a dense base grid.
	 */
	void grid(int nu, int nv, const std::function<Vec3(double, double)>& pos, const std::function<Mat(const Vec3&)>& mat, bool flip = false, int refine = 0)
	{
		struct Node { double u, v; Vec3 p, n; int base; };
		const size_t total = size_t(nu) * size_t(nv);
		std::vector<Node> pts(total);
		for (int i = 0; i < nu; ++i) for (int j = 0; j < nv; ++j)
			pts[size_t(i * nv + j)] = {double(i), double(j), pos(i, j), Vec3(), i * nv + j};
		auto each = [&](const std::function<void(size_t, size_t, size_t)>& f) {
			for (int i = 0; i + 1 < nu; ++i) for (int j = 0; j + 1 < nv; ++j)
			{
				const size_t q = size_t(i * nv + j), w = size_t(nv);
				if (flip) { f(q, q + 1, q + w); f(q + 1, q + w + 1, q + w); }
				else { f(q, q + w, q + 1); f(q + 1, q + w, q + w + 1); }
			}
		};
		each([&](size_t a, size_t b, size_t c) {
			const Vec3 n = (pts[b].p - pts[a].p).cross(pts[c].p - pts[a].p);
			pts[a].n += n; pts[b].n += n; pts[c].n += n;
		});
		for (Node& k : pts) k.n = k.n.norm();
		std::vector<int> map(total * size_t(kMatCount), -1);
		auto emit = [&](Mat m, const Node& k) {
			MeshPart& p = (*this)[m];
			int* slot = k.base >= 0 ? &map[size_t(m) * total + size_t(k.base)] : nullptr;
			if (slot && *slot >= 0) return *slot;
			const int id = p.add(k.p, k.p.x, k.p.y);
			p.n.resize(p.v.size());
			p.n[size_t(id)] = k.n;
			if (slot) *slot = id;
			return id;
		};
		std::function<void(const Node&, const Node&, const Node&, int)> put = [&](const Node& a, const Node& b, const Node& c, int depth) {
			const Mat m = mat((a.p + b.p + c.p) * (1.0 / 3.0));
			if (depth > 0 && (mat(a.p) != m || mat(b.p) != m || mat(c.p) != m))
			{
				auto midp = [&](const Node& x, const Node& y) {
					const double u = .5 * (x.u + y.u), v = .5 * (x.v + y.v);
					// Only move edges the neighbouring triangle is certain to split too, or cracks open up.
					const bool shared = mat(x.p) != mat(y.p);
					return Node{u, v, shared ? pos(u, v) : (x.p + y.p) * 0.5, (x.n + y.n).norm(), -1};
				};
				const Node ab = midp(a, b), bc = midp(b, c), ca = midp(c, a);
				put(a, ab, ca, depth - 1); put(ab, b, bc, depth - 1); put(ca, bc, c, depth - 1); put(ab, bc, ca, depth - 1);
				return;
			}
			const int i0 = emit(m, a), i1 = emit(m, b), i2 = emit(m, c);
			(*this)[m].tri(i0, i1, i2);
		};
		each([&](size_t a, size_t b, size_t c) { put(pts[a], pts[b], pts[c], refine); });
	}
	/** Fill in any normals not set by grid(). */
	void finish()
	{
		for (MeshPart& p : part)
		{
			std::vector<Vec3> acc(p.v.size());
			for (size_t i = 0; i + 2 < p.idx.size(); i += 3)
			{
				const size_t a = size_t(p.idx[i]), b = size_t(p.idx[i + 1]), c = size_t(p.idx[i + 2]);
				const Vec3 n = (p.v[b] - p.v[a]).cross(p.v[c] - p.v[a]);
				acc[a] += n; acc[b] += n; acc[c] += n;
			}
			p.n.resize(p.v.size());
			for (size_t i = 0; i < p.v.size(); ++i)
				if (p.n[i].len() < 0.5) { p.n[i] = acc[i].norm(); if (p.n[i].len() < 0.5) p.n[i] = Vec3(0, 0, 1); }
		}
	}
	size_t triangles() const { size_t t = 0; for (const MeshPart& p : part) t += p.idx.size() / 3; return t; }
	/** Mirror left-right (used for left-hand wheels). */
	void mirrorY()
	{
		for (MeshPart& p : part)
		{
			for (Vec3& q : p.v) q.y = -q.y;
			for (Vec3& q : p.n) q.y = -q.y;
			for (size_t i = 0; i + 2 < p.idx.size(); i += 3) std::swap(p.idx[i + 1], p.idx[i + 2]);
		}
	}
};

// ---------------------------------------------------------------------------------------
// Car. Origin is the centre of mass, matching Vehicle; heights below are above ground.
// ---------------------------------------------------------------------------------------
class CarMesh
{
	static double keys(double x, std::initializer_list<std::pair<double, double>> k)
	{
		// Smooth monotone-ish interpolation through descending-x keys.
		auto it = k.begin();
		if (x >= it->first) return it->second;
		for (auto nx = it + 1; nx != k.end(); it = nx, ++nx)
			if (x >= nx->first)
			{
				const double t = (it->first - x) / (it->first - nx->first);
				return lerpd(it->second, nx->second, 0.5 * t + 0.5 * smooth01(t));
			}
		return it->second;
	}
	static double sgnPow(double v, double e) { return signd(v) * std::pow(std::fabs(v), e); }

public:
	static constexpr double kNose = 2.36, kTail = -2.30;

	static double halfWidth(double x) { return keys(x, {{2.36, .62}, {2.31, .78}, {2.18, .90}, {1.90, .965}, {1.44, .985}, {.75, .955}, {-.35, .955}, {-1.20, 1.0}, {-1.9, .985}, {-2.30, .93}}); }
	static double deck(double x) { return keys(x, {{2.36, .37}, {2.29, .46}, {2.10, .56}, {1.75, .655}, {1.20, .765}, {.70, .85}, {0, .875}, {-1.1, .895}, {-1.8, .89}, {-2.30, .83}}); }
	static double roof(double x) { return keys(x, {{1.02, .80}, {.35, 1.12}, {-.05, 1.235}, {-.45, 1.245}, {-1.0, 1.15}, {-1.6, .98}, {-2.0, .89}}); }

	static Mesh body(const VehicleParams& p)
	{
		Mesh m;
		const double cg = p.cgHeight, fx = p.cgToFront(), rx = -p.cgToRear(), axleZ = p.wheelRadius;
		const double archR = p.wheelRadius + 0.045;
		auto drop = [&](Vec3 v) { v.z -= cg; return v; };

		// Lower body: superellipse sections with fender swells and recessed wheel wells.
		const int NX = 171, NT = 81;
		// Equal-arc-length parameterisation: a plain angle sweep starves the flanks.
		std::vector<double> angle;
		{
			const int fine = 20000;
			std::vector<double> len(size_t(fine) + 1, 0.0);
			auto pt = [&](int k) { const double a = -0.5 * kPi + 2 * kPi * k / fine; return Vec3(sgnPow(std::cos(a), 0.42), 0.55 * sgnPow(std::sin(a), 0.50), 0); };
			for (int k = 1; k <= fine; ++k) len[size_t(k)] = len[size_t(k - 1)] + (pt(k) - pt(k - 1)).len();
			for (int j = 0, k = 0; j < NT; ++j)
			{
				while (k < fine && len[size_t(k)] < len.back() * j / (NT - 1)) ++k;
				angle.push_back(-0.5 * kPi + 2 * kPi * k / fine);
			}
		}
		auto section = [&](double i, double j) {
			const double x = lerpd(kNose, kTail, i / double(NX - 1));
			const int j0 = std::min(NT - 2, int(j));
			const double a = lerpd(angle[size_t(j0)], angle[size_t(j0 + 1)], j - j0); // starts underneath
			const double hw = halfWidth(x), top = deck(x);
			const double bot = keys(x, {{2.36, .17}, {2.2, .085}, {-1.6, .085}, {-2.30, .27}});
			const double mid = 0.5 * (top + bot), hh = 0.5 * (top - bot);
			const double c = std::cos(a), s = std::sin(a);
			double y = hw * sgnPow(c, 0.42), z = mid + hh * sgnPow(s, 0.50);
			const double ay = std::fabs(y);
			// Fender crowns.
			const double crown = std::exp(-std::pow((ay - 0.80) / 0.17, 2));
			const double upper = saturate((z - mid) / hh);
			z += upper * crown * (0.115 * std::exp(-std::pow((x - fx) / 0.42, 2)) + 0.075 * std::exp(-std::pow((x - rx) / 0.50, 2)));
			// Waist: pull the flank in behind the front wheel and along the door.
			y -= signd(y) * 0.055 * std::exp(-std::pow((x - 0.45) / 0.42, 2)) * saturate(1.0 - std::fabs(z - 0.42) / 0.30) * saturate((ay - .5) / .3);
			// Tuck the sill under.
			y -= signd(y) * 0.05 * saturate((0.30 - z) / 0.2) * saturate((ay - .6) / .3);
			for (double wx : {fx, rx})
			{
				const double r = std::sqrt((x - wx) * (x - wx) + (z - axleZ) * (z - axleZ));
				if (r < archR && std::fabs(y) > 0.60) y = signd(y) * 0.60;
			}
			return drop({x, y, z});
		};
		m.grid(NX, NT, section, [&](const Vec3& q) {
			const double z = q.z + cg, ay = std::fabs(q.y), x = q.x;
			for (double wx : {fx, rx})
				if (std::sqrt((x - wx) * (x - wx) + (z - axleZ) * (z - axleZ)) < archR + 0.004 && ay < 0.94 && z < axleZ + archR && ay > 0.3 && z < deck(x) - 0.03) return Mat::Carbon;
			if (z < 0.16) return Mat::Carbon;
			if (x > 2.02 && z < 0.34 && ay < 0.62) return Mat::Carbon;                          // front intake
			if (x > 1.42 && x < 1.72 && ay < 0.44 && z > deck(x) - 0.05) return Mat::Carbon;     // bonnet radiator exit
			if (x > 1.93 && x < 2.13 && ay > 0.56 && ay < 0.83 && z > 0.46)
			{
				// Smoked lens over two projectors and a running-light blade.
				for (double cy : {0.635, 0.755}) if (std::hypot(x - 2.035, ay - cy) < 0.038) return Mat::HeadLight;
				return x > 2.095 && x < 2.108 ? Mat::HeadLight : Mat::Glass;
			}
			// Shut lines: doors, bonnet, front bumper, rear deck.
			const double gap = 0.0045;
			if (ay > 0.6 && z > 0.20 && z < 0.80 && (std::fabs(x - 0.50) < gap || std::fabs(x + 0.68 + 0.10 * (z - 0.5)) < gap)) return Mat::Rubber;
			if (z > 0.6 && ay < 0.60 && (std::fabs(x - 1.86) < gap || std::fabs(x - 1.03) < gap || std::fabs(x + 1.98) < gap)) return Mat::Rubber;
			if (z > 0.5 && x > 1.03 && x < 1.86 && std::fabs(ay - 0.60) < gap) return Mat::Rubber;
			if (z > 0.6 && x < -1.98 && std::fabs(ay - 0.62) < gap) return Mat::Rubber;
			if (std::fabs(x - 1.98) < gap && ay > 0.70) return Mat::Rubber;
			// Door number roundel, fuel filler, bonnet pins.
			if (ay > 0.6 && std::hypot(x + 0.08, z - 0.56) < 0.165) return std::hypot(x + 0.08, z - 0.56) > 0.153 ? Mat::Rubber : Mat::WhiteLine;
			if (q.y > 0.6 && std::fabs(std::hypot(x + 0.95, z - 0.74) - 0.06) < gap) return Mat::Rubber;
			if (z > 0.6 && std::hypot(x - 1.79, ay - 0.50) < 0.013) return Mat::Steel;
			if (x > 0.55 && x < 0.82 && ay > 0.8 && z > 0.30 && z < 0.62) return Mat::Carbon;    // fender vent
			if (x < -1.25 && x > -1.7 && ay > 0.52 && ay < 0.66 && z > 0.85) return Mat::Carbon; // rear-deck vents
			if (ay > 0.10 && ay < 0.26 && z > 0.5) return Mat::Accent;                           // twin stripes
			if (ay > 0.6 && x < 0.5 && x > -0.75 && z < 0.25 + 0.22 * (0.5 - x)) return Mat::Accent;
			return Mat::Paint;
		}, false, 3);
		// End caps.
		for (int end = 0; end < 2; ++end)
		{
			const int i = end ? NX - 1 : 0;
			MeshPart& cp = m[Mat::Carbon];
			const Vec3 mid = drop({end ? kTail : kNose, 0, end ? 0.55 : 0.26});
			const int c = cp.add(mid, 0, 0);
			for (int j = 0; j < NT; ++j) { const Vec3 q = section(i, j); cp.add(q, q.y, q.z); }
			for (int j = 0; j + 1 < NT; ++j) end ? cp.tri(c, c + 2 + j, c + 1 + j) : cp.tri(c, c + 1 + j, c + 2 + j);
		}

		// Greenhouse.
		const int GX = 81, GT = 33;
		m.grid(GX, GT, [&](double i, double j) {
			const double x = lerpd(1.02, -2.0, i / double(GX - 1));
			const double a = kPi * j / (GT - 1);
			const double base = deck(x) - 0.05, h = std::max(0.0, roof(x) - base);
			const double w = keys(x, {{1.02, .66}, {.4, .735}, {-.6, .735}, {-1.4, .62}, {-2.0, .46}});
			const double zf = std::pow(std::sin(a), 0.62);
			const double y = w * sgnPow(std::cos(a), 0.55) * (1.0 - 0.20 * zf);
			return drop({x, y, base + h * zf});
		}, [&](const Vec3& q) {
			const double z = q.z + cg, x = q.x, ay = std::fabs(q.y);
			const double top = roof(x);
			if (x > 0.06 && z > deck(x) + 0.012 && ay < 0.60) return Mat::Glass;               // windscreen
			if (x > 0.06 && x < 0.62 && ay >= 0.60 && ay < 0.64) return Mat::Paint;             // A pillar
			if (x < 0.55 && x > -0.86 && ay > 0.50 && z < top - 0.09 && z > deck(x) + 0.02)
				return x < -0.36 && x > -0.43 ? Mat::Carbon : Mat::Glass;                        // door / quarter glass
			if (x < -0.86 && x > -1.62 && ay < 0.40) return Mat::Glass;                          // rear screen
			if (ay > 0.10 && ay < 0.26) return Mat::Accent;
			return Mat::Paint;
		}, false, 3);

		const Vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
		// Wheel-arch lips hide the cut line and read as wide-body flares.
		for (int side = -1; side <= 1; side += 2)
			for (double wx : {fx, rx})
			{
				const double y = (halfWidth(wx) - 0.012) * side;
				std::vector<std::pair<double, double>> ring;
				for (int k = 0; k <= 8; ++k)
				{
					const double a = -2.0 * kPi * k / 8 + kPi;
					ring.emplace_back(0.034 * std::cos(a), archR + 0.004 + 0.022 * std::sin(a));
				}
				m.lathe(Mat::Carbon, drop({wx, y, axleZ}), ring, 40, -0.32, kPi + 0.32);
			}
		// Splitter, following the plan shape of the nose.
		{
			const int n = 41;
			auto lip = [&](double j, double out, double z) {
				const double t = lerpd(-1, 1, j / double(n - 1));
				return drop({kNose - 0.05 + out - 0.40 * std::pow(std::fabs(t), 3.2), t * (0.90 + out), z});
			};
			m.grid(4, n, [&](double i, double j) {
				const double out = i < 0.5 || i > 2.5 ? -0.45 : 0.075;
				return lip(j, out, i < 1.5 ? 0.092 : 0.070);
			}, [](const Vec3&) { return Mat::Carbon; }, true);
			for (int s = -1; s <= 1; s += 2) // dive planes
				for (int k = 0; k < 2; ++k)
				{
					const Vec3 ax = Vec3(-0.92, 0.16 * s, 0.34).norm();
					const Vec3 ay = Vec3(0.16 * s, 0.98, 0.0).norm();
					m.box(Mat::Carbon, drop({2.03 - 0.03 * k, 0.955 * s, 0.30 + 0.13 * k}), ax, ay, ax.cross(ay).norm(), {0.13, 0.055, 0.005});
				}
		}
		for (int s = -1; s <= 1; s += 2) // side skirts
			m.box(Mat::Carbon, drop({0.12, 0.885 * s, 0.092}), {0.86, 0.085, 0.014});
		// Diffuser and strakes.
		{
			const Vec3 ax = Vec3(0.93, 0, -0.30).norm();
			m.box(Mat::Carbon, drop({-2.03, 0, 0.165}), ax, Y, ax.cross(Y), {0.33, 0.74, 0.010});
			for (int k = -3; k <= 3; ++k) m.box(Mat::Carbon, drop({-2.12, 0.22 * k, 0.165}), {0.19, 0.006, 0.055});
		}
		// Full-width tail light, rear panel details, exhausts.
		m.box(Mat::TailLight, drop({kTail - 0.004, 0, 0.735}), {0.014, 0.80, 0.017});
		for (int s = -1; s <= 1; s += 2) m.box(Mat::TailLight, drop({kTail - 0.004, 0.74 * s, 0.665}), {0.014, 0.10, 0.030});
		m.box(Mat::TailLight, drop({kTail - 0.01, 0, 0.30}), {0.014, 0.05, 0.030});
		for (int s = -1; s <= 1; s += 2)
			for (int k = 0; k < 16; ++k) // tubes along X
			{
				const double a = 2 * kPi * k / 16, b = 2 * kPi * (k + 1) / 16;
				const Vec3 c = drop({kTail - 0.05, 0.085 * s, 0.42});
				const Vec3 ra(0, std::cos(a), std::sin(a)), rb(0, std::cos(b), std::sin(b));
				m.quad(Mat::Steel, c + ra * .055, c + rb * .055, c + rb * .055 + X * .12, c + ra * .055 + X * .12);
				m.quad(Mat::Steel, c + rb * .046, c + ra * .046, c + ra * .046 + X * .12, c + rb * .046 + X * .12);
				m.quad(Mat::Steel, c + rb * .055, c + ra * .055, c + ra * .046, c + rb * .046);
			}
		// Rear wing: cambered aerofoil, endplates, swan-neck supports from above.
		{
			auto foil = [&](double cx, double cz, double chord, double pitch, double span) {
				const int n = 25;
				m.grid(2, n, [&](double i, double j) {
					const double a = 2 * kPi * j / (n - 1);
					const double u = 0.5 * (1 + std::cos(a)); // 1 trailing .. 0 leading
					const double th = 0.6 * (0.2969 * std::sqrt(u) - 0.126 * u - 0.3516 * u * u + 0.2843 * u * u * u - 0.1036 * u * u * u * u);
					const double camber = -0.09 * 4 * u * (1 - u);
					const double lx = -u * chord, lz = (camber + (a < kPi ? th : -th)) * chord;
					return drop({cx + lx * std::cos(pitch) - lz * std::sin(pitch), (i > 0.5 ? 1 : -1) * span, cz - lx * std::sin(pitch) + lz * std::cos(pitch)});
				}, [](const Vec3&) { return Mat::Carbon; }, true);
			};
			foil(-1.99, 1.225, 0.33, 0.13, 0.92);
			foil(-2.30, 1.285, 0.10, 0.55, 0.92);
			for (int s = -1; s <= 1; s += 2)
			{
				m.box(Mat::Accent, drop({-2.18, 0.925 * s, 1.20}), {0.225, 0.006, 0.125});
				const Vec3 a = drop({-1.72, 0.36 * s, 0.90}), b = drop({-1.98, 0.36 * s, 1.31}), c = drop({-2.12, 0.36 * s, 1.27});
				for (int k = 0; k < 2; ++k)
				{
					const Vec3 p0 = k ? b : a, p1 = k ? c : b;
					const Vec3 az = (p1 - p0).norm(), ax = Y.cross(az).norm();
					m.box(Mat::Carbon, (p0 + p1) * 0.5, ax, Y, az, {0.035, 0.009, (p1 - p0).len() * 0.5 + 0.015});
				}
			}
		}
		// Mirrors, roof scoop, antenna, wiper.
		for (int s = -1; s <= 1; s += 2)
		{
			m.ellipsoid(Mat::Carbon, drop({0.46, 0.93 * s, 0.985}), {0.075, 0.10, 0.058});
			const Vec3 az = Vec3(0, 0.80 * s, 0.35).norm(), ay = az.cross(X).norm();
			m.box(Mat::Carbon, drop({0.46, 0.79 * s, 0.925}), X, ay, az, {0.022, 0.007, 0.10});
		}
		m.ellipsoid(Mat::Carbon, drop({-0.22, 0, 1.235}), {0.20, 0.13, 0.045});
		m.box(Mat::Carbon, drop({-0.62, 0.22, 1.31}), {0.006, 0.003, 0.10});
		{
			const Vec3 ax = Vec3(-0.80, 0.12, 0.42).norm(), ay = Z.cross(ax).norm();
			m.box(Mat::Carbon, drop({0.72, -0.10, 0.985}), ax, ay, ax.cross(ay), {0.26, 0.007, 0.007});
		}
		m.finish();
		return m;
	}

	/** Right-hand wheel (outer face +Y), centred on the hub, axle along Y. */
	static Mesh wheel(const VehicleParams& p, bool left)
	{
		Mesh m;
		const double R = p.wheelRadius, w = 0.155, r = 0.245;
		m.lathe(Mat::Rubber, {}, {{-w + .02, r}, {-w, r + .03}, {-w - .004, R - .05}, {-w + .012, R - .014}, {-w + .035, R - .002}, {0, R}, {w - .035, R - .002}, {w - .012, R - .014}, {w + .004, R - .05}, {w, r + .03}, {w - .02, r}}, 56);
		m.lathe(Mat::Accent, {}, {{w + .0050, R - .062}, {w + .0055, R - .048}}, 56, 0.2, 1.3); // sidewall flash
		m.lathe(Mat::Accent, {}, {{w + .0050, R - .062}, {w + .0055, R - .048}}, 56, 0.2 + kPi, 1.3 + kPi);
		// Rim lip and barrel (inside faces).
		m.lathe(Mat::Rim, {}, {{w - .022, r + .001}, {w - .002, r + .006}, {w + .002, r - .006}, {w - .012, r - .016}, {-w + .02, r - .022}, {-w + .01, r}}, 56);
		m.lathe(Mat::Disc, {}, {{.012, .10}, {.012, .195}}, 48);
		m.lathe(Mat::Disc, {}, {{-.020, .195}, {-.020, .10}}, 48);
		m.lathe(Mat::Disc, {}, {{-.020, .195}, {.012, .195}}, 48);
		m.lathe(Mat::Rim, {}, {{.02, .075}, {.085, .062}, {.098, .035}, {.100, .001}}, 24);
		m.lathe(Mat::Caliper, {}, {{.100, .030}, {.128, .026}, {.130, .001}}, 6);
		for (int k = 0; k < 10; ++k)
			for (int s = -1; s <= 1; s += 2)
			{
				const double a = 2 * kPi * k / 10, b = a + s * 0.115;
				const Vec3 p0(std::cos(a) * .050, .086, std::sin(a) * .050), p1(std::cos(b) * (r - .012), w - .022, std::sin(b) * (r - .012));
				const Vec3 az = (p1 - p0).norm(), ax = Vec3(0, 1, 0).cross(az).norm();
				m.box(Mat::Rim, (p0 + p1) * .5, ax, az.cross(ax), az, {.0085, .011, (p1 - p0).len() * .5});
			}
		m.finish();
		if (left) m.mirrorY();
		return m;
	}
};

// ---------------------------------------------------------------------------------------
// Circuit
// ---------------------------------------------------------------------------------------
class TrackMesh
{
public:
	const Track& t;
	explicit TrackMesh(const Track& track) : t(track) {}

	Vec3 at(int i, double off, double lift = 0) const
	{
		const TrackNode& n = t.at(i);
		return {n.pos.x - n.ty * off, n.pos.y + n.tx * off, n.pos.z + n.bank * off + lift};
	}

	/** Strip of road surface between nodes from..to. pts must run left to right. */
	void strip(Mesh& m, int from, int to, const std::vector<double>& off, const std::function<Mat(const Vec3&)>& mat, double lift = 0) const
	{
		m.grid(to - from + 1, int(off.size()), [&](double i, double j) { return at(from + int(i), off[size_t(j)], lift); }, mat);
	}

	Mat verge() const
	{
		return t.info.theme == Theme::NeonCoast ? Mat::Sidewalk : t.info.theme == Theme::Desert ? Mat::Sand : Mat::Grass;
	}

	/** Drivable surfaces and barriers: these get collision. */
	Mesh roadChunk(int from, int to) const
	{
		Mesh m;
		const double W = t.halfWidth, B = t.barrier();
		std::vector<double> lanes;
		for (int k = -10; k <= 10; ++k) lanes.push_back(W * k / 10.0);
		strip(m, from, to, lanes, [](const Vec3&) { return Mat::Asphalt; });
		// Rubber laid down along the racing line, heaviest where tyres work hardest.
		MeshPart& road = m[Mat::Asphalt];
		for (const Vec3& q : road.v)
		{
			const TrackPoint at0 = t.sample(q.x, q.y, from);
			const TrackNode& n = t.at(at0.index);
			const double work = saturate(std::fabs(n.lineCurvature) * 45.0 + std::max(0.0, n.speed - t.at(at0.index + 12).speed) * 0.05);
			const double side = (std::fabs(at0.lateral - n.line) - 0.8) / 1.0; // two wheel tracks
			road.shade.push_back((0.22 + 0.55 * work) * std::exp(-side * side));
		}
		for (int s = -1; s <= 1; s += 2)
		{
			// Kerbs in alternating 2 m blocks; plain verge elsewhere.
			for (int i = from; i < to; ++i)
			{
				const bool kerb = t.hasKerb(i);
				const bool gravel = t.isGravel(i, s);
				const Mat vm = gravel ? Mat::Gravel : verge();
				const Mat km = kerb ? ((i & 1) ? Mat::KerbRed : Mat::WhiteLine) : verge();
				const double h = kerb ? 0.035 : 0.0;
				const double a = W, b = W + 0.5, c = W + t.kerbWidth;
				Vec3 p[2][4];
				for (int e = 0; e < 2; ++e)
				{
					p[e][0] = at(i + e, s * a); p[e][1] = at(i + e, s * b, h); p[e][2] = at(i + e, s * c, h); p[e][3] = at(i + e, s * c, 0);
				}
				for (int k = 0; k < 3; ++k)
					s > 0 ? m.quad(km, p[0][k], p[1][k], p[1][k + 1], p[0][k + 1]) : m.quad(km, p[0][k + 1], p[1][k + 1], p[1][k], p[0][k]);
				const double d = B + 3.0;
				s > 0 ? m.quad(vm, at(i, c), at(i + 1, c), at(i + 1, d), at(i, d)) : m.quad(vm, at(i, -d), at(i + 1, -d), at(i + 1, -c), at(i, -c));
			}
			// Concrete base wall, 0.5 m thick so fast cars cannot tunnel through.
			for (int i = from; i < to; ++i)
			{
				const double a = B * s, b = (B + 0.5) * s, h = 0.95;
				const Vec3 a0 = at(i, a, -.3), a1 = at(i + 1, a, -.3), A0 = at(i, a, h), A1 = at(i + 1, a, h);
				const Vec3 b0 = at(i, b, -.3), b1 = at(i + 1, b, -.3), B0 = at(i, b, h), B1 = at(i + 1, b, h);
				if (s > 0) { m.quad(Mat::Concrete, a1, a0, A0, A1); m.quad(Mat::Concrete, b0, b1, B1, B0); m.quad(Mat::Concrete, A0, B0, B1, A1); std::swap(m[Mat::Concrete].idx[m[Mat::Concrete].idx.size() - 5], m[Mat::Concrete].idx[m[Mat::Concrete].idx.size() - 4]); std::swap(m[Mat::Concrete].idx[m[Mat::Concrete].idx.size() - 2], m[Mat::Concrete].idx[m[Mat::Concrete].idx.size() - 1]); }
				else { m.quad(Mat::Concrete, a0, a1, A1, A0); m.quad(Mat::Concrete, b1, b0, B0, B1); m.quad(Mat::Concrete, A0, A1, B1, B0); std::swap(m[Mat::Concrete].idx[m[Mat::Concrete].idx.size() - 5], m[Mat::Concrete].idx[m[Mat::Concrete].idx.size() - 4]); std::swap(m[Mat::Concrete].idx[m[Mat::Concrete].idx.size() - 2], m[Mat::Concrete].idx[m[Mat::Concrete].idx.size() - 1]); }
			}
		}
		m.finish();
		return m;
	}

	/** Paint, fences, tyre walls, braking boards: no collision needed. */
	Mesh detailChunk(int from, int to) const
	{
		Mesh m;
		const double W = t.halfWidth, B = t.barrier();
		const Vec3 Z(0, 0, 1);
		for (int s = -1; s <= 1; s += 2)
		{
			const double a = s > 0 ? W - .22 : -W + .10;
			strip(m, from, to, {a, a + .12}, [](const Vec3&) { return Mat::WhiteLine; }, 0.012);
			for (int i = from; i < to; ++i)
			{
				const TrackNode& n = t.at(i);
				const Vec3 f(n.tx, n.ty, 0), r(-n.ty, n.tx, 0);
				const bool outside = std::fabs(n.curvature) > 0.007 && s * n.curvature < 0;
				if (outside)
				{
					// Three-high tyre wall in front of the concrete.
					for (int k = 0; k < 3; ++k)
						m.box((i / 3) % 2 ? Mat::TyreWall : Mat::WhiteLine, at(i, s * (B - .45), .18 + .34 * k), f, r, Z, {t.step * .5, .32, .155});
				}
				if (i % 2 == 0) // catch fence
				{
					m.box(Mat::Steel, at(i, s * (B + .3), 2.2), f, r, Z, {.035, .035, 1.35});
					for (int k = 0; k < 5; ++k)
					{
						const Vec3 a0 = at(i, s * (B + .3), 1.25 + .5 * k), a1 = at(i + 2, s * (B + .3), 1.25 + .5 * k);
						const Vec3 d = (a1 - a0).norm();
						const Vec3 sd = Z.cross(d).norm();
						m.box(Mat::Steel, (a0 + a1) * .5, d, sd, d.cross(sd), {(a1 - a0).len() * .5, .009, .009});
					}
				}
			}
		}
		m.finish();
		return m;
	}

	/** One-off structures around the start line plus braking boards all the way round. */
	Mesh landmarks() const
	{
		Mesh m;
		const double W = t.halfWidth, B = t.barrier();
		const Vec3 Z(0, 0, 1);
		auto frame = [&](double s, double off, Vec3& f, Vec3& r) { Vec3 p = t.pointAt(s, off, &f); f.z = 0; f = f.norm(); r = Z.cross(f); return p; };
		Vec3 f, r;
		// Chequered line.
		for (int i = 0; i < 4; ++i) for (int j = 0; j < 24; ++j)
		{
			const double y = -W + 0.5 * j + .25;
			const Vec3 p = frame(0.25 + .5 * i, y, f, r) + Z * .008;
			m.box((i + j) & 1 ? Mat::WhiteLine : Mat::Rubber, p, f, r, Z, {.25, .25, .004});
		}
		// Grid boxes: 24 staggered slots.
		for (int i = 0; i < 24; ++i)
		{
			const double s = t.length - 9.4 - 9.0 * i, y = i & 1 ? 2.8 : -2.8;
			const Vec3 p = frame(s, y, f, r) + Z * .008;
			m.box(Mat::WhiteLine, p, f, r, Z, {.06, 1.25, .004});
			for (int k = -1; k <= 1; k += 2) m.box(Mat::WhiteLine, p + r * (1.2 * k) - f * .5, f, r, Z, {.5, .05, .004});
		}
		// Start gantry with light panel.
		{
			for (int k = -1; k <= 1; k += 2) m.box(Mat::Steel, frame(8, k * (B - 1.0), f, r) + Z * 3.4, f, r, Z, {.3, .3, 3.6});
			const Vec3 c = frame(8, 0, f, r) + Z * 7.2;
			m.box(Mat::Building, c, f, r, Z, {.35, B - .7, .75});
			m.box(Mat::BoardBlue, c - f * .37 + Z * .02, f, r, Z, {.02, 6.0, .55});
		}
		const bool city = t.info.theme == Theme::NeonCoast;
		// Grandstands on the left, pit building on the right of the start straight.
		for (int g = city ? 2 : 0; g < (city ? 4 : 5); ++g)
		{
			const double s = t.length - 170 + 62.0 * g;
			const Vec3 o = frame(std::fmod(s, t.length), -(B + 7.0), f, r);
			for (int row = 0; row < 14; ++row)
			{
				const Vec3 c = o - r * (row * .95) + Z * (.6 + row * .52);
				m.box(Mat::Concrete, c - Z * .35, f, r, Z, {27, .48, .6 + row * .001});
				m.box(row % 3 ? Mat::Seat : Mat::BoardYellow, c + Z * .42 - r * .12, f, r, Z, {26.4, .22, .16});
			}
			for (int k = -3; k <= 3; ++k) m.box(Mat::Steel, o + f * (k * 8.6) - r * 14.0 + Z * 5.4, f, r, Z, {.18, .18, 6.0});
			const Vec3 ax = f, ay = (r + Z * .16).norm();
			m.box(Mat::Building, o - r * 6.8 + Z * 12.0, ax, ay, ax.cross(ay), {28, 8.4, .14});
		}
		if (!city)
		{
			const Vec3 o = frame(20, B + 16, f, r);
			m.box(Mat::Building, o + Z * 4.2, f, r, Z, {105, 7, 5.2});
			m.box(Mat::Window, o - r * 7.02 + Z * 6.9, f, r, Z, {103, .05, 1.25});
			m.box(Mat::Concrete, o - r * 1.6 + Z * 9.6, f, r, Z, {107, 9.4, .22});
			for (int k = 0; k < 26; ++k) m.box(k % 2 ? Mat::Seat : Mat::BoardBlue, o + f * (-100 + k * 8.0) - r * 7.04 + Z * 1.9, f, r, Z, {3.3, .06, 2.1});
			m.box(Mat::Building, o + f * 84 + Z * 14.5, f, r, Z, {9, 6, 5.2});
			m.box(Mat::Window, o + f * 84 + Z * 16.3, f, r, Z, {9.1, 6.1, 1.4});
		}
		// Braking boards: 150 / 100 / 50 m before every heavy stop.
		for (int zone : brakingZones())
			for (int k = 0; k < 3; ++k)
			{
				const double s = t.at(zone).s - 50.0 * k + t.length;
				const double side = -signd(t.at(zone + 40).curvature) * (W + 3.0);
				const Vec3 p = frame(s, side, f, r);
				m.box(Mat::Steel, p + Z * .6, f, r, Z, {.04, .04, .7});
				m.box(Mat::BoardYellow, p + Z * 1.6, f, r, Z, {.03, .55, .42});
				for (int b = 0; b <= k; ++b) m.box(Mat::Rubber, p + Z * (1.36 + .24 * b) - f * .035, f, r, Z, {.004, .42, .07});
			}
		// Advertising hoardings on the inside of corners.
		for (int i = 0; i < t.count(); i += 14)
			if (std::fabs(t.at(i).curvature) > .006)
			{
				const double side = signd(t.at(i).curvature) * (B - .12);
				const Vec3 p = frame(t.at(i).s, side, f, r);
				m.box((i / 14) % 2 ? Mat::BoardBlue : Mat::Seat, p + Z * .5, f, r, Z, {6, .05, .42});
			}
		m.finish();
		return m;
	}

	/** Node index where each heavy braking zone ends its approach (the brake point). */
	std::vector<int> brakingZones() const
	{
		std::vector<int> out;
		for (int i = 0; i < t.count(); ++i)
		{
			if (t.at(i).speed < t.at(i - 1).speed || t.at(i + 1).speed >= t.at(i).speed) continue;
			int j = i;
			while (t.at(j + 1).speed < t.at(j).speed && j < i + t.count()) ++j;
			if (t.at(i).speed - t.at(j).speed > 14.0) out.push_back(i);
		}
		return out;
	}

	double terrainHeight(double x, double y) const
	{
		const TrackPoint q = t.sample(x, y);
		const double a = std::fabs(q.lateral), B = t.barrier();
		if (a < B - 3.0) return q.height - 1.2;
		if (a < B + 4.0) return q.height - 0.12;
		return q.height;
	}

	/** Terrain tile; bounds() gives the area to cover. */
	Mesh terrain(double x0, double y0, int nx, int ny, double cell) const
	{
		Mesh m;
		m.grid(nx + 1, ny + 1, [&](double i, double j) { const double x = x0 + i * cell, y = y0 + j * cell; return Vec3(x, y, terrainHeight(x, y)); }, [&](const Vec3& c) {
			if (t.info.theme == Theme::NeonCoast) return c.y < -30 ? Mat::Sand : Mat::Sidewalk;
			if (t.info.theme == Theme::Desert)
			{
				const double e = 3.0; // steep faces are bare rock
				const double gx = t.hills(c.x + e, c.y) - t.hills(c.x - e, c.y), gy = t.hills(c.x, c.y + e) - t.hills(c.x, c.y - e);
				return gx * gx + gy * gy > 16.0 && std::fabs(t.sample(c.x, c.y).lateral) > t.barrier() + 12 ? Mat::Rock : Mat::Sand;
			}
			return Mat::Grass;
		});
		return m;
	}
	void bounds(double margin, double& x0, double& y0, double& x1, double& y1) const
	{
		x0 = y0 = 1e9; x1 = y1 = -1e9;
		for (const TrackNode& n : t.nodes) { x0 = std::min(x0, n.pos.x); x1 = std::max(x1, n.pos.x); y0 = std::min(y0, n.pos.y); y1 = std::max(y1, n.pos.y); }
		x0 -= margin; y0 -= margin; x1 += margin; y1 += margin;
	}

	/** Everything planted or built around the circuit, by theme. */
	Mesh scenery(uint32_t seed) const
	{
		switch (t.info.theme)
		{
		case Theme::NeonCoast: return city(seed);
		case Theme::Desert: return desert(seed);
		default: return woods(1800, seed);
		}
	}

	/** One clump of grass blades: 1 unit tall, instanced along the verges. */
	static Mesh grassTuft(uint32_t seed)
	{
		Mesh m; Rng g(seed);
		MeshPart& p = m[Mat::Foliage];
		for (int k = 0; k < 16; ++k)
		{
			const double a = g.range(0, 2 * kPi), r = 1.5 * std::sqrt(g.next01()), h = g.range(.45, 1.0), w = g.range(.035, .065), bend = g.range(.15, .6);
			const Vec3 b(std::cos(a) * r, std::sin(a) * r, 0);
			const double f = g.range(0, 2 * kPi);
			const Vec3 d(std::cos(f), std::sin(f), 0), s(-d.y * w, d.x * w, 0);
			const int i = p.add(b - s, 0, 0);
			p.add(b + s, 1, 0); p.add(b - s * .7 + d * (bend * .3) + Vec3(0, 0, h * .6), 0, .6); p.add(b + s * .7 + d * (bend * .3) + Vec3(0, 0, h * .6), 1, .6);
			p.add(b + d * bend + Vec3(0, 0, h), .5, 1);
			for (int t0 : {0, 1}) // both faces
			{
				const int o[3][3] = {{0, 1, 2}, {1, 3, 2}, {2, 3, 4}};
				for (const auto& q : o) t0 ? p.tri(i + q[0], i + q[1], i + q[2]) : p.tri(i + q[0], i + q[2], i + q[1]);
			}
			for (int q = 0; q < 5; ++q) p.n.push_back(Vec3(d.x * .25, d.y * .25, 1).norm()); // lit like the ground
		}
		m.finish();
		return m;
	}

	struct Placement { Vec3 pos; double yaw, scale; int node; };
	/** Where the tufts go: thick on grass verges, sparse and dry in the desert, none in town. */
	std::vector<Placement> grassSpots(uint32_t seed) const
	{
		std::vector<Placement> out;
		if (t.info.theme == Theme::NeonCoast) return out;
		Rng g(seed);
		const bool dry = t.info.theme == Theme::Desert;
		const double from = t.halfWidth + t.kerbWidth + .5, to = t.barrier() - .7;
		for (int i = 0; i < t.count(); ++i)
			for (int s = -1; s <= 1; s += 2)
			{
				if (t.isGravel(i, s)) continue;
				const int n = dry ? (g.next01() < .35 ? 1 : 0) : 9;
				for (int k = 0; k < n; ++k)
				{
					// Mown short beside the road, longer toward the wall.
					const double u = g.next01(), off = lerpd(from, to, u);
					const Vec3 a = at(i, s * off), b = at(i + 1, s * off);
					out.push_back({a + (b - a) * g.next01(), g.range(0, 2 * kPi), (dry ? .35 : .10 + .24 * u * u) * g.range(.7, 1.3), i});
				}
			}
		return out;
	}

	/** Street-lamp heads, so the wrapper can place real lights under them. */
	std::vector<Vec3> lampPositions() const
	{
		std::vector<Vec3> out;
		if (!t.info.night) return out;
		for (int i = 0, k = 0; i + 8 < t.count(); i += 16, ++k)
			out.push_back(at(i, (k & 1 ? 1 : -1) * (t.barrier() - 1.4), 8.0));
		return out;
	}

	/** Conifers and broadleaf trees, clustered into woods, kept clear of the buildings. */
	Mesh woods(int count, uint32_t seed) const
	{
		Mesh m; Rng g(seed);
		double x0, y0, x1, y1; bounds(230, x0, y0, x1, y1);
		for (int placed = 0, tries = 0; placed < count && tries < count * 60; ++tries)
		{
			const double x = g.range(x0, x1), y = g.range(y0, y1);
			const double wood = std::sin(x * .013 + 2) * std::sin(y * .015 + 1) + .35 * std::sin(x * .041) * std::cos(y * .037);
			if (wood < g.range(-.25, .5)) continue;
			const TrackPoint q = t.sample(x, y);
			const double a = std::fabs(q.lateral);
			if (a < t.barrier() + 9) continue;
			if ((q.s > t.length - 240 || q.s < 170) && a < t.barrier() + 40) continue;
			const Vec3 base(x, y, q.height - .3);
			const double h = g.range(7, 15);
			++placed;
			if (g.next01() < .55) conifer(m, base, h, g); else broadleaf(m, base, h * .8, g);
		}
		m.finish();
		return m;
	}

	Mesh city(uint32_t seed) const
	{
		Mesh m; Rng g(seed);
		const double B = t.barrier();
		const Vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
		// Sea, out to the horizon.
		m.quad(Mat::Water, {-5000, -6000, 0}, {5000, -6000, 0}, {5000, -50, 0}, {-5000, -50, 0});

		// City blocks: every lot far enough from the racing surface gets a building.
		double x0, y0, x1, y1; bounds(330, x0, y0, x1, y1);
		for (double x = x0; x < x1; x += 40)
			for (double y = 34; y < y1; y += 40)
			{
				const double hx = g.range(11, 16), hy = g.range(11, 16);
				const double clear = std::sqrt(hx * hx + hy * hy) + B + 3.0;
				if (std::fabs(t.sample(x, y).lateral) < clear || distance(x, y) < clear) continue;
				const double d = std::hypot(x - 300, y - 330);
				const double tall = std::exp(-d * d / (240.0 * 240.0));
				const int floors = y < 80 ? 4 + int(g.next01() * 5) : 3 + int(g.next01() * 6 + tall * g.range(8, 34));
				building(m, {x, y, 2.4}, hx, hy, floors, g);
			}
		// Seafront palms in two rows, plus palms through the streets.
		for (int i = 0; i < t.count(); i += 9)
			for (int s = -1; s <= 1; s += 2)
			{
				const Vec3 p = at(i, s * (B + g.range(2.2, 3.4)), -.3);
				if (distance(p.x, p.y) > B + 1.6 && g.next01() < .8) palm(m, p, g.range(8, 13), g);
			}
		for (int k = 0; k < 110; ++k)
		{
			const double x = g.range(x0, x1), y = g.range(-62, -32);
			palm(m, {x, y, t.hills(x, y) - .3}, g.range(7, 14), g);
		}
		// Street lamps reaching over the track.
		for (const Vec3& l : lampPositions())
		{
			const TrackPoint q = t.sample(l.x, l.y);
			const TrackNode& n = t.at(q.index);
			const Vec3 r = Vec3(-n.ty, n.tx, 0) * signd(q.lateral), f(n.tx, n.ty, 0);
			m.box(Mat::Steel, l + r * 1.9 - Z * 4.0, X, Y, Z, {.08, .08, 4.3});
			m.box(Mat::Steel, l + r * .9 + Z * .22, f, Z.cross(f), Z, {.05, 1.0, .05});
			m.box(Mat::LampGlow, l + Z * .10, f, Z.cross(f), Z, {.20, .55, .05});
		}
		// Neon arches over the seafront straight.
		for (double s : {120.0, 300.0, t.length - 230.0})
		{
			Vec3 f; const Vec3 c = t.pointAt(s, 0, &f); f.z = 0; f = f.norm(); const Vec3 r = Z.cross(f);
			Vec3 last;
			for (int k = 0; k <= 20; ++k)
			{
				const double a = kPi * k / 20;
				const Vec3 p = c + r * ((B + 1.2) * std::cos(a)) + Z * (3.0 + 8.0 * std::sin(a));
				if (k)
				{
					const Vec3 az = (p - last).norm(), ay = az.cross(f).norm();
					m.box(k & 1 ? Mat::NeonPink : Mat::NeonCyan, (p + last) * .5, f, ay, f.cross(ay), {.12, .12, (p - last).len() * .5});
				}
				last = p;
			}
			for (int k = -1; k <= 1; k += 2) m.box(Mat::Steel, c + r * (k * (B + 1.2)) + Z * 1.4, f, r, Z, {.2, .2, 1.7});
		}
		m.finish();
		return m;
	}

	Mesh desert(uint32_t seed) const
	{
		Mesh m; Rng g(seed);
		double x0, y0, x1, y1; bounds(260, x0, y0, x1, y1);
		const Vec3 Z(0, 0, 1);
		for (int k = 0; k < 1500; ++k)
		{
			const double x = g.range(x0, x1), y = g.range(y0, y1);
			const TrackPoint q = t.sample(x, y);
			if (std::fabs(q.lateral) < t.barrier() + 5) continue;
			if ((q.s > t.length - 240 || q.s < 170) && std::fabs(q.lateral) < t.barrier() + 40) continue;
			const Vec3 b(x, y, q.height);
			const double pick = g.next01();
			if (pick < .42) // saguaro
			{
				const double h = g.range(2.5, 6);
				m.ellipsoid(Mat::Cactus, b + Z * (h * .45), {.28, .28, h * .58}, 8);
				for (int a = 0; a < 2; ++a)
				{
					const double an = g.range(0, 2 * kPi);
					const Vec3 d(std::cos(an), std::sin(an), 0);
					const double z = h * g.range(.35, .55);
					m.ellipsoid(Mat::Cactus, b + d * .45 + Z * z, {.42, .42, .17}, 8);
					m.ellipsoid(Mat::Cactus, b + d * .82 + Z * (z + h * .16), {.17, .17, h * .2}, 8);
				}
			}
			else if (pick < .80) // boulders
			{
				const double r = g.range(.5, 2.6);
				MeshPart& p = m[Mat::Rock];
				const size_t from = p.v.size();
				m.ellipsoid(Mat::Rock, b + Z * (r * .2), {r, r * g.range(.7, 1.2), r * g.range(.5, .8)}, 8);
				for (size_t i = from; i < p.v.size(); ++i) p.v[i] += Vec3(std::sin(p.v[i].y * 3), std::sin(p.v[i].z * 4), std::sin(p.v[i].x * 3)) * (.12 * r);
			}
			else m.ellipsoid(Mat::Foliage, b + Z * .25, {g.range(.5, 1.1), g.range(.5, 1.1), .5}, 6); // scrub
		}
		m.finish();
		return m;
	}

private:
	/** Plan distance to the nearest centreline node. */
	double distance(double x, double y) const
	{
		const Vec3& p = t.at(t.nearest(x, y)).pos;
		return std::hypot(p.x - x, p.y - y);
	}
	static void building(Mesh& m, const Vec3& b, double hx, double hy, int floors, Rng& g)
	{
		const double fh = 3.4, h = floors * fh;
		const bool tower = floors > 12;
		static const Mat walls[4] = {Mat::PastelPink, Mat::PastelMint, Mat::PastelCream, Mat::Building};
		const Mat wall = tower ? (g.next01() < .5 ? Mat::Window : Mat::Building) : walls[int(g.next01() * 4) & 3];
		const Mat neon = g.next01() < .55 ? Mat::NeonPink : Mat::NeonCyan;
		m.box(wall, b + Vec3(0, 0, h * .5), {hx, hy, h * .5});
		// Window bands, some of them lit. Panes sit just proud of the wall.
		for (int f = 0; f < floors; ++f)
			for (int side = 0; side < 4; ++side)
			{
				const bool xf = side < 2;
				const double s = side & 1 ? 1 : -1, span = xf ? hy : hx;
				const int panes = 4;
				for (int k = 0; k < panes; ++k)
				{
					const double c = span * (-.75 + .5 * k), z = b.z + f * fh + 1.9;
					const Mat w = g.next01() < .40 ? Mat::LitWindow : Mat::Window;
					if (w == wall) continue;
					// Single quads: there are tens of thousands of these.
					const double e = span * .19, zl = z - .95, zh = z + .95;
					if (xf)
					{
						const double q = b.x + s * (hx + .05), y = b.y + c;
						m.quad(w, {q, y - e * s, zl}, {q, y + e * s, zl}, {q, y + e * s, zh}, {q, y - e * s, zh});
					}
					else
					{
						const double q = b.y + s * (hy + .05), x = b.x + c;
						m.quad(w, {x + e * s, q, zl}, {x - e * s, q, zl}, {x - e * s, q, zh}, {x + e * s, q, zh});
					}
				}
			}
		// Parapet, setback penthouse, roofline neon.
		m.box(Mat::Concrete, b + Vec3(0, 0, h + .35), {hx + .35, hy + .35, .35});
		m.box(wall, b + Vec3(0, 0, h + 2.2), {hx * .55, hy * .55, 1.9});
		if (tower)
		{
			m.box(Mat::Steel, b + Vec3(0, 0, h + 11), {.15, .15, 8});
			for (int k = -1; k <= 1; k += 2) m.box(neon, b + Vec3(k * hx, -hy, h * .5), {.10, .10, h * .5});
			return;
		}
		// Low-rise: streamlined ledges, neon trim and a stepped central fin.
		for (int f = 1; f < floors; f += 2) m.box(Mat::Building, b + Vec3(0, 0, f * fh + .55), {hx + .55, hy + .55, .11});
		m.box(neon, b + Vec3(0, -hy - .42, h + .35), {hx + .42, .07, .07});
		m.box(neon, b + Vec3(-hx - .42, 0, h + .35), {.07, hy + .42, .07});
		m.box(neon, b + Vec3(hx + .42, 0, h + .35), {.07, hy + .42, .07});
		m.box(Mat::Building, b + Vec3(0, -hy - .35, h * .5 + 1.6), {1.3, .45, h * .5 + 1.6});
		for (int k = -1; k <= 1; k += 2) m.box(neon == Mat::NeonPink ? Mat::NeonCyan : Mat::NeonPink, b + Vec3(.8 * k, -hy - .84, h * .5 + 1.6), {.08, .05, h * .5 + 1.2});
		m.box(Mat::LitWindow, b + Vec3(0, -hy - .06, 1.5), {hx * .8, .08, 1.3});
	}
	static void palm(Mesh& m, const Vec3& b, double h, Rng& g)
	{
		// Curved trunk built from tapering segments, then arching two-sided fronds.
		const double lean = g.range(.3, 1.6), dir = g.range(0, 2 * kPi);
		auto spine = [&](double u) { return b + Vec3(std::cos(dir) * lean * u * u, std::sin(dir) * lean * u * u, h * u); };
		MeshPart& p = m[Mat::Bark];
		const int i0 = int(p.v.size()), seg = 6, rows = 6;
		for (int i = 0; i <= rows; ++i) for (int j = 0; j <= seg; ++j)
		{
			const double a = 2 * kPi * j / seg, r = lerpd(.24, .13, double(i) / rows);
			p.add(spine(double(i) / rows) + Vec3(std::cos(a) * r, std::sin(a) * r, 0), j, i);
		}
		for (int i = 0; i < rows; ++i) for (int j = 0; j < seg; ++j)
		{
			const int q = i0 + i * (seg + 1) + j;
			p.tri(q, q + 1, q + seg + 1); p.tri(q + 1, q + seg + 2, q + seg + 1);
		}
		MeshPart& l = m[Mat::Foliage];
		const Vec3 top = spine(1);
		for (int k = 0; k < 13; ++k)
		{
			const double a = 2 * kPi * k / 13 + g.range(-.15, .15), len = g.range(2.6, 3.6), rise = g.range(.2, 1.3);
			const Vec3 d(std::cos(a), std::sin(a), 0), r(-d.y, d.x, 0);
			const int parts = 5;
			for (int face = 0; face < 2; ++face)
			{
				const int f0 = int(l.v.size());
				for (int i = 0; i <= parts; ++i)
				{
					const double u = double(i) / parts, w = .42 * std::sin(kPi * (.12 + .86 * u));
					const Vec3 c = top + d * (len * u) + Vec3(0, 0, rise * 2.2 * u - (rise * 1.2 + 2.4) * u * u);
					l.add(c - r * w - Vec3(0, 0, w * .45), 0, u); l.add(c, .5, u); l.add(c + r * w - Vec3(0, 0, w * .45), 1, u);
				}
				for (int i = 0; i < parts; ++i) for (int j = 0; j < 2; ++j)
				{
					const int q = f0 + i * 3 + j;
					if (face) { l.tri(q, q + 1, q + 3); l.tri(q + 1, q + 4, q + 3); }
					else { l.tri(q, q + 3, q + 1); l.tri(q + 1, q + 3, q + 4); }
				}
			}
		}
	}
	static void trunk(Mesh& m, const Vec3& b, double h, double r)
	{
		MeshPart& p = m[Mat::Bark];
		const int i0 = int(p.v.size());
		for (int k = 0; k <= 5; ++k)
		{
			const double a = 2 * kPi * k / 5;
			const Vec3 d(std::cos(a), std::sin(a), 0);
			p.add(b + d * r, k, 0); p.add(b + d * (r * .6) + Vec3(0, 0, h), k, h);
		}
		for (int k = 0; k < 5; ++k) { const int i = i0 + 2 * k; p.tri(i, i + 2, i + 1); p.tri(i + 1, i + 2, i + 3); }
	}
	static void conifer(Mesh& m, const Vec3& b, double h, Rng& g)
	{
		trunk(m, b, h * .5, .02 * h);
		MeshPart& p = m[Mat::Foliage];
		const int layers = 6, seg = 11;
		for (int l = 0; l < layers; ++l)
		{
			const double u = l / double(layers);
			const double z0 = h * (.13 + .80 * u), z1 = z0 + h * .30 * (1 - .35 * u), r = h * .23 * std::pow(1 - u, .8) + .15;
			const int top = p.add(b + Vec3(0, 0, std::min(z1, h)), .5, 1);
			const int hub = p.add(b + Vec3(0, 0, z0 + .10 * h * (1 - u)), .5, 0);
			for (int k = 0; k < seg; ++k)
			{
				const double a = 2 * kPi * (k + .5 * l) / seg, rr = r * g.range(.68, 1.12);
				p.add(b + Vec3(std::cos(a) * rr, std::sin(a) * rr, z0 + g.range(-.03, .03) * h), k, 0);
			}
			for (int k = 0; k < seg; ++k)
			{
				const int c = hub + 1 + k, d = hub + 1 + (k + 1) % seg;
				p.tri(top, c, d); p.tri(hub, d, c);
			}
		}
	}
	static void broadleaf(Mesh& m, const Vec3& b, double h, Rng& g)
	{
		trunk(m, b, h * .55, .028 * h);
		MeshPart& p = m[Mat::Foliage];
		for (int k = 0; k < 5; ++k)
		{
			const double a = 2 * kPi * k / 4;
			const double o = k == 4 ? 0 : h * .20;
			const Vec3 c = b + Vec3(std::cos(a) * o, std::sin(a) * o, h * (k == 4 ? .82 : g.range(.52, .68)));
			const double r = h * g.range(.20, .27);
			const int rows = 5, seg = 8, i0 = int(p.v.size());
			for (int i = 0; i <= rows; ++i) for (int j = 0; j < seg; ++j)
			{
				const double t0 = kPi * i / rows, an = 2 * kPi * (j + .5 * (i & 1)) / seg, rr = r * g.range(.82, 1.16);
				p.add(c + Vec3(std::sin(t0) * std::cos(an) * rr, std::sin(t0) * std::sin(an) * rr, std::cos(t0) * rr * .85), j, i);
			}
			for (int i = 0; i < rows; ++i) for (int j = 0; j < seg; ++j)
			{
				const int q = i0 + i * seg + j, q1 = i0 + i * seg + (j + 1) % seg;
				p.tri(q, q + seg, q1); p.tri(q1, q + seg, q1 + seg);
			}
		}
	}
};
} // namespace apex
