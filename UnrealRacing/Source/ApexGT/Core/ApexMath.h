// Engine-agnostic maths. SI units. X forward, Y right, Z up (same handedness and
// component formulas as Unreal, so vectors and quaternions convert 1:1).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace apex
{
constexpr double kPi = 3.14159265358979323846;
constexpr double kGravity = 9.81;

inline double clampd(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline double lerpd(double a, double b, double t) { return a + (b - a) * t; }
inline double saturate(double v) { return clampd(v, 0.0, 1.0); }
inline double smooth01(double t) { t = saturate(t); return t * t * (3.0 - 2.0 * t); }
inline double signd(double v) { return v < 0.0 ? -1.0 : 1.0; }

struct Vec3
{
	double x = 0, y = 0, z = 0;
	Vec3() = default;
	Vec3(double ix, double iy, double iz) : x(ix), y(iy), z(iz) {}
	Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
	Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
	Vec3 operator*(double s) const { return {x * s, y * s, z * s}; }
	Vec3 operator-() const { return {-x, -y, -z}; }
	Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
	double dot(const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }
	Vec3 cross(const Vec3& o) const { return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x}; }
	double len() const { return std::sqrt(dot(*this)); }
	Vec3 norm() const { const double l = len(); return l > 1e-12 ? *this * (1.0 / l) : Vec3(0, 0, 0); }
};

struct Quat
{
	double x = 0, y = 0, z = 0, w = 1;
	Quat() = default;
	Quat(double ix, double iy, double iz, double iw) : x(ix), y(iy), z(iz), w(iw) {}
	static Quat axisAngle(const Vec3& axis, double a)
	{
		const Vec3 n = axis.norm();
		const double s = std::sin(a * 0.5);
		return {n.x * s, n.y * s, n.z * s, std::cos(a * 0.5)};
	}
	Quat operator*(const Quat& o) const
	{
		return {w * o.x + x * o.w + y * o.z - z * o.y,
				w * o.y - x * o.z + y * o.w + z * o.x,
				w * o.z + x * o.y - y * o.x + z * o.w,
				w * o.w - x * o.x - y * o.y - z * o.z};
	}
	Vec3 rotate(const Vec3& v) const
	{
		const Vec3 q(x, y, z);
		const Vec3 t = q.cross(v) * 2.0;
		return v + t * w + q.cross(t);
	}
	Vec3 unrotate(const Vec3& v) const { return Quat(-x, -y, -z, w).rotate(v); }
	void normalize()
	{
		const double l = std::sqrt(x * x + y * y + z * z + w * w);
		x /= l; y /= l; z /= l; w /= l;
	}
	/** Builds the rotation whose local X is `fwd` (projected) and local Z is `up`. */
	static Quat fromFrame(const Vec3& fwd, const Vec3& upIn)
	{
		const Vec3 u = upIn.norm();
		const Vec3 f = (fwd - u * fwd.dot(u)).norm();
		const Vec3 zAxis(0, 0, 1);
		const Vec3 ax = zAxis.cross(u);
		Quat tilt;
		if (ax.len() > 1e-9) tilt = axisAngle(ax, std::atan2(ax.len(), zAxis.dot(u)));
		const Vec3 lf = tilt.unrotate(f);
		Quat q = tilt * axisAngle(zAxis, std::atan2(lf.y, lf.x));
		q.normalize();
		return q;
	}
	void integrate(const Vec3& worldOmega, double dt)
	{
		const double a = worldOmega.len() * dt;
		if (a > 1e-12) { *this = axisAngle(worldOmega, a) * *this; normalize(); }
	}
};

/** Small deterministic RNG so grids, trees and AI personalities are reproducible. */
struct Rng
{
	uint32_t s;
	explicit Rng(uint32_t seed) : s(seed ? seed : 1u) {}
	double next01() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (s & 0xFFFFFFu) / double(0x1000000); }
	double range(double a, double b) { return lerpd(a, b, next01()); }
};
} // namespace apex
