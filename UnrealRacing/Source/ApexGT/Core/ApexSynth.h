// Real-time engine, tyre and wind synthesis. Runs on the audio render thread, so it
// never allocates or locks; targets are written as plain floats by the wrapper.
#pragma once
#include "ApexMath.h"

namespace apex
{
struct SynthTargets { float rpm = 1500, load = 0, squeal = 0, speed = 0, rumble = 0, gain = 1, siren = 0; int engine = 4; };

class CarSynth
{
public:
	explicit CarSynth(double sampleRate = 48000) { setRate(sampleRate); }
	void setRate(double r)
	{
		rate = r;
		tune();
		intake.set(rate, 820, 1.1); squeal1.set(rate, 880, 9.0); squeal2.set(rate, 1310, 11.0);
	}

	void tune()
	{
		const Voice& v = voice(engine);
		exhaust1.set(rate, v.f1, 1.4); exhaust2.set(rate, v.f2, 2.0); exhaust3.set(rate, v.f3, 2.2);
	}

	void render(float* out, int frames, int channels, const SynthTargets& t)
	{
		if (t.engine != engine) { engine = t.engine; tune(); }
		for (int i = 0; i < frames; ++i)
		{
			const float v = sample(t);
			for (int c = 0; c < channels; ++c) out[i * channels + c] = v;
		}
	}

private:
	struct Band // RBJ band-pass, constant peak gain
	{
		double b0 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
		void set(double sr, double f, double q)
		{
			const double w = 2 * kPi * f / sr, al = std::sin(w) / (2 * q), a0 = 1 + al;
			b0 = al / a0; a1 = -2 * std::cos(w) / a0; a2 = (1 - al) / a0;
		}
		double run(double x)
		{
			const double y = b0 * (x - x2) - a1 * y1 - a2 * y2;
			x2 = x1; x1 = x; y2 = y1; y1 = y;
			return y;
		}
	};
	/** Firing order over one 720 degree cycle, exhaust colour and turbo. */
	struct Voice { int n; double off[8], amp[8], f1, f2, f3, turbo, growl; };
	static const Voice& voice(int i)
	{
		static const Voice v[5] = {
			// Cross-plane V8: each bank fires unevenly, which is the burble.
			{8, {0, .119, .256, .371, .500, .628, .744, .881}, {1.10, .70, 1.05, .82, 1.0, .66, 1.12, .78}, 120, 340, 1050, 0, 1.35},
			{4, {0, .252, .499, .751}, {1, .95, 1.02, .93}, 165, 620, 1700, 1.0, 1.0},                    // inline four, turbo
			{6, {0, .1667, .3333, .5, .6667, .8333}, {1, .98, 1.01, .97, 1, .99}, 175, 480, 1300, .6, 1.1}, // inline six, turbo
			{8, {0, .125, .250, .375, .500, .625, .750, .875}, {1, .96, 1.02, .95, 1, .97, 1.01, .96}, 230, 760, 2100, 0, .9}, // flat-plane V8
			{6, {0, .1672, .3328, .5004, .6661, .8338}, {1, .91, .97, .94, 1.03, .89}, 190, 540, 1450, 0, 1.0}}; // flat six
		return v[i < 0 || i > 4 ? 4 : i];
	}
	int engine = 4;
	double boost = 0, dump = 0, whistle = 0;
	double rate = 48000, phase = 0, rpm = 1500, load = 0, sq = 0, spd = 0, rum = 0, gain = 0, lp = 0, hp = 0, windLp = 0, rumblePhase = 0, sirenLfo = 0, sirenPhase = 0;
	Band exhaust1, exhaust2, exhaust3, intake, squeal1, squeal2;
	Rng rng{12345};

	float sample(const SynthTargets& t)
	{
		const double k = 1.0 - std::exp(-1.0 / (0.018 * rate));
		rpm += (t.rpm - rpm) * k; load += (t.load - load) * k; sq += (t.squeal - sq) * k;
		spd += (t.speed - spd) * k; rum += (t.rumble - rum) * k; gain += (t.gain - gain) * k;

		const Voice& vo = voice(engine);
		const double w = 6.0 / vo.n; // pulse length against a six
		phase += rpm / 120.0 / rate;
		if (phase >= 1.0) phase -= 1.0;
		const double noise = rng.next01() * 2.0 - 1.0;
		double pulse = 0;
		for (int c = 0; c < vo.n; ++c)
		{
			double d = phase - vo.off[c];
			if (d < 0) d += 1.0;
			if (d < 0.16 * w) // blow-down: fast attack, exponential tail
				pulse += vo.amp[c] * (d < 0.012 * w ? d / (0.012 * w) : std::exp(-(d / w - 0.012) * 34.0)) * (1.0 + 0.25 * noise * load);
		}
		const double drive = 0.35 + 0.65 * load;
		const double raw = (pulse - 0.32) * drive;
		const double open = 0.10 + 0.32 * load + 0.00003 * rpm;
		lp += (raw - lp) * std::min(0.9, open);
		double e = 1.1 * lp + 1.5 * vo.growl * exhaust1.run(raw) + 1.3 * exhaust2.run(raw) + (0.5 + 0.9 * load) * exhaust3.run(raw);
		e += intake.run(noise * pulse) * load * 0.9;
		e += 0.035 * std::sin(2 * kPi * phase * 27.0) * saturate(rpm / 9000.0); // timing-gear whine
		e = std::tanh(e * (1.0 + 1.4 * load)) * (0.30 + 0.30 * load + 0.20 * rpm / 9000.0);

		if (vo.turbo > 0)
		{
			const double was = boost, spool = load * saturate((rpm - 1800) / 3500);
			boost += (spool - boost) * (spool > boost ? 2.2 : 7.0) / rate;
			if (load < 0.3 && was > 0.45) dump = std::max(dump, was); // lift off: the dump valve lets go
			if (dump > 0) boost *= 1 - 9.0 / rate;
			dump *= 1 - 7.0 / rate; if (dump < 0.01) dump = 0;
			whistle += (2600 + 5200 * boost) / rate; if (whistle >= 1) whistle -= 1;
			e += vo.turbo * (0.030 * boost * std::sin(2 * kPi * whistle) + 0.10 * dump * noise);
		}

		windLp += (noise - windLp) * 0.06;
		const double wind = windLp * 0.55 * saturate(spd / 85.0) * saturate(spd / 85.0);
		const double tyre = (squeal1.run(noise) * 1.6 + squeal2.run(noise) * 1.1) * sq;
		rumblePhase += spd / 1.2 / rate;
		if (rumblePhase >= 1.0) rumblePhase -= 1.0;
		const double kerb = (rumblePhase < 0.5 ? 0.22 : -0.22) * rum;

		// Two-tone wail, sweeping about 600-1300 Hz.
		sirenLfo += 0.28 / rate; if (sirenLfo >= 1) sirenLfo -= 1;
		sirenPhase += (950.0 - 350.0 * std::cos(2 * kPi * sirenLfo)) / rate; if (sirenPhase >= 1) sirenPhase -= 1;
		const double siren = t.siren * 0.30 * std::tanh(2.5 * std::sin(2 * kPi * sirenPhase));

		double o = (e + wind + tyre + kerb + siren) * gain;
		hp += (o - hp) * 0.0025; // DC blocker
		return float(clampd(0.8 * (o - hp), -1.0, 1.0));
	}
};
} // namespace apex
