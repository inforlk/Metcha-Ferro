// Lectura y escritura de WAV para los carretes de Metcha Ferro.
// Lee PCM 8/16/24/32 bits y float 32/64, mono o estéreo (o más canales: usa
// los dos primeros), y las marcas 'cue ' (las de Reaper y del hardware).
// Escribe float 32 estéreo con las marcas de empalme como 'cue '.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <cmath>

namespace metcha {
namespace ferro {

struct WavData {
	int sampleRate = 0;
	std::vector<float> L, R;
	std::vector<uint32_t> cues;
};

static inline uint32_t rd32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t) p[3] << 24); }
static inline uint16_t rd16(const uint8_t* p) { return p[0] | (p[1] << 8); }

inline bool readWav(const std::string& path, WavData& w, std::string& err) {
	FILE* f = std::fopen(path.c_str(), "rb");
	if (!f) { err = "cannot open file"; return false; }
	std::fseek(f, 0, SEEK_END);
	long size = std::ftell(f);
	std::fseek(f, 0, SEEK_SET);
	if (size < 44) { std::fclose(f); err = "file too small"; return false; }
	std::vector<uint8_t> buf(size);
	size_t got = std::fread(buf.data(), 1, size, f);
	std::fclose(f);
	if ((long) got != size) { err = "read error"; return false; }
	const uint8_t* b = buf.data();
	if (std::memcmp(b, "RIFF", 4) || std::memcmp(b + 8, "WAVE", 4)) { err = "not a WAV file"; return false; }
	int fmt = 0, ch = 0, bits = 0;
	const uint8_t* data = nullptr;
	uint32_t dataLen = 0;
	size_t pos = 12;
	while (pos + 8 <= (size_t) size) {
		const uint8_t* c = b + pos;
		uint32_t cl = rd32(c + 4);
		size_t avail = std::min<size_t>(cl, size - pos - 8);
		if (!std::memcmp(c, "fmt ", 4) && avail >= 16) {
			fmt = rd16(c + 8);
			ch = rd16(c + 10);
			w.sampleRate = rd32(c + 12);
			bits = rd16(c + 22);
			if (fmt == 0xFFFE && avail >= 26) fmt = rd16(c + 8 + 24);
		}
		else if (!std::memcmp(c, "data", 4)) {
			data = c + 8;
			dataLen = avail;
		}
		else if (!std::memcmp(c, "cue ", 4) && avail >= 4) {
			uint32_t n = rd32(c + 8);
			for (uint32_t i = 0; i < n && 12 + i * 24 + 24 <= avail + 8; i++)
				w.cues.push_back(rd32(c + 12 + i * 24 + 20));
		}
		pos += 8 + cl + (cl & 1);
	}
	if (!data || ch <= 0 || w.sampleRate <= 0) { err = "unsupported WAV"; return false; }
	if (!((fmt == 1 && (bits == 8 || bits == 16 || bits == 24 || bits == 32)) || (fmt == 3 && (bits == 32 || bits == 64)))) {
		err = "unsupported sample format";
		return false;
	}
	int bps = bits / 8;
	size_t frames = dataLen / (bps * ch);
	w.L.resize(frames);
	w.R.resize(frames);
	for (size_t i = 0; i < frames; i++) {
		for (int k = 0; k < 2; k++) {
			const uint8_t* p = data + (i * ch + std::min(k, ch - 1)) * bps;
			float v;
			if (fmt == 3) {
				if (bits == 32) { float x; std::memcpy(&x, p, 4); v = x; }
				else { double x; std::memcpy(&x, p, 8); v = (float) x; }
			}
			else if (bits == 8) v = (p[0] - 128) / 128.f;
			else if (bits == 16) v = (int16_t) rd16(p) / 32768.f;
			else if (bits == 24) v = (int32_t) ((p[0] << 8) | (p[1] << 16) | ((uint32_t) p[2] << 24)) / 2147483648.f;
			else v = (int32_t) rd32(p) / 2147483648.f;
			if (!std::isfinite(v)) v = 0.f;
			(k == 0 ? w.L : w.R)[i] = v;
		}
	}
	return true;
}

inline bool writeWav(const std::string& path, const float* L, const float* R, int n, int sampleRate,
                     const std::vector<uint32_t>& cues) {
	FILE* f = std::fopen(path.c_str(), "wb");
	if (!f) return false;
	auto w32 = [&](uint32_t v) { uint8_t b[4] = {(uint8_t) v, (uint8_t) (v >> 8), (uint8_t) (v >> 16), (uint8_t) (v >> 24)}; std::fwrite(b, 1, 4, f); };
	auto w16 = [&](uint16_t v) { uint8_t b[2] = {(uint8_t) v, (uint8_t) (v >> 8)}; std::fwrite(b, 1, 2, f); };
	uint32_t dataBytes = (uint32_t) n * 8;
	uint32_t cueBytes = cues.empty() ? 0 : 12 + 24 * (uint32_t) cues.size();
	std::fwrite("RIFF", 1, 4, f);
	w32(4 + 24 + 8 + dataBytes + (cueBytes ? 8 + cueBytes - 8 : 0));
	std::fwrite("WAVE", 1, 4, f);
	std::fwrite("fmt ", 1, 4, f);
	w32(16); w16(3); w16(2); w32(sampleRate); w32(sampleRate * 8); w16(8); w16(32);
	if (!cues.empty()) {
		std::fwrite("cue ", 1, 4, f);
		w32(4 + 24 * (uint32_t) cues.size());
		w32((uint32_t) cues.size());
		for (size_t i = 0; i < cues.size(); i++) {
			w32((uint32_t) i + 1); w32(cues[i]);
			std::fwrite("data", 1, 4, f);
			w32(0); w32(0); w32(cues[i]);
		}
	}
	std::fwrite("data", 1, 4, f);
	w32(dataBytes);
	std::vector<float> blk(2 * 4096);
	for (int i = 0; i < n; i += 4096) {
		int m = std::min(4096, n - i);
		for (int k = 0; k < m; k++) { blk[2 * k] = L[i + k]; blk[2 * k + 1] = R[i + k]; }
		std::fwrite(blk.data(), sizeof(float), 2 * m, f);
	}
	bool ok = !std::ferror(f);
	std::fclose(f);
	return ok;
}

// Remuestreo Hermite (para cargar WAV a otra frecuencia o cambiar la del motor).
inline void resample(const std::vector<float>& in, std::vector<float>& out, double ratio /* out/in */, size_t maxOut) {
	size_t n = in.size();
	size_t m = std::min(maxOut, (size_t) std::floor(n * ratio));
	out.resize(m);
	if (n == 0) return;
	auto at = [&](long k) { return in[k < 0 ? 0 : (k >= (long) n ? n - 1 : k)]; };
	for (size_t j = 0; j < m; j++) {
		double x = j / ratio;
		long i = (long) x;
		float f = (float) (x - i);
		float y0 = at(i - 1), y1 = at(i), y2 = at(i + 1), y3 = at(i + 2);
		float c1 = 0.5f * (y2 - y0);
		float c2 = y0 - 2.5f * y1 + 2.f * y2 - 0.5f * y3;
		float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
		out[j] = ((c3 * f + c2) * f + c1) * f + y1;
	}
}

} // namespace ferro
} // namespace metcha
