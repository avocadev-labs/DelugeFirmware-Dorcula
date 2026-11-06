// Renders drum-synth presets through the engine and measures them, for validate_presets.py.
// Reads one preset per line on stdin: "name<TAB>model<TAB>v0 v1 ... v31" (model 0-3, values in Patch::Id order).
// Prints one tab-separated line of measurements per preset and render condition (see kConditions). With a
// directory argument it also writes each preset's default hit as a WAV file there.
// Build: see build.sh
#include "dsp/lxr/lxr_voice.h"
#include <cmath>
#include <complex>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace deluge::dsp::lxr;

namespace {

constexpr int kRate = 44100;
constexpr size_t kMaxSamples = kRate * 8; // a hit still sounding after 8 s counts as never ending
constexpr int kBands = 12;

struct Condition {
	const char* name;
	uint8_t velocity;
	float pitch; // factor the Deluge's tuning applies (2 = an octave up)
	Modulation mod;
	int chunk; // render size: the Deluge renders in varying sizes
};

// The default hit, then the ways a preset gets played on a Deluge: soft, transposed an octave each way, every
// macro pushed to either end by patch cables or automation (except Decay: at its top a hit rings for minutes, by
// design), and an odd render size.
const Condition kConditions[] = {
    {"default", 127, 1.f, {}, 64},
    {"soft", 20, 1.f, {}, 64},
    {"oct_down", 127, 0.5f, {}, 64},
    {"oct_up", 127, 2.f, {}, 64},
    {"macros_max", 127, 1.f, {127, 127, 0, 127, 127, 127}, 64},
    {"macros_min", 127, 1.f, {-127, -127, -127, -127, -127, -127}, 64},
    {"chunk_37", 127, 1.f, {}, 37},
};

struct Metrics {
	size_t samples = 0; // until the voice finished
	bool ended = false;
	int peak = 0;
	size_t clipped = 0;     // in flat runs of 3 or more at the int16 rails: hard clipping
	double len60Ms = 0;     // until the level stays 60 dB under the peak
	double rmsDb = -200;    // first 100 ms
	double dc = 0;          // mean over the hit, relative to full scale
	double f0 = 0;          // strongest periodicity 20 Hz - 2 kHz, 100-200 ms in
	double clarity = 0;     // how periodic (normalised autocorrelation at f0)
	double centroid = 0;    // spectral centroid of the first 4096 samples
	double bands[kBands]{}; // log band energies of the first 4096 samples, dB, for comparing presets
	double envDb[4]{};      // RMS at 0-10, 50-60, 200-210, 500-510 ms, dB
};

std::vector<int16_t> render(const Patch& patch, const Condition& c, bool& ended) {
	// The engine's noise comes from one shared generator: the same start makes every render comparable
	seedRandom(1);
	Voice voice;
	voice.trigger(patch, c.velocity, c.mod);
	std::vector<int16_t> out;
	std::vector<int16_t> buf(c.chunk);
	while (!voice.finished() && out.size() < kMaxSamples) {
		voice.render(buf.data(), c.chunk, patch, c.mod, c.pitch);
		out.insert(out.end(), buf.begin(), buf.end());
	}
	ended = voice.finished();
	return out;
}

void fft(std::vector<std::complex<double>>& a) {
	const size_t n = a.size();
	for (size_t i = 1, j = 0; i < n; i++) {
		size_t bit = n >> 1;
		for (; j & bit; bit >>= 1) {
			j ^= bit;
		}
		j ^= bit;
		if (i < j) {
			std::swap(a[i], a[j]);
		}
	}
	for (size_t len = 2; len <= n; len <<= 1) {
		const std::complex<double> w = std::polar(1.0, -2 * M_PI / len);
		for (size_t i = 0; i < n; i += len) {
			std::complex<double> wn = 1;
			for (size_t k = 0; k < len / 2; k++) {
				const auto u = a[i + k];
				const auto v = a[i + k + len / 2] * wn;
				a[i + k] = u + v;
				a[i + k + len / 2] = u - v;
				wn *= w;
			}
		}
	}
}

double rmsDb(const std::vector<int16_t>& s, size_t from, size_t count) {
	double sum = 0;
	size_t n = 0;
	for (size_t i = from; i < from + count && i < s.size(); i++, n++) {
		sum += double(s[i]) * s[i];
	}
	return n && sum > 0 ? 10 * std::log10(sum / n / (32768.0 * 32768.0)) : -200;
}

void spectrum(const std::vector<int16_t>& s, Metrics& m) {
	constexpr size_t kN = 4096;
	std::vector<std::complex<double>> a(kN);
	for (size_t i = 0; i < kN; i++) {
		const double w = 0.5 - 0.5 * std::cos(2 * M_PI * i / (kN - 1));
		a[i] = i < s.size() ? s[i] * w / 32768.0 : 0;
	}
	fft(a);
	double weighted = 0;
	double total = 0;
	double bandSum[kBands]{};
	for (size_t k = 1; k < kN / 2; k++) {
		const double hz = double(k) * kRate / kN;
		const double p = std::norm(a[k]);
		weighted += hz * p;
		total += p;
		// octave-ish bands from 40 Hz
		const int band = std::clamp(int(std::floor(std::log2(hz / 40.0))), 0, kBands - 1);
		bandSum[band] += p;
	}
	m.centroid = total > 0 ? weighted / total : 0;
	for (int b = 0; b < kBands; b++) {
		m.bands[b] = 10 * std::log10(bandSum[b] + 1e-12);
	}
}

void periodicity(const std::vector<int16_t>& s, Metrics& m) {
	const size_t from = kRate / 10; // after the pitch sweeps of kicks and toms
	const size_t len = kRate / 10;
	if (s.size() < from + len + kRate / 20) {
		return;
	}
	double e0 = 0;
	for (size_t i = from; i < from + len; i++) {
		e0 += double(s[i]) * s[i];
	}
	if (e0 <= 0) {
		return;
	}
	// Skip the lobe around lag 0 (the autocorrelation has to dip below zero first), then take the highest peak
	double best = 0;
	int bestLag = 0;
	bool dipped = false;
	std::vector<double> norms(kRate / 20 + 2, 0);
	for (int lag = 1; lag <= kRate / 20; lag++) {
		double r = 0;
		double e1 = 0;
		for (size_t i = from; i < from + len; i++) {
			r += double(s[i]) * s[i + lag];
			e1 += double(s[i + lag]) * s[i + lag];
		}
		norms[lag] = r / std::sqrt(e0 * e1 + 1e-9);
		dipped = dipped || norms[lag] < 0;
		if (dipped && lag >= kRate / 2000) {
			best = std::max(best, norms[lag]);
		}
	}
	// A periodic sound peaks at every multiple of its period: the first peak close to the best is the period
	dipped = false;
	for (int lag = 2; lag < kRate / 20 && bestLag == 0; lag++) {
		dipped = dipped || norms[lag] < 0;
		if (dipped && lag >= kRate / 2000 && norms[lag] >= 0.9 * best && norms[lag] >= norms[lag - 1]
		    && norms[lag] >= norms[lag + 1]) {
			bestLag = lag;
		}
	}
	m.clarity = best;
	m.f0 = bestLag ? double(kRate) / bestLag : 0;
}

Metrics measure(const std::vector<int16_t>& s, bool ended) {
	Metrics m;
	m.samples = s.size();
	m.ended = ended;
	double sum = 0;
	size_t run = 0;
	for (int16_t x : s) {
		const int a = std::abs(int(x));
		m.peak = std::max(m.peak, a);
		run = a >= 32767 ? run + 1 : 0;
		m.clipped += run == 3 ? 3 : run > 3;
		sum += x;
	}
	m.dc = s.empty() ? 0 : sum / s.size() / 32768.0;
	m.rmsDb = rmsDb(s, 0, kRate / 10);
	// length: last 10 ms window above peak - 60 dB
	const double peakDb = 20 * std::log10(std::max(m.peak, 1) / 32768.0);
	const size_t win = kRate / 100;
	for (size_t i = 0; i + win <= s.size(); i += win) {
		if (rmsDb(s, i, win) > peakDb - 60) {
			m.len60Ms = (i + win) * 1000.0 / kRate;
		}
	}
	const double at[4] = {0, 0.05, 0.2, 0.5};
	for (int k = 0; k < 4; k++) {
		m.envDb[k] = std::max(-120.0, rmsDb(s, size_t(at[k] * kRate), win));
	}
	spectrum(s, m);
	periodicity(s, m);
	return m;
}

void writeWav(const std::string& path, const std::vector<int16_t>& s) {
	FILE* f = fopen(path.c_str(), "wb");
	if (f == nullptr) {
		return;
	}
	auto w32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); };
	auto w16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
	fwrite("RIFF", 1, 4, f);
	w32(36 + s.size() * 2);
	fwrite("WAVEfmt ", 1, 8, f);
	w32(16);
	w16(1);
	w16(1);
	w32(kRate);
	w32(kRate * 2);
	w16(2);
	w16(16);
	fwrite("data", 1, 4, f);
	w32(s.size() * 2);
	fwrite(s.data(), 2, s.size(), f);
	fclose(f);
}

} // namespace

int main(int argc, char** argv) {
	const std::string wavDir = argc > 1 ? argv[1] : "";
	std::printf("name\tcondition\tsamples\tended\tpeak\tclipped\tlen60_ms\trms_db\tdc\tf0\tclarity\tcentroid");
	for (int b = 0; b < kBands; b++) {
		std::printf("\tband%d", b);
	}
	std::printf("\tenv0\tenv50\tenv200\tenv500\n");

	std::string line;
	while (std::getline(std::cin, line)) {
		std::istringstream in(line);
		std::string name;
		int model = 0;
		std::getline(in, name, '\t');
		in >> model;
		Patch patch;
		patch.model = static_cast<Model>(model);
		for (auto& v : patch.values) {
			int x = 0;
			in >> x;
			v = static_cast<uint8_t>(x);
		}
		for (const Condition& c : kConditions) {
			bool ended = false;
			const std::vector<int16_t> s = render(patch, c, ended);
			const Metrics m = measure(s, ended);
			std::printf("%s\t%s\t%zu\t%d\t%d\t%zu\t%.1f\t%.2f\t%.5f\t%.1f\t%.3f\t%.0f", name.c_str(), c.name, m.samples,
			            m.ended, m.peak, m.clipped, m.len60Ms, m.rmsDb, m.dc, m.f0, m.clarity, m.centroid);
			for (double b : m.bands) {
				std::printf("\t%.1f", b);
			}
			std::printf("\t%.1f\t%.1f\t%.1f\t%.1f\n", m.envDb[0], m.envDb[1], m.envDb[2], m.envDb[3]);
			if (!wavDir.empty() && &c == &kConditions[0]) {
				std::string file = name;
				for (char& ch : file) {
					ch = (ch == ' ' || ch == '/') ? '_' : ch;
				}
				writeWav(wavDir + "/" + file + ".wav", s);
			}
		}
	}
	return 0;
}
