// Circuit definition: control points -> smooth centreline -> banking, kerbs, terrain,
// minimum-curvature racing line and a grip-limited speed profile.
#pragma once
#include "ApexTire.h"

namespace apex
{
struct TrackNode
{
	Vec3 pos;                // centreline, m
	double s = 0;            // distance from start line
	double tx = 1, ty = 0;   // unit tangent in plan view
	double curvature = 0;    // + turns right
	double bank = 0;         // dz per metre to the right
	double line = 0;         // racing line offset, + right
	double lineCurvature = 0;
	double speed = 0;        // reference racing speed on the line
	double offLineSpeed = 0; // the same, for a car forced to run its own lane
	double lineX() const { return pos.x - ty * line; }
	double lineY() const { return pos.y + tx * line; }
};

struct TrackPoint
{
	int index = 0;
	double s = 0, lateral = 0; // lateral + = right of centreline
	double height = 0;
	Vec3 normal = Vec3(0, 0, 1);
	Surface surface = Surface::Asphalt;
};

/** Grip envelope used to plan speeds. Deliberately a little under the real tyre peak. */
struct SpeedPlan
{
	double mu = 1.34, mass = 1365, clA = 3.1, cdA = 1.12, power = 330000, maxDrive = 9.0;
	double brakeUse = 0.86;
};

enum class Theme : uint8_t { Countryside, NeonCoast, Desert };

/** Look and lighting of a map. Angles in degrees; colours are linear RGB. */
struct TrackInfo
{
	const char* name = "";
	const char* blurb = "";
	Theme theme = Theme::Countryside;
	double sunPitch = -38, sunYaw = 140, sunLux = 9;
	double sunColor[3] = {1.0, 0.95, 0.86};
	double fogDensity = 0.004;
	double fogColor[3] = {0.45, 0.60, 0.80};
	bool night = false; // street lights and headlights on
};

class Track
{
public:
	static constexpr int kMapCount = 3;
	TrackInfo info;
	double halfWidth = 6.0;
	double kerbWidth = 1.0;
	double verge = 9.0;      // road edge to barrier
	double length = 0;
	double step = 2.0;
	std::vector<TrackNode> nodes;

	int count() const { return int(nodes.size()); }
	int wrap(int i) const { const int n = count(); i %= n; return i < 0 ? i + n : i; }
	const TrackNode& at(int i) const { return nodes[size_t(wrap(i))]; }
	double barrier() const { return halfWidth + verge; }

	/** Maps by index; see Vault/Maps.md for how to add one. */
	static Track make(int id)
	{
		switch (((id % kMapCount) + kMapCount) % kMapCount)
		{
		case 1: return palmeraBay();
		case 2: return redMesa();
		default: return apexRidge();
		}
	}

	struct Corner { double x, y, z, r; };
	/** Straights joined by arcs. The first entry is the start line (radius 0, on a straight). */
	static std::vector<Vec3> rounded(const std::vector<Corner>& c)
	{
		std::vector<Vec3> out;
		const size_t n = c.size();
		for (size_t i = 0; i < n; ++i)
		{
			const Vec3 a(c[(i + n - 1) % n].x, c[(i + n - 1) % n].y, c[(i + n - 1) % n].z), p(c[i].x, c[i].y, c[i].z), b(c[(i + 1) % n].x, c[(i + 1) % n].y, c[(i + 1) % n].z);
			Vec3 in = p - a, ex = b - p;
			in.z = ex.z = 0; in = in.norm(); ex = ex.norm();
			const double turn = std::atan2(in.x * ex.y - in.y * ex.x, in.x * ex.x + in.y * ex.y);
			const double cut = c[i].r * std::tan(std::fabs(turn) * 0.5);
			Vec3 last = p;
			if (cut < 0.5) out.push_back(p);
			else
			{
				const Vec3 t0 = p - in * cut;
				const Vec3 side = Vec3(-in.y, in.x, 0) * signd(turn);
				const int k = std::max(2, int(std::fabs(turn) * c[i].r / 14.0));
				for (int j = 0; j <= k; ++j)
				{
					const double q = std::fabs(turn) * j / k;
					last = t0 + in * (c[i].r * std::sin(q)) + side * (c[i].r * (1 - std::cos(q)));
					out.push_back(last);
				}
			}
			// Even spacing along the following straight keeps the spline from overshooting.
			const size_t w = (i + 1) % n;
			const Vec3 nx = Vec3(c[(i + 2) % n].x, c[(i + 2) % n].y, 0) - Vec3(b.x, b.y, 0);
			const Vec3 en = nx.norm();
			const double t2 = std::fabs(std::atan2(ex.x * en.y - ex.y * en.x, ex.x * en.x + ex.y * en.y));
			const Vec3 stop = b - ex * (c[w].r * std::tan(t2 * 0.5));
			const double d = Vec3(stop.x - last.x, stop.y - last.y, 0).len();
			const int m = std::max(1, int(d / 22.0));
			for (int j = 1; j < m; ++j) out.push_back(last + (stop - last) * (double(j) / m));
		}
		return out;
	}

	/** Original neon-lit beach-city street circuit at dusk: walls close, kerbs flat, no run-off. */
	static Track palmeraBay()
	{
		Track t;
		t.info.name = "PALMERA BAY";
		t.info.blurb = "Beach-city avenues in the last hour of sun";
		t.info.theme = Theme::NeonCoast;
		t.info.sunPitch = -11; t.info.sunYaw = 158; t.info.sunLux = 5.0; // low, ahead on the seafront straight
		t.info.sunColor[0] = 1.0; t.info.sunColor[1] = 0.68; t.info.sunColor[2] = 0.42;
		t.info.fogDensity = 0.009;
		t.info.fogColor[0] = 0.86; t.info.fogColor[1] = 0.62; t.info.fogColor[2] = 0.46;
		t.info.night = true;
		t.verge = 3.6;
		t.build(rounded({{0, 0, 3, 0}, {520, 0, 3, 34}, {520, 180, 4, 30}, {705, 180, 7, 32}, {705, 425, 9, 42}, {430, 425, 5, 28},
						 {430, 610, 4, 34}, {150, 610, 3.5, 36}, {150, 335, 3, 30}, {-140, 335, 3, 34}, {-215, 420, 3, 40}, {-390, 420, 3, 50}, {-390, 0, 3, 46}}));
		return t;
	}

	/** Fast desert road course through sandstone mesas at golden hour. */
	static Track redMesa()
	{
		Track t;
		t.info.name = "RED MESA";
		t.info.blurb = "High-speed desert canyon at golden hour";
		t.info.theme = Theme::Desert;
		t.info.sunPitch = -14; t.info.sunYaw = 205; t.info.sunLux = 7.5;
		t.info.sunColor[0] = 1.0; t.info.sunColor[1] = 0.78; t.info.sunColor[2] = 0.55;
		t.info.fogDensity = 0.006;
		t.info.fogColor[0] = 0.80; t.info.fogColor[1] = 0.52; t.info.fogColor[2] = 0.34;
		t.halfWidth = 6.5;
		t.verge = 11;
		t.build(rounded({{0, 0, 20, 0}, {780, 0, 24, 110}, {960, 330, 40, 95}, {600, 430, 52, 55}, {720, 740, 48, 100}, {260, 900, 34, 130},
						 {130, 560, 26, 48}, {-190, 640, 30, 90}, {-420, 880, 40, 75}, {-690, 560, 32, 120}, {-560, 0, 18, 110}}));
		return t;
	}

	/** Countryside club circuit: 4.2 km, 16 corners, about 34 m of elevation change. */
	static Track apexRidge()
	{
		// Clockwise in the X-forward / Y-right plane.
		static const double c[][3] = {
			{0, 0, 10},      {180, 0, 10},    {380, 2, 11},     {560, 10, 13},   {680, 40, 16},
			{728, 120, 19},  {690, 205, 22},  {585, 240, 25},   {490, 285, 28},  {462, 375, 32},
			{535, 440, 36},  {660, 462, 39},  {790, 468, 40},   {868, 480, 39},  {888, 515, 38},
			{862, 546, 37},  {770, 560, 34},  {660, 585, 31},   {560, 640, 27},  {455, 640, 25},
			{370, 585, 23},  {285, 610, 21},  {200, 690, 19},   {90, 710, 17},   {20, 630, 15},
			{55, 535, 14},   {140, 455, 13},  {158, 355, 12},   {85, 285, 11},   {-20, 283, 10},
			{-85, 262, 9},   {-130, 215, 8},  {-190, 205, 7},   {-240, 245, 7},  {-310, 262, 6},
			{-385, 215, 6},  {-395, 115, 7},  {-340, 30, 7},    {-235, 3, 8},    {-110, 0, 9}};
		Track t;
		t.info.name = "APEX RIDGE";
		t.info.blurb = "Flowing countryside circuit in clear daylight";
		std::vector<Vec3> pts;
		for (const auto& p : c) pts.emplace_back(p[0], p[1], p[2]);
		t.build(pts);
		return t;
	}

	void build(const std::vector<Vec3>& ctrl)
	{
		// Dense Catmull-Rom, then arc-length resample and smooth.
		std::vector<Vec3> dense;
		const int n = int(ctrl.size());
		for (int i = 0; i < n; ++i)
		{
			const Vec3 &a = ctrl[size_t((i + n - 1) % n)], &b = ctrl[size_t(i)], &c = ctrl[size_t((i + 1) % n)], &d = ctrl[size_t((i + 2) % n)];
			for (int k = 0; k < 100; ++k)
			{
				const double u = k / 100.0;
				dense.push_back((b * 2.0 + (c - a) * u + (a * 2.0 - b * 5.0 + c * 4.0 - d) * (u * u) + (b * 3.0 - a - c * 3.0 + d) * (u * u * u)) * 0.5);
			}
		}
		std::vector<Vec3> pts = resample(dense, step);
		for (int pass = 0; pass < 60; ++pass)
		{
			std::vector<Vec3> q = pts;
			const size_t m = pts.size();
			for (size_t i = 0; i < m; ++i) q[i] = pts[i] * 0.5 + (pts[(i + m - 1) % m] + pts[(i + 1) % m]) * 0.25;
			pts.swap(q);
		}
		pts = resample(pts, step);

		nodes.assign(pts.size(), TrackNode());
		const int m = count();
		length = 0;
		for (int i = 0; i < m; ++i)
		{
			nodes[size_t(i)].pos = pts[size_t(i)];
			nodes[size_t(i)].s = length;
			const Vec3 d = pts[size_t((i + 1) % m)] - pts[size_t(i)];
			length += std::sqrt(d.x * d.x + d.y * d.y);
		}
		for (int i = 0; i < m; ++i)
		{
			const Vec3 d = at(i + 1).pos - at(i - 1).pos;
			const double l = std::sqrt(d.x * d.x + d.y * d.y);
			TrackNode& k = nodes[size_t(i)];
			k.tx = d.x / l;
			k.ty = d.y / l;
			k.curvature = curvature3(at(i - 3).pos, k.pos, at(i + 3).pos);
		}
		std::vector<double> bank(size_t(m), 0.0);
		for (int i = 0; i < m; ++i)
		{
			double avg = 0;
			for (int k = -12; k <= 12; ++k) avg += at(i + k).curvature / 25.0;
			bank[size_t(i)] = -clampd(avg * 3.2, -0.075, 0.075);
		}
		for (int i = 0; i < m; ++i) nodes[size_t(i)].bank = bank[size_t(i)];
		solveRacingLine();
		planSpeeds(SpeedPlan());
	}

	/** Nearest centreline node. hint < 0 searches the whole lap. */
	int nearest(double x, double y, int hint = -1) const
	{
		int best = 0;
		double bd = 1e30;
		auto test = [&](int i) {
			const TrackNode& k = at(i);
			const double d = (k.pos.x - x) * (k.pos.x - x) + (k.pos.y - y) * (k.pos.y - y);
			if (d < bd) { bd = d; best = wrap(i); }
		};
		if (hint >= 0)
		{
			for (int i = -20; i <= 20; ++i) test(hint + i);
			return best;
		}
		for (int i = 0; i < count(); i += 6) test(i);
		const int coarse = best;
		for (int i = -6; i <= 6; ++i) test(coarse + i);
		return best;
	}

	bool hasKerb(int i) const { return std::fabs(at(i).curvature) > 0.0045; }

	TrackPoint sample(double x, double y, int hint = -1) const
	{
		TrackPoint r;
		int i = nearest(x, y, hint);
		double u = along(i, x, y);
		if (u < 0) { i = wrap(i - 1); u = along(i, x, y); }
		u = saturate(u);
		const TrackNode &a = at(i), &b = at(i + 1);
		double tx = lerpd(a.tx, b.tx, u), ty = lerpd(a.ty, b.ty, u);
		const double tl = std::sqrt(tx * tx + ty * ty);
		tx /= tl; ty /= tl;
		const double cx = lerpd(a.pos.x, b.pos.x, u), cy = lerpd(a.pos.y, b.pos.y, u), cz = lerpd(a.pos.z, b.pos.z, u);
		const double seg = segLen(i);
		r.index = i;
		r.s = a.s + u * seg;
		r.lateral = -(x - cx) * ty + (y - cy) * tx;
		const double bank = lerpd(a.bank, b.bank, u);
		const double ad = std::fabs(r.lateral);
		const double edge = barrier() + 1.0;
		const double dIn = clampd(r.lateral, -edge, edge);
		r.height = cz + bank * dIn;
		const double slope = (b.pos.z - a.pos.z) / seg;
		// Tangent (tx,ty,slope) and right (-ty,tx,bank): normal = forward x right.
		r.normal = Vec3(tx, ty, slope).cross(Vec3(-ty, tx, bank)).norm();
		if (ad <= halfWidth) r.surface = Surface::Asphalt;
		else if (ad <= halfWidth + kerbWidth && hasKerb(i))
		{
			r.surface = Surface::Kerb;
			r.height += kerbHeight(r.s, ad - halfWidth);
		}
		else
		{
			r.surface = info.theme == Theme::NeonCoast ? Surface::Kerb // paved shoulder
					: isGravel(i, r.lateral) ? Surface::Gravel : Surface::Grass;
			if (ad > edge)
			{
				const double t = smooth01((ad - edge) / (info.theme == Theme::NeonCoast ? 14.0 : 70.0));
				r.height = lerpd(r.height, hills(x, y), t);
			}
		}
		return r;
	}

	/** Gravel traps sit on the outside of the slower corners. */
	bool isGravel(int i, double lateral) const
	{
		const double k = at(i).curvature;
		return info.theme != Theme::NeonCoast && std::fabs(k) > 0.010 && lateral * k < 0;
	}

	static double kerbHeight(double s, double across)
	{
		return 0.035 * saturate(across / 0.5) + 0.010 * std::sin(s * 2.0 * kPi / 1.2) * saturate(across / 0.3);
	}

	/** Rolling countryside used away from the circuit. */
	double hills(double x, double y) const
	{
		if (info.theme == Theme::NeonCoast) // flat city grid, then beach and sea bed to the left
			return y > -26 ? 2.7 : std::max(-6.0, 2.7 - 3.4 * smooth01((-26 - y) / 60.0) - 0.05 * std::max(0.0, -86 - y));
		if (info.theme == Theme::Desert)
		{
			const double n = std::sin(x * 0.0068 + 0.7) * std::sin(y * 0.0079 - 0.9) + 0.35 * std::sin(x * 0.019 - y * 0.013) + 0.12 * std::sin(x * 0.051 + y * 0.047);
			// Two terraces with steep faces: mesas.
			return 22 + 4 * std::sin(x * 0.011) * std::cos(y * 0.009) + 34 * smooth01((n - 0.38) / 0.10) + 30 * smooth01((n - 0.66) / 0.09);
		}
		return 16.0 + 13.0 * std::sin(x * 0.0061 + 1.3) * std::cos(y * 0.0053 - 0.4) + 7.0 * std::sin(x * 0.013 + y * 0.011) + 2.2 * std::sin(x * 0.037 - y * 0.029);
	}

	/** Position on the track at distance s, `offset` metres right of the centreline. */
	Vec3 pointAt(double s, double offset, Vec3* fwd = nullptr, Vec3* up = nullptr) const
	{
		s = std::fmod(s, length);
		if (s < 0) s += length;
		int i = std::min(count() - 1, int(s / length * count()));
		while (i > 0 && at(i).s > s) --i;
		while (i < count() - 1 && at(i + 1).s <= s) ++i;
		const double u = saturate((s - at(i).s) / segLen(i));
		const TrackNode &a = at(i), &b = at(i + 1);
		const double tx = lerpd(a.tx, b.tx, u), ty = lerpd(a.ty, b.ty, u), bank = lerpd(a.bank, b.bank, u);
		const Vec3 f = Vec3(tx, ty, (b.pos.z - a.pos.z) / segLen(i)).norm();
		const Vec3 r = Vec3(-ty, tx, bank);
		if (fwd) *fwd = f;
		if (up) *up = f.cross(r).norm();
		return a.pos + (b.pos - a.pos) * u + r * offset;
	}

	/** Plans both the racing-line speed and the slower off-line (overtaking) speed. */
	void planSpeeds(const SpeedPlan& g)
	{
		std::vector<double> k(nodes.size());
		for (size_t i = 0; i < nodes.size(); ++i) k[i] = std::fabs(nodes[i].lineCurvature);
		const std::vector<double> onLine = planFor(g, k);
		// A lane 3.5 m inside the centreline is the tightest an overtaking car runs.
		for (size_t i = 0; i < nodes.size(); ++i)
		{
			const double c = std::fabs(nodes[i].curvature);
			k[i] = std::max(k[i], c / (1.0 - std::min(0.5, 3.5 * c)));
		}
		const std::vector<double> offLine = planFor(g, k);
		for (size_t i = 0; i < nodes.size(); ++i)
		{
			nodes[i].speed = onLine[i];
			nodes[i].offLineSpeed = std::min(onLine[i], offLine[i]);
		}
	}

	/** Cornering limit, then backward (braking) and forward (traction, power) passes. */
	std::vector<double> planFor(const SpeedPlan& g, const std::vector<double>& curv) const
	{
		const int n = count();
		const double aero = 0.5 * 1.2 * g.clA * g.mu / g.mass;
		const double dragK = 0.5 * 1.2 * g.cdA / g.mass;
		std::vector<double> v(curv.size());
		for (size_t i = 0; i < v.size(); ++i)
		{
			const double c = curv[i] - aero;
			v[i] = c <= 1e-5 ? 95.0 : std::min(95.0, std::sqrt(g.mu * kGravity / c));
		}
		auto spare = [&](size_t i) {
			const double total = g.mu * kGravity + aero * v[i] * v[i];
			const double lat = v[i] * v[i] * curv[i];
			return std::sqrt(std::max(0.0, total * total - lat * lat));
		};
		for (int j = 2 * n; j >= 0; --j)
		{
			const size_t nx = size_t(wrap(j + 1)), k = size_t(wrap(j));
			const double a = g.brakeUse * spare(nx) + dragK * v[nx] * v[nx];
			v[k] = std::min(v[k], std::sqrt(v[nx] * v[nx] + 2 * a * lineStep(j)));
		}
		for (int j = 0; j <= 2 * n; ++j)
		{
			const size_t pv = size_t(wrap(j)), k = size_t(wrap(j + 1));
			const double s = std::max(5.0, v[pv]);
			const double a = std::min({0.6 * spare(pv), g.maxDrive, g.power / (g.mass * s)}) - dragK * s * s - 0.13;
			v[k] = std::min(v[k], std::sqrt(std::max(1.0, s * s + 2 * a * lineStep(j))));
		}
		return v;
	}

	double pointSpeed(double s) const
	{
		s = std::fmod(s, length);
		if (s < 0) s += length;
		return at(int(s / length * count())).speed;
	}

	double plannedLapTime() const
	{
		double t = 0;
		for (int i = 0; i < count(); ++i) t += lineStep(i) / std::max(1.0, 0.5 * (at(i).speed + at(i + 1).speed));
		return t;
	}

	double lineStep(int i) const
	{
		const double dx = at(i + 1).lineX() - at(i).lineX(), dy = at(i + 1).lineY() - at(i).lineY();
		return std::sqrt(dx * dx + dy * dy);
	}

private:
	double segLen(int i) const
	{
		i = wrap(i);
		return i == count() - 1 ? length - at(i).s : at(i + 1).s - at(i).s;
	}
	double along(int i, double x, double y) const
	{
		const Vec3 &a = at(i).pos, &b = at(i + 1).pos;
		const double dx = b.x - a.x, dy = b.y - a.y;
		return ((x - a.x) * dx + (y - a.y) * dy) / (dx * dx + dy * dy);
	}
	static double curvature3(const Vec3& a, const Vec3& b, const Vec3& c)
	{
		const double x1 = b.x - a.x, y1 = b.y - a.y, x2 = c.x - b.x, y2 = c.y - b.y, x3 = c.x - a.x, y3 = c.y - a.y;
		const double d = std::sqrt((x1 * x1 + y1 * y1) * (x2 * x2 + y2 * y2) * (x3 * x3 + y3 * y3));
		return d < 1e-9 ? 0 : 2.0 * (x1 * y2 - y1 * x2) / d;
	}
	static std::vector<Vec3> resample(const std::vector<Vec3>& in, double want)
	{
		const size_t n = in.size();
		std::vector<double> d(n + 1, 0.0);
		for (size_t i = 0; i < n; ++i)
		{
			const Vec3 e = in[(i + 1) % n] - in[i];
			d[i + 1] = d[i] + std::sqrt(e.x * e.x + e.y * e.y);
		}
		const int m = int(d[n] / want);
		std::vector<Vec3> out;
		size_t j = 0;
		for (int i = 0; i < m; ++i)
		{
			const double s = d[n] * i / m;
			while (d[j + 1] < s) ++j;
			out.push_back(in[j] + (in[(j + 1) % n] - in[j]) * ((s - d[j]) / (d[j + 1] - d[j])));
		}
		return out;
	}

	/** Coarse-to-fine curvature smoothing of the lateral offset (after Coulom's K1999). */
	void solveRacingLine()
	{
		const int n = count();
		const double limit = halfWidth - 1.35; // car half width + margin
		auto pt = [&](int i) { return Vec3(at(i).lineX(), at(i).lineY(), 0); };
		for (int stride = 64; stride >= 1; stride /= 2)
		{
			const int iters = 60 * int(std::sqrt(double(stride))) + 40;
			const int m = n / stride;
			auto id = [&](int k) { k %= m; if (k < 0) k += m; return k * stride; };
			for (int it = 0; it < iters; ++it)
				for (int k = 0; k < m; ++k)
				{
					TrackNode& node = nodes[size_t(id(k))];
					const Vec3 pp = pt(id(k - 2)), pv = pt(id(k - 1)), nx = pt(id(k + 1)), nn = pt(id(k + 2));
					const Vec3 cur = pt(id(k));
					const double c1 = curvature3(pp, pv, cur), c2 = curvature3(cur, nx, nn);
					const double l1 = (cur - pv).len(), l2 = (nx - cur).len();
					const double want = (l2 * c1 + l1 * c2) / (l1 + l2);
					// Offset that puts this point on the chord prev-next, then nudge to `want`.
					const double ex = nx.x - pv.x, ey = nx.y - pv.y;
					const double nxn = -node.ty, nyn = node.tx;
					const double det = nxn * ey - nyn * ex;
					if (std::fabs(det) < 1e-9) continue;
					const double chord = ((pv.x - node.pos.x) * ey - (pv.y - node.pos.y) * ex) / det;
					node.line = chord + 0.01;
					const double dc = curvature3(pv, pt(id(k)), nx) / 0.01;
					node.line = std::fabs(dc) > 1e-12 ? clampd(chord + want / dc, -limit, limit) : clampd(chord, -limit, limit);
				}
			for (int k = 0; k < m; ++k)
			{
				const int a = id(k), b = k == m - 1 ? n : a + stride;
				const double la = at(a).line, lb = at(b).line;
				for (int j = a + 1; j < b; ++j) nodes[size_t(j)].line = lerpd(la, lb, double(j - a) / (b - a));
			}
		}
		for (int i = 0; i < n; ++i) nodes[size_t(i)].lineCurvature = curvature3(pt(i - 3), pt(i), pt(i + 3));
	}
};
} // namespace apex
