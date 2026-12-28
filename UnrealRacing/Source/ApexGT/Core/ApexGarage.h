// The cars on sale, what can be changed on them, and performance upgrades. Original designs:
// each takes its layout, proportions and performance from a kind of real sports car, while the
// bodywork, names and badges are this game's own. See Vault/Cars.md for the references.
#pragma once
#include "ApexVehicle.h"

namespace apex
{
struct CarModel
{
	const char* name;
	const char* blurb;
	double mass, power, grip, cdA; // mass and drag absolute, the rest relative to the reference car
	double front, rear;            // tyre grip per axle: more at the rear is planted, more at the front turns in
	double yaw, gearing;           // resistance to rotating, and final drive
	int engine;                    // CarSynth voice
	double redline;                // rpm shown and heard at the limiter
	double wheelbase, frontWeight; // metres, and the share of weight on the front axle
	int trim, dial;                // cabin colour and instrument light, sRGB
};
constexpr int kCarModels = 7;
inline const CarModel& carModel(int i)
{
	static const CarModel m[kCarModels] = {
		{"Corriva GT", "Endurance coupe. Balanced and stable at speed.", 1365, 1.00, 1.000, 1.12, 1.000, 1.000, 1.00, 1.00, 0, 7400, 2.63, .465, 0x4A4D55, 0xDCEBFF},
		{"Pikelet RS", "Turbo hot hatch. Light, eager, best in tight corners.", 1240, 0.86, 1.012, 1.00, 0.985, 1.020, 0.92, 1.05, 1, 7200, 2.68, .466, 0x8C1D1D, 0xFF7048},
		{"Morrow 8", "V8 muscle. Heavy, huge shove, loves to slide.", 1560, 1.17, 0.972, 1.14, 1.010, 0.970, 1.06, 0.96, 0, 6900, 2.74, .452, 0x8A5430, 0xFFB860},
		{"Ostrel S", "Four-door sports saloon. Quick everywhere, easy to trust.", 1480, 1.06, 0.995, 1.04, 1.000, 1.008, 1.03, 1.00, 2, 7200, 2.85, .474, 0xB8A88C, 0x9CCBFF},
		{"Zephra", "Mid-engined supercar. Low, sharp and fastest of all.", 1330, 1.08, 1.018, 1.06, 1.012, 1.000, 0.86, 1.01, 3, 8500, 2.63, .441, 0xC79A10, 0xFFE27A},
		{"Kestrine R", "Rear-engined flat six. Rockets out of slow corners.", 1310, 0.99, 1.012, 1.03, 0.985, 1.028, 0.93, 1.02, 4, 9000, 2.45, .432, 0x2C5140, 0xF4F0E0},
		{"Sorano Z", "Straight-six coupe. Long nose, wide hips, strong mid-range.", 1430, 1.05, 0.996, 1.05, 1.004, 0.990, 1.04, 0.98, 2, 7000, 2.48, .444, 0x2F4E7E, 0x7AD0FF}};
	return m[i < 0 || i >= kCarModels ? 0 : i];
}

/**
 * Fits a car's own wheelbase and balance. The body, wheels and physics all read the axle positions this gives,
 * so they cannot disagree. Springs follow the weight on each axle, which keeps ride height and firmness as tuned.
 */
inline void fitChassis(VehicleParams& p, int model)
{
	const CarModel& k = carModel(model);
	const double f = k.frontWeight / p.frontWeight, r = (1 - k.frontWeight) / (1 - p.frontWeight);
	for (int a = 0; a < 2; ++a)
	{
		AxleParams& x = a ? p.rear : p.front; const double g = a ? r : f;
		x.spring *= g; x.bump *= g; x.rebound *= g; x.antiRoll *= g;
	}
	p.wheelbase = k.wheelbase; p.frontWeight = k.frontWeight;
}
inline VehicleParams chassis(int model) { VehicleParams p; fitChassis(p, model); return p; }

/** Everything about a car that only changes how it looks, plus which model it is. */
struct CarLook
{
	enum Option { Model, Paint, Finish, Livery, LiveryPaint, Bonnet, Wheels, WheelPaint, Caliper, Wing, Kit, Tint, Glow, OptionCount };
	int pick[OptionCount] = {0, 0, 0, 0, 1, 0, 0, 0, 0, 2, 0, 1, 0};
	int operator[](Option o) const { return pick[o]; }

	static const char* optionName(int o)
	{
		static const char* const n[OptionCount] = {"Car", "Paint", "Finish", "Stripes", "Stripe colour", "Bonnet", "Wheels", "Wheel colour", "Brake calipers", "Rear wing", "Body kit", "Window tint", "Underglow"};
		return n[o];
	}
	static int choices(int o) { static const int n[OptionCount] = {kCarModels, 12, 5, 4, 12, 2, 5, 6, 6, 4, 3, 3, 6}; return n[o]; }
	static const char* choiceName(int o, int c)
	{
		static const char* const paint[] = {"Ember red", "Harbour blue", "Signal yellow", "Pine green", "Burnt orange", "Graphite", "Violet", "Silver", "Chalk white", "Midnight", "Lagoon", "Rosewood"};
		static const char* const finish[] = {"Metallic", "Gloss", "Pearl", "Satin", "Matt"};
		static const char* const livery[] = {"None", "Twin stripes", "Door sash", "Stripes and sash"};
		static const char* const bonnet[] = {"Painted", "Carbon"};
		static const char* const wheels[] = {"Split seven", "Ten spoke", "Five blade", "Cross lace", "Aero disc"};
		static const char* const rim[] = {"Silver", "Black", "Gunmetal", "Champagne", "White", "Copper"};
		static const char* const caliper[] = {"Yellow", "Red", "Blue", "Black", "Green", "Orange"};
		static const char* const wing[] = {"None", "Lip spoiler", "GT wing", "Double-deck wing"};
		static const char* const kit[] = {"Street", "Track aero", "Wide body"};
		static const char* const tint[] = {"Clear", "Smoke", "Dark"};
		static const char* const glow[] = {"Off", "Sea green", "Magenta", "Amber", "Violet", "White"};
		switch (o)
		{
		case Model: return carModel(c).name;
		case Paint: case LiveryPaint: return paint[c];
		case Finish: return finish[c];
		case Livery: return livery[c];
		case Bonnet: return bonnet[c];
		case Wheels: return wheels[c];
		case WheelPaint: return rim[c];
		case Caliper: return caliper[c];
		case Wing: return wing[c];
		case Kit: return kit[c];
		case Tint: return tint[c];
		default: return glow[c];
		}
	}
	/** sRGB swatch as 0xRRGGBB for colour options, otherwise -1. */
	static int swatch(int o, int c)
	{
		static const int paint[] = {0xD42A17, 0x1450B8, 0xE8AE08, 0x0C7D4C, 0xDC5E12, 0x3A3F49, 0x6C249C, 0xC9CED4, 0xEDEBE4, 0x0B1024, 0x0E8F9A, 0x5E1420};
		static const int rim[] = {0xB8BCC2, 0x101114, 0x4A4E55, 0xB59A6A, 0xE6E6E2, 0x9A5530};
		static const int caliper[] = {0xE0B000, 0xC41A12, 0x1450B4, 0x15161A, 0x2FA84A, 0xE06A10};
		static const int glow[] = {0x000000, 0x19E0C4, 0xFF2A9C, 0xFFA020, 0x7A3CFF, 0xEAF2FF};
		return o == Paint || o == LiveryPaint ? paint[c] : o == WheelPaint ? rim[c] : o == Caliper ? caliper[c] : o == Glow ? glow[c] : -1;
	}
	void set(int o, int c) { if (o >= 0 && o < OptionCount) { const int n = choices(o); pick[o] = ((c % n) + n) % n; } }
	/** Varied but tidy cars for the rest of the grid. */
	static CarLook rival(int i, bool police)
	{
		CarLook l;
		if (police) { l.pick[Model] = 3; l.pick[Paint] = 9; l.pick[Finish] = 1; l.pick[Livery] = 2; l.pick[LiveryPaint] = 8; l.pick[Wheels] = 4; l.pick[WheelPaint] = 1; l.pick[Wing] = 0; return l; }
		l.pick[Model] = i % kCarModels; l.pick[Paint] = (i * 5) % 12; l.pick[Finish] = i % 3; l.pick[Livery] = (i / 2) % 4; l.pick[LiveryPaint] = (i * 5 + 8) % 12;
		l.pick[Bonnet] = i % 3 == 1; l.pick[Wheels] = (i * 3) % 5; l.pick[WheelPaint] = (i * 2) % 6; l.pick[Caliper] = i % 6; l.pick[Wing] = (i + 1) % 4; l.pick[Kit] = i % 3;
		return l;
	}
};

/** Upgrade levels 0..3 bought with cash. */
struct Garage
{
	enum Part { Engine, Tyres, Nitrous, Brakes, Weight, PartCount };
	int level[PartCount] = {0, 0, 0, 0, 0};
	int cash = 0;

	static const char* partName(int p)
	{
		static const char* const n[] = {"ENGINE", "TYRES", "NITROUS", "BRAKES", "WEIGHT"};
		return n[p];
	}
	int price(int p) const
	{
		static const int base[] = {4000, 3500, 2500, 2000, 3000};
		return level[p] >= 3 ? 0 : base[p] * (level[p] + 1) * (level[p] + 1);
	}
	bool buy(int p)
	{
		if (p < 0 || p >= PartCount || level[p] >= 3 || cash < price(p)) return false;
		cash -= price(p);
		++level[p];
		return true;
	}
	/** Apply to a freshly constructed car. Arcade handling adds grip and holdable drifts. */
	void apply(Vehicle& v, bool arcade, int model = 0) const
	{
		const CarModel& k = carModel(model);
		fitChassis(v.p, model);
		v.p.inertia = v.p.inertia * (k.mass / v.p.mass);
		v.p.inertia.z *= k.yaw;
		v.p.finalDrive *= k.gearing;
		v.tire[0].p.mu0 *= k.front;
		v.tire[1].p.mu0 *= k.rear;
		v.p.mass = k.mass;
		v.p.cdA = k.cdA;
		v.enginePower = k.power * (1.0 + 0.07 * level[Engine]);
		v.gripScale = k.grip * (1.0 + 0.035 * level[Tyres]) * (arcade ? 1.10 : 1.0);
		v.p.nitroTorque *= 1.0 + 0.15 * level[Nitrous];
		v.p.nitroSeconds *= 1.0 + 0.25 * level[Nitrous];
		v.p.front.brakeTorque *= 1.0 + 0.05 * level[Brakes];
		v.p.rear.brakeTorque *= 1.0 + 0.05 * level[Brakes];
		v.p.mass -= 30.0 * level[Weight];
		v.driftAssist = arcade;
	}
};

}
