// Procedural geometry: GT car, wheels, circuit, terrain and trackside scenery.
// Output is plain triangle lists grouped by material. Winding: cross(b-a, c-a) points
// outward in component maths (the Unreal wrapper flips it to Unreal's convention).
#pragma once

#include <type_traits>
#include "ApexBoulder.h"
#include "ApexTrack.h"
#include <array>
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
	Brick, Stone, Paving, Atlas, YellowLine, BikeLane,
	Hood, Stripe, Sash,
	Trim, Dial, // cabin colour and instrument light, set per car
	Skin, Lip, Hair, Top, TopTrim, Bottoms, Shoe, Sole, Hat, Thread, Eye, Iris, // people, coloured per outfit
	Lens, RedLens, Chrome, Cast, Amber, Copper, LitPlastic, // clear and red lamp covers, reflectors, cast metal, indicators, pipes, fluid tanks
	Count
};
constexpr int kMatCount = int(Mat::Count);

struct MeshPart
{
	std::vector<Vec3> v, n;
	std::vector<double> uv; // pairs
	std::vector<double> shade; // per-vertex darkening, 0..1; empty means none. Below zero on clothes: worn lighter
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
	template <class MatFn>
	void grid(int nu, int nv, const std::function<Vec3(double, double)>& pos, const MatFn& matFn, bool flip = false, int refine = 0)
	{
		// The material may depend on position alone, or on position and grid coordinates.
		auto mat = [&](const Vec3& q, double u, double v) {
			if constexpr (std::is_invocable_v<MatFn, const Vec3&, double, double>) return matFn(q, u, v);
			else { (void)u; (void)v; return matFn(q); }
		};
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
			const Mat m = mat((a.p + b.p + c.p) * (1.0 / 3.0), (a.u + b.u + c.u) / 3.0, (a.v + b.v + c.v) / 3.0);
			if (depth > 0 && (mat(a.p, a.u, a.v) != m || mat(b.p, b.u, b.v) != m || mat(c.p, c.u, c.v) != m))
			{
				auto midp = [&](const Node& x, const Node& y) {
					const double u = .5 * (x.u + y.u), v = .5 * (x.v + y.v);
					// Only move edges the neighbouring triangle is certain to split too, or cracks open up.
					const bool shared = mat(x.p, x.u, x.v) != mat(y.p, y.u, y.v);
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
} // namespace apex
#include "ApexCity.h"
#include "ApexGarage.h"
namespace apex { struct ProfilePoint { double x, z; }; } // a point on a side profile
#include "ApexCabin.h"
#include "ApexParts.h"
namespace apex
{

// ---------------------------------------------------------------------------------------
// Car. Origin is the centre of mass, matching Vehicle; heights below are above ground.
// ---------------------------------------------------------------------------------------
class CarMesh
{
	/** Smooth curve through points listed nose to tail. Never overshoots, so panels stay free of ripples. */
	struct Curve
	{
		std::vector<double> x, y, m;
		Curve(std::initializer_list<std::pair<double, double>> k)
		{
			for (const auto& q : k) { x.push_back(-q.first); y.push_back(q.second); }
			const size_t n = x.size();
			std::vector<double> d(n, 0.0);
			for (size_t i = 0; i + 1 < n; ++i) d[i] = (y[i + 1] - y[i]) / (x[i + 1] - x[i]);
			m.assign(n, 0.0);
			m[0] = d[0]; m[n - 1] = d[n - 2];
			for (size_t i = 1; i + 1 < n; ++i) m[i] = d[i - 1] * d[i] <= 0 ? 0.0 : 2 * d[i - 1] * d[i] / (d[i - 1] + d[i]);
		}
		double operator()(double at) const
		{
			const double q = clampd(-at, x.front(), x.back());
			size_t i = 0;
			while (i + 2 < x.size() && q > x[i + 1]) ++i;
			const double h = x[i + 1] - x[i], t = (q - x[i]) / h, a = t * t, b = a * t;
			return (2 * b - 3 * a + 1) * y[i] + (b - 2 * a + t) * h * m[i] + (3 * a - 2 * b) * y[i + 1] + (b - a) * h * m[i + 1];
		}
	};
	struct P2 { double y, z; };
	/** Section through control points; `tight` near zero makes a point a crease, one makes it flow. */
	static P2 loft(const P2* c, const double* tight, int n, double h)
	{
		const int i = std::min(n - 2, int(h));
		const double t = h - i, a = t * t, b = a * t;
		auto tan = [&](int k) {
			const P2 lo = k > 0 ? c[k - 1] : P2{-c[1].y, c[1].z}, hi = k + 1 < n ? c[k + 1] : P2{2 * c[k].y - c[k - 1].y, c[k].z};
			return P2{(hi.y - lo.y) * .5 * tight[k], (hi.z - lo.z) * .5 * tight[k]};
		};
		const P2 m0 = tan(i), m1 = tan(i + 1);
		const double e0 = 2 * b - 3 * a + 1, e1 = b - 2 * a + t, e2 = 3 * a - 2 * b, e3 = b - a;
		return {e0 * c[i].y + e1 * m0.y + e2 * c[i + 1].y + e3 * m1.y, e0 * c[i].z + e1 * m0.z + e2 * c[i + 1].z + e3 * m1.z};
	}
	static double at(const std::vector<double>& k, double i)
	{
		const size_t a = size_t(clampd(std::floor(i), 0, double(k.size()) - 2));
		return lerpd(k[a], k[a + 1], i - double(a));
	}
	/** Grid lines that fall exactly on every panel edge: pairs of (position, steps to get there). */
	static std::vector<double> lines(double from, std::initializer_list<std::pair<double, int>> k)
	{
		std::vector<double> out{from};
		for (const auto& q : k) { const double a = out.back(); for (int i = 1; i <= q.second; ++i) out.push_back(lerpd(a, q.first, double(i) / q.second)); }
		return out;
	}
	static std::vector<double> mirrored(const std::vector<double>& half) // centre-out list to +side .. -side
	{
		std::vector<double> out(half.rbegin(), half.rend());
		for (size_t i = 1; i < half.size(); ++i) out.push_back(-half[i]);
		return out;
	}
	static bool in(double v, double a, double b) { return v > a && v < b; }
	/** Rear lamps on the tail patch, a out from the centre and v up: 0 bodywork, 1 dark housing, 2 lit. */
	static int tailPanel(int type, double a, double v, double inset)
	{
		auto box = [&](double a0, double a1, double v0, double v1) { return in(a, a0 + inset, a1 - inset) && in(v, v0 + inset, v1 - inset); };
		if (type == 1) // corner blocks: a lit frame round a dark centre
			return !box(.700, .967, .574, .926) ? 0 : in(a, .75, .917) && in(v, .649, .851) && !(in(a, .783, .884) && in(v, .699, .801)) ? 2 : 1;
		if (type == 2) // twin bars either side, dark between
			return !box(-1, .967, .674, .926) ? 0 : in(a, .30, .934) && (in(v, .724, .776) || in(v, .824, .876)) ? 2 : 1;
		if (type == 3) // slim line that hooks down at the corners
			return !(box(-1, .967, .799, .926) || box(.767, .967, .624, .926)) ? 0 : in(a, -1, .934) && (in(v, .849, .876) || (in(a, .85, .934) && in(v, .674, .876))) ? 2 : 1;
		if (type == 4) // three upright slats per side
		{
			const double q = (a - .55) / (7 / 60.0);
			return !box(.500, .967, .604, .926) ? 0 : in(q, 0, 3) && in(v, .654, .876) && q - std::floor(q) < .57 ? 2 : 1;
		}
		return !box(-1, .967, .724, .926) ? 0 : a < .934 && in(v, .80, .851) ? 2 : 1;
	}

public:
	static constexpr double kNose = 2.34, kTail = -2.26, kFront = 1.444, kRear = -1.206; // panel grid: ends and axles
	static constexpr double kArchF1 = 1.86, kArchF0 = .985, kArchR0 = -.780, kArchR1 = -1.62;
	/**
	 * One car's form. Body curves run along a shared panel grid (nose 2.34 .. tail -2.26) whose ends stretch to the
	 * real nose and tail; cabin curves use true positions, and `glass` maps the shared window grid onto them.
	 */
	struct Shape
	{
		double nose, tail, sweepNose, sweepTail;
		Curve halfWidthC, shoulderC, fenderC, valleyC, deckC, cabinC, railC, roofC, glassC;
		double quarter;                         // where the side glass ends, window grid
		int lamps, tails;                       // 0 blade, 1 blocks, 2 round pairs / 0 bar, 1 corner blocks, 2 twin bars, 3 hooked bar, 4 upright slats
		bool fourDoor, intake, exits;           // side intake, bonnet exits
		double mainA, mainLo, mainHi, slotA, slotLo, slotHi; // grille openings on the front patch
		double seat;                            // cabin moved forward by
		double wingX, wingZ, wingFoot, lipX, lipZ;

		double df = 0, dr = 0;                  // how far this car's axles sit from the grid's own arches

		/** Grid to car: each arch moves whole, so it stays round; the doors, nose and tail stretch to suit. */
		double real(double x) const
		{
			return x > kArchF1 ? lerpd(kArchF1 + df, nose, (x - kArchF1) / (kNose - kArchF1)) : x > kArchF0 ? x + df
				: x > kArchR0 ? lerpd(kArchR0 + dr, kArchF0 + df, (x - kArchR0) / (kArchF0 - kArchR0)) : x > kArchR1 ? x + dr
				: lerpd(kArchR1 + dr, tail, (kArchR1 - x) / (kArchR1 - kTail));
		}
		double grid(double x) const
		{
			return x > kArchF1 + df ? lerpd(kArchF1, kNose, (x - kArchF1 - df) / (nose - kArchF1 - df)) : x > kArchF0 + df ? x - df
				: x > kArchR0 + dr ? lerpd(kArchR0, kArchF0, (x - kArchR0 - dr) / (kArchF0 + df - kArchR0 - dr)) : x > kArchR1 + dr ? x - dr
				: lerpd(kArchR1, kTail, (kArchR1 + dr - x) / (kArchR1 + dr - tail));
		}
		double front() const { return kFront + df; }
		double rear() const { return kRear + dr; }
		double halfWidth(double x) const { return halfWidthC(x); }
		double shoulder(double x) const { return shoulderC(x); }
		double fender(double x) const { return fenderC(x); }
		double valley(double x) const { return valleyC(x); }
		double deck(double x) const { return deckC(x); }
		double cabin(double x) const { return cabinC(x); }
		double rail(double x) const { return railC(x); }
		double roof(double x) const { return roofC(x); }
		double belt(double x) const { return valleyC(grid(x)) + .012; }
		double railTop(double x) const { return std::max(belt(x) + .002, roof(x) - .042); }
		/** Nose and tail curve back towards the corners in plan. */
		double sweep(double x, double ay) const
		{
			const double s = sweepNose * smooth01((x - 1.05 - df) / (nose - 1.05 - df)) - sweepTail * smooth01((-1.45 + dr - x) / (-1.45 + dr - tail));
			return x - s * std::pow(ay / .93, 2.6);
		}
	};

	static const Shape& shape(int model)
	{
		static const std::array<Shape, kCarModels> s = [] {
		std::array<Shape, kCarModels> t = {{
			// Corriva GT: endurance coupe.
			{2.34, -2.26, .32, .17,
			{{2.34, .905}, {1.90, .960}, {1.444, .995}, {.80, .945}, {.10, .925}, {-.55, .955}, {-1.206, 1.008}, {-1.80, .985}, {-2.26, .930}},
			{{2.34, .500}, {1.95, .655}, {1.444, .775}, {.80, .748}, {.10, .765}, {-.55, .800}, {-1.206, .850}, {-1.80, .838}, {-2.26, .815}},
			{{2.34, .545}, {1.95, .712}, {1.60, .812}, {1.38, .836}, {.95, .822}, {.40, .836}, {-.10, .850}, {-.60, .878}, {-1.25, .928}, {-1.80, .915}, {-2.26, .885}},
			{{2.34, .560}, {1.95, .672}, {1.50, .745}, {1.00, .812}, {.40, .856}, {0, .866}, {-1.20, .893}, {-1.85, .900}, {-2.26, .905}},
			{{2.34, .570}, {1.95, .690}, {1.50, .772}, {1.00, .838}, {.40, .868}, {0, .875}, {-1.20, .900}, {-1.85, .908}, {-2.10, .918}, {-2.26, .938}},
			{{1.06, .62}, {.70, .705}, {.20, .748}, {-.40, .745}, {-1.0, .70}, {-1.5, .585}, {-1.86, .47}},
			{{1.06, .60}, {.70, .605}, {.20, .575}, {-.40, .552}, {-1.0, .505}, {-1.5, .43}, {-1.86, .37}},
			{{1.06, .842}, {.80, .952}, {.50, 1.078}, {.20, 1.180}, {-.10, 1.226}, {-.40, 1.224}, {-.80, 1.166}, {-1.20, 1.068}, {-1.60, .962}, {-1.86, .890}},
			{{1.06, 1.06}, {-1.86, -1.86}}, -1.05, 0, 0, false, true, true, .555, .16, .515, .335, .70, .775, 0, -1.96, 1.185, .89, -2.16, .935},
			// Pikelet RS: upright hot hatch, wheels at the corners.
			{2.13, -1.98, .24, .12,
			{{2.34, .860}, {1.90, .935}, {1.444, .985}, {.80, .930}, {.10, .920}, {-.55, .935}, {-1.206, .988}, {-1.80, .955}, {-2.26, .900}},
			{{2.34, .600}, {1.95, .720}, {1.444, .800}, {.80, .815}, {.10, .835}, {-.55, .860}, {-1.206, .895}, {-1.80, .900}, {-2.26, .875}},
			{{2.34, .660}, {1.95, .795}, {1.60, .862}, {1.38, .884}, {.95, .900}, {.40, .918}, {-.10, .932}, {-.60, .948}, {-1.25, .972}, {-1.80, .968}, {-2.26, .940}},
			{{2.34, .690}, {1.95, .800}, {1.50, .872}, {1.00, .922}, {.40, .946}, {0, .954}, {-1.20, .980}, {-1.85, .982}, {-2.26, .965}},
			{{2.34, .702}, {1.95, .816}, {1.50, .892}, {1.00, .940}, {.40, .960}, {0, .966}, {-1.20, .988}, {-1.85, .990}, {-2.10, .985}, {-2.26, .975}},
			{{1.06, .70}, {.70, .755}, {.20, .778}, {-.40, .772}, {-1.0, .757}, {-1.6, .72}, {-1.93, .665}},
			{{1.06, .64}, {.70, .650}, {.20, .632}, {-.40, .620}, {-1.0, .605}, {-1.6, .585}, {-1.93, .560}},
			{{1.06, .958}, {.80, 1.085}, {.50, 1.225}, {.20, 1.322}, {-.10, 1.362}, {-.60, 1.368}, {-1.20, 1.335}, {-1.58, 1.290}, {-1.70, 1.245}, {-1.86, 1.065}, {-1.93, .985}},
			{{1.06, 1.06}, {.16, .16}, {-.33, -.33}, {-.39, -.39}, {-.80, -1.62}, {-.82, -1.635}, {-1.62, -1.865}, {-1.64, -1.875}, {-1.86, -1.93}}, -.70, 1, 1, false, false, false, .62, .14, .49, .58, .70, .80, 0, -1.84, 1.50, 1.27, -1.66, 1.300},
			// Morrow 8: long bonnet, short deck, broad hips.
			{2.43, -2.36, .20, .12,
			{{2.34, .930}, {1.90, .975}, {1.444, 1.000}, {.80, .958}, {.10, .938}, {-.55, .968}, {-1.206, 1.020}, {-1.80, .998}, {-2.26, .945}},
			{{2.34, .655}, {1.95, .745}, {1.444, .800}, {.80, .788}, {.10, .798}, {-.55, .830}, {-1.206, .875}, {-1.80, .872}, {-2.26, .855}},
			{{2.34, .715}, {1.95, .806}, {1.60, .850}, {1.38, .864}, {.95, .862}, {.40, .870}, {-.10, .884}, {-.60, .912}, {-1.25, .958}, {-1.80, .952}, {-2.26, .925}},
			{{2.34, .725}, {1.95, .806}, {1.50, .850}, {1.00, .880}, {.40, .898}, {0, .905}, {-1.20, .925}, {-1.85, .932}, {-2.26, .930}},
			{{2.34, .745}, {1.95, .840}, {1.50, .896}, {1.00, .922}, {.40, .926}, {0, .926}, {-1.20, .936}, {-1.85, .946}, {-2.10, .956}, {-2.26, .966}},
			{{.80, .66}, {.50, .72}, {.10, .752}, {-.40, .750}, {-1.0, .71}, {-1.5, .62}, {-2.0, .50}},
			{{.80, .62}, {.50, .625}, {.10, .602}, {-.40, .580}, {-1.0, .53}, {-1.5, .46}, {-2.0, .40}},
			{{.80, .905}, {.55, 1.022}, {.30, 1.135}, {.05, 1.225}, {-.25, 1.274}, {-.55, 1.274}, {-1.00, 1.215}, {-1.40, 1.120}, {-1.80, 1.005}, {-2.0, .948}},
			{{1.06, .80}, {.16, .02}, {-.33, -.42}, {-.39, -.48}, {-.80, -.95}, {-.82, -.97}, {-1.62, -1.78}, {-1.64, -1.80}, {-1.86, -2.0}}, -.88, 2, 2, false, false, true, .60, .14, .415, .93, .565, .915, -.16, -2.06, 1.225, .93, -2.26, .985},
			// Ostrel S: four-door sports saloon.
			{2.29, -2.36, .27, .14,
			{{2.34, .890}, {1.90, .950}, {1.444, .985}, {.80, .940}, {.10, .930}, {-.55, .938}, {-1.206, .990}, {-1.80, .965}, {-2.26, .915}},
			{{2.34, .575}, {1.95, .700}, {1.444, .785}, {.80, .795}, {.10, .812}, {-.55, .835}, {-1.206, .868}, {-1.80, .872}, {-2.26, .855}},
			{{2.34, .630}, {1.95, .765}, {1.60, .838}, {1.38, .858}, {.95, .868}, {.40, .888}, {-.10, .902}, {-.60, .918}, {-1.25, .945}, {-1.80, .945}, {-2.26, .925}},
			{{2.34, .655}, {1.95, .765}, {1.50, .840}, {1.00, .890}, {.40, .914}, {0, .922}, {-1.20, .948}, {-1.85, .958}, {-2.26, .955}},
			{{2.34, .668}, {1.95, .784}, {1.50, .862}, {1.00, .908}, {.40, .926}, {0, .932}, {-1.20, .956}, {-1.85, .968}, {-2.10, .978}, {-2.26, .990}},
			{{1.10, .68}, {.70, .745}, {.20, .768}, {-.40, .768}, {-1.0, .738}, {-1.5, .66}, {-1.92, .55}},
			{{1.10, .62}, {.70, .637}, {.20, .618}, {-.40, .602}, {-1.0, .568}, {-1.5, .50}, {-1.92, .44}},
			{{1.10, .935}, {.80, 1.058}, {.50, 1.180}, {.20, 1.274}, {-.10, 1.322}, {-.50, 1.330}, {-.95, 1.288}, {-1.35, 1.185}, {-1.70, 1.055}, {-1.92, .978}},
			{{1.06, 1.10}, {.16, .16}, {-.33, -.20}, {-.39, -.26}, {-.80, -1.02}, {-.82, -1.04}, {-1.62, -1.70}, {-1.64, -1.72}, {-1.86, -1.92}}, -.84, 0, 3, true, false, false, .60, .15, .465, .40, .665, .84, 0, -2.06, 1.235, .955, -2.26, 1.008},
			// Zephra: mid-engined, cabin pushed forward, falling nose.
			{2.38, -2.22, .31, .20,
			{{2.34, .900}, {1.90, .965}, {1.444, 1.005}, {.80, .945}, {.10, .925}, {-.55, .975}, {-1.206, 1.025}, {-1.80, 1.000}, {-2.26, .950}},
			{{2.34, .450}, {1.95, .672}, {1.444, .782}, {.80, .735}, {.10, .748}, {-.55, .802}, {-1.206, .862}, {-1.80, .862}, {-2.26, .845}},
			{{2.34, .490}, {1.95, .738}, {1.60, .826}, {1.38, .840}, {.95, .796}, {.40, .800}, {-.10, .822}, {-.60, .872}, {-1.25, .945}, {-1.80, .940}, {-2.26, .905}},
			{{2.34, .492}, {1.95, .650}, {1.50, .738}, {1.00, .796}, {.40, .830}, {0, .848}, {-1.20, .900}, {-1.85, .916}, {-2.26, .905}},
			{{2.34, .500}, {1.95, .640}, {1.50, .708}, {1.00, .784}, {.40, .838}, {0, .858}, {-1.20, .918}, {-1.85, .934}, {-2.10, .940}, {-2.26, .945}},
			{{1.34, .56}, {.95, .675}, {.50, .738}, {0, .742}, {-.60, .69}, {-1.2, .56}, {-1.75, .42}},
			{{1.34, .55}, {.95, .578}, {.50, .565}, {0, .543}, {-.60, .49}, {-1.2, .40}, {-1.75, .32}},
			{{1.34, .775}, {1.00, .925}, {.70, 1.045}, {.40, 1.135}, {.10, 1.182}, {-.20, 1.184}, {-.60, 1.140}, {-1.00, 1.070}, {-1.40, .992}, {-1.75, .945}},
			{{1.06, 1.34}, {.16, .42}, {-.33, -.10}, {-.39, -.16}, {-.80, -.62}, {-.82, -.64}, {-1.62, -1.52}, {-1.64, -1.54}, {-1.86, -1.75}}, -.86, 3, 0, false, true, true, .42, .16, .46, .0, .70, .775, .16, -1.94, 1.200, .925, -2.12, .960},
			// Kestrine R: rear-engined coupe, one falling line from roof to tail, broad rear hips.
			{2.25, -2.33, .26, .19,
			{{2.34, .860}, {1.90, .925}, {1.444, .965}, {.80, .912}, {.10, .902}, {-.55, .945}, {-1.206, 1.015}, {-1.80, .985}, {-2.26, .900}},
			{{2.34, .520}, {1.95, .680}, {1.444, .800}, {.80, .775}, {.10, .785}, {-.55, .820}, {-1.206, .878}, {-1.80, .862}, {-2.26, .800}},
			{{2.34, .580}, {1.95, .775}, {1.60, .862}, {1.38, .880}, {.95, .858}, {.40, .852}, {-.10, .866}, {-.60, .895}, {-1.25, .950}, {-1.80, .925}, {-2.26, .850}},
			{{2.34, .575}, {1.95, .690}, {1.50, .764}, {1.00, .834}, {.40, .872}, {0, .884}, {-1.20, .915}, {-1.85, .908}, {-2.26, .855}},
			{{2.34, .590}, {1.95, .708}, {1.50, .784}, {1.00, .848}, {.40, .884}, {0, .894}, {-1.20, .930}, {-1.85, .925}, {-2.10, .902}, {-2.26, .872}},
			{{1.12, .64}, {.75, .712}, {.25, .742}, {-.35, .730}, {-.95, .672}, {-1.5, .575}, {-1.98, .47}},
			{{1.12, .60}, {.75, .612}, {.25, .590}, {-.35, .560}, {-.95, .505}, {-1.5, .43}, {-1.98, .36}},
			{{1.12, .868}, {.85, .985}, {.55, 1.122}, {.25, 1.232}, {-.05, 1.284}, {-.35, 1.280}, {-.80, 1.208}, {-1.25, 1.092}, {-1.70, .968}, {-1.98, .902}},
			{{1.06, 1.12}, {.16, .20}, {-.33, -.30}, {-.39, -.36}, {-.80, -.82}, {-.82, -.84}, {-1.62, -1.72}, {-1.64, -1.74}, {-1.86, -1.98}}, -.98, 0, 0, false, false, false, .46, .16, .42, .62, .60, .685, .06, -2.02, 1.215, .90, -2.22, .905},
			// Sorano Z: front straight-six coupe, long nose, short cabin over the rear wheels, ducktail.
			{2.36, -2.14, .34, .16,
			{{2.34, .885}, {1.90, .950}, {1.444, .988}, {.80, .932}, {.10, .910}, {-.55, .950}, {-1.206, 1.022}, {-1.80, .990}, {-2.26, .915}},
			{{2.34, .515}, {1.95, .672}, {1.444, .788}, {.80, .762}, {.10, .775}, {-.55, .815}, {-1.206, .875}, {-1.80, .872}, {-2.26, .850}},
			{{2.34, .565}, {1.95, .735}, {1.60, .832}, {1.38, .858}, {.95, .842}, {.40, .846}, {-.10, .858}, {-.60, .888}, {-1.25, .955}, {-1.80, .950}, {-2.26, .925}},
			{{2.34, .585}, {1.95, .705}, {1.50, .785}, {1.00, .842}, {.40, .872}, {0, .880}, {-1.20, .918}, {-1.85, .936}, {-2.26, .945}},
			{{2.34, .612}, {1.95, .748}, {1.50, .832}, {1.00, .880}, {.40, .894}, {0, .898}, {-1.20, .932}, {-1.85, .955}, {-2.10, .978}, {-2.26, 1.005}},
			{{.86, .64}, {.55, .705}, {.10, .735}, {-.40, .725}, {-.95, .675}, {-1.45, .57}, {-1.80, .46}},
			{{.86, .60}, {.55, .605}, {.10, .582}, {-.40, .552}, {-.95, .495}, {-1.45, .42}, {-1.80, .36}},
			{{.86, .878}, {.62, .988}, {.36, 1.106}, {.08, 1.205}, {-.22, 1.252}, {-.52, 1.246}, {-.95, 1.172}, {-1.35, 1.068}, {-1.65, .982}, {-1.80, .945}},
			{{1.06, .86}, {.16, .08}, {-.33, -.34}, {-.39, -.40}, {-.80, -.88}, {-.82, -.90}, {-1.62, -1.60}, {-1.64, -1.62}, {-1.86, -1.80}}, -.90, 3, 4, false, true, true, .52, .15, .50, .0, .70, .775, -.12, -1.90, 1.205, .93, -2.06, 1.010}}};
		for (int i = 0; i < kCarModels; ++i) { const VehicleParams p = chassis(i); t[size_t(i)].df = p.cgToFront() - kFront; t[size_t(i)].dr = -p.cgToRear() - kRear; }
		return t; }();
		return s[size_t(model < 0 || model >= kCarModels ? 0 : model)];
	}

	/**
	 * Bodywork of one of the original cars. Panels are lofted through creases, and every vent, lamp and
	 * shut line is cut into the surface along the grid, so edges stay clean and catch real shadows.
	 */
	static Mesh body(const VehicleParams& p, int model = 0, bool cabin = true)
	{
		Mesh m;
		const Shape& S = shape(model);
		const double cg = p.cgHeight, fx = S.front(), rx = S.rear(), axleZ = p.wheelRadius;
		const double archR = p.wheelRadius + 0.040;
		static constexpr double kSnap = .034; // wide enough that every row of the panel grid lands on the arch
		const Vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
		auto drop = [&](Vec3 v) { v.z -= cg; return v; };

		// Panel grid. Control lines out from the centre: 0 spine, 1 bonnet crease, 2 bonnet edge, 3 fender crown,
		// 4 shoulder crease, 5 door hollow, 6 lower crease, 7 sill, 8 and 9 floor.
		static const std::vector<double> U = lines(kNose, {{2.315, 4}, {2.27, 3}, {2.212, 3}, {2.200, 1}, {2.106, 5}, {2.06, 2}, {1.903, 6}, {1.897, 1}, {1.62, 12}, {1.614, 1}, {1.34, 14}, {1.054, 14},
			{.985, 3}, {.977, 1}, {.80, 7}, {.523, 9}, {.517, 1}, {-.10, 18}, {-.24, 5}, {-.246, 1}, {-.457, 8}, {-.463, 1}, {-.52, 2}, {-.528, 1}, {-.73, 9}, {-.738, 1}, {-.82, 4}, {-.826, 1}, {-1.60, 38}, {-1.957, 12}, {-1.963, 1}, {-2.18, 8}, {-2.235, 4}, {kTail, 4}});
		static const std::vector<double> V = mirrored(lines(0, {{.15, 2}, {.30, 2}, {.34, 1}, {.65, 3}, {.90, 2}, {.94, 1}, {1, 1}, {1.985, 6}, {2.015, 1}, {2.20, 2}, {2.24, 1}, {2.7467, 4}, {2.80, 1}, {2.84, 1}, {2.8733, 1}, {3, 1}, {3.70, 6}, {3.76, 1}, {4, 2}, {4.25, 2}, {4.30, 1}, {4.42, 1}, {5.15, 6}, {5.20, 1}, {6, 7}, {6.5, 4}, {6.6, 1}, {7, 3}, {8, 3}, {9, 2}}));
		const int NX = int(U.size()), NT = int(V.size());
		const bool blade = S.lamps == 0 || S.lamps == 3;
		const Cabin::Style& C = Cabin::style(model); const CabinFit fit = cabinFit(model, cg);
		// Open cabin. Its edge keeps to one grid line, just under the foot of the glass, so the waist stays clean.
		static constexpr double kLedge = 2.81;
		const double glassFoot = S.glassC(.985) - fit.fwd;
		auto section = [&](double i, double j) {
			const double x0 = at(U, i), t = at(V, j), h = std::fabs(t), side = t < 0 ? -1 : 1;
			static const Curve hollow{{2.34, .004}, {1.90, .022}, {1.0, .050}, {.30, .068}, {-.50, .045}, {-1.20, .020}, {-2.26, .012}};
			static const Curve crease{{2.34, .30}, {1.0, .29}, {-.55, .385}, {-1.6, .44}, {-2.26, .47}};
			static const Curve floor_{{2.34, .150}, {2.0, .110}, {-1.55, .110}, {-2.26, .285}};
			const double w = S.halfWidth(x0), sz = S.shoulder(x0), lz = crease(x0), fz = floor_(x0);
			const P2 c[10] = {{0, S.deck(x0)}, {.40, S.deck(x0) - .004}, {.58, S.valley(x0)}, {w - .145, S.fender(x0)}, {w, sz},
				{w - hollow(x0), lerpd(lz, sz, .55)}, {w - .010, lz}, {w - .045, fz + .035}, {w - .20, fz}, {0, fz}};
			static const double tight[10] = {1, .55, .8, 1.0, .22, 1, .15, .3, .3, 1};
			P2 q = loft(c, tight, 10, h);
			// Round the bumper corners over.
			const double e = std::max(1 - (kNose - x0) / .07, 1 - (x0 - kTail) / .08);
			if (e > 0) { const double k = 1 - std::sqrt(1 - std::min(1.0, e) * std::min(1.0, e)); q.y *= 1 - .035 * k; q.z = .36 + (q.z - .36) * (1 - .10 * k); }
			const double cx = S.real(x0) - fit.fwd;
			if (h < 3 && in(cx, C.rear, glassFoot))
			{
				const double half = fit.half(cx); const bool well = cx < C.front;
				double y1 = std::min(q.y, half - .004 - .6 * std::max(0.0, 2.8733 - h));
				if (h < kLedge) y1 = q.y * std::min(1.0, std::min(half - .030, well && cx < fit.wells ? .555 : 9.0) / loft(c, tight, 10, 2.7467).y);
				double lo = 0, hi = h; for (int k = 0; k < 18; ++k) { const double mid = (lo + hi) * .5; (loft(c, tight, 10, mid).y < y1 ? lo : hi) = mid; } // slide along the skin, not off it
				q = {y1, well && h < kLedge ? .30 : loft(c, tight, 10, hi).z};
			}
			double x = S.sweep(S.real(x0), std::fabs(q.y)), y = side * q.y, z = q.z;
			// Recesses, deepest where the air would enter or leave.
			if (S.intake && h > 4.27 && h < 5.18 && x0 < -.524 && x0 > -.734) y -= side * .105 * smooth01((-.50 - x0) / .20);        // cooling intake
			if (h > 4.27 && h < 5.18 && x0 < .981 && x0 > .80) y -= side * .060 * smooth01((x0 - .79) / .18);             // wheel-well vent
			if (S.exits && h > .32 && h < .92 && x0 < 1.617 && x0 > 1.34) z -= .048 * smooth01((x0 - 1.33) / .27);                   // radiator exits
			if (blade && h > 2.22 && h < 3.73 && x0 < 2.206 && x0 > 2.106) z -= .026 * smooth01((x0 - 2.09) / .09);                 // lamp housings
			for (double wx : {fx, rx})
			{
				const double dx = x - wx, dz = z - axleZ, r = std::sqrt(dx * dx + dz * dz);
				if (std::fabs(y) <= 0.60 || h > 8 || h < 2.7) continue; // the bonnet passes over the wheel
				if (r > archR - kSnap && h > 3.2) y = lerpd(y, side * (S.halfWidth(S.grid(wx)) + .002), smooth01((sz + .11 - z) / .13) * smooth01((h - 3.2) / .8) * std::exp(-std::pow(std::max(0.0, r - archR - kSnap) / .075, 2))); // rolled edge
				if (r > archR + kSnap) continue;
				const Vec3 rim(wx + dx * archR / r, 0, axleZ + dz * archR / r);
				if (std::fabs(r - archR) < kSnap) return drop({rim.x, y, rim.z}); // one clean ring on the body side
				y = side * 0.60;
			}
			return drop({x, y, z});
		};
		auto skin = [&](const Vec3& q, double i, double j) {
			const double x0 = at(U, i), h = std::fabs(at(V, j)), z = q.z + cg, ay = std::fabs(q.y);
			for (double wx : {fx, rx})
				if (ay > .5 && h > 2.7 && h < 8 && std::hypot(q.x - wx, z - axleZ) < archR + .002) return Mat::Rubber;
			if (h > 6.6) return Mat::Carbon;
			if (h > 6.5) return Mat::Accent;                                                      // coach line over the sill
			if (h < 2.8733 && in(S.real(x0) - fit.fwd, C.rear - .05, glassFoot)) return Mat::Interior;
			if (h < 3 && ay < S.cabin(S.real(x0)) - .004 && S.real(x0) < S.glassC(.985) && S.real(x0) > S.glassC(-1.60)) return Mat::Interior;       // under the glass
			if (in(h, 4.25, 5.20) && ((S.intake && in(x0, -.738, -.52)) || in(x0, .80, .985))) return Mat::Carbon;
			if (S.exits && in(h, .30, .94) && in(x0, 1.34, 1.62)) return Mat::Carbon;
			if (blade && in(h, 2.20, 3.76) && in(x0, 2.106, 2.212))
				return in(x0, 2.200, 2.212) ? Mat::HeadLight : Mat::Window;                         // running-light blade, smoked housing
			// Shut lines: doors, clamshell bonnet, rear deck.
			if (in(h, 1.985, 6.5) && (in(x0, .517, .523) || (S.fourDoor ? in(x0, -.246, -.240) || in(x0, -.826, -.820) : in(x0, -.463, -.457)))) return Mat::Rubber;
			if ((h < 2.2 || in(h, 3.76, 5.0)) && in(x0, 1.897, 1.903)) return Mat::Rubber;
			if (in(h, 1.985, 2.015) && (in(x0, 1.0, 1.897) || in(x0, -2.18, -1.86))) return Mat::Rubber;
			if (h < 4 && in(x0, -1.963, -1.957)) return Mat::Rubber;
			if (in(h, 4.30, 4.42) && (S.fourDoor ? in(x0, -.24, -.10) || in(x0, -.82, -.738) : in(x0, -.38, -.246))) return Mat::Rubber; // flush handle
			if (in(h, .15, .65)) return Mat::Stripe;
			if (h < 1.985 && in(x0, 1.0, 1.897)) return Mat::Hood;
			if (in(h, 5.20, 6) && in(x0, -.738, .98)) return Mat::Sash;
			return Mat::Paint;
		};
		m.grid(NX, NT, section, skin, false, 1);

		// Bumpers fill the open ends exactly: a patch whose border is the last body section.
		auto bumper = [&](bool rear) {
			const int nu = 121, nv = 41;
			const double end = rear ? NX - 1 : 0;
			auto edge = [&](double t) { size_t k = 0; while (k + 2 < V.size() && V[k + 1] > t) ++k; return section(end, double(k) + (V[k] - t) / (V[k] - V[k + 1])); };
			std::vector<Vec3> top, bottom, right, left;
			for (int i = 0; i < nu; ++i) { const double a = lerpd(-1, 1, double(i) / (nu - 1)); top.push_back(edge(4 * a)); bottom.push_back(edge(signd(a) * (9 - 2 * std::fabs(a)))); }
			for (int j = 0; j < nv; ++j) { const double b = double(j) / (nv - 1); right.push_back(edge(7 - 3 * b)); left.push_back(edge(-(7 - 3 * b))); }
			auto pick = [](const std::vector<Vec3>& k, double i) { const size_t a = std::min(k.size() - 2, size_t(i)); return k[a] + (k[a + 1] - k[a]) * (i - double(a)); };
			auto pos = [=, &S](double i, double j) {
				const double u = i / (nu - 1), v = j / (nv - 1), a = std::fabs(2 * u - 1);
				Vec3 q = pick(bottom, i) * (1 - v) + pick(top, i) * v + pick(left, j) * (1 - u) + pick(right, j) * u
					- (bottom.front() * ((1 - u) * (1 - v)) + bottom.back() * (u * (1 - v)) + top.front() * ((1 - u) * v) + top.back() * (u * v));
				q.x = S.sweep(rear ? S.tail : S.nose, std::fabs(q.y));
				const double out = rear ? -1 : 1;
				q.x += out * .030 * std::sin(kPi * v) * (1 - std::pow(a, 6));
				double cut = 0;
				if (!rear)
				{
					if (a < S.mainA && v > S.mainLo && v < S.mainHi) cut = .120;               // main intake
					if (a < S.slotA && in(v, S.slotLo, S.slotHi)) cut = .034;                  // upper slot
					if (S.lamps == 1 && in(a, .64, .94) && in(v, .70, .95)) cut = .030;  // block lamps
					if (in(a, S.mainA + .10, .925) && v > .20 && v < (S.lamps == 2 ? .49 : .640)) cut = .085 * smooth01((a - .60) / .2); // brake ducts
				}
				else
				{
					if (tailPanel(S.tails, a, v, .012) > 0) cut = .038;              // lamp panel
					if (a < .755 && v < .365) cut = .110;                          // diffuser mouth
					if (in(a, .800, .930) && v > .33 && v < .665) cut = .050;      // wheel-well outlets
				}
				q.x -= out * cut;
				return q;
			};
			m.grid(nu, nv, pos, [&](const Vec3&, double i, double j) {
				i = std::floor(i) + .5, j = std::floor(j) + .5; // whole panels change together, so edges stay straight
				const double a = std::fabs(2 * i / (nu - 1) - 1), v = j / (nv - 1);
				if (!rear)
				{
					if ((a < S.mainA + .012 && in(v, S.mainLo - .011, S.mainHi + .011)) || (in(a, S.mainA + .094, .934) && in(v, .199, S.lamps == 2 ? .501 : .651))) return Mat::Carbon;
					if (S.lamps == 1 && in(a, .634, .950) && in(v, .690, .960)) return Mat::Window;
					if (v < .101 || (S.slotA > 0 && a < S.slotA + .010 && in(v, S.slotLo - .012, S.slotHi + .012))) return S.lamps == 2 && v > .101 ? Mat::Window : Mat::Carbon;
					return in(a, .042, .158) ? Mat::Stripe : Mat::Paint;
				}
				if (const int k = tailPanel(S.tails, a, v, 0)) return k == 2 ? Mat::TailLight : Mat::Window;
				if (a < .767 && v < .376) return Mat::Carbon;
				if (in(a, .783, .934) && in(v, .324, .676)) return Mat::Carbon;
				return v < .15 ? Mat::Carbon : in(a, .042, .158) ? Mat::Stripe : Mat::Paint;
			}, rear, 0);
			return pos;
		};
		const auto front = bumper(false);
		const auto back = bumper(true);
		auto bars = [&](Mat k, const auto& pos, double i0, double i1, double j, int n, double depth, const Vec3& half) {
			for (int s = 0; s < n; ++s)
			{
				const Vec3 a = pos(lerpd(i0, i1, double(s) / n), j), b = pos(lerpd(i0, i1, double(s + 1) / n), j), ay = (b - a).norm();
				const Vec3 ax = ay.cross(Z).norm();
				m.box(k, (a + b) * .5 + X * depth, ax, ay, ax.cross(ay), {half.x, (b - a).len() * .5 + .002, half.z});
			}
		};
		const double g0 = 60 - 58 * S.mainA, g1 = 120 - g0, gLo = S.mainLo * 40 + 1, gHi = S.mainHi * 40 - 1;
		for (int k = 0; k < 7; ++k) bars(Mat::Rubber, front, g0, g1, lerpd(gLo, gHi, (k + .5) / 7), 14, .060, {.010, 0, .0025}); // fine grille: slats, then ribs
		for (int k = 1; k < 26; ++k)
		{
			const double i = lerpd(g0, g1, k / 26.0); const Vec3 lo = front(i, gLo - .6), hi = front(i, gHi + .6), az = (hi - lo).norm();
			m.box(Mat::Rubber, (lo + hi) * .5 + X * .056, Y.cross(az), Y, az, {.007, .0016, (hi - lo).len() * .5});
		}
		if (S.slotA > .2) for (int k = 0; k < (S.lamps == 2 ? 5 : 3); ++k) bars(Mat::Rubber, front, 60 - 58 * S.slotA, 60 + 58 * S.slotA, lerpd(S.slotLo, S.slotHi, (k + .5) / (S.lamps == 2 ? 5 : 3)) * 40, 12, .012, {.008, 0, .003});
		for (int k = 0; k < 3; ++k) for (int s = 0; s < 2; ++s) bars(Mat::Rubber, front, s ? 101 : 6, s ? 114 : 19, 12 + 4.5 * k, 3, .030, {.014, 0, .003});
		for (int e = 0; e < 2; ++e) // the game's own mark, front and rear
			mark(m, (e ? back(60, 27) : front(60, S.slotA > .1 ? S.slotHi * 40 + 2.2 : 34)) + X * (e ? -.004 : .004), X * (e ? -1 : 1), .026, .0032, Mat::Rim, Mat::KerbRed);
		if (S.lamps == 1 || S.lamps == 2) // lamps set into the front patch
			for (int side = -1; side <= 1; side += 2)
				for (int k = 0; k < (S.lamps == 1 ? 4 : 2); ++k)
				{
					if (S.lamps == 1)
					{
						const Vec3 c = front(60 + side * 60 * (k & 1 ? .855 : .725), k & 2 ? 36.0 : 30.0) + X * .008;
						m.box(Mat::Rim, c, X, Y, Z, {.008, .046, .026}); m.box(Mat::HeadLight, c + X * .006, X, Y, Z, {.006, .038, .008}); m.box(Mat::Window, c + X * .005 - Z * .015, X, Y, Z, {.005, .038, .005});
						continue;
					}
					const Vec3 c = front(60 + side * 60 * (k ? .82 : .64), 29.6) + X * .004; const double r = k ? .062 : .054;
					CityKit::tube(m, Mat::Rim, {c - X * .03, c + X * .020, c + X * .022, c + X * .008}, {r, r, r * .90, r * .80}, 28);
					CityKit::tube(m, Mat::HeadLight, {c + X * .010, c + X * .014, c + X * .014}, {r * .84, r * .82, r * .68}, 28);
					CityKit::disc(m, Mat::Window, c + X * .0085, X, r * .72, 28);
					m.ellipsoid(Mat::HeadLight, c + X * .008, {.012, r * .36, r * .36}, 16);
				}
		for (int k = 0; k < 3; ++k) for (int s = 0; s < 2; ++s) bars(Mat::Rubber, back, s ? 109 : 6, s ? 114 : 11, 16 + 4.0 * k, 2, -.022, {.012, 0, .003});

		// Lamp internals: three small LED modules a side in a bright bezel.
		if (blade) for (int s = -1; s <= 1; s += 2)
			for (double h : {2.55, 2.92, 3.29})
			{
				size_t j = 0, i = 0;
				while (V[j + 1] > s * h) ++j;
				while (U[i + 1] > 2.150) ++i;
				const Vec3 c = section(double(i), double(j)), n = (section(double(i), double(j) + s) - c).norm();
				const Vec3 ay = n.y < 0 ? n * -1 : n, ax = ay.cross(Z).norm();
				m.box(Mat::Rim, c + Z * .003, ax, ay, ax.cross(ay), {.016, .024, .004});
				m.box(Mat::HeadLight, c + Z * .005, ax, ay, ax.cross(ay), {.009, .017, .004});
			}
		if (S.exits) for (int s = -1; s <= 1; s += 2)
		{
			// Louvres in the bonnet exits and a blade in each cooling intake.
			for (int k = 0; k < 4; ++k)
			{
				const double x = 1.41 + .055 * k;
				const Vec3 ax = Vec3(.90, 0, .30).norm();
				m.box(Mat::Carbon, drop({S.real(x), .247 * s, S.deck(x) - .016}), ax, Y, ax.cross(Y), {.022, .118, .002});
			}
		}

		// Greenhouse. Lines: 0 centre, 1 roof, 2 rail crease, 3 waist, 4 tucked into the body.
		static const std::vector<double> GU = lines(1.06, {{.985, 3}, {.965, 1}, {.16, 30}, {.135, 1}, {-.33, 17}, {-.39, 2}, {-.80, 14}, {-.82, 1}, {-1.02, 7}, {-1.62, 20}, {-1.64, 1}, {-1.86, 7}});
		static const std::vector<double> GV = mirrored(lines(0, {{.18, 2}, {.79, 3}, {1, 2}, {1.74, 6}, {1.80, 1}, {2, 2}, {2.10, 1}, {2.16, 1}, {2.90, 9}, {2.96, 1}, {3, 1}, {4, 2}}));
		const int GX = int(GU.size()), GT = int(GV.size());
		// The quarter light's sloping edge falls on a grid line too: the lines lean over with it.
		size_t ql = 0; while (ql + 2 < GU.size() && GU[ql] > S.quarter) ++ql;
		const double qEdge = GU[ql], qFrame = GU[ql + 1];
		auto lean = [&](double gx, double h) { return h < 2.1 || h > 3.2 ? 0.0 : .22 * std::min(h - 2.1, .86) * saturate(1 - (gx > qEdge ? (gx - qEdge) / (-.39 - qEdge) : (qEdge - gx) / .55)); };
		auto shell = [&](double i, double j) {
			const double t = at(GV, j), h = std::fabs(t), gx = at(GU, i) + lean(at(GU, i), h), x = S.glassC(gx), top = S.roof(x), rt = S.railTop(x), wr = S.rail(x), wb = std::max(wr + .01, S.cabin(x)), b = S.belt(x);
			const P2 c[5] = {{0, top}, {wr * .60, lerpd(rt, top, .74)}, {wr, rt}, {wb, b}, {wb + .006, b - .09}};
			static const double tight[5] = {1, 1, .45, .25, .3};
			const P2 q = loft(c, tight, 5, h);
			// The screen's base bows forward, as laminated glass does.
			return drop({x + .10 * smooth01((gx - .1) / .9) * (.35 - std::pow(q.y / .62, 2)), (t < 0 ? -1 : 1) * q.y, q.z});
		};
		auto glazing = [&](const Vec3&, double i, double j) {
			const double x = at(GU, i), h = std::fabs(at(GV, j));
			if (x > .135)
			{
				if (h < 1.74 && in(x, .16, .965)) return Mat::Glass;
				if (h < 2.10) return Mat::Window;                              // black frit and pillar
			}
			if (h > 2.90 && h < 3) return Mat::Rubber;                       // waist seal
			if (in(h, 2.10, 2.96) && x < .74 && x > qFrame)
				return in(x, -.39, -.33) || h < 2.16 || x < qEdge ? Mat::Window : Mat::Glass;
			if (h < 1.80 && in(x, -1.64, -.80)) return h < 1.74 && in(x, -1.62, -.82) ? Mat::Glass : Mat::Window;
			return in(h, .18, .79) ? Mat::Stripe : Mat::Paint;
		};
		m.grid(GX, GT, shell, glazing, false, 2);
		{
			// Headlining: the same shell seen from inside, minus the glass.
			Mesh lining;
			lining.grid(GX, GT, shell, [&](const Vec3& q, double i, double j) { return glazing(q, i, j) == Mat::Glass ? Mat::Glass : Mat::Interior; }, true, 2);
			MeshPart &a = lining[Mat::Interior], &b = m[Mat::Interior];
			const int base = int(b.v.size());
			for (size_t i = 0; i < a.v.size(); ++i) b.add(a.v[i] - Z * .006, a.uv[2 * i], a.uv[2 * i + 1]);
			for (int i : a.idx) b.idx.push_back(base + i);
		}
		if (cabin) cockpit(m, cg, model);

		// Slim rolled lip around each wheel opening.
		for (int side = -1; side <= 1; side += 2)
			for (double wx : {fx, rx})
			{
				std::vector<std::pair<double, double>> ring;
				for (int k = 0; k <= 8; ++k) { const double a = -2.0 * kPi * k / 8 + kPi; ring.emplace_back(0.018 * std::cos(a), archR + 0.004 + 0.011 * std::sin(a)); }
				m.lathe(Mat::Carbon, drop({wx, (S.halfWidth(S.grid(wx)) - 0.010) * side, axleZ}), ring, 56, -0.42, kPi + 0.42);
			}
		// Splitter, following the plan shape of the nose.
		{
			const int n = 41;
			m.grid(4, n, [&](double i, double j) {
				const double t = lerpd(-1, 1, j / double(n - 1)), out = i < 0.5 || i > 2.5 ? -0.45 : 0.038;
				const double x = S.sweep(S.nose, .92 * std::fabs(t)) + out;
				return drop({std::fabs(t) > .62 ? std::max(x, fx + archR + .015) : x, t * (0.90 + std::max(0.0, out) * .6), i < 1.5 ? 0.112 : 0.092});
			}, [](const Vec3&) { return Mat::Carbon; }, true);
			for (int s = -1; s <= 1; s += 2) // stays
				m.box(Mat::Steel, drop({S.nose - .015, .30 * s, .150}), {.004, .004, .045});
		}
		for (int s = -1; s <= 1; s += 2) // side skirts
		{
			m.box(Mat::Carbon, drop({(fx + rx) * .5, 0.900 * s, 0.106}), {(fx - rx) * .5 - .465, 0.075, 0.009});
			m.box(Mat::Carbon, drop({rx + .506, 0.972 * s, 0.150}), {0.075, 0.004, 0.050});
		}
		// Diffuser and strakes.
		{
			const Vec3 ax = Vec3(0.93, 0, -0.30).norm();
			m.box(Mat::Carbon, drop({S.tail + .28, 0, 0.180}), ax, Y, ax.cross(Y), {0.27, 0.66, 0.008});
			for (int k = -3; k <= 3; ++k) m.box(Mat::Carbon, drop({S.tail + .24, 0.19 * k, 0.215}), {0.15, 0.004, 0.055});
		}
		// Rain light and twin exhausts.
		m.box(Mat::TailLight, drop({S.tail - 0.022, 0, 0.455}), {0.008, 0.045, 0.012});
		for (int s = -1; s <= 1; s += 2)
			for (int k = 0; k < 24; ++k) // tubes along X
			{
				const double a = 2 * kPi * k / 24, b = 2 * kPi * (k + 1) / 24;
				const Vec3 c = drop({S.tail - 0.055, 0.30 * s, 0.400});
				const Vec3 ra(0, std::cos(a), std::sin(a)), rb(0, std::cos(b), std::sin(b));
				m.quad(Mat::Steel, c + ra * .050, c + rb * .050, c + rb * .050 + X * .20, c + ra * .050 + X * .20);
				m.quad(Mat::Interior, c + rb * .043, c + ra * .043, c + ra * .043 + X * .20, c + rb * .043 + X * .20);
				m.quad(Mat::Steel, c + rb * .050, c + ra * .050, c + ra * .043, c + rb * .043);
			}
		// Mirrors on slim stalks, roof fin, tow eye, wiper.
		for (int s = -1; s <= 1; s += 2)
		{
			const double mz = S.valley(.5) - .851, mx = S.glassC(.62) - .62; // carried on the door, by the screen pillar
			const Vec3 c = drop({0.50 + mx, 0.930 * s, 1.000 + mz});
			MeshPart& shellPart = m[Mat::Paint];
			const size_t from = shellPart.v.size();
			m.ellipsoid(Mat::Paint, c, {0.085, 0.105, 0.052}, 24);
			for (size_t k = from; k < shellPart.v.size(); ++k) shellPart.v[k].x = std::max(shellPart.v[k].x, c.x - .030); // flat back
			m.box(Mat::Rim, c - X * .0305, {.001, .080, .036});
			const Vec3 az = Vec3(-.10, 0.80 * s, 0.42).norm(), ay = az.cross(X).norm();
			m.box(Mat::Carbon, drop({0.52 + mx, 0.795 * s, 0.935 + mz}), az.cross(ay) * -1, ay, az, {0.024, 0.005, 0.085});
		}
		m.ellipsoid(Mat::Carbon, drop({-0.62, 0, S.roof(-.62) + .005}), {0.075, 0.010, 0.040}, 16);
		{
			// Two wipers parked along the foot of the screen, following its curve.
			auto screen = [&](double gx, double y, double off) { const double x = S.glassC(gx); return drop({x + .10 * smooth01((gx - .1) / .9) * (.35 - std::pow(y / .62, 2)) + off * .4, y, shellTop(model, x, y) + off}); };
			for (int k = 0; k < 2; ++k)
			{
				std::vector<Vec3> wiper, arm; const double y0 = k ? .02 : -.50;
				for (int i = 0; i <= 10; ++i) wiper.push_back(screen(.930 - .012 * i / 10, y0 + .046 * i, .008));
				for (int i = 0; i <= 5; ++i) arm.push_back(screen(.975 - .050 * i / 5, y0 + .47 - .046 * i, .016));
				CityKit::tube(m, Mat::Rubber, wiper, std::vector<double>(wiper.size(), .005), 6); CityKit::tube(m, Mat::Carbon, arm, std::vector<double>(arm.size(), .006), 6);
			}
			for (int s = -1; s <= 1; s += 2) CityKit::post(m, Mat::Steel, drop({S.real(1.80), .40 * s, S.deck(1.80) - .006}), .013, .011, .012, 12); // bonnet pins
		}
		m.finish();
		return m;
	}

	static CarParts::Fit partsFit(const VehicleParams& p, int model) { const Shape& S = shape(model); auto tower = [&](double x) { return std::min(.690, S.fender(S.grid(x)) - .13); }; return {S.front(), S.rear(), S.nose, S.tail, p.cgHeight, p.halfTrack, std::min(tower(S.front()), S.valley(S.grid(S.front())) - .07), tower(S.rear())}; }

	/** Height of the cabin shell above a point, body coordinates with the ground at zero. */
	static double shellTop(int model, double x, double y)
	{
		const Shape& S = shape(model);
		const double ay = std::fabs(y), wr = S.rail(x), wb = std::max(wr + .01, S.cabin(x)), rt = S.railTop(x);
		if (ay < wr * .6) return lerpd(S.roof(x), lerpd(rt, S.roof(x), .74), ay / (wr * .6));
		if (ay < wr) return lerpd(lerpd(rt, S.roof(x), .74), rt, (ay - wr * .6) / (wr * .4));
		return lerpd(rt, S.belt(x) - .05, saturate((ay - wr) / (wb - wr)));
	}

	/** Where the cabin sits: forward for a mid engine, lower under a low roof, higher under a tall one. */
	static CabinFit cabinFit(int model, double cg)
	{
		const Shape& S = shape(model);
		const double fwd = S.seat, d = 1.226 - S.roof(fwd - .3), low = d > 0 ? std::min(d, .1) * 1.3 : std::max(d, -.14) * .8;
		return {fwd, low, cg, S.rear() + .47 - fwd, [&S, fwd, low](double x) { return S.belt(x + fwd) + low; }, [&S, fwd](double x) { return S.cabin(x + fwd); },
			[model, fwd, low](double x, double y) { return shellTop(model, x + fwd, y) + low; }};
	}
	/** What shows through the glass, all but the steering wheel. */
	static void cockpit(Mesh& m, double cg, int model = 0) { Cabin::build(m, cabinFit(model, cg), model); }
	/** Steering wheel about its hub, and where the hub and the driver's eyes go in the body. */
	static Mesh steering(int model)
	{
		Mesh m = Cabin::wheel(model);
		mark(m, {model == 2 || model == 5 ? -.0235 : model == 0 || model == 4 ? -.030 : -.0355, 0, .002}, {-1, 0, 0}, .017, .0018, Mat::Rim, Mat::KerbRed);
		m.finish(); return m;
	}
	static Vec3 hub(int model, double cg) { return cabinFit(model, cg).at(Cabin::hub()); }
	static Vec3 eye(int model, double cg) { return cabinFit(model, cg).at(Cabin::eye()); }

	/** The game's own mark: a rev counter's open arc with its needle in the red. `n` faces the viewer. */
	static void mark(Mesh& m, const Vec3& c, const Vec3& n, double size, double w, Mat ring, Mat needle)
	{
		const Vec3 up(0, 0, 1), right = up.cross(n).norm();
		auto on = [&](double deg, double r) { const double a = deg * kPi / 180; return c + right * (std::cos(a) * r) + up * (std::sin(a) * r); };
		auto stroke = [&](Mat k, const Vec3& a, const Vec3& b, double t) { const Vec3 ay = (b - a).norm(); m.box(k, (a + b) * .5, n, ay, n.cross(ay), {t, (b - a).len() * .5 + t * .4, t}); };
		for (int k = 0; k < 18; ++k) stroke(ring, on(225 - 15.0 * k, size), on(210 - 15.0 * k, size), w);
		stroke(needle, on(205, size * .22), on(25, size * .80), w);
	}

	/** Rear wing: 0 none, 1 lip, 2 GT wing, 3 double deck. */
	static Mesh wing(const VehicleParams& p, int model, int kind)
	{
		Mesh m;
		if (kind <= 0) return m;
		const Shape& S = shape(model);
		const Vec3 Y(0, 1, 0);
		auto drop = [&](Vec3 v) { v.z -= p.cgHeight; return v; };
		auto place = [&](Vec3 v) { return drop({v.x + S.wingX + 1.96, v.y, v.z + S.wingZ - 1.185}); };
		// Rear wing: cambered aerofoil, endplates, swan-neck supports from above.
		{
			auto foil = [&](double cx, double cz, double chord, double pitch, double span) {
				const int n = 33;
				m.grid(2, n, [&](double i, double j) {
					const double a = 2 * kPi * j / (n - 1);
					const double u = 0.5 * (1 + std::cos(a)); // 1 trailing .. 0 leading
					const double th = 0.6 * (0.2969 * std::sqrt(u) - 0.126 * u - 0.3516 * u * u + 0.2843 * u * u * u - 0.1036 * u * u * u * u);
					const double camber = -0.09 * 4 * u * (1 - u);
					const double lx = -u * chord, lz = (camber + (a < kPi ? th : -th)) * chord;
					return drop({cx + lx * std::cos(pitch) - lz * std::sin(pitch), (i > 0.5 ? 1 : -1) * span, cz - lx * std::sin(pitch) + lz * std::cos(pitch)});
				}, [](const Vec3&) { return Mat::Carbon; }, true);
			};
			if (kind == 1) { foil(S.lipX + .13, S.lipZ + .004, .19, .30, S.halfWidth(-2.1) * .80); m.finish(); return m; }
			foil(S.wingX, S.wingZ, 0.28, 0.12, 0.88);
			if (kind == 3) foil(S.wingX - .17, S.wingZ + .075, .16, .42, .88);
			for (int s = -1; s <= 1; s += 2)
			{
				// Endplate with a cut-back lower corner.
				const double y = .885 * s;
				const Vec3 e[5] = {place({-1.93, y, 1.225}), place({-2.27, y, 1.265}), place({-2.27, y, 1.115}), place({-2.17, y, 1.055}), place({-1.95, y, 1.085})};
				for (int f = -1; f <= 1; f += 2)
				{
					const Vec3 o = Y * (.004 * f);
					for (int k = 1; k + 1 < 5; ++k)
					{
						MeshPart& c = m[Mat::Carbon];
						const int q = c.add(e[0] + o, 0, 0); c.add(e[k] + o, 0, 1); c.add(e[k + 1] + o, 1, 1);
						f > 0 ? c.tri(q, q + 1, q + 2) : c.tri(q, q + 2, q + 1);
					}
				}
				for (int k = 0; k < 5; ++k) { const Vec3 a = e[k], b = e[(k + 1) % 5], o = Y * .004; m.quad(Mat::Carbon, a - o, b - o, b + o, a + o); }
				m.box(Mat::Accent, place({-2.10, y + .0046 * s, 1.170}), {.13, .0006, .006});
				const Vec3 a = drop({S.wingX + .18, 0.34 * s, S.wingFoot}), b = place({-1.95, 0.34 * s, 1.245}), c = place({-2.07, 0.34 * s, 1.215});
				for (int k = 0; k < 2; ++k)
				{
					const Vec3 p0 = k ? b : a, p1 = k ? c : b;
					const Vec3 az = (p1 - p0).norm(), ax = Y.cross(az).norm();
					m.box(Mat::Carbon, (p0 + p1) * 0.5, ax, Y, az, {0.017, 0.006, (p1 - p0).len() * 0.5 + 0.010});
				}
			}
		}
		m.finish();
		return m;
	}

	/** Bolt-on aero: 0 street (none), 1 track (canards, blades, deep splitter), 2 wide (adds arch flares). */
	static Mesh kit(const VehicleParams& p, int model, int kind)
	{
		Mesh m;
		if (kind <= 0) return m;
		const Shape& S = shape(model);
		const Vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
		auto drop = [&](Vec3 v) { v.z -= p.cgHeight; return v; };
		const int n = 41;
		m.grid(4, n, [&](double i, double j) {
			const double t = lerpd(-1, 1, j / double(n - 1)), out = i < 0.5 || i > 2.5 ? -.30 : .085;
			const double x = S.sweep(S.nose, .92 * std::fabs(t)) + out;
			return drop({std::fabs(t) > .60 ? std::max(x, S.front() + p.wheelRadius + .055) : x, t * (.93 + std::max(0.0, out) * .5), i < 1.5 ? .100 : .086});
		}, [](const Vec3&) { return Mat::Carbon; }, true);
		for (int s = -1; s <= 1; s += 2)
		{
			for (int k = 0; k < 2; ++k) // canards
			{
				const double y0 = .83 + .02 * k, z = .33 + .12 * k, x = std::max(S.sweep(S.nose, y0) - .06, S.front() + p.wheelRadius + .220); // clear of the tyre
				const Vec3 ax = Vec3(.94, -.05 * s, -.30).norm(), ay = (Y - ax * Y.dot(ax)).norm();
				m.box(Mat::Carbon, drop({x - .08, (y0 + .055) * s, z}), ax, ay, ax.cross(ay), {.11, .055, .003});
				m.box(Mat::Carbon, drop({x - .08, (y0 + .110) * s, z + .012}), ax, ay, ax.cross(ay), {.11, .003, .018});
			}
			CityKit::tube(m, Mat::Steel, {drop({S.nose + .045, .42 * s, .10}), drop({S.nose - .01, .42 * s, .24})}, {.005, .005}, 8);
			m.box(Mat::Carbon, drop({(S.front() + S.rear()) * .5, .965 * s, .088}), {(S.front() - S.rear()) * .5 - .485, .050, .005}); // skirt blade
			for (double x : {S.rear() + .546, S.front() - .584}) m.box(Mat::Carbon, drop({x, 1.008 * s, .118}), {.06, .003, .034});
			m.box(Mat::Carbon, drop({S.tail + .10, .80 * s, .20}), {.16, .004, .075});
			if (kind < 2) continue;
			for (double wx : {S.front(), S.rear()})
			{
				// Flare: a lipped arc standing proud of the arch, with exposed bolts.
				const double r = p.wheelRadius + .040, w = S.halfWidth(S.grid(wx));
				m.grid(5, 41, [&](double i, double j) {
					static const double out[5] = {-.012, .030, .046, .042, -.030}, up[5] = {.085, .050, .016, -.004, -.004};
					const double a = lerpd(-.36, kPi + .36, j / 40), fade = std::pow(std::sin(clampd((a + .36) / (kPi + .72), 0, 1) * kPi), .35);
					return drop({wx + std::cos(a) * (r + up[int(i)]), s * (w + out[int(i)] * lerpd(.25, 1, fade)), p.wheelRadius + std::sin(a) * (r + up[int(i)])});
				}, [](const Vec3&) { return Mat::Paint; }, s < 0);
				for (int k = 0; k < 8; ++k)
				{
					const double a = .12 + (kPi - .24) * k / 7; const Vec3 c = drop({wx + std::cos(a) * (r + .062), s * (w + .018), p.wheelRadius + std::sin(a) * (r + .062)});
					CityKit::tube(m, Mat::Steel, {c, c + Y * (.010 * s), c + Y * (.011 * s)}, {.009, .008, 0}, 8);
				}
			}
		}
		m.finish();
		return m;
	}

	/** Brake caliper: steers and rides with the wheel but does not spin. Right-hand side. */
	static Mesh caliper(bool left)
	{
		Mesh m;
		const double a0 = 2.35, a1 = 3.55;
		m.lathe(Mat::Caliper, {}, {{-.052, .118}, {-.052, .206}, {-.044, .214}, {.034, .214}, {.043, .206}, {.043, .118}, {.020, .112}}, 18, a0, a1);
		for (double a : {a0, a1}) { const Vec3 r(std::cos(a), 0, std::sin(a)), y(0, 1, 0); m.box(Mat::Caliper, r * .166 + y * -.004, r, y, r.cross(y), {.046, .046, .004}); }
		for (int k = 0; k < 3; ++k) { const double a = lerpd(a0, a1, (k + 1) / 4.0); const Vec3 c(std::cos(a) * .162, .042, std::sin(a) * .162); CityKit::tube(m, Mat::Steel, {c, c + Vec3(0, .006, 0), c + Vec3(0, .006, 0)}, {.017, .015, 0}, 14); }
		m.finish();
		if (left) m.mirrorY();
		return m;
	}

	/** Right-hand wheel (outer face +Y), centred on the hub, axle along Y. */
	static Mesh wheel(const VehicleParams& p, bool left, int style = 0)
	{
		Mesh m;
		const double R = p.wheelRadius, w = 0.155, r = 0.250;
		m.lathe(Mat::Rubber, {}, {{-w + .02, r}, {-w, r + .02}, {-w - .004, R - .045}, {-w + .012, R - .014}, {-w + .035, R - .002}, {-.078, R}, {-.076, R - .007}, {-.066, R - .007}, {-.064, R}, {-.005, R}, {-.003, R - .007}, {.007, R - .007}, {.009, R}, {.066, R}, {.068, R - .007}, {.078, R - .007}, {.080, R}, {w - .035, R - .002}, {w - .012, R - .014}, {w + .004, R - .045}, {w + .003, R - .060}, {w + .006, R - .064}, {w, r + .02}, {w - .02, r}}, 72);
		// Rim lip and barrel (inside faces).
		m.lathe(Mat::Rim, {}, {{w - .022, r + .001}, {w - .002, r + .006}, {w + .003, r + .001}, {w + .002, r - .006}, {w - .010, r - .012}, {w - .040, r - .018}, {-w + .02, r - .024}, {-w + .01, r}}, 72);
		m.lathe(Mat::Interior, {}, {{-.060, .001}, {-.060, r - .010}}, 40); // closes the view through the wheel
		m.lathe(Mat::Disc, {}, {{.012, .105}, {.012, .200}}, 56);
		m.lathe(Mat::Disc, {}, {{-.020, .200}, {-.020, .105}}, 56);
		m.lathe(Mat::Rubber, {}, {{-.020, .199}, {.012, .199}}, 56); // vented edge
		m.lathe(Mat::Steel, {}, {{.013, .001}, {.030, .070}, {.013, .105}}, 32);
		const Vec3 Yv(0, 1, 0);
		for (int k = 0; k < 30; ++k) // cross-drilling
		{
			const double a = 2 * kPi * k / 30, q = .125 + .025 * (k % 3);
			m.box(Mat::Rubber, Vec3(std::cos(a) * q, .0115, std::sin(a) * q), Vec3(std::cos(a), 0, std::sin(a)), Yv, Vec3(-std::sin(a), 0, std::cos(a)), {.0035, .001, .0035});
		}
		// Tapered spoke: rounded face, deep sides.
		auto spoke = [&](const Vec3& a, const Vec3& b, double wa, double wb, double da, double db) {
			const Vec3 z = (b - a).norm(), s = Yv.cross(z).norm(), o = z.cross(s).norm() * (z.cross(s).y > 0 ? 1 : -1);
			auto ring = [&](const Vec3& c, double hw, double d, int k) {
				const double u[6] = {-1, -.62, .62, 1, .80, -.80}, v[6] = {-.012, 0, 0, -.012, -d, -d};
				return c + s * (u[k] * hw) + o * v[k];
			};
			for (int k = 0; k < 6; ++k)
			{
				const int n = (k + 1) % 6;
				const Vec3 p0 = ring(a, wa, da, k), p1 = ring(a, wa, da, n), p2 = ring(b, wb, db, n), p3 = ring(b, wb, db, k);
				const Vec3 out = (p0 + p1 + p2 + p3) * .25 - ((a + b) * .5 - o * ((da + db) * .25));
				(p1 - p0).cross(p3 - p0).dot(out) > 0 ? m.quad(Mat::Rim, p0, p1, p2, p3) : m.quad(Mat::Rim, p3, p2, p1, p0);
			}
		};
		auto rimAt = [&](double b, double q, double y) { return Vec3(std::cos(b) * q, y, std::sin(b) * q); };
		if (style == 1) for (int k = 0; k < 10; ++k) spoke(rimAt(2 * kPi * k / 10, .040, .096), rimAt(2 * kPi * k / 10, r - .008, w - .012), .0170, .0115, .042, .022); // ten slim spokes
		if (style == 2) for (int k = 0; k < 5; ++k) // five blades with a cut-out edge
		{
			const double a = 2 * kPi * k / 5;
			spoke(rimAt(a, .036, .096), rimAt(a + .10, r - .008, w - .010), .034, .044, .044, .020);
			spoke(rimAt(a + .24, .110, .094), rimAt(a + .42, r - .008, w - .016), .006, .008, .024, .018);
		}
		if (style == 3) for (int k = 0; k < 12; ++k) for (int s = -1; s <= 1; s += 2) spoke(rimAt(2 * kPi * k / 12, .044, .094), rimAt(2 * kPi * k / 12 + s * .30, r - .008, w - .012), .0085, .0075, .030, .020); // crossed lace
		if (style == 4) // aero cover: ring of flat vanes between narrow slots
		{
			for (int k = 0; k < 16; ++k) spoke(rimAt(2 * kPi * k / 16, .085, .108), rimAt(2 * kPi * k / 16 + .16, r - .008, w - .012), .0145, .0385, .010, .010);
			m.lathe(Mat::Rim, {}, {{.098, .100}, {.112, .092}, {.112, .030}}, 40);
		}
		if (style == 0) for (int k = 0; k < 7; ++k) // seven split spokes, dished inwards
		{
			const double a = 2 * kPi * k / 7;
			auto on = [&](double b, double q, double y) { return Vec3(std::cos(b) * q, y, std::sin(b) * q); };
			spoke(on(a, .040, .098), on(a, .135, .106), .026, .019, .040, .034);
			for (int s = -1; s <= 1; s += 2) spoke(on(a + s * .035, .122, .105), on(a + s * .225, r - .008, w - .012), .0115, .0100, .032, .024);
		}
		m.lathe(Mat::Rim, {}, {{.050, .062}, {.092, .060}, {.100, .052}, {.100, .030}}, 32);
		m.lathe(Mat::Carbon, {}, {{.100, .031}, {.110, .029}, {.113, .022}, {.113, .001}}, 28); // centre cap
		for (int k = 0; k < 5; ++k)
		{
			const double a = 2 * kPi * (k + .5) / 5;
			m.box(Mat::Steel, Vec3(std::cos(a) * .043, .100, std::sin(a) * .043), {.0055, .008, .0055});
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
	bool guardrail(int i, int s) const { return (!openCountry() || !nearStart(t.at(i).s)) && !tyreWall(i, s) && !tyreWall(i + 1, s); }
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
				const bool kerb = t.hasKerb(i) && openCountry();
				const bool gravel = t.isGravel(i, s);
				const Mat vm = gravel ? Mat::Gravel : openCountry() ? verge() : Mat::Asphalt; // city streets are paved kerb to kerb
				const Mat km = kerb ? ((i & 1) ? Mat::KerbRed : Mat::WhiteLine) : openCountry() ? verge() : Mat::Asphalt;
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
		for (size_t i = road.shade.size(); i < road.v.size(); ++i) road.shade.push_back(.30 * patchy(road.v[i].x, road.v[i].y)); // gutters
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
		for (int k = 0; k < int(len / (openCountry() ? 26 : 9)); ++k)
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

	static constexpr double kPavement = 7.0; // kerb to building line
	/** Side streets meet the circuit on its straight parts. */
	std::vector<double> crossings() const
	{
		std::vector<double> out;
		if (openCountry()) return out;
		for (double s = 70, last = -1e9; s < t.length - 60; s += 2)
		{
			double bend = 0;
			for (double d = -16; d <= 16; d += 4) { Vec3 a, b; t.pointAt(s, 0, &a); t.pointAt(s + d, 0, &b); bend = std::max(bend, 1 - a.dot(b)); }
			if (bend < .002 && s - last > 88) { out.push_back(s); last = s; }
		}
		return out;
	}
	double toCrossing(double s) const { double d = 1e9; for (double c : crossings()) d = std::min(d, std::fabs(c - s)); return d; }
	bool seaside(int i, int s) const { return at(i, s * (t.barrier() + 12)).y < -14; }

	/** City street dressing: lane paint, cycle lane, stone kerbs, raised pavement and bollards. */
	void street(Mesh& m, int from, int to) const
	{
		const double W = t.halfWidth, B = t.barrier();
		const std::vector<double> cross = crossings();
		auto gap = [&](int i) { double d = 1e9; for (double c : cross) d = std::min(d, std::fabs(c - t.at(i).s)); return d; };
		const Vec3 Z(0, 0, 1);
		for (int i = from; i < to; ++i)
		{
			const double g0 = std::min(gap(i), gap(i + 1)), sNow = t.at(i).s;
			const bool open = g0 < 9.5, grid = sNow > t.length - 60 || sNow < 16;
			auto line = [&](Mat k, double a, double b, double lift) { strip(m, i, i + 1, {a, b}, [k](const Vec3&) { return k; }, lift); };
			if (!open && !grid) { line(Mat::YellowLine, -.22, -.11, .011); line(Mat::YellowLine, .11, .22, .011); }
			for (int s = -1; s <= 1; s += 2)
			{
				auto side = [&](Mat k, double a, double b, double lift) { s > 0 ? line(k, a, b, lift) : line(k, -b, -a, lift); };
				if (!open && !grid && i % 5 < 2) side(Mat::WhiteLine, W * .5 - .05, W * .5 + .05, .011);
				if (!open) { side(Mat::BikeLane, W + .30, W + 1.95, .008); side(Mat::WhiteLine, W + .18, W + .30, .011); side(Mat::WhiteLine, W + 1.95, W + 2.05, .011); }
				// Kerb stone, then slabs. Both drop to road level at side streets.
				const bool sea = seaside(i, s);
				const double h = g0 < 5 && !sea ? .025 : .15, C = B + .30, E = B + (sea ? 9.5 : kPavement);
				auto P = [&](int e, double off, double z) { return at(i + e, s * off, z); };
				auto face = [&](Mat k, const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d) { s > 0 ? m.quad(k, a, b, c, d) : m.quad(k, d, c, b, a); };
				face(Mat::Stone, P(0, B, -.05), P(1, B, -.05), P(1, B + .02, h), P(0, B + .02, h));
				face(Mat::Stone, P(0, B + .02, h), P(1, B + .02, h), P(1, C, h + .004), P(0, C, h + .004));
				const Mat slab = h < .1 ? Mat::Asphalt : Mat::Paving;
				const double cut[] = {C, B + 2, B + 4.5, E};
				for (int k = 0; k < 3; ++k) face(slab, P(0, cut[k], h), P(1, cut[k], h), P(1, cut[k + 1], h + .01), P(0, cut[k + 1], h + .01));
				face(Mat::Concrete, P(0, E, h + .01), P(1, E, h + .01), P(1, E, -2.5), P(0, E, -2.5));
				if (guardrail(i, s) && g0 > 5) CityKit::tube(m, Mat::Interior, {P(0, B + .30, h), P(0, B + .30, h + .80), P(0, B + .30, h + .82), P(0, B + .30, h + .92), P(0, B + .30, h + .95)}, {.075, .06, .075, .07, 0}, 7);
				if (sea) // promenade balustrade
				{
					const Vec3 a = P(0, E - .2, 0), b = P(1, E - .2, 0), f = (b - a).norm(), y = Z.cross(f).norm();
					for (double z : {.55, .85, 1.18}) m.box(z > 1 ? Mat::Building : Mat::Steel, (a + b) * .5 + Z * z, f, y, f.cross(y), {(b - a).len() * .5, z > 1 ? .07 : .02, z > 1 ? .04 : .02});
					m.box(Mat::Building, a + Z * .6, f, y, f.cross(y), {.05, .05, .58});
				}
				if (i % 23 == (s > 0 ? 4 : 15)) CityKit::tube(m, Mat::Interior, {at(i, s * W * .27, .006), at(i, s * W * .27, .012), at(i, s * W * .27, .012)}, {.36, .34, 0}, 18); // manhole
				if (i % 14 == 6 && !open) m.box(Mat::Interior, P(0, B - .28, .006), Vec3(t.at(i).tx, t.at(i).ty, 0), Vec3(-t.at(i).ty, t.at(i).tx, 0), Z, {.42, .22, .006}); // drain
			}
		}
		for (double c : cross)
		{
			const double a = t.at(from).s;
			if (c < a || c >= a + (to - from) * t.step) continue;
			for (int e = -1; e <= 1; e += 2)
			{
				for (double y = -B + .5; y < B - .4; y += 1.0) ribbon(m, Mat::WhiteLine, c + e * 7.2 - 1.4, c + e * 7.2 + 1.4, 1, [=](double) { return y; }, [](double) { return .25; }, .012);
				ribbon(m, Mat::WhiteLine, c + e * 9.6 - .2, c + e * 9.6 + .2, 1, [](double) { return 0; }, [=](double) { return B - .3; }, .011);
			}
		}
	}

	/** Paint, fences, tyre walls, braking boards: no collision needed. */
	Mesh detailChunk(int from, int to) const
	{
		Mesh m;
		const double W = t.halfWidth, B = t.barrier();
		const Vec3 Z(0, 0, 1);
		roadWear(m, from, to);
		if (!openCountry()) street(m, from, to);
		for (int s = -1; s <= 1; s += 2)
		{
			const double a = s > 0 ? W - .22 : -W + .10;
			if (openCountry()) strip(m, from, to, {a, a + .12}, [](const Vec3&) { return Mat::WhiteLine; }, 0.012);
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
				if (guardrail(i, s) && openCountry())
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

	/** Pit complex beside the start straight: garages, glazed hospitality floor, roof plant, race control tower and apron. */
	void pitBuilding(Mesh& m) const
	{
		const double B = t.barrier(), bay = 8.0, D = 14.0;
		const int bays = 19;
		const Vec3 o = t.pointAt(std::fmod(t.length - 30.0, t.length), B + 9.0), e = t.pointAt(-30.0 + bays * bay, B + 9.0);
		const Vec3 F = (e - o).norm(), R = Vec3(-F.y, F.x, 0).norm() * (Vec3(-F.y, F.x, 0).dot(t.pointAt(20, B + 20) - t.pointAt(20, B + 9)) > 0 ? 1 : -1), Z = F.cross(R).norm() * (F.cross(R).z > 0 ? 1 : -1);
		// a: along the straight, d: away from the track, z: up from the garage floor.
		auto P = [&](double a, double d, double z) { return o + F * a + R * d + Z * z; };
		auto box = [&](Mat k, double a0, double a1, double d0, double d1, double z0, double z1) {
			m.box(k, P((a0 + a1) / 2, (d0 + d1) / 2, (z0 + z1) / 2), F, Z.cross(F), Z, {(a1 - a0) / 2, (d1 - d0) / 2, (z1 - z0) / 2});
		};
		// A flat panel facing `out`, whichever way the corners run.
		auto panel = [&](Mat k, const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, const Vec3& out) {
			(b - a).cross(d - a).dot(out) > 0 ? m.quad(k, a, b, c, d) : m.quad(k, d, c, b, a);
		};
		auto post = [&](Mat k, double a, double d, double z0, double z1, double r, int seg) {
			for (int i = 0; i < seg; ++i)
			{
				const double u = 2 * kPi * i / seg, v = 2 * kPi * (i + 1) / seg;
				const Vec3 n0 = F * std::cos(u) + R * std::sin(u), n1 = F * std::cos(v) + R * std::sin(v), c = P(a, d, z0), c2 = P(a, d, z1);
				panel(k, c + n0 * r, c + n1 * r, c2 + n1 * r, c2 + n0 * r, n0 + n1);
				panel(k, c2, c2 + n0 * r, c2 + n1 * r, c2, Z);
			}
		};
		static const unsigned char font[10] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f}; // seven-segment strokes
		auto digit = [&](int n, double a, double z, double h, double d) {
			const double w = h * .5, s = h * .075; // seen from the track, so it reads towards -F or +F to suit
			const double dir = F.cross(Z).dot(R) > 0 ? 1 : -1;
			const double seg[7][4] = {{0, 1, w / 2, s}, {.5, .75, s, h / 4}, {.5, .25, s, h / 4}, {0, 0, w / 2, s}, {-.5, .25, s, h / 4}, {-.5, .75, s, h / 4}, {0, .5, w / 2, s}};
			for (int k = 0; k < 7; ++k)
				if (font[n] >> k & 1)
				{
					const double c = a + dir * seg[k][0] * w, q = z + seg[k][1] * h;
					box(Mat::Accent, c - seg[k][2], c + seg[k][2], d - .012, d, q - seg[k][3], q + seg[k][3]);
				}
		};
		Rng g(41);
		const double L = bays * bay, floor2 = 4.6, roofZ = 8.6;

		// Apron, drain and floor slab.
		box(Mat::Concrete, -6, L + 6, -7.6, D + 1, -.9, .04);
		box(Mat::Steel, -6, L + 6, -3.3, -3.05, .035, .046);
		box(Mat::BoardYellow, -2, L + 2, -1.55, -1.43, .035, .046);
		for (int i = 0; i < bays; ++i)
		{
			const double a = i * bay, a0 = a + .75, a1 = a + bay - .75, top = 3.45, back = 8.0;
			// Pier with a shadow gap and downpipe, lintel above the opening.
			box(Mat::Building, a - .75, a + .75, 0, .5, 0, floor2 - .35);
			box(Mat::Carbon, a - .02, a + .02, -.004, .01, 0, floor2 - .35);
			post(Mat::Steel, a + .45, -.07, .1, floor2 - .3, .05, 6);
			box(Mat::Rubber, a - .76, a + .76, -.02, .02, .04, .30);
			box(Mat::Building, a0, a1, 0, .5, top, floor2 - .35);
			// Open garage: walls, ceiling, light strips.
			panel(Mat::Building, P(a0, .5, 0), P(a0, back, 0), P(a0, back, top + .3), P(a0, .5, top + .3), F);
			panel(Mat::Building, P(a1, .5, 0), P(a1, back, 0), P(a1, back, top + .3), P(a1, .5, top + .3), F * -1);
			panel(Mat::Building, P(a0, back, 0), P(a1, back, 0), P(a1, back, top + .3), P(a0, back, top + .3), R * -1);
			panel(Mat::Interior, P(a0, .5, top + .3), P(a1, .5, top + .3), P(a1, back, top + .3), P(a0, back, top + .3), Z * -1);
			const double pick = g.next01();
			const double open = pick < .55 ? 1.0 : pick < .72 ? .45 : 0.0;
			if (open > 0)
			{
				for (int k = 0; k < 3; ++k) box(Mat::LitWindow, a0 + .5, a1 - .5, 1.6 + 2.2 * k, 1.75 + 2.2 * k, top + .20, top + .27);
				box(Mat::Carbon, a0 + .3, a1 - .3, back - .75, back - .02, .04, 1.0); // tool chests and worktop
				box(Mat::Steel, a0 + .28, a1 - .28, back - .78, back - .02, 1.0, 1.05);
				for (int k = 0; k < 6; ++k) box(Mat::Steel, a0 + .5 + k * .98, a0 + 1.35 + k * .98, back - .77, back - .75, .62, .66);
				box(i % 3 ? Mat::BoardBlue : Mat::Seat, a0 + .3, a1 - .3, back - .04, back - .01, 1.9, 3.1); // team board
				for (int k = 0; k < 2; ++k)
					if (g.next01() < .7) // tyre stacks
						for (int n = 0; n < 4; ++n) { post(Mat::TyreWall, k ? a1 - .55 : a0 + .55, 3.2 + 1.0 * k, .05 + n * .31, .33 + n * .31, .34, 14); post(Mat::Rim, k ? a1 - .55 : a0 + .55, 3.2 + 1.0 * k, .33 + n * .31, .335 + n * .31, .22, 10); }
				if (g.next01() < .6) { box(Mat::KerbRed, a0 + .15, a0 + .75, 5.2, 6.1, .12, 1.05); box(Mat::Rubber, a0 + .15, a0 + .75, 5.2, 6.1, .04, .12); }
			}
			// Sectional door: ribs, a glazed strip, runners.
			const double bottom = .05 + open * (top - .55);
			for (double z = top; z > bottom + .05; z -= .30)
			{
				const double lo = std::max(bottom, z - .285);
				const bool pane = !open && std::fabs(z - 2.25) < .16;
				box(pane ? Mat::Window : Mat::Steel, a0, a1, .22, .27, lo, z);
				box(Mat::Carbon, a0, a1, .235, .27, lo - .015, lo);
			}
			for (double x : {a0 + .03, a1 - .03}) box(Mat::Carbon, x - .05, x + .05, .17, .29, 0, top);
			// Garage number on a dark plate, wall light.
			const double c = a + bay / 2; const int n = i + 1;
			box(Mat::Carbon, c - .62, c + .62, -.03, 0, 3.56, 4.18);
			const double dir = F.cross(Z).dot(R) > 0 ? 1 : -1;
			digit(n / 10, c - .24 * dir, 3.67, .40, -.032); digit(n % 10, c + .24 * dir, 3.67, .40, -.032);
			box(Mat::LampGlow, a - .12, a + .12, -.10, -.02, 3.35, 3.42);
			box(Mat::Carbon, a - .15, a + .15, -.12, 0, 3.42, 3.50);

			// Hospitality floor: set-back glass wall behind a balcony.
			for (int k = 0; k < 5; ++k)
			{
				const double p0 = a + k * 1.6;
				box(g.next01() < .16 ? Mat::LitWindow : Mat::Window, p0 + .04, p0 + 1.56, 1.80, 1.84, floor2 + .12, roofZ - .75);
				box(Mat::Carbon, p0 - .04, p0 + .04, 1.70, 1.86, floor2, roofZ - .70);
			}
			box(Mat::Carbon, a, a + bay, 1.74, 1.86, floor2 + 2.35, floor2 + 2.42);
			for (int k = 0; k < 4; ++k) // balustrade
			{
				const double p0 = a + k * 2.0;
				box(Mat::Steel, p0 - .025, p0 + .025, -.52, -.47, floor2, floor2 + 1.08);
				for (int w = 0; w < 4; ++w) box(Mat::Steel, p0, p0 + 2.0, -.503, -.489, floor2 + .22 + .19 * w, floor2 + .235 + .19 * w);
			}
			if (i % 2 == 0) post(Mat::Steel, a, -.30, floor2, roofZ - .28, .075, 10);
		}
		box(Mat::Building, L - .75, L + .75, 0, .5, 0, floor2 - .35); // last pier
		// Slabs, handrail, soffit lights, roof edge.
		box(Mat::Concrete, -.9, L + .9, -.60, D, floor2 - .35, floor2);
		box(Mat::Carbon, -.95, L + .95, -.64, -.60, floor2 - .30, floor2 - .06);
		box(Mat::Steel, -.9, L + .9, -.53, -.46, floor2 + 1.08, floor2 + 1.13);
		box(Mat::Building, -.9, L + .9, 1.75, D, roofZ - .72, roofZ - .28);
		box(Mat::Building, -2.2, L + 2.2, -2.1, D + .6, roofZ - .28, roofZ);
		box(Mat::Carbon, -2.24, L + 2.24, -2.14, -2.08, roofZ - .34, roofZ + .10);
		for (int i = 0; i < bays * 2; ++i) box(Mat::LitWindow, i * 4.0 + 1.7, i * 4.0 + 2.3, .3, .42, roofZ - .30, roofZ - .275);
		// Upper parapet, rear and end walls with panel joints, doors and a stair.
		for (double z : {roofZ}) { box(Mat::Building, -2.2, L + 2.2, D + .35, D + .6, z, z + .7); box(Mat::Building, -2.2, -1.95, 2.2, D + .6, z, z + .7); box(Mat::Building, L + 1.95, L + 2.2, 2.2, D + .6, z, z + .7); }
		box(Mat::Building, -.9, L + .9, D - .25, D, 0, roofZ - .28);
		for (int end = 0; end < 2; ++end)
		{
			const double a = end ? L + .75 : -.9, s = end ? 1 : -1, face = end ? L + .9 : -.9;
			box(Mat::Building, a, a + .15, .5, D, 0, floor2 - .35);
			box(Mat::Building, a, a + .15, 1.84, D, floor2, roofZ - .72);
			for (double d : {3.5, 6.5, 9.5, 12.5}) box(Mat::Carbon, face - .012, face + .012, d - .012, d + .012, 0, roofZ - .72);
			box(Mat::Carbon, face - .03, face + .03, 4.4, 5.4, .04, 2.15);
			box(Mat::Window, face - .035, face + .035, 7.3, 8.7, floor2 + .9, floor2 + 2.3);
			for (int k = 0; k < 16; ++k) // outside stair to the balcony
			{
				const double q = face + s * (.35 + .0), d = 13.2 - k * .30;
				box(Mat::Steel, std::min(q, q + s * 1.1), std::max(q, q + s * 1.1), d, d + .29, (k + 1) * floor2 / 16 - .04, (k + 1) * floor2 / 16);
				if (k % 3 == 0) post(Mat::Steel, q + s * 1.1, d + .15, (k + 1) * floor2 / 16, (k + 1) * floor2 / 16 + 1.0, .02, 5);
			}
		}
		// Roof plant: air handlers with louvres, ducts, vents, rail.
		for (int i = 0; i < 9; ++i)
		{
			const double a = 6 + i * 13.5 + g.range(-2, 2), d = g.range(5, 8.5), l = g.range(1.2, 2.2);
			box(Mat::Steel, a - l, a + l, d, d + 2.2, roofZ + .25, roofZ + 1.75);
			box(Mat::Concrete, a - l - .15, a + l + .15, d - .15, d + 2.35, roofZ, roofZ + .25);
			for (int k = 0; k < 7; ++k) box(Mat::Carbon, a - l + .15, a + l - .15, d - .02, d, roofZ + .42 + .18 * k, roofZ + .52 + .18 * k);
			post(Mat::Carbon, a - l * .5, d + 1.1, roofZ + 1.75, roofZ + 1.90, .5, 14);
			if (i % 2) box(Mat::Steel, a + l, a + l + 3.2, d + .7, d + 1.3, roofZ + .5, roofZ + 1.0);
			post(Mat::Steel, a + l + 1.2, d + 3.4, roofZ, roofZ + 1.3, .11, 8);
		}
		// Race control tower: core, raked glass, wrap-around deck, mast.
		{
			const double a0 = L - 27, a1 = L - 13, d0 = -.4, d1 = 10, z1 = roofZ, z2 = 14.2, z3 = 17.4;
			box(Mat::Building, a0 + .6, a1 - .6, d0 + 1.4, d1 - .6, z1, z2);
			for (int f = 0; f < 2; ++f)
			{
				const double z = z1 + .75 + f * 2.6;
				for (int k = 0; k < 7; ++k)
				{
					const double p0 = a0 + 1.0 + k * 1.72;
					box(g.next01() < .3 ? Mat::LitWindow : Mat::Window, p0, p0 + 1.55, d0 + 1.34, d0 + 1.41, z, z + 1.5);
					box(Mat::Carbon, p0 - .03, p0 + 1.58, d0 + 1.28, d0 + 1.41, z - .08, z);
				}
			}
			box(Mat::Concrete, a0 - .9, a1 + .9, d0 - .3, d1 + .6, z2, z2 + .3);
			box(Mat::Carbon, a0 - .94, a1 + .94, d0 - .34, d0 - .3, z2 + .03, z2 + .24);
			box(Mat::Interior, a0 + .5, a1 - .5, d0 + 1.2, d1 - .4, z2 + .3, z2 + 1.1);
			// Glass leans outwards so controllers see the track without reflections.
			const Vec3 lo[4] = {P(a0 + .5, d0 + 1.2, z2 + 1.1), P(a1 - .5, d0 + 1.2, z2 + 1.1), P(a1 - .5, d1 - .4, z2 + 1.1), P(a0 + .5, d1 - .4, z2 + 1.1)};
			const Vec3 hi[4] = {P(a0 - .1, d0 + .6, z3), P(a1 + .1, d0 + .6, z3), P(a1 + .1, d1 + .2, z3), P(a0 - .1, d1 + .2, z3)};
			const Vec3 out[4] = {R * -1, F, R, F * -1};
			for (int s = 0; s < 4; ++s)
			{
				const int n = (s + 1) % 4, panes = s % 2 ? 6 : 8;
				panel(Mat::Window, lo[s], lo[n], hi[n], hi[s], out[s]);
				for (int k = 0; k <= panes; ++k)
				{
					const Vec3 p0 = lo[s] + (lo[n] - lo[s]) * (double(k) / panes), p1 = hi[s] + (hi[n] - hi[s]) * (double(k) / panes), az = (p1 - p0).norm(), ax = az.cross(out[s]).norm();
					m.box(Mat::Carbon, (p0 + p1) * .5, ax, az.cross(ax), az, {.035, .05, (p1 - p0).len() * .5});
				}
			}
			box(Mat::Building, a0 - .9, a1 + .9, d0 - .2, d1 + 1, z3, z3 + .35);
			box(Mat::Carbon, a0 - .94, a1 + .94, d0 - .24, d0 - .2, z3 + .05, z3 + .42);
			for (int k = 0; k <= 8; ++k) box(Mat::Steel, a0 - .85 + k * 1.96, a0 - .81 + k * 1.96, d0 - .24, d0 - .20, z2 + .3, z2 + 1.35);
			for (int k = 0; k < 3; ++k) box(Mat::Steel, a0 - .85, a1 + .85, d0 - .235, d0 - .205, z2 + .62 + .35 * k, z2 + .65 + .35 * k);
			post(Mat::Steel, a0 + 4, 5, z3, z3 + 6.5, .07, 8);
			for (int k = 0; k < 3; ++k) box(Mat::Steel, a0 + 3.2 - k * .1, a0 + 4.8 + k * .1, 4.98, 5.02, z3 + 3 + k * 1.1, z3 + 3.04 + k * 1.1);
			box(Mat::Steel, a0 + 8, a0 + 10.4, 4, 6, z3 + .35, z3 + 1.5);
			box(Mat::TailLight, a0 + 3.93, a0 + 4.07, 4.93, 5.07, z3 + 6.5, z3 + 6.65);
		}
		// Timing stands on the apron, one to every third garage.
		for (int i = 1; i < bays; i += 3)
		{
			const double a = i * bay + 2, d = -6.7;
			box(Mat::Carbon, a, a + 3.4, d, d + .7, .04, 1.05);
			box(Mat::BoardBlue, a, a + 3.4, d + .70, d + .72, .20, .95);
			for (double side : {-1.0, 1.0}) CityKit::hoarding(m, WallFrame(P(a + 1.7, side > 0 ? d + .725 : d - .005, 0), R * side), 3.3, .38, .80, .004, i);
			for (int k = 0; k < 4; ++k) box(Mat::Window, a + .15 + k * .80, a + .85 + k * .80, d + .28, d + .33, 1.35, 1.80);
			for (double x : {a + .06, a + 3.34}) box(Mat::Steel, x - .04, x + .04, d + .05, d + .13, 1.05, 2.55);
			box(Mat::Building, a - .25, a + 3.65, d - .35, d + 1.5, 2.55, 2.63);
			for (int k = 0; k < 3; ++k) { post(Mat::Steel, a + .7 + k, d + 1.15, .04, .78, .03, 6); post(Mat::Rubber, a + .7 + k, d + 1.15, .78, .86, .19, 12); }
		}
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
			CityKit::hoarding(m, WallFrame(c - f * .36, f * -1), 9.2, -.55, .60, .01, 0);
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
		if (!city) pitBuilding(m);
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
				CityKit::hoarding(m, WallFrame(p + Z * .5 - r * (signd(side) * .05), r * -signd(side)), 11.9, -.40, .40, .012, i / 14);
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
		double z = a < B + 4.0 ? q.height - 0.12 : q.height;
		if (t.info.theme != Theme::NeonCoast && q.lateral > 0 && a < B + 41)
		{
			// Level ground under the pit complex, graded back into the hill behind it.
			const double sd = q.s > t.length * .5 ? q.s - t.length : q.s;
			const double in = smooth01((B + 41 - a) / 14) * smooth01((sd + 62) / 18) * smooth01((160 - sd) / 18);
			if (in > 0)
			{
				const double z0 = t.pointAt(t.length - 30, B + 9).z, z1 = t.pointAt(122, B + 9).z;
				z = lerpd(z, lerpd(z0, z1, saturate((sd + 30) / 152)) - .14, in);
			}
		}
		return z;
	}

	/** Spectators filling the grandstands that landmarks() builds. */
	Mesh crowd() const
	{
		Mesh m; Rng g(77);
		const bool city = t.info.theme == Theme::NeonCoast;
		for (int k = city ? 2 : 0; k < (city ? 4 : 5); ++k)
		{
			Vec3 f; const Vec3 Z(0, 0, 1);
			const Vec3 o = t.pointAt(std::fmod(t.length - 170 + 62.0 * k, t.length), -(t.barrier() + 7.0), &f);
			f.z = 0; f = f.norm(); const Vec3 r = Z.cross(f);
			for (int row = 0; row < 14; ++row)
				for (double a = -26; a < 26; a += .62) // thinner towards the ends
					if (g.next01() < .62 - .012 * std::fabs(a)) spectator(m, o - r * (row * .95 + .1) + Z * (1.18 + row * .52) + f * (a + g.range(-.08, .08)), f, r, g);
		}
		m.finish();
		return m;
	}

	/** Someone in the stands, sitting or up on their feet, facing `r`. */
	static void spectator(Mesh& m, const Vec3& at, const Vec3& f, const Vec3& r, Rng& g)
	{
		static const Mat shirt[9] = {Mat::KerbRed, Mat::PastelCream, Mat::PastelMint, Mat::PastelPink, Mat::BoardBlue, Mat::Building, Mat::Carbon, Mat::Rubber, Mat::WhiteLine};
		static const Mat skin[3] = {Mat::Sand, Mat::Bark, Mat::Wood};
		const Vec3 Z(0, 0, 1); const bool up = g.next01() < .18;
		const double z0 = up ? .35 : 0, h = g.range(.50, .60), w = g.range(.19, .24), lean = g.range(-.04, .10);
		const Mat top = shirt[int(g.next01() * 9) % 9];
		const Vec3 b = at + Z * z0, s = b + Z * h + r * lean; // shoulders
		if (up) m.box(Mat::Rubber, at + Z * .1, f, r, Z, {.15, .10, .28});
		auto ring = [&](const Vec3& c, double x, double y, Vec3 (&o)[4]) { o[0] = c - f * x - r * y; o[1] = c + f * x - r * y; o[2] = c + f * x + r * y; o[3] = c - f * x + r * y; };
		auto skirt = [&](Mat k, const Vec3 (&lo)[4], const Vec3 (&hi)[4]) {
			for (int i = 0; i < 4; ++i) { const int n = (i + 1) & 3; if (f.cross(r).z > 0) m.quad(k, lo[i], lo[n], hi[n], hi[i]); else m.quad(k, lo[n], lo[i], hi[i], hi[n]); }
		};
		Vec3 a0[4], a1[4], n0[4]; ring(b, w * .82, .13, a0); ring(s, w, .11, a1); ring(s + Z * .07, .06, .06, n0);
		skirt(top, a0, a1); skirt(top, a1, n0);
		const Vec3 c = s + Z * .19 + r * .02; Vec3 h0[4], h1[4], h2[4]; ring(c - Z * .13, .05, .05, h0); ring(c, .085, .10, h1); ring(c + Z * .11, .06, .07, h2);
		const Mat tone = skin[int(g.next01() * 3) % 3], hair = g.next01() < .3 ? shirt[int(g.next01() * 6)] : Mat::Interior;
		skirt(tone, h0, h1); skirt(hair, h1, h2);
		if (f.cross(r).z > 0) m.quad(hair, h2[0], h2[1], h2[2], h2[3]); else m.quad(hair, h2[3], h2[2], h2[1], h2[0]);
		if (up && g.next01() < .6) for (int k = -1; k <= 1; k += 2) m.box(tone, s + f * (k * (w + .03)) + Z * .22, f, r, Z, {.035, .035, .26}); // arms up
	}

	/** Sand with bare rock on steep faces, cut along the line where one gives way to the other. */
	Mesh desertGround(double x0, double y0, int nx, int ny, double cell) const
	{
		Mesh m;
		struct Node { Vec3 p, n; double rock; };
		std::vector<Node> g(size_t(nx + 1) * size_t(ny + 1));
		const size_t w = size_t(ny + 1);
		for (int i = 0; i <= nx; ++i) for (int j = 0; j <= ny; ++j)
		{
			const double x = x0 + i * cell, y = y0 + j * cell, e = 7.0;
			// The steeper side counts, so ridges and gullies between two faces stay rock.
			const double h = t.hills(x, y);
			const double gx = .86 * std::max(std::fabs(t.hills(x + e, y) - h), std::fabs(h - t.hills(x - e, y))), gy = .86 * std::max(std::fabs(t.hills(x, y + e) - h), std::fabs(h - t.hills(x, y - e)));
			const double ragged = 1.1 * (std::sin(x * .21 + 2.0 * std::sin(y * .13)) + std::sin(y * .27 + 1.7 * std::sin(x * .17)));
			double rock = std::sqrt(gx * gx + gy * gy) - 4.0 + .55 * ragged;
			if (rock > 0) rock = std::min(rock, std::fabs(t.sample(x, y).lateral) - t.barrier() - 12);
			g[size_t(i) * w + size_t(j)] = {Vec3(x, y, terrainHeight(x, y)), Vec3(), std::fabs(rock) < 1e-6 ? 1e-6 : rock};
		}
		auto each = [&](const std::function<void(Node&, Node&, Node&)>& f) {
			for (size_t i = 0; i < size_t(nx); ++i) for (size_t j = 0; j < size_t(ny); ++j)
			{
				Node *a = &g[i * w + j], *b = a + w, *c = a + 1, *d = b + 1;
				f(*a, *b, *c); f(*c, *b, *d);
			}
		};
		each([](Node& a, Node& b, Node& c) { const Vec3 n = (b.p - a.p).cross(c.p - a.p); a.n += n; b.n += n; c.n += n; });
		for (Node& k : g) k.n = k.n.norm();
		std::vector<int> id[2]; id[0].assign(g.size(), -1); id[1].assign(g.size(), -1);
		auto add = [&](Mat k, const Vec3& p, const Vec3& n) {
			MeshPart& q = m[k]; const int i = q.add(p, p.x, p.y);
			q.n.resize(q.v.size()); q.n[size_t(i)] = n; return i;
		};
		each([&](Node& a, Node& b, Node& c) {
			const Node* v[3] = {&a, &b, &c};
			for (int side = 0; side < 2; ++side) // keep the sand part, then the rock part
			{
				const Mat k = side ? Mat::Rock : Mat::Sand; int poly[4], n = 0;
				for (int e = 0; e < 3; ++e)
				{
					const Node &p = *v[e], &q = *v[(e + 1) % 3];
					if ((p.rock > 0) == (side == 1)) { int& s = id[side][size_t(&p - g.data())]; if (s < 0) s = add(k, p.p, p.n); poly[n++] = s; }
					if ((p.rock > 0) != (q.rock > 0))
					{
						const Node &lo = &p < &q ? p : q, &hi = &p < &q ? q : p; // same order from both triangles, so no cracks
						const double u = lo.rock / (lo.rock - hi.rock);
						poly[n++] = add(k, lo.p + (hi.p - lo.p) * u, (lo.n + (hi.n - lo.n) * u).norm());
					}
				}
				for (int e = 2; e < n; ++e) m[k].tri(poly[0], poly[e - 1], poly[e]);
			}
		});
		return m;
	}

	/** Terrain tile; bounds() gives the area to cover. */
	Mesh terrain(double x0, double y0, int nx, int ny, double cell) const
	{
		if (t.info.theme == Theme::Desert) return desertGround(x0, y0, nx, ny, cell);
		Mesh m;
		m.grid(nx + 1, ny + 1, [&](double i, double j) { const double x = x0 + i * cell, y = y0 + j * cell; return Vec3(x, y, terrainHeight(x, y)); }, [&](const Vec3& c) {
			return t.info.theme != Theme::NeonCoast ? Mat::Grass : c.y < -30 ? Mat::Sand : Mat::Sidewalk;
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
	static Mesh plant(int kind, bool distant = false)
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
			const int levels = distant ? 9 : 19;
			for (int l = 0; l < levels; ++l)
			{
				const double u = (l + .3) / levels, z = h * (.10 + .88 * u), len = r * std::pow(1 - u, .75) + .35;
				const int n = distant ? 5 : 8;
				for (int k = 0; k < n; ++k)
				{
					const double a = 2 * kPi * (k + .5 * (l & 1)) / n + g.range(-.25, .25), L = len * g.range(.78, 1.15);
					const Vec3 d(std::cos(a), std::sin(a), 0), side(-d.y, d.x, 0);
					const Vec3 out = (d + Z * g.range(-.42, -.12) + Z * (.35 * u)).norm();
					const Vec3 tilt = (side + Z * g.range(-.5, .5)).norm();
					card(Mat::Needle, Z * z, tilt * (L * (distant ? .55 : .42)), out * L, Z * (z - 1.2), .45 * (1 - u));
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
				const int cards = distant ? 9 : shrub ? 24 : 40;
				for (int k = 0; k < cards; ++k)
				{
					// Even spread over a flattened ball, leaning outward.
					const double cz = 1 - 2 * (k + .5) / cards, q = k * 2.39996 + b, sr = std::sqrt(1 - cz * cz);
					const Vec3 d(sr * std::cos(q), sr * std::sin(q), cz);
					const double depth = g.range(.62, 1.05), size = (shrub ? .42 : .86) * g.range(.8, 1.25) * (distant ? 2.0 : 1);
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
		if (!openCountry())
		{
			Rng g(seed);
			for (int s = -1; s <= 1; s += 2)
				for (double d = 6; d < t.length; d += 13)
				{
					const Vec3 p = t.pointAt(d, s * (t.barrier() + 3.05)); const TrackPoint q = t.sample(p.x, p.y);
					if (toCrossing(d) < 11 || seaside(q.index, s) || std::fabs(q.lateral) < t.barrier() + 3.01) continue;
					out.push_back({{Vec3(p.x, p.y, q.height - .12), g.range(0, 2 * kPi), g.range(.66, .92), q.index}, int(g.next01() * 3) % 3});
				}
			return out;
		}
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

		// Terraces along the circuit, broken by side streets.
		struct Lot { Vec3 c, f; double hx, hy; };
		std::vector<Lot> lots;
		auto apart = [](const Lot& a, const Lot& b) {
			const Vec3 d = b.c - a.c, ax[4] = {a.f, {-a.f.y, a.f.x, 0}, b.f, {-b.f.y, b.f.x, 0}};
			for (const Vec3& n : ax)
				if (std::fabs(d.x * n.x + d.y * n.y) > a.hx * std::fabs(n.dot(ax[0])) + a.hy * std::fabs(n.dot(ax[1])) + b.hx * std::fabs(n.dot(ax[2])) + b.hy * std::fabs(n.dot(ax[3])) - .05) return true;
			return false;
		};
		auto fits = [&](const Lot& l, double clear) {
			const Vec3 r(-l.f.y, l.f.x, 0);
			for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j) { const Vec3 p = l.c + l.f * (l.hx * i) + r * (l.hy * j); if (distance(p.x, p.y) < clear) return false; }
			for (const Lot& o : lots) if (!apart(l, o)) return false;
			return true;
		};
		const std::vector<double> cross = crossings();
		for (int s = -1; s <= 1; s += 2)
			for (double d = 0; d < t.length;)
			{
				const double w = g.range(12, 23), deep = 15, mid = d + w * .5;
				Vec3 f; Vec3 p = t.pointAt(mid, s * (B + kPavement), &f); f.z = 0; f = f.norm();
				const Vec3 out = Z.cross(f) * double(-s);
				const Lot l{p - out * (deep * .5 + .03), f, w * .5, deep * .5};
				double nearest = 1e9; for (double c : cross) nearest = std::min(nearest, std::fabs(c - mid));
				if (l.c.y < 6 || nearest < w * .5 + 5.2 || !fits(l, B + kPavement - .5)) { d += 2; continue; }
				lots.push_back(l);
				const double pick = g.next01();
				CityKit::house(m, WallFrame(p + Z * .16, out), w, deep, 2 + int(g.next01() * 5), pick < .36 ? 0 : pick < .56 ? 1 : pick < .82 ? 2 : 3, g);
				d += w + .02;
			}
		// Side streets run back between the terraces.
		for (double c : cross)
			for (int s = -1; s <= 1; s += 2)
			{
				Vec3 f; t.pointAt(c, 0, &f); f.z = 0; f = f.norm();
				if (seaside(t.sample(t.pointAt(c, 0).x, t.pointAt(c, 0).y).index, s)) continue;
				Vec3 last[2];
				for (int k = 0; k <= 16; ++k)
				{
					const double off = B + kPavement - .2 + 3.0 * k; const Vec3 q = t.pointAt(c, s * off);
					if (k && distance(q.x, q.y) < off - 6) break;
					Vec3 e[2] = {q - f * 4.4, q + f * 4.4}; for (Vec3& v : e) v.z = terrainHeight(v.x, v.y) + .12;
					if (k) { s > 0 ? m.quad(Mat::Asphalt, last[0], last[1], e[1], e[0]) : m.quad(Mat::Asphalt, e[0], e[1], last[1], last[0]); }
					last[0] = e[0]; last[1] = e[1];
				}
				// Signals: mast arm over the lanes, amber for the race.
				const Vec3 o = t.pointAt(c + 9.5 * s, s * (B + .8)) + Z * .15, in = Z.cross(f) * double(-s);
				CityKit::tube(m, Mat::Interior, {o, o + Z * .3, o + Z * 5.6, o + Z * 6.2 + in * .5, o + Z * 6.4 + in * 1.4, o + Z * 6.5 + in * 7.5}, {.16, .11, .09, .08, .07, .045}, 8);
				for (double y : {3.6, 7.1})
				{
					const Vec3 h = o + in * y + Z * 5.95; m.box(Mat::BoardYellow, h, f, Z.cross(f), Z, {.13, .17, .48});
					for (int k = -1; k <= 1; ++k) m.box(k ? Mat::Interior : Mat::LampGlow, h - f * .14 + Z * (.3 * k), f, Z.cross(f), Z, {.02, .11, .11});
				}
			}
		// Taller blocks behind, fading into the haze.
		double x0, y0, x1, y1; bounds(210, x0, y0, x1, y1);
		for (double x = x0; x < x1; x += 56)
			for (double y = 40; y < y1; y += 56)
			{
				const double hx = g.range(11, 16), hy = g.range(11, 16);
				if (!fits({{x, y, 0}, {1, 0, 0}, hx, hy}, B + 13)) continue;
				const double d = std::hypot(x - 300, y - 330), tall = std::exp(-d * d / (260.0 * 260.0));
				building(m, {x, y, 2.4}, hx, hy, 6 + int(g.next01() * 6 + tall * g.range(8, 34)), g);
			}
		// Pavement furniture, and palms on the sea side.
		for (int s = -1; s <= 1; s += 2)
			for (double d = 3; d < t.length; d += 8)
			{
				Vec3 f; const Vec3 o = t.pointAt(d, s * (B + 1.35), &f) + Z * .155; f.z = 0; f = f.norm();
				const TrackPoint q = t.sample(o.x, o.y); const Vec3 r = Z.cross(f) * double(s);
				double nearest = 1e9; for (double c : cross) nearest = std::min(nearest, std::fabs(c - d));
				if (nearest < 12 || std::fabs(q.lateral) < B + 1.2) continue;
				const double k = g.next01();
				if (seaside(q.index, s))
				{
					if (int(d / 8) % 2 == 0) palm(m, o + r * 1.9 - Z * .3, g.range(9, 13), g); else if (k < .5) CityKit::bench(m, o + r * 5.2, f, r);
					continue;
				}
				if (k < .14) CityKit::bench(m, o, f, r); else if (k < .26) CityKit::bin(m, o); else if (k < .34) CityKit::hydrant(m, o - r * .45, f, r);
				else if (k < .50) CityKit::planter(m, o, f, g);
				else if (k < .60) for (int e = 0; e < 2 + int(g.next01() * 2); ++e) CityKit::newsBox(m, o + f * (.6 * e), r, e == 0 ? Mat::BoardBlue : e == 1 ? Mat::KerbRed : Mat::BoardYellow);
				else if (k < .64) CityKit::shelter(m, o + r * .1, f, r, g);
				else if (k < .74) CityKit::cafe(m, o + r * 3.4, f, r, g.next01() < .5 ? Mat::PastelCream : Mat::KerbRed);
			}
		// Street lamps: tapered post with a swept arm.
		for (const Vec3& l : lampPositions())
		{
			const TrackPoint q = t.sample(l.x, l.y);
			const TrackNode& n = t.at(q.index);
			const Vec3 r = Vec3(-n.ty, n.tx, 0) * signd(q.lateral), f(n.tx, n.ty, 0), b = l + r * 2.2;
			std::vector<Vec3> c = {b - Z * 7.95, b - Z * 7.4, b - Z * 7.35, b - Z * 1.6}; std::vector<double> w = {.17, .16, .095, .07};
			for (int k = 1; k <= 6; ++k) { const double a = kPi * .5 * k / 6; c.push_back(b - Z * 1.6 + Z * (1.75 * std::sin(a)) - r * (2.0 * (1 - std::cos(a)))); w.push_back(.07 - .004 * k); }
			CityKit::tube(m, Mat::Interior, c, w, 8);
			m.box(Mat::Interior, l + Z * .17, f, Z.cross(f), Z, {.16, .42, .05}); m.box(Mat::LampGlow, l + Z * .10, f, Z.cross(f), Z, {.12, .34, .025});
			if (q.index % 32 == 0) // civic banner in the city's own colours
			{
				m.box(Mat::Interior, b - Z * 2.5 + r * .45, f, Z.cross(f), Z, {.015, .45, .015});
				m.box(q.index % 64 ? Mat::PastelPink : Mat::Seat, b - Z * 3.4 + r * .48, f, Z.cross(f), Z, {.008, .36, .88});
			}
		}
		// Festoon bulbs strung over the seafront.
		for (double s = 60; s < 440; s += 38)
		{
			Vec3 f; const Vec3 c = t.pointAt(s, 0, &f); f.z = 0; f = f.norm(); const Vec3 r = Z.cross(f);
			std::vector<Vec3> line; std::vector<double> w;
			for (int k = 0; k <= 16; ++k) { const double u = k / 8.0 - 1; line.push_back(c + r * (u * (B + 1.7)) + Z * (6.2 + 1.5 * u * u)); w.push_back(.012); }
			CityKit::tube(m, Mat::Interior, line, w, 4);
			for (int k = 1; k < 16; ++k) m.ellipsoid(Mat::LampGlow, line[size_t(k)] - Z * .10, {.06, .06, .08}, 6);
			for (int k = -1; k <= 1; k += 2) CityKit::post(m, Mat::Interior, c + r * (k * (B + 1.7)), .09, .06, 7.8, 8);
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
		static const Mat walls[4] = {Mat::Stone, Mat::Brick, Mat::PastelCream, Mat::Concrete};
		const Mat wall = tower ? (g.next01() < .5 ? Mat::Window : Mat::Building) : walls[int(g.next01() * 4) & 3];
		const Mat neon = g.next01() < .55 ? Mat::NeonPink : Mat::NeonCyan;
		m.box(wall, b + Vec3(0, 0, h * .5), {hx, hy, h * .5});
		// Window bands, some of them lit. Panes sit just proud of the wall.
		if (tower) for (int f = 4; f < floors; ++f) // floor slabs give a glass tower its scale
			for (const Vec3& n : {Vec3(1, 0, 0), Vec3(-1, 0, 0), Vec3(0, 1, 0), Vec3(0, -1, 0)})
				CityKit::wall(m, Mat::Concrete, WallFrame(b + n * (n.x != 0 ? hx : hy), n), n.x != 0 ? -hy : -hx, n.x != 0 ? hy : hx, f * fh + 2.75, f * fh + 3.45, .07);
		for (int f = 3; f < floors; ++f) // the terraces in front hide everything lower
			for (int side = 0; side < 4; ++side)
			{
				const bool xf = side < 2;
				const double s = side & 1 ? 1 : -1, span = xf ? hy : hx;
				const int panes = 4;
				for (int k = 0; k < panes; ++k)
				{
					const double c = span * (-.75 + .5 * k), z = b.z + f * fh + 1.9;
					const Mat w = g.next01() < .16 ? Mat::LitWindow : Mat::Window;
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
public:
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
