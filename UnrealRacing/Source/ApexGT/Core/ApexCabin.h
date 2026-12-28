// Car interiors. Every model gets its own dash, instruments, steering wheel, seats and trim,
// built around the same driving position. Included by ApexMesh.h.
#pragma once

namespace apex
{
/** How a cabin sits in its body. Cabin space: X forward from the driver's reference, heights above ground before the seat is lowered. */
struct CabinFit
{
	double fwd, low, cg;                          // moves cabin space into body space
	double wells;                                 // behind this the rear wheels push the walls in
	std::function<double(double)> belt, half;     // window line height and half width at x
	std::function<double(double, double)> top;    // roof height at x, y
	Vec3 at(const Vec3& c) const { return {c.x + fwd, c.y, c.z - low - cg}; }
};

class Cabin
{
public:
	enum Rim { Round, FlatBottom, Squared, OpenTop };
	enum SeatKind { Shell, Sport, Lounge };
	struct Style
	{
		int rim; double rimR;    // steering wheel
		int seat; bool bench;    // front seats, and whether there is a back row
		int cage;                // 0 none, 1 rear hoop, 2 full
		double front, rear;      // floor well, cabin space
	};
	static const Style& style(int model)
	{
		static const Style s[kCarModels] = {
			{OpenTop, .158, Shell, false, 2, .78, -.78},     // Corriva GT: race car
			{FlatBottom, .172, Sport, true, 0, .78, -1.44},  // Pikelet RS: hot hatch
			{Round, .184, Lounge, true, 0, .66, -1.24},      // Morrow 8: muscle cruiser
			{FlatBottom, .176, Sport, true, 0, .80, -1.42},  // Ostrel S: saloon
			{Squared, .165, Shell, false, 0, .78, -.76},     // Zephra: supercar
			{Round, .174, Shell, false, 1, .78, -.80},       // Kestrine R: rear-engined coupe
			{FlatBottom, .174, Sport, false, 0, .72, -.78}}; // Sorano Z: grand tourer
		return s[model < 0 || model >= kCarModels ? 0 : model];
	}
	static constexpr double kDriver = -.34;                                      // sits on the left
	static Vec3 hub() { return {.125, kDriver, .800}; }                          // steering wheel centre
	static Vec3 eye() { return {-.170, kDriver, 1.020}; }                        // inside the visor
	static constexpr double kRake = .36;

private:
	Mesh& m;
	const CabinFit& fit;
	const int model;
	const Style& s;
	const double D; // dash top
	const Vec3 X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1};

	static double shape(double c, double e) { return signd(c) * std::pow(std::fabs(c), e); }
	/** Padded block: `e` 1 is an ellipsoid, towards 0 a crisp box. */
	static void pad(Mesh& to, Mat k, const Vec3& c, const Vec3& ax, const Vec3& ay, const Vec3& h, double e = .35, int seg = 16)
	{
		MeshPart& p = to[k];
		const Vec3 az = ax.cross(ay);
		const int base = int(p.v.size()), rows = seg / 2;
		for (int i = 0; i <= rows; ++i)
			for (int j = 0; j <= seg; ++j)
			{
				const double t = kPi * i / rows, a = 2 * kPi * (j + .5) / seg, st = shape(std::sin(t), e);
				p.add(c + ax * (h.x * st * shape(std::cos(a), e)) + ay * (h.y * st * shape(std::sin(a), e)) + az * (h.z * shape(std::cos(t), e)), double(j) / seg, double(i) / rows);
			}
		for (int i = 0; i < rows; ++i) for (int j = 0; j < seg; ++j)
		{
			const int q = base + i * (seg + 1) + j;
			p.tri(q, q + seg + 1, q + 1); p.tri(q + 1, q + seg + 1, q + seg + 2);
		}
	}
	void pad(Mat k, const Vec3& c, const Vec3& ax, const Vec3& h, double e = .35, int seg = 16) { pad(m, k, fit.at(c), ax, Y, h, e, seg); }
	void pad(Mat k, const Vec3& c, const Vec3& h, double e = .35, int seg = 16) { pad(m, k, fit.at(c), X, Y, h, e, seg); }
	void box(Mat k, const Vec3& c, const Vec3& h) { m.box(k, fit.at(c), h); }
	void box(Mat k, const Vec3& c, const Vec3& ax, const Vec3& h) { m.box(k, fit.at(c), ax, Y, ax.cross(Y), h); }
	void tube(Mat k, std::vector<Vec3> c, const std::vector<double>& r, int seg = 12) { for (Vec3& q : c) q = fit.at(q); CityKit::tube(m, k, c, r, seg); }
	void rod(Mat k, const Vec3& a, const Vec3& b, double r, int seg = 10) { tube(k, {a, b}, {r, r}, seg); }

	/** A surface swept across the car from a side profile that runs front, over the top, then down the face. */
	template <class Warp, class Pick> void sweepAcross(const std::vector<ProfilePoint>& prof, double y0, double y1, int n, const Warp& warp, const Pick& pick)
	{
		m.grid(n, int(prof.size()), [&](double i, double j) {
			const size_t a = std::min(prof.size() - 2, size_t(j)); const double t = j - double(a);
			Vec3 q(lerpd(prof[a].x, prof[a + 1].x, t), lerpd(y0, y1, i / (n - 1)), lerpd(prof[a].z, prof[a + 1].z, t));
			warp(q);
			return fit.at(q);
		}, pick, false);
	}

	// ---- Instruments. A face is a point plus the direction it looks; u runs right and v up as the driver sees it.
	struct Face { Vec3 c, n, u, v; };
	static Face face(const Vec3& c, Vec3 n) { n = n.norm(); const Vec3 u = n.cross(Vec3(0, 0, 1)).norm(); return {c, n, u, u.cross(n)}; }
	void tile(Mat k, const Face& f, double u, double v, double hu, double hv, double lift, double turn = 0)
	{
		const Vec3 a = f.u * std::cos(turn) + f.v * std::sin(turn), b = f.v * std::cos(turn) - f.u * std::sin(turn), c = fit.at(f.c + f.u * u + f.v * v + f.n * lift);
		m.quad(k, c + a * hu - b * hv, c - a * hu - b * hv, c - a * hu + b * hv, c + a * hu + b * hv);
	}
	void dial(const Vec3& c, double r, double needle, int ticks = 11, Mat ring = Mat::Steel)
	{
		const Face f = face(c, Vec3(-.95, 0, .30));
		tube(ring, {c - f.n * .012, c + f.n * .010, c + f.n * .013, c + f.n * .004}, {r * 1.10, r * 1.10, r * 1.03, r}, 28);
		tube(Mat::Interior, {c + f.n * .002, c + f.n * .0025}, {r * 1.02, 0}, 28);
		for (int k = 0; k < ticks; ++k)
		{
			const double a = (225 - 270.0 * k / (ticks - 1)) * kPi / 180; const bool red = k >= ticks - 2;
			tile(red ? Mat::KerbRed : Mat::Dial, f, std::cos(a) * r * .84, std::sin(a) * r * .84, r * (k % 2 ? .06 : .11), r * .028, .0045, a);
		}
		const double a = (225 - 270.0 * needle) * kPi / 180;
		tile(Mat::KerbRed, f, std::cos(a) * r * .36, std::sin(a) * r * .36, r * .42, r * .030, .0060, a);
		tube(Mat::Steel, {c + f.n * .003, c + f.n * .009, c + f.n * .009}, {r * .13, r * .10, 0}, 14);
	}
	/** Display with a drawn layout: 0 rev bar and tiles, 1 map and list, 2 wide twin gauges, 3 hexagon rev counter. */
	void screen(const Vec3& c, double hu, double hv, const Vec3& n, int layout)
	{
		const Face f = face(c, n);
		pad(m, Mat::Rubber, fit.at(c - f.n * .009), f.n, f.u, {.008, hu + .008, hv + .008}, .22, 20);
		tile(Mat::Window, f, 0, 0, hu, hv, .0005);
		auto bit = [&](Mat k, double u, double v, double a, double b, double t = 0) { tile(k, f, u * hu, v * hv, a * hu, b * hv, .0016, t); };
		auto arc = [&](double u0, double r, int k0, double t) {
			for (int k = 0; k < k0; ++k) { const double a = (220 - 260.0 * k / (k0 - 1)) * kPi / 180; tile(k > k0 - 4 ? Mat::KerbRed : Mat::Dial, f, u0 * hu + std::cos(a) * r, std::sin(a) * r, t, .0011, .0016, a); }
		};
		if (layout == 0)
		{
			for (int k = 0; k < 14; ++k) bit(k > 10 ? Mat::KerbRed : Mat::Dial, -.87 + .134 * k, .70, .045, .11);
			bit(Mat::Dial, 0, .02, .035, .34); bit(Mat::Dial, -.075, .28, .05, .07); // gear: first
			for (int s2 = -1; s2 <= 1; s2 += 2) for (int k = 0; k < 3; ++k) { bit(Mat::Dial, .56 * s2, .28 - .36 * k, .26, .025); bit(Mat::Dial, .56 * s2 - .12, .16 - .36 * k, .12, .06); }
		}
		else if (layout == 1)
		{
			for (int k = 0; k < 4; ++k) { bit(Mat::Dial, -.72, .60 - .40 * k, .16, .10); bit(Mat::Steel, -.30, .60 - .40 * k, .18, .03); }
			const double p[6][2] = {{.12, -.72}, {.30, -.30}, {.22, .10}, {.52, .22}, {.62, .58}, {.86, .70}}; // a road on a map
			for (int k = 0; k < 5; ++k) { const double du = (p[k + 1][0] - p[k][0]) * hu, dv = (p[k + 1][1] - p[k][1]) * hv; tile(Mat::Dial, f, (p[k][0] + p[k + 1][0]) * .5 * hu, (p[k][1] + p[k + 1][1]) * .5 * hv, std::hypot(du, dv) * .53, .0018, .0016, std::atan2(dv, du)); }
			bit(Mat::KerbRed, .52, .22, .035, .09);
		}
		else if (layout == 2)
		{
			arc(-.66, hv * .74, 17, .0055); arc(.62, hv * .74, 17, .0055);
			for (int k = 0; k < 3; ++k) bit(Mat::Dial, -.02, .40 - .36 * k, .16 - .04 * k, .05);
			tile(Mat::KerbRed, f, -.66 * hu - hv * .22, -hv * .22, hv * .34, .0014, .0018, kPi * .25);
		}
		else
		{
			for (int k = 0; k < 6; ++k)
			{
				const double a = (210 - 60.0 * k) * kPi / 180, b = a - kPi / 3, r = hv * .84; if (k == 5) continue; // open at the foot
				const double u = (std::cos(a) + std::cos(b)) * r * .5, v = (std::sin(a) + std::sin(b)) * r * .5;
				tile(k == 4 ? Mat::KerbRed : Mat::Dial, f, u, v, r * .46, .0026, .0016, (a + b) * .5 + kPi / 2);
			}
			bit(Mat::Dial, 0, .04, .025, .32);
			for (int s2 = -1; s2 <= 1; s2 += 2) for (int k = 0; k < 4; ++k) bit(Mat::Dial, (.70 + .05 * k) * s2, -.55 + .32 * k, .09, .05);
		}
	}
	void vent(const Vec3& c, bool round, double h = .040)
	{
		const Face f = face(c, Vec3(-1, 0, .10));
		if (round)
		{
			tube(Mat::Steel, {c - f.n * .010, c + f.n * .008, c + f.n * .010, c - f.n * .004}, {h, h, h * .86, h * .80}, 22);
			tube(Mat::Rubber, {c - f.n * .003, c - f.n * .002}, {h * .84, 0}, 22);
			for (int k = -1; k <= 1; ++k) tile(Mat::Steel, f, 0, h * .42 * k, h * std::sqrt(1 - .18 * k * k) * .76, .0016, .004);
			return;
		}
		pad(m, Mat::Steel, fit.at(c - f.n * .006), f.n, f.u, {.008, h * 1.5, h * .62}, .22, 16);
		tile(Mat::Rubber, f, 0, 0, h * 1.38, h * .50, .0028);
		for (int k = -1; k <= 1; ++k) tile(Mat::Steel, f, 0, h * .27 * k, h * 1.34, .0014, .0042);
	}
	void button(Mat k, const Vec3& c, const Vec3& n, double r = .009) { const Vec3 d = n.norm(); tube(k, {c, c + d * .007, c + d * .009, c + d * .009}, {r, r, r * .7, 0}, 10); }

	// ---- Structure
	void doors()
	{
		const double x0 = s.front - .06, x1 = s.rear + .03;
		const int n = 34, rows = 9;
		for (int side = -1; side <= 1; side += 2)
		{
			auto wall = [&](double x) { return std::min(fit.half(x) - .058, lerpd(.535, 2.0, smooth01((x - fit.wells) / .10))); };
			m.grid(n, rows, [&](double i, double j) {
				static const double dz[rows] = {0, .020, .055, .110, .150, .175, .200, .30, .60}, in[rows] = {-.010, .006, .010, .002, .010, .038, .034, .004, .0};
				const size_t a = std::min(size_t(rows - 2), size_t(j)); const double x = lerpd(x0, x1, i / (n - 1)), t = j - double(a), fade = smooth01((x + .75) / .15);
				return fit.at({x, side * (wall(x) - lerpd(in[a], in[a + 1], t) * fade), std::max(.31, fit.belt(x) - .006 - lerpd(dz[a], dz[a + 1], t))});
			}, [&](const Vec3&, double i, double j) {
				const double x = lerpd(x0, x1, i / (n - 1));
				return j > 2 && j < 4 && x < .42 ? Mat::Trim : j > 4 && j < 6 && x < .30 && x > -.40 ? Mat::Carbon : Mat::Interior;
			}, side < 0, 1);
			m.grid(n, 2, [&](double i, double j) { const double x = lerpd(x0 + .02, x1, i / (n - 1)); return fit.at({x, side * lerpd(wall(x) + .012, fit.half(x) + .004, j), std::min(fit.belt(x) + .001, fit.top(x, fit.half(x) - .03) - .012) - .006 * (1 - j)}); }, [](const Vec3&) { return Mat::Interior; }, side < 0); // sill
			const double y = wall(.16) * side, z = fit.belt(.16);
			box(Mat::Steel, {.17, y - .012 * side, z - .070}, {.042, .005, .007}); // door pull
			tube(Mat::Rubber, {Vec3(.30, y - .001 * side, z - .30), Vec3(.30, y - .014 * side, z - .30), Vec3(.30, y - .015 * side, z - .30)}, {.062, .060, 0}, 20); // speaker
			if (s.cage == 2) tube(Mat::Trim, {Vec3(.06, y - .010 * side, z - .110), Vec3(-.02, y - .040 * side, z - .130), Vec3(-.10, y - .010 * side, z - .110)}, {.008, .008, .008}, 8); // fabric pull
			else { const double zc = z - .186; for (int k = 0; k < 2; ++k) button(Mat::Steel, {.12 + .035 * k, y - .030 * side, zc + .010}, Z, .008); } // window switches
		}
	}

	struct DashForm { double hood, hoodW, dip, face; bool twin, wrap; Mat inlay; };
	void dash()
	{
		static const DashForm forms[kCarModels] = {
			{.006, .20, .000, .000, false, false, Mat::Carbon},
			{.026, .17, .000, .010, false, false, Mat::Trim},
			{.022, .24, .020, .015, true, false, Mat::Trim},
			{.004, .30, .000, .020, false, false, Mat::Trim},
			{.016, .15, .024, -.030, false, false, Mat::Carbon},
			{.020, .21, .004, .000, false, false, Mat::Trim},
			{.018, .20, .010, .005, false, true, Mat::Carbon}};
		const DashForm& q = forms[model];
		const std::vector<ProfilePoint> prof = {{s.front + .05, D - .030}, {.66, D - .010}, {.58, D - .002}, {.50, D}, {.44, D - .001}, {.405, D - .005}, {.388, D - .013}, {.380, D - .026}, {.386, D - .042},
			{.398, D - .050}, {.400, D - .066}, {.398, D - .092}, {.402, D - .118}, {.398, D - .134}, {.392, D - .142}, {.396, D - .172}, {.420, D - .215}, {.480, D - .260}, {.600, D - .310}, {.700, D - .400}};
		const double wide = fit.half(.45) - .030;
		sweepAcross(prof, -wide, wide, 61, [&](Vec3& p) {
			p.y *= std::min(1.0, (fit.half(p.x) - .045) / wide); // narrows with the screen
			const double lift = smooth01((s.front - p.x) / .22) * smooth01((p.z - D + .10) / .06);
			auto bump = [&](double y0, double w) { return std::exp(-std::pow((p.y - y0) / w, 4)); };
			p.z += lift * (q.hood * bump(kDriver, q.hoodW) + (q.twin ? q.hood * bump(-kDriver, q.hoodW) : 0) - q.dip * bump(0, .13));
			p.x -= q.face * bump(kDriver, q.hoodW) * smooth01((.60 - p.x) / .15);
			if (q.wrap) p.x -= .075 * std::exp(-std::pow((p.y - .06) / .16, 2)) * smooth01((.52 - p.x) / .12); // turned towards the driver
			p.x += .045 * std::pow(std::fabs(p.y) / wide, 3) * smooth01((.60 - p.x) / .12);                    // ends sweep into the doors
		}, [&](const Vec3&, double, double j) { return j > 9 && j < 13 ? q.inlay : Mat::Interior; });
		const Vec3 look(-.95, 0, .30);
		const double z = D - .075;
		switch (model)
		{
		case 0: // race dash: one display on the column, breakers in the middle, nothing else
			screen({.300, kDriver, D - .040}, .085, .048, look, 0);
			pad(Mat::Carbon, {.350, .02, D - .115}, Vec3(.96, 0, -.28).norm(), {.020, .150, .072}, .25, 20);
			for (int r = 0; r < 3; ++r) for (int k = 0; k < 6; ++k)
			{
				const Vec3 c(.334 - .013 * r + .013, .02 - .115 + .046 * k, D - .075 - .038 * r);
				if (r == 1 && k > 0 && k < 5) { button(k == 2 ? Mat::KerbRed : k == 3 ? Mat::BoardYellow : Mat::Steel, c - X * .010, {-1, 0, .28}, .012); continue; }
				box(Mat::Rubber, c - X * .008, {.004, .010, .013}); tube(k == 5 ? Mat::KerbRed : Mat::Steel, {c - X * .010, c + Vec3(-.034, 0, r & 1 ? -.010 : .010)}, {.0032, .0042}, 8);
			}
			break;
		case 1: // twin cowled dials, floating tablet
			for (int k = -1; k <= 1; k += 2)
			{
				dial({.352, kDriver + .078 * k, z + .008}, .056, k < 0 ? .10 : .04, 13);
				tube(Mat::Interior, {Vec3(.400, kDriver + .078 * k, z + .012), Vec3(.318, kDriver + .078 * k, z + .022), Vec3(.316, kDriver + .078 * k, z + .022), Vec3(.345, kDriver + .078 * k, z + .010)}, {.068, .071, .066, .063}, 28);
			}
			screen({.345, .05, D + .030}, .118, .060, {-.97, -.10, .10}, 1);
			for (double y : {-.02, .12, .60}) vent({.372, y, D - .100}, false);
			break;
		case 2: // two deep barrels ahead of the driver, three small gauges up on the centre
			for (int k = -1; k <= 1; k += 2)
			{
				dial({.345, kDriver + .088 * k, z + .010}, .066, k < 0 ? .08 : .05, 11, Mat::Rim);
				tube(Mat::Rim, {Vec3(.385, kDriver + .088 * k, z + .010), Vec3(.330, kDriver + .088 * k, z + .020), Vec3(.327, kDriver + .088 * k, z + .020), Vec3(.345, kDriver + .088 * k, z + .012)}, {.078, .080, .074, .072}, 30);
			}
			for (int k = -1; k <= 1; ++k) dial({.350, .02 + .090 * k, D - .062}, .035, .45 + .08 * k, 7, Mat::Rim);
			for (int k = -1; k <= 1; k += 2) vent({.372, .02 + .075 * k, D - .165}, true, .034);
			vent({.375, .56, D - .085}, true, .040); vent({.385, -.60, D - .085}, true, .036);
			box(Mat::Rim, {.372, .36, D - .125}, {.003, .200, .004});
			break;
		case 3: // one long curved panel from the driver past the middle, open-pore trim below
			for (int k = 0; k < 2; ++k) screen({k ? .345 : .338, k ? .035 : kDriver + .02, D + .004}, k ? .172 : .160, .056, {-.95, k ? -.16 : -.02, .26}, k ? 1 : 2);
			box(Mat::Rim, {.383, .02, D - .128}, {.003, .600, .003});
			for (double y : {-.055, .085, .62}) vent({.374, y, D - .098}, false, .036);
			for (int k = 0; k < 6; ++k) button(Mat::Steel, {.388, -.075 + .036 * k, D - .160}, {-1, 0, .2}, .007);
			break;
		case 4: // hexagon pod, everything else on the sloping spine
			screen({.315, kDriver, D - .030}, .092, .058, look, 3);
			for (int k = -1; k <= 1; k += 2) pad(Mat::Carbon, {.330, kDriver + .112 * k, D - .034}, {.045, .010, .060}, .25);
			vent({.395, -.60, D - .080}, false, .032); vent({.395, .60, D - .080}, false, .032); vent({.400, .30, D - .080}, false, .032);
			break;
		case 5: // big rev counter in the middle of three, flat broad dash
			dial({.335, kDriver, z + .012}, .064, .06, 13);
			for (int k = -1; k <= 1; k += 2) dial({.348, kDriver + .118 * k, z + .002}, .046, .3, 9);
			screen({.350, .04, D - .080}, .100, .044, {-.98, -.08, .16}, 1);
			box(Mat::Rim, {.378, .36, D - .096}, {.003, .190, .003});
			vent({.378, .58, D - .112}, false, .034); vent({.392, -.60, D - .080}, false, .032);
			for (int k = 0; k < 5; ++k) { box(Mat::Steel, {.372, -.04 + .040 * k, D - .160}, {.010, .006, .012}); }
			break;
		default: // single large dial with a display either side, stack angled to the driver
			dial({.335, kDriver, z + .012}, .070, .07, 15);
			for (int k = -1; k <= 1; k += 2) screen({.350, kDriver + .128 * k, z + .008}, .040, .040, look, 0);
			screen({.262, .045, D + .012}, .108, .048, {-.94, -.26, .14}, 1);
			for (int k = 0; k < 2; ++k) vent({.300, .005 + .092 * k, D - .098}, false, .028);
			vent({.390, .58, D - .085}, false, .034); vent({.392, -.62, D - .085}, false, .030);
			for (int k = 0; k < 3; ++k) button(Mat::Steel, {.312, -.010 + .055 * k, D - .160}, {-1, -.2, .2}, .015);
			break;
		}
		// Column shroud and stalks, all cars.
		const Vec3 h = hub(), ax(std::cos(kRake), 0, -std::sin(kRake));
		tube(Mat::Interior, {h + ax * .045, h + ax * .07, h + ax * .24, h + ax * .32}, {.034, .046, .054, .050}, 16);
		if (s.cage != 2) for (int k = -1; k <= 1; k += 2) tube(Mat::Rubber, {h + ax * .085 + Y * (.04 * k), h + ax * .070 + Vec3(0, .150 * k, .018), h + ax * .070 + Vec3(0, .152 * k, .018)}, {.007, .006, 0}, 8);
	}

	void console()
	{
		// Spine between the seats: side profile per car, from the dash to behind the seats.
		static const std::vector<ProfilePoint> spines[kCarModels] = {
			{{.44, .54}, {.10, .50}, {-.40, .46}, {-.62, .46}},
			{{.44, .66}, {.34, .60}, {.14, .565}, {-.06, .555}, {-.10, .600}, {-.36, .605}, {-.42, .50}},
			{{.44, .72}, {.32, .66}, {.14, .625}, {-.06, .615}, {-.10, .660}, {-.42, .665}, {-.50, .52}},
			{{.44, .72}, {.32, .650}, {.12, .615}, {-.06, .610}, {-.10, .665}, {-.42, .665}, {-.50, .52}},
			{{.42, .82}, {.30, .755}, {.16, .690}, {.02, .640}, {-.12, .610}, {-.36, .600}, {-.70, .600}},
			{{.44, .66}, {.32, .600}, {.12, .570}, {-.10, .565}, {-.14, .600}, {-.36, .600}, {-.44, .48}},
			{{.44, .74}, {.32, .670}, {.14, .630}, {-.06, .620}, {-.10, .650}, {-.40, .650}, {-.50, .50}}};
		static const double widths[kCarModels] = {.060, .085, .105, .100, .095, .078, .098};
		const std::vector<ProfilePoint>& p = spines[model]; const double w = widths[model];
		auto ridge = [&](double x) { size_t i = 0; while (i + 2 < p.size() && x < p[i + 1].x) ++i; return lerpd(p[i + 1].z, p[i].z, saturate((x - p[i + 1].x) / (p[i].x - p[i + 1].x))); };
		m.grid(29, 9, [&](double i, double j) {
			static const double yy[9] = {-1.06, -1.03, -1.0, -.86, 0, .86, 1.0, 1.03, 1.06}, dz[9] = {-.40, -.10, -.014, 0, .003, 0, -.014, -.10, -.40};
			const size_t a = std::min(size_t(7), size_t(j)); const double t = j - double(a), x = lerpd(p.front().x, p.back().x, i / 28);
			return fit.at({x, lerpd(yy[a], yy[a + 1], t) * w, std::max(.31, ridge(x) + lerpd(dz[a], dz[a + 1], t))});
		}, [&](const Vec3&, double i, double j) {
			const double x = lerpd(p.front().x, p.back().x, i / 28);
			return j > 3 && j < 5 ? (model != 0 && x < -.10 && x > -.42 ? Mat::Trim : model == 2 ? Mat::Wood : Mat::Carbon) : Mat::Interior;
		}, true);
		auto top = [&](double x, double y) { return Vec3(x, y, ridge(x) + .004); };
		auto gaiter = [&](double x, double h, double lean) { const Vec3 b = top(x, 0); tube(Mat::Rubber, {b, b + Z * .012, b + Vec3(lean * .3, 0, h * .34), b + Vec3(lean, 0, h)}, {.042, .040, .012, .0065}, 14); return b + Vec3(lean, 0, h); };
		switch (model)
		{
		case 0: { const Vec3 k = gaiter(.13, .230, -.03); tube(Mat::Accent, {k - Z * .035, k, k + Z * .03, k + Z * .032}, {.013, .016, .015, 0}, 14); // tall sequential lever
			tube(Mat::Steel, {top(-.04, .035), top(-.06, .035) + Z * .19}, {.009, .008}); pad(Mat::KerbRed, top(-.06, .035) + Z * .20, {.012, .012, .035}, .6); // hydraulic handbrake
			pad(Mat::KerbRed, {-.02, .30, .40}, {.20, .055, .055}, .75); }
			break; // extinguisher in the footwell
		case 1: { const Vec3 k = gaiter(.13, .110, -.01); m.ellipsoid(Mat::Rim, fit.at(k + Z * .014), {.024, .024, .025}, 18); button(Mat::KerbRed, k + Z * .037, Z, .010);
			for (int q = 0; q < 2; ++q) tube(Mat::Rubber, {top(.015 - .075 * q, .035), top(.015 - .075 * q, .035) + Z * .004}, {.032, 0}, 18); }
			break;
		case 2: { const Vec3 k = gaiter(.11, .125, -.015); pad(Mat::Rim, k + Z * .010, {.016, .052, .014}, .6); tube(Mat::Rubber, {k + Vec3(0, -.054, .010), k + Vec3(0, .054, .010)}, {.0145, .0145}, 12); // T-handle
			for (int q = 0; q < 2; ++q) tube(Mat::Rim, {top(-.01, -.045 + .09 * q), top(-.01, -.045 + .09 * q) + Z * .006, top(-.01, -.045 + .09 * q) - Z * .002}, {.040, .038, .034}, 20); }
			break;
		case 3: { pad(Mat::Rubber, top(.12, -.03) + Z * .020, Vec3(.9, 0, .43).norm(), {.040, .017, .015}, .5); tube(Mat::Rim, {top(.02, -.02), top(.02, -.02) + Z * .020, top(.02, -.02) + Z * .022}, {.026, .025, 0}, 24);
			for (int q = 0; q < 6; ++q) button(Mat::Steel, top(.15 - .030 * (q % 3), .035 + .028 * (q / 3)), Z, .009); }
			break;
		case 4: { const Vec3 d = Vec3(-.42, 0, .90); // red guard over the starter, then a row of rockers up the slope
			pad(Mat::KerbRed, top(.08, 0) + d * .012, Vec3(.90, 0, .42).norm(), {.030, .022, .010}, .35); button(Mat::Steel, top(.02, 0), d, .017);
			screen(top(.29, 0) + d * .012, .072, .062, d, 1);
			for (int q = 0; q < 5; ++q) box(Mat::Steel, top(.17, -.064 + .032 * q) + d * .006, Vec3(.90, 0, .42).norm(), {.016, .011, .005}); }
			break;
		case 5: { const Vec3 k = gaiter(.14, .125, -.005); pad(Mat::Wood, k + Z * .016, {.020, .020, .026}, .8); // turned wooden knob
			tube(Mat::Rubber, {top(-.02, .02), top(-.10, .02) + Z * .055, top(-.20, .02) + Z * .075}, {.013, .015, .013}); }
			break;
		default: { pad(Mat::Trim, top(.12, 0) + Z * .028, Vec3(.93, 0, .36).norm(), {.030, .022, .024}, .55); box(Mat::Rim, top(.12, 0) + Z * .002, {.062, .036, .003});
			for (int q = 0; q < 2; ++q) tube(Mat::Rubber, {top(.00, -.045 + .09 * q), top(.00, -.045 + .09 * q) + Z * .004}, {.036, 0}, 18); }
			break;
		}
	}

	void seat(double y)
	{
		const Vec3 up = Vec3(-.17, 0, .985).norm(), out = up.cross(Y) * -1; // `out` looks forward, out of the backrest
		const Vec3 b(-.455, y, .72);
		auto on = [&](double h, double w, double d) { return b + up * h + Y * w + out * d; };
		const Vec3 base = Vec3(.985, 0, .17).norm();
		if (s.seat == Shell)
		{
			pad(Mat::Carbon, on(0, 0, -.035), out, {.040, .235, .330}, .42, 24);                  // one-piece shell
			pad(Mat::Carbon, on(.325, 0, -.020), out, {.036, .135, .115}, .50, 20);
			for (int k = -1; k <= 1; k += 2)
			{
				pad(Mat::Carbon, on(-.02, .225 * k, .040), out, {.075, .018, .240}, .45);          // torso wings
				pad(Mat::Carbon, on(.170, .200 * k, .040), out, {.060, .022, .070}, .55);          // shoulder wings
				pad(Mat::Rubber, on(.240, .055 * k, .008), out, {.012, .026, .014}, .5);           // harness slots
				box(Mat::KerbRed, on(.07, .075 * k, .024), up.cross(Y) * -1, {.004, .022, .160});  // harness
			}
			for (int k = 0; k < 4; ++k) pad(Mat::Trim, on(-.215 + .112 * k, 0, .002), out, {.020, .165, .050}, .5); // pads
			pad(Mat::Trim, on(.335, 0, .008), out, {.022, .095, .060}, .55);
			pad(Mat::Carbon, {-.17, y, .395}, base, {.270, .235, .055}, .42, 20);
			for (int k = -1; k <= 1; k += 2) pad(Mat::Carbon, {-.15, y + .222 * k, .445}, base, {.235, .020, .055}, .5);
			for (int k = 0; k < 2; ++k) pad(Mat::Trim, {-.28 + .21 * k, y, .447 + .035 * k}, base, {.095, .175, .024}, .5);
			tube(Mat::Rim, {Vec3(-.20, y, .484), Vec3(-.20, y, .492), Vec3(-.20, y, .493)}, {.026, .024, 0}, 14); // buckle
			return;
		}
		const bool sport = s.seat == Sport;
		pad(Mat::Interior, on(-.01, 0, -.030), out, {.055, .215, .285}, .45, 22);
		for (int k = 0; k < (sport ? 5 : 4); ++k) pad(Mat::Trim, on((sport ? -.205 : -.200) + (sport ? .098 : .130) * k, 0, .018), out, {.030, sport ? .125 : .165, sport ? .047 : .064}, .55); // fluted centre
		for (int k = -1; k <= 1; k += 2)
		{
			pad(sport ? Mat::Interior : Mat::Trim, on(-.03, (sport ? .185 : .205) * k, .030), out, {sport ? .070 : .048, .048, .235}, .60);
			pad(Mat::Interior, {-.14, y + .195 * k, .455}, base, {.245, .045, sport ? .060 : .045}, .60);
			tube(Mat::Steel, {on(.25, .050 * k, -.02), on(.36, .050 * k, -.01)}, {.006, .006}, 8);
		}
		pad(Mat::Interior, {-.17, y, .400}, base, {.275, .230, .060}, .42, 20);
		for (int k = 0; k < 3; ++k) pad(Mat::Trim, {-.305 + .145 * k, y, .448 + .025 * k}, base, {.070, .145, .030}, .55);
		pad(Mat::Interior, on(.375, 0, -.005), out, {.045, sport ? .120 : .140, sport ? .072 : .058}, .55, 20);
		pad(Mat::Trim, on(.375, 0, .030), out, {.016, sport ? .080 : .110, .045}, .6);
		// Three-point belt from the pillar to the buckle.
		const double w = y < 0 ? -1 : 1; double reach = fit.half(-.5) - .075; const double high = fit.belt(-.5) + .085;
		while (reach > .3 && fit.top(-.5, reach + .012) < high + .045) reach -= .01; // inboard until it clears the glass
		const Vec3 a(-.50, w * reach, high), c(-.50, w * (fit.half(-.5) - .075), .40);
		const Vec3 d = (c - a).norm(); m.box(Mat::Rubber, fit.at((a + c) * .5), X, X.cross(d) * -1, d, {.022, .0015, (c - a).len() * .5});
		pad(Mat::Rubber, a, {.022, .012, .030}, .5); pad(Mat::KerbRed, {-.32, y - w * .245, .500}, {.014, .010, .026}, .5);
	}

	void bench()
	{
		const double x = s.rear + .20, w = std::min(.500, fit.half(x) - .10), roof = fit.top(x - .10, .30);
		const double topZ = std::min(.93, roof - .19), h = (topZ - .44) * .5;
		const Vec3 up = Vec3(-.26, 0, .966).norm(), out = up.cross(Y) * -1, c(x, 0, .44 + h);
		pad(Mat::Interior, c - out * .03, out, {.055, w + .02, h + .02}, .30, 24);
		for (int side = -1; side <= 1; side += 2)
		{
			for (int k = 0; k < 4; ++k) pad(Mat::Trim, c + Y * (side * (w * .54 - .150 + .100 * k)) + out * .018, out, {.030, .046, h * .88}, .55);
			pad(Mat::Trim, {x + .23, side * w * .52, .445}, Vec3(.985, 0, .17).norm(), {.215, w * .42, .050}, .50, 18);
			const double hz = std::min(topZ + .075, fit.top(x - .14, w * .55) - .085);
			if (hz > topZ + .02) { pad(Mat::Interior, {x - .12, side * w * .54, hz}, out, {.036, .110, .055}, .55); }
		}
		pad(Mat::Interior, {x + .23, 0, .425}, {.215, w + .01, .045}, .35, 20);
		pad(Mat::Interior, c + out * .012, out, {.036, .040, h * .92}, .5);
	}

	void driver()
	{
		const double y = kDriver; const Vec3 h = hub();
		m.ellipsoid(Mat::Rubber, fit.at({-.31, y, .70}), {.125, .185, .250}, 20);                   // torso
		m.ellipsoid(Mat::Rubber, fit.at({-.30, y, .870}), {.105, .215, .080}, 18);                  // shoulders
		for (int k = -1; k <= 1; k += 2)
		{
			const Vec3 sh(-.29, y + .205 * k, .860), el(-.115, y + .275 * k, .690), wr(h.x - .055, y + (s.rimR + .012) * k, h.z + .005);
			tube(Mat::Rubber, {sh, (sh + el) * .5, el, el + Vec3(.01, 0, .003)}, {.056, .052, .044, .040}, 14);
			tube(Mat::Rubber, {el + Vec3(-.02, 0, -.010), el, (el + wr) * .5, wr}, {.020, .043, .038, .029}, 14);
			tube(Mat::Trim, {wr - Vec3(.045, 0, .012), wr}, {.036, .034}, 14);                      // glove cuff
			pad(Mat::Trim, wr + Vec3(.032, 0, .008), {.036, .027, .044}, .75);                     // fist on the rim
			for (int f = 0; f < 4; ++f) pad(Mat::Trim, wr + Vec3(.062, -.010 * k, .032 - .019 * f), {.014, .024, .0095}, .8, 10);
			pad(Mat::Trim, wr + Vec3(.030, -.026 * k, .034), {.012, .012, .030}, .8, 10);          // thumb
			tube(Mat::Rubber, {Vec3(-.30, y + .095 * k, .515), Vec3(-.05, y + .105 * k, .575), Vec3(.20, y + .115 * k, .580), Vec3(.24, y + .115 * k, .565)}, {.080, .080, .064, .045}, 14);
			tube(Mat::Rubber, {Vec3(.19, y + .115 * k, .580), Vec3(.42, y + .10 * k, .43), Vec3(.56, y + .09 * k, .37)}, {.062, .052, .040}, 14);
		}
		m.ellipsoid(Mat::Accent, fit.at({-.26, y, 1.005}), {.130, .110, .120}, 28);                 // helmet
		m.ellipsoid(Mat::Window, fit.at({-.195, y, 1.015}), {.085, .094, .043}, 20);                // visor
		m.box(Mat::Rubber, fit.at({-.27, y, .905}), {.075, .075, .02});
	}

	void cage()
	{
		auto under = [&](double x, double y) { return Vec3(x, y, fit.top(x, y) - .055); };
		const double hx = s.rear + .10;
		for (int k = -1; k <= 1; k += 2)
		{
			const double y = .42 * k;
			rod(Mat::Steel, {hx, .54 * k, .32}, under(hx, y), .018);
			rod(Mat::Steel, under(hx, y), {hx - .52, .36 * k, std::min(fit.belt(hx - .52) + .02, fit.top(hx - .52, .36) - .05)}, .015);
			if (s.cage < 2) continue;
			rod(Mat::Steel, under(hx, y), under(-.15, y), .016); rod(Mat::Steel, under(-.15, y), under(.25, y), .016);
			rod(Mat::Steel, under(.25, y), {.62, .50 * k, D}, .016);
			rod(Mat::Steel, {hx, .575 * k, .42}, {.46, .600 * k, .62}, .016); rod(Mat::Steel, {hx, .575 * k, .64}, {.46, .600 * k, .42}, .016); // door cross
		}
		rod(Mat::Steel, under(hx, -.42), under(hx, .42), .018);
		if (s.cage == 2) { rod(Mat::Steel, {hx, -.52, .40}, under(hx, .40), .015); rod(Mat::Steel, {hx, .52, .40}, under(hx, -.40), .015); rod(Mat::Steel, under(.25, -.42), under(.25, .42), .016); }
		rod(Mat::Steel, {hx, -.53, .80}, {hx, .53, .80}, .015); // harness bar
	}

	/** Mid-engined: the engine itself sits under the rear glass. */
	void engine()
	{
		const double x = s.rear - .30;
		auto z = [&](double dx, double y, double up) { return std::min(fit.belt(x + dx) - .02 + up, fit.top(x + dx, y) - .035); };
		for (int k = -1; k <= 1; k += 2)
		{
			pad(Mat::Trim, {x, .185 * k, z(0, .22, .030)}, {.235, .070, .036}, .40, 20);
			for (int r = 0; r < 6; ++r) box(Mat::Rubber, {x - .19 + .076 * r, .185 * k, z(0, .22, .030) + .031}, {.005, .055, .006});
			tube(Mat::Steel, {Vec3(x + .27, .06 * k, z(.27, .1, .055)), Vec3(x - .27, .42 * k, z(-.27, .42, .045))}, {.012, .012}, 12); // brace
			for (int r = 0; r < 4; ++r) tube(Mat::Carbon, {Vec3(x - .15 + .10 * r, .10 * k, z(0, .1, .045)), Vec3(x - .15 + .10 * r, .03 * k, z(0, .1, .062))}, {.020, .024}, 12);
		}
		pad(Mat::Carbon, {x, 0, z(-.05, .05, .064)}, {.230, .056, .030}, .45, 20);
	}

	/** Behind the seats of the two-seaters. */
	void shelf()
	{
		const double x = s.rear - .30;
		auto z = [&](double dx, double up) { return fit.belt(x + dx) - .02 + up; };
		if (model == 0) // fuel cell with its filler, and a coiled hose
		{
			pad(Mat::KerbRed, {x, -.08, z(0, .035)}, {.170, .200, .045}, .22, 20);
			tube(Mat::Steel, {Vec3(x, -.08, z(0, .07)), Vec3(x, -.08, z(0, .095)), Vec3(x, -.08, z(0, .097))}, {.050, .046, 0}, 20);
			for (int k = -1; k <= 1; k += 2) box(Mat::Rubber, {x + .10 * k, -.08, z(0, .040)}, {.012, .206, .045});
			tube(Mat::Rubber, {Vec3(x, .12, z(0, .03)), Vec3(x + .05, .26, z(0, .02)), Vec3(x + .20, .32, z(.2, .02))}, {.014, .014, .014}, 10);
		}
		else if (model == 5) for (int k = 0; k < 7; ++k) pad(k % 3 == 1 ? Mat::Trim : Mat::Interior, {x + .02, -.36 + .12 * k, z(0, .004)}, {.200, .054, .022}, .45, 14); // fluted parcel shelf
		else for (int k = 0; k < 2; ++k) // fitted luggage
		{
			const double y = k ? .24 : -.17, w = k ? .15 : .22;
			pad(Mat::Trim, {x, y, z(0, .040)}, {.130, w, .048}, .40, 20);
			for (int q = -1; q <= 1; q += 2) { box(Mat::Rubber, {x, y + q * w * .55, z(0, .042)}, {.133, .012, .048}); box(Mat::Rim, {x + .131, y + q * w * .55, z(0, .050)}, {.004, .015, .012}); }
		}
	}

	Cabin(Mesh& to, const CabinFit& f, int which) : m(to), fit(f), model(which < 0 || which >= kCarModels ? 0 : which), s(style(which)), D(clampd(f.belt(.45) + .004, .835, .872)) {}

public:
	/** Everything seen through the glass except the steering wheel, which turns. */
	static void build(Mesh& m, const CabinFit& fit, int model)
	{
		Cabin c(m, fit, model);
		c.doors(); c.dash(); c.console();
		for (int side = -1; side <= 1; side += 2) c.seat(kDriver * side);
		if (c.s.bench) c.bench();
		if (c.s.cage) c.cage();
		if (c.model == 4) c.engine(); else if (!c.s.bench) c.shelf();
		c.driver();
		for (int k = 0; k < 3; ++k) c.pad(Mat::Steel, {.60, kDriver - .11 + .10 * k, .43}, Vec3(.80, 0, .60), {.008, .034, .050}, .3, 10); // pedals
	}

	/** Steering wheel about its own hub: X runs up the column away from the driver, Z is up the rim. */
	static Mesh wheel(int model)
	{
		Mesh m;
		const Style& s = style(model); const double R = s.rimR;
		const Vec3 X(1, 0, 0), Y(0, 1, 0);
		auto rim = [&](double deg) {
			const double a = deg * kPi / 180; double y = std::cos(a), z = std::sin(a);
			if (s.rim == FlatBottom) z = z < -.70 ? -.70 - (-.70 - z) * .22 : z;
			if (s.rim == Squared || s.rim == OpenTop) { const double k = std::pow(std::pow(std::fabs(y), 3.6) + std::pow(std::fabs(z), 3.6), -1 / 3.6); y *= k; z *= k * .80; }
			return Vec3(0, y * R, z * R);
		};
		const bool open = s.rim == OpenTop; const int n = open ? 48 : 64; const double from = open ? -222 : 0, span = open ? 264 : 360;
		std::vector<Vec3> path; std::vector<double> thick;
		for (int i = 0; i <= n; ++i) { path.push_back(rim(from + span * i / n)); thick.push_back(open && (i < 2 || i > n - 2) ? .010 : model == 2 ? .0125 : .0155); }
		// Seam-free ring: carry the frame round by hand rather than closing a tube.
		m.grid(n + 1, 13, [&](double i, double j) {
			const size_t a = std::min(size_t(n - 1), size_t(i)); const double t = i - double(a), b = 2 * kPi * j / 12;
			const Vec3 c = path[a] + (path[a + 1] - path[a]) * t; const Vec3 before = !open && a == 0 && t == 0 ? path[size_t(n - 1)] : path[a > 0 ? a - 1 : 0];
			const Vec3 after = !open && i > n - .5 ? path[1] : path[std::min(size_t(n), a + 1 + (t > .5 ? 1 : 0))], d = (after - (t > .5 ? path[a] : before)).norm(), side = d.cross(X).norm();
			return c + (X * std::cos(b) + side * std::sin(b)) * lerpd(thick[a], thick[a + 1], t);
		}, [&](const Vec3& q, double i, double) {
			const double deg = from + span * i / n; (void)q;
			if (model != 0 && std::fabs(deg - 90) < 4) return Mat::Trim;                                               // straight-ahead mark
			return model == 2 ? Mat::Wood : (std::fabs(std::cos(deg * kPi / 180)) > .72 && model != 5) ? Mat::Interior : Mat::Rubber; // grips
		}, true);
		if (open) for (int e = 0; e < 2; ++e) m.ellipsoid(Mat::Rubber, path[size_t(e ? n : 0)], {.0155, .0155, .012}, 12);
		// Spokes and boss.
		auto spoke = [&](double deg, double w, Mat k) {
			const Vec3 a = rim(deg), d = a.norm(), c = a * .55 + X * .012; pad(m, k, c, X, d, {.006, a.len() * .47, w}, .35, 14);
		};
		const Mat metal = model == 0 || model == 4 ? Mat::Carbon : Mat::Rim;
		spoke(0, .024, metal); spoke(180, .024, metal);
		if (model == 2 || model == 5) spoke(270, .022, metal);
		else if (s.rim == FlatBottom) { spoke(248, .013, metal); spoke(292, .013, metal); }
		const Vec3 boss(-.012, 0, 0);
		if (model == 2 || model == 5) { CityKit::tube(m, Mat::Interior, {X * .035, X * .0, X * -.018, X * -.024}, {.050, .062, .052, 0}, 28); CityKit::tube(m, Mat::Rim, {X * -.004, X * -.0185, X * -.016}, {.065, .055, .050}, 28); }
		else if (model == 0 || model == 4)
		{
			pad(m, Mat::Carbon, boss, X, Y, {.012, R * .66, .046}, .30, 22);
			const Mat caps[4] = {Mat::KerbRed, Mat::BoardYellow, Mat::BoardBlue, Mat::Steel};
			for (int k = 0; k < 8; ++k) { const Vec3 c = boss + Vec3(-.011, (k < 4 ? -1 : 1) * R * (k % 2 ? .52 : .36), k % 4 < 2 ? .022 : -.022); CityKit::tube(m, caps[(k * 3 + model) % 4], {c, c - X * .007, c - X * .008}, {.0085, .0080, 0}, 12); }
			for (int k = -1; k <= 1; k += 2) { const Vec3 c = boss + Vec3(-.011, .030 * k, -.052); CityKit::tube(m, Mat::Rubber, {c, c - X * .012, c - X * .013}, {.013, .011, 0}, 12); }
		}
		else
		{
			pad(m, Mat::Interior, boss, X, Y, {.022, .066, .056}, .55, 22);
			for (int k = -1; k <= 1; k += 2) { pad(m, Mat::Rubber, Vec3(-.002, .100 * k, .002), X, Y, {.008, .024, .017}, .4, 12); for (int q = 0; q < 3; ++q) pad(m, Mat::Steel, Vec3(-.010, (.088 + .012 * q) * k, .002), X, Y, {.002, .004, .009}, .4, 8); }
		}
		if (model != 2 && model != 5) for (int k = -1; k <= 1; k += 2) pad(m, model == 0 || model == 4 ? Mat::Carbon : Mat::Rim, Vec3(.034, (R - .030) * k, .035), X, Y, {.003, .026, .044}, .35, 12); // paddles
		return m;
	}
};
}
