// The player's garage: an old waterfront boathouse turned workshop. Original design.
// Floor at z = 0, car on the turntable at the origin facing +X towards the water.
#pragma once
#include "ApexMesh.h"

namespace apex
{
class Showroom
{
public:
	static constexpr double kHalfX = 10, kHalfY = 7, kSpring = 2.9, kRise = 3.3;

	/** Point on the vault: t 0 at the right-hand wall (+Y), 1 at the left, `in` metres inside the skin. */
	static Vec3 arch(double x, double t, double in = 0) { return {x, std::cos(t * kPi) * (kHalfY - in), kSpring + std::sin(t * kPi) * (kRise - in)}; }

	/** Strip lights, so each host can put a real light under them. */
	static std::vector<Vec3> lights()
	{
		std::vector<Vec3> l;
		for (double x : {-6.0, 0.0, 6.0}) for (double y : {-2.6, 2.6}) l.push_back({x, y, 5.2});
		return l;
	}

	static Mesh room()
	{
		Mesh m;
		const Vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
		// Quad seen from the side `n` points to, whatever the corner order.
		auto face = [&](Mat k, const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, const Vec3& n) {
			if ((b - a).cross(c - a).dot(n) > 0) m.quad(k, a, b, c, d); else m.quad(k, a, d, c, b);
		};
		auto beam = [&](Mat k, const Vec3& a, const Vec3& b, double w, double h, Vec3 up) {
			const Vec3 ax = (b - a).norm(); up = (up - ax * up.dot(ax)).norm();
			m.box(k, (a + b) * .5, ax, up.cross(ax), up, {(b - a).len() * .5, w, h});
		};
		// Floor: sealed concrete with saw cuts, then a painted bay and the turntable.
		face(Mat::Concrete, {-kHalfX, -kHalfY, 0}, {kHalfX, -kHalfY, 0}, {kHalfX, kHalfY, 0}, {-kHalfX, kHalfY, 0}, Z);
		for (double x = -7.5; x < kHalfX; x += 2.5) face(Mat::Tar, {x - .005, -kHalfY, .002}, {x + .005, -kHalfY, .002}, {x + .005, kHalfY, .002}, {x - .005, kHalfY, .002}, Z);
		for (double y : {-3.5, 3.5}) face(Mat::Tar, {-kHalfX, y - .005, .002}, {kHalfX, y - .005, .002}, {kHalfX, y + .005, .002}, {-kHalfX, y + .005, .002}, Z);
		CityKit::tube(m, Mat::Steel, {Z * 0, Z * .030, Z * .034, Z * .034}, {3.05, 3.05, 3.02, 2.90}, 96);
		CityKit::disc(m, Mat::Interior, Z * .032, Z, 2.92, 96);
		for (int k = 0; k < 72; ++k)
		{
			const double a = 2 * kPi * k / 72; const Vec3 r(std::cos(a), std::sin(a), 0);
			m.box(Mat::Steel, r * 2.62 + Z * .030, r, Z.cross(r), Z, {.10, .012, .004}); // tread ribs
		}
		// Walls: brick to the springing line over a painted dado, piers under each rib.
		for (int s = -1; s <= 1; s += 2)
		{
			const double y = kHalfY * s; const Vec3 n(0, -s, 0);
			face(Mat::Brick, {-kHalfX, y, 0}, {kHalfX, y, 0}, {kHalfX, y, kSpring}, {-kHalfX, y, kSpring}, n);
			m.box(Mat::PastelMint, {0, y - .03 * s, .50}, {kHalfX, .03, .50});
			m.box(Mat::Wood, {0, y - .05 * s, 1.03}, {kHalfX, .05, .03});
			m.box(Mat::Wood, {0, y - .10 * s, kSpring}, {kHalfX, .10, .09});
		}
		const int arcs = 32;
		for (int j = 0; j < arcs; ++j) // plank vault, each board slightly proud of the next
		{
			const double t0 = double(j) / arcs, t1 = double(j + 1) / arcs, in = j & 1 ? .015 : 0;
			const Vec3 a = arch(-kHalfX, t0, in), b = arch(kHalfX, t0, in), c = arch(kHalfX, t1, in), d = arch(-kHalfX, t1, in);
			face(Mat::Wood, a, b, c, d, Vec3(0, 0, kSpring) - Vec3(0, (a.y + d.y) * .5, (a.z + d.z) * .5));
		}
		for (int r = 0; r < 7; ++r) // laminated timber ribs with steel shoes; light strips tucked beside every other one
		{
			const double x = -9 + 3.0 * r;
			for (int j = 0; j < 24; ++j) beam(Mat::Wood, arch(x, j / 24.0, .14), arch(x, (j + 1) / 24.0, .14), .075, .13, Vec3(0, 0, kSpring) - arch(0, (j + .5) / 24, 0));
			for (int s = -1; s <= 1; s += 2)
			{
				m.box(Mat::Steel, {x, (kHalfY - .16) * s, kSpring + .16}, {.095, .15, .17});
				m.box(Mat::Brick, {x, (kHalfY - .10) * s, kSpring * .5}, {.20, .10, kSpring * .5});
			}
			beam(Mat::Steel, arch(x, .08, .1), arch(x, .92, .1), .012, .012, Z); // tie rod
			if (r & 1) for (int j = 3; j < 21; ++j) beam(Mat::LampGlow, arch(x + .16, j / 24.0, .20), arch(x + .16, (j + 1) / 24.0, .20), .022, .010, Z);
		}
		// Long pendant strips over the car: clean highlights along the bodywork.
		for (double y : {-2.6, 0.0, 2.6})
		{
			m.box(Mat::Interior, {0, y, 4.36}, {7.2, .10, .04});
			face(Mat::LampGlow, {-7.1, y - .07, 4.315}, {7.1, y - .07, 4.315}, {7.1, y + .07, 4.315}, {-7.1, y + .07, 4.315}, Z * -1);
			for (double x : {-6.0, 0.0, 6.0}) beam(Mat::Steel, {x, y, 4.40}, {x, y, y == 0 ? 6.1 : 5.9}, .006, .006, X);
		}
		// Gables. The back is brick; the water side is a glazed arch in slim steel frames.
		for (int j = 0; j < arcs; ++j)
		{
			const Vec3 a = arch(-kHalfX, double(j) / arcs), b = arch(-kHalfX, double(j + 1) / arcs);
			face(Mat::Brick, {-kHalfX, a.y, kSpring}, a, b, {-kHalfX, b.y, kSpring}, X);
			beam(Mat::Steel, arch(kHalfX, double(j) / arcs, .05), arch(kHalfX, double(j + 1) / arcs, .05), .07, .09, X);
		}
		face(Mat::Brick, {-kHalfX, -kHalfY, 0}, {-kHalfX, kHalfY, 0}, {-kHalfX, kHalfY, kSpring}, {-kHalfX, -kHalfY, kSpring}, X);
		for (int i = -4; i <= 4; ++i)
		{
			const double y = i * 1.55, z = kSpring + kRise * std::sqrt(std::max(0.0, 1 - y * y / (kHalfY * kHalfY)));
			m.box(Mat::Steel, {kHalfX, y, z * .5}, {.05, .03, z * .5});
		}
		for (double z : {.06, 1.0, 1.95, 2.9, 3.85, 4.8})
		{
			const double w = z <= kSpring ? kHalfY : kHalfY * std::sqrt(std::max(0.0, 1 - (z - kSpring) * (z - kSpring) / (kRise * kRise)));
			m.box(Mat::Steel, {kHalfX, 0, z}, {.045, w, .025});
		}
		// Outside: a timber jetty with bollards and lamps, then the bay.
		face(Mat::Water, {kHalfX, -400, -1.3}, {900, -400, -1.3}, {900, 400, -1.3}, {kHalfX, 400, -1.3}, Z);
		for (int i = 0; i < 40; ++i) m.box(Mat::Wood, {kHalfX + .2 + i * .24, 0, -.06}, {.112, 3.6, .04});
		for (int s = -1; s <= 1; s += 2) for (double x : {12.0, 15.6, 19.2})
		{
			CityKit::post(m, Mat::Bark, {x, 3.5 * s, -1.6}, .15, .14, 2.3, 14);
			CityKit::post(m, Mat::LampGlow, {x, 3.5 * s, .70}, .07, .07, .13, 12);
		}
		// The game's mark in light on the back wall.
		CarMesh::mark(m, {-kHalfX + .10, 0, 4.15}, X, .85, .032, Mat::NeonPink, Mat::NeonCyan);
		// Workbench with drawers, vice and pegboard along the left wall.
		m.box(Mat::Wood, {-3.2, -6.45, .92}, {2.3, .40, .035});
		for (double x : {-5.4, -3.2, -1.0}) m.box(Mat::Steel, {x, -6.45, .44}, {.03, .36, .44});
		for (int k = 0; k < 2; ++k) for (int d = 0; d < 4; ++d)
		{
			const Vec3 c(-4.75 + 3.1 * k, -6.44, .20 + .18 * d);
			m.box(Mat::BoardBlue, c, {.55, .36, .084}); m.box(Mat::Steel, c + Vec3(0, .372, .045), {.42, .012, .008});
		}
		m.box(Mat::Steel, {-1.35, -6.20, 1.03}, {.10, .13, .075}); beam(Mat::Steel, {-1.35, -6.02, 1.02}, {-1.35, -5.86, 1.02}, .012, .012, Z); beam(Mat::Steel, {-1.46, -5.86, 1.02}, {-1.24, -5.86, 1.02}, .007, .007, Z);
		m.box(Mat::Interior, {-3.2, -6.86, 1.75}, {2.2, .02, .55});
		for (int k = 0; k < 13; ++k) // spanners in size order
		{
			const double x = -5.15 + .16 * k, h = .11 + .013 * k;
			m.box(Mat::Rim, {x, -6.825, 1.95 - h}, {.010, .006, h}); CityKit::tube(m, Mat::Rim, {{x, -6.835, 1.95}, {x, -6.815, 1.95}, {x, -6.813, 1.95}}, {.026, .026, .012}, 12);
		}
		for (int k = 0; k < 9; ++k) { m.box(k % 3 ? Mat::KerbRed : Mat::BoardYellow, {-2.75 + .16 * k, -6.82, 1.98}, {.016, .016, .06}); m.box(Mat::Rim, {-2.75 + .16 * k, -6.82, 1.84}, {.005, .005, .09}); }
		// Rolling tool chest.
		m.box(Mat::KerbRed, {.75, -6.35, .56}, {.48, .30, .42});
		for (int d = 0; d < 6; ++d) { m.box(Mat::KerbRed, {.75, -6.045, .22 + .135 * d}, {.45, .012, .058}); m.box(Mat::Rim, {.75, -6.024, .262 + .135 * d}, {.40, .010, .007}); }
		m.box(Mat::Rubber, {.75, -6.35, .99}, {.48, .30, .010});
		for (int a = -1; a <= 1; a += 2) for (int b = -1; b <= 1; b += 2) CityKit::post(m, Mat::Rubber, {.75 + .38 * a, -6.35 + .22 * b, .0}, .055, .055, .14, 12);
		// Paint shelf: every colour on sale.
		for (double z : {.35, 1.05, 1.75}) m.box(Mat::Wood, {4.6, -6.72, z}, {1.5, .24, .02});
		for (double x : {3.12, 6.08}) m.box(Mat::Steel, {x, -6.72, 1.0}, {.02, .24, 1.0});
		const Mat tins[] = {Mat::KerbRed, Mat::BoardBlue, Mat::BoardYellow, Mat::Seat, Mat::PastelPink, Mat::PastelMint, Mat::PastelCream, Mat::Interior};
		for (int s = 0; s < 3; ++s) for (int k = 0; k < 11; ++k)
		{
			const Vec3 b(3.35 + .25 * k, -6.70 + .03 * ((k * 7 + s) % 3), .372 + .70 * s);
			CityKit::post(m, Mat::Rim, b, .085, .085, .20, 16); CityKit::tube(m, tins[(k * 3 + s * 5) % 8], {b + Z * .03, b + Z * .03, b + Z * .16, b + Z * .16}, {.08, .088, .088, .08}, 16);
		}
		// Every wheel on sale, hung on the right-hand wall, and tyre stacks below.
		const VehicleParams p;
		for (int k = 0; k < 5; ++k)
		{
			const Mesh w = CarMesh::wheel(p, true, k); const Vec3 at(-4.6 + 1.15 * k, kHalfY - .22, 1.72);
			for (int i = 0; i < kMatCount; ++i)
			{
				const MeshPart& q = w.part[size_t(i)]; MeshPart& o = m[Mat(i)]; const int base = int(o.v.size());
				for (size_t j = 0; j < q.v.size(); ++j) { o.v.push_back(q.v[j] + at); o.n.push_back(q.n[j]); o.uv.push_back(q.uv[2 * j]); o.uv.push_back(q.uv[2 * j + 1]); if (!q.shade.empty() || !o.shade.empty()) { o.shade.resize(o.v.size() - 1); o.shade.push_back(q.shade.empty() ? 0 : q.shade[j]); } }
				for (int j : q.idx) o.idx.push_back(base + j);
			}
			m.box(Mat::Steel, at + Vec3(0, .12, 0), {.05, .12, .05});
		}
		for (int s = 0; s < 4; ++s) for (int k = 0; k < 4 - (s & 1); ++k)
		{
			const Vec3 b(-6.9 + .02 * k + (s > 1 ? 9.2 : 0) + (s & 1) * .74, kHalfY - .52 + .015 * (k & 1), .25 * k);
			CityKit::tube(m, Mat::TyreWall, {b + Z * .03, b + Z * .005, b + Z * .035, b + Z * .125, b + Z * .215, b + Z * .245, b + Z * .22, b + Z * .06}, {.215, .29, .335, .345, .335, .29, .215, .215}, 36);
		}
		// Two-post lift in the back bay.
		for (int s = -1; s <= 1; s += 2)
		{
			const double y = 3.9 + 1.45 * s;
			m.box(Mat::BoardYellow, {-7.9, y, 1.55}, {.14, .10, 1.55}); m.box(Mat::Steel, {-7.9, y, .015}, {.32, .24, .015}); m.box(Mat::Interior, {-7.9, y - .105 * s, 1.55}, {.06, .01, 1.45});
			for (int a = -1; a <= 1; a += 2) beam(Mat::Steel, {-7.9, y - .10 * s, .42}, {-7.9 + .75 * a, y - .72 * s, .42}, .045, .035, Z);
		}
		m.box(Mat::BoardYellow, {-7.9, 3.9, 3.05}, {.10, 1.45, .07});
		// A nod to the building's past: a rowing skiff slung under the roof, oars alongside.
		m.grid(17, 9, [](double i, double j) {
			const double t = i / 8 - 1, a = kPi * j / 8, w = .42 * std::pow(std::max(0.0, 1 - t * t), .6) + .004;
			return Vec3(-5.6 + 2.4 * t, -4.1 + std::cos(a) * w, 4.45 - std::sin(a) * w * .8 + .16 * t * t);
		}, [](const Vec3&) { return Mat::PastelCream; });
		for (int s = -1; s <= 1; s += 2)
		{
			for (double x : {-7.0, -4.2}) beam(Mat::Steel, {x, -4.1 + .38 * s, 4.45}, {x, -4.1 + .38 * s, 5.55}, .008, .008, X);
			beam(Mat::Wood, {-7.4, -4.1 + .55 * s, 4.70}, {-4.4, -4.1 + .55 * s, 4.70}, .018, .018, Z); m.box(Mat::KerbRed, {-4.1, -4.1 + .55 * s, 4.70}, {.34, .075, .006});
		}
		m.finish();
		return m;
	}
};
} // namespace apex
