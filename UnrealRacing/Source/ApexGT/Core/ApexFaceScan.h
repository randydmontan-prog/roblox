// A player's own face: 68 points found on a front-on photo reshape the avatar's head and lay the photo over it.
#pragma once

#include "ApexMesh.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

namespace apex
{
/** Smooth push of a plane through given points, fading out away from them. Kept as a grid, so it is cheap per vertex. */
class FaceWarp
{
public:
	struct Pin { double y, z, dy, dz; };
	void fit(const std::vector<Pin>& pin, double reach, double soft)
	{
		grid.clear(); const size_t n = pin.size(); if (n == 0 || n > 4 * 68) return;
		std::vector<std::vector<double>> a(n, std::vector<double>(n + 2));
		auto bump = [reach](double y, double z) { return std::exp(-(y * y + z * z) / (reach * reach)); };
		for (size_t i = 0; i < n; ++i) { for (size_t j = 0; j < n; ++j) a[i][j] = bump(pin[i].y - pin[j].y, pin[i].z - pin[j].z) + (i == j ? soft : 0); a[i][n] = pin[i].dy; a[i][n + 1] = pin[i].dz; }
		for (size_t c = 0; c < n; ++c)
		{
			size_t best = c; for (size_t i = c + 1; i < n; ++i) if (std::fabs(a[i][c]) > std::fabs(a[best][c])) best = i;
			std::swap(a[c], a[best]);
			for (size_t i = 0; i < n; ++i) if (i != c) { const double f = a[i][c] / a[c][c]; for (size_t j = c; j < n + 2; ++j) a[i][j] -= f * a[c][j]; }
		}
		grid.assign(size_t(kY * kZ), {0, 0});
		for (int iz = 0; iz < kZ; ++iz) for (int iy = 0; iy < kY; ++iy)
		{
			std::array<double, 2> sum = {0, 0};
			for (size_t i = 0; i < n; ++i) { const double g = bump(yAt(iy) - pin[i].y, zAt(iz) - pin[i].z) / a[i][i]; sum[0] += g * a[i][n]; sum[1] += g * a[i][n + 1]; }
			grid[size_t(iz * kY + iy)] = sum;
		}
	}
	std::array<double, 2> at(double y, double z) const
	{
		if (grid.empty()) return {0, 0};
		const double fy = clampd((y + kSpanY) / (2 * kSpanY) * (kY - 1), 0, kY - 1.001), fz = clampd((z + kSpanZ) / (2 * kSpanZ) * (kZ - 1), 0, kZ - 1.001); const int iy = int(fy), iz = int(fz); const double u = fy - iy, v = fz - iz;
		std::array<double, 2> out;
		for (size_t k = 0; k < 2; ++k) out[k] = (cell(iy, iz)[k] * (1 - u) + cell(iy + 1, iz)[k] * u) * (1 - v) + (cell(iy, iz + 1)[k] * (1 - u) + cell(iy + 1, iz + 1)[k] * u) * v;
		return out;
	}

private:
	static constexpr int kY = 97, kZ = 129;
	static constexpr double kSpanY = .12, kSpanZ = .16;
	static double yAt(int i) { return -kSpanY + 2 * kSpanY * i / (kY - 1); }
	static double zAt(int i) { return -kSpanZ + 2 * kSpanZ * i / (kZ - 1); }
	const std::array<double, 2>& cell(int iy, int iz) const { return grid[size_t(iz * kY + iy)]; }
	std::vector<std::array<double, 2>> grid;
};

/**
 * Points follow the common 68-point layout: 0-16 jaw from the image's left, 17-26 brows, 27-35 nose, 36-47 eyes, 48-67 mouth.
 * They are fractions of a square, unmirrored photo, y down. Head coordinates here are y to the person's right and z up from the head's centre, metres.
 */
struct FaceScan
{
	static constexpr int kPoints = 68;
	static constexpr double kEyeUp = .009, kEyeGap = .063; // where the avatar's eyes are
	enum Result { Good, Unreadable, Turned };
	struct Dot { double y = 0, z = 0; };
	using Dots = std::array<Dot, kPoints>;

	bool on = false;
	int tone = 0xC89878;              // skin colour of the photo, for everything the photo does not cover
	std::array<double, 2 * kPoints> photo{}; // x, y of each point

	/** The same feature on the other side of the face. */
	static int twin(int i)
	{
		if (i <= 16) return 16 - i;
		if (i <= 26) return 43 - i;
		if (i <= 30) return i;
		if (i <= 35) return 66 - i;
		static const int eye[] = {45, 44, 43, 42, 47, 46, 39, 38, 37, 36, 41, 40}, mouth[] = {54, 53, 52, 51, 50, 49, 48, 59, 58, 57, 56, 55, 64, 63, 62, 61, 60, 67, 66, 65};
		return i <= 47 ? eye[i - 36] : mouth[i - 48];
	}

	/** Reads the points against the avatar's own features. `side` is the half width of its face at a height, `chin` its lowest point. */
	Result fit(const Dots& own, const std::function<double(double)>& side, double chin)
	{
		on = false;
		for (double v : photo) if (!std::isfinite(v) || v < -1 || v > 2) return Unreadable;
		auto mean = [this](int a, int b, int k) { double s = 0; for (int i = a; i <= b; ++i) s += photo[size_t(2 * i + k)]; return s / (b - a + 1); };
		const double rx = mean(36, 41, 0), ry = mean(36, 41, 1), lx = mean(42, 47, 0), ly = mean(42, 47, 1), gap = std::hypot(lx - rx, ly - ry);
		if (gap < .04 || lx <= rx) return Unreadable;
		scale = kEyeGap / gap; midX = (rx + lx) / 2; midY = (ry + ly) / 2; cs = (lx - rx) / gap; sn = (ly - ry) / gap;
		for (int i = 0; i < kPoints; ++i) seen[size_t(i)] = toHead(photo[size_t(2 * i)], photo[size_t(2 * i + 1)]);
		if (seen[8].z > seen[57].z || seen[57].z > seen[30].z || seen[30].z > kEyeUp || seen[0].y < .035 || seen[16].y > -.035) return Unreadable;
		const double right = seen[0].y - seen[30].y, left = seen[30].y - seen[16].y;
		if (std::min(right, left) < .56 * std::max(right, left)) return Turned;

		// Shape: both halves averaged, which also takes out a slight turn of the head.
		Dots even; for (int i = 0; i < kPoints; ++i) { const Dot &a = seen[size_t(i)], &b = seen[size_t(twin(i))]; even[size_t(i)] = {(a.y - b.y) / 2, (a.z + b.z) / 2}; }
		Dots base = own; const double drop = (chin - kEyeUp) / (std::min(even[8].z, -.05) - kEyeUp);
		for (int i = 0; i <= 16; ++i) { const double z = kEyeUp + (even[size_t(i)].z - kEyeUp) * drop; base[size_t(i)] = {i == 8 ? 0 : (i < 8 ? 1 : -1) * side(std::max(z, chin + .003)) * .985, z}; }
		std::vector<FaceWarp::Pin> pin;
		for (int i = 0; i < kPoints; ++i)
		{
			if (i == 37 || i == 38 || i == 40 || i == 41 || i == 43 || i == 44 || i == 46 || i == 47 || i >= 60) continue; // keep the eyeballs round, and the mouth shut
			double dy = even[size_t(i)].y - base[size_t(i)].y, dz = even[size_t(i)].z - base[size_t(i)].z; const double size = std::hypot(dy, dz), most = i <= 16 ? .020 : .010, f = size > most ? most / size : 1;
			pin.push_back({base[size_t(i)].y, base[size_t(i)].z, dy * f, dz * f});
		}
		shape.fit(pin, .030, .05);
		// Photo: whatever the shape did not take up is taken up by sliding the picture.
		pin.clear();
		for (int i = 0; i < kPoints; ++i) { const Dot& b = base[size_t(i)]; const auto d = shape.at(b.y, b.z); const double y = b.y + d[0], z = b.z + d[1]; pin.push_back({y, z, seen[size_t(i)].y - y, seen[size_t(i)].z - z}); }
		slide.fit(pin, .026, .004);
		on = true; return Good;
	}

	/** Where a point on the front of the standard head goes when it is reshaped. */
	Dot reshaped(double y, double z) const { const auto d = shape.at(y, z); return {y + d[0], z + d[1]}; }
	/** Where a point of the reshaped head is in the photo. */
	std::array<double, 2> photoAt(double y, double z) const { const auto d = slide.at(y, z); return toPhoto(y + d[0], z + d[1]); }

	/** Reshapes a finished head mesh. `up` is the height of the head's centre. Skin and lips also get their place in the photo as UVs. */
	void apply(Mesh& m, double up) const
	{
		if (!on) return;
		for (int k = 0; k < kMatCount; ++k)
		{
			MeshPart& p = m.part[k]; const bool covered = Mat(k) == Mat::Skin || Mat(k) == Mat::Lip;
			for (size_t i = 0; i < p.v.size(); ++i)
			{
				Vec3& v = p.v[i]; const double w = ease(-.055, .015, v.x), z = v.z - up, h = .001;
				if (w > 0)
				{
					const auto d = shape.at(v.y, z), dy1 = shape.at(v.y + h, z), dy0 = shape.at(v.y - h, z), dz1 = shape.at(v.y, z + h), dz0 = shape.at(v.y, z - h);
					const double a = 1 + w * (dy1[0] - dy0[0]) / (2 * h), b = w * (dz1[0] - dz0[0]) / (2 * h), c = w * (dy1[1] - dy0[1]) / (2 * h), e = 1 + w * (dz1[1] - dz0[1]) / (2 * h), det = a * e - b * c;
					Vec3& n = p.n[i]; if (det > .2) n = Vec3(n.x, (e * n.y - c * n.z) / det, (a * n.z - b * n.y) / det).norm();
					v.y += w * d[0]; v.z += w * d[1];
				}
				if (!covered) continue;
				std::array<double, 2> q = photoAt(v.y, v.z - up);
				if (v.x < .0) q = {v.y > 0 ? .01 : .99, v.z > up - .05 ? .01 : .99}; // behind the face: plain skin at the photo's corners
				p.uv[2 * i] = clampd(q[0], .01, .99); p.uv[2 * i + 1] = clampd(q[1], .01, .99);
			}
		}
	}

	/** Edge of the part of the photo worth using: along the jaw, then over the forehead below the hairline. x, y pairs. */
	std::vector<double> outline() const
	{
		std::vector<double> out; auto add = [&](Dot d) { const auto q = toPhoto(d.y, d.z); out.push_back(q[0]); out.push_back(q[1]); };
		const Dot mid = {(seen[0].y + seen[16].y) / 2, -.03};
		for (int i = 0; i <= 16; ++i) add({mid.y + (seen[size_t(i)].y - mid.y) * .90, mid.z + (seen[size_t(i)].z - mid.z) * .95});
		double brow = 0; for (int i = 17; i <= 26; ++i) brow = std::max(brow, seen[size_t(i)].z);
		for (int i = 1; i < 16; ++i) { const double a = kPi * i / 16; add({mid.y - (seen[0].y - seen[16].y) / 2 * .88 * std::cos(a), kEyeUp + (brow + .016 - kEyeUp) * std::pow(std::sin(a), .5)}); }
		return out;
	}

	/** First lines of a .face file; the photo follows as base64 JPEG. */
	std::string write() const
	{
		char b[48]; std::snprintf(b, sizeof b, "NEONFACE 1\n%06X\n", unsigned(tone)); std::string s = b;
		for (double v : photo) { std::snprintf(b, sizeof b, "%.5f ", v); s += b; }
		return s + "\n";
	}
	/** Reads those lines back. Returns where the photo starts, or 0 if this is not such a file. */
	size_t read(const std::string& s)
	{
		if (s.compare(0, 11, "NEONFACE 1\n") != 0) return 0;
		char* end = nullptr; const char* at = s.c_str() + 11; const long colour = std::strtol(at, &end, 16);
		if (end == at || colour < 0 || colour > 0xFFFFFF) return 0;
		tone = int(colour);
		for (double& v : photo) { at = end; v = std::strtod(at, &end); if (end == at) return 0; }
		while (*end == ' ' || *end == '\r' || *end == '\n') ++end;
		return size_t(end - s.c_str());
	}

private:
	static double ease(double a, double b, double x) { const double t = saturate((x - a) / (b - a)); return t * t * (3 - 2 * t); }
	Dot toHead(double x, double y) const { const double dx = x - midX, dy = y - midY; return {-(dx * cs + dy * sn) * scale, kEyeUp - (dy * cs - dx * sn) * scale}; }
	std::array<double, 2> toPhoto(double y, double z) const { const double a = -y / scale, b = (kEyeUp - z) / scale; return {midX + a * cs - b * sn, midY + a * sn + b * cs}; }
	double scale = 1, midX = .5, midY = .4, cs = 1, sn = 0;
	Dots seen{};
	FaceWarp shape, slide;
};
} // namespace apex
