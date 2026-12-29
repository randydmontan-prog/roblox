// The player as a person: looks, wardrobe, poses and the mesh of every body part and garment.
// Figures face +X with their feet at z = 0. Each part is modelled around the joint it turns on,
// so a host only has to place kParts rigid meshes with the transforms from pose().
#pragma once
#include "ApexFaceScan.h"
#include "ApexMesh.h"

namespace apex
{
/** One choice per option. Identity options are free; clothes have to be owned (see Wardrobe). */
struct Outfit
{
	enum Option { Build, Skin, Hair, HairColour, Beard, Top, TopColour, Bottoms, BottomsColour, Shoes, ShoesColour, Hat, HatColour, Glasses, OptionCount };
	enum { Tee, Tank, Polo, CampShirt, Hoodie, TrackTop, Varsity, Moto };
	enum { Jeans, Chinos, Joggers, Cargo, Shorts, TrackPants, Skirt, RaceTrousers };
	enum { Canvas, HighTops, Runners, Boots, Loafers, Slides, RaceBoots };
	enum { NoHat, Cap, CapBack, Beanie, Bucket, Fedora, Headphones, Helmet };
	enum { Bald, Buzz, Crop, SidePart, Quiff, Curls, Afro, Bob, Long, Ponytail, Bun };
	int pick[OptionCount] = {1, 3, Crop, 1, 0, Tee, 8, Jeans, 3, Canvas, 8, NoHat, 0, 0};

	int operator[](int o) const { return pick[o]; }
	static int choices(int o) { static const int n[] = {5, 8, 11, 9, 5, 8, 12, 8, 12, 7, 12, 8, 12, 5}; return n[o]; }
	static const char* optionName(int o)
	{
		static const char* const n[] = {"Build", "Skin", "Hair", "Hair colour", "Beard", "Tops", "Top colour", "Bottoms", "Bottoms colour", "Shoes", "Shoe colour", "Hats", "Hat colour", "Glasses"};
		return n[o];
	}
	static const char* choiceName(int o, int c)
	{
		static const char* const build[] = {"Lean", "Athletic", "Heavy", "Curved", "Petite"};
		static const char* const skin[] = {"Porcelain", "Fair", "Light olive", "Honey", "Tan", "Brown", "Deep brown", "Ebony"};
		static const char* const hair[] = {"Shaved", "Buzz cut", "Crop", "Side part", "Quiff", "Curls", "Afro", "Bob", "Long", "Ponytail", "Bun"};
		static const char* const hairInk[] = {"Black", "Dark brown", "Chestnut", "Auburn", "Copper", "Blond", "Silver", "Rose", "Teal"};
		static const char* const beard[] = {"None", "Moustache", "Goatee", "Short beard", "Full beard"};
		static const char* const top[] = {"Crew tee", "Tank top", "Polo", "Camp shirt", "Hoodie", "Track top", "Varsity jacket", "Moto jacket"};
		static const char* const bottoms[] = {"Jeans", "Chinos", "Joggers", "Cargo trousers", "Shorts", "Track pants", "Skirt", "Race trousers"};
		static const char* const shoes[] = {"Canvas lows", "High tops", "Runners", "Boots", "Loafers", "Slides", "Race boots"};
		static const char* const hat[] = {"No hat", "Cap", "Cap, backwards", "Beanie", "Bucket hat", "Fedora", "Headphones", "Race helmet"};
		static const char* const glasses[] = {"None", "Round frames", "Square frames", "Aviators", "Wraparounds"};
		static const char* const dye[] = {"Red", "Ocean blue", "Forest", "Denim", "Sand", "Charcoal", "Violet", "Mustard", "White", "Black", "Sea green", "Coral"};
		switch (o)
		{
		case Build: return build[c]; case Skin: return skin[c]; case Hair: return hair[c]; case HairColour: return hairInk[c]; case Beard: return beard[c];
		case Top: return top[c]; case Bottoms: return bottoms[c]; case Shoes: return shoes[c]; case Hat: return hat[c]; case Glasses: return glasses[c];
		default: return dye[c];
		}
	}
	/** sRGB swatch as 0xRRGGBB for colour options, otherwise -1. */
	static int swatch(int o, int c)
	{
		static const int skin[] = {0xF0CDB8, 0xE3B596, 0xD2A27C, 0xBE8A62, 0xA06D48, 0x7C5034, 0x583625, 0x3B241A};
		static const int hair[] = {0x14110F, 0x2E1F16, 0x4F3220, 0x6B2A18, 0xA8501F, 0xC9A25C, 0xA9ABAD, 0xC9627F, 0x1F8C88};
		static const int dye[] = {0xB3261E, 0x1D4F9E, 0x24523A, 0x2F4566, 0xBFA57E, 0x33363B, 0x5B3488, 0xC8921B, 0xE6E4DE, 0x121315, 0x1E9C8B, 0xE8694A};
		return o == Skin ? skin[c] : o == HairColour ? hair[c] : o == TopColour || o == BottomsColour || o == ShoesColour || o == HatColour ? dye[c] : -1;
	}
	/** Colour of a part of the figure, sRGB, or -1 to keep the material's own. */
	int colour(Mat m) const
	{
		static const int lip[] = {0xC98478, 0xBE7568, 0xAE6A58, 0x9A5A48, 0x82483A, 0x643630, 0x4A2824, 0x361C1A};
		auto trim = [&](int dye) { return dye == 8 || dye == 4 || dye == 7 ? 0x25272B : 0xE6E1D6; };
		switch (m)
		{
		case Mat::Skin: return swatch(Skin, pick[Skin]);
		case Mat::Lip: return lip[pick[Skin]];
		case Mat::Hair: return swatch(HairColour, pick[HairColour]);
		case Mat::Top: return swatch(TopColour, pick[TopColour]);
		case Mat::TopTrim: return trim(pick[TopColour]);
		case Mat::Bottoms: return swatch(BottomsColour, pick[BottomsColour]);
		case Mat::Shoe: return swatch(ShoesColour, pick[ShoesColour]);
		case Mat::Sole: return pick[Shoes] == Boots || pick[Shoes] == Loafers || pick[ShoesColour] == 8 ? 0x2A2622 : 0xE9E6DF;
		case Mat::Hat: return swatch(HatColour, pick[HatColour]);
		case Mat::Thread: return pick[Bottoms] == Jeans ? 0xC98B3E : trim(pick[BottomsColour]);
		case Mat::Iris: { static const int iris[] = {0x6F93A3, 0x6E7F4A, 0x7A5630, 0x6A4526, 0x57361E, 0x4A2D18, 0x3E2614, 0x352010}; return iris[pick[Skin]]; }
		default: return -1;
		}
	}
	/** What a coloured material is made of, for hosts to shade: knit, woven, leather, shell, fleece. */
	enum { Knit, Woven, Leather, Shell, Fleece };
	int fabric(Mat m) const
	{
		static const int top[] = {Knit, Knit, Knit, Woven, Fleece, Shell, Fleece, Leather}, low[] = {Woven, Woven, Woven, Fleece, Shell, Woven, Woven, Shell}, shoe[] = {Woven, Leather, Knit, Leather, Leather, Leather, Leather}, hat[] = {Woven, Woven, Woven, Fleece, Woven, Fleece, Shell, Shell};
		if (m == Mat::Top || m == Mat::TopTrim) return m == Mat::TopTrim && pick[Top] == Varsity ? int(Leather) : top[pick[Top]];
		return m == Mat::Bottoms ? low[pick[Bottoms]] : m == Mat::Shoe ? shoe[std::min(pick[Shoes], 6)] : m == Mat::Hat ? hat[pick[Hat]] : int(Woven);
	}
	void set(int o, int c) { if (o >= 0 && o < OptionCount) { const int n = choices(o); pick[o] = ((c % n) + n) % n; } }
	/** Everyone else in the hub: varied, and always the same person for the same number. */
	static Outfit stranger(int i)
	{
		Outfit f; Rng g(uint32_t(i * 7919 + 101)); g.next01();
		for (int o = 0; o < OptionCount; ++o) f.set(o, int(g.next01() * choices(o)));
		if (f.pick[Hat] == Helmet) f.pick[Hat] = NoHat;
		if (f.pick[HairColour] > 6) f.pick[HairColour] = i % 6;
		if (f.pick[Build] > 2) f.pick[Beard] = 0;
		if (g.next01() < .6) f.pick[Glasses] = 0;
		if (f.pick[TopColour] == f.pick[BottomsColour]) f.set(BottomsColour, f.pick[TopColour] + 3);
		return f;
	}
};

/** What the player owns and wears, plus the drink they bought for the next event. */
struct Wardrobe
{
	Outfit worn;
	uint32_t owned[Outfit::OptionCount] = {};
	int boost = 0; // per cent added to the next event's payout

	/** Clothes cost money. The first of each kind, and everything about the person, is free. */
	static int price(int o, int c)
	{
		static const int top[] = {0, 120, 260, 320, 450, 600, 950, 1600}, bottoms[] = {0, 220, 280, 420, 180, 360, 240, 900};
		static const int shoes[] = {0, 380, 520, 640, 460, 90, 1100}, hat[] = {0, 120, 120, 140, 180, 520, 700, 2500}, glasses[] = {0, 160, 180, 240, 380};
		switch (o)
		{
		case Outfit::Top: return top[c]; case Outfit::Bottoms: return bottoms[c]; case Outfit::Shoes: return shoes[c];
		case Outfit::Hat: return hat[c]; case Outfit::Glasses: return glasses[c]; default: return 0;
		}
	}
	bool owns(int o, int c) const { return price(o, c) == 0 || (owned[o] >> c & 1u); }
	/** Puts something on if it is free or already owned. Colours are free to change. */
	bool wear(int o, int c)
	{
		if (o < 0 || o >= Outfit::OptionCount || c < 0 || c >= Outfit::choices(o) || !owns(o, c)) return false;
		worn.pick[o] = c; return true;
	}
	bool buy(int o, int c, int& cash)
	{
		if (o < 0 || o >= Outfit::OptionCount || c < 0 || c >= Outfit::choices(o)) return false;
		if (owns(o, c) || cash < price(o, c)) return false;
		cash -= price(o, c); owned[o] |= 1u << c; worn.pick[o] = c; return true;
	}
	/** Payout with the drink's bonus, which is used up. */
	int payout(int reward) { const int r = reward + reward * boost / 100; boost = 0; return r; }
};

struct Joint { Vec3 at; Quat turn; };

/** What a figure is doing. `t` is seconds, `phase` advances with distance walked. */
struct Motion
{
	enum Act { Stand, Talk, Wave, Dance, Sit, Drink, Shoot, Cheer, Present, Serve, ActCount };
	double phase = 0, speed = 0, t = 0; // speed in m/s
	int act = Stand;
	double power = 0; // Shoot: 0 ball at the chest .. 1 released
};

class Avatar
{
public:
	enum Part { Hips, Chest, Head, ArmL, ArmR, ForeL, ForeR, ThighL, ThighR, ShinL, ShinR, FootL, FootR, kParts };
	using Pose = std::array<Joint, kParts>;

private:
	using O = Outfit;
	struct Frame { double size, shoulder, depth, waist, hip, limb, bust; };
	static const Frame& frame(int b)
	{
		static const Frame f[] = {{1.00, .188, .100, .132, .158, .92, 0}, {1.02, .210, .114, .144, .164, 1.05, 0}, {1.00, .216, .142, .186, .188, 1.18, .006}, {.955, .176, .102, .122, .180, .94, .024}, {.915, .168, .096, .118, .162, .86, .016}};
		return f[b];
	}
	static constexpr double kHip = .93, kWaist = 1.04, kKnee = .50, kAnkle = .085, kShoulder = .375, kUpper = .285, kFore = .255, kNeck = .450;
	static double bell(double x, double w) { return std::exp(-(x / w) * (x / w)); }
	static double ease(double a, double b, double x) { const double t = saturate((x - a) / (b - a)); return t * t * (3 - 2 * t); }

	struct Ring { double z, x, rx, ry, n; }; // height, forward offset, half depth, half width, squareness
	/** Smooth interpolation through rings, w in 0..1 over the whole list. */
	static Ring along(const std::vector<Ring>& r, double w)
	{
		const double q = saturate(w) * double(r.size() - 1); const int i = std::min(int(q), int(r.size()) - 2); const double t = q - i;
		auto at = [&](int k) -> const Ring& { return r[size_t(std::max(0, std::min(k, int(r.size()) - 1)))]; };
		auto mix = [&](double Ring::*f) {
			const double a = at(i - 1).*f, b = at(i).*f, c = at(i + 1).*f, d = at(i + 2).*f;
			return b + .5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
		};
		return {mix(&Ring::z), mix(&Ring::x), std::max(0.0, mix(&Ring::rx)), std::max(0.0, mix(&Ring::ry)), mix(&Ring::n)};
	}
	static Vec3 around(const Ring& k, double a, double extra = 0)
	{
		const double c = std::cos(a), s = std::sin(a), e = 2 / k.n;
		return {k.x + (c < 0 ? -1 : 1) * std::pow(std::fabs(c), e) * (k.rx + extra), (s < 0 ? -1 : 1) * std::pow(std::fabs(s), e) * (k.ry + extra), k.z};
	}

public:
	/**
	 * Closed smooth surface: pos(u, a) with u 0..1 along it and a 0..2pi around it. Rows and
	 * columns share corners, so it shades without a seam; mat(u, a) may differ per triangle.
	 */
	static void shell(Mesh& m, int rows, int seg, const std::function<Vec3(double, double)>& pos, const std::function<Mat(double, double)>& mat)
	{
		std::vector<Vec3> v, n(size_t((rows + 1) * seg));
		for (int i = 0; i <= rows; ++i) for (int j = 0; j < seg; ++j) v.push_back(pos(double(i) / rows, 2 * kPi * j / seg));
		auto id = [&](int i, int j) { return size_t(i * seg + (j + seg) % seg); };
		double inside = 0;
		for (int i = 0; i < rows; ++i) for (int j = 0; j < seg; ++j)
		{
			const size_t a = id(i, j), b = id(i, j + 1), c = id(i + 1, j + 1), d = id(i + 1, j);
			const Vec3 q = (v[c] - v[a]).cross(v[d] - v[b]);
			inside += q.dot(v[a]); n[a] += q; n[b] += q; n[c] += q; n[d] += q;
		}
		// The enclosed volume says which way round the surface was described.
		const bool flip = inside < 0;
		for (int end : {0, rows}) // a row drawn together to a point shares one normal
		{
			Vec3 sum; double wide = 0;
			for (int j = 0; j < seg; ++j) { sum += n[id(end, j)]; wide = std::max(wide, (v[id(end, j)] - v[id(end, 0)]).len()); }
			if (wide < 1e-6) for (int j = 0; j < seg; ++j) n[id(end, j)] = sum;
		}
		std::map<std::pair<int, size_t>, int> seen;
		auto put = [&](Mat k, size_t q) {
			const auto it = seen.find({int(k), q}); if (it != seen.end()) return it->second;
			MeshPart& p = m[k]; p.n.resize(p.v.size()); const int i = p.add(v[q], v[q].y * 4, v[q].z * 4); Vec3 w = (n[q] * (flip ? -1.0 : 1.0)).norm();
			if (w.len() < .5) w = Vec3(0, 0, 1);
			p.n.push_back(w); seen[{int(k), q}] = i; return i;
		};
		for (int i = 0; i < rows; ++i) for (int j = 0; j < seg; ++j)
		{
			const Mat k = mat((i + .5) / rows, 2 * kPi * (j + .5) / seg);
			if (k == Mat::Count) continue; // left open
			const size_t a = id(i, j), b = id(i, j + 1), c = id(i + 1, j + 1), d = id(i + 1, j);
			auto tri = [&](size_t x, size_t y, size_t z) { if ((v[y] - v[x]).cross(v[z] - v[x]).len() < 1e-12) return; const int q0 = put(k, x), q1 = put(k, y), q2 = put(k, z); if (flip) m[k].tri(q0, q2, q1); else m[k].tri(q0, q1, q2); };
			tri(a, b, c); tri(a, c, d);
		}
	}
	static void shell(Mesh& m, Mat k, int rows, int seg, const std::function<Vec3(double, double)>& pos) { shell(m, rows, seg, pos, [k](double, double) { return k; }); }
	static void ball(Mesh& m, Mat k, const Vec3& c, const Vec3& r, int seg = 16)
	{
		shell(m, k, seg / 2, seg, [&](double u, double a) { const double t = u * kPi; return c + Vec3(r.x * std::sin(t) * std::cos(a), r.y * std::sin(t) * std::sin(a), r.z * std::cos(t)); });
	}
	/** Rounded cord through points. */
	static void cord(Mesh& m, Mat k, const std::vector<Vec3>& p, double r, int seg = 8)
	{
		const int n = int(p.size());
		// Carry one frame along the cord, so it does not twist or pinch at the corners.
		std::vector<Vec3> side(p.size()), dir(p.size());
		for (int q = 0; q < n; ++q)
		{
			const Vec3 d = (p[size_t(std::min(q + 1, n - 1))] - p[size_t(std::max(q - 1, 0))]).norm(); dir[size_t(q)] = d;
			const Vec3 was = q ? side[size_t(q - 1)] : (std::fabs(d.z) > .8 ? Vec3(1, 0, 0) : Vec3(0, 0, 1)).cross(d);
			Vec3 x = was - d * was.dot(d); if (x.len() < .05) x = (std::fabs(d.x) > .8 ? Vec3(0, 1, 0) : Vec3(1, 0, 0)).cross(d); side[size_t(q)] = x.norm();
		}
		shell(m, k, n + 1, seg, [&](double u, double a) {
			const int i = int(u * (n + 1) + .5), q = std::max(0, std::min(i - 1, n - 1));
			const Vec3 &d = dir[size_t(q)], &x = side[size_t(q)];
			return p[size_t(q)] + (x * std::cos(a) + d.cross(x) * std::sin(a)) * (i == 0 || i == n + 1 ? 0 : r);
		});
	}

private:
	/** Mesh density: 1 for the player, less for people who are only ever seen in passing. */
	static double& density() { static double d = 1; return d; }
	static int dense(int n) { return std::max(8, int(n * density() + .5)); }

	// ---- Cloth ------------------------------------------------------------------------
	using Fold = std::function<double(double, double)>; // metres outwards at a height and angle
	/** One pleat: a round ridge and a sharp valley. */
	static double pleat(double x) { return std::fabs(std::sin(x * .5)); }
	/** Surface of a garment, w along the rings, `off` metres clear of it. */
	static Vec3 cloth(const std::vector<Ring>& r, double w, double a, const Fold& fold, double off = 0)
	{
		const Ring k = along(r, w); return around(k, a, (fold ? fold(k.z, a) * std::min(1.0, std::min(w, 1 - w) * 14) : 0) + off);
	}
	static double wAt(const std::vector<Ring>& r, double z) { double lo = 0, hi = 1; const bool up = r.back().z > r.front().z; for (int i = 0; i < 26; ++i) { const double q = .5 * (lo + hi); ((along(r, q).z < z) == up ? lo : hi) = q; } return lo; }
	/** Raised line of sewing along a surface; `at` gives points for t 0..1. */
	static void seam(Mesh& m, Mat k, const std::function<Vec3(double)>& at, int n, double r = .0011) { std::vector<Vec3> p; n = dense(n); for (int i = 0; i <= n; ++i) p.push_back(at(double(i) / n)); cord(m, k, p, r, 5); }
	/** Row of separate stitches. */
	static void stitches(Mesh& m, Mat k, const std::function<Vec3(double)>& at, int n, double r = .0008) { if (density() < .9) return; for (int i = 0; i < n; ++i) cord(m, k, {at((i + .15) / n), at((i + .72) / n)}, r, 4); }
	/** Pocket or panel sewn on a garment: rounded rectangle in height and angle, standing `thick` proud. */
	static void patch(Mesh& m, Mat k, const std::function<Vec3(double, double, double)>& at, double z0, double z1, double a0, double a1, double thick, Mat sewn = Mat::Count)
	{
		auto spot = [=](double t, double q, double off) { const double c = std::cos(t), n = std::sin(t), e = .28; return at((z0 + z1) * .5 + (z1 - z0) * .5 * q * (n < 0 ? -1 : 1) * std::pow(std::fabs(n), e), (a0 + a1) * .5 + (a1 - a0) * .5 * q * (c < 0 ? -1 : 1) * std::pow(std::fabs(c), e), off); };
		shell(m, k, dense(14), dense(40), [&](double u, double t) { const double q = u < .7 ? u / .7 : (1 - u) / .3; return spot(t, q, u < .7 ? thick * (1 - std::pow(q, 14)) : -.004); });
		if (sewn != Mat::Count) stitches(m, sewn, [&](double t) { return spot(t * 2 * kPi, .90, thick * .8 + .0006); }, 56);
	}
	static void sleeve(Mesh& m, const std::vector<Ring>& r, int rows0, int seg, const Fold& fold, const std::function<Mat(double, double)>& mat)
	{
		const int rows = dense(rows0);
		shell(m, rows, dense(seg), [&](double u, double a) {
			const double w = saturate((u * rows - 1) / (rows - 2)); if (u < .5 / rows || u > 1 - .5 / rows) { const Ring k = along(r, w); return Vec3(k.x, 0, k.z); }
			return cloth(r, w, a, fold);
		}, [&](double u, double a) { return mat(saturate((u * rows - 1) / (rows - 2)), a); });
	}
	/** Garment or limb through rings, closed at both ends, with soft folds of depth `fold`. */
	static void sleeve(Mesh& m, const std::vector<Ring>& r, int rows, int seg, double fold, const std::function<Mat(double, double)>& mat)
	{
		if (fold == 0) { sleeve(m, r, rows, seg, Fold(), mat); return; }
		rows = dense(rows); seg = dense(seg);
		const double span = std::fabs(r.back().z - r.front().z);
		shell(m, rows, seg, [&](double u, double a) {
			const double w = saturate((u * rows - 1) / (rows - 2)); const bool end = u < .5 / rows || u > 1 - .5 / rows;
			const Ring k = along(r, w); if (end) return Vec3(k.x, 0, k.z);
			const double s = w * span, crease = fold * (std::sin(s * 95 + 1.7 * std::sin(a * 2 + s * 9) + a) * .6 + std::sin(s * 47 - 2 * a) * .4) * std::sin(w * kPi);
			return around(k, a, crease);
		}, [&](double u, double a) { return mat(saturate((u * rows - 1) / (rows - 2)), a); });
	}

	// ---- Head -------------------------------------------------------------------------
	static constexpr double kHeadUp = .135; // centre of the skull above the neck joint
	/** Skin of the head; t from the crown (0) to under the jaw (pi), a 0 at the nose. */
	static Vec3 face(double t, double a)
	{
		double x = std::sin(t) * std::cos(a), y = std::sin(t) * std::sin(a) * .0755, z = std::cos(t) * .118;
		x *= x > 0 ? .094 : .104;
		const double low = saturate((-.012 - z) / .106), up = saturate(z / .118);
		y *= 1 - .30 * low * low - .10 * low; y *= 1 + .05 * bell(z - .045, .04);
		if (x < 0) x *= 1 - .42 * low; else { x *= 1 - .06 * low; x += .010 * low * (x / .094); }
		x -= .010 * up * up * (x > 0 ? 1 : 0);
		if (x > 0)
		{
			const double f = saturate(x / .035), s = std::fabs(y);
			double d = .0055 * bell(s - .028, .020) * bell(z - .030, .010);                           // brow
			d -= .0125 * bell(s - .0315, .0150) * bell(z - .009, .0125);                                // eye sockets
			d += .0215 * bell(y, .0072 + .0045 * ease(.02, -.026, z)) * ease(.022, -.020, z) * (1 - ease(-.026, -.036, z)); // nose
			d += .0070 * bell(s - .0115, .0055) * bell(z + .0265, .0065);                               // nostrils
			d += .0045 * bell(s - .046, .016) * bell(z + .016, .016);                                   // cheekbones
			d += .0045 * bell(y, .021) * bell(z + .058, .014);                                          // mouth stands a little proud
			d -= .0030 * bell(y, .016) * bell(z + .076, .006);                                          // fold above the chin
			d += .0095 * bell(y, .020) * bell(z + .093, .014);                                          // chin
			const double smile = s - .0165 - .55 * (-.028 - z); // from the nostril to the corner of the mouth
			d -= .0022 * bell(smile, .0038) * ease(-.060, -.050, z) * ease(-.022, -.031, z);
			d -= .0016 * bell(y, .0030) * bell(z + .0445, .0055);                                      // groove above the lip
			d -= .0014 * bell(s - .030, .015) * bell(z + .0095, .0032);                                 // under the eye
			d -= .0040 * bell(s - .046, .013) * bell(z + .044, .015);                                   // hollow of the cheek
			d -= .0022 * bell(s - .029, .004) * bell(z + .0565, .005);                                  // corners of the mouth
			d -= .0025 * bell(s - .056, .010) * bell(z - .034, .016);                                   // temples
			x += d * f;
		}
		return {x, y, z + kHeadUp};
	}
	/** Point on the front of the face at a given width and height. */
	static Vec3 onFace(double y, double z)
	{
		Vec3 best; double miss = 1e9; const double z0 = z + kHeadUp;
		for (double st = .2, t0 = kPi / 2, a0 = 0; st > 1e-4; st *= .5)
		{
			double bt = t0, ba = a0;
			for (int i = -4; i <= 4; ++i) for (int j = -4; j <= 4; ++j)
			{
				const Vec3 p = face(clampd(t0 + i * st, .05, kPi - .05), clampd(a0 + j * st, -1.4, 1.4)); const double e = std::fabs(p.y - y) + std::fabs(p.z - z0);
				if (e < miss) { miss = e; best = p; bt = clampd(t0 + i * st, .05, kPi - .05); ba = clampd(a0 + j * st, -1.4, 1.4); }
			}
			t0 = bt; a0 = ba;
		}
		return best;
	}
	static double nose(double w) { return w - .72 * std::sin(w); } // columns gather where the features are
	/** Hair as it lies: locks run front to back over the top and down the sides. */
	static double locks(const Vec3& p, double comb, double z)
	{
		const double side = ease(.040, .062, std::fabs(p.y)), fine = pleat(p.y * 560 + 2 * std::sin(p.x * 60)), top = pleat(p.y * 210 + comb * p.x * 90 + 1.4 * std::sin(p.x * 34)) * .65 + fine * .35;
		return lerpd(top, pleat(p.x * 230 + z * 55 + 1.5 * std::sin(z * 45)) * .65 + pleat(p.x * 610 + 2 * std::sin(z * 70)) * .35, side);
	}
	/** A layer over the skull: `thick` in metres, below zero where there is none. */
	static void layer(Mesh& m, Mat k, int rows, int seg, const std::function<double(double, double)>& thick)
	{
		shell(m, k, rows, seg, [&](double u, double w) {
			const double t = u * kPi, a = w > kPi ? w - 2 * kPi : w; const Vec3 p = face(t, a), c(0, 0, kHeadUp);
			return p + (p - c).norm() * thick(t, a);
		});
	}
	static void hair(Mesh& m, const Outfit& f)
	{
		const int s = f[O::Hair], hat = f[O::Hat]; if (s == O::Bald) return;
		const bool covered = hat != O::NoHat && hat != O::Headphones, hangs = s == O::Bob || s == O::Long;
		layer(m, Mat::Hair, dense(84), dense(132), [&](double t, double a) {
			const double b = std::fabs(a);
			// Hairline: high over the forehead, down in front of the ear, low at the nape.
			double line = lerpd(.86, 1.02, ease(.25, .75, b)); line = lerpd(line, 1.62, ease(.95, 1.28, b)); line = lerpd(line, 1.42, ease(1.42, 1.58, b) * (1 - ease(1.75, 1.95, b))); line = lerpd(line, 2.15, ease(1.85, 2.5, b));
			if (hangs) line = lerpd(line, 2.35, ease(1.10, 1.30, b));
			const double in = ease(0, s == O::Buzz ? .10 : .20, line - t - (s == O::Buzz ? 0 : .030 * pleat(b * 62) * (b < 2.2 ? 1 : 0))), top = ease(1.35, .35, t); const Vec3 at = face(t, a); const double ridge = locks(at, s == O::SidePart ? 1.6 : s == O::Bob || s == O::Long ? 2.4 : .25, at.z - kHeadUp) * 2 - 1;
			const double lump = std::sin(a * 11 + 3 * std::sin(t * 7)) * std::sin(t * 13 + 2 * std::sin(a * 5));
			double h = .010;
			switch (s)
			{
			case O::Buzz: h = .0025; break;
			case O::Crop: h = .009 + .013 * top + .0034 * ridge; break;
			case O::SidePart: h = .008 + .024 * top * (.65 + .35 * std::sin(a - .3)) - .012 * bell(a * std::sin(t) + .45, .05) * top + .0030 * ridge; break;
			case O::Quiff: h = .006 + .016 * top + .034 * bell(a, .9) * ease(.10, .55, t) + .0042 * ridge; break;
			case O::Curls: h = .024 + .010 * top + .009 * lump + .006 * std::sin(a * 24 + 4 * std::sin(t * 9)) * std::sin(t * 27 + 2 * std::sin(a * 9)); break;
			case O::Afro: h = .062 + .010 * top + .0045 * std::sin(a * 23 + t * 31) * std::sin(t * 29); break;
			case O::Bob: h = .012 + .010 * top + .016 * ease(1.0, 2.0, t) + .0030 * ridge; break;
			case O::Long: h = .012 + .008 * top + .012 * ease(1.0, 2.0, t) + .0030 * ridge; break;
			default: h = .008 + .0022 * ridge; break; // tied back
			}
			if (covered && t < 1.45) h = std::min(h, .006);
			if (hat == O::Headphones && b > 1.2 && b < 1.9) h = std::min(h, .012);
			return lerpd(-.006, h, in);
		});
		if (hangs)
		{
			const double end = s == O::Long ? -.22 : -.045;
			for (int k = -1; k <= 1; k += 2) shell(m, Mat::Hair, 14, 20, [&](double u, double a) { // locks in front of the shoulders
				const double w = std::sin(std::min(1.0, u * 1.6 + .06) * kPi * .5) * (u > .97 ? .1 : 1), z = lerpd(kHeadUp + .02, kHeadUp - .075 + end * .55, u);
				return Vec3(-.004 + .030 * w * std::cos(a) - .02 * u, k * (.080 + .010 * std::sin(u * 3)) + .013 * w * std::sin(a), z);
			});
			shell(m, Mat::Hair, dense(26), dense(84), [&](double u, double a) {
				const double w = u < .02 || u > .98 ? .05 : 1, z = lerpd(kHeadUp + .02, kHeadUp - .075 + end, u);
				return Vec3(-.070 - .030 * std::sin(u * 2.6) + (.034 - .012 * u) * w * std::cos(a), (.078 - .010 * u) * w * std::sin(a) * (1 + .10 * pleat(a * 16 + 3 * u)), z);
			});
		}
		if (s == O::Ponytail) shell(m, Mat::Hair, dense(26), dense(44), [&](double u, double a) {
			const double r = .008 + .026 * std::sin(std::pow(u, .7) * kPi) * (1 - .3 * u) * (.88 + .16 * pleat(a * 9 + 5 * u)); const Vec3 c(-.108 - .055 * std::sin(u * 2.4), 0, kHeadUp + .045 - .26 * u * u);
			return c + Vec3(std::cos(a) * r, std::sin(a) * r * 1.05, std::cos(a) * r * .5);
		});
		if (s == O::Bun && !covered) shell(m, Mat::Hair, dense(28), dense(48), [&](double u, double a) {
			const double t = u * kPi, r = .034 + .0045 * pleat(a * 5 + t * 14) + .0012 * std::sin(a * 6 + t * 5); return Vec3(-.088, 0, kHeadUp + .098) + Vec3(std::sin(t) * std::cos(a), std::sin(t) * std::sin(a), std::cos(t) * .85) * r;
		});
	}
	static void beard(Mesh& m, int s)
	{
		if (s == 0) return;
		layer(m, Mat::Hair, dense(110), dense(132), [&](double t, double a) {
			const Vec3 p = face(t, a); const double z = p.z - kHeadUp, y = std::fabs(p.y), lips = bell(y, .021) * bell(z + .0575, .0085);
			const double lash = ease(.034, .024, y) * ease(-.033, -.037, z) * ease(-.052, -.046, z);
			const double chin = ease(.030, .020, y) * ease(-.064, -.074, z), jaw = ease(-.030 - .3 * std::max(0.0, .055 - y), -.046 - .3 * std::max(0.0, .055 - y), z) * ease(1.62, 1.45, std::fabs(a));
			double in = s == 1 ? lash : s == 2 ? std::max(lash, chin) : std::max(jaw, lash);
			if (p.x < .0) in = 0;
			in *= 1 - saturate(lips * 1.8);
			const double h = s == 1 ? .0055 : s == 2 ? .008 : s == 3 ? .0045 : .010 + .016 * ease(-.06, -.11, z);
			return lerpd(-.004, h + (s >= 3 ? .0022 : .0012) * (pleat(p.y * 620 + 40 * z) * .5 + pleat(p.y * 1130 - 90 * z) * .5 - .5), in);
		});
	}
	static void hat(Mesh& m, const Outfit& f)
	{
		const Vec3 c(0, 0, kHeadUp); const Mat H = Mat::Hat;
		auto dome = [&](Mat k, double low, double rx, double ry, double rz, const std::function<double(double, double)>& extra) { // open cap, turned in at the edge
			shell(m, k, dense(34), dense(H == Mat::Hat && f[O::Hat] == O::Beanie ? 160 : 72), [&](double u, double a) {
				const bool lip = u > .97; const double t = std::min(1.0, u / .96) * std::acos(low / rz), e = (lip ? -.012 : 0) + extra(t, a);
				return c + Vec3(-.006 + std::sin(t) * std::cos(a) * (rx + e), std::sin(t) * std::sin(a) * (ry + e), std::cos(t) * (rz + e));
			});
		};
		switch (f[O::Hat])
		{
		case O::Cap: case O::CapBack:
		{
			const double q = f[O::Hat] == O::Cap ? 1 : -1;
			dome(H, .040, .113, .090, .136, [](double t, double a) { return -.0014 * bell(std::sin(a * 3), .10) * ease(0, .3, t); });
			shell(m, H, 14, 40, [&](double u, double a) { // peak
				const double r = std::sin(u * kPi), s = std::sin(a), x = std::cos(a); const double w = .076 * r * s, l = x > 0 ? .098 * r * x : .02 * r * x;
				return c + Vec3(q * (.088 + l) - .006, w, .046 + .0035 * std::cos(u * kPi) - 3.2 * w * w - .10 * std::max(0.0, l));
			});
			ball(m, H, c + Vec3(-.006, 0, .137), {.008, .008, .005}, 10);
			for (int k = 0; k < 6; ++k) { const double a = kPi * k / 3; auto at = [&](double off) { return [=](double t) { const double u = lerpd(.12, 1.22, t); return c + Vec3(-.006 + std::sin(u) * std::cos(a + off) * .1135, std::sin(u) * std::sin(a + off) * .0905, std::cos(u) * .1365); }; }; for (double off : {-.045, .045}) stitches(m, Mat::TopTrim, at(off), 26, .0006); const double u = .52, b = a + kPi / 6; ball(m, Mat::Interior, c + Vec3(-.006 + std::sin(u) * std::cos(b) * .1132, std::sin(u) * std::sin(b) * .0902, std::cos(u) * .1362), {.0024, .0024, .0014}, 8); }
			for (int k = 1; k <= 4; ++k) stitches(m, Mat::TopTrim, [&](double t) { const double a = lerpd(-1.25, 1.25, t), e = 1 - .15 * k, w = .076 * e * std::sin(a), l = .098 * e * std::cos(a); return c + Vec3(q * (.088 + l) - .006, w, .0502 - 3.2 * w * w - .10 * l); }, 34, .0005);
			patch(m, Mat::TopTrim, [&](double z, double a, double off) { const double t = std::acos(clampd(z / .136, -1, 1)); return c + Vec3(-.006 + q * std::sin(t) * std::cos(a) * (.113 + off), std::sin(t) * std::sin(a) * (.090 + off), std::cos(t) * (.136 + off)); }, .066, .100, -.26, .26, .0024, Mat::Hat);
			break;
		}
		case O::Beanie:
			dome(H, .022, .112, .091, .150, [](double t, double a) { return .0030 * pleat(a * 40) * ease(.05, .5, t) - .0012 + .003 * pleat(t * 14 + std::sin(a * 2)) * ease(1.2, .5, t); });
			shell(m, H, dense(12), dense(160), [&](double u, double a) { const double b = u * 2 * kPi, r = .0085, z = .036 + .021 * std::sin(b); return c + Vec3(-.006 + std::cos(a) * (.112 + r * std::cos(b) + .0030 * (pleat(a * 40) - .5)), std::sin(a) * (.091 + r * std::cos(b) + .0030 * (pleat(a * 40) - .5)), z); });
			break;
		case O::Bucket:
			dome(H, .050, .114, .093, .134, [](double t, double) { return .010 * ease(.5, 1.0, t); });
			shell(m, H, 12, 48, [&](double u, double a) { const double b = u * 2 * kPi, o = .5 - .5 * std::cos(b), k = std::sin(b) * .002; return c + Vec3(-.006 + std::cos(a) * (.114 + .052 * o), std::sin(a) * (.094 + .052 * o), .054 - .038 * o + k); });
			for (int k = 1; k <= 5; ++k) stitches(m, Mat::Hat, [&](double t) { const double a = t * 2 * kPi, o = k / 5.6; return c + Vec3(-.006 + std::cos(a) * (.114 + .052 * o), std::sin(a) * (.094 + .052 * o), .0565 - .038 * o + .0012); }, 70, .0007);
			break;
		case O::Fedora:
			dome(H, .044, .114, .092, .168, [](double t, double a) { return -.030 * bell(std::sin(a) * std::sin(t), .28) * ease(.75, .1, t) - .010 * bell(std::fabs(a > kPi ? a - 2 * kPi : a) - .55, .35) * bell(t - .75, .35); });
			shell(m, H, 12, 56, [&](double u, double a) { const double b = u * 2 * kPi, o = .5 - .5 * std::cos(b), s = std::sin(a); return c + Vec3(-.006 + std::cos(a) * (.108 + .058 * o), s * (.088 + .056 * o), .046 + .014 * o * s * s - .010 * o * std::max(0.0, std::cos(a)) + .0018 * std::sin(b)); });
			shell(m, Mat::Interior, 8, 48, [&](double u, double a) { const double b = u * 2 * kPi; return c + Vec3(-.006 + std::cos(a) * (.1135 + .003 * std::cos(b)), std::sin(a) * (.0915 + .003 * std::cos(b)), .062 + .012 * std::sin(b)); });
			break;
		case O::Headphones:
		{
			std::vector<Vec3> band; for (int i = 0; i <= 20; ++i) { const double a = kPi * i / 20; band.push_back(c + Vec3(-.008, std::cos(a) * .099, .006 + std::sin(a) * .138)); }
			cord(m, H, band, .0085, 10);
			for (int k = -1; k <= 1; k += 2)
			{
				shell(m, 12, 28, [&](double u, double a) { const double t = u * kPi, r = std::pow(std::sin(t), .35) * .038; return c + Vec3(-.008 + std::cos(a) * r, k * (.094 - .017 * std::cos(t)), -.002 + std::sin(a) * r * 1.1); }, [](double u, double) { return u > .5 ? Mat::Hat : Mat::Interior; });
			}
			break;
		}
		case O::Helmet:
			shell(m, 48, 64, [&](double u, double w) {
				const double t = u * .80 * kPi, a = w; const bool lip = u > .985; const double r = lip ? .80 : 1;
				return c + Vec3(.006 + std::sin(t) * std::cos(a) * .148 * r + .018 * bell(a > kPi ? a - 2 * kPi : a, .7) * ease(1.7, 2.3, t), std::sin(t) * std::sin(a) * .122 * r, .004 + std::cos(t) * .150);
			}, [](double u, double w) {
				const double t = u * .80 * kPi, a = std::fabs(w > kPi ? w - 2 * kPi : w);
				if (t > 1.16 && t < 1.82 && a < 1.22) return Mat::Window;
				if (t > 1.10 && t < 1.88 && a < 1.30) return Mat::Interior;
				return a < .13 || a > kPi - .13 ? Mat::TopTrim : Mat::Hat;
			});
			break;
		default: break;
		}
	}
	static void glasses(Mesh& m, int s)
	{
		if (s == 0) return;
		const double z = .006, x = onFace(.032, .030).x + .008; const Mat rim = s == 3 ? Mat::Rim : Mat::Interior;
		for (int k = -1; k <= 1; k += 2)
		{
			const double w = s == 1 ? .021 : s == 4 ? .031 : .025, h = s == 1 ? .020 : s == 2 ? .017 : s == 3 ? .022 : .016, sq = s == 2 || s == 4 ? 4.0 : s == 3 ? 2.6 : 2.0;
			auto edge = [&](double a, double r) {
				const double c = std::cos(a), q = std::sin(a), y = (c < 0 ? -1 : 1) * std::pow(std::fabs(c), 2 / sq) * w * r, v = (q < 0 ? -1 : 1) * std::pow(std::fabs(q), 2 / sq) * h * r;
				const double wide = std::fabs(y + .032 * k); return Vec3(x - (s == 4 ? 9.0 : 4.5) * wide * wide * (wide > .02 ? 1 : .6), .0325 * k + y, kHeadUp + z + v - (s == 3 ? .06 * k * y : 0) - (s == 3 && q < 0 ? .002 : 0));
			};
			std::vector<Vec3> ring; for (int i = 0; i <= 32; ++i) ring.push_back(edge(2 * kPi * i / 32, 1));
			cord(m, rim, ring, s == 3 || s == 1 ? .0011 : .0021, 6);
			shell(m, s >= 3 ? Mat::Window : Mat::Glass, 4, 32, [&](double u, double a) { return edge(a, u < .5 ? u * 2 : 2 - u * 2) + Vec3(u > .5 ? -.0012 : 0, 0, 0); });
			const Vec3 hinge = edge(k > 0 ? 0 : kPi, 1) + Vec3(0, 0, .006); cord(m, rim, {hinge, Vec3(.045, k * .0790, hinge.z), Vec3(-.004, k * .0800, hinge.z), Vec3(-.024, k * .0780, hinge.z - .018)}, .0018, 6);
		}
		cord(m, rim, {{x - .001, -.0095, kHeadUp + z + .006}, {x + .003, 0, kHeadUp + z + .009}, {x - .001, .0095, kHeadUp + z + .006}}, .0014, 6);
	}
	static Mesh head(const Outfit& f, const FaceScan* scan)
	{
		Mesh m; const int hatKind = f[O::Hat];
		if (hatKind == O::Helmet) { hat(m, f); m.finish(); return m; }
		shell(m, Mat::Skin, dense(128), dense(112), [](double u, double w) { return face(u * kPi, nose(w)); });
		for (int k = -1; k <= 1; k += 2)
		{
			// Eye: ball, iris and pupil on it, and lids a shade larger.
			const Vec3 e(onFace(.0315 * k, .009).x - .0058, .0315 * k, kHeadUp + .009); const double r = .0122;
			ball(m, Mat::Eye, e, {r, r, r}, 24);
			auto disc = [&](Mat q, double half, double rad) { shell(m, q, 4, 20, [&](double u, double a) { const double t = u < .8 ? u / .8 * half : half; const double s = u < .8 ? rad : rad * .97; return e + Vec3(std::cos(t), std::sin(t) * std::cos(a) - .05 * k * 0, std::sin(t) * std::sin(a)) * s; }); };
			disc(Mat::Interior, .53, r + .0001); disc(Mat::Iris, .47, r + .0003); disc(Mat::Interior, .21, r + .0005);
			ball(m, Mat::Lip, e + Vec3(r * .70, -.0088 * k, -.0012), {.0018, .0022, .0018}, 8); // inner corner
			{ std::vector<Vec3> crease; for (int i = 0; i <= 12; ++i) { const double w = lerpd(-1.05, 1.15, i / 12.0) * k, up = .74 - .16 * w * w; crease.push_back(e + Vec3(std::cos(up) * std::cos(w), std::cos(up) * std::sin(w), std::sin(up)) * (r + .0016)); } cord(m, Mat::Skin, crease, .0011, 6); }
			for (int up = -1; up <= 1; up += 2) shell(m, Mat::Skin, 10, 24, [&](double u, double a) {
				const double open = up > 0 ? .24 : .30, t = u < .9 ? lerpd(0, kPi * .5 - open, u / .9) : kPi * .5 - open, s = u < .9 ? r + .0013 : r * .96;
				return e + Vec3(std::sin(t) * std::cos(a), std::sin(t) * std::sin(a), up * std::cos(t)) * s;
			});
			std::vector<Vec3> lash; for (int i = 0; i <= 10; ++i) { const double a = lerpd(-1.15, 1.15, i / 10.0); lash.push_back(e + Vec3(std::cos(.24) * std::cos(a), std::cos(.24) * std::sin(a), std::sin(.24)) * (r + .0014)); }
			cord(m, Mat::Interior, lash, .0007, 5);
			// Eyebrow (a scanned face brings its own): a thin bed of hair, then single hairs sweeping up and out along the brow bone.
			auto brow = [](double u) { return .0268 + .0055 * std::sin(u * 2.5) - .004 * u; };
			if (!scan) shell(m, Mat::Hair, 16, 10, [&](double u, double a) { const double y = lerpd(.013, .049, u), q = std::sin(saturate(u * .94 + .03) * kPi) * (1.15 - .5 * u); const Vec3 p = onFace(y * k, brow(u)); return p + Vec3(.0014 * q * std::cos(a), 0, .0026 * q * std::sin(a)); });
			for (int i = 0, n = density() < .9 || scan ? 0 : 56; i < n; ++i)
			{
				const double u = (i + .5) / n, y = lerpd(.0115, .047, u), low = brow(u) - .0026 + .0017 * (i * 7 % 4), up = lerpd(.0042, .0004, u), out = lerpd(.0030, .0066, u);
				const Vec3 a = onFace(y * k, low), b = onFace((y + out * .6) * k, low + up * .7), c = onFace((y + out) * k, low + up); cord(m, Mat::Hair, {a + Vec3(.0006, 0, 0), b + Vec3(.0020, 0, 0), c + Vec3(.0014, 0, 0)}, .00034, 4);
			}
			// Ear: rim, bowl and lobe.
			shell(m, Mat::Skin, dense(30), dense(44), [&](double u, double a) { const double t = u * kPi, q = std::sin(t), z = std::sin(a) * q, x = std::cos(a) * q; const double bowl = (.0075 * bell(q - .30, .22) - .0022 * bell(q - .66, .07) * ease(-.6, .1, z) + .0020 * bell(q - .82, .06) * ease(-.5, .2, z)) * (std::cos(t) > 0 ? 1 : 0);
				return Vec3(-.012 + .0175 * x + .004 * z - .006 * std::cos(t), k * (.0755 + .0085 * std::cos(t) - bowl), kHeadUp - .002 + .031 * z * (z < 0 ? .92 : 1)); });
		}
		// Lips: two soft rolls meeting in a line.
		for (int up = 0; up < 2; ++up) shell(m, Mat::Lip, dense(34), dense(18), [&](double u, double a) {
			const double y = lerpd(-.0235, .0235, u), q = std::pow(std::sin(saturate(u * .98 + .01) * kPi), .75), bow = up ? -.0016 * bell(y, .005) : 0, h = (up ? .0040 : .0050) * q; const Vec3 p = onFace(y, -.0565);
			return Vec3(p.x + .0002 + .0032 * q * std::cos(a), y, kHeadUp - .0565 - .0012 * (1 - q) * 0 + (up ? h * .92 + bow * q : -h * .92) + h * std::sin(a));
		});
		hair(m, f); beard(m, f[O::Beard]); hat(m, f); glasses(m, f[O::Glasses]);
		m.finish(); if (scan) scan->apply(m, kHeadUp);
		return m;
	}

	// ---- Body and clothes ---------------------------------------------------------------
	static double easeOf(int top) { static const double e[] = {.010, .006, .009, .016, .024, .015, .021, .017}; return e[top]; }
	static Mesh chest(const Outfit& f)
	{
		Mesh m; const Frame& b = frame(f[O::Build]); const int top = f[O::Top]; const double e = easeOf(top), sh = b.shoulder, d = b.depth;
		const bool shut = top == O::Hoodie || top == O::TrackTop || top == O::Varsity || top == O::Moto, tucked = top == O::Polo;
		const double hem = tucked ? -.02 : top == O::Moto ? -.055 : -.105;
		const std::vector<Ring> r = {
			{hem, -.004, d * (hem < -.06 ? 1.10 : .97) + e + (tucked ? -.004 : .016), lerpd(b.waist, b.hip, hem < -.06 ? 1.05 : .5) + e + (tucked ? -.003 : .014), 2.4}, {hem * .45, 0, d * 1.02 + e + (tucked ? 0 : .010), (tucked ? b.waist * 1.05 : std::max(b.waist * 1.05, lerpd(b.waist, b.hip, .72))) + e + (tucked ? 0 : .012), 2.4}, {.09, .002, d * .95 + e, lerpd(b.waist, sh, .22) + e, 2.4},
			{.20, .006, d * 1.02 + e, sh * .845 + e * .8, 2.5}, {.29, .002, d * 1.0 + e, sh * .90 + e * .6, 2.6}, {.36, -.006, d * .86 + e, sh * .92 + e * .5, 2.4}, {.398, -.010, d * .70 + e * .7, sh * .84 + e * .4, 2.2}, {.432, -.008, .064 + e * .4, .098 + e * .3, 2.1}, {.450, -.004, .057 + e * .3, .063 + e * .2, 2.0}};
		// How this cloth hangs: bunched at the waist, dragged from the armpits, falling from the chest and shoulder blades.
		static const double soft[] = {1.0, .75, .75, 1.15, 1.35, .95, 1.0, .75}; const double deep = soft[top] * .0125; const bool plain = top == O::Tee || top == O::Tank || top == O::Hoodie;
		const Fold fold = [=](double z, double a) {
			const double sn = std::sin(a), cs = std::cos(a), y = std::fabs(sn);
			const double bunch = bell(z - .035, .075) * pleat(z * 82 + 6.5 * std::fabs(std::sin(a + .25)) + 1.5 * std::sin(3 * a + 1.1)) * (.45 + .55 * std::sin(a * 1.5 + 1) * std::sin(a * 1.5 + 1));
			const double dy = (1 - y) * .16, dz = .315 - z, far = std::hypot(dy, dz), drag = ease(.015, .05, far) * bell(far, .15) * pleat(std::atan2(dz, dy + .004) * 11 + .8 * std::sin(z * 40)) * (dz > -.03 ? 1 : .3);
			const double hang = ease(.27, .12, z) * ease(-.09, .10, z) * pleat(a * 6 + 9 * z * (sn < 0 ? -1 : 1) * y + 1.2 * std::sin(a * 3)) * .55;
			const double hems = ease(hem + .07, hem, z) * pleat(a * 13 + std::sin(a * 3)) * .5;
			const double flat = plain ? 1 : 1 - .85 * bell(sn, .16) * (cs > 0 ? 1 : 0);
			return deep * (bunch + drag * .95 + hang + hems) * flat;
		};
		auto skinOf = [&](double w, double a, double off) {
			Vec3 p = cloth(r, w, a, fold, off);
			if (p.x > 0) p.x += b.bust * (bell(std::fabs(p.y) - .062, .045) * bell(p.z - .215, .055)) + .004 * bell(std::fabs(p.y) - .06, .05) * bell(p.z - .27, .05);
			else p.x += .0012 * bell(p.y, .045) * bell(p.z - .18, .13); // cloth spans the hollow of the spine
			return p;
		};
		auto on = [&](double z, double a, double off) { return skinOf(wAt(r, z), a, off); };
		auto angle = [&](double z, double y) { const Ring q = along(r, wAt(r, z)); return std::asin(clampd((y < 0 ? -1 : 1) * std::pow(std::min(1.0, std::fabs(y) / q.ry), q.n * .5), -1, 1)); }; // where on the front a width falls
		const int fine = top == O::Tank || top == O::CampShirt ? 2 : 1, rows = dense(72 * fine), seg = dense(84 * fine); // an open neckline needs a crisp edge
		shell(m, rows, seg, [&](double u, double a) {
			const double w = saturate((u * rows - 1) / (rows - 2)); if (u < .5 / rows || u > 1 - .5 / rows) { const Ring k = along(r, w); return Vec3(k.x, 0, k.z); }
			return skinOf(w, a, 0);
		}, [&](double u, double a) {
			const double w = saturate((u * rows - 1) / (rows - 2)), side = std::fabs(std::sin(a)); const Ring k = along(r, w); const double y = std::fabs(around(k, a).y);
			if (top == O::Tank && k.z > .30 && (y > .088 + .055 * std::pow(saturate((.36 - k.z) / .06), 2) || k.z > .405 - (std::cos(a) > 0 ? .085 * (1 - std::pow(y / .088, 2)) : .012))) return Mat::Skin;
			if (top == O::CampShirt && std::cos(a) > 0 && k.z > .36 && y < (k.z - .355) * .55) return Mat::Skin;
			if (top == O::Moto && k.z > .33 && side > .55) return Mat::TopTrim;
			return Mat::Top;
		});
		// Sewing: side seams, a double-stitched hem, bindings and pockets.
		const Mat sewn = top == O::Varsity || top == O::Moto || top == O::TrackTop ? Mat::TopTrim : Mat::Top;
		for (int k = -1; k <= 1; k += 2) seam(m, Mat::Top, [&](double t) { return on(lerpd(hem + .012, .27, t), k * 1.60, .0004); }, 40, .0012);
		if (!tucked && !shut) for (double up : {.016, .021}) stitches(m, Mat::Top, [&](double t) { return on(hem + up, t * 2 * kPi, .0004); }, 110, .0007);
		if (!tucked) seam(m, Mat::Top, [&](double t) { return on(hem + .003, t * 2 * kPi, .0008); }, 120, .0022);
		if (top == O::Tank)
		{
			seam(m, Mat::Top, [&](double t) { const double y = lerpd(-.088, .088, t), z = .405 - .085 * (1 - std::pow(y / .088, 2)); return on(z, angle(z, y), .0006); }, 48, .0034);
			for (int k = -1; k <= 1; k += 2) for (int back = 0; back < 2; ++back) seam(m, Mat::Top, [&](double t) { const double z = lerpd(.414, .300, t), y = k * (.088 + .055 * std::pow(saturate((.36 - z) / .06), 2)); const double a = angle(z, y); return on(z, back ? kPi - a : a, .0006); }, 36, .0032);
			seam(m, Mat::Top, [&](double t) { const double y = lerpd(-.088, .088, t); return on(.393, kPi - angle(.393, y), .0006); }, 24, .0032);
		}
		if (top == O::CampShirt || top == O::Moto) { const double a = angle(.25, .072); patch(m, Mat::Top, on, .185, .275, a - .30, a + .30, .0028, sewn); }
		if (top == O::CampShirt || top == O::Polo || top == O::Varsity) seam(m, Mat::Top, [&](double t) { return on(.335 - .01 * std::sin(t * kPi), lerpd(kPi - 1.35, kPi + 1.35, t), .0005); }, 40, .0012);
		if (top == O::Tee) { patch(m, Mat::TopTrim, on, .262, .284, angle(.27, .070) - .10, angle(.27, .070) + .10, .0009); }
		if (top == O::TrackTop || top == O::Varsity) for (int k = -1; k <= 1; k += 2) { seam(m, sewn, [&](double t) { return on(lerpd(-.035, .075, t), k * lerpd(.98, .66, t), .0012); }, 24, .0024); stitches(m, Mat::Top, [&](double t) { return on(lerpd(-.038, .078, t), k * (lerpd(.98, .66, t) + .075), .0004); }, 24); }
		if (top == O::Varsity) patch(m, Mat::TopTrim, on, .225, .295, angle(.26, .070) - .24, angle(.26, .070) + .24, .0030, Mat::Rim);
		if (top == O::TrackTop) for (int k = -1; k <= 1; k += 2) seam(m, Mat::TopTrim, [&](double t) { return on(lerpd(.24, .40, t), k * lerpd(1.45, .42, t), .0012); }, 40, .0034);
		if (top == O::Moto) for (int k = -1; k <= 1; k += 2) { seam(m, Mat::Rim, [&](double t) { return on(lerpd(-.02, .085, t), k * lerpd(1.05, .70, t), .0010); }, 30, .0018); seam(m, Mat::Top, [&](double t) { return on(lerpd(hem + .01, .33, t), k * lerpd(.62, .85, t), .0004); }, 40, .0013); }
		// Neck, running up inside the jaw.
		sleeve(m, {{.40, -.012, .054, .058, 2}, {.45, -.008, .050, .053, 2}, {.50, .000, .048, .050, 2}, {.56, .004, .046, .048, 2}}, 12, 28, 0, [](double, double) { return Mat::Skin; });
		auto front = [&](double z) { double lo = 0, hi = 1; for (int i = 0; i < 30; ++i) { const double q = .5 * (lo + hi); (along(r, q).z < z ? lo : hi) = q; } return along(r, lo); };
auto line = [&](Mat k, double y, double z0, double z1, double w) { std::vector<Vec3> p; for (int i = 0; i <= 28; ++i) { const double z = lerpd(z0, z1, i / 28.0); p.push_back(on(z, angle(z, y), .0006)); } cord(m, k, p, w, 6); return p; };
		auto collar = [&](Mat k, double z, double r0, double tall, double flare) { const double rib = top == O::Tee || top == O::Varsity ? .0009 : 0; shell(m, k, dense(12), dense(rib > 0 ? 180 : 56), [&](double u, double a) { const double q = u * 2 * kPi, o = .5 - .5 * std::cos(q), x = r0 + flare * o + .0035 * std::sin(q) + rib * pleat(a * 60); return Vec3(-.006 + std::cos(a) * x, std::sin(a) * (x + .003), z + tall * o - .030 * std::max(0.0, std::cos(a))); }); };
		if (top == O::Tee || top == O::Polo || top == O::Tank) { if (top != O::Tank) collar(top == O::Polo ? Mat::TopTrim : Mat::Top, .447, .058, top == O::Polo ? .026 : .008, top == O::Polo ? .012 : .001); }
		if (top == O::Polo) { line(Mat::TopTrim, 0, .30, .425, .004); for (double z : {.33, .37, .41}) { const Ring q = front(z); ball(m, Mat::Sole, {q.x + q.rx + .006, 0, z}, {.002, .005, .005}, 8); } }
		if (top == O::CampShirt)
		{
			line(Mat::Top, 0, hem + .01, .355, .0035); for (int i = 0; i < 6; ++i) { const double z = -.06 + .078 * i; const Ring q = front(z); ball(m, Mat::Sole, {q.x + q.rx + .0045 + (z > .15 && z < .28 ? b.bust * .25 : 0), 0, z}, {.0018, .005, .005}, 8); }
			for (int k = -1; k <= 1; k += 2) shell(m, Mat::TopTrim, 10, 14, [&](double u, double a) { const double w = std::sin(saturate(u + .03) * kPi) * .021, z = lerpd(.352, .452, u), y = k * lerpd(.034, .064, u); const Ring q = front(std::min(z, .44)); const double x = q.x + q.rx * std::sqrt(std::max(0.0, 1 - y * y / (q.ry * q.ry))); return Vec3(x + .005 + .003 * std::cos(a), y + w * std::sin(a), z + w * .3 * std::sin(a)); });
		}
		if (shut) // zip or snaps, ribbed hem, standing collar or hood
		{
			if (top != O::Hoodie) line(top == O::Varsity ? Mat::TopTrim : Mat::Rim, top == O::Moto ? .035 : 0, hem + .01, top == O::Moto ? .40 : .43, top == O::Varsity ? .003 : .0028);
			if (top == O::Varsity) for (int i = 0; i < 6; ++i) { const double z = -.05 + .085 * i; const Ring q = front(z); ball(m, Mat::Rim, {q.x + q.rx + .004 + (z > .15 && z < .28 ? b.bust * .2 : 0), 0, z}, {.003, .0065, .0065}, 10); }
			const Ring h = along(r, .02); const Mat hemMat = top == O::Varsity ? Mat::TopTrim : Mat::Top;
			if (top != O::Moto) shell(m, hemMat, dense(12), dense(190), [&](double u, double a) { const double q = u * 2 * kPi; Ring g = h; g.z = hem + .018 + .022 * std::sin(q); return around(g, a, .001 + .005 * std::cos(q) + .0021 * pleat(a * 64)); });
			if (top == O::Varsity || top == O::TrackTop || top == O::Moto) collar(top == O::Varsity ? Mat::TopTrim : Mat::Top, .440, .062, top == O::Varsity ? .020 : .040, .004);
			if (top == O::Hoodie)
			{
				shell(m, Mat::Top, dense(34), dense(64), [&](double u, double a) { // hood lying on the back
					const double q = u * 2 * kPi, back = .5 - .5 * std::cos(a), fat = (.016 + .026 * back) * (.90 + .16 * pleat(a * 7 + q * 2 + std::sin(q * 3))); const double R = .078 + .026 * back;
					return Vec3(-.012 + std::cos(a) * R - .022 * back + fat * std::cos(q) * std::cos(a), std::sin(a) * (R + .012) + fat * std::cos(q) * std::sin(a), .440 - .050 * back * back - .028 * (1 - back) + fat * 1.25 * std::sin(q));
				});
				for (int k = -1; k <= 1; k += 2) { const Ring q = front(.38); cord(m, Mat::TopTrim, {{q.x + q.rx + .012, .030 * k, .415}, {q.x + q.rx + .015, .034 * k, .36}, {front(.29).x + front(.29).rx + .004 + b.bust * .5, .036 * k, .27}}, .0025, 6); }
				{ const double wide = angle(.0, .104); patch(m, Mat::Top, [&](double z, double a, double off) { return on(z, a * (1 - .26 * ease(-.02, .062, z)), off); }, -.068, .066, -wide, wide, .0095, Mat::Top); }
				for (int k = -1; k <= 1; k += 2) { ball(m, Mat::Rim, on(.408, angle(.408, .032 * k), .0035), {.0022, .0042, .0042}, 10); }
			}
			if (top == O::Moto) for (int k = -1; k <= 1; k += 2) for (int i = 0; i < 4; ++i) { const double z = .02 + .02 * i; const Ring q = front(z); m.box(Mat::TopTrim, {q.x + q.rx * .8 + .008, k * q.ry * .52, z}, Vec3(.80, .6 * k, 0), Vec3(-.6 * k, .80, 0), {0, 0, 1}, {.003, .036, .005}); }
		}
		m.finish(); return m;
	}
	/** Finger through four points: thicker at the joints, with a nail on the side `back`. */
	static void finger(Mesh& m, const std::vector<Vec3>& p, double r, const Vec3& back)
	{
		auto at = [&](double t) { const double q = t * 3; const int i = std::min(2, int(q)); const double f = q - i; const Vec3 &b = p[size_t(i)], &c = p[size_t(i + 1)], a = i ? p[size_t(i - 1)] : b - (c - b), d = i < 2 ? p[size_t(i + 2)] : c + (c - b); return b + ((c - a) + ((a * 2 - b * 5 + c * 4 - d) + ((b - c) * 3 + d - a) * f) * f) * (f * .5); };
		const Vec3 x = back; shell(m, Mat::Skin, dense(24), dense(16), [&](double u, double a) {
			const double t = std::min(1.0, u * 1.06), tip = t > .88 ? std::sqrt(std::max(0.0, 1 - std::pow((t - .88) / .125, 2))) : 1, g = u < .02 ? r * .1 : r * tip * (1.02 - .16 * t + .10 * bell(t - .36, .06) + .08 * bell(t - .68, .05) - .05 * bell(t - .52, .06));
			const Vec3 d = (at(std::min(1.0, t + .02)) - at(std::max(0.0, t - .02))).norm(), side = d.cross(x).norm(), up = side.cross(d).norm(); return at(t) + (up * std::cos(a) + side * std::sin(a)) * g;
		});
		const Vec3 d = (p[3] - p[2]).norm(), side = d.cross(x).norm(), up = side.cross(d).norm(), c = p[3] - d * (r * .55) + up * (r * .66);
		shell(m, Mat::Lip, 8, 14, [&](double u, double a) { const double t = u * kPi; return c + d * (std::sin(t) * std::cos(a) * r * .80) + side * (std::sin(t) * std::sin(a) * r * .60) + up * (std::cos(t) * r * .20 - std::pow(std::sin(t) * std::sin(a), 2) * r * .14); });
	}
	static bool longSleeve(int top) { return top >= O::Hoodie; }
	static Mesh upperArm(const Outfit& f, int side)
	{
		Mesh m; const Frame& b = frame(f[O::Build]); const int top = f[O::Top]; const double l = b.limb, e = easeOf(top); const bool full = longSleeve(top);
		const Mat clothMat = top == O::Varsity ? Mat::TopTrim : Mat::Top;
		if (!full) sleeve(m, {{.050, 0, .010, .010, 2}, {.030, 0, .042 * l, .040 * l, 2}, {-.02, 0, .054 * l, .050 * l, 2}, {-.09, .002, .050 * l, .046 * l, 2}, {-.18, .003, .043 * l, .040 * l, 2}, {-.25, 0, .038 * l, .037 * l, 2}, {-.30, 0, .036 * l, .036 * l, 2}, {-.32, 0, .015, .015, 2}}, 30, 24, 0, [](double, double) { return Mat::Skin; });
		if (top != O::Tank)
		{
			const double end = full ? -.30 : top == O::CampShirt ? -.185 : -.150, g = full ? 0 : .010, amp = (top == O::Moto ? .0045 : full ? .0070 : .0055);
			const Fold fold = [=](double z, double a) { // twists down from the shoulder, crushed towards the elbow
				const double in = .5 - .5 * std::sin(a) * side;
				return amp * (pleat(z * 95 + a * side * 1.6 + 1.3 * std::sin(2 * a + 1)) * (.35 + .65 * ease(-.12, -.27, z)) * (.55 + .45 * std::cos(a)) + .8 * bell(z + .02, .05) * in * pleat(a * 7 + z * 40) + (full ? 0 : .6 * ease(end + .06, end, z) * pleat(a * 8 + 1)));
			};
			const std::vector<Ring> r = {{.052 + e * .5, 0, .010, .010, 2}, {.034 + e * .3, 0, .034 * l + e * .6, .028 * l + e * .6, 2}, {.010, 0, .050 * l + e, .043 * l + e * .9, 2}, {-.03, 0, .056 * l + e, .052 * l + e, 2}, {lerpd(-.03, end, .5), 0, .051 * l + e + g, .048 * l + e + g, 2}, {end, 0, (full ? .040 : .047) * l + e + g, (full ? .040 : .045) * l + e + g, 2}, {end - (full ? .03 : -.004), 0, full ? .015 : .040 * l, full ? .015 : .038 * l, 2}};
			sleeve(m, r, 44, 44, fold, [&](double w, double a) {
				if (top == O::TrackTop && std::fabs(std::sin(a) * side - 1) < .13 && std::sin(a * 1) * side > 0) return std::fabs(std::sin(a) * side - 1) < .012 ? Mat::Top : Mat::TopTrim;
				if (top == O::Moto && w < .34) return Mat::TopTrim;
				return clothMat;
			});
			seam(m, clothMat, [&](double t) { return cloth(r, wAt(r, lerpd(.0, end + .01, t)), -side * kPi / 2, fold, .0003); }, 30, .0011);
			if (!full) { for (double up : {.014, .019}) stitches(m, clothMat, [&](double t) { return cloth(r, wAt(r, end + up), t * 2 * kPi, fold, .0004); }, 40, .0007); seam(m, top == O::Polo ? Mat::TopTrim : clothMat, [&](double t) { return cloth(r, wAt(r, end + .003), t * 2 * kPi, fold, .0010); }, 48, top == O::Polo ? .0040 : .0020); }
			seam(m, clothMat, [&](double t) { const double a = t * 2 * kPi; return cloth(r, wAt(r, .006 + .018 * std::sin(a) * side), a, fold, .0004); }, 48, .0013); // armhole
		}
		m.finish(); return m;
	}
	static Mesh foreArm(const Outfit& f, int side)
	{
		Mesh m; const Frame& b = frame(f[O::Build]); const int top = f[O::Top]; const double l = b.limb, e = easeOf(top); const bool full = longSleeve(top);
		const Mat clothMat = top == O::Varsity ? Mat::TopTrim : Mat::Top;
		sleeve(m, {{.030, 0, .012, .012, 2}, {.012, 0, .035 * l, .035 * l, 2}, {-.05, .003, .040 * l, .039 * l, 2}, {-.13, .002, .035 * l, .034 * l, 2}, {-.22, 0, .024 * l, .028 * l, 2}, {-.255, 0, .021 * l, .027 * l, 2}, {-.275, 0, .018 * l, .025 * l, 2}}, 24, 24, 0, [](double, double) { return Mat::Skin; });
		if (full)
		{
			sleeve(m, {{.034 + e * .5, 0, .012, .012, 2}, {.014 + e * .4, 0, .036 * l + e, .036 * l + e, 2}, {-.06, .002, .040 * l + e, .040 * l + e, 2}, {-.15, 0, .034 * l + e, .035 * l + e, 2}, {-.225, 0, .026 * l + e * .8, .030 * l + e * .8, 2}, {-.240, 0, .024 * l, .028 * l, 2}}, 44, 44, Fold([=](double z, double a) { // pushed up in rings over the wrist, creased inside the elbow
				const double amp = top == O::Moto ? .0050 : .0072; return amp * (bell(z - .005, .065) * pleat(z * 130 + 1.6 * std::cos(a)) * (.45 + .55 * std::cos(a)) + bell(z + .175, .055) * pleat(z * 150 + 1.5 * std::sin(a * 2) + a * side) + .35 * pleat(z * 60 + 2 * a * side));
			}), [&](double, double a) {
				if (top == O::TrackTop && std::sin(a) * side > .87) return std::sin(a) * side > .988 ? Mat::Top : Mat::TopTrim;
				return clothMat;
			});
			if (top != O::Moto) shell(m, top == O::Varsity ? Mat::Top : clothMat, dense(12), dense(110), [&](double u, double a) { const double q = u * 2 * kPi, k = .004 * std::cos(q) + .0018 * pleat(a * 36); return Vec3(std::cos(a) * (.028 * l + k), std::sin(a) * (.032 * l + k), -.232 + .020 * std::sin(q)); });
		}
		else if (side < 0) { shell(m, Mat::Interior, 8, 28, [&](double u, double a) { const double q = u * 2 * kPi; return Vec3(std::cos(a) * (.0235 * l + .002 * std::cos(q)), std::sin(a) * (.030 * l + .002 * std::cos(q)), -.232 + .009 * std::sin(q)); }); m.box(Mat::Dial, {0, side * .0315 * l, -.232}, {.010, .003, .013}); } // watch
		// Hand: palm faces the body, thumb forward, fingers a little curled.
		const double s = .90 + .1 * l, in = -side;
		sleeve(m, {{-.258, 0, .018 * s, .012 * s, 2.2}, {-.275, .002, .027 * s, .0135 * s, 2.4}, {-.310, .003, .037 * s, .0135 * s, 2.6}, {-.345, .002, .039 * s, .0125 * s, 2.6}, {-.358, .001, .034 * s, .010 * s, 2.4}}, 16, 24, 0, [](double, double) { return Mat::Skin; });
		for (int k = 0; k < 4; ++k)
		{
			static const double len[] = {.070, .078, .074, .058}; const double x = (.0275 - .0185 * k) * s, L = len[k] * s; const Vec3 a(x, 0, -.345 * 1.0), c(x * 1.02, in * .006, -.345 - L * .45), d(x, in * .021, -.345 - L * .80), t(x * .98, in * .034, -.345 - L * .98);
			finger(m, {a, c, d, t}, .0083 * s * (k == 3 ? .88 : 1), Vec3(.10, -in * .95, -.25).norm());
			ball(m, Mat::Skin, a + Vec3(0, -in * .0065, .002), {.0072 * s, .0050 * s, .0085 * s}, 10); // knuckle
		}
		finger(m, {{.018 * s, in * .004, -.282}, {.038 * s, in * .010, -.305}, {.049 * s, in * .016, -.332}, {.050 * s, in * .021, -.356}}, .0098 * s, Vec3(.80, -in * .55, 0).norm());
		m.finish(); return m;
	}
	static bool bareLeg(int bottoms) { return bottoms == O::Shorts || bottoms == O::Skirt; }
	static double legEase(int k) { static const double e[] = {.010, .010, .014, .017, .018, .012, .0, .011}; return e[k]; }
	static Mesh hips(const Outfit& f)
	{
		Mesh m; const Frame& b = frame(f[O::Build]); const int k = f[O::Bottoms]; const double e = legEase(k) * .8 + .002, d = b.depth, base = kWaist - kHip;
		const Mat c = Mat::Bottoms;
		if (k == O::Skirt)
			sleeve(m, {{base + .02, 0, d * .95, b.waist + .004, 2.2}, {base - .03, 0, d * 1.0, b.waist + .012, 2.2}, {0, -.004, d * 1.16, b.hip + .012, 2.1}, {-.12, -.002, d * 1.32, b.hip + .030, 2}, {-.27, 0, d * 1.52, b.hip + .052, 2}, {-.275, 0, d * 1.45, b.hip + .045, 2}}, 34, 72, .0, [&](double, double) { return c; });
		const double crease = k == O::RaceTrousers ? .0022 : k == O::Skirt ? 0 : .0052;
		const Fold fold = [=](double z, double a) { // strain lines fanning out from the fork
			const double y = std::fabs(std::sin(a)) * b.hip; return crease * (ease(.09, .0, z) * pleat(std::atan2(z + .10, y + .02) * 15 + .6 * std::sin(a * 3)) * (.7 + .3 * std::cos(a)) + .5 * bell(z - .06, .03) * pleat(a * 14));
		};
		const std::vector<Ring> r = {{base + .02, 0, d * .92 + e * .3, b.waist + e * .3, 2.3}, {base - .03, 0, d * .96 + e * .5, b.waist * 1.03 + e * .5, 2.3}, {.02, -.006, d * 1.06 + e, b.hip * .985 + e, 2.4}, {-.04, -.010, d * 1.05 + e, b.hip * .97 + e, 2.6}, {-.085, -.008, d * .80 + e, b.hip * .74, 2.4}, {-.115, -.004, d * .42, b.hip * .40, 2}};
		sleeve(m, r, 44, 88, fold, [&](double, double) { return c; });
		auto on = [&](double z, double a, double off) { return cloth(r, wAt(r, z), a, fold, off); };
		const Mat thread = k == O::Jeans || k == O::Chinos || k == O::Cargo ? Mat::Thread : c; const bool sewn = k != O::Skirt && k != O::RaceTrousers;
		if (sewn)
		{
			for (int q = -1; q <= 1; q += 2)
			{
				auto mouth = [&, q](double t, double in) { const double w = t * kPi * .5; return on(base - .034 - .085 * std::sin(w) + in * .4, q * (.62 + .86 * (1 - std::cos(w)) - in * 5), .0008); }; // front pocket
				seam(m, c, [&](double t) { return mouth(t, 0); }, 26, .0021); stitches(m, thread, [&](double t) { return mouth(t, .010); }, 26); stitches(m, thread, [&](double t) { return mouth(t, .015); }, 26);
				seam(m, c, [&](double t) { return on(lerpd(base - .035, -.07, t), q * 1.60, .0004); }, 24, .0014); // outer seam
				if (k == O::Jeans || k == O::Chinos || k == O::Cargo) patch(m, c, on, -.070, .042, kPi + q * .20, kPi + q * .86, .0034, thread);
				stitches(m, thread, [&](double t) { return on(lerpd(.062, .040, t) + .012, kPi + q * lerpd(1.35, .06, t), .0004); }, 30); // yoke
			}
			seam(m, c, [&](double t) { return on(lerpd(base - .034, -.05, t), .0, .0006); }, 20, .0022); // fly
			stitches(m, thread, [&](double t) { return on(lerpd(base - .036, -.035, t), .20 * (1 - ease(.72, 1, t)), .0005); }, 24);
			seam(m, c, [&](double t) { return on(lerpd(base - .034, -.07, t), kPi, .0006); }, 24, .0014);
		}
		if (k != O::Skirt)
		{
			const Ring w{base - .012, 0, d * .95 + e * .4, b.waist * 1.012 + e * .4, 2.3}; const bool sporty = k == O::Joggers || k == O::TrackPants;
			shell(m, sporty ? c : Mat::Interior, 8, 48, [&](double u, double a) { Ring q = w; q.z += .018 * std::sin(u * 2 * kPi); return around(q, a, .004 + .0025 * std::cos(u * 2 * kPi)); });
			auto band = [&](double z, double a, double off) { Ring q = w; q.z += z; return around(q, a, off + .006); };
			if (!sporty)
			{
				const double h = .30, wide = .13; std::vector<Vec3> frame; for (int i = 0; i <= 24; ++i) { const double t = 2 * kPi * i / 24, ct = std::cos(t), sn = std::sin(t); frame.push_back(band((sn < 0 ? -1 : 1) * std::pow(std::fabs(sn), h) * .019, (ct < 0 ? -1 : 1) * std::pow(std::fabs(ct), h) * wide, .0030)); }
				cord(m, Mat::Rim, frame, .0024, 6); cord(m, Mat::Rim, {band(0, -wide, .004), band(0, wide * .8, .005)}, .0017, 6); // buckle and prong
				for (double q : {.55, 1.25, 2.15, 3.14, -.55, -1.25, -2.15}) patch(m, c, band, -.025, .025, q - .035, q + .035, .0030, thread); // belt loops
			}
			else
			{
				shell(m, c, dense(12), dense(170), [&](double u, double a) { return band(.020 * std::sin(u * 2 * kPi), a, .001 + .0035 * std::cos(u * 2 * kPi) + .0018 * pleat(a * 56)); }); // gathered waistband
				for (int q = -1; q <= 1; q += 2) cord(m, Mat::TopTrim, {band(0, .09 * q, .005), band(-.03, .10 * q, .010), band(-.10, .13 * q, .012), band(-.135, .14 * q, .012)}, .0024, 6);
			}
		}
		m.finish(); return m;
	}
	static Mesh thigh(const Outfit& f, int side)
	{
		Mesh m; const Frame& b = frame(f[O::Build]); const int k = f[O::Bottoms]; const double l = b.limb * (b.hip > .175 ? 1.06 : 1), e = legEase(k), L = kHip - kKnee;
		if (bareLeg(k)) sleeve(m, {{.02, 0, .04, .04, 2}, {-.02, 0, .080 * l, .076 * l, 2}, {-.12, 0, .082 * l, .076 * l, 2}, {-.26, .002, .069 * l, .064 * l, 2}, {-.38, .004, .055 * l, .053 * l, 2}, {-L, .006, .054 * l, .051 * l, 2}, {-L - .035, .004, .03, .03, 2}}, 34, 28, 0, [](double, double) { return Mat::Skin; });
		if (k == O::Skirt) { m.finish(); return m; }
		const double end = k == O::Shorts ? -.36 : -L - .03, amp = k == O::RaceTrousers ? .0020 : k == O::Joggers || k == O::TrackPants ? .0074 : .0060;
		const Fold fold = [=](double z, double a) { // pulled from the fork, slack above the knee
			const double in = .5 - .5 * std::sin(a) * side;
			return amp * (bell(z + .02, .10) * pleat(z * 85 - a * side * 2.2 + 1) * (.35 + .65 * in) + bell(z + .37, .075) * pleat(z * 120 + 1.8 * std::sin(a + .5) + 1.2 * std::sin(2 * a)) * (.55 + .45 * std::cos(a)) + .45 * pleat(z * 42 + 1.7 * a * side + std::sin(3 * a)) + (k == O::Shorts ? .7 * ease(end + .10, end, z) * pleat(a * 9) : 0));
		};
		const std::vector<Ring> r = {{.05, 0, .04, .04, 2}, {.0, 0, .086 * l + e, .080 * l + e * .6, 2}, {-.10, 0, .085 * l + e, .080 * l + e * .8, 2}, {-.24, .002, .073 * l + e * 1.1, .069 * l + e, 2}, {lerpd(-.24, end, .6), .004, .062 * l + e * 1.2, .060 * l + e * 1.1, 2}, {end, .004, (k == O::Shorts ? .074 : .054) * l + e, (k == O::Shorts ? .070 : .052) * l + e, 2}, {end - (k == O::Shorts ? -.006 : .02), .004, k == O::Shorts ? .06 * l : .03, k == O::Shorts ? .058 * l : .03, 2}};
		sleeve(m, r, 58, 52, fold, [&](double, double a) {
			if ((k == O::TrackPants || k == O::RaceTrousers) && std::sin(a) * side > .90) return Mat::TopTrim;
			return Mat::Bottoms;
		});
		auto on = [&](double z, double a, double off) { return cloth(r, wAt(r, z), a, fold, off); };
		const Mat thread = k == O::Jeans || k == O::Chinos || k == O::Cargo || k == O::Shorts ? Mat::Thread : Mat::Bottoms; const double out = side * kPi / 2;
		seam(m, Mat::Bottoms, [&](double t) { return on(lerpd(-.01, end + .03, t), out, .0004); }, 50, .0014); seam(m, Mat::Bottoms, [&](double t) { return on(lerpd(-.06, end + .03, t), -out, .0004); }, 44, .0014);
		if (k == O::Jeans || k == O::Cargo) stitches(m, thread, [&](double t) { return on(lerpd(-.01, end + .03, t), out - side * .07, .0004); }, 70);
		if (k == O::Shorts) { seam(m, Mat::Bottoms, [&](double t) { return on(end + .003, t * 2 * kPi, .0010); }, 56, .0024); for (double up : {.022, .027}) stitches(m, thread, [&](double t) { return on(end + up, t * 2 * kPi, .0004); }, 56); }
		if (k == O::Cargo) { patch(m, Mat::Bottoms, on, -.345, -.215, out - .74, out + .74, .017, thread); patch(m, Mat::Bottoms, on, -.232, -.186, out - .78, out + .78, .021, thread); ball(m, Mat::Rim, on(-.222, out, .023), {.005, .003, .005}, 10); }
		if (k == O::RaceTrousers) seam(m, Mat::TopTrim, [&](double t) { return on(-.30, t * 2 * kPi, .0008); }, 40, .0016);
		m.finish(); return m;
	}
	static Mesh shin(const Outfit& f, int side)
	{
		Mesh m; const Frame& b = frame(f[O::Build]); const int k = f[O::Bottoms], shoe = f[O::Shoes]; const double l = b.limb, e = legEase(k), L = kKnee - kAnkle;
		if (bareLeg(k))
		{
			sleeve(m, {{.035, .004, .03, .03, 2}, {.01, .006, .053 * l, .050 * l, 2}, {-.05, .000, .052 * l, .049 * l, 2}, {-.13, -.010, .056 * l, .052 * l, 2}, {-.24, -.006, .044 * l, .041 * l, 2}, {-.35, .000, .033 * l, .031 * l, 2}, {-L - .03, .002, .034 * l, .031 * l, 2}}, 34, 28, 0, [](double, double) { return Mat::Skin; });
			if (shoe != O::Slides && shoe != O::Loafers) sleeve(m, {{-.300, 0, .037 * l, .035 * l, 2}, {-.312, 0, .040 * l, .038 * l, 2}, {-.36, 0, .038 * l, .036 * l, 2}, {-L - .02, .002, .037 * l, .034 * l, 2}}, 10, 28, .0008, [](double, double) { return Mat::Sole; }); // socks
			m.finish(); return m;
		}
		const bool cuff = k == O::Joggers || k == O::TrackPants, slim = k == O::RaceTrousers || shoe == O::Boots || shoe == O::RaceBoots; const double end = cuff ? -.372 : slim ? -.345 : -L + .010, w = k == O::Jeans || k == O::Chinos ? .050 : k == O::Cargo ? .055 : .044;
		const double amp = k == O::RaceTrousers ? .0020 : k == O::Joggers || k == O::TrackPants ? .0085 : .0072;
		const Fold fold = [=](double z, double a) { // creased behind the knee, stacked on the shoe
			const double back = .5 - .5 * std::cos(a);
			return amp * (bell(z - .0, .07) * pleat(z * 135 + 1.5 * std::sin(a)) * (.25 + .75 * back) + 1.15 * ease(end + .15, end + .03, z) * pleat(z * 125 + 1.6 * std::sin(2 * a + .6) + 1.1 * std::sin(a * 3)) * (.6 + .4 * std::cos(a * 1.5)) + .40 * pleat(z * 46 - 1.8 * a * side + std::sin(2 * a)));
		};
		const std::vector<Ring> r = {{.040, .004, .03, .03, 2}, {.010, .006, .055 * l + e, .053 * l + e, 2}, {-.06, .000, .056 * l + e, .053 * l + e, 2}, {-.15, -.006, .056 * l + e, .054 * l + e, 2}, {-.27, -.002, lerpd(.050, w, .5) * l + e, .049 * l + e, 2}, {end, .002, (cuff || slim ? .037 : w) * l + e * .9, (cuff || slim ? .036 : w * .96) * l + e * .9, 2}, {end + (cuff ? -.01 : .006), .002, .033 * l, .031 * l, 2}};
		sleeve(m, r, 62, 52, fold, [&](double, double a) {
			if ((k == O::TrackPants || k == O::RaceTrousers) && std::sin(a) * side > .90) return Mat::TopTrim;
			return Mat::Bottoms;
		});
		auto on = [&](double z, double a, double off) { return cloth(r, wAt(r, z), a, fold, off); }; const double out = side * kPi / 2;
		const Mat thread = k == O::Jeans || k == O::Chinos || k == O::Cargo ? Mat::Thread : Mat::Bottoms;
		for (int q = -1; q <= 1; q += 2) seam(m, Mat::Bottoms, [&](double t) { return on(lerpd(.0, end + .02, t), out * q, .0004); }, 50, .0014);
		if (!cuff && !slim) { seam(m, Mat::Bottoms, [&](double t) { return on(end + .003, t * 2 * kPi, .0010); }, 56, .0024); stitches(m, thread, [&](double t) { return on(end + .017, t * 2 * kPi, .0005); }, 40); }
		if (cuff) shell(m, Mat::Bottoms, dense(12), dense(120), [&](double u, double a) { const double q = u * 2 * kPi, rad = .036 * l + .006 + .004 * std::cos(q) + .0020 * pleat(a * 40); return Vec3(.002 + std::cos(a) * rad, std::sin(a) * rad, -.376 + .020 * std::sin(q)); });
		if (k == O::RaceTrousers) shell(m, Mat::TopTrim, 12, 20, [&](double u, double a) { const double t = u * kPi * .5; return Vec3(.030 * l + .042 * l * std::cos(t) + .004, std::sin(t) * std::cos(a) * .042, -.012 + std::sin(t) * std::sin(a) * .058); });
		m.finish(); return m;
	}
	/** Shoe on the ground: joint at the ankle, sole at -kAnkle. */
	static Mesh foot(const Outfit& f, int side)
	{
		Mesh m; const int k = f[O::Shoes]; const double g = -kAnkle, s = frame(f[O::Build]).limb * .25 + .75;
		auto plan = [&](double a, double grow) { // outline of the sole: rounded toe, slimmer waist, big-toe side fuller
			const double c = std::cos(a), n = std::sin(a), x = .058 + (c < 0 ? -1 : 1) * std::pow(std::fabs(c), .70) * (.134 + grow), t = saturate((x + .08) / .28);
			return Vec3(x * s, ((n < 0 ? -1 : 1) * std::pow(std::fabs(n), .66) * ((.034 + .013 * std::sin(saturate(t * 1.05) * kPi * .72)) + grow) * std::pow(std::max(1e-6, 1 - std::pow(std::fabs(c), 5)), .12) - side * .010 * ease(.3, 1, t) + side * .006) * s, 0);
		};
		auto upper = [&](Mat mat, double topZ, double neck, double toe, double sole, const std::function<Mat(double, double)>& pick) {
			(void)mat;
			const std::function<Vec3(double, double)> at = [=](double u, double a) {
				if (u < .02) return Vec3(.05, 0, g + sole);
				const double t = std::min(1.0, (u - .02) / .92), in = ease(.0, 1.0, t) * .55 + t * .45, front = saturate(.5 + .5 * std::cos(a));
				const Vec3 c = plan(a, 0), q((-.004 + std::cos(a) * (.044 + neck)) * s, std::sin(a) * (.038 + neck) * s, 0);
				const double side0 = toe * std::sqrt(saturate(t / .30)), rise = (topZ - toe - (g + sole)) * lerpd(ease(.0, 1.0, t), ease(.42, 1.0, t), front);
				Vec3 o = Vec3(lerpd(c.x, q.x, in), lerpd(c.y, q.y, in), g + sole + side0 + rise); if (u > .95) { o.x *= .86; o.y *= .86; o.z -= .010; }
				// Leather creases across the ball of the foot, a padded collar at the ankle.
				const double w = saturate((t - .25) / .75), flex = bell(o.x - .098 * s, .022) * front * w; o.z -= .0032 * flex * pleat(o.x * 520); const double pad = .0045 * bell(t - .93, .06); o.x += std::cos(a) * pad; o.y += std::sin(a) * pad; return o;
			};
			shell(m, dense(48), dense(72), at, pick); return at;
		};
		auto lift = [&](const std::function<Vec3(double, double)>& at, double u, double a, double off) { const Vec3 p = at(u, a), n = (p - Vec3(.05 * s, 0, g + .035)).norm(); return p + n * off; };
		auto panels = [&](const std::function<Vec3(double, double)>& at, Mat k1, int eyelets, bool heel) { // overlays, their stitching, eyelets and heel tab
			for (int q = -1; q <= 1; q += 2)
			{
				seam(m, k1, [&](double t) { return lift(at, lerpd(.20, .90, t), q * lerpd(.30, .52, t), .0006); }, 24, .0017); stitches(m, Mat::Sole, [&](double t) { return lift(at, lerpd(.20, .88, t), q * lerpd(.36, .60, t), .0005); }, 20, .0006);
				stitches(m, Mat::Sole, [&](double t) { return lift(at, lerpd(.10, .55, t), q * lerpd(1.15, 2.35, t), .0005); }, 24, .0006); seam(m, k1, [&](double t) { return lift(at, lerpd(.08, .53, t), q * lerpd(1.10, 2.30, t), .0005); }, 24, .0014);
				for (int i = 0; i < eyelets; ++i) ball(m, Mat::Rim, lift(at, lerpd(.40, .86, i / std::max(1.0, eyelets - 1.0)), q * lerpd(.38, .60, i / std::max(1.0, eyelets - 1.0)), .0012), {.0026, .0026, .0022}, 8);
			}
			seam(m, k1, [&](double t) { return lift(at, .17, lerpd(-.85, .85, t), .0005); }, 24, .0015); // toe
			if (heel) patch(m, k1, [&](double z, double a, double off) { return lift(at, z, a, off); }, .30, .80, kPi - .26, kPi + .26, .0022, Mat::Sole);
		};
		auto tread = [&](double high, double grow, double heel) { shell(m, Mat::Sole, dense(12), dense(150), [&](double u, double a) { const double w = u < .1 ? .0 : u > .9 ? .0 : 1; const Vec3 p = plan(a, (u > .3 && u < .7 ? grow + .002 - .0016 * pleat(a * 96) * (high > .02 ? 1 : 0) : grow)); const double z = u < .5 ? 0 : 1; return Vec3(lerpd(.058 * s, p.x, w), p.y * w, g + z * (high + heel * ease(.06, -.06, p.x)) + (u < .5 ? .010 * ease(.14, .20, p.x) : .004 * ease(.12, .2, p.x))); });
			seam(m, Mat::Interior, [&](double t) { const Vec3 p = plan(t * 2 * kPi, grow + .0012); return Vec3(p.x, p.y, g + high * .80 + heel * ease(.06, -.06, p.x)); }, 80, .0011); };
		auto laces = [&](int n, double x0, double z0, double x1, double z1) { for (int i = 0; i < n; ++i) { const double t = double(i) / std::max(1, n - 1), x = lerpd(x0, x1, t) * s, z = lerpd(z0, z1, t); cord(m, Mat::Sole, {{x - .004, -.020 * s, z - .006}, {x + .001, 0, z + .001}, {x - .004, .020 * s, z - .006}}, .0022, 6); } };
		auto toeCap = [](Mat rest, Mat cap, double upTo) { return [=](double u, double a) { return u < upTo && std::cos(a) > .72 ? cap : rest; }; };
		std::function<Vec3(double, double)> last;
		switch (k)
		{
		case O::Canvas: tread(.026, .002, 0); last = upper(Mat::Shoe, -.004, .002, .030, .024, toeCap(Mat::Shoe, Mat::Sole, .22)); panels(last, Mat::Shoe, 5, true); laces(5, .118, -.018, .062, .000); break;
		case O::HighTops: tread(.028, .003, 0); last = upper(Mat::Shoe, .062, .004, .032, .026, [](double u, double a) { return u < .22 && std::cos(a) > .72 ? Mat::Sole : u > .86 ? Mat::Sole : std::cos(a) < -.85 ? Mat::Sole : Mat::Shoe; }); panels(last, Mat::Shoe, 7, false); laces(7, .116, -.014, .046, .040); break;
		case O::Runners: tread(.034, .005, .010); last = upper(Mat::Shoe, .002, .004, .030, .032, [](double u, double a) { const double q = std::fabs(std::sin(a)); return (q > .55 && q < .97 && std::fabs(u - .16 - .30 * (q - .55)) < .055) || std::cos(a) < -.90 ? Mat::Sole : Mat::Shoe; }); panels(last, Mat::Sole, 6, true); laces(6, .116, -.010, .056, .010); break;
		case O::Boots: tread(.030, .005, .016); last = upper(Mat::Shoe, .130, .010, .034, .028, [](double, double) { return Mat::Shoe; }); panels(last, Mat::Shoe, 8, true); laces(9, .112, -.010, .052, .108); break;
		case O::Loafers: tread(.014, .001, .012); last = upper(Mat::Shoe, -.022, .003, .030, .014, [](double, double) { return Mat::Shoe; }); shell(m, Mat::Shoe, 8, 20, [&](double u, double a) { const double y = lerpd(-.040, .040, u); return Vec3((.090 + .014 * std::cos(a)) * s, y * s, g + .062 - 14 * y * y + .003 * std::sin(a)); }); break;
		case O::Slides:
			tread(.026, .006, 0); last = upper(Mat::Skin, .012, -.006, .026, .026, [](double, double) { return Mat::Skin; });
			shell(m, Mat::Shoe, 12, 24, [&](double u, double a) { const double w = lerpd(-1.12, 1.12, u); return Vec3((.105 + .034 * std::cos(a)) * s, std::sin(w) * .058 * s, g + .022 + std::cos(w) * .055 + .004 * std::sin(a) + .10 * -.034 * std::cos(a)); });
			break;
		default: tread(.012, .001, 0); last = upper(Mat::Shoe, .085, .003, .028, .012, [](double u, double a) { return u > .84 || (std::fabs(std::sin(a)) > .8 && u < .40) ? Mat::TopTrim : Mat::Shoe; }); panels(last, Mat::Shoe, 4, false); laces(4, .114, -.026, .066, .000); break;
		}
		m.finish(); return m;
	}

	/** Darkens valleys, overlaps and undersides, and lightens worn ridges, so form reads in any light. */
	static void shadeCreases(Mesh& m, const Outfit& f, int part)
	{
		const Frame& b = frame(f[O::Build]); const bool hat = f[O::Hat] != O::NoHat && f[O::Hat] != O::Headphones, jeans = f[O::Bottoms] == O::Jeans;
		for (int k = int(Mat::Skin); k <= int(Mat::Hat); ++k)
		{
			MeshPart& q = m.part[k]; if (q.v.empty()) continue;
			// Relax the surface; how far each point sinks or rises tells valley from ridge.
			std::vector<Vec3> p = q.v, sum(p.size()); std::vector<double> n(p.size());
			for (int pass = 0; pass < 7; ++pass)
			{
				std::fill(sum.begin(), sum.end(), Vec3()); std::fill(n.begin(), n.end(), 0);
				for (size_t i = 0; i + 2 < q.idx.size(); i += 3) { const size_t t[3] = {size_t(q.idx[i]), size_t(q.idx[i + 1]), size_t(q.idx[i + 2])}; for (int j = 0; j < 3; ++j) { sum[t[j]] += p[t[(j + 1) % 3]] + p[t[(j + 2) % 3]]; n[t[j]] += 2; } }
				for (size_t i = 0; i < p.size(); ++i) if (n[i] > 0) p[i] = p[i] * .35 + sum[i] * (.65 / n[i]);
			}
			std::vector<double> dip(p.size()), around1(p.size());
			for (size_t i = 0; i < p.size(); ++i) dip[i] = (p[i] - q.v[i]).dot(q.n[i]);
			for (int pass = 0; pass < 3; ++pass) // spread along the crease, so it reads as shadow and not as a mark
			{
				std::fill(around1.begin(), around1.end(), 0); std::fill(n.begin(), n.end(), 0);
				for (size_t i = 0; i + 2 < q.idx.size(); i += 3) for (int j = 0; j < 3; ++j) { const size_t a = size_t(q.idx[i + size_t(j)]), b1 = size_t(q.idx[i + size_t((j + 1) % 3)]); around1[a] += dip[b1]; around1[b1] += dip[a]; n[a] += 1; n[b1] += 1; }
				for (size_t i = 0; i < p.size(); ++i) if (n[i] > 0) dip[i] = dip[i] * .4 + around1[i] / n[i] * .6;
			}
			const Mat mat = Mat(k); const bool skin = mat == Mat::Skin || mat == Mat::Lip, lower = mat == Mat::Bottoms; q.shade.resize(q.v.size());
			for (size_t i = 0; i < q.v.size(); ++i)
			{
				const Vec3& v = q.v[i]; const double sunk = dip[i]; double s = skin ? clampd(sunk / .0032, -.10, .85) : sunk < 0 ? std::max(-.32, sunk / .0024) : .62 * (1 - std::exp(-sunk / .0012));
				const double side = (part == ArmR || part == ThighR || part == ShinR ? 1 : -1) * v.y;
				switch (part) // where one thing lies against another
				{
				case Chest: s += skin && v.z > .44 ? .45 * ease(.44, .50, v.z) : 0; s += .35 * ease(.72, 1.0, std::fabs(v.y) / b.shoulder) * bell(v.z - .19, .12); break;
				case Head: s += hat && skin ? .45 * ease(-.005, .045, v.z - kHeadUp) : 0; s += skin ? .35 * ease(-.085, -.110, v.z - kHeadUp) : 0; break;
				case ArmL: case ArmR: s += .35 * ease(.0, -.045, side) * ease(-.20, -.06, v.z); s += skin && f[O::Top] != O::Tank ? .4 * ease(-.21, -.16, v.z) : 0; break;
				case Hips: s += .50 * ease(.02, .085, v.z) * (f[O::Top] == O::Polo ? 0 : 1) + .40 * ease(-.04, -.10, v.z); break;
				case ThighL: case ThighR: s += .45 * ease(.0, -.06, side) * ease(-.30, -.03, v.z); break;
				case FootL: case FootR: s += .35 * ease(-.03, .02, v.z); break;
				default: break;
				}
				if (jeans && lower && (part == ThighL || part == ThighR)) s -= .75 * ease(.0, .06, v.x) * bell(v.z + .23, .15); // faded thighs and knees
				if (jeans && lower && (part == ShinL || part == ShinR)) s -= .55 * ease(.0, .05, v.x) * bell(v.z + .05, .09);
				q.shade[i] = clampd(s, -.8, 1);
			}
		}
	}

public:
	/** Mesh of one part in its joint's frame, already at the size of this build. `finish` below 1 is coarser. */
	static Mesh part(const Outfit& f, int p, double finish = 1, const FaceScan* scan = nullptr)
	{
		Mesh m; density() = finish;
		switch (p)
		{
		case Hips: m = hips(f); break; case Chest: m = chest(f); break; case Head: m = head(f, scan && scan->on ? scan : nullptr); break;
		case ArmL: m = upperArm(f, -1); break; case ArmR: m = upperArm(f, 1); break; case ForeL: m = foreArm(f, -1); break; case ForeR: m = foreArm(f, 1); break;
		case ThighL: m = thigh(f, -1); break; case ThighR: m = thigh(f, 1); break; case ShinL: m = shin(f, -1); break; case ShinR: m = shin(f, 1); break;
		case FootL: m = foot(f, -1); break; default: m = foot(f, 1); break;
		}
		density() = 1;
		shadeCreases(m, f, p);
		for (MeshPart& q : m.part) for (Vec3& v : q.v) v = v * frame(f[O::Build]).size;
		return m;
	}
	/** Equal numbers mean the part has the same shape, whatever its colours: no need to build it again. */
	static int shapeKey(const Outfit& f, int p)
	{
		const int b = f[O::Build], t = f[O::Top], l = f[O::Bottoms], s = f[O::Shoes];
		if (p == Head) return b + 8 * (f[O::Hair] + 16 * (f[O::Beard] + 8 * (f[O::Hat] + 16 * f[O::Glasses])));
		if (p == Hips) return b + 8 * (t + 16 * l);
		if (p == Chest || (p >= ArmL && p <= ForeR)) return b + 8 * t;
		return p >= FootL ? b + 8 * s : p >= ShinL ? b + 8 * (l + 16 * s) : b + 8 * l;
	}
	static double height(const Outfit& f) { return 1.76 * frame(f[O::Build]).size; }

	/** Radians of gait per metre walked: long strides at a run, shorter ones at a stroll. */
	static double stepRate(double speed) { return lerpd(4.9, 2.75, saturate((speed - 1.2) / 3)); }

	/** Where every part goes, in the figure's own frame. The lower foot always touches the ground. */
	static Pose pose(const Outfit& f, const Motion& g)
	{
		const Frame& b = frame(f[O::Build]); const Vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
		auto pitch = [&](double a) { return Quat::axisAngle(Y, a); }; auto roll = [&](double a) { return Quat::axisAngle(X, a); }; auto yaw = [&](double a) { return Quat::axisAngle(Z, a); };
		const double walk = ease(.05, 1.2, g.speed), run = ease(2.0, 4.6, g.speed), t = g.t, breath = std::sin(t * 1.7), c = std::cos(g.phase);
		double lean = .02 + .16 * run + .04 * walk, twist = .10 * walk * c, sway = .012 * (1 - walk) * std::sin(t * .55), headYaw = .22 * (1 - walk) * std::sin(t * .31) * std::sin(t * .13 + 1), headPitch = -.02 - .08 * run;
		double thighA[2], knee[2], arm[2], out[2], elbow[2], turnIn[2] = {0, 0}, hipYaw = -.06 * walk * c, toe[2] = {0, 0}, hipDrop = 0;
		for (int k = 0; k < 2; ++k)
		{
			const double q = k ? c : -c; // k 0 left, 1 right
			thighA[k] = -.030 + .015 * (k ? 1 : -1); knee[k] = .05;
			if (walk > 0)
			{
				// Drive the ankle: on the ground it moves back exactly as fast as the body moves on, then swings through.
				const double u = g.phase / (2 * kPi) + (k ? 0 : .5), w = u - std::floor(u), down = lerpd(.56, .36, run), S = down * 2 * kPi / stepRate(g.speed) / b.size; double x, z = kAnkle, a;
				if (w < down) { const double e = w / down; x = S * (.5 - e); a = lerpd(-.20 * (1 - run), 0, ease(0, .16, e)) + (.62 + .20 * run) * ease(.55, 1, e); const double lift = std::max(0.0, a); x += .185 * (1 - std::cos(lift)) + kAnkle * std::sin(lift); z += .185 * std::sin(lift) - kAnkle * (1 - std::cos(lift)); }
				else
				{
					const double e = (w - down) / (1 - down), v = -S * (1 - down) / down, e2 = e * e, e3 = e2 * e, lift = .62 + .20 * run, x0 = -S * .5 + .185 * (1 - std::cos(lift)) + kAnkle * std::sin(lift), z0 = .185 * std::sin(lift) - kAnkle * (1 - std::cos(lift));
					x = x0 * (2 * e3 - 3 * e2 + 1) + v * .5 * (e3 - 2 * e2 + e) + S * .5 * (3 * e2 - 2 * e3) + v * (e3 - e2); z += z0 * (1 - ease(0, .7, e)) + (.055 + .26 * run) * std::sin(std::pow(e, .8) * kPi); a = lerpd(lift, -.20 * (1 - run), ease(.1, .8, e));
				}
				hipDrop = .040 + .035 * run + .012 * std::cos(2 * g.phase);
				const double dx = x - .05 * run - .02, dz = z - (kHip - hipDrop), L1 = kHip - kKnee, L2 = kKnee - kAnkle, d = clampd(std::hypot(dx, dz), .25, L1 + L2 - .002);
				const double flex = kPi - std::acos(clampd((L1 * L1 + L2 * L2 - d * d) / (2 * L1 * L2), -1, 1)), open = std::acos(clampd((L1 * L1 + d * d - L2 * L2) / (2 * L1 * d), -1, 1));
				thighA[k] = lerpd(thighA[k], std::atan2(-dx, -dz) - open, walk); knee[k] = lerpd(knee[k], flex, walk); toe[k] = a * walk;
			}
			arm[k] = (.42 + .32 * run) * walk * q + .04; out[k] = .10 + .04 * run + .006 * breath; elbow[k] = .20 + .15 * walk + 1.05 * run;
		}
		double dip = 0, spread = .02; const double beat = t * 2 * kPi * 1.9;
		switch (g.act)
		{
		case Motion::Talk: arm[1] = -.35 - .15 * std::sin(t * 1.9); elbow[1] = 1.15 + .3 * std::sin(t * 2.7 + 1); out[1] = .18; arm[0] = -.05; elbow[0] = .35 + .25 * std::max(0.0, std::sin(t * .9)); headPitch += .04 * std::sin(t * 2.1); break;
		case Motion::Wave: out[1] = 2.55; arm[1] = -.15; elbow[1] = .45; turnIn[1] = .45 * std::sin(t * 9); headYaw = 0; break;
		case Motion::Dance: for (int k = 0; k < 2; ++k) { const double w = std::sin(beat * .5 + k * kPi); knee[k] = .42 + .22 * w; thighA[k] = -.24 - .12 * w; arm[k] = -.75 + .45 * w; elbow[k] = 1.45 - .35 * w; out[k] = .42; } sway = .06 * std::sin(beat * .5); twist = .30 * std::sin(beat * .5); headPitch = .10 * std::sin(beat); spread = .10; break;
		case Motion::Sit: for (int k = 0; k < 2; ++k) { thighA[k] = -1.46; knee[k] = 1.42; arm[k] = -.55; elbow[k] = .75; out[k] = .10; } spread = .09; lean = -.04; break;
		case Motion::Drink: { const double sip = ease(.55, .95, std::sin(t * .8)); arm[1] = lerpd(-.35, -.95, sip); elbow[1] = lerpd(1.35, 1.95, sip); out[1] = .12; turnIn[1] = lerpd(0, .35, sip); headPitch -= .12 * sip; break; }
		case Motion::Shoot: for (int k = 0; k < 2; ++k) { arm[k] = lerpd(-.75, -2.65, g.power); elbow[k] = lerpd(1.85, .30, g.power); out[k] = .10; turnIn[k] = lerpd(.45, .15, g.power); knee[k] = lerpd(.62, .02, g.power); thighA[k] = lerpd(-.40, 0, g.power); } headPitch = -.22; headYaw = 0; lean = .02; spread = .06; break;
		case Motion::Cheer: for (int k = 0; k < 2; ++k) { out[k] = 2.65 + .12 * std::sin(beat); arm[k] = -.1; elbow[k] = .35; } dip = -.05 * std::fabs(std::sin(beat * .5)); headPitch = -.15; break;
		case Motion::Present: for (int k = 0; k < 2; ++k) { out[k] = .20 + .008 * breath; elbow[k] = .26; arm[k] = .02; } headYaw *= .5; spread = .05; break;
		case Motion::Serve: for (int k = 0; k < 2; ++k) { arm[k] = -.42; elbow[k] = 1.02; out[k] = .12; } lean = .07; headPitch = .02; break;
		default: break;
		}
		Pose p; const Quat base = yaw(hipYaw) * roll(sway);
		p[Hips] = {Vec3(0, sway * .6, kHip - hipDrop * walk), base};
		const Quat torso = base * yaw(twist - hipYaw) * pitch(lean) * roll(-sway * 1.6);
		p[Chest] = {p[Hips].at + base.rotate(Z * (kWaist - kHip)), torso};
		p[Head] = {p[Chest].at + torso.rotate(Z * kNeck), torso * yaw(headYaw - twist * .8) * pitch(headPitch - lean * .8)};
		for (int k = 0; k < 2; ++k)
		{
			const double e = k ? 1 : -1;
			const Quat q = torso * roll(e * out[k]) * pitch(arm[k]), r = q * roll(-e * turnIn[k]) * pitch(-elbow[k]);
			p[size_t(ArmL + k)] = {p[Chest].at + torso.rotate({-.006, e * (b.shoulder - .040), kShoulder - .034 + .004 * breath * .3}), q};
			p[size_t(ForeL + k)] = {p[size_t(ArmL + k)].at + q.rotate(Z * -kUpper), r};
			const Quat h = base * roll(e * spread) * pitch(thighA[k]), l = h * pitch(knee[k]);
			p[size_t(ThighL + k)] = {p[Hips].at + base.rotate({0, e * b.hip * .52, 0}), h};
			p[size_t(ShinL + k)] = {p[size_t(ThighL + k)].at + h.rotate(Z * -(kHip - kKnee)), l};
			p[size_t(FootL + k)] = {p[size_t(ShinL + k)].at + l.rotate(Z * -(kKnee - kAnkle)), yaw(hipYaw + e * .10) * pitch(toe[k])};
		}
		double low = 1e9;
		for (int k = 0; k < 2; ++k) for (double x : {-.070, .185}) low = std::min(low, p[size_t(FootL + k)].at.z + p[size_t(FootL + k)].turn.rotate({x, 0, -kAnkle}).z);
		// Stand on the lower foot. At a run both may be clear of the ground for a moment.
		const double rise = (low > 0 ? -low * (1 - run) : -low) - dip;
		for (Joint& j : p) { j.at.z += rise; j.at = j.at * b.size; }
		return p;
	}
	static void append(Mesh& m, const Mesh& s, const Joint& j, const std::function<Mat(Mat)>& as = nullptr)
	{
		for (int i = 0; i < kMatCount; ++i)
		{
			const MeshPart& q = s.part[size_t(i)]; if (q.v.empty()) continue;
			MeshPart& o = m[as ? as(Mat(i)) : Mat(i)]; const int base = int(o.v.size()); o.n.resize(o.v.size());
			for (size_t k = 0; k < q.v.size(); ++k) { o.v.push_back(j.at + j.turn.rotate(q.v[k])); o.n.push_back(j.turn.rotate(q.n[k])); o.uv.push_back(q.uv[2 * k]); o.uv.push_back(q.uv[2 * k + 1]); }
			if (!q.shade.empty() || !o.shade.empty()) { o.shade.resize(size_t(base)); for (size_t k = 0; k < q.v.size(); ++k) o.shade.push_back(q.shade.empty() ? 0 : q.shade[k]); }
			for (int k : q.idx) o.idx.push_back(base + k);
		}
	}
	/** The whole figure in one mesh, for people who stay where they are. */
	static Mesh figure(const Outfit& f, const Motion& g)
	{
		Mesh m; const Pose p = pose(f, g);
		for (int i = 0; i < kParts; ++i) append(m, part(f, i, .60), p[size_t(i)]); // seen across the quay, never up close
		return m;
	}
	/** Where this face has the 68 points of FaceScan. The jaw is left to fit(), which slides it along the outline. */
	static FaceScan::Dots features()
	{
		FaceScan::Dots d{};
		for (int i = 0; i < 5; ++i) { const double u = i / 4.0; d[size_t(21 - i)] = {lerpd(.013, .049, u), .0268 + .0055 * std::sin(u * 2.5) - .004 * u}; }
		for (int i = 0; i < 4; ++i) d[size_t(27 + i)] = {0, lerpd(.010, -.0225, i / 3.0)};
		for (int i = 0; i < 3; ++i) d[size_t(31 + i)] = {.0130 - .0065 * i, -.0315 - .0010 * i};
		d[36] = {.0435, .0085}; d[39] = {.0197, .0075}; d[37] = {.0365, .0121}; d[38] = {.0270, .0121}; d[40] = {.0270, .0052}; d[41] = {.0365, .0052};
		d[48] = {.0235, -.0565}; d[49] = {.0150, -.0512}; d[50] = {.0055, -.0488}; d[51] = {0, -.0500}; d[57] = {0, -.0660}; d[58] = {.0070, -.0655}; d[59] = {.0155, -.0628};
		d[60] = {.0205, -.0565}; d[61] = {.0070, -.0563}; d[62] = {0, -.0565}; d[66] = {0, -.0567}; d[67] = {.0070, -.0567};
		for (int i = 17; i < FaceScan::kPoints; ++i) { const int t = FaceScan::twin(i); if (t != i && d[size_t(i)].z != 0 && d[size_t(t)].z == 0) d[size_t(t)] = {-d[size_t(i)].y, d[size_t(i)].z}; }
		return d;
	}
	/** Height of the head's centre in its own part; features() is measured from there. */
	static double headCentre() { return kHeadUp; }
	/** Half the width of the bare face at a height above the head's centre, seen from the front. */
	static double faceSide(double z) { double w = 0; const double t = std::acos(clampd(z / .118, -1, 1)); for (int i = 0; i <= 24; ++i) w = std::max(w, face(t, kPi / 2 * i / 24).y); return w; }
	static FaceScan::Result fitScan(FaceScan& s) { return s.fit(features(), faceSide, -.112); }
	/** Goods for the shelves: a hat or a pair of shoes, standing on z = 0. */
	static Mesh goods(int option, int kind, int colour)
	{
		density() = .36; // stock on a shelf, dozens at a time
		Outfit f; Mesh m; f.pick[O::Hair] = O::Bald;
		if (option == O::Hat) { f.pick[O::Hat] = kind; f.pick[O::HatColour] = colour; Mesh h; hat(h, f); h.finish(); append(m, h, {Vec3(0, 0, -kHeadUp - .02), Quat()}); }
		else { f.pick[O::Shoes] = kind; f.pick[O::ShoesColour] = colour; for (int s = -1; s <= 1; s += 2) append(m, foot(f, s), {Vec3(0, .062 * s, kAnkle), Quat()}); }
		density() = 1; return m;
	}
};
} // namespace apex
