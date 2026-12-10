// Ejemplos de audio de Metcha Ferro sin Rack: make demo
// Graba dos empalmes sintetizados en el carrete y renderiza cada zona a WAV.
#include "../src/FerroEngine.hpp"
#include "../src/WavIO.hpp"
#include <cstdio>
#include <string>
#include <vector>
using namespace metcha::ferro;

static const float SR = 48000.f;
static const float OUT_SCALE = 0.16f;   // voltios -> muestra WAV

// Melodía de sierra pulsada (empalme 1)
static void melody(int n, float& l, float& r) {
	static const float notes[] = {57, 60, 64, 67, 69, 67, 64, 62};
	float t = n / SR;
	int step = (int) (t / 0.5f) % 8;
	float tt = std::fmod(t, 0.5f);
	float f = 440.f * std::exp2((notes[step] - 69.f) / 12.f);
	float ph = std::fmod(t * f, 1.f);
	float s = (2.f * ph - 1.f) * std::exp(-tt * 6.f);
	l = 4.f * s;
	r = 4.f * s * 0.9f;
}

// Acordes con percusión suave (empalme 2)
static void chords(int n, float& l, float& r) {
	float t = n / SR;
	float tt = std::fmod(t, 0.25f);
	float kick = std::sin(2.f * PI_F * (50.f + 80.f * std::exp(-tt * 30.f)) * tt) * std::exp(-tt * 12.f);
	int bar = (int) (t / 2.f) % 2;
	float base = bar ? 48.f : 53.f;
	float pad = 0.f;
	const float iv[3] = {0, 4, 7};
	for (int i = 0; i < 3; i++)
		pad += std::sin(2.f * PI_F * 440.f * std::exp2((base + 12.f + iv[i] - 69.f) / 12.f) * t);
	l = 3.f * kick + 0.9f * pad;
	r = 3.f * kick + 0.9f * pad * 0.95f;
}

struct Render {
	std::vector<float> L, R;
	void push(const float o[2]) { L.push_back(o[0] * OUT_SCALE); R.push_back(o[1] * OUT_SCALE); }
};

static void makeReel(TapeEngine& e) {
	e.reel.alloc(SR);
	e.setSampleRate(SR);
	TapeEngine::In in;
	in.sos = 0.f;
	float o[2];
	e.startRec(false);
	for (int i = 0; i < (int) (4 * SR); i++) { melody(i, in.l, in.r); e.process(in, o); }
	e.stopRec();
	for (int i = 0; i < 2000; i++) { in.l = in.r = 0.f; e.process(in, o); }
	e.startRec(true);
	for (int i = 0; i < (int) (4 * SR); i++) { chords(i, in.l, in.r); e.process(in, o); }
	e.stopRec();
	for (int i = 0; i < 2000; i++) { in.l = in.r = 0.f; e.process(in, o); }
}

static bool save(const std::string& dir, const char* name, const Render& r) {
	std::string p = dir + "/" + name;
	bool ok = writeWav(p, r.L.data(), r.R.data(), (int) r.L.size(), (int) SR, {});
	printf("%s %s\n", ok ? "escrito" : "ERROR", p.c_str());
	return ok;
}

typedef void (*Setter)(TapeEngine& e, TapeEngine::In& in, int n);

static Render run(float sec, int splice, Setter set) {
	TapeEngine e;
	makeReel(e);
	e.setPending(splice);
	e.retrigger();
	TapeEngine::In in;
	in.sos = 1.f;
	Render r;
	float o[2];
	for (int n = 0; n < (int) (sec * SR); n++) {
		in.l = in.r = 0.f;
		set(e, in, n);
		e.process(in, o);
		r.push(o);
	}
	return r;
}

int main(int argc, char** argv) {
	std::string dir = argc > 1 ? argv[1] : "demos";
	int bad = 0;

	// 1) bucle de cinta: empalme 1 a 1:1, gen entero
	bad += !save(dir, "1-tape-loop.wav", run(10, 0, [](TapeEngine&, TapeEngine::In&, int) {}));

	// 2) vari-speed: 1:1, al revés, -1 octava aprox., +12
	bad += !save(dir, "2-vari-speed.wav", run(12, 0, [](TapeEngine&, TapeEngine::In& in, int n) {
		float t = n / SR;
		in.speed = t < 3 ? 1.f : t < 6 ? -1.f : t < 9 ? variSpeed(0.27f) : variSpeed(1.f);
	}));

	// 3) genes cortos y SLIDE recorriendo el empalme
	bad += !save(dir, "3-gene-slide.wav", run(12, 0, [](TapeEngine&, TapeEngine::In& in, int n) {
		in.gene = 0.55f;
		in.slide = (n / SR) / 12.f;
	}));

	// 4) nube de MORPH: genes solapados con variaciones de tono
	bad += !save(dir, "4-morph-cloud.wav", run(12, 0, [](TapeEngine&, TapeEngine::In& in, int) {
		in.gene = 0.5f;
		in.morph = 0.92f;
	}));

	// 5) reloj: estiramiento de tiempo sincronizado (CLK cada 0,5 s), tono +5 semitonos
	bad += !save(dir, "5-clock-time-stretch.wav", run(12, 1, [](TapeEngine& e, TapeEngine::In& in, int n) {
		in.clockConnected = true;
		in.morph = 0.5f;
		in.speed = variSpeed(0.5f + 5.f / 24.f);
		if (n % (int) (0.5f * SR) == 0) e.clockTick();
	}));

	// 6) ORGANIZE: salta entre los dos empalmes cada 2 s con genes medianos
	bad += !save(dir, "6-organize.wav", run(12, 0, [](TapeEngine&, TapeEngine::In& in, int n) {
		in.gene = 0.3f;
		in.organize = ((int) (n / (2.f * SR)) % 2) ? 1.f : 0.f;
	}));

	// 7) S.O.S.: graba encima del bucle (S.O.S. a las 12:00) y luego escucha la mezcla
	bad += !save(dir, "7-sound-on-sound.wav", run(12, 0, [](TapeEngine& e, TapeEngine::In& in, int n) {
		int a = (int) (4 * SR), b = (int) (8 * SR);
		if (n == a) e.startRec(false);
		if (n >= a && n < b) {
			chords(n - a, in.l, in.r);
			in.sos = 0.5f;
		}
		else
			in.sos = 1.f;
		if (n == b) e.stopRec();
	}));

	return bad;
}
