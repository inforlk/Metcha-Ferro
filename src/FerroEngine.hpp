// Metcha Ferro: motor de audio (sin dependencias de Rack, para poder probarlo
// y medir la CPU fuera del programa).
//
// Conceptos:
//   Carrete (reel)  buffer estéreo de hasta 2,9 minutos.
//   Empalme (splice) tramo del carrete delimitado por marcas. Hasta 300.
//   Gen (gene)      trozo de un empalme que se repite. GENE SIZE lo acorta,
//                   SLIDE lo desplaza, MORPH solapa o separa genes sucesivos.
//
// Todo lo que toca el carrete se hace desde el hilo de audio, salvo las
// operaciones pesadas (cargar/guardar WAV, borrar audio de un empalme,
// cambiar de frecuencia de muestreo), que el módulo hace en otro hilo con
// el carrete bloqueado.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace metcha {
namespace ferro {

static const float PI_F = 3.14159265358979f;
static const float REEL_SEC = 174.f;        // 2,9 minutos
static const int MAX_SPLICES = 300;
static const int MAX_VOICES = 8;
static const int OV_BINS = 4096;            // resolución de la vista general
static const float MIN_GENE_SEC = 0.001f;   // gen más corto (knob a tope)
static const float TS_GRAIN_SEC = 0.05f;    // grano del modo time stretch

inline float clamp01(float x) { return x < 0.f ? 0.f : (x > 1.f ? 1.f : x); }

// VARI-SPEED: posición de knob -1..1 -> velocidad con signo.
// Centro = parado; ±0,5 (las 2:30 / 9:30) = 1:1; extremos = +12 semitonos;
// hacia el centro baja hasta -26 semitonos y luego se para.
inline float variSpeed(float x) {
	float a = std::fabs(x);
	if (a < 0.01f) return 0.f;
	float semis = a >= 0.5f ? (std::min(a, 1.f) - 0.5f) * 24.f : -26.f * (0.5f - a) / 0.5f;
	float s = std::exp2(semis / 12.f) * std::min(1.f, (a - 0.01f) / 0.04f);
	return x < 0.f ? -s : s;
}

// MORPH 0..1 -> relación de solape (genes sonando a la vez).
//   0     -> 0,5 (hueco de silencio entre genes)
//   0,2   -> 1   (bucle continuo, las 9:00)
//   0,5   -> 2   (las 12:00, aparece una tercera copia)
//   0,6   -> 3   (la 1:00, tres copias repartidas y paneadas)
//   0,75+ -> 4   (las 2:30, cuarta copia y variación de tono hacia arriba)
inline float morphRatio(float m) {
	m = clamp01(m);
	if (m < 0.2f) return 0.5f + 2.5f * m;
	if (m < 0.5f) return 1.f + (m - 0.2f) / 0.3f;
	if (m < 0.6f) return 2.f + (m - 0.5f) / 0.1f;
	if (m < 0.75f) return 3.f + (m - 0.6f) / 0.15f;
	return 4.f;
}

struct Reel {
	std::vector<float> L, R;
	int cap = 0;          // muestras máximas
	int len = 0;          // muestras grabadas
	int marks[MAX_SPLICES] = {0};   // inicio de cada empalme (marks[0] = 0)
	int nSplices = 0;
	float ov[OV_BINS] = {0};        // pico por tramo, para la pantalla
	int binFrames = 1;

	void alloc(float sr) {
		cap = (int) (REEL_SEC * sr);
		L.assign(cap, 0.f);
		R.assign(cap, 0.f);
		binFrames = cap / OV_BINS + 1;
		clear();
	}
	void clear() {
		len = 0;
		nSplices = 0;
		std::memset(ov, 0, sizeof(ov));
	}
	int start(int i) const { return (i >= 0 && i < nSplices) ? marks[i] : 0; }
	int end(int i) const { return (i + 1 < nSplices) ? marks[i + 1] : len; }
	void rebuildOverview() {
		std::memset(ov, 0, sizeof(ov));
		for (int i = 0; i < len; i++) {
			float a = std::max(std::fabs(L[i]), std::fabs(R[i]));
			float& b = ov[i / binFrames];
			if (a > b) b = a;
		}
	}
	inline void touchOverview(int pos, float a) {
		int b = pos / binFrames;
		if (pos % binFrames == 0) ov[b] = 0.f;
		if (a > ov[b]) ov[b] = a;
	}
	// Inserta una marca en pos (si cabe y no queda pegada a otra). Devuelve el índice
	// del empalme que empieza en pos o -1.
	int insertMark(int pos, int minGap) {
		if (nSplices >= MAX_SPLICES || pos <= minGap || pos >= len - minGap) return -1;
		int i = 1;
		while (i < nSplices && marks[i] < pos) i++;
		if (pos - marks[i - 1] < minGap) return -1;
		if (i < nSplices && marks[i] - pos < minGap) return -1;
		for (int k = nSplices; k > i; k--) marks[k] = marks[k - 1];
		marks[i] = pos;
		nSplices++;
		return i;
	}
	void removeMark(int i) {   // une el empalme i con el anterior
		if (i <= 0 || i >= nSplices) return;
		for (int k = i; k < nSplices - 1; k++) marks[k] = marks[k + 1];
		nSplices--;
	}
	// Borra el audio del empalme i (operación pesada: memmove).
	void deleteSplice(int i) {
		if (i < 0 || i >= nSplices) return;
		int s0 = start(i), s1 = end(i), n = s1 - s0;
		std::memmove(&L[s0], &L[s1], sizeof(float) * (len - s1));
		std::memmove(&R[s0], &R[s1], sizeof(float) * (len - s1));
		len -= n;
		for (int k = i; k < nSplices - 1; k++) marks[k] = marks[k + 1] - n;
		nSplices--;
		if (nSplices > 0) marks[0] = 0;
		if (len <= 0) clear();
		rebuildOverview();
	}
};

struct Voice {
	bool active = false;
	bool tape = false;     // gen = empalme entero: el progreso depende de la velocidad
	bool killing = false;  // retrigger: se apaga en 2 ms
	double pos = 0.0;      // posición en el carrete (muestras)
	int s0 = 0, s1 = 0;    // límites del empalme (se repite dentro)
	double p = 0.0;      // progreso del gen (0..1 + cola de fundido; double: en float se desfasa en empalmes largos)
	float dp = 0.f;        // avance por muestra (modo tiempo)
	float ff = 0.f;        // fracción de fundido
	float pitch = 1.f;     // multiplicador (variación de tono de MORPH)
	float gL = 1.f, gR = 1.f;
	float kill = 1.f;
};

struct TapeEngine {
	Reel reel;
	float sr = 48000.f;

	// opciones (equivalentes al options.txt del hardware)
	int ckop = 0;        // 0 híbrido, 1 solo gene shift, 2 solo time stretch
	int pmod = 0;        // 0 clásico, 1 momentáneo, 2 bucle por disparo
	int cvop = 0;        // 0 envolvente, 1 rampa por gen
	bool inop = false;   // grabar solo la entrada (no la mezcla S.O.S.)
	bool omod = false;   // ORGANIZE/SHIFT inmediatos
	bool gnsm = false;   // ventanas de gen más suaves

	struct In {
		float l = 0.f, r = 0.f;     // voltios
		float sos = 1.f;            // 0 = solo entrada, 1 = solo bucle
		float gene = 0.f;           // 0 = empalme entero
		float speed = 1.f;          // con signo
		float slide = 0.f;
		float morph = 0.2f;
		float organize = 0.f;
		bool play = true;
		bool clockConnected = false;
		float pm = 0.f;             // modulación de fase (muestras)
	};

	// --- estado de reproducción
	Voice voice[MAX_VOICES];
	int cur = 0, pending = -1, lastOrg = -1;
	int geneIndex = 0;
	double sched = 0.0;
	bool running = true, lastPlay = true, spawnNow = true;
	float leadP = 0.f;          // progreso del gen más reciente (CV OUT rampa)
	double leadPos = 0.0;
	int lead = -1;
	uint32_t rng = 0x1234567u;
	int panStep = 0;
	float mcr[3] = {2.f, 3.f, 4.f};   // afinación de los genes 2..4 con MORPH alto (0,0625..16, <0 = al revés)
	int fullFlash = 0;                // carrete lleno: las ventanas parpadean

	// derivados (solo se recalculan cuando cambia algo)
	float dGene = -1.f, dMorph = -1.f, dSlide = -1.f;
	int dCur = -1, dLen = -1;
	bool tape = true;
	float geneSamples = 1.f, ratio = 1.f, ff = 0.01f, gain = 1.f, slideFrac = 0.f;

	// --- reloj
	int sinceClock = 1 << 30;
	int clockPeriod = 0;
	int tsTime = 0;
	bool clocked = false, ts = false;

	// --- grabación
	enum { REC_OFF, REC_TLA, REC_NEW };
	int recMode = REC_OFF;
	bool recStopping = false, recInitial = false;
	float recGain = 0.f, recStep = 0.f;
	int recPos = 0, recS0 = 0, recS1 = 0, recSplice = 0;
	bool dirty = false;          // el carrete ha cambiado desde la última vez que se guardó

	// --- salidas auxiliares
	int eosgTimer = 0;
	float env = 0.f, aAtt = 0.f, aRel = 0.f;
	float cvOut = 0.f;
	int spliceFlash = 0;

	void setSampleRate(float s) {
		sr = s;
		aAtt = 1.f - std::exp(-1.f / (0.004f * sr));
		aRel = 1.f - std::exp(-1.f / (0.12f * sr));
		recStep = 1.f / (0.005f * sr);
		dLen = -1;
	}
	TapeEngine() { setSampleRate(48000.f); }

	float rnd() {   // 0..1
		rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
		return (rng >> 8) * (1.f / 16777216.f);
	}

	int usableSplices() const {
		int n = reel.nSplices;
		if (recMode == REC_NEW && !recInitial) n--;   // el empalme que se está grabando no cuenta
		return n;
	}

	// ------------------------------------------------------------ acciones
	void setPending(int i) {
		if (i < 0 || i >= reel.nSplices) return;
		pending = i;
		if (omod) retrigger(false);
	}
	void nextSplice() {
		int n = usableSplices();
		if (n <= 0) return;
		int base = pending >= 0 ? pending : cur;
		setPending((base + 1) % n);
	}
	void retrigger(bool resetGene = true) {
		for (Voice& v : voice) if (v.active) v.killing = true;
		if (resetGene) geneIndex = 0;
		spawnNow = true;
		running = true;
		tsTime = 0;
	}
	void stopAll() {
		for (Voice& v : voice) if (v.active) v.killing = true;
		running = false;
	}
	void resetPlayback() {   // tras editar el carrete en otro hilo
		for (Voice& v : voice) v.active = false;
		lead = -1;
		if (cur >= reel.nSplices) cur = std::max(0, reel.nSplices - 1);
		if (pending >= reel.nSplices) pending = -1;
		lastOrg = -1;
		dLen = -1;
		spawnNow = true;
		running = true;
		recMode = REC_OFF;
	}

	// Marca en la posición de reproducción.
	void addMarker() {
		if (reel.len <= 0 || recMode == REC_NEW) return;
		int pos = lead >= 0 && voice[lead].active ? (int) voice[lead].pos : (int) leadPos;
		int i = reel.insertMark(pos, (int) (0.01f * sr));
		if (i >= 0) {
			dirty = true;
			if (pending >= i) pending++;
			if (i == cur + 1) cur = i;     // la cabeza sigue en la parte nueva
			else if (i <= cur) cur++;      // el empalme actual sigue siendo el mismo audio
			lastOrg = -2;                  // ORGANIZE se reparte de nuevo sin saltar
			dLen = -1;
		}
	}
	void deleteNextMarker() {   // une el empalme actual con el siguiente
		if (cur + 1 < reel.nSplices && recMode != REC_NEW) {
			reel.removeMark(cur + 1);
			if (pending > cur) pending--;
			lastOrg = -2;
			dirty = true;
			dLen = -1;
		}
	}
	void deleteAllMarkers() {
		if (reel.len > 0 && recMode != REC_NEW) {
			reel.nSplices = 1;
			cur = 0;
			pending = -1;
			lastOrg = -2;
			dirty = true;
			dLen = -1;
		}
	}
	void clearReel() {
		recMode = REC_OFF;
		reel.clear();
		for (Voice& v : voice) v.active = false;
		cur = 0; pending = -1; lead = -1;
		dirty = true;
	}

	void startRec(bool newSplice) {
		if (recMode != REC_OFF) return;
		recInitial = false;
		if (reel.len == 0 || reel.nSplices == 0) {
			newSplice = true;
			recInitial = true;
		}
		if (newSplice) {
			if (reel.len >= reel.cap - (int) (0.05f * sr)) return;
			if (recInitial) {
				reel.len = 0;
				reel.nSplices = 1;
				reel.marks[0] = 0;
				recSplice = 0;
			}
			else {
				if (reel.nSplices >= MAX_SPLICES) return;
				recSplice = reel.nSplices;
				reel.marks[reel.nSplices++] = reel.len;
			}
			recPos = reel.len;
			recMode = REC_NEW;
		}
		else {
			recSplice = cur;
			recS0 = reel.start(cur);
			recS1 = reel.end(cur);
			if (recS1 - recS0 < 16) return;
			int p = lead >= 0 && voice[lead].active ? (int) voice[lead].pos : recS0;
			recPos = (p >= recS0 && p < recS1) ? p : recS0;
			recMode = REC_TLA;
		}
		recGain = 0.f;
		recStopping = false;
		dirty = true;
	}
	void stopRec() {
		if (recMode != REC_OFF) recStopping = true;
	}
	void toggleRec(bool newSplice) {
		if (recMode != REC_OFF && !recStopping) stopRec();
		else if (recMode == REC_OFF) startRec(newSplice);
	}
	void finishRec() {
		if (recMode == REC_NEW) {
			int s0 = reel.marks[recSplice];
			if (reel.len - s0 < (int) (0.02f * sr)) {   // demasiado corto: se descarta
				reel.len = s0;
				reel.nSplices = recSplice;
				if (reel.len <= 0) reel.clear();
			}
			else if (recInitial) {
				cur = 0;
				pending = -1;
				retrigger();
			}
			else
				setPending(recSplice);
		}
		recMode = REC_OFF;
		recStopping = false;
		lastOrg = -2;
		dLen = -1;
	}

	void clockTick() {
		if (sinceClock < (int) (5.f * sr)) clockPeriod = sinceClock;
		sinceClock = 0;
		clocked = true;
		if (ts) {
			tsTime = 0;
			eosgTimer = (int) (0.005f * sr);
			spliceFlash = (int) (0.03f * sr);
		}
		else {
			geneIndex++;
			retrigger(false);
		}
	}

	// ------------------------------------------------------------ audio
	void updateDerived(const In& in) {
		int s0 = reel.start(cur), s1 = reel.end(cur), len = s1 - s0;
		float g = clamp01(in.gene);
		bool geneCh = (g != dGene || len != dLen || cur != dCur);
		if (geneCh) {
			dGene = g;
			dLen = len;
			dCur = cur;
			tape = g < 0.01f;
			float spliceSec = std::max(len, 1) / sr;
			float sec = spliceSec > MIN_GENE_SEC ? spliceSec * std::pow(MIN_GENE_SEC / spliceSec, g) : spliceSec;
			geneSamples = std::max(4.f, sec * sr);
			if (gnsm) ff = 0.5f;
			else ff = std::min(0.5f, std::max(0.0015f, std::min(0.02f, sec * 0.08f)) / sec);
		}
		if (in.morph != dMorph) {
			dMorph = in.morph;
			ratio = morphRatio(in.morph);
			gain = 1.f / std::sqrt(std::max(1.f, ratio));
		}
		// SLIDE mueve en vivo todas las cabezas (scrub)
		float sl = clamp01(in.slide);
		if (sl != dSlide) {
			float d = (dSlide < 0.f) ? 0.f : sl - dSlide;
			dSlide = sl;
			slideFrac = sl;
			if (d != 0.f)
				for (Voice& v : voice)
					if (v.active) {
						int n = v.s1 - v.s0;
						v.pos = wrap(v.pos + d * n, v.s0, n);
					}
		}
	}

	static inline double wrap(double p, int s0, int n) {
		double x = p - s0;
		if (x >= n || x < 0.0) x -= std::floor(x / n) * n;
		return s0 + x;
	}

	void spawn(const In& in) {
		if (pending >= 0 && pending < reel.nSplices) {
			cur = pending;
			geneIndex = 0;
		}
		pending = -1;
		updateDerived(in);
		int s0 = reel.start(cur), s1 = reel.end(cur), n = s1 - s0;
		if (n < 8) return;
		// voz libre (o la más antigua)
		int vi = 0;
		float best = -1.f;
		for (int i = 0; i < MAX_VOICES; i++) {
			if (!voice[i].active) { vi = i; best = 1e9f; break; }
			float age = voice[i].p + (voice[i].killing ? 10.f : 0.f);
			if (age > best) { best = age; vi = i; }
		}
		Voice& v = voice[vi];
		v = Voice();
		v.active = true;
		v.s0 = s0;
		v.s1 = s1;
		bool rev = in.speed < 0.f;
		double base;
		if (ts) {
			double regLen = tape ? n : std::min((double) n, (double) geneSamples);
			double phase = clockPeriod > 0 ? std::min(0.999, (double) tsTime / clockPeriod) : 0.0;
			if (rev) phase = 1.0 - phase;
			base = slideFrac * n + (tape ? 0.0 : geneIndex * (double) geneSamples) + phase * regLen;
			v.tape = false;
			v.dp = 1.f / (TS_GRAIN_SEC * sr);
			v.ff = 0.5f;
		}
		else {
			base = slideFrac * n + (tape ? 0.0 : geneIndex * (double) geneSamples);
			if (rev) base += (tape ? n : geneSamples) - 1.0;
			v.tape = tape;
			v.dp = tape ? 0.f : 1.f / geneSamples;
			v.ff = tape ? std::min(0.5f, 0.004f * sr * std::max(std::fabs(in.speed), 0.05f) / n) : ff;
		}
		v.pos = wrap(s0 + base, s0, n);
		// MORPH alto: paneo de las copias y variación de tono hacia arriba
		float m = in.morph;
		float spread = clamp01((m - 0.55f) / 0.15f) * 0.85f;   // paneo desde la 1:00
		static const float panSeq[4] = {0.f, -1.f, 1.f, -0.4f};
		int slot = panStep++ & 3;
		float pan = panSeq[slot] * spread;
		v.gL = std::min(1.f, 1.f - pan) * gain;
		v.gR = std::min(1.f, 1.f + pan) * gain;
		float pr = clamp01((m - 0.75f) / 0.25f);
		// genes 2..4: relación de afinación mcr1..mcr3 (negativa = al revés), al azar
		if (pr > 0.f && !ts && slot > 0 && rnd() < 0.25f + 0.6f * pr)
			v.pitch = mcr[slot - 1];
		lead = vi;
		leadP = 0.f;
	}

	inline void read(const Voice& v, double pos, float& l, float& r) const {
		int n = v.s1 - v.s0;
		int i = (int) pos;
		float f = (float) (pos - i);
		int i0 = i - 1, i2 = i + 1, i3 = i + 2;
		if (i0 < v.s0 || i3 >= v.s1) {
			auto w = [&](int k) { k -= v.s0; k %= n; if (k < 0) k += n; return k + v.s0; };
			i0 = w(i0); i = w(i); i2 = w(i2); i3 = w(i3);
		}
		const float* L = reel.L.data();
		const float* R = reel.R.data();
		// Hermite de 4 puntos
		float c1, c2, c3;
		c1 = 0.5f * (L[i2] - L[i0]);
		c2 = L[i0] - 2.5f * L[i] + 2.f * L[i2] - 0.5f * L[i3];
		c3 = 0.5f * (L[i3] - L[i0]) + 1.5f * (L[i] - L[i2]);
		l = ((c3 * f + c2) * f + c1) * f + L[i];
		c1 = 0.5f * (R[i2] - R[i0]);
		c2 = R[i0] - 2.5f * R[i] + 2.f * R[i2] - 0.5f * R[i3];
		c3 = 0.5f * (R[i3] - R[i0]) + 1.5f * (R[i] - R[i2]);
		r = ((c3 * f + c2) * f + c1) * f + R[i];
	}

	static inline float window(float p, float ff) {
		if (p < ff) { float s = std::sin(0.5f * PI_F * p / ff); return s * s; }
		if (p <= 1.f) return 1.f;
		float x = (1.f + ff - p) / ff;
		if (x <= 0.f) return 0.f;
		float s = std::sin(0.5f * PI_F * x);
		return s * s;
	}

	// Una muestra. out[0..1] = salida (V), devuelve también EOSG / CV en campos.
	void process(const In& in, float out[2]) {
		if (sinceClock < (1 << 30)) sinceClock++;
		int limit = std::max((int) (3.5f * sr), clockPeriod * 2);
		clocked = in.clockConnected && clockPeriod > 0 && sinceClock < limit;
		ts = clocked && clockPeriod <= (int) (3.5f * sr) && (ckop == 2 || (ckop == 0 && in.morph > 0.5f));   // por encima de 2/1 (12:00)
		if (ts) tsTime++;

		// PLAY
		bool ph = in.play;
		if (ph && !lastPlay) retrigger();
		if (!ph && lastPlay && pmod == 1) stopAll();
		lastPlay = ph;

		// ORGANIZE (reparte los empalmes por igual en el recorrido)
		int n = usableSplices();
		if (n > 0) {
			int idx = std::min(n - 1, (int) (clamp01(in.organize) * n));
			if (idx != lastOrg) {
				bool resync = lastOrg == -2;
				bool first = lastOrg == -1;
				lastOrg = idx;
				if (!resync && (!first || idx != cur)) setPending(idx);
			}
		}

		float pl = 0.f, pr = 0.f;
		bool monitorOnly = recMode == REC_NEW && recInitial;
		if (!monitorOnly && reel.len > 16 && reel.nSplices > 0 && cur < reel.nSplices) {
			updateDerived(in);
			float aspd = std::fabs(in.speed);
			double dsched;
			float r;
			if (ts) { r = 2.f; dsched = 1.0 / (TS_GRAIN_SEC * sr); }
			else {
				r = ratio;
				int len = reel.end(cur) - reel.start(cur);
				dsched = tape ? aspd / std::max(len, 1) : 1.0 / geneSamples;
			}
			sched += dsched;
			if (spawnNow) {
				spawnNow = false;
				sched = 0.0;
				spawn(in);
			}
			else if (running && sched >= 1.0 / r) {
				bool allowed = (pmod == 2) || ph;
				if (allowed) {
					sched = 0.0;
					if (!ts) {
						// pulso de 5 ms, o la mitad del intervalo si los genes son más cortos
						eosgTimer = std::max(1, (int) std::min(0.005f * sr, 0.5f / (float) dsched / r));
						spliceFlash = (int) (0.03f * sr);
					}
					spawn(in);
				}
				else
					running = false;
			}

			for (int i = 0; i < MAX_VOICES; i++) {
				Voice& v = voice[i];
				if (!v.active) continue;
				float sp = in.speed * v.pitch;
				int vn = v.s1 - v.s0;
				if (v.tape) v.p += std::fabs((double) sp) / vn;
				else v.p += v.dp;
				float e = window((float) v.p, v.ff);
				if (v.killing) {
					v.kill -= 1.f / (0.002f * sr);
					if (v.kill <= 0.f) { v.active = false; continue; }
					e *= v.kill;
				}
				if (v.p >= 1.f + v.ff) { v.active = false; continue; }
				float l, rr;
				double rp = v.pos;
				if (in.pm != 0.f) rp = wrap(rp + in.pm, v.s0, vn);
				read(v, rp, l, rr);
				pl += l * e * v.gL;
				pr += rr * e * v.gR;
				v.pos += sp;
				if (v.pos >= v.s1 || v.pos < v.s0) v.pos = wrap(v.pos, v.s0, vn);
			}
			if (lead >= 0 && voice[lead].active) {
				leadP = voice[lead].p;
				leadPos = voice[lead].pos;
			}
		}

		// S.O.S.: mezcla de entrada y bucle (también es lo que se graba)
		float sos = clamp01(in.sos);
		float initialOnly = (recMode == REC_NEW && recInitial) ? 0.f : 1.f;
		float mixL = in.l * (1.f - sos * initialOnly) + pl * sos;
		float mixR = in.r * (1.f - sos * initialOnly) + pr * sos;

		if (recMode != REC_OFF) record(in, mixL, mixR);

		out[0] = mixL;
		out[1] = mixR;

		// CV OUT y EOSG
		float a = std::max(std::fabs(mixL), std::fabs(mixR));
		env += (a > env ? aAtt : aRel) * (a - env);
		if (cvop == 1) cvOut = 8.f * clamp01(leadP);
		else cvOut = std::min(8.f, env * 1.6f);
		if (eosgTimer > 0) eosgTimer--;
		if (spliceFlash > 0) spliceFlash--;
		if (fullFlash > 0) fullFlash--;
	}

	inline void record(const In& in, float mixL, float mixR) {
		float wl = inop ? in.l : mixL;
		float wr = inop ? in.r : mixR;
		if (recInitial) { wl = in.l; wr = in.r; }
		if (recStopping) {
			recGain -= recStep;
			if (recGain <= 0.f) { finishRec(); return; }
		}
		else if (recGain < 1.f)
			recGain = std::min(1.f, recGain + recStep);
		float* L = reel.L.data();
		float* R = reel.R.data();
		if (recMode == REC_TLA) {
			L[recPos] += recGain * (wl - L[recPos]);
			R[recPos] += recGain * (wr - R[recPos]);
			reel.touchOverview(recPos, std::max(std::fabs(L[recPos]), std::fabs(R[recPos])));
			if (++recPos >= recS1) recPos = recS0;
		}
		else {
			L[recPos] = recGain * wl;
			R[recPos] = recGain * wr;
			reel.touchOverview(recPos, std::max(std::fabs(L[recPos]), std::fabs(R[recPos])));
			recPos++;
			reel.len = recPos;
			if (recPos >= reel.cap) { finishRec(); fullFlash = (int) (1.5f * sr); }
			else if (!recStopping && recPos >= reel.cap - (int) (1.f / recStep) - 2) { stopRec(); fullFlash = (int) (1.5f * sr); }
		}
	}
};

} // namespace ferro
} // namespace metcha
