// Real-time engine, tyre and wind synthesis. Runs on the audio render thread, so it
// never allocates or locks; targets are written as plain floats by the wrapper.
#pragma once
#include "ApexMath.h"

namespace apex
{
struct SynthTargets { float rpm = 1500, load = 0, squeal = 0, speed = 0, rumble = 0, gain = 1, siren = 0; };

class CarSynth
{
public:
	explicit CarSynth(double sampleRate = 48000) { setRate(sampleRate); }
	void setRate(double r)
	{
		rate = r;
		exhaust1.set(rate, 190, 1.4); exhaust2.set(rate, 540, 2.0); exhaust3.set(rate, 1450, 2.2);
		intake.set(rate, 820, 1.1); squeal1.set(rate, 880, 9.0); squeal2.set(rate, 1310, 11.0);
	}

	void render(float* out, int frames, int channels, const SynthTargets& t)
	{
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
	double rate = 48000, phase = 0, rpm = 1500, load = 0, sq = 0, spd = 0, rum = 0, gain = 0, lp = 0, hp = 0, windLp = 0, rumblePhase = 0, sirenLfo = 0, sirenPhase = 0;
	Band exhaust1, exhaust2, exhaust3, intake, squeal1, squeal2;
	Rng rng{12345};

	float sample(const SynthTargets& t)
	{
		const double k = 1.0 - std::exp(-1.0 / (0.018 * rate));
		rpm += (t.rpm - rpm) * k; load += (t.load - load) * k; sq += (t.squeal - sq) * k;
		spd += (t.speed - spd) * k; rum += (t.rumble - rum) * k; gain += (t.gain - gain) * k;

		// Four-stroke flat six: a 720 degree cycle with six slightly unequal pulses.
		static const double off[6] = {0.000, 0.1672, 0.3328, 0.5004, 0.6661, 0.8338};
		static const double amp[6] = {1.00, 0.91, 0.97, 0.94, 1.03, 0.89};
		phase += rpm / 120.0 / rate;
		if (phase >= 1.0) phase -= 1.0;
		const double noise = rng.next01() * 2.0 - 1.0;
		double pulse = 0;
		for (int c = 0; c < 6; ++c)
		{
			double d = phase - off[c];
			if (d < 0) d += 1.0;
			if (d < 0.16) // blow-down: fast attack, exponential tail
				pulse += amp[c] * (d < 0.012 ? d / 0.012 : std::exp(-(d - 0.012) * 34.0)) * (1.0 + 0.25 * noise * load);
		}
		const double drive = 0.35 + 0.65 * load;
		const double raw = (pulse - 0.32) * drive;
		const double open = 0.10 + 0.32 * load + 0.00003 * rpm;
		lp += (raw - lp) * std::min(0.9, open);
		double e = 1.1 * lp + 1.5 * exhaust1.run(raw) + 1.3 * exhaust2.run(raw) + (0.5 + 0.9 * load) * exhaust3.run(raw);
		e += intake.run(noise * pulse) * load * 0.9;
		e += 0.035 * std::sin(2 * kPi * phase * 27.0) * saturate(rpm / 9000.0); // timing-gear whine
		e = std::tanh(e * (1.0 + 1.4 * load)) * (0.30 + 0.30 * load + 0.20 * rpm / 9000.0);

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
