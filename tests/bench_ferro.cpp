// Medida de CPU del motor de Ferro: make bench
#include "../src/FerroEngine.hpp"
#include <chrono>
#include <cstdio>
using namespace metcha::ferro;

static double run(TapeEngine& e, TapeEngine::In in, int N) {
	float o[2]; double acc = 0;
	auto t0 = std::chrono::steady_clock::now();
	for (int n = 0; n < N; n++) {
		in.l = in.r = 0.3f * std::sin(n * 0.01f);
		if ((n & 15) == 0) in.slide = 0.3f + 0.1f * std::sin(n * 1e-5f);
		e.process(in, o);
		acc += o[0];
	}
	auto t1 = std::chrono::steady_clock::now();
	if (acc == 12345.0) printf("!");
	return std::chrono::duration<double, std::nano>(t1 - t0).count() / N;
}

int main() {
	const float sr = 48000.f;
	TapeEngine e;
	e.reel.alloc(sr);
	e.setSampleRate(sr);
	TapeEngine::In in;
	in.sos = 0.f;
	e.startRec(false);
	float o[2];
	for (int n = 0; n < (int) (60 * sr); n++) { in.l = 4.f * std::sin(n * 0.05f); in.r = in.l; e.process(in, o); }
	e.stopRec();
	for (int i = 0; i < 1000; i++) e.process(in, o);
	in.sos = 1.f;
	const int N = (int) sr * 10;
	struct { const char* name; float gene, morph, speed; } cases[] = {
		{"cinta (empalme entero, 1:1)", 0.f, 0.2f, 1.f},
		{"genes cortos, MORPH 9:00", 0.6f, 0.2f, 1.3f},
		{"MORPH 1:00 (3 copias)", 0.5f, 0.6f, -0.8f},
		{"MORPH maximo (4 copias + tono)", 0.5f, 1.f, 1.f},
	};
	for (auto& c : cases) {
		in.gene = c.gene; in.morph = c.morph; in.speed = c.speed;
		double ns = run(e, in, N);
		printf("%-34s %6.1f ns/muestra = %5.2f %% de una muestra a 48 kHz\n", c.name, ns, ns / (1e9 / sr) * 100.0);
	}
	return 0;
}
