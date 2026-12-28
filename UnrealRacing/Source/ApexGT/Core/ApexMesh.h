// Procedural geometry: GT car, wheels, circuit, terrain and trackside scenery.
// Output is plain triangle lists grouped by material. Winding: cross(b-a, c-a) points
// outward in component maths (the Unreal wrapper flips it to Unreal's convention).
#pragma once
#include "ApexBoulder.h"
#include "ApexTrack.h"
#include <functional>
#include <map>

namespace apex
{
enum class Mat : uint8_t
{
	Paint, Accent, Carbon, Glass, HeadLight, TailLight, Rim, Rubber, Disc, Caliper,
	Asphalt, WhiteLine, KerbRed, Grass, Gravel, Concrete, Steel, Foliage, Bark,
	Seat, Building, Window, BoardBlue, BoardYellow, TyreWall,
	Sidewalk, Sand, Rock, Water, PastelPink, PastelMint, PastelCream, NeonPink, NeonCyan, LampGlow, LitWindow, Cactus,
	Patch, Tar, Dirt, Wood, Interior, Leaf, Needle, Hill,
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
	static double cabin(double x) { return keys(x, {{1.02, .66}, {.4, .735}, {-.6, .735}, {-1.4, .62}, {-2.0, .46}}); }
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
			const double x = station(i, NX);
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
				const double dx = x - wx, dz = z - axleZ, r = std::sqrt(dx * dx + dz * dz);
				if (std::fabs(y) <= 0.60 || r > archR + 0.020) continue;
				const Vec3 rim(wx + dx * archR / r, 0, axleZ + dz * archR / r);
				const bool inside = r < archR;
				// Vertices beside the opening move onto the circle, so its edge is round, not stepped.
				if (std::fabs(r - archR) < 0.020) return drop({rim.x, inside ? signd(y) * 0.60 : y, rim.z});
				y = signd(y) * 0.60;
			}
			return drop({x, y, z});
		};
		m.grid(NX, NT, section, [&](const Vec3& q) {
			const double z = q.z + cg, ay = std::fabs(q.y), x = q.x;
			for (double wx : {fx, rx})
				if (std::sqrt((x - wx) * (x - wx) + (z - axleZ) * (z - axleZ)) < archR + 0.004 && ay < 0.95 && ay > 0.5 && z < axleZ + archR + 0.004) return Mat::Carbon;
			if (z < 0.16) return Mat::Carbon;
			if (x < 0.98 && x > -1.66 && z > deck(x) - 0.06 && ay < cabin(x) - 0.035) return Mat::Interior; // under the glass
			if (x > 2.02 && z < 0.34 && ay < 0.62) return Mat::Carbon;                          // front intake
			if (x > 1.42 && x < 1.72 && ay < 0.44 && z > deck(x) - 0.05) return Mat::Carbon;     // bonnet radiator exit
			if (x > 1.93 && x < 2.13 && ay > 0.56 && ay < 0.83 && z > 0.46)
			{
				// Smoked lens over two projectors and a running-light blade.
				for (double cy : {0.635, 0.755})
				{
					const double e = std::hypot(x - 2.030, ay - cy);
					if (e < 0.021) return Mat::HeadLight;
					if (e < 0.036) return Mat::Rim;
				}
				return x > 2.098 && x < 2.106 ? Mat::HeadLight : Mat::Window;
			}
			// Shut lines: doors, bonnet, front bumper, rear deck.
			const double gap = 0.0045;
			if (ay > 0.6 && z > 0.20 && z < 0.80 && (std::fabs(x - 0.50) < gap || std::fabs(x + 0.68) < gap)) return Mat::Rubber;
			if (z > 0.6 && ay < 0.60 && (std::fabs(x - 1.86) < gap || std::fabs(x - 1.03) < gap || std::fabs(x + 1.98) < gap)) return Mat::Rubber;
			if (z > 0.5 && x > 1.03 && x < 1.86 && std::fabs(ay - 0.60) < gap) return Mat::Rubber;
			if (z > 0.6 && x < -1.98 && std::fabs(ay - 0.62) < gap) return Mat::Rubber;
			if (std::fabs(x - 1.98) < gap && ay > 0.70) return Mat::Rubber;
			// Door number roundel, fuel filler, bonnet pins.
			if (ay > 0.6 && std::hypot(x + 0.08, z - 0.56) < 0.165) return std::hypot(x + 0.08, z - 0.56) > 0.153 ? Mat::Rubber : Mat::Accent;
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
		auto shell = [&](double i, double j) {
			const double x = lerpd(1.02, -2.0, i / double(GX - 1));
			const double a = kPi * j / (GT - 1);
			const double base = deck(x) - 0.05, h = std::max(0.0, roof(x) - base);
			const double w = cabin(x);
			const double zf = std::pow(std::sin(a), 0.62);
			const double y = w * sgnPow(std::cos(a), 0.55) * (1.0 - 0.20 * zf);
			return drop({x, y, base + h * zf});
		};
		auto skin = [&](const Vec3& q) {
			const double z = q.z + cg, x = q.x, ay = std::fabs(q.y);
			const double top = roof(x);
			if (x > 0.06 && z > deck(x) + 0.012 && ay < 0.60) return Mat::Glass;               // windscreen
			if (x > 0.06 && x < 0.62 && ay >= 0.60 && ay < 0.64) return Mat::Paint;             // A pillar
			if (x < 0.55 && x > -0.86 && ay > 0.50 && z < top - 0.09 && z > deck(x) + 0.02)
				return x < -0.36 && x > -0.43 ? Mat::Carbon : Mat::Glass;                        // door / quarter glass
			if (x < -0.86 && x > -1.62 && ay < 0.40) return Mat::Glass;                          // rear screen
			if (ay > 0.10 && ay < 0.26) return Mat::Accent;
			return Mat::Paint;
		};
		m.grid(GX, GT, shell, skin, false, 3);
		{
			// Headlining: the same shell seen from inside, minus the glass.
			Mesh in;
			in.grid(GX, GT, shell, [&](const Vec3& q) { return skin(q) == Mat::Glass ? Mat::Glass : Mat::Interior; }, true, 2);
			MeshPart &a = in[Mat::Interior], &b = m[Mat::Interior];
			const int base = int(b.v.size());
			for (size_t i = 0; i < a.v.size(); ++i) b.add(a.v[i], a.uv[2 * i], a.uv[2 * i + 1]);
			for (int i : a.idx) b.idx.push_back(base + i);
		}
		cockpit(m, cg);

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

	/** Body section positions, nudged so a column of vertices falls on every shut line. */
	static double station(double i, int n)
	{
		const double step = (kTail - kNose) / (n - 1);
		double i0 = 0, x0 = kNose;
		for (double x : {1.98, 1.86, 1.03, 0.50, -0.68, -1.98, kTail})
		{
			const double i1 = x == kTail ? n - 1 : std::round((x - kNose) / step);
			if (i <= i1) return lerpd(x0, x, (i - i0) / (i1 - i0));
			i0 = i1; x0 = x;
		}
		return kTail;
	}
	/** Height of the cabin shell above a point, body coordinates with the ground at zero. */
	static double shellTop(double x, double y)
	{
		const double base = deck(x) - 0.05, h = std::max(0.0, roof(x) - base);
		double best = base;
		for (int k = 0; k <= 200; ++k)
		{
			const double a = 0.5 * kPi * k / 200, zf = std::pow(std::sin(a), 0.62);
			if (cabin(x) * std::pow(std::cos(a), 0.55) * (1.0 - 0.20 * zf) >= std::fabs(y)) best = base + h * zf;
		}
		return best;
	}

	/** What shows through the glass: dash, wheel, seat, helmet and roll cage. */
	static void cockpit(Mesh& m, double cg)
	{
		const Vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1), o(0, 0, -cg);
		auto tube = [&](Mat k, const Vec3& a, const Vec3& b, double r) {
			const Vec3 az = (b - a).norm(), ax = (std::fabs(az.z) > .9 ? X : Z).cross(az).norm();
			for (int i = 0; i < 2; ++i) // two rotated boxes read as a round tube at this size
			{
				const double c = std::cos(i * kPi / 4), d = std::sin(i * kPi / 4);
				const Vec3 ay = az.cross(ax), u = ax * c + ay * d;
				m.box(k, o + (a + b) * .5, u, az.cross(u), az, {r, r * .75, (b - a).len() * .5});
			}
		};
		const double dy = -.34; // driver sits on the left
		m.box(Mat::Interior, o + Vec3(.55, 0, .835), Vec3(.995, 0, -.09).norm(), Y, Vec3(.09, 0, .995).norm(), {.20, .50, .025});
		m.box(Mat::Interior, o + Vec3(.42, dy, .885), {.07, .13, .03});
		m.box(Mat::LitWindow, o + Vec3(.345, dy, .888), {.004, .09, .018});
		for (int k = 0; k < 14; ++k)
		{
			const double a = 2 * kPi * k / 14, b = 2 * kPi * (k + 1) / 14;
			auto at = [&](double q) { return Vec3(.20 + .05 * std::sin(q), dy + .16 * std::cos(q), .895 + .125 * std::sin(q)); };
			tube(Mat::Rubber, at(a), at(b), .013);
		}
		m.box(Mat::Carbon, o + Vec3(.20, dy, .895), {.02, .13, .02});
		m.box(Mat::Interior, o + Vec3(-.48, dy, .90), Vec3(.97, 0, .2).norm(), Y, Vec3(-.2, 0, .97).norm(), {.05, .25, .16}); // seat
		for (int k = -1; k <= 1; k += 2) m.box(Mat::Interior, o + Vec3(-.40, dy + .20 * k, .96), {.10, .025, .09});
		m.ellipsoid(Mat::Interior, o + Vec3(-.27, dy, .87), {.14, .23, .10}, 16); // shoulders
		m.ellipsoid(Mat::Accent, o + Vec3(-.26, dy, 1.005), {.130, .110, .120}, 24); // helmet
		m.ellipsoid(Mat::Window, o + Vec3(-.195, dy, 1.015), {.085, .094, .043}, 18); // visor
		for (int k = -1; k <= 1; k += 2)
		{
			// Roll cage, hung just under the shell wherever it runs.
			auto under = [&](double x, double y) { return Vec3(x, y * k, shellTop(x, y) - .055); };
			tube(Mat::Steel, Vec3(-.66, .54 * k, .84), under(-.66, .42), .017);
			tube(Mat::Steel, under(-.66, .42), under(-.15, .42), .015);
			tube(Mat::Steel, under(-.15, .42), under(.25, .42), .015);
			tube(Mat::Steel, under(.25, .42), Vec3(.62, .47 * k, .835), .015);
			tube(Mat::Steel, under(-.66, .42), Vec3(-1.25, .36 * k, .87), .015);
		}
		const double bar = shellTop(-.66, .42) - .055;
		tube(Mat::Steel, Vec3(-.66, -.42, bar), Vec3(-.66, .42, bar), .017);
		tube(Mat::Steel, Vec3(-.67, -.52, .86), Vec3(-.67, .40, bar), .014);
	}

	/** Right-hand wheel (outer face +Y), centred on the hub, axle along Y. */
	static Mesh wheel(const VehicleParams& p, bool left)
	{
		Mesh m;
		const double R = p.wheelRadius, w = 0.155, r = 0.245;
		m.lathe(Mat::Rubber, {}, {{-w + .02, r}, {-w, r + .03}, {-w - .004, R - .05}, {-w + .012, R - .014}, {-w + .035, R - .002}, {-.078, R}, {-.076, R - .007}, {-.066, R - .007}, {-.064, R}, {-.005, R}, {-.003, R - .007}, {.007, R - .007}, {.009, R}, {.066, R}, {.068, R - .007}, {.078, R - .007}, {.080, R}, {w - .035, R - .002}, {w - .012, R - .014}, {w + .004, R - .05}, {w, r + .03}, {w - .02, r}}, 56);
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

	bool openCountry() const { return t.info.theme != Theme::NeonCoast; }
	bool nearStart(double s, double before = 250, double after = 180) const { return s > t.length - before || s < after; }
	bool tyreWall(int i, int s) const { const double k = t.at(i).curvature; return std::fabs(k) > 0.007 && s * k < 0; }
	/** Steel guardrail replaces the concrete wall on open country roads. */
	bool guardrail(int i, int s) const { return openCountry() && !nearStart(t.at(i).s) && !tyreWall(i, s) && !tyreWall(i + 1, s); }
	/** Smooth 0..1 noise along and across the ground, for dirt and wear. */
	static double patchy(double x, double y)
	{
		return .5 + .22 * std::sin(x * .71 + 1.7 * std::sin(y * .43)) + .18 * std::sin(y * 1.13 + 1.3 * std::sin(x * .57)) + .10 * std::sin(x * 2.9 + y * 2.3);
	}

	/** Solid wall behind the guardrails. Collision only: never drawn. */
	Mesh wallChunk(int from, int to) const
	{
		Mesh m;
		const double B = t.barrier();
		for (int s = -1; s <= 1; s += 2)
			for (int i = from; i < to; ++i)
			{
				if (!guardrail(i, s)) continue;
				const Vec3 a = at(i, s * (B + .25), .4), b = at(i + 1, s * (B + .25), .4), f = (b - a).norm(), r = Vec3(0, 0, 1).cross(f).norm();
				m.box(Mat::Concrete, (a + b) * .5, f, r, f.cross(r), {(b - a).len() * .5 + .05, .25, .8});
			}
		m.finish();
		return m;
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
				const double mid = std::max(c + .6, B - 2.2);
				const double cut[] = {c, std::min(c + .35, lerpd(c, mid, .15)), std::min(c + 1.0, lerpd(c, mid, .4)), std::min(c + 2.4, lerpd(c, mid, .7)), mid, std::max(mid + .1, B - .7), d};
				for (int k = 0; k < 6; ++k)
				{
					const double u = cut[k], v = cut[k + 1];
					s > 0 ? m.quad(vm, at(i, u), at(i + 1, u), at(i + 1, v), at(i, v)) : m.quad(vm, at(i, -v), at(i + 1, -v), at(i + 1, -u), at(i, -u));
				}
			}
			// Concrete base wall, 0.5 m thick so fast cars cannot tunnel through.
			for (int i = from; i < to; ++i)
			{
				if (guardrail(i, s)) continue; // see detailChunk and wallChunk
				const double a = B * s, b = (B + 0.5) * s, h = 0.95;
				const Vec3 a0 = at(i, a, -.3), a1 = at(i + 1, a, -.3), A0 = at(i, a, h), A1 = at(i + 1, a, h);
				const Vec3 b0 = at(i, b, -.3), b1 = at(i + 1, b, -.3), B0 = at(i, b, h), B1 = at(i + 1, b, h);
				if (s > 0) { m.quad(Mat::Concrete, a1, a0, A0, A1); m.quad(Mat::Concrete, b0, b1, B1, B0); m.quad(Mat::Concrete, A0, B0, B1, A1); std::swap(m[Mat::Concrete].idx[m[Mat::Concrete].idx.size() - 5], m[Mat::Concrete].idx[m[Mat::Concrete].idx.size() - 4]); std::swap(m[Mat::Concrete].idx[m[Mat::Concrete].idx.size() - 2], m[Mat::Concrete].idx[m[Mat::Concrete].idx.size() - 1]); }
				else { m.quad(Mat::Concrete, a0, a1, A1, A0); m.quad(Mat::Concrete, b1, b0, B0, B1); m.quad(Mat::Concrete, A0, A1, B1, B0); std::swap(m[Mat::Concrete].idx[m[Mat::Concrete].idx.size() - 5], m[Mat::Concrete].idx[m[Mat::Concrete].idx.size() - 4]); std::swap(m[Mat::Concrete].idx[m[Mat::Concrete].idx.size() - 2], m[Mat::Concrete].idx[m[Mat::Concrete].idx.size() - 1]); }
			}
		}
		// Bare earth where grass meets tarmac and rail; grime on kerbs. Materials blend by this.
		for (Mat k : {Mat::Grass, Mat::Sand, Mat::Sidewalk, Mat::Gravel, Mat::KerbRed, Mat::WhiteLine})
		{
			MeshPart& p = m[k];
			if (k == Mat::Grass || k == Mat::Sand || openCountry())
				for (const Vec3& q : p.v)
				{
					const double a = std::fabs(t.sample(q.x, q.y, from).lateral), n = patchy(q.x, q.y);
					p.shade.push_back(saturate(std::exp(-std::max(0.0, a - W) / 1.1) * (.55 + .9 * n) + std::exp(-std::fabs(a - B) / .8) * .8 * n + .5 * saturate(n - .72) * 3));
				}
		}
		m.finish();
		return m;
	}

	/** A flat ribbon on the road: s along, lateral and half-width given by functions of 0..1. */
	void ribbon(Mesh& m, Mat k, double s0, double s1, int n, const std::function<double(double)>& lat, const std::function<double(double)>& half, double lift) const
	{
		MeshPart& p = m[k];
		const int base = int(p.v.size());
		for (int i = 0; i <= n; ++i)
		{
			const double u = double(i) / n, s = lerpd(s0, s1, u);
			Vec3 up;
			const Vec3 a = t.pointAt(s, lat(u) - half(u), nullptr, &up), b = t.pointAt(s, lat(u) + half(u));
			p.add(a + up * lift, 0, s); p.add(b + up * lift, 1, s);
		}
		for (int i = 0; i < n; ++i) { const int q = base + 2 * i; p.tri(q, q + 2, q + 1); p.tri(q + 1, q + 2, q + 3); }
	}

	/** Age, kept sparse: sealed cracks, a few resurfaced patches, braking marks. */
	void roadWear(Mesh& m, int from, int to) const
	{
		Rng g(uint32_t(from * 7919 + 13));
		const double W = t.halfWidth, s0 = t.at(from).s, len = (to - from) * t.step;
		for (int k = 0; k < int(len / 26); ++k)
		{
			const double s = s0 + g.range(0, len), a = g.range(0, 6), w = g.range(.011, .022);
			if (g.next01() < .55) // across, wandering
			{
				const double y0 = g.range(-W + .4, 0), y1 = y0 + g.range(2.0, W), skew = g.range(-.8, .8);
				MeshPart& p = m[Mat::Tar];
				const int base = int(p.v.size()), n = 14;
				for (int i = 0; i <= n; ++i)
				{
					const double u = double(i) / n, q = s + skew * u + .16 * std::sin(u * 9 + a) + .07 * std::sin(u * 23 + a), y = lerpd(y0, std::min(y1, W - .4), u), e = w * (1 - .7 * std::fabs(2 * u - 1));
					p.add(t.pointAt(q - e, y) + Vec3(0, 0, .009), 0, u); p.add(t.pointAt(q + e, y) + Vec3(0, 0, .009), 1, u);
				}
				for (int i = 0; i < n; ++i) { const int q = base + 2 * i; p.tri(q, q + 1, q + 2); p.tri(q + 1, q + 3, q + 2); }
			}
			else
			{
				const double y = g.range(-W + .8, W - .8);
				ribbon(m, Mat::Tar, s, s + g.range(4, 11), 18, [=](double u) { return y + .12 * std::sin(u * 8 + a) + .05 * std::sin(u * 27 + a); }, [=](double u) { return w * (1 - .7 * std::fabs(2 * u - 1)); }, .009);
			}
		}
		if (g.next01() < .5) // one repair in roughly every 240 m
		{
			const double s = s0 + g.range(5, std::max(6.0, len - 14)), L = g.range(3, 9), y = g.range(-W + 1.6, W - 1.6), h = g.range(.6, 1.3);
			ribbon(m, Mat::Tar, s - .03, s + L + .03, 6, [=](double) { return y; }, [=](double) { return h + .03; }, .006);
			ribbon(m, Mat::Patch, s, s + L, 6, [=](double) { return y; }, [=](double) { return h; }, .009);
		}
	}

	/** Paint, fences, tyre walls, braking boards: no collision needed. */
	Mesh detailChunk(int from, int to) const
	{
		Mesh m;
		const double W = t.halfWidth, B = t.barrier();
		const Vec3 Z(0, 0, 1);
		roadWear(m, from, to);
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
				if (guardrail(i, s))
				{
					// Pressed W-beam on posts, drawn from both sides.
					static const double prof[7][2] = {{0, .74}, {-.055, .70}, {-.055, .65}, {.0, .585}, {-.055, .52}, {-.055, .47}, {0, .43}};
					for (int face = 0; face < 2; ++face)
						m.grid(2, 7, [&](double e, double j) { const double* q = prof[int(j)]; return at(i + int(e), s * (B + q[0]), q[1]); }, [](const Vec3&) { return Mat::Steel; }, face == 1);
					if (i % 2 == 0) m.box(Mat::Steel, at(i, s * (B + .09), .22), f, r, Z, {.05, .06, .50});
					if (i % 12 == 0) // marker posts with reflectors
					{
						const Vec3 q = at(i, s * (B - .55), 0);
						m.box(Mat::WhiteLine, q + Z * .42, f, r, Z, {.035, .055, .48});
						m.box(Mat::Rubber, q + Z * .76, f, r, Z, {.037, .057, .07});
						m.box(s > 0 ? Mat::KerbRed : Mat::BoardYellow, q + Z * .76, f, r, Z, {.040, .030, .045});
					}
				}
				if (outside && i % 5 == 0 && std::fabs(n.curvature) > .010 && openCountry()) // corner chevrons
				{
					const Vec3 q = at(i, s * (B + 1.1), 1.75);
					m.box(Mat::Steel, q - Z * .9, f, r, Z, {.03, .03, 1.1});
					m.box(Mat::WhiteLine, q, f, r, Z, {.015, .52, .42});
					for (int k = -1; k <= 1; k += 2)
					{
						const Vec3 az = (Z * k + r * double(s) * .75).norm(), ay = az.cross(f).norm();
						m.box(Mat::KerbRed, q - f * .018 - r * (s * -.02) + Z * (.17 * k), f, ay, az, {.004, .10, .25});
					}
				}
				if (i % 2 == 0 && !guardrail(i, s)) // catch fence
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
		}, false, t.info.theme == Theme::Desert ? 1 : 0); // finer where rock meets sand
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
		default: return country(seed);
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
				if (guardrail(i, s))
					for (int k = 0; k < (dry ? 1 : 3); ++k) // long grass behind the rail
					{
						const Vec3 p = at(i, s * (t.barrier() + .35 + 7 * g.next01() * g.next01())) + (at(i + 1, 0) - at(i, 0)) * g.next01();
						const TrackPoint q = t.sample(p.x, p.y);
						if (std::fabs(q.lateral) > t.barrier() + .2) out.push_back({Vec3(p.x, p.y, q.height), g.range(0, 2 * kPi), g.range(.32, .62) * (dry ? .7 : 1), i});
					}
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

	static constexpr int kPlantKinds = 8; // 0-2 broadleaf, 3-5 conifer, 6-7 shrub
	struct Plant { Placement at; int kind; };

	/** One plant, 1 unit = 1 m at scale 1. Leaves are textured cards lit as one rounded crown. */
	static Mesh plant(int kind, bool far = false)
	{
		Mesh m; Rng g(uint32_t(kind * 131 + 17));
		const Vec3 Z(0, 0, 1);
		auto limb = [&](const Vec3& a, const Vec3& b, double r0, double r1) {
			MeshPart& p = m[Mat::Bark];
			const Vec3 az = (b - a).norm(), ax = (std::fabs(az.z) > .8 ? Vec3(1, 0, 0) : Z).cross(az).norm(), ay = az.cross(ax);
			const int base = int(p.v.size()), n = 6;
			for (int j = 0; j <= n; ++j)
			{
				const double q = 2 * kPi * j / n; const Vec3 d = ax * std::cos(q) + ay * std::sin(q);
				p.add(a + d * r0, j / 3.0, 0); p.add(b + d * r1, j / 3.0, (b - a).len());
			}
			for (int j = 0; j < n; ++j) { const int q = base + 2 * j; p.tri(q, q + 2, q + 1); p.tri(q + 1, q + 2, q + 3); }
		};
		auto card = [&](Mat k, const Vec3& root, const Vec3& right, const Vec3& up, const Vec3& crown, double dark) {
			MeshPart& p = m[k];
			const int i = p.add(root - right, 0, 1);
			p.add(root + right, 1, 1); p.add(root + right + up, 1, 0); p.add(root - right + up, 0, 0);
			p.tri(i, i + 1, i + 2); p.tri(i, i + 2, i + 3);
			for (int j = 0; j < 4; ++j) { p.n.push_back((p.v[size_t(i + j)] - crown + Z * .5).norm()); p.shade.push_back(dark); }
		};
		if (kind >= 3 && kind < 6)
		{
			const double h = 13 + 2.0 * (kind - 3), r = 2.5 + .45 * (kind - 3);
			limb(Vec3(), Z * (h * .97), .20, .03);
			const int levels = far ? 9 : 19;
			for (int l = 0; l < levels; ++l)
			{
				const double u = (l + .3) / levels, z = h * (.10 + .88 * u), len = r * std::pow(1 - u, .75) + .35;
				const int n = far ? 5 : 8;
				for (int k = 0; k < n; ++k)
				{
					const double a = 2 * kPi * (k + .5 * (l & 1)) / n + g.range(-.25, .25), L = len * g.range(.78, 1.15);
					const Vec3 d(std::cos(a), std::sin(a), 0), side(-d.y, d.x, 0);
					const Vec3 out = (d + Z * g.range(-.42, -.12) + Z * (.35 * u)).norm();
					const Vec3 tilt = (side + Z * g.range(-.5, .5)).norm();
					card(Mat::Needle, Z * z, tilt * (L * (far ? .55 : .42)), out * L, Z * (z - 1.2), .45 * (1 - u));
				}
			}
			card(Mat::Needle, Z * (h * .90), Vec3(.35, 0, 0), Z * (h * .12), Z * (h * .8), 0);
			card(Mat::Needle, Z * (h * .90), Vec3(0, .35, 0), Z * (h * .12), Z * (h * .8), 0);
		}
		else
		{
			const bool shrub = kind >= 6;
			const double h = shrub ? 1.7 + .5 * (kind - 6) : 10.5 + 1.6 * kind, R = shrub ? 1.25 : 3.3 + .5 * kind;
			const Vec3 fork(g.range(-.3, .3), g.range(-.3, .3), h * .34), crown(0, 0, h * (shrub ? .45 : .64));
			if (!shrub) { limb(Vec3(0, 0, -.4), Vec3(0, 0, .5), .46, .30); limb(Vec3(0, 0, .5), fork, .30, .23); }
			const int lobes = shrub ? 4 : 8;
			for (int b = 0; b < lobes; ++b)
			{
				const double a = 2 * kPi * b / (lobes - 1) + g.range(-.3, .3), o = b == lobes - 1 ? 0 : R * g.range(.45, .66);
				const Vec3 c(std::cos(a) * o, std::sin(a) * o, b == lobes - 1 ? h * .82 : crown.z + h * g.range(-.16, .13));
				if (!shrub) limb(fork, c, .15, .04);
				const double rr = R * g.range(.42, .58);
				const int cards = far ? 9 : shrub ? 24 : 40;
				for (int k = 0; k < cards; ++k)
				{
					// Even spread over a flattened ball, leaning outward.
					const double cz = 1 - 2 * (k + .5) / cards, q = k * 2.39996 + b, sr = std::sqrt(1 - cz * cz);
					const Vec3 d(sr * std::cos(q), sr * std::sin(q), cz);
					const double depth = g.range(.62, 1.05), size = (shrub ? .42 : .86) * g.range(.8, 1.25) * (far ? 2.0 : 1);
					const Vec3 at0 = c + Vec3(d.x * rr, d.y * rr, d.z * rr * .8) * depth;
					const Vec3 up = (d * .7 + Vec3(g.range(-1, 1), g.range(-1, 1), g.range(-.2, 1))).norm();
					const Vec3 rt = up.cross(Vec3(g.range(-1, 1), g.range(-1, 1), g.range(-1, 1)).norm()).norm();
					const double low = saturate((crown.z + h * .1 - at0.z) / (h * .45));
					card(Mat::Leaf, at0 - up * size, rt * size, up * (2 * size), crown - Z * (h * .1), saturate(.55 * low + .7 * (1 - depth)));
				}
			}
		}
		m.finish();
		return m;
	}

	/** Woods in clumps with shrubs at their edges, and a few single trees by the road. */
	std::vector<Plant> plants(uint32_t seed) const
	{
		std::vector<Plant> out;
		if (!openCountry()) return out;
		Rng g(seed);
		const bool dry = t.info.theme == Theme::Desert;
		double x0, y0, x1, y1; bounds(dry ? 200 : 330, x0, y0, x1, y1);
		std::map<std::pair<int, int>, char> taken; // spacing on a 3.5 m grid
		const int want = dry ? 900 : 3200;
		for (int tries = 0; int(out.size()) < want && tries < want * 40; ++tries)
		{
			const double x = g.range(x0, x1), y = g.range(y0, y1);
			const double wood = std::sin(x * .013 + 2) * std::sin(y * .015 + 1) + .35 * std::sin(x * .041) * std::cos(y * .037);
			const double pick = g.next01();
			const bool shrub = dry || wood < .22;
			if (!dry && (wood < -.12 ? pick > .035 : wood < .22 ? pick > .5 : false)) continue;
			const TrackPoint q = t.sample(x, y);
			const double a = std::fabs(q.lateral);
			if (a < t.barrier() + (shrub ? 3.5 : 7)) continue;
			if (nearStart(q.s, 290, 200) && a < t.barrier() + 42) continue;
			char& cell = taken[{int(std::floor(x / 3.5)), int(std::floor(y / 3.5))}];
			if (cell) continue;
			cell = 1;
			const bool lone = !dry && wood < -.12;
			const int kind = shrub && !lone ? 6 + int(g.next01() * 2) : (!lone && std::sin(x * .021 + 4) + std::sin(y * .017) > g.range(-.5, .7)) ? 3 + int(g.next01() * 3) : int(g.next01() * 3);
			out.push_back({{Vec3(x, y, q.height - .12), g.range(0, 2 * kPi), kind >= 6 ? g.range(.6, 1.25) * (dry ? .6 : 1) : g.range(.72, 1.2), q.index}, kind});
		}
		return out;
	}

	/** Scanned boulder, turned and stretched so no two match. Its foot runs underground to suit slopes. */
	static void boulder(Mesh& m, const Vec3& b, double r, Rng& g)
	{
		MeshPart& p = m[Mat::Rock];
		const double yaw = g.range(0, 2 * kPi), sx = r * g.range(1.1, 1.5), sy = r * g.range(1.0, 1.4), sz = r * g.range(.9, 1.35);
		const double c = std::cos(yaw), s = std::sin(yaw);
		const int from = int(p.v.size());
		for (int i = 0; i < kBoulderVerts; ++i)
		{
			const double x = kBoulderV[i * 3] * .001 * sx, y = kBoulderV[i * 3 + 1] * .001 * sy, h = kBoulderV[i * 3 + 2] * .001;
			const double z = h < .10 ? -.55 * r : (h - .16) * sz;
			p.add(b + Vec3(x * c - y * s, x * s + y * c, z), x, y);
		}
		for (int i = 0; i < kBoulderTris; ++i) p.tri(from + kBoulderF[i * 3], from + kBoulderF[i * 3 + 1], from + kBoulderF[i * 3 + 2]);
	}

	/** Power line following the road; skips spans that would cross it. */
	void powerLine(Mesh& m, double side) const
	{
		const Vec3 Z(0, 0, 1);
		Vec3 last[3]; bool have = false;
		for (double s = 210; s < t.length - 280; s += 42)
		{
			Vec3 f; Vec3 b = t.pointAt(s, side, &f);
			const TrackPoint q = t.sample(b.x, b.y);
			f.z = 0; f = f.norm(); const Vec3 r = Z.cross(f);
			b.z = q.height;
			if (std::fabs(q.lateral) < t.barrier() + 4) { have = false; continue; }
			m.box(Mat::Wood, b + Z * 4.0, f, r, Z, {.13, .13, 4.6});
			m.box(Mat::Wood, b + Z * 7.9, f, r, Z, {.06, 1.15, .07});
			Vec3 now[3];
			for (int k = 0; k < 3; ++k)
			{
				now[k] = b + r * (k - 1.0) + Z * 8.17;
				m.box(Mat::Concrete, now[k] - Z * .09, f, r, Z, {.035, .035, .10});
			}
			const Vec3 mid = (now[1] + last[1]) * .5;
			if (have && std::fabs(t.sample(mid.x, mid.y).lateral) > t.barrier() + 1)
				for (int k = 0; k < 3; ++k)
					for (int e = 0; e < 8; ++e)
					{
						auto sag = [&](double u) { return last[k] + (now[k] - last[k]) * u - Z * (4 * .75 * u * (1 - u)); };
						const Vec3 a = sag(e / 8.0), c = sag((e + 1) / 8.0), d = (c - a).norm(), w = Z.cross(d).norm();
						m.box(Mat::Rubber, (a + c) * .5, d, w, d.cross(w), {(c - a).len() * .5, .014, .014});
					}
			for (int k = 0; k < 3; ++k) last[k] = now[k];
			have = true;
		}
	}

	/** Far ridgelines, so the world does not stop at the last tree. */
	void horizon(Mesh& m, double height) const
	{
		double x0, y0, x1, y1; bounds(380, x0, y0, x1, y1);
		const Vec3 c((x0 + x1) * .5, (y0 + y1) * .5, 0);
		const double ax = (x1 - x0) * .5, ay = (y1 - y0) * .5;
		m.grid(181, 9, [&](double i, double j) {
			const double a = 2 * kPi * i / 180, u = j / 8, k = 1.28 + 2.0 * u; // starts under the terrain's corners
			const double ridge = .55 + .22 * std::sin(a * 5 + 1) + .16 * std::sin(a * 11 + 4 * u) + .09 * std::sin(a * 23 + 7 * u);
			return Vec3(c.x + std::cos(a) * ax * k * 1.1, c.y + std::sin(a) * ay * k * 1.1, -6 + height * ridge * smooth01(u * 1.35));
		}, [](const Vec3&) { return Mat::Hill; }, false);
	}

	/** Rail fences, power line, barns and rocks for the countryside. */
	Mesh country(uint32_t seed) const
	{
		Mesh m; Rng g(seed);
		const Vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
		powerLine(m, -(t.barrier() + 8.5));
		for (int s = -1; s <= 1; s += 2) // paddock fences, in broken runs
		{
			Vec3 last; bool have = false;
			for (int i = 0; i < t.count(); i += 2)
			{
				const Vec3 p0 = at(i, s * (t.barrier() + 5.2));
				const TrackPoint q = t.sample(p0.x, p0.y);
				const bool on = std::sin(i * .021 + s) > -.35 && !nearStart(t.at(i).s, 290, 200) && std::fabs(q.lateral) > t.barrier() + 4.4;
				const Vec3 p(p0.x, p0.y, q.height);
				if (on) m.box(Mat::Wood, p + Z * .5, {.055, .055, .72});
				if (on && have && (p - last).len() < 7)
					for (double h : {.52, .98})
					{
						const Vec3 d = (p - last).norm(), w = Z.cross(d).norm();
						m.box(Mat::Wood, (p + last) * .5 + Z * h, d, w, d.cross(w), {(p - last).len() * .5, .022, .055});
					}
				last = p; have = on;
			}
		}
		double x0, y0, x1, y1; bounds(160, x0, y0, x1, y1);
		for (int k = 0, tries = 0; k < 7 && tries < 900; ++tries) // farm buildings on level ground
		{
			const double x = g.range(x0, x1), y = g.range(y0, y1), yaw = g.range(0, kPi);
			const TrackPoint q = t.sample(x, y);
			const double a = std::fabs(q.lateral);
			if (a < t.barrier() + 26 || a > 130 || nearStart(q.s, 330, 260)) continue;
			double lo = 1e9, hi = -1e9;
			for (double u : {-10.0, 10.0}) for (double v : {-7.0, 7.0}) { const double h = t.sample(x + u, y + v).height; lo = std::min(lo, h); hi = std::max(hi, h); }
			if (hi - lo > 2.4) continue;
			const Vec3 f(std::cos(yaw), std::sin(yaw), 0), r(-f.y, f.x, 0), b(x, y, lo);
			const double L = g.range(7, 10), D = g.range(4, 5.4), H = g.range(3.2, 4.4), rise = D * .62;
			m.box(Mat::Concrete, b + Z * ((hi - lo) * .5), f, r, Z, {L + .1, D + .1, (hi - lo) * .5 + .5});
			const Vec3 w = b + Z * (hi - lo);
			m.box(Mat::Wood, w + Z * (H * .5), f, r, Z, {L, D, H * .5});
			for (int e = -1; e <= 1; e += 2)
			{
				const Vec3 ay = (r * double(e) - Z * .62).norm(), n = f.cross(ay) * double(e);
				m.box(Mat::Steel, w + r * (e * D * .53) + Z * (H + rise * .47), f, ay, f.cross(ay), {L + .5, D * .64, .05});
				(void)n;
				const Vec3 c = w + f * (e * L), p0 = c - r * D + Z * H, p1 = c + r * D + Z * H, p2 = c + Z * (H + rise);
				MeshPart& p = m[Mat::Wood]; const int i = p.add(p0, 0, 0); p.add(p1, 1, 0); p.add(p2, .5, 1); e > 0 ? p.tri(i, i + 1, i + 2) : p.tri(i, i + 2, i + 1);
			}
			m.box(Mat::Bark, w + f * (L + .03) + Z * (H * .42), f, r, Z, {.04, D * .42, H * .42});
			for (int e = -1; e <= 1; ++e) m.box(Mat::Window, w + r * (D + .02) + f * (e * L * .55) + Z * (H * .58), f, r, Z, {.6, .04, .5});
			++k;
		}
		for (int k = 0; k < 420; ++k) // rocks in groups, off the mown strip
		{
			const int i = int(g.range(0, t.count())), n = 1 + int(g.next01() * 4);
			const double side = g.next01() < .5 ? -1 : 1, off = t.barrier() + g.range(2.5, 34);
			if (nearStart(t.at(i).s, 300, 210)) continue;
			for (int e = 0; e < n; ++e)
			{
				const Vec3 c = at(i, side * off) + Vec3(g.range(-2, 2), g.range(-2, 2), 0) * double(e);
				const TrackPoint q = t.sample(c.x, c.y);
				if (std::fabs(q.lateral) < t.barrier() + 2) continue;
				boulder(m, Vec3(c.x, c.y, q.height), g.range(.25, .7) * (e ? .7 : 1.5), g);
			}
		}
		horizon(m, 210);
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
				boulder(m, b, g.range(.4, 2.2), g);
			}
		}
		powerLine(m, t.barrier() + 9);
		horizon(m, 260);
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
};
} // namespace apex
