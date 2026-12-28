// GT3-class rear-wheel-drive car: engine, clutch, 6-speed sequential, clutch-pack LSD,
// springs / dampers / bump stops / anti-roll bars, aero with ride-height and slipstream
// effects, brakes, ABS, traction control and an optional stability aid.
//
// The owner supplies the rigid-body state and a ground plane under each wheel, runs a
// batch of ~1 kHz steps, then reads the state back. In Unreal the velocity change over
// the frame is handed to Chaos as acceleration, so Chaos still owns collisions.
#pragma once
#include "ApexTire.h"

namespace apex
{
enum WheelId { FL = 0, FR = 1, RL = 2, RR = 3 };

struct GroundPlane
{
	Vec3 point;
	Vec3 normal = Vec3(0, 0, 1);
	Surface surface = Surface::Asphalt;
	bool valid = false;
};

struct RigidState
{
	Vec3 pos, vel, angVel; // world space, centre of mass
	Quat rot;
};

struct DriverInput
{
	double throttle = 0, brake = 0, handbrake = 0; // 0..1
	double steer = 0;                              // -1 left .. 1 right
	bool nitro = false;
};

struct Assists
{
	bool abs = true, tractionControl = true, stability = false, autoGears = true;
};

struct AxleParams
{
	double spring;       // N/m at the wheel
	double bump, rebound; // N s/m, low speed
	double antiRoll;     // N/m of left-right travel difference
	double clA;          // downforce area, m^2
	double brakeTorque;  // Nm per wheel at full pedal
	double staticCamber; // rad
};

struct VehicleParams
{
	double mass = 1365;                  // car + driver + half tank
	Vec3 inertia = Vec3(520, 1980, 2180); // roll, pitch, yaw
	double cgHeight = 0.44;
	double wheelbase = 2.65;
	double frontWeight = 0.455;
	double halfTrack = 0.83;
	double wheelRadius = 0.345;
	double wheelInertia = 1.35;
	double maxSteer = 0.42;              // rad at the wheels
	double cdA = 1.12;
	AxleParams front{165000, 9500, 13500, 62000, 1.22, 4300, -0.055};
	AxleParams rear{175000, 10000, 14000, 34000, 1.92, 3000, -0.045};
	double bumpStopTravel = 0.040, bumpStopRate = 450000;

	double engineInertia = 0.11;
	double idleRpm = 1500, shiftRpm = 8800, limiterRpm = 9100;
	double clutchCapacity = 950;
	double finalDrive = 3.95;
	double gears[6] = {2.95, 2.18, 1.72, 1.41, 1.19, 1.03};
	double reverseGear = 3.1;
	double drivelineEfficiency = 0.93;
	double shiftTime = 0.055;
	double nitroTorque = 330;  // Nm at the crank while the bottle is open
	double nitroSeconds = 5.5; // full tank
	double diffPreload = 70, diffPower = 0.42, diffCoast = 0.30;

	double cgToFront() const { return wheelbase * (1.0 - frontWeight); }
	double cgToRear() const { return wheelbase * frontWeight; }
};

struct WheelState
{
	double omega = 0, steer = 0, spin = 0;
	double compression = 0; // m, relative to full droop
	double hubDrop = 0;     // hub centre height relative to the CG, body Z, m
	double load = 0;
	double brakeTemp = 200;
	bool contact = false;
	Surface surface = Surface::Asphalt;
	Vec3 contactPoint;
	TireState tire;
};

class Vehicle
{
public:
	VehicleParams p;
	TireModel tire[2]; // front, rear
	RigidState body;
	WheelState wheel[4];
	GroundPlane ground[4];
	DriverInput input;
	Assists assists;
	int gear = 1; // -1 reverse, 0 neutral, 1..6
	double engineOmega = 1500 * kPi / 30.0;
	double gripScale = 1; // tyre upgrades / arcade handling
	double enginePower = 1; // engine upgrades
	double wetness = 0, ambient = 24;
	double slipstream = 0; // 0 clean air .. 1 fully tucked in
	double nitro = 1;      // tank, 0..1
	bool nitroActive = false;
	bool driftAssist = false; // arcade handling: holdable slides instead of spins
	double driftAngle = 0;    // body slip angle, rad
	double damage = 0;     // 0..1, costs downforce, power and adds drag

	// telemetry
	double appliedThrottle = 0, engineTorque = 0, downforce = 0, speed = 0;
	double accelLong = 0, accelLat = 0;
	bool absActive = false, tcActive = false, limiter = false;

	Vehicle() { tire[1].p.mu0 = 1.60; }

	double rpm() const { return engineOmega * 30.0 / kPi; }
	double speedKmh() const { return speed * 3.6; }
	bool shifting() const { return shiftTimer > 0; }

	static double torqueCurve(double r)
	{
		static const double k[][2] = {{0, 0}, {1000, 250}, {2500, 345}, {4000, 430}, {5000, 470}, {6250, 500},
									  {7500, 492}, {8250, 476}, {8800, 435}, {9100, 390}, {9500, 0}};
		for (int i = 1; i < 11; ++i)
			if (r < k[i][0])
				return lerpd(k[i - 1][1], k[i][1], (r - k[i - 1][0]) / (k[i][0] - k[i - 1][0]));
		return 0;
	}

	Vec3 wheelAnchor(int i) const // body space, at CG height
	{
		return {i < 2 ? p.cgToFront() : -p.cgToRear(), (i & 1) ? p.halfTrack : -p.halfTrack, 0};
	}
	double staticLoad(int i) const
	{
		return p.mass * kGravity * 0.5 * (i < 2 ? p.frontWeight : 1.0 - p.frontWeight);
	}
	double staticCompression(int i) const { return staticLoad(i) / axle(i).spring; }
	const AxleParams& axle(int i) const { return i < 2 ? p.front : p.rear; }

	void placeAt(const Vec3& groundPoint, const Vec3& fwd, const Vec3& up)
	{
		body.rot = Quat::fromFrame(fwd, up);
		body.pos = groundPoint + up.norm() * p.cgHeight;
		body.vel = body.angVel = Vec3();
		for (int i = 0; i < 4; ++i)
		{
			WheelState& w = wheel[i];
			w.omega = 0;
			w.compression = staticCompression(i);
			w.hubDrop = p.wheelRadius - p.cgHeight;
			w.tire.slipRatio = w.tire.slipTan = 0;
		}
		gear = 1;
		engineOmega = p.idleRpm * kPi / 30.0;
		shiftTimer = 0;
	}

	void shiftUp() { if (gear < 6 && shiftTimer <= 0) beginShift(gear + 1); }
	void shiftDown()
	{
		if (gear <= -1 || shiftTimer > 0) return;
		// Refuse a downshift that would over-rev the engine.
		if (gear > 1 && drivenOmega() * p.gears[gear - 2] * p.finalDrive * 30 / kPi > p.limiterRpm + 250) return;
		if (gear <= 1 && speed > 3.0 && gear != 0) return;
		beginShift(gear - 1);
	}

	/** Steering that asks the front tyres for no more than ~their peak slip angle. */
	double usefulSteerLimit() const
	{
		const double v = std::max(speed, 4.0);
		const double ay = 1.45 * kGravity * (1.0 - 0.34 * wetness) + 0.5 * 1.2 * (p.front.clA + p.rear.clA) * v * v / p.mass;
		return std::min(p.maxSteer, p.wheelbase * ay / (v * v) + 1.1 * tire[0].p.peakSlipAngle);
	}

	/** Advance by dt split into ~1 ms steps. */
	void advance(double dt)
	{
		const int n = std::max(1, int(std::ceil(dt / 0.001)));
		const Vec3 v0 = body.vel;
		for (int i = 0; i < n; ++i) step(dt / n);
		const Vec3 a = body.rot.unrotate((body.vel - v0) * (1.0 / dt));
		const double k = 1.0 - std::exp(-dt / 0.08);
		accelLong += (a.x - accelLong) * k;
		accelLat += (a.y - accelLat) * k;
	}

	void step(double h)
	{
		const Vec3 up = body.rot.rotate({0, 0, 1});
		const Vec3 fwd = body.rot.rotate({1, 0, 0});
		const Vec3 rightAxis = body.rot.rotate({0, 1, 0});
		const double vLong = body.vel.dot(fwd);
		const double vLatBody = body.vel.dot(rightAxis);
		speed = body.vel.len();

		Vec3 force(0, 0, -p.mass * kGravity);
		Vec3 torque;
		auto addForceAt = [&](const Vec3& f, const Vec3& at) { force += f; torque += (at - body.pos).cross(f); };

		updateSteering(h);
		suspension(up);

		// --- aero ---------------------------------------------------------------
		{
			const double q = 0.5 * 1.2 * vLong * std::fabs(vLong);
			const double air = 1.0 - 0.30 * slipstream;
			const double rideF = 0.5 * (wheel[FL].compression + wheel[FR].compression) - staticCompression(FL);
			// Ground effect: a lower nose gains, a high nose loses.
			const double groundF = clampd(1.0 + 5.0 * rideF, 0.55, 1.25);
			const double dmg = 1.0 - 0.45 * damage;
			const double lf = std::fabs(q) * p.front.clA * groundF * air * dmg;
			const double lr = std::fabs(q) * p.rear.clA * (1.0 - 0.12 * slipstream) * dmg;
			const double upright = saturate(up.z);
			addForceAt(up * (-lf * upright), body.pos + fwd * p.cgToFront());
			addForceAt(up * (-lr * upright), body.pos - fwd * p.cgToRear());
			force += fwd * (-q * p.cdA * (1.0 - 0.32 * slipstream) * (1.0 + 0.35 * damage));
			force += rightAxis * (-0.5 * 1.2 * vLatBody * std::fabs(vLatBody) * 2.4);
			downforce = lf + lr;
		}

		// --- tyres --------------------------------------------------------------
		for (int i = 0; i < 4; ++i)
		{
			WheelState& w = wheel[i];
			const GroundPlane& g = ground[i];
			double vx = vLong, vy = 0, camber = 0;
			Vec3 f, r;
			if (w.contact)
			{
				const Vec3 heading = fwd * std::cos(w.steer) + rightAxis * std::sin(w.steer);
				f = (heading - g.normal * heading.dot(g.normal)).norm();
				r = g.normal.cross(f);
				const Vec3 vc = body.vel + body.angVel.cross(w.contactPoint - body.pos);
				vx = vc.dot(f);
				vy = vc.dot(r);
				// Static camber helps the outside wheel; body roll takes some of it back.
				const double roll = std::asin(clampd(rightAxis.dot(g.normal), -1.0, 1.0));
				const double outward = (i & 1) ? -1.0 : 1.0; // outside wheel in a right turn is left
				const double turn = clampd(w.tire.fy / (0.25 * w.load + 1.0), -1.0, 1.0) * outward;
				camber = axle(i).staticCamber * turn + std::fabs(roll) * 0.45;
			}
			const double grip = surfaceGrip(w.surface, wetness) * gripScale;
			const double wetCool = ambient - 6.0 * wetness;
			tire[i >> 1].update(w.tire, vx, vy, w.omega * p.wheelRadius, w.contact ? w.load : 0.0, camber, grip, wetCool, h);
			if (w.contact)
			{
				const double rr = surfaceRollingResistance(w.surface) * w.load * clampd(vx, -1.0, 1.0);
				addForceAt(g.normal * w.load + f * (w.tire.fx - rr) + r * w.tire.fy, w.contactPoint);
			}
		}

		if (assists.stability && speed > 8.0 && wheel[RL].contact && wheel[RR].contact)
		{
			// Emulates ESC single-wheel braking as a bounded corrective yaw moment.
			const double steerAvg = 0.5 * (wheel[FL].steer + wheel[FR].steer);
			const double ayMax = 1.5 * kGravity * surfaceGrip(Surface::Asphalt, wetness);
			const double want = clampd(vLong * steerAvg / (p.wheelbase + 0.0022 * vLong * vLong), -ayMax / speed, ayMax / speed);
			const double err = want - body.angVel.dot(up);
			const double excess = signd(err) * std::max(0.0, std::fabs(err) - 0.06);
			torque += up * clampd(excess * 16000.0, -5000.0, 5000.0);
		}

		driftAngle = vLong > 5.0 ? std::atan2(vLatBody, vLong) : 0.0;
		if (driftAssist && speed > 8.0 && wheel[RL].contact && wheel[RR].contact)
		{
			// Lets the tail out as far as the driver asks, then catches it: yaw is steered
			// toward the path rate plus whatever moves the slide angle to its target.
			const double steerIn = clampd(input.steer, -1.0, 1.0);
			const bool sliding = input.handbrake > 0.1 || std::fabs(driftAngle) > 0.14;
			const double hold = sliding ? clampd(0.35 * steerIn + 0.30 * saturate(input.throttle) * -signd(driftAngle), -0.62, 0.62) : 0.0;
			if (sliding)
			{
				const double pathRate = (force.dot(rightAxis) / p.mass) / std::max(speed, 8.0);
				const double wantYaw = pathRate + 1.9 * (hold + driftAngle);
				torque += up * clampd((wantYaw - body.angVel.dot(up)) * 9000.0, -7500.0, 7500.0);
				// Slides scrub less speed than a real tyre would.
				force += body.vel.norm() * (saturate(input.throttle) * 2600.0 * saturate(std::fabs(driftAngle) / 0.35));
			}
		}

		drivetrain(h, vLong);

		// --- integrate rigid body (semi-implicit Euler, with gyroscopic term) ----
		body.vel += force * (h / p.mass);
		const Vec3 wl = body.rot.unrotate(body.angVel);
		const Vec3 tl = body.rot.unrotate(torque);
		const Vec3 L(p.inertia.x * wl.x, p.inertia.y * wl.y, p.inertia.z * wl.z);
		const Vec3 t = tl - wl.cross(L);
		body.angVel += body.rot.rotate({t.x / p.inertia.x * h, t.y / p.inertia.y * h, t.z / p.inertia.z * h});
		body.pos += body.vel * h;
		body.rot.integrate(body.angVel, h);
	}

private:
	double shiftTimer = 0, sinceShift = 1, tcCut = 0;
	double absRelease[4] = {0, 0, 0, 0};
	int targetGear = 1;

	double drivenOmega() const { return 0.5 * (wheel[RL].omega + wheel[RR].omega); }
	double ratio() const
	{
		if (gear == 0) return 0;
		return (gear < 0 ? -p.reverseGear : p.gears[gear - 1]) * p.finalDrive;
	}
	void beginShift(int g) { targetGear = g; shiftTimer = p.shiftTime; gear = 0; }

	void updateSteering(double h)
	{
		const double target = clampd(input.steer, -1.0, 1.0) * p.maxSteer;
		const double t = std::tan(target);
		for (int i = 0; i < 4; ++i)
		{
			double want = 0;
			if (i < 2 && std::fabs(t) > 1e-6)
			{
				// 60% Ackermann.
				const double radius = p.wheelbase / t;
				const double ack = std::atan(p.wheelbase / (radius + ((i & 1) ? -p.halfTrack : p.halfTrack)));
				want = lerpd(target, ack, 0.6);
			}
			wheel[i].steer += clampd(want - wheel[i].steer, -4.5 * h, 4.5 * h);
		}
	}

	void suspension(const Vec3& up)
	{
		for (int i = 0; i < 4; ++i)
		{
			WheelState& w = wheel[i];
			const GroundPlane& g = ground[i];
			w.contact = false;
			w.load = 0;
			double comp = 0;
			const double cosUp = up.dot(g.normal);
			if (g.valid && cosUp > 0.25)
			{
				const Vec3 anchor = body.pos + body.rot.rotate(wheelAnchor(i));
				const double dist = (anchor - g.point).dot(g.normal) / cosUp;
				comp = staticCompression(i) + p.cgHeight - dist;
				if (comp > 0)
				{
					w.contact = true;
					w.contactPoint = anchor - up * dist;
					w.surface = g.surface;
				}
			}
			w.compression = clampd(comp, 0.0, 0.20);
			w.hubDrop = p.wheelRadius - p.cgHeight + (w.compression - staticCompression(i));
		}
		for (int i = 0; i < 4; ++i)
		{
			WheelState& w = wheel[i];
			if (!w.contact) continue;
			const AxleParams& a = axle(i);
			const Vec3 vc = body.vel + body.angVel.cross(w.contactPoint - body.pos);
			const double rate = -vc.dot(ground[i].normal);
			// Digressive dampers: stiff at low speed, blow off over kerbs.
			const double c = rate > 0 ? a.bump : a.rebound;
			const double knee = 0.16;
			const double sp = std::fabs(rate);
			const double damper = signd(rate) * (sp < knee ? c * sp : c * knee + 0.42 * c * (sp - knee));
			const double over = w.compression - staticCompression(i) - p.bumpStopTravel;
			const double arb = a.antiRoll * (w.compression - wheel[i ^ 1].compression);
			w.load = std::max(0.0, a.spring * w.compression + damper + arb + (over > 0 ? p.bumpStopRate * over : 0.0));
			w.load = std::min(w.load, 45000.0);
		}
	}

	void drivetrain(double h, double vLong)
	{
		sinceShift += h;
		if (shiftTimer > 0)
		{
			shiftTimer -= h;
			if (shiftTimer <= 0) { gear = targetGear; sinceShift = 0; }
		}
		else if (assists.autoGears && gear > 0)
		{
			const double r = rpm();
			if (r > p.shiftRpm && gear < 6 && sinceShift > 0.25 && wheel[RL].tire.slipRatio < 0.25) shiftUp();
			else if (gear > 1 && sinceShift > 0.18)
			{
				const double after = drivenOmega() * p.gears[gear - 2] * p.finalDrive * 30 / kPi;
				if (after < (input.brake > 0.1 ? 8300.0 : 7300.0) && vLong > 0) shiftDown();
			}
		}

		// Traction control: cut torque to hold the driven tyres near the grip peak.
		tcActive = false;
		if (assists.tractionControl)
		{
			const double sat = std::max(wheel[RL].tire.saturation, wheel[RR].tire.saturation);
			const double driveSlip = std::max(wheel[RL].tire.slipRatio, wheel[RR].tire.slipRatio) / tire[1].p.peakSlipRatio;
			const double over = driveSlip > 0.25 ? sat - 1.0 : -0.5;
			tcCut = clampd(tcCut + h * (over > 0 ? 14.0 * over : 5.0 * over), 0.0, 0.96);
			tcActive = tcCut > 0.08 && input.throttle > 0.2;
		}
		else tcCut = 0;

		const double r = rpm();
		limiter = r > p.limiterRpm;
		double thr = saturate(input.throttle) * (1.0 - tcCut);
		if (shiftTimer > 0) thr = targetGear < 1 || drivenOmega() * p.gears[std::max(targetGear, 1) - 1] * p.finalDrive > engineOmega ? 0.8 : 0.0;
		if (limiter) thr = 0;
		if (r < p.idleRpm) thr = std::max(thr, saturate((p.idleRpm - r) / 250.0));
		appliedThrottle = thr;
		const double friction = 22.0 + 0.0085 * r;
		engineTorque = torqueCurve(r) * enginePower * thr * (1.0 - 0.25 * damage) - friction * (1.0 - 0.5 * thr) * saturate(r / 600.0);
		nitroActive = input.nitro && nitro > 0 && thr > 0.3 && gear > 0 && vLong > 5.0;
		if (nitroActive)
		{
			engineTorque += p.nitroTorque * saturate((p.limiterRpm - r) / 400.0);
			nitro = std::max(0.0, nitro - h / p.nitroSeconds);
		}

		// Clutch: automatic launch slip below the speed where first gear can hold idle.
		const double gr = ratio();
		const double inputShaft = drivenOmega() * gr;
		double cap = 0;
		if (gear != 0)
		{
			cap = p.clutchCapacity + (nitroActive ? p.nitroTorque : 0.0);
			const double hold = 3600.0 * kPi / 30.0;
			if (inputShaft < hold) cap *= saturate((r - p.idleRpm * 1.05) / 3600.0);
		}
		double clutchT = 0;
		if (cap > 0)
		{
			const double wheelI = 2.0 * p.wheelInertia / (gr * gr);
			const double inv = 1.0 / p.engineInertia + 1.0 / wheelI;
			// Torque that would bring both sides to the same speed this step.
			clutchT = clampd((engineOmega - inputShaft) / (h * inv) * 0.35 + lockTorque, -cap, cap);
			lockTorque += (clutchT - lockTorque) * std::min(1.0, h * 220.0);
		}
		else lockTorque = 0;
		engineOmega = std::max(60.0, engineOmega + h * (engineTorque - clutchT) / p.engineInertia);

		const double axleT = clutchT * gr * (clutchT * gr * vLong > 0 ? p.drivelineEfficiency : 1.0);
		// Clutch-pack LSD: friction torque opposes the speed difference, up to its lock.
		const double lock = p.diffPreload + (axleT > 0 ? p.diffPower : p.diffCoast) * std::fabs(axleT);
		const double dOmega = wheel[RL].omega - wheel[RR].omega;
		const double diffT = clampd(dOmega * p.wheelInertia / (2.0 * h) * 0.5, -0.5 * lock, 0.5 * lock);

		absActive = false;
		for (int i = 0; i < 4; ++i)
		{
			WheelState& w = wheel[i];
			double drive = 0;
			if (i == RL) drive = 0.5 * axleT - diffT;
			if (i == RR) drive = 0.5 * axleT + diffT;

			double pedal = saturate(input.brake);
			if (assists.abs && vLong > 2.5 && w.contact)
			{
				// Threshold control per wheel; tightens up when also cornering.
				const double over = w.tire.slipRatio < -0.02 ? w.tire.saturation - 1.05 : -1.0;
				absRelease[i] = clampd(absRelease[i] + h * (over > 0 ? 22.0 * over : -7.0 * std::min(1.0, -over * 2.0)), 0.0, 0.92);
				if (pedal > 0.05 && absRelease[i] > 0.05) absActive = true;
				pedal *= 1.0 - absRelease[i];
			}
			else absRelease[i] = 0;
			// Carbon-ish / steel race pads: weak when cold, fade when cooked.
			const double bt = w.brakeTemp;
			const double fade = bt < 250 ? lerpd(0.86, 1.0, saturate(bt / 250)) : 1.0 - 0.35 * smooth01((bt - 750) / 350);
			double brakeT = pedal * axle(i).brakeTorque * fade;
			if (i >= 2) brakeT += saturate(input.handbrake) * 3600.0;
			w.brakeTemp += h * (brakeT * std::fabs(w.omega) / 5200.0 - (0.008 + 0.00055 * std::fabs(vLong)) * (bt - ambient));

			const double roadT = -w.tire.fx * p.wheelRadius;
			w.omega += h * (drive + roadT) / p.wheelInertia;
			const double stop = h * brakeT / p.wheelInertia;
			w.omega = std::fabs(w.omega) <= stop ? 0.0 : w.omega - signd(w.omega) * stop;
			w.spin = std::fmod(w.spin + w.omega * h, 2.0 * kPi);
		}
	}
	double lockTorque = 0;
};
} // namespace apex
