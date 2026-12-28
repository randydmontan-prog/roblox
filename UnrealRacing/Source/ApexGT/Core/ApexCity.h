// Original street architecture and furniture for Palmera Bay. Included by ApexMesh.h, after Mesh.
#pragma once

namespace apex
{
/** A wall seen from the street: u along it, z up, n out of it. u x z = n. */
struct WallFrame
{
	Vec3 o, u, n;
	WallFrame(const Vec3& origin, const Vec3& out) : o(origin), u(Vec3(0, 0, 1).cross(out)), n(out) {}
	Vec3 at(double a, double z, double d = 0) const { return o + u * a + Vec3(0, 0, z) + n * d; }
};

struct CityKit
{
	static Vec3 lerpv(const Vec3& a, const Vec3& b, double t) { return a + (b - a) * t; }
	/** Textured quad from the sign and shop atlas; v runs down the picture. Shade dims it. */
	static void picture(Mesh& m, const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, const double (&uv)[8], double shade)
	{
		MeshPart& p = m[Mat::Atlas];
		const int i = p.add(a, uv[0], uv[1]);
		p.add(b, uv[2], uv[3]); p.add(c, uv[4], uv[5]); p.add(d, uv[6], uv[7]);
		p.tri(i, i + 1, i + 2); p.tri(i, i + 2, i + 3);
		p.shade.insert(p.shade.end(), 4, shade);
	}
	/** Upright picture on a wall. The world is Y-right, so the picture's left is at the larger u. */
	static void poster(Mesh& m, const WallFrame& f, double u0, double u1, double z0, double z1, double d, double s0, double t0, double s1, double t1, double shade)
	{
		picture(m, f.at(u0, z0, d), f.at(u1, z0, d), f.at(u1, z1, d), f.at(u0, z1, d), {s1, t1, s0, t1, s0, t0, s1, t0}, shade);
	}
	/** Sponsor board: atlas signs side by side on a backing panel, one every 8 heights at most. */
	static void hoarding(Mesh& m, const WallFrame& f, double w, double z0, double z1, double d, int first)
	{
		static const int sponsor[8] = {9, 3, 12, 1, 2, 10, 4, 14}; // the shops that read well at speed
		const double h = z1 - z0; const int n = std::max(1, int(w / (h * 8) + .3)); const double each = w / n, sw = std::min(each * .97, h * 8);
		for (int i = 0; i < n; ++i)
		{
			const int s = sponsor[(first + i) & 7]; const double u = -w / 2 + each * (i + .5), zm = (z0 + z1) / 2, sh = sw / 8;
			poster(m, f, u - sw / 2, u + sw / 2, zm - sh / 2, zm + sh / 2, d, (s % 2) * .5 + .006, (s / 2) * .0625 + .005, (s % 2) * .5 + .494, (s / 2) * .0625 + .0575, .92);
		}
	}
	static void wall(Mesh& m, Mat k, const WallFrame& f, double u0, double u1, double z0, double z1, double d = 0)
	{
		if (u1 - u0 > 1e-3 && z1 - z0 > 1e-3) m.quad(k, f.at(u0, z0, d), f.at(u1, z0, d), f.at(u1, z1, d), f.at(u0, z1, d));
	}
	/** Block standing on a wall from depth d0 to d1; the hidden back face is left out. */
	static void block(Mesh& m, Mat k, const WallFrame& f, double u0, double u1, double z0, double z1, double d0, double d1)
	{
		wall(m, k, f, u0, u1, z0, z1, d1);
		m.quad(k, f.at(u0, z1, d1), f.at(u1, z1, d1), f.at(u1, z1, d0), f.at(u0, z1, d0));
		m.quad(k, f.at(u0, z0, d0), f.at(u1, z0, d0), f.at(u1, z0, d1), f.at(u0, z0, d1));
		m.quad(k, f.at(u1, z0, d1), f.at(u1, z0, d0), f.at(u1, z1, d0), f.at(u1, z1, d1));
		m.quad(k, f.at(u0, z0, d0), f.at(u0, z0, d1), f.at(u0, z1, d1), f.at(u0, z1, d0));
	}
	/** Thin moulding: only the faces that catch light, front plus top (or underside). */
	static void ledge(Mesh& m, Mat k, const WallFrame& f, double u0, double u1, double z0, double z1, double d, bool up)
	{
		wall(m, k, f, u0, u1, z0, z1, d);
		if (up) m.quad(k, f.at(u0, z1, d), f.at(u1, z1, d), f.at(u1, z1, 0), f.at(u0, z1, 0));
		else m.quad(k, f.at(u0, z0, 0), f.at(u1, z0, 0), f.at(u1, z0, d), f.at(u0, z0, d));
	}
	/** Slim upright or rail seen from the front: front and both edges. */
	static void bar(Mesh& m, Mat k, const WallFrame& f, double u0, double u1, double z0, double z1, double d0, double d1)
	{
		wall(m, k, f, u0, u1, z0, z1, d1);
		if (z1 - z0 > u1 - u0)
		{
			m.quad(k, f.at(u1, z0, d1), f.at(u1, z0, d0), f.at(u1, z1, d0), f.at(u1, z1, d1));
			m.quad(k, f.at(u0, z0, d0), f.at(u0, z0, d1), f.at(u0, z1, d1), f.at(u0, z1, d0));
			return;
		}
		m.quad(k, f.at(u0, z1, d1), f.at(u1, z1, d1), f.at(u1, z1, d0), f.at(u0, z1, d0));
		m.quad(k, f.at(u0, z0, d0), f.at(u1, z0, d0), f.at(u1, z0, d1), f.at(u0, z0, d1));
	}
	/** The four inner faces of an opening. */
	static void reveal(Mesh& m, Mat k, const WallFrame& f, double u0, double u1, double z0, double z1, double d0, double d1)
	{
		m.quad(k, f.at(u0, z0, d1), f.at(u0, z0, d0), f.at(u0, z1, d0), f.at(u0, z1, d1));
		m.quad(k, f.at(u1, z0, d0), f.at(u1, z0, d1), f.at(u1, z1, d1), f.at(u1, z1, d0));
		m.quad(k, f.at(u0, z0, d1), f.at(u1, z0, d1), f.at(u1, z0, d0), f.at(u0, z0, d0));
		m.quad(k, f.at(u0, z1, d0), f.at(u1, z1, d0), f.at(u1, z1, d1), f.at(u0, z1, d1));
	}
	/** Round bar along a polyline, with a radius at each point. */
	static void tube(Mesh& m, Mat k, const std::vector<Vec3>& c, const std::vector<double>& r, int seg)
	{
		MeshPart& p = m[k];
		const int base = int(p.v.size()), rows = int(c.size());
		Vec3 was = (c[1] - c[0]).norm();
		for (int i = 0; i < rows; ++i)
		{
			const Vec3 step = c[size_t(std::min(i + 1, rows - 1))] - c[size_t(std::max(i - 1, 0))];
			// Caps repeat a point and lips turn back on themselves: keep the ring facing the way it was.
			const Vec3 d = step.len() < 1e-9 ? was : step.dot(was) < 0 ? step.norm() * -1 : step.norm();
			was = d;
			const Vec3 x = (std::fabs(d.z) > .7 ? Vec3(1, 0, 0) - d * d.x : Vec3(0, 0, 1) - d * d.z).norm(), y = d.cross(x);
			for (int j = 0; j <= seg; ++j) { const double a = 2 * kPi * j / seg; p.add(c[size_t(i)] + (x * std::cos(a) + y * std::sin(a)) * r[size_t(i)], double(j) / seg, i); }
		}
		for (int i = 0; i + 1 < rows; ++i) for (int j = 0; j < seg; ++j)
		{
			const int q = base + i * (seg + 1) + j;
			p.tri(q, q + 1, q + seg + 1); p.tri(q + 1, q + seg + 2, q + seg + 1);
		}
	}
	/** Flat disc facing `n`. */
	static void disc(Mesh& m, Mat k, const Vec3& c, const Vec3& n, double r, int seg) { tube(m, k, {c - n * .0005, c}, {r, 0}, seg); }
	/** Upright round post, closed on top. */
	static void post(Mesh& m, Mat k, const Vec3& b, double r0, double r1, double h, int seg) { tube(m, k, {b, b + Vec3(0, 0, h), b + Vec3(0, 0, h)}, {r0, r1, 0}, seg); }

	/** Shop: a real room behind the opening, lined with a painted interior, plus door, riser, fascia and awning. */
	static void shop(Mesh& m, const WallFrame& f, double u0, double u1, double top, Rng& g)
	{
		const Mat trims[4] = {Mat::Interior, Mat::Carbon, Mat::Wood, Mat::BoardBlue};
		const Mat trim = trims[int(g.next01() * 4) & 3];
		const double z0 = .48, z1 = top - .95, front = -.32, back = -2.6;
		reveal(m, trim, f, u0, u1, 0, z1, 0, front);
		block(m, trim, f, u0, u1, 0, z0, front - .02, front + .12);
		const int k = int(g.next01() * 8) & 7;
		const double S = .25, cu = (k % 4) * S, cv = .5 + (k / 4) * S;
		const double x[2] = {70. / 512, 442. / 512}, y[2] = {90. / 512, 382. / 512}; // where the painted back wall sits
		const Vec3 out[4] = {f.at(u0, z0, front), f.at(u1, z0, front), f.at(u1, z1, front), f.at(u0, z1, front)};
		const Vec3 in[4] = {f.at(u0, z0, back), f.at(u1, z0, back), f.at(u1, z1, back), f.at(u0, z1, back)};
		const double ou[4][2] = {{1, 1}, {0, 1}, {0, 0}, {1, 0}}, iu[4][2] = {{x[1], y[1]}, {x[0], y[1]}, {x[0], y[0]}, {x[1], y[0]}};
		auto U = [&](double a) { return cu + S * a; }; auto V = [&](double a) { return cv + S * a; };
		picture(m, in[0], in[1], in[2], in[3], {U(iu[0][0]), V(iu[0][1]), U(iu[1][0]), V(iu[1][1]), U(iu[2][0]), V(iu[2][1]), U(iu[3][0]), V(iu[3][1])}, 0);
		for (int e = 0; e < 4; ++e)
			for (int q = 0; q < 3; ++q)
			{
				const int n = (e + 1) & 3; const double a = q / 3.0, b = (q + 1) / 3.0;
				auto L = [&](const double (*w)[2], int c, double s) { return lerpd(w[e][c], w[n][c], s); };
				picture(m, lerpv(out[e], out[n], a), lerpv(out[e], out[n], b), lerpv(in[e], in[n], b), lerpv(in[e], in[n], a),
						{U(L(ou, 0, a)), V(L(ou, 1, a)), U(L(ou, 0, b)), V(L(ou, 1, b)), U(L(iu, 0, b)), V(L(iu, 1, b)), U(L(iu, 0, a)), V(L(iu, 1, a))}, .12);
			}
		// Mullions, transom and a door with kick plate and handle.
		const double w = u1 - u0, door = u0 + w * (g.next01() < .5 ? .12 : .62);
		for (int i = 0, n = std::max(2, int(w / 2.1)); i <= n; ++i) { const double u = lerpd(u0, u1 - .07, double(i) / n); bar(m, trim, f, u, u + .07, z0, z1, front - .05, front + .06); }
		bar(m, trim, f, u0, u1, z1 - .62, z1 - .55, front - .05, front + .05);
		bar(m, trim, f, door, door + .10, 0, z1 - .6, front, front + .16); bar(m, trim, f, door + 1.0, door + 1.1, 0, z1 - .6, front, front + .16);
		bar(m, Mat::Steel, f, door + .14, door + .18, 1.0, 1.5, front + .1, front + .2);
		block(m, Mat::Steel, f, door + .1, door + 1.0, .02, .3, front + .1, front + .14);
		// Fascia sign with two small lamps over it.
		const int s = int(g.next01() * 16) & 15;
		const double sw = std::min(w * .94, 6.4), sh = sw / 8, mid = (u0 + u1) * .5, zs = z1 + .46;
		block(m, trim, f, u0 - .05, u1 + .05, z1, z1 + .93, 0, .13);
		poster(m, f, mid - sw * .5, mid + sw * .5, zs - sh * .5, zs + sh * .5, .145, (s % 2) * .5, (s / 2) * .0625, (s % 2) * .5 + .5, (s / 2) * .0625 + .0625, .15);
		for (int i = -1; i <= 1; i += 2)
		{
			bar(m, Mat::Interior, f, mid + i * sw * .34 - .02, mid + i * sw * .34 + .02, z1 + .93, z1 + 1.0, .1, .5);
			ledge(m, Mat::LampGlow, f, mid + i * sw * .34 - .09, mid + i * sw * .34 + .09, z1 + .9, z1 + .96, .52, false);
		}
		if (g.next01() < .45) // striped canvas awning
		{
			const Mat cloth[3] = {Mat::KerbRed, Mat::PastelMint, Mat::Seat}; const Mat c = cloth[int(g.next01() * 3) % 3];
			for (int i = 0, n = std::max(4, int(w / .42)); i < n; ++i)
			{
				const double a = lerpd(u0, u1, double(i) / n), b = lerpd(u0, u1, double(i + 1) / n); const Mat q = i & 1 ? Mat::PastelCream : c;
				m.quad(q, f.at(a, z1 - .45, 1.35), f.at(b, z1 - .45, 1.35), f.at(b, z1 + .02, .14), f.at(a, z1 + .02, .14));
				m.quad(q, f.at(a, z1 + .0, .14), f.at(b, z1 + .0, .14), f.at(b, z1 - .47, 1.35), f.at(a, z1 - .47, 1.35));
				wall(m, q, f, a, b, z1 - .66, z1 - .45, 1.35);
			}
		}
		else if (g.next01() < .5) // hanging sign, side-on to the street
		{
			const double u = u0 + .25; const Mat neon = g.next01() < .5 ? Mat::NeonPink : Mat::NeonCyan;
			block(m, Mat::Interior, f, u - .06, u + .06, z1 + 1.1, z1 + 2.3, .25, 1.15);
			block(m, neon, f, u - .075, u + .075, z1 + 1.16, z1 + 1.2, .3, 1.1); block(m, neon, f, u - .075, u + .075, z1 + 2.2, z1 + 2.24, .3, 1.1);
		}
	}

	/** Upper-storey window in a real recess: glass, frame, sill and lintel. */
	static void window(Mesh& m, Mat skin, Mat trim, const WallFrame& f, double u0, double u1, double z0, double z1, double deep, Rng& g)
	{
		reveal(m, skin, f, u0, u1, z0, z1, 0, -deep);
		if (g.next01() < .34)
		{
			const int k = int(g.next01() * 8) & 7; const double a = g.range(.0, .1);
			poster(m, f, u0, u1, z0, z1, -deep, (k % 4) * .25 + a, .5 + (k / 4) * .25 + .01, (k % 4) * .25 + a + .13, .5 + (k / 4) * .25 + .16, g.range(.2, .7));
		}
		else wall(m, Mat::Window, f, u0, u1, z0, z1, -deep);
		const double mid = (u0 + u1) * .5, e = -deep + .035;
		wall(m, trim, f, mid - .035, mid + .035, z0, z1, e); wall(m, trim, f, u0, u1, lerpd(z0, z1, .56), lerpd(z0, z1, .56) + .07, e);
		wall(m, trim, f, u0, u1, z1 - .07, z1, e);
		ledge(m, Mat::Stone, f, u0 - .10, u1 + .10, z0 - .12, z0, .13, true);
	}

	/**
	 * Street building, w wide and d deep, its front on `f` (origin at the middle of the pavement line).
	 * style: 0 brick walk-up, 1 cut stone, 2 streamlined stucco with balconies, 3 post-war concrete frame.
	 */
	static void house(Mesh& m, const WallFrame& f, double w, double d, int floors, int style, Rng& g)
	{
		const Mat stucco[3] = {Mat::PastelCream, Mat::PastelPink, Mat::PastelMint};
		const Mat skin = style == 0 ? Mat::Brick : style == 1 ? Mat::Stone : style == 2 ? stucco[int(g.next01() * 3) % 3] : Mat::Concrete;
		const Mat trim = style == 3 || g.next01() < .5 ? Mat::Interior : Mat::Building;
		const double H0 = 4.5, fh = style == 3 ? 3.5 : 3.3, H = H0 + floors * fh, h = w * .5, zb = -4;
		const int bays = std::max(2, int(w / (style == 3 ? 3.6 : 2.7) + .5));
		const double bw = w / bays, ww = bw * (style == 3 ? .80 : style == 2 ? .58 : .46), wh = style == 3 ? 2.0 : 1.85, sill = .8, deep = style == 3 ? .42 : .24;
		// Ground floor: stone piers with shops between them.
		const int shops = std::max(1, int(w / 7.0 + .4)); const double sw = w / shops, pier = .42;
		for (int i = 0; i < shops; ++i) shop(m, f, -h + i * sw + pier, -h + (i + 1) * sw - pier, H0 - .15, g);
		wall(m, Mat::Stone, f, -h, h, zb, 0);
		for (int i = 0; i <= shops; ++i)
		{
			const double u = -h + i * sw, a = std::max(-h, u - pier), b = std::min(h, u + pier);
			wall(m, Mat::Stone, f, a, b, 0, H0);
			block(m, Mat::Stone, f, a, b, 0, .55, 0, .10); block(m, Mat::Stone, f, a, b, H0 - .55, H0 - .3, 0, .16);
		}
		wall(m, skin, f, -h, h, H0 - 1.1, H0);
		block(m, Mat::Stone, f, -h, h, H0 - .1, H0 + .22, 0, .30);
		// Upper floors: piers run full height, spandrels fill between windows.
		for (int b = 0; b <= bays; ++b) wall(m, skin, f, b ? -h + b * bw - (bw - ww) * .5 : -h, b < bays ? -h + b * bw + (bw - ww) * .5 : h, H0, H);
		const bool escape = style == 0 && floors >= 3 && g.next01() < .6; const int eb = int(g.next01() * (bays - 1));
		for (int b = 0; b < bays; ++b)
		{
			const double u0 = -h + b * bw + (bw - ww) * .5, u1 = u0 + ww;
			double z = H0;
			for (int k = 0; k < floors; ++k)
			{
				const double z0 = H0 + k * fh + sill, z1 = z0 + wh;
				wall(m, skin, f, u0, u1, z, z0); z = z1;
				window(m, skin, trim, f, u0, u1, z0, z1, deep, g);
				if (style < 2) ledge(m, Mat::Stone, f, u0 - .12, u1 + .12, z1, z1 + .26, .07, false);
				if (style != 2 && !(escape && (b == eb || b == eb + 1)) && g.next01() < .08) // air conditioner
				{
					const double c = (u0 + u1) * .5;
					block(m, Mat::Building, f, c - .36, c + .36, z0, z0 + .46, -deep, .34);
					for (int q = 0; q < 3; ++q) wall(m, Mat::Interior, f, c - .3, c + .3, z0 + .08 + q * .12, z0 + .13 + q * .12, .345);
				}
				if (style == 2 && b % 2 == 0 && k > 0) // balcony with rounded rails
				{
					block(m, Mat::Building, f, u0 - .45, u1 + .45, z0 - .75, z0 - .6, 0, 1.15);
					for (double r : {.15, .45, .75}) bar(m, Mat::Steel, f, u0 - .45, u1 + .45, z0 - .5 + r, z0 - .46 + r, 1.08, 1.12);
					for (int q = 0; q < 4; ++q) { const double u = lerpd(u0 - .45, u1 + .41, q / 3.0); bar(m, Mat::Steel, f, u, u + .04, z0 - .6, z0 + .33, 1.08, 1.12); }
				}
			}
			wall(m, skin, f, u0, u1, z, H);
		}
		for (int k = 1; k < floors; ++k) // floor lines
			if (style == 3) block(m, Mat::Concrete, f, -h, h, H0 + k * fh - .16, H0 + k * fh + .16, 0, .14);
			else if (style == 2) block(m, Mat::Building, f, -h, h, H0 + k * fh - .02, H0 + k * fh + .10, 0, .42);
			else if (style == 1 && k % 2) block(m, Mat::Stone, f, -h, h, H0 + k * fh - .1, H0 + k * fh + .12, 0, .16);
		if (style == 3) for (int b = 0; b <= bays; ++b) { const double u = clampd(-h + b * bw, -h + .16, h - .16); bar(m, Mat::Concrete, f, u - .16, u + .16, H0, H, 0, .30); }
		if (escape)
		{
			const double u0 = -h + eb * bw + bw * .15, u1 = u0 + bw * 1.7;
			for (int k = 0; k < floors; ++k)
			{
				const double z = H0 + k * fh + .35;
				block(m, Mat::Interior, f, u0, u1, z, z + .06, .05, 1.1);
				for (double r : {.5, .95}) bar(m, Mat::Interior, f, u0, u1, z + r, z + r + .04, 1.06, 1.1);
				for (int q = 0; q <= 5; ++q) { const double u = lerpd(u0, u1 - .03, q / 5.0); bar(m, Mat::Interior, f, u, u + .03, z, z + .95, 1.07, 1.1); }
				if (k + 1 < floors) for (int q = 0; q < 7; ++q) { const double e = (q + .5) / 7, u = lerpd(u0 + .3, u1 - .3, k & 1 ? 1 - e : e); bar(m, Mat::Interior, f, u - .14, u + .14, z + e * fh, z + e * fh + .04, .35, .95); }
			}
		}
		// Cornice in steps, parapet, then the roof.
		const Mat top = style == 0 || style == 1 ? Mat::Stone : style == 2 ? Mat::Building : Mat::Concrete;
		block(m, top, f, -h - .05, h + .05, H - .10, H + .15, 0, .22); block(m, top, f, -h - .05, h + .05, H + .15, H + .42, 0, style < 2 ? .55 : .30);
		if (style < 2) for (int q = 0, n = int(w / 1.3); q < n; ++q) { const double u = lerpd(-h + .2, h - .4, double(q) / (n - 1)); block(m, top, f, u, u + .24, H - .35, H + .15, 0, .42); }
		block(m, skin, f, -h, h, H + .42, H + 1.2, -.3, .02); block(m, top, f, -h, h, H + 1.2, H + 1.32, -.36, .08);
		// Sides and back: plain walls with flat windows, seen over lower neighbours and down side streets.
		const Vec3 Z(0, 0, 1);
		const WallFrame side[3] = {{f.at(h, 0, -d * .5), f.u}, {f.at(-h, 0, -d * .5), f.u * -1}, {f.at(0, 0, -d), f.n * -1}};
		const Mat blind = style == 1 ? Mat::Brick : skin;
		for (int e = 0; e < 3; ++e)
		{
			const double r = e == 2 ? h : d * .5;
			wall(m, blind, side[e], -r, r, zb, H + 1.2);
			for (int k = e == 2 ? floors : 0; k < floors; ++k) for (int q = -1; q <= 1; ++q) // nobody sees the back
			{
				const double u = q * r * .6, z0 = H0 + k * fh + sill;
				if (g.next01() < .29) continue;
				wall(m, trim, side[e], u - .68, u + .68, z0 - .02, z0 + 1.78, .02);
				if (g.next01() < .2)
				{
					const int c = int(g.next01() * 8) & 7;
					poster(m, side[e], u - .58, u + .58, z0 + .06, z0 + 1.7, .03, (c % 4) * .25 + .03, .5 + (c / 4) * .25 + .01, (c % 4) * .25 + .15, .5 + (c / 4) * .25 + .16, .4);
				}
				else wall(m, Mat::Window, side[e], u - .58, u + .58, z0 + .06, z0 + 1.7, .03);
				if (style < 2) wall(m, trim, side[e], u - .58, u + .58, z0 + .90, z0 + .97, .04); // sash bar
				wall(m, Mat::Stone, side[e], u - .78, u + .78, z0 - .16, z0 - .02, .08);
			}
			if (e == 2) continue;
			// Returns of the street front, string courses, a coping and a rainwater pipe.
			const double c0 = e ? r - .7 : -r, c1 = e ? r : -r + .7;
			bar(m, top, side[e], c0, c1, H0 + .2, H + 1.08, 0, .06);
			ledge(m, top, side[e], -r, r, H0 - .1, H0 + .2, .08, true);
			ledge(m, top, side[e], -r, r, H + 1.08, H + 1.32, .10, true);
			for (int k = 2; k < floors; k += 3) ledge(m, top, side[e], -r, r, H0 + k * fh - .1, H0 + k * fh + .08, .05, true);
			bar(m, Mat::Interior, side[e], r * .3, r * .3 + .11, .1, H + .3, 0, .13);
		}
		const Vec3 mid = f.at(0, H, -d * .5);
		m.box(Mat::Patch, mid + Z * .2, f.u, Z.cross(f.u), Z, {h, d * .5, .2});
		for (int k = 0, n = 2 + int(g.next01() * 3); k < n; ++k)
		{
			const Vec3 c = f.at(g.range(-h + 1.5, h - 1.5), H + .4, -g.range(2.5, d - 2));
			m.box(Mat::Steel, c + Z * .7, f.u, Z.cross(f.u), Z, {g.range(.5, 1.1), g.range(.5, .9), .7});
		}
		if (style != 2 && g.next01() < .4) // timber water tank on legs
		{
			const Vec3 c = f.at(g.range(-h + 2.2, h - 2.2), H + .4, -d * .45);
			for (int k = 0; k < 4; ++k) m.box(Mat::Steel, c + Vec3(k & 1 ? .9 : -.9, k & 2 ? .9 : -.9, 1.1), {.07, .07, 1.1});
			post(m, Mat::Wood, c + Z * 2.2, 1.5, 1.45, 2.6, 14); tube(m, Mat::Interior, {c + Z * 4.8, c + Z * 5.7}, {1.65, .05}, 14);
			for (double q : {.5, 1.3, 2.1}) tube(m, Mat::Interior, {c + Z * (2.2 + q), c + Z * (2.27 + q)}, {1.52, 1.52}, 14);
		}
	}

	// Street furniture: `o` on the pavement, f along the street, r away from the road.
	static void hydrant(Mesh& m, const Vec3& o, const Vec3& f, const Vec3& r)
	{
		tube(m, Mat::BoardYellow, {o, o + Vec3(0, 0, .06), o + Vec3(0, 0, .07), o + Vec3(0, 0, .55), o + Vec3(0, 0, .58), o + Vec3(0, 0, .64), o + Vec3(0, 0, .76), o + Vec3(0, 0, .80)}, {.17, .17, .11, .11, .15, .15, .09, 0}, 10);
		tube(m, Mat::BoardYellow, {o - f * .22 + Vec3(0, 0, .43), o + f * .22 + Vec3(0, 0, .43)}, {.055, .055}, 8);
		m.box(Mat::Steel, o + Vec3(0, 0, .43), f, r, Vec3(0, 0, 1), {.235, .04, .04});
	}
	static void bench(Mesh& m, const Vec3& o, const Vec3& f, const Vec3& r)
	{
		const Vec3 Z(0, 0, 1), y = Z.cross(f); const double q = y.dot(r);
		for (int k = 0; k < 4; ++k) m.box(Mat::Wood, o + r * (.05 + .12 * k) + Z * .45, f, y, Z, {.9, .05, .02});
		for (int k = 0; k < 3; ++k) m.box(Mat::Wood, o + r * (-.03 - .02 * k) + Z * (.58 + .13 * k), f, y, Z, {.9, .015, .05});
		for (int k = -1; k <= 1; k += 2) { m.box(Mat::Interior, o + f * (.75 * k) + r * .22 + Z * .22, f, y, Z, {.03, .24, .22}); m.box(Mat::Interior, o + f * (.75 * k) + y * (q * -.05) + Z * .62, f, y, Z, {.03, .02, .3}); }
	}
	static void bin(Mesh& m, const Vec3& o)
	{
		tube(m, Mat::Interior, {o, o + Vec3(0, 0, .85), o + Vec3(0, 0, .86), o + Vec3(0, 0, .94), o + Vec3(0, 0, .95)}, {.25, .30, .33, .33, .18}, 12);
		tube(m, Mat::Steel, {o + Vec3(0, 0, .60), o + Vec3(0, 0, .66)}, {.30, .305}, 12);
	}
	static void planter(Mesh& m, const Vec3& o, const Vec3& f, Rng& g)
	{
		const Vec3 Z(0, 0, 1), y = Z.cross(f);
		m.box(Mat::Stone, o + Z * .26, f, y, Z, {.85, .38, .26}); m.box(Mat::Dirt, o + Z * .5, f, y, Z, {.78, .31, .04});
		MeshPart& p = m[Mat::Foliage];
		for (int k = 0; k < 24; ++k)
		{
			const Vec3 b = o + f * g.range(-.7, .7) + y * g.range(-.26, .26) + Z * .52; const double a = g.range(0, 2 * kPi), h = g.range(.25, .6);
			const Vec3 d(std::cos(a), std::sin(a), 0), s(-d.y, d.x, 0), tip = b + d * (h * .5) + Z * h, mid = b + d * (h * .2) + Z * (h * .6);
			for (int face = 0; face < 2; ++face) { const int i = p.add(b, 0, 0); p.add(mid + s * .06, 0, 0); p.add(tip, 0, 0); p.add(mid - s * .06, 0, 0); face ? (p.tri(i, i + 1, i + 2), p.tri(i, i + 2, i + 3)) : (p.tri(i, i + 2, i + 1), p.tri(i, i + 3, i + 2)); }
		}
	}
	static void newsBox(Mesh& m, const Vec3& o, const Vec3& r, Mat k)
	{
		const Vec3 Z(0, 0, 1); const WallFrame f(o, r);
		m.box(k, o + Z * .75, f.u, Z.cross(f.u), Z, {.24, .20, .36}); m.box(Mat::Interior, o + Z * .2, f.u, Z.cross(f.u), Z, {.05, .05, .2}); m.box(Mat::Interior, o + Z * .02, f.u, Z.cross(f.u), Z, {.2, .18, .02});
		wall(m, Mat::Window, f, -.18, .18, .74, 1.04, .205); block(m, Mat::Steel, f, -.12, .12, .64, .68, .2, .24);
	}
	static void cafe(Mesh& m, const Vec3& o, const Vec3& f, const Vec3& r, Mat cloth)
	{
		const Vec3 Z(0, 0, 1);
		post(m, Mat::Steel, o, .03, .03, 2.5, 8); tube(m, Mat::Building, {o + Z * .72, o + Z * .75, o + Z * .75}, {.42, .42, 0}, 16); post(m, Mat::Interior, o, .24, .22, .03, 12);
		tube(m, cloth, {o + Z * 2.08, o + Z * 2.55}, {1.35, .05}, 8); tube(m, cloth, {o + Z * 2.54, o + Z * 2.06}, {.05, 1.34}, 8);
		for (int k = -1; k <= 1; k += 2)
		{
			const Vec3 c = o + f * (.75 * k) + r * .1;
			tube(m, Mat::Wood, {c + Z * .44, c + Z * .47, c + Z * .47}, {.2, .2, 0}, 10);
			for (int q = 0; q < 4; ++q) { const double a = kPi * (.25 + .5 * q); tube(m, Mat::Interior, {c + Vec3(std::cos(a) * .22, std::sin(a) * .22, 0), c + Vec3(std::cos(a) * .14, std::sin(a) * .14, .44)}, {.014, .014}, 5); }
			tube(m, Mat::Wood, {c + f * (.2 * k) - r * .16 + Z * .47, c + f * (.24 * k) - r * .16 + Z * .86, c + f * (.24 * k) + r * .16 + Z * .86, c + f * (.2 * k) + r * .16 + Z * .47}, {.018, .018, .018, .018}, 6);
		}
	}
	/** Glass-roofed tram-style shelter with a lit panel at one end. */
	static void shelter(Mesh& m, const Vec3& o, const Vec3& f, const Vec3& r, Rng& g)
	{
		const Vec3 Z(0, 0, 1), y = Z.cross(f);
		for (int k = -1; k <= 1; ++k) { m.box(Mat::Interior, o + f * (1.9 * k) + r * .7 + Z * 1.25, f, y, Z, {.04, .04, 1.25}); m.box(Mat::Interior, o + f * (1.9 * k) + Z * 2.47, f, y, Z, {.03, .8, .04}); }
		m.box(Mat::Steel, o + Z * 2.55, f, y, Z, {2.2, .95, .035}); m.box(Mat::LampGlow, o + Z * 2.49, f, y, Z, {1.7, .05, .02});
		for (int k = -1; k <= 1; k += 2) for (double z : {.35, 1.9}) m.box(Mat::Interior, o + f * (.95 * k) + r * .7 + Z * z, f, y, Z, {.95, .02, .025});
		bench(m, o + r * .1 + Z * .02, f, r);
		const Vec3 p = o + f * 1.95; m.box(Mat::Interior, p + Z * 1.2, f, y, Z, {.07, .62, .95});
		const int k = int(g.next01() * 8) & 7; const double u = (k % 4) * .25, v = .5 + (k / 4) * .25;
		for (int e = -1; e <= 1; e += 2) poster(m, WallFrame(p, f * double(e)), -.52, .52, .35, 2.05, .075, u + .05, v + .02, u + .2, v + .24, .1);
	}
};
}
