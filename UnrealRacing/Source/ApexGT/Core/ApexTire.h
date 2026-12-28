// Pacejka-style tyre: Magic Formula curve, similarity-method combined slip, load
// sensitivity, first-order relaxation (stable down to standstill), heat and wear.
#pragma once
#include "ApexMath.h"

namespace apex
{
enum class Surface : uint8_t { Asphalt, Kerb, Grass, Gravel };

inline double surfaceGrip(Surface s, double wetness)
{
	switch (s)
	{
	case Surface::Asphalt: return lerpd(1.00, 0.66, wetness);
	case Surface::Kerb:    return lerpd(0.95, 0.50, wetness);
	case Surface::Grass:   return lerpd(0.42, 0.28, wetness);
	case Surface::Gravel:  return 0.48;
	}
	return 1.0;
}
inline double surfaceRollingResistance(Surface s)
{
	switch (s)
	{
	case Surface::Grass:  return 0.055;
	case Surface::Gravel: return 0.22;
	default:              return 0.013;
	}
}

struct TireParams
{
	double mu0 = 1.54;          // peak friction at nominal load, optimum temperature
	double nominalLoad = 3500;  // N
	double loadSensitivity = 0.085;
	double longBias = 0.96;     // longitudinal peak relative to lateral
	double peakSlipRatio = 0.105;
	double peakSlipAngle = 0.128; // tan(alpha) at peak, about 7.3 degrees
	double shapeC = 1.45;
	double shapeE = 0.30;
	double relaxLong = 0.16;    // m
	double relaxLat = 0.42;     // m
	double optimumTemp = 90;    // deg C
	double tempWindow = 75;
	double optimumCamber = -0.052; // rad, leaning into the corner
};

struct TireState
{
	double slipRatio = 0;   // relaxed
	double slipTan = 0;     // relaxed tan(slip angle)
	double surfaceTemp = 70;
	double coreTemp = 70;
	double wear = 0;        // 0 new .. 1 finished
	double fx = 0, fy = 0;  // last forces in the contact frame
	double saturation = 0;  // combined slip, 1.0 = at the grip peak
	double slipSpeed = 0;   // m/s, for smoke / sound / skid marks
};

class TireModel
{
public:
	TireParams p;
	TireModel() { prepare(); }

	/** Solve B so the curve peaks at exactly normalised slip 1. Call after editing p. */
	void prepare()
	{
		const double target = std::tan(kPi / (2.0 * p.shapeC));
		double lo = 0.1, hi = 30.0;
		for (int i = 0; i < 60; ++i)
		{
			const double m = 0.5 * (lo + hi);
			(m - p.shapeE * (m - std::atan(m)) < target ? lo : hi) = m;
		}
		b = 0.5 * (lo + hi);
	}

	/** Magic Formula, normalised: input 1 -> output 1 (the peak). */
	double curve(double rho) const
	{
		const double x = b * rho;
		return std::sin(p.shapeC * std::atan(x - p.shapeE * (x - std::atan(x))));
	}

	double peakMu(double load, double temp, double wear, double camber, double grip) const
	{
		const double loadF = clampd(1.0 - p.loadSensitivity * (load - p.nominalLoad) / p.nominalLoad, 0.6, 1.15);
		const double dT = (temp - p.optimumTemp) / p.tempWindow;
		const double tempF = 1.0 - 0.22 * saturate(dT * dT);
		const double c = camber - p.optimumCamber;
		const double camF = 1.0 - clampd(4.0 * c * c, 0.0, 0.12);
		return p.mu0 * loadF * tempF * camF * (1.0 - 0.16 * wear) * grip;
	}

	/** vx, vy: contact velocity in the wheel frame. wheelV: omega*radius. camber<0 leans into the turn. */
	void update(TireState& s, double vx, double vy, double wheelV, double load, double camber,
				double grip, double ambient, double dt) const
	{
		const double slipVx = wheelV - vx;
		if (load <= 1.0)
		{
			s.slipRatio = s.slipTan = s.fx = s.fy = s.saturation = s.slipSpeed = 0;
			cool(s, vx, ambient, dt);
			return;
		}
		// Relaxation length ODE, integrated implicitly. No division by speed, so no
		// singularity at rest: there it degenerates to a carcass spring.
		const double av = std::fabs(vx);
		s.slipRatio = (s.slipRatio + dt * slipVx / p.relaxLong) / (1.0 + dt * av / p.relaxLong);
		s.slipTan = (s.slipTan - dt * vy / p.relaxLat) / (1.0 + dt * av / p.relaxLat);
		s.slipRatio = clampd(s.slipRatio, -1.5, 1.5);
		s.slipTan = clampd(s.slipTan, -1.5, 1.5);

		// Damping of that spring, faded out as rolling speed provides its own.
		const double lowSpeed = saturate(1.0 - av / 4.0);
		const double kx = s.slipRatio + 0.045 * lowSpeed * clampd(slipVx, -2.0, 2.0);
		const double ky = s.slipTan - 0.060 * lowSpeed * clampd(vy, -2.0, 2.0);

		const double nx = kx / p.peakSlipRatio;
		const double ny = ky / p.peakSlipAngle;
		const double rho = std::sqrt(nx * nx + ny * ny);
		const double mu = peakMu(load, 0.6 * s.surfaceTemp + 0.4 * s.coreTemp, s.wear, camber, grip);
		const double f = mu * load * curve(rho);
		if (rho > 1e-9)
		{
			s.fx = f * p.longBias * nx / rho;
			s.fy = f * ny / rho;
		}
		else s.fx = s.fy = 0;
		s.saturation = rho;
		s.slipSpeed = std::sqrt(slipVx * slipVx + vy * vy);

		const double power = std::fabs(s.fx * slipVx) + std::fabs(s.fy * vy); // W
		s.surfaceTemp += dt * power * 0.80 / 11000.0 + dt * std::fabs(vx) * load * 9.0e-6;
		s.wear = saturate(s.wear + dt * power * 3.2e-9);
		cool(s, vx, ambient, dt);
	}

private:
	double b = 1;
	void cool(TireState& s, double vx, double ambient, double dt) const
	{
		const double exch = 0.10 * (s.surfaceTemp - s.coreTemp);
		s.surfaceTemp -= dt * (exch + (0.006 + 0.0006 * std::fabs(vx)) * (s.surfaceTemp - ambient));
		s.coreTemp += dt * (0.12 * exch - 0.0012 * (s.coreTemp - ambient));
		s.surfaceTemp = clampd(s.surfaceTemp, ambient - 5.0, 220.0);
	}
};
} // namespace apex
