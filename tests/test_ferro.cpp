// Pruebas del motor de Metcha Ferro sin abrir Rack: make test
#include "../src/FerroEngine.hpp"
#include <cstdio>
#include <cstdlib>
using namespace metcha::ferro;

static int fails = 0;
#define CHECK(c, msg) do { if (c) printf("ok    %s\n", msg); else { printf("FALLO %s\n", msg); fails++; } } while (0)

static const float SR = 48000.f;

static float sine(int n, float f) { return 5.f * std::sin(2.f * PI_F * f * n / SR); }

// Graba 'sec' segundos de seno en un carrete vacío.
static void recordSine(TapeEngine& e, TapeEngine::In& in, float sec, float f, int& t) {
	float o[2];
	e.startRec(false);
	int N = (int) (sec * SR);
	for (int i = 0; i < N; i++, t++) {
		in.l = in.r = sine(t, f);
		e.process(in, o);
	}
	e.stopRec();
	for (int i = 0; i < 1000; i++, t++) { in.l = in.r = 0.f; e.process(in, o); }
}

static float rms(TapeEngine& e, TapeEngine::In& in, int N) {
	double acc = 0; float o[2];
	for (int i = 0; i < N; i++) { e.process(in, o); acc += o[0] * o[0]; }
	return std::sqrt(acc / N);
}

// frecuencia aproximada por cruces por cero
static float freq(TapeEngine& e, TapeEngine::In& in, int N) {
	float o[2], prev = 0; int z = 0;
	for (int i = 0; i < N; i++) { e.process(in, o); if (prev < 0 && o[0] >= 0) z++; prev = o[0]; }
	return z * SR / N;
}

int main() {
	CHECK(variSpeed(0.f) == 0.f, "VARI-SPEED centro = parado");
	CHECK(std::fabs(variSpeed(0.5f) - 1.f) < 1e-4f, "VARI-SPEED 2:30 = 1:1");
	CHECK(std::fabs(variSpeed(-0.5f) + 1.f) < 1e-4f, "VARI-SPEED 9:30 = 1:1 al revés");
	CHECK(std::fabs(variSpeed(1.f) - 2.f) < 1e-3f, "VARI-SPEED máximo = +12 semitonos");
	CHECK(variSpeed(0.06f) < 0.3f && variSpeed(0.06f) > 0.f, "VARI-SPEED cerca del centro ~ -26 semitonos");
	CHECK(std::fabs(morphRatio(0.2f) - 1.f) < 1e-4f && morphRatio(0.f) < 1.f && morphRatio(0.6f) > 2.9f, "MORPH: hueco / 1:1 / 3 copias");

	TapeEngine e;
	e.reel.alloc(SR);
	e.setSampleRate(SR);
	TapeEngine::In in;
	in.sos = 0.f; in.speed = 1.f; in.gene = 0.f; in.morph = 0.2f;
	int t = 0;
	float o[2];

	// 1) grabación inicial
	recordSine(e, in, 1.0f, 441.f, t);
	CHECK(e.reel.nSplices == 1 && std::abs(e.reel.len - (int) SR) < 400, "grabación inicial crea el empalme 1 (~1 s)");
	in.sos = 1.f; in.l = in.r = 0.f;
	float r1 = rms(e, in, (int) SR);
	CHECK(r1 > 3.f && r1 < 4.f, "reproduce el bucle a nivel unidad");
	float f1 = freq(e, in, (int) SR);
	CHECK(std::fabs(f1 - 441.f) < 6.f, "1:1 conserva la frecuencia");

	// 2) varispeed
	in.speed = variSpeed(1.f);
	float f2 = freq(e, in, (int) SR);
	CHECK(std::fabs(f2 - 882.f) < 12.f, "+12 semitonos dobla la frecuencia");
	in.speed = -1.f;
	float f3 = freq(e, in, (int) SR);
	CHECK(std::fabs(f3 - 441.f) < 6.f, "al revés suena (misma frecuencia)");
	in.speed = 0.f;
	for (int i = 0; i < 2000; i++) e.process(in, o);
	float a = o[0]; e.process(in, o);
	CHECK(std::fabs(o[0] - a) < 1e-3f, "parado = cinta quieta");
	in.speed = 1.f;

	// 3) gene size: genes cortos generan EOSG frecuentes
	in.gene = 0.8f;
	int eos = 0, last = 0;
	for (int i = 0; i < (int) SR; i++) { e.process(in, o); if (e.eosgTimer > 0 && last == 0) eos++; last = e.eosgTimer; }
	CHECK(eos > 20, "GENE SIZE corto = muchos EOSG");
	in.gene = 0.f;
	eos = 0; last = 0;
	for (int i = 0; i < (int) (2.5f * SR); i++) { e.process(in, o); if (e.eosgTimer > 0 && last == 0) eos++; last = e.eosgTimer; }
	printf("  eos=%d\n", eos);
	CHECK(eos >= 2 && eos <= 3, "empalme entero = un EOSG por vuelta");

	// 4) empalme nuevo + organize
	in.sos = 0.f;
	e.startRec(true);
	for (int i = 0; i < (int) (0.5f * SR); i++, t++) { in.l = in.r = sine(t, 220.f); e.process(in, o); }
	e.stopRec();
	for (int i = 0; i < 1000; i++) { in.l = in.r = 0; e.process(in, o); }
	CHECK(e.reel.nSplices == 2, "REC + SPLICE añade un empalme");
	in.sos = 1.f;
	for (int i = 0; i < (int) (1.2f * SR); i++) e.process(in, o);   // espera fin de empalme
	CHECK(e.cur == 1, "tras grabar suena el empalme nuevo");
	float f4 = freq(e, in, (int) (0.4f * SR));
	CHECK(std::fabs(f4 - 220.f) < 8.f, "el empalme nuevo tiene su audio");
	in.organize = 0.9f;
	for (int i = 0; i < 100; i++) e.process(in, o);
	in.organize = 0.1f;
	for (int i = 0; i < (int) SR; i++) e.process(in, o);
	CHECK(e.cur == 0, "ORGANIZE elige el empalme 1");
	e.nextSplice();
	for (int i = 0; i < (int) (1.2f * SR); i++) e.process(in, o);
	CHECK(e.cur == 1, "SHIFT pasa al siguiente");

	// 5) marcas
	int n0 = e.reel.nSplices;
	e.addMarker();
	CHECK(e.reel.nSplices == n0 + 1, "SPLICE añade una marca");
	e.cur = 0;
	e.deleteNextMarker();
	CHECK(e.reel.nSplices == n0, "SHIFT + SPLICE borra la marca siguiente");
	e.deleteAllMarkers();
	CHECK(e.reel.nSplices == 1, "borrar todas las marcas");

	// 6) TLA (sonido sobre sonido) a mitad de S.O.S.
	e.retrigger();
	in.sos = 0.5f; in.organize = 0.f;
	e.startRec(false);
	for (int i = 0; i < (int) SR; i++, t++) { in.l = in.r = 0.f; e.process(in, o); }
	e.stopRec();
	for (int i = 0; i < 1000; i++) e.process(in, o);
	in.sos = 1.f;
	float r6 = rms(e, in, (int) (0.5f * SR));
	CHECK(r6 > 1.f && r6 < 3.f, "TLA con S.O.S. al 50% atenúa el bucle");

	// 7) borrar audio del empalme / carrete
	int len0 = e.reel.len;
	e.reel.insertMark(len0 / 2, 100);
	e.reel.deleteSplice(1);
	e.resetPlayback();
	CHECK(e.reel.len == len0 / 2 && e.reel.nSplices == 1, "SHIFT + REC borra el audio del empalme");
	e.clearReel();
	CHECK(e.reel.len == 0, "borrar carrete");
	float r7 = rms(e, in, 4800);
	CHECK(r7 == 0.f, "carrete vacío = silencio");

	// 8) reloj: gene shift y time stretch
	in.sos = 0.f; in.morph = 0.2f;
	recordSine(e, in, 2.f, 300.f, t);
	in.sos = 1.f; in.gene = 0.5f; in.clockConnected = true;
	int gi = e.geneIndex;
	for (int k = 0; k < 4; k++) { e.clockTick(); for (int i = 0; i < 4800; i++) e.process(in, o); }
	CHECK(e.geneIndex == gi + 4 && !e.ts, "CLK con MORPH bajo = gene shift");
	in.morph = 0.7f;
	for (int k = 0; k < 4; k++) { e.clockTick(); for (int i = 0; i < 12000; i++) e.process(in, o); }
	CHECK(e.ts, "CLK con MORPH alto = time stretch");
	in.speed = 2.f;
	float f8 = freq(e, in, 9000);
	CHECK(std::fabs(f8 - 600.f) < 40.f, "time stretch: VARI-SPEED cambia solo el tono");
	in.speed = 1.f; in.clockConnected = false;

	// 9) PLAY bajo para al final
	in.morph = 0.2f; in.gene = 0.f;
	for (int i = 0; i < 100; i++) e.process(in, o);
	in.play = false;
	for (int i = 0; i < (int) (2.2f * SR); i++) e.process(in, o);
	float r9 = rms(e, in, 4800);
	CHECK(r9 < 1e-3f, "PLAY bajo: para al final del empalme");
	in.play = true;
	float r9b = rms(e, in, 4800);
	CHECK(r9b > 1.f, "PLAY alto: vuelve a sonar desde el principio");

	// 10) MORPH alto no satura y nunca da NaN
	in.morph = 1.f; in.gene = 0.6f;
	bool ok = true; float peak = 0;
	for (int i = 0; i < (int) (2 * SR); i++) { e.process(in, o); if (!std::isfinite(o[0])) ok = false; peak = std::max(peak, std::fabs(o[0])); }
	printf("  peak=%f ok=%d\n", peak, ok);
	CHECK(ok && peak < 20.f, "MORPH al máximo: estable");

	// bucle largo (8 s): el paso por el principio no debe sumar nivel
	{
		TapeEngine e2;
		e2.reel.alloc(SR);
		e2.setSampleRate(SR);
		TapeEngine::In i2;
		i2.sos = 0.f;
		int t2 = 0;
		recordSine(e2, i2, 8.f, 220.f, t2);
		i2.sos = 1.f; i2.l = i2.r = 0.f;
		float pk = 0.f;
		for (int i = 0; i < (int) (17 * SR); i++) { e2.process(i2, o); pk = std::max(pk, std::fabs(o[0])); }
		printf("  pico en bucle largo=%f\n", pk);
		CHECK(pk < 5.3f, "bucle de 8 s: sin salto de nivel al dar la vuelta");
	}

	// ---------------------------------------------------- comportamiento del manual
	auto fresh = [&](TapeEngine& x, TapeEngine::In& xi, float sec, int splices) {
		x.reel.alloc(SR);
		x.setSampleRate(SR);
		xi = TapeEngine::In();
		xi.sos = 0.f;
		int tt = 0;
		recordSine(x, xi, sec, 330.f, tt);
		for (int s = 1; s < splices; s++) x.reel.insertMark(x.reel.len * s / splices, 100);
		x.resetPlayback();
		xi.sos = 1.f; xi.l = xi.r = 0.f;
	};
	{
		TapeEngine x; TapeEngine::In xi; fresh(x, xi, 2.f, 1);
		xi.clockConnected = true; xi.gene = 0.4f;
		auto clockRun = [&](float morph, int period) {
			xi.morph = morph;
			for (int k = 0; k < 3; k++) { x.clockTick(); for (int i = 0; i < period; i++) x.process(xi, o); }
			return x.ts;
		};
		CHECK(!clockRun(0.45f, 12000), "CLK: MORPH por debajo de 2/1 (12:00) = gene shift");
		CHECK(clockRun(0.55f, 12000), "CLK: MORPH por encima de 2/1 = time stretch");
		CHECK(!clockRun(0.7f, (int) (4.f * SR)), "CLK más lento que 3,5 s: no hay time stretch");
		x.ckop = 1;
		CHECK(!clockRun(0.9f, 12000), "opción ckop 1: solo gene shift");
		x.ckop = 2;
		CHECK(clockRun(0.1f, 12000), "opción ckop 2: solo time stretch");
	}
	{
		TapeEngine x; TapeEngine::In xi; fresh(x, xi, 2.f, 1);
		xi.gene = 0.5f;
		for (int i = 0; i < 4800; i++) x.process(xi, o);
		int gl = (int) x.geneSamples;
		xi.play = false;
		bool still = false;
		for (int i = 0; i < gl / 2; i++) { x.process(xi, o); if (std::fabs(o[0]) > 0.5f) still = true; }
		for (int i = 0; i < gl; i++) x.process(xi, o);
		float rq = rms(x, xi, 2400);
		CHECK(still && rq < 1e-3f, "PLAY bajo: termina el gen y para (no corta en seco)");
		x.pmod = 1;
		xi.play = true;
		for (int i = 0; i < 4800; i++) x.process(xi, o);
		xi.play = false;
		for (int i = 0; i < 480; i++) x.process(xi, o);
		CHECK(rms(x, xi, 480) < 1e-3f, "pmod 1 (momentáneo): para al bajar el gate");
		x.pmod = 2;
		xi.play = true;
		for (int i = 0; i < 480; i++) x.process(xi, o);
		xi.play = false;
		CHECK(rms(x, xi, 3 * gl) > 1.f, "pmod 2 (bucle por disparo): sigue sonando con el gate bajo");
	}
	{
		TapeEngine x; TapeEngine::In xi; fresh(x, xi, 2.f, 4);
		CHECK(x.reel.nSplices == 4, "carrete con 4 empalmes");
		const float org[4] = {0.1f, 0.3f, 0.6f, 0.99f};
		bool good = true;
		for (int k = 0; k < 4; k++) {
			xi.organize = org[k];
			for (int i = 0; i < (int) (0.7f * SR); i++) x.process(xi, o);
			if (x.cur != k) good = false;
		}
		CHECK(good, "ORGANIZE reparte los empalmes por igual");
		x.omod = true;
		xi.organize = 0.1f;
		for (int i = 0; i < 10; i++) x.process(xi, o);
		CHECK(x.cur == 0, "omod: ORGANIZE cambia al instante");
		x.omod = false;
		xi.gene = 0.f;
		for (int i = 0; i < 100; i++) x.process(xi, o);
		x.nextSplice();
		for (int i = 0; i < 100; i++) x.process(xi, o);
		bool waited = x.cur == 0;
		for (int i = 0; i < (int) (0.6f * SR); i++) x.process(xi, o);
		CHECK(waited && x.cur == 1, "SHIFT espera al final del empalme y pasa al siguiente");
	}
	{
		TapeEngine x; TapeEngine::In xi; fresh(x, xi, 1.f, 1);
		for (int k = 0; k < 400; k++) x.reel.insertMark((int) ((k + 0.5f) * x.reel.len / 400.f), 10);
		CHECK(x.reel.nSplices <= MAX_SPLICES && MAX_SPLICES == 300, "máximo 300 empalmes");
	}
	{
		TapeEngine x; TapeEngine::In xi; fresh(x, xi, 1.f, 1);
		x.startRec(false);
		int p0 = x.recPos;
		xi.speed = -2.f;
		for (int i = 0; i < 1000; i++) x.process(xi, o);
		int moved = x.recPos - p0;
		x.stopRec();
		for (int i = 0; i < 1000; i++) x.process(xi, o);
		CHECK(moved == 1000, "la grabación va a velocidad fija aunque VARI-SPEED cambie");
		xi.speed = 1.f;
		x.inop = true;
		x.retrigger();
		x.startRec(false);
		for (int i = 0; i < (int) (1.1f * SR); i++) x.process(xi, o);
		x.stopRec();
		for (int i = 0; i < 1000; i++) x.process(xi, o);
		CHECK(rms(x, xi, 4800) < 0.05f, "inop: graba solo la entrada (bucle sustituido)");
	}
	{
		TapeEngine x; TapeEngine::In xi;
		x.reel.alloc(SR); x.setSampleRate(SR);
		xi.sos = 0.f;
		x.startRec(false);
		int N = x.reel.cap + 1000;
		for (int i = 0; i < N; i++) { xi.l = xi.r = sine(i, 200.f); x.process(xi, o); }
		float tail = std::fabs(x.reel.L[x.reel.len - 1]);
		CHECK(x.recMode == TapeEngine::REC_OFF && x.reel.len <= x.reel.cap && x.reel.len > x.reel.cap - 2000,
		      "carrete lleno (2,9 min): la grabación para sola");
		CHECK(tail < 0.05f && x.fullFlash > 0, "carrete lleno: termina con fundido y avisa en las ventanas");
		CHECK(x.reel.cap >= (int) (2.9f * 60.f * SR), "capacidad de 2,9 minutos");
	}
	{
		TapeEngine x; TapeEngine::In xi; fresh(x, xi, 2.f, 1);
		xi.gene = 0.5f; xi.morph = 0.5f;
		for (int i = 0; i < (int) SR; i++) x.process(xi, o);
		bool nopan = true;
		for (auto& v : x.voice) if (v.active && std::fabs(v.gL - v.gR) > 1e-3f) nopan = false;
		xi.morph = 0.8f;
		for (int i = 0; i < (int) SR; i++) x.process(xi, o);
		bool pan = false;
		for (auto& v : x.voice) if (v.active && std::fabs(v.gL - v.gR) > 0.1f) pan = true;
		CHECK(nopan && pan, "MORPH: sin paneo a las 12:00, paneo pasada la 1:00");
		xi.morph = 0.7f;
		x.retrigger();
		for (int i = 0; i < (int) SR; i++) x.process(xi, o);
		bool pitched = false;
		for (int i = 0; i < (int) SR; i++) { x.process(xi, o); for (auto& v : x.voice) if (v.active && v.pitch != 1.f) pitched = true; }
		CHECK(!pitched, "MORPH: sin cambios de tono antes de las 2:30");
		xi.morph = 1.f;
		x.mcr[0] = -1.f; x.mcr[1] = 0.5f; x.mcr[2] = 16.f;
		bool okm = true, seen[3] = {false, false, false};
		for (int i = 0; i < (int) (3 * SR); i++) {
			x.process(xi, o);
			if (!std::isfinite(o[0]) || std::fabs(o[0]) > 40.f) okm = false;
			for (auto& v : x.voice) if (v.active) for (int k = 0; k < 3; k++) if (v.pitch == x.mcr[k]) seen[k] = true;
		}
		CHECK(okm && seen[0] && seen[1] && seen[2], "mcr1..3: afinaciones propias (también al revés) y estable");
		CHECK(x.cvOut >= 0.f && x.cvOut <= 8.f, "CV OUT entre 0 y 8 V");
	}

	printf(fails ? "\n%d FALLOS\n" : "\nTodo bien\n", fails);
	return fails ? 1 : 0;
}
