// Metcha Ferro: ordenador de música de cinta / microsonido.
//
// Graba o carga un carrete (WAV estéreo de hasta 2,9 min), lo corta en empalmes
// y lo reproduce con velocidad variable (también al revés), genes (GENE SIZE /
// SLIDE / MORPH), reordenación de empalmes (ORGANIZE), sonido sobre sonido
// (S.O.S.), reloj (gene shift / time stretch), EOSG y seguidor de envolvente.
//
// Botones (las acciones simples se disparan al soltar, salvo parar grabación):
//   REC                   grabar en el empalme actual (sonido sobre sonido) / parar
//   REC mantenido + SPLICE grabar en un empalme nuevo al final del carrete
//   REC mantenido + SHIFT  auto-nivel de la entrada
//   SPLICE                poner una marca donde está la cabeza
//   SPLICE mantenido + REC modo carrete (ORGANIZE elige carrete; repetir para salir)
//   SHIFT                 siguiente empalme
//   SHIFT mantenido + SPLICE  borrar la marca siguiente (3 s: todas las marcas)
//   SHIFT mantenido + REC     borrar el audio del empalme (3 s: todo el carrete)
//
// Los carretes viven en <carpeta de usuario de Rack>/MetchaFerro/reels (como la
// tarjeta SD del hardware) y el carrete en uso se guarda también con el patch.

#include "plugin.hpp"
#include "FerroLayout.hpp"
#include "FerroPhotoLayout.hpp"
#include "FerroEngine.hpp"
#include "WavIO.hpp"
#include <osdialog.h>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <deque>
#include <functional>

using namespace metcha::ferro;

struct MetchaFerro : Module {
	enum ParamId {
		SOS_PARAM, VARI_PARAM, ORGANIZE_PARAM, GENE_PARAM, SLIDE_PARAM, MORPH_PARAM,
		GENE_ATT_PARAM, VARI_ATT_PARAM, SLIDE_ATT_PARAM,
		REC_PARAM, SPLICE_PARAM, SHIFT_PARAM,
		PARAMS_LEN
	};
	enum InputId {
		SOS_INPUT, GENE_INPUT, VARI_INPUT, SLIDE_INPUT, MORPH_INPUT, ORGANIZE_INPUT,
		REC_INPUT, SPLICE_INPUT, SHIFT_INPUT, CLK_INPUT, PLAY_INPUT,
		IN_L_INPUT, IN_R_INPUT,
		INPUTS_LEN
	};
	enum OutputId { EOSG_OUTPUT, CV_OUTPUT, OUT_L_OUTPUT, OUT_R_OUTPUT, OUTPUTS_LEN };
	enum LightId { REC_LIGHT, REC_LIGHT_G, REC_LIGHT_B, SPLICE_LIGHT, SHIFT_LIGHT, LIGHTS_LEN };

	TapeEngine eng;
	std::mutex reelMutex;

	// opciones del módulo
	int vsop = 0;          // 0 clásico, 1 bidireccional 1 V/oct, 2 solo adelante 1 V/oct
	bool pmin = false;     // modulación de fase por IN R cuando IN L está vacía
	bool rsop = false;     // REC y REC+SPLICE intercambiados (y gate REC = empalme nuevo)
	float inputGain = 1.f;
	static constexpr float GAINS[4] = {0.70795f, 1.f, 1.99526f, 3.98107f};   // -3, 0, +6, +12 dB

	// botones
	struct Btn { bool down = false, combo = false; float held = 0.f; };
	Btn bRec, bSplice, bShift;
	bool shiftRecArmed = false, shiftSpliceArmed = false;
	float autoLevelTime = -1.f, autoLevelPeak = 0.f;
	float autoLevelShow = 0.f;   // tras el auto-nivel, REC muestra el color de la ganancia elegida
	enum { ARM_NONE, ARM_TLA, ARM_NEW, ARM_STOP };
	int recArm = ARM_NONE;
	float shiftFlash = 0.f, blink = 0.f;
	float eraseFlash = 0.f;   // ventana SPLICE: parpadea al borrar
	int panelStyle = 0;       // 0 = panel clásico (principal), 1 = panel FERRO

	dsp::SchmittTrigger recTrig, spliceTrig, shiftTrig, clkTrig;
	dsp::ClockDivider uiDivider, blockDivider;
	TapeEngine::In in;

	// modo carrete
	bool reelMode = false;
	int reelSel = 0;
	std::atomic<int> reelCount{0};
	std::atomic<int> currentReel{-1};       // índice en la lista (-1 = ninguno)
	std::mutex namesMutex;
	std::vector<std::string> reelNames;
	std::string currentReelFile;            // ruta del carrete en uso (protegida por namesMutex)

	// hilo de trabajo (cargar/guardar/borrar audio)
	std::thread worker;
	std::mutex jobMutex;
	std::condition_variable jobCv;
	std::deque<std::function<void()>> jobs;
	bool quit = false;
	std::atomic<bool> reqDeleteSplice{false}, reqRefresh{false}, reqDeleteReel{false};
	std::atomic<int> reqSwitchReel{-1};
	std::atomic<int> busy{0};
	std::string lastError;

	MetchaFerro() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam(SOS_PARAM, 0.f, 1.f, 1.f, "S.O.S. (left = input only, right = loop only)", "%", 0.f, 100.f);
		configParam(VARI_PARAM, -1.f, 1.f, 0.5f, "Vari-Speed (center = stop, left = reverse)");
		configParam(ORGANIZE_PARAM, 0.f, 1.f, 0.f, "Organize (splice / reel select)", "%", 0.f, 100.f);
		configParam(GENE_PARAM, 0.f, 1.f, 0.f, "Gene Size (left = whole splice)", "%", 0.f, 100.f);
		configParam(SLIDE_PARAM, 0.f, 1.f, 0.f, "Slide (gene start point)", "%", 0.f, 100.f);
		configParam(MORPH_PARAM, 0.f, 1.f, 0.2f, "Morph (gap / seamless at 9:00 / overlap)", "%", 0.f, 100.f);
		configParam(GENE_ATT_PARAM, -1.f, 1.f, 0.f, "Gene Size CV attenuverter", "%", 0.f, 100.f);
		configParam(VARI_ATT_PARAM, -1.f, 1.f, 0.f, "Vari-Speed CV attenuverter", "%", 0.f, 100.f);
		configParam(SLIDE_ATT_PARAM, -1.f, 1.f, 0.f, "Slide CV attenuverter", "%", 0.f, 100.f);
		configButton(REC_PARAM, "Rec (hold + Splice: new splice, hold + Shift: auto-level)");
		configButton(SPLICE_PARAM, "Splice (hold + Rec: reel mode)");
		configButton(SHIFT_PARAM, "Shift (hold + Splice: delete marker, hold + Rec: delete splice audio)");

		configInput(SOS_INPUT, "S.O.S. CV (0..8 V, normalled to 8 V)");
		configInput(GENE_INPUT, "Gene Size CV");
		configInput(VARI_INPUT, "Vari-Speed CV");
		configInput(SLIDE_INPUT, "Slide CV");
		configInput(MORPH_INPUT, "Morph CV (0..5 V)");
		configInput(ORGANIZE_INPUT, "Organize CV (0..5 V)");
		configInput(REC_INPUT, "Rec gate (toggles recording)");
		configInput(SPLICE_INPUT, "Splice gate (adds a marker)");
		configInput(SHIFT_INPUT, "Shift gate (next splice)");
		configInput(CLK_INPUT, "Clock (gene shift / time stretch)");
		configInput(PLAY_INPUT, "Play gate (normalled high)");
		configInput(IN_L_INPUT, "Left / mono");
		configInput(IN_R_INPUT, "Right");
		configOutput(EOSG_OUTPUT, "End of splice / gene");
		configOutput(CV_OUTPUT, "CV (envelope follower 0..8 V)");
		configOutput(OUT_L_OUTPUT, "Left");
		configOutput(OUT_R_OUTPUT, "Right");
		configLight(REC_LIGHT, "Rec");
		configLight(SPLICE_LIGHT, "Splice / gene end");
		configLight(SHIFT_LIGHT, "Shift / reel busy");
		configBypass(IN_L_INPUT, OUT_L_OUTPUT);
		configBypass(IN_R_INPUT, OUT_R_OUTPUT);

		uiDivider.setDivision(32);
		blockDivider.setDivision(16);
		eng.setSampleRate(48000.f);
		eng.reel.alloc(48000.f);
		worker = std::thread([this] { workerLoop(); });
	}

	~MetchaFerro() {
		{
			std::lock_guard<std::mutex> lk(jobMutex);
			quit = true;
		}
		jobCv.notify_all();
		if (worker.joinable()) worker.join();
	}

	// ============================================================ hilo de trabajo
	void post(std::function<void()> f) {
		{
			std::lock_guard<std::mutex> lk(jobMutex);
			jobs.push_back(std::move(f));
		}
		jobCv.notify_all();
	}

	void workerLoop() {
		while (true) {
			std::function<void()> job;
			{
				std::unique_lock<std::mutex> lk(jobMutex);
				jobCv.wait_for(lk, std::chrono::milliseconds(15), [&] { return quit || !jobs.empty(); });
				if (quit) return;
				if (!jobs.empty()) { job = std::move(jobs.front()); jobs.pop_front(); }
			}
			bool work = job || reqDeleteSplice || reqRefresh || reqSwitchReel >= 0 || reqDeleteReel;
			if (!work) continue;
			busy++;
			if (job) job();
			if (reqDeleteSplice.exchange(false)) {
				std::lock_guard<std::mutex> lk(reelMutex);
				eng.reel.deleteSplice(eng.cur);
				eng.resetPlayback();
				eng.dirty = true;
			}
			if (reqRefresh.exchange(false)) refreshReelList();
			int sw = reqSwitchReel.exchange(-1);
			if (sw >= 0) switchReel(sw);
			if (reqDeleteReel.exchange(false)) deleteSelectedReel();
			busy--;
		}
	}

	static std::string reelsDir() { return asset::user("MetchaFerro/reels"); }

	// Copia el carrete por tramos (sin bloquear el audio mucho tiempo) y lo escribe.
	bool saveReel(const std::string& path) {
		std::vector<float> L, R;
		std::vector<uint32_t> cues;
		int len, sr;
		{
			std::lock_guard<std::mutex> lk(reelMutex);
			len = eng.reel.len;
			sr = (int) eng.sr;
			for (int i = 1; i < eng.reel.nSplices; i++) cues.push_back(eng.reel.marks[i]);
		}
		L.resize(len);
		R.resize(len);
		for (int i = 0; i < len; i += 65536) {
			std::lock_guard<std::mutex> lk(reelMutex);
			int m = std::min(65536, std::min(len, eng.reel.len) - i);
			if (m <= 0) break;
			std::memcpy(&L[i], &eng.reel.L[i], m * sizeof(float));
			std::memcpy(&R[i], &eng.reel.R[i], m * sizeof(float));
		}
		for (int i = 0; i < len; i++) {   // voltios -> ±1 en el WAV
			L[i] *= 0.2f;
			R[i] *= 0.2f;
		}
		system::createDirectories(system::getDirectory(path));
		bool ok = writeWav(path, L.data(), R.data(), len, sr, cues);
		if (ok) eng.dirty = false;
		return ok;
	}

	bool loadReel(const std::string& path) {
		WavData w;
		std::string err;
		if (!readWav(path, w, err)) {
			lastError = err;
			WARN("Metcha Ferro: cannot load %s: %s", path.c_str(), err.c_str());
			return false;
		}
		Reel tmp;
		float sr = eng.sr;
		tmp.alloc(sr);
		double ratio = sr / (double) w.sampleRate;
		std::vector<float> l2, r2;
		if (std::fabs(ratio - 1.0) > 1e-6) {
			resample(w.L, l2, ratio, tmp.cap);
			resample(w.R, r2, ratio, tmp.cap);
		}
		else {
			l2.swap(w.L);
			r2.swap(w.R);
			if ((int) l2.size() > tmp.cap) { l2.resize(tmp.cap); r2.resize(tmp.cap); }
		}
		tmp.len = (int) l2.size();
		// los WAV suelen venir a ±1: el carrete trabaja en voltios (±5 V)
		for (int i = 0; i < tmp.len; i++) {
			tmp.L[i] = l2[i] * 5.f;
			tmp.R[i] = r2[i] * 5.f;
		}
		if (tmp.len > 0) {
			tmp.nSplices = 1;
			tmp.marks[0] = 0;
			std::sort(w.cues.begin(), w.cues.end());
			for (uint32_t c : w.cues)
				tmp.insertMark((int) (c * ratio), (int) (0.005f * sr));
		}
		tmp.rebuildOverview();
		{
			std::lock_guard<std::mutex> lk(reelMutex);
			if (eng.sr != sr) return false;
			std::swap(eng.reel, tmp);
			eng.cur = 0;
			eng.pending = -1;
			eng.resetPlayback();
			eng.dirty = false;
		}
		return true;
	}

	void newEmptyReel() {
		std::lock_guard<std::mutex> lk(reelMutex);
		eng.clearReel();
		eng.dirty = false;
	}

	void refreshReelList() {
		std::vector<std::string> names;
		std::string dir = reelsDir();
		system::createDirectories(dir);
		for (const std::string& p : system::getEntries(dir)) {
			std::string ext = string::lowercase(system::getExtension(p));
			if (system::isFile(p) && ext == ".wav") names.push_back(p);
		}
		std::sort(names.begin(), names.end());
		std::lock_guard<std::mutex> lk(namesMutex);
		reelNames = names;
		reelCount = (int) names.size();
		int idx = -1;
		for (size_t i = 0; i < names.size(); i++)
			if (names[i] == currentReelFile) idx = (int) i;
		currentReel = idx;
	}

	std::string nextFreeReelName() {
		std::string dir = reelsDir();
		for (int i = 1; i < 1000; i++) {
			std::string p = system::join(dir, string::f("reel%03d.wav", i));
			if (!system::exists(p)) return p;
		}
		return system::join(dir, "reel.wav");
	}

	// Guarda el carrete actual (si cambió) y pasa al carrete idx de la carpeta
	// (idx == número de carretes -> carrete nuevo vacío).
	void switchReel(int idx) {
		std::string curFile, target;
		{
			std::lock_guard<std::mutex> lk(namesMutex);
			curFile = currentReelFile;
			if (idx >= 0 && idx < (int) reelNames.size()) target = reelNames[idx];
		}
		if (eng.dirty && eng.reel.len > 0) {
			if (curFile.empty()) curFile = nextFreeReelName();
			saveReel(curFile);
		}
		bool ok;
		if (target.empty()) {
			newEmptyReel();
			target = nextFreeReelName();
			ok = true;
		}
		else
			ok = loadReel(target);
		if (ok) {
			std::lock_guard<std::mutex> lk(namesMutex);
			currentReelFile = target;
		}
		refreshReelList();
	}

	// No se borra nada del disco: el carrete se mueve a reels/deleted.
	void deleteSelectedReel() {
		std::string p;
		{
			std::lock_guard<std::mutex> lk(namesMutex);
			if (reelSel >= 0 && reelSel < (int) reelNames.size()) p = reelNames[reelSel];
		}
		if (p.empty()) return;
		std::string dst = system::join(reelsDir(), "deleted");
		system::createDirectories(dst);
		system::rename(p, system::join(dst, system::getFilename(p)));
		refreshReelList();
	}

	// ============================================================ Rack
	void onSampleRateChange(const SampleRateChangeEvent& e) override {
		std::lock_guard<std::mutex> lk(reelMutex);
		float old = eng.sr;
		if (old == e.sampleRate) return;
		Reel tmp;
		tmp.alloc(e.sampleRate);
		double ratio = e.sampleRate / old;
		if (eng.reel.len > 0) {
			std::vector<float> a(eng.reel.L.begin(), eng.reel.L.begin() + eng.reel.len), b;
			resample(a, b, ratio, tmp.cap);
			std::copy(b.begin(), b.end(), tmp.L.begin());
			a.assign(eng.reel.R.begin(), eng.reel.R.begin() + eng.reel.len);
			resample(a, b, ratio, tmp.cap);
			std::copy(b.begin(), b.end(), tmp.R.begin());
			tmp.len = (int) b.size();
			tmp.nSplices = 1;
			for (int i = 1; i < eng.reel.nSplices; i++)
				tmp.insertMark((int) (eng.reel.marks[i] * ratio), 1);
			tmp.rebuildOverview();
		}
		std::swap(eng.reel, tmp);
		eng.setSampleRate(e.sampleRate);
		eng.resetPlayback();
	}

	void onAdd(const AddEvent& e) override {
		std::string p = system::join(getPatchStorageDirectory(), "reel.wav");
		if (system::isFile(p)) loadReel(p);
		else {
			std::string f;
			{
				std::lock_guard<std::mutex> lk(namesMutex);
				f = currentReelFile;
			}
			if (!f.empty() && system::isFile(f)) loadReel(f);
		}
		reqRefresh = true;
	}

	void onSave(const SaveEvent& e) override {
		std::string dir = createPatchStorageDirectory();
		std::string p = system::join(dir, "reel.wav");
		if (eng.reel.len <= 0) {
			system::remove(p);
			return;
		}
		if (eng.dirty || !system::isFile(p)) saveReel(p);
	}

	void onReset() override {
		std::lock_guard<std::mutex> lk(reelMutex);
		eng.clearReel();
		inputGain = 1.f;
		eng.mcr[0] = 2.f; eng.mcr[1] = 3.f; eng.mcr[2] = 4.f;
		reelMode = false;
	}

	json_t* dataToJson() override {
		json_t* root = json_object();
		json_object_set_new(root, "vsop", json_integer(vsop));
		json_object_set_new(root, "inop", json_boolean(eng.inop));
		json_object_set_new(root, "omod", json_boolean(eng.omod));
		json_object_set_new(root, "gnsm", json_boolean(eng.gnsm));
		json_object_set_new(root, "pmod", json_integer(eng.pmod));
		json_object_set_new(root, "cvop", json_integer(eng.cvop));
		json_object_set_new(root, "ckop", json_integer(eng.ckop));
		json_object_set_new(root, "pmin", json_boolean(pmin));
		json_object_set_new(root, "rsop", json_boolean(rsop));
		json_object_set_new(root, "inputGain", json_real(inputGain));
		json_t* mc = json_array();
		for (int i = 0; i < 3; i++) json_array_append_new(mc, json_real(eng.mcr[i]));
		json_object_set_new(root, "mcr", mc);
		json_object_set_new(root, "panel", json_integer(panelStyle));
		json_object_set_new(root, "splice", json_integer(eng.cur));
		std::lock_guard<std::mutex> lk(namesMutex);
		json_object_set_new(root, "reelFile", json_string(currentReelFile.c_str()));
		return root;
	}

	void dataFromJson(json_t* root) override {
		auto geti = [&](const char* k, int d) { json_t* j = json_object_get(root, k); return j ? (int) json_integer_value(j) : d; };
		auto getb = [&](const char* k) { json_t* j = json_object_get(root, k); return j ? json_boolean_value(j) : false; };
		vsop = clamp(geti("vsop", 0), 0, 2);
		eng.inop = getb("inop");
		eng.omod = getb("omod");
		eng.gnsm = getb("gnsm");
		eng.pmod = clamp(geti("pmod", 0), 0, 2);
		eng.cvop = clamp(geti("cvop", 0), 0, 1);
		eng.ckop = clamp(geti("ckop", 0), 0, 2);
		pmin = getb("pmin");
		rsop = getb("rsop");
		json_t* g = json_object_get(root, "inputGain");
		if (g) inputGain = clamp((float) json_number_value(g), 0.1f, 16.f);
		json_t* mc = json_object_get(root, "mcr");
		for (int i = 0; i < 3; i++) {
			json_t* x = mc ? json_array_get(mc, i) : nullptr;
			if (x) {
				float v = (float) json_number_value(x);
				float a = clamp(std::fabs(v), 0.0625f, 16.f);
				eng.mcr[i] = v < 0.f ? -a : a;
			}
		}
		eng.cur = std::max(0, geti("splice", 0));
		panelStyle = clamp(geti("panel", 0), 0, 1);
		json_t* f = json_object_get(root, "reelFile");
		if (f) {
			std::lock_guard<std::mutex> lk(namesMutex);
			currentReelFile = json_string_value(f);
		}
	}

	// ============================================================ botones
	void startRecFromUser(bool newSplice) {
		if (rsop) newSplice = !newSplice;
		if (eng.clocked) recArm = newSplice ? ARM_NEW : ARM_TLA;   // espera al reloj
		else eng.startRec(newSplice);
	}

	void toggleReelMode() {
		if (!reelMode) {
			reelMode = true;
			reqRefresh = true;
		}
		else {
			reelMode = false;
			int cur = currentReel.load();
			if (reelSel != cur || cur < 0) reqSwitchReel = reelSel;
			eng.lastOrg = -2;
		}
	}

	void buttons(float dt) {
		bool rec = params[REC_PARAM].getValue() > 0.5f;
		bool spl = params[SPLICE_PARAM].getValue() > 0.5f;
		bool sh = params[SHIFT_PARAM].getValue() > 0.5f;
		bool recP = rec && !bRec.down, recR = !rec && bRec.down;
		bool splP = spl && !bSplice.down, splR = !spl && bSplice.down;
		bool shP = sh && !bShift.down, shR = !sh && bShift.down;
		if (recP) { bRec.combo = false; bRec.held = 0.f; }
		if (splP) { bSplice.combo = false; bSplice.held = 0.f; }
		if (shP) { bShift.combo = false; bShift.held = 0.f; }
		if (rec) bRec.held += dt;
		if (spl) bSplice.held += dt;
		if (sh) bShift.held += dt;

		if (recP) {
			bool recording = eng.recMode != TapeEngine::REC_OFF && !eng.recStopping;
			if (bSplice.down) {                        // SPLICE + REC: modo carrete
				toggleReelMode();
				bSplice.combo = bRec.combo = true;
			}
			else if (bShift.down) {                    // SHIFT + REC: borrar audio / carrete
				shiftRecArmed = true;
				bShift.combo = bRec.combo = true;
			}
			else if (recording || recArm != ARM_NONE) { // parar se hace al pulsar
				if (eng.clocked && recording) recArm = ARM_STOP;
				else if (recArm != ARM_NONE && !recording) recArm = ARM_NONE;
				else eng.stopRec();
				bRec.combo = true;
			}
		}
		if (splP) {
			if (bRec.down && !bRec.combo) {            // REC + SPLICE: empalme nuevo
				if (!reelMode) startRecFromUser(true);
				bRec.combo = bSplice.combo = true;
			}
			else if (bShift.down) {                    // SHIFT + SPLICE: borrar marca(s)
				shiftSpliceArmed = true;
				bShift.combo = bSplice.combo = true;
			}
		}
		if (shP && bRec.down && !bRec.combo) {         // REC + SHIFT: auto-nivel
			autoLevelTime = 0.f;
			autoLevelPeak = 0.f;
			bRec.combo = bShift.combo = true;
		}

		// mantener 3 s
		if (shiftRecArmed && rec && sh && std::min(bRec.held, bShift.held) >= 3.f) {
			shiftRecArmed = false;
			if (!reelMode) { eng.clearReel(); eraseFlash = 0.6f; }
		}
		if (shiftSpliceArmed && spl && sh && std::min(bSplice.held, bShift.held) >= 3.f) {
			shiftSpliceArmed = false;
			if (!reelMode) { eng.deleteAllMarkers(); eraseFlash = 0.6f; }
		}

		if (recR) {
			if (shiftRecArmed) {
				shiftRecArmed = false;
				if (reelMode) reqDeleteReel = true;
				else if (eng.recMode == TapeEngine::REC_OFF) { reqDeleteSplice = true; eraseFlash = 0.6f; }
			}
			else if (!bRec.combo && !reelMode) startRecFromUser(false);
		}
		if (splR) {
			if (shiftSpliceArmed) {
				shiftSpliceArmed = false;
				if (!reelMode) { eng.deleteNextMarker(); eraseFlash = 0.6f; }
			}
			else if (!bSplice.combo && !reelMode) eng.addMarker();
		}
		if (shR && !bShift.combo && !reelMode) {
			eng.nextSplice();
			shiftFlash = 0.1f;
		}
		bRec.down = rec;
		bSplice.down = spl;
		bShift.down = sh;
	}

	// ============================================================ audio
	void readControls() {
		float knob = params[VARI_PARAM].getValue();
		float vcv = inputs[VARI_INPUT].getVoltage() * params[VARI_ATT_PARAM].getValue();
		float speed;
		if (vsop == 0) speed = variSpeed(clamp(knob + vcv / 4.f, -1.f, 1.f));
		else if (vsop == 1) speed = variSpeed(knob) * std::exp2(clamp(vcv, -5.f, 5.f));
		else speed = std::exp2((clamp(knob, -1.f, 1.f) + 1.f) * 1.5f - 2.f + clamp(vcv, -5.f, 5.f));   // 0,25x..2x + V/oct
		in.speed = speed;
		in.gene = clamp(params[GENE_PARAM].getValue() + params[GENE_ATT_PARAM].getValue() * inputs[GENE_INPUT].getVoltage() / 8.f, 0.f, 1.f);
		in.slide = clamp(params[SLIDE_PARAM].getValue() + params[SLIDE_ATT_PARAM].getValue() * inputs[SLIDE_INPUT].getVoltage() / 8.f, 0.f, 1.f);
		in.morph = clamp(params[MORPH_PARAM].getValue() + inputs[MORPH_INPUT].getVoltage() / 5.f, 0.f, 1.f);
		float org = clamp(params[ORGANIZE_PARAM].getValue() + inputs[ORGANIZE_INPUT].getVoltage() / 5.f, 0.f, 1.f);
		if (reelMode) {
			int n = reelCount.load() + 1;    // + carrete nuevo
			reelSel = std::min(n - 1, (int) (org * n));
		}
		else
			in.organize = org;
		// S.O.S.: sin cable el knob manda; con cable el knob atenúa el CV (normalizado a 8 V)
		in.sos = clamp(params[SOS_PARAM].getValue() * inputs[SOS_INPUT].getNormalVoltage(8.f) / 8.f, 0.f, 1.f);
		in.clockConnected = inputs[CLK_INPUT].isConnected();
	}

	void process(const ProcessArgs& args) override {
		std::unique_lock<std::mutex> lk(reelMutex, std::try_to_lock);
		if (!lk.owns_lock()) {    // el carrete se está editando en otro hilo
			outputs[OUT_L_OUTPUT].setVoltage(0.f);
			outputs[OUT_R_OUTPUT].setVoltage(0.f);
			return;
		}
		if (uiDivider.process()) {
			float dt = args.sampleTime * uiDivider.getDivision();
			buttons(dt);
			updateLights(dt);
		}
		if (blockDivider.process()) readControls();

		// gates
		bool clk = clkTrig.process(inputs[CLK_INPUT].getVoltage(), 0.1f, 2.f);
		if (clk) {
			if (recArm == ARM_TLA || recArm == ARM_NEW) eng.startRec(recArm == ARM_NEW);
			else if (recArm == ARM_STOP) eng.stopRec();
			recArm = ARM_NONE;
			eng.clockTick();
		}
		if (recTrig.process(inputs[REC_INPUT].getVoltage(), 0.1f, 2.f)) {
			if (eng.recMode != TapeEngine::REC_OFF && !eng.recStopping) eng.stopRec();
			else eng.startRec(rsop);
		}
		if (spliceTrig.process(inputs[SPLICE_INPUT].getVoltage(), 0.1f, 2.f)) eng.addMarker();
		if (shiftTrig.process(inputs[SHIFT_INPUT].getVoltage(), 0.1f, 2.f)) {
			if (!bShift.down) eng.nextSplice();   // mantener SHIFT pausa el reloj de SHIFT
			shiftFlash = 0.1f;
		}
		in.play = inputs[PLAY_INPUT].isConnected() ? inputs[PLAY_INPUT].getVoltage() >= 1.f : true;

		// entradas
		float l = inputs[IN_L_INPUT].getVoltage() * inputGain;
		float r = inputs[IN_R_INPUT].isConnected() ? inputs[IN_R_INPUT].getVoltage() * inputGain : l;
		in.pm = 0.f;
		if (pmin && !inputs[IN_L_INPUT].isConnected() && inputs[IN_R_INPUT].isConnected()) {
			in.pm = inputs[IN_R_INPUT].getVoltage() / 5.f * 0.01f * args.sampleRate;
			l = r = 0.f;
		}
		in.l = l;
		in.r = r;
		// auto-nivel: escucha mientras REC siga pulsado (mínimo 1 s) y elige
		// la mayor de las 4 ganancias (-3, 0, +6, +12 dB) que no pasa de ±5 V
		if (autoLevelTime >= 0.f) {
			autoLevelPeak = std::max(autoLevelPeak, std::max(std::fabs(inputs[IN_L_INPUT].getVoltage()), std::fabs(inputs[IN_R_INPUT].getVoltage())));
			autoLevelTime += args.sampleTime;
			if (autoLevelTime >= 1.f && params[REC_PARAM].getValue() < 0.5f) {
				int pick = 0;
				for (int i = 0; i < 4; i++)
					if (autoLevelPeak * GAINS[i] <= 5.5f) pick = i;
				inputGain = GAINS[pick];
				autoLevelTime = -1.f;
				autoLevelShow = 2.f;
			}
		}

		float o[2];
		eng.process(in, o);
		outputs[OUT_L_OUTPUT].setVoltage(10.f * std::tanh(o[0] * 0.1f));
		outputs[OUT_R_OUTPUT].setVoltage(10.f * std::tanh(o[1] * 0.1f));
		outputs[EOSG_OUTPUT].setVoltage(eng.eosgTimer > 0 ? 10.f : 0.f);
		outputs[CV_OUTPUT].setVoltage(eng.cvOut);
	}

	void updateLights(float dt) {
		blink += dt;
		if (blink > 1.f) blink -= 1.f;
		bool fast = std::fmod(blink, 0.2f) < 0.1f;
		bool slow = blink < 0.5f;
		// REC: rojo al grabar; en el auto-nivel el color de la ganancia
		// (azul -3 dB, verde 0 dB, naranja +6 dB, morado +12 dB)
		static const float GCOL[4][3] = {{0.f, 0.35f, 1.f}, {0.f, 1.f, 0.f}, {1.f, 0.45f, 0.f}, {0.65f, 0.f, 1.f}};
		float rgb[3] = {0.f, 0.f, 0.f};
		float recL = 0.f;
		if (eng.recMode != TapeEngine::REC_OFF) recL = 1.f;
		if (recArm != ARM_NONE) recL = fast ? 1.f : 0.f;
		if (reelMode) recL = slow ? 0.6f : 0.f;
		rgb[0] = recL;
		if (autoLevelShow > 0.f) autoLevelShow -= dt;
		if (autoLevelTime >= 0.f || autoLevelShow > 0.f) {
			int g = 1;
			if (autoLevelTime >= 0.f) {   // la ganancia que va eligiendo
				g = 0;
				for (int i = 0; i < 4; i++) if (autoLevelPeak * GAINS[i] <= 5.5f) g = i;
			}
			else
				for (int i = 0; i < 4; i++) if (std::fabs(inputGain - GAINS[i]) < 0.01f) g = i;
			float b = (autoLevelTime >= 0.f) ? (fast ? 1.f : 0.f) : 1.f;
			for (int c = 0; c < 3; c++) rgb[c] = GCOL[g][c] * b;
		}
		lights[REC_LIGHT].setBrightness(rgb[0]);
		lights[REC_LIGHT_G].setBrightness(rgb[1]);
		lights[REC_LIGHT_B].setBrightness(rgb[2]);
		float splL = eng.spliceFlash > 0 ? 1.f : 0.f;
		if (shiftSpliceArmed || shiftRecArmed) splL = fast ? 1.f : 0.f;
		lights[SPLICE_LIGHT].setBrightness(splL);
		if (shiftFlash > 0.f) shiftFlash -= dt;
		if (eraseFlash > 0.f) eraseFlash -= dt;
		float shL = shiftFlash > 0.f ? 1.f : 0.f;
		if (busy.load() > 0) shL = fast ? 1.f : 0.f;
		if (reelMode) shL = 1.f;
		if (panelStyle == 0 && shL == 0.f && !(busy.load() > 0)) shL = 0.55f;   // clásico: encendido fijo
		lights[SHIFT_LIGHT].setBrightness(shL);
	}
};

// ================================================================ widgets
// Hay dos paneles: 0 = clásico (principal, disposición de la foto) y 1 = FERRO.
// Se cambia con el botón derecho sin recrear los widgets (los cables siguen
// conectados): se mueven knobs, jacks y botones y se cambian sus gráficos.

static std::shared_ptr<window::Svg> compSvg(const std::string& name) {
	return Svg::load(asset::plugin(pluginInstance, "res/components/" + name + ".svg"));
}

struct DualKnob : app::SvgKnob {
	widget::SvgWidget* bg;
	std::string names[2];
	Vec pos[2];
	int style = -1;
	DualKnob() {
		minAngle = -0.83f * M_PI;
		maxAngle = 0.83f * M_PI;
		bg = new widget::SvgWidget;
		fb->addChildBelow(bg, tw);
	}
	void setStyle(int s) {
		if (s == style) return;
		style = s;
		setSvg(compSvg(names[s]));
		bg->setSvg(compSvg(names[s] + "_bg"));
		box.pos = pos[s].minus(box.size.div(2));
		// la rotación del knob se calcula alrededor del centro del SVG: al cambiar
		// de tamaño hay que rehacerla, si no el knob gira descentrado hasta que se toca
		ChangeEvent ce;
		SvgKnob::onChange(ce);
		fb->setDirty();
	}
};

struct DualLight : app::ModuleLightWidget {
	bool round = false;
	void drawBackground(const widget::Widget::DrawArgs& args) override {
		nvgBeginPath(args.vg);
		if (round) nvgCircle(args.vg, box.size.x / 2, box.size.y / 2, box.size.x / 2);
		else nvgRoundedRect(args.vg, 0, 0, box.size.x, box.size.y, 1.2f);
		nvgFillColor(args.vg, round ? nvgRGB(0x4a, 0x4a, 0x3c) : nvgRGB(0x3a, 0x36, 0x30));
		nvgFill(args.vg);
	}
	void drawLight(const widget::Widget::DrawArgs& args) override {
		if (color.a > 0.f) {
			nvgBeginPath(args.vg);
			if (round) nvgCircle(args.vg, box.size.x / 2, box.size.y / 2, box.size.x / 2);
			else nvgRoundedRect(args.vg, 0, 0, box.size.x, box.size.y, 1.2f);
			nvgFillColor(args.vg, color);
			nvgFill(args.vg);
		}
	}
};

struct DualButton : app::SvgSwitch {
	std::string names[2];
	Vec pos[2];
	Vec lightSize[2];
	DualLight* light = nullptr;
	int style = -1;
	DualButton() { momentary = true; }
	void setStyle(int s) {
		if (s == style) return;
		style = s;
		frames.clear();
		frames.push_back(compSvg(names[s] + "_0"));
		frames.push_back(compSvg(names[s] + "_1"));
		sw->setSvg(frames[0]);
		box.size = sw->box.size;
		fb->box.size = sw->box.size;
		shadow->box.size = sw->box.size;
		shadow->box.pos = Vec(0, sw->box.size.y * 0.10f);
		box.pos = pos[s].minus(box.size.div(2));
		if (light) {
			light->round = (s == 0);
			light->box.size = lightSize[s];
			light->box.pos = box.size.minus(light->box.size).div(2);
		}
		onChange(ChangeEvent());
		fb->setDirty();
	}
};

// Luces del panel clásico: ventanas de VARI-SPEED / MORPH, REEL, SPLICE y CV OUT.
struct ClassicLights : TransparentWidget {
	MetchaFerro* module = nullptr;

	static NVGcolor speedColor(float s) {
		float a = std::fabs(s);
		if (a < 1e-4f) return nvgRGB(0xff, 0x2a, 0x20);
		float st = 12.f * std::log2(a);
		NVGcolor peach = nvgRGB(0xff, 0x9a, 0x60), green = nvgRGB(0x30, 0xff, 0x50), blue = nvgRGB(0x70, 0xd0, 0xff);
		if (std::fabs(st) < 0.3f) return green;
		if (st < 0.f) return nvgLerpRGBA(green, peach, std::min(1.f, -st / 12.f));
		return nvgLerpRGBA(green, blue, std::min(1.f, st / 12.f));
	}

	// MORPH: ámbar a 1/1, rojo con huecos o solapes (y gene shift con reloj),
	// azul en time stretch; con MORPH alto (copias con otro tono) pasa a morado.
	// Los cambios son graduales, como en el original.
	static NVGcolor morphColor(const TapeEngine& e, float m) {
		NVGcolor red = nvgRGB(0xff, 0x2a, 0x20), amber = nvgRGB(0xff, 0xa8, 0x18);
		NVGcolor violet = nvgRGB(0xb0, 0x40, 0xff), blue = nvgRGB(0x50, 0x80, 0xff);
		if (e.ts) return blue;
		if (e.clocked) return red;
		NVGcolor c = nvgLerpRGBA(amber, red, std::min(1.f, std::fabs(m - 0.2f) / 0.06f));
		if (m > 0.6f) c = nvgLerpRGBA(c, violet, std::min(1.f, (m - 0.6f) / 0.15f));
		return c;
	}

	// SPLICE: un color por empalme (los que se ven en el original)
	static NVGcolor spliceColor(int i) {
		static const NVGcolor pal[8] = {nvgRGB(0xf2, 0x9c, 0xff), nvgRGB(0x6c, 0xe4, 0xff), nvgRGB(0x50, 0xff, 0x8c), nvgRGB(0xc4, 0xb4, 0xff),
		                                nvgRGB(0xff, 0xd8, 0x40), nvgRGB(0xff, 0x8a, 0x30), nvgRGB(0xff, 0x50, 0x60), nvgRGB(0xf4, 0xf4, 0xf4)};
		return pal[((i % 8) + 8) % 8];
	}

	// CV OUT: toda la ventana a la vez; rojo tenue con poco nivel, naranja y casi amarillo con mucho
	static NVGcolor cvColor(float x) {
		NVGcolor lo = nvgRGB(0xb0, 0x18, 0x10), mid = nvgRGB(0xff, 0x60, 0x18), hi = nvgRGB(0xff, 0xc8, 0x50);
		NVGcolor c = x < 0.5f ? nvgLerpRGBA(lo, mid, x / 0.5f) : nvgLerpRGBA(mid, hi, (x - 0.5f) / 0.5f);
		c.a = std::min(1.f, 0.25f + 0.75f * x);
		return c;
	}

	static NVGcolor reelColor(int i) {
		static const NVGcolor pal[8] = {nvgRGB(0x3d, 0x7b, 0xff), nvgRGB(0x30, 0xe0, 0x70), nvgRGB(0xff, 0x40, 0x30), nvgRGB(0xff, 0xc0, 0x20),
		                                nvgRGB(0xc0, 0x50, 0xff), nvgRGB(0x20, 0xe0, 0xe0), nvgRGB(0xff, 0x70, 0xb0), nvgRGB(0xf0, 0xf0, 0xf0)};
		return pal[((i % 8) + 8) % 8];
	}

	void drawArcSide(NVGcontext* vg, int side, NVGcolor col, float bright) {
		using namespace ferro_photo;
		float k = mm2px(1.f);
		for (int i = 0; i < ARC_SEGS_N; i++) {
			if ((int) ARC_SEGS[4 * i] != side) continue;
			float r = ARC_SEGS[4 * i + 1], t0 = ARC_SEGS[4 * i + 2], t1 = ARC_SEGS[4 * i + 3];
			float cx = ARC_C[2 * side], cy = ARC_C[2 * side + 1];
			const int n = 10;   // tramos con brillo creciente hacia abajo (como en la foto)
			for (int j = 0; j < n; j++) {
				float u0 = t0 + (t1 - t0) * j / n, u1 = t0 + (t1 - t0) * (j + 1) / n;
				float a0 = ARC_A[0] + (ARC_A[1] - ARC_A[0]) * u0, a1 = ARC_A[0] + (ARC_A[1] - ARC_A[0]) * u1;
				float d = 1.f;
				if (side == 0) { float b0 = 180.f - a1, b1 = 180.f - a0; a0 = b0; a1 = b1; }
				float op = (0.12f + 0.85f * std::min(1.f, (0.5f * (u0 + u1) + 0.05f) * 1.6f)) * bright;
				NVGcolor c = col;
				c.a = op;
				nvgBeginPath(vg);
				nvgArc(vg, cx * k, cy * k, r * k, a0 * M_PI / 180.f, (a1 + (j < n - 1 ? 0.4f : 0.f)) * M_PI / 180.f, NVG_CW);
				nvgStrokeColor(vg, c);
				nvgStrokeWidth(vg, ARC_W * k * d);
				nvgLineCap(vg, NVG_BUTT);
				nvgStroke(vg);
			}
		}
	}

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer != 1 || !module) return;
		using namespace ferro_photo;
		NVGcontext* vg = args.vg;
		float k = mm2px(1.f);
		MetchaFerro* m = module;
		TapeEngine& e = m->eng;
		// VARI-SPEED (lado de la dirección) y MORPH (lado contrario)
		float sp = m->in.speed;
		int dir = sp < 0.f ? 0 : 1;
		bool playing = e.reel.len > 0;
		if (playing) {
			drawArcSide(vg, dir, speedColor(sp), 1.f);
			// MORPH: azul time stretch; ámbar a 1/1 (continuo); rojo huecos, solapes o gene shift con reloj
			drawArcSide(vg, 1 - dir, morphColor(e, m->in.morph), 0.9f);
		}
		// REEL: color del carrete; parpadea con CLK y en modo carrete; vibra con GENE y MORPH altos
		{
			int idx = m->reelMode ? m->reelSel : std::max(0, m->currentReel.load());
			NVGcolor c = reelColor(idx);
			float b = 0.85f;
			if (m->reelMode) {
				if (m->reelSel >= m->reelCount.load()) c = (m->blink < 0.5f) ? nvgRGB(0xff, 0x70, 0xc0) : nvgRGB(0xff, 0xff, 0xff);
				else b = (std::fmod(m->blink, 0.5f) < 0.25f) ? 1.f : 0.3f;
			}
			else if (e.clocked && e.sinceClock < (int) (0.05f * e.sr)) b = 1.f, c = nvgLerpRGBA(c, nvgRGB(0xff, 0xff, 0xff), 0.5f);
			else if (e.clocked) b = 0.5f;
			if (!m->reelMode && m->in.gene > 0.8f && m->in.morph > 0.8f) b *= (std::fmod(m->blink, 0.08f) < 0.04f) ? 1.f : 0.4f;
			if (e.reel.len <= 0 && !m->reelMode) b = 0.15f;
			if (e.fullFlash > 0) b = (std::fmod(m->blink, 0.15f) < 0.07f) ? 1.f : 0.1f;   // carrete lleno
			c.a = b;
			nvgBeginPath(vg);
			nvgCircle(vg, REEL_LIGHT.x, REEL_LIGHT.y, REEL_R * k);
			nvgFillColor(vg, c);
			nvgFill(vg);
		}
		// ventana SPLICE: color del empalme actual; parpadea al borrar y con el carrete lleno
		{
			bool flash = (m->eraseFlash > 0.f) || (e.fullFlash > 0);
			bool on = flash ? (m->eraseFlash > 0.f ? std::fmod(m->eraseFlash, 0.15f) > 0.07f : std::fmod(m->blink, 0.15f) < 0.07f)
			                : (e.reel.len > 0 && e.reel.nSplices > 0);
			if (on) {
				int sp = (e.pending >= 0 && m->eng.omod) ? e.pending : e.cur;
				NVGcolor c = flash ? nvgRGB(0xf4, 0xf4, 0xf4) : spliceColor(sp);
				nvgBeginPath(vg);
				nvgRect(vg, SPLICE_WIN[0] * k, SPLICE_WIN[1] * k, (SPLICE_WIN[2] - SPLICE_WIN[0]) * k, (SPLICE_WIN[3] - SPLICE_WIN[1]) * k);
				nvgFillColor(vg, c);
				nvgFill(vg);
			}
		}
		// CV OUT: toda la ventana a la vez, color y brillo según el nivel
		float lvl = std::min(1.f, std::max(0.f, e.cvOut / 8.f));
		if (lvl > 0.01f) {
			NVGcolor c = cvColor(lvl);
			for (int row = 0; row < 5; row++) {
				nvgBeginPath(vg);
				nvgRoundedRect(vg, BARS_X[0] * k, BARS_Y[2 * row] * k, (BARS_X[1] - BARS_X[0]) * k, (BARS_Y[2 * row + 1] - BARS_Y[2 * row]) * k, 0.45f * k);
				nvgFillColor(vg, c);
				nvgFill(vg);
			}
		}
	}
};

// Pantalla del panel FERRO: carrete entero, empalmes, empalme actual, cabezas y estado.
struct FerroDisplay : TransparentWidget {
	MetchaFerro* module = nullptr;

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer != 1) return;
		NVGcontext* vg = args.vg;
		float W = box.size.x, H = box.size.y;
		std::shared_ptr<window::Font> font = APP->window->loadFont(asset::system("res/fonts/ShareTechMono-Regular.ttf"));
		if (!module) {
			nvgBeginPath(vg);
			for (int i = 0; i < (int) W; i += 2) {
				float a = (0.3f + 0.6f * std::fabs(std::sin(i * 0.05f))) * (H * 0.4f);
				nvgMoveTo(vg, i + 0.5f, H / 2 - a);
				nvgLineTo(vg, i + 0.5f, H / 2 + a);
			}
			nvgStrokeColor(vg, nvgRGB(0xd8, 0xc3, 0x9a));
			nvgStrokeWidth(vg, 1.f);
			nvgStroke(vg);
			return;
		}
		TapeEngine& e = module->eng;
		nvgScissor(vg, 0, 0, W, H);
		if (font) {
			nvgFontFaceId(vg, font->handle);
			nvgFontSize(vg, 9.f);
		}
		if (module->reelMode) {
			int n = module->reelCount.load();
			int sel = module->reelSel;
			std::string name;
			{
				std::lock_guard<std::mutex> lk(module->namesMutex);
				if (sel < (int) module->reelNames.size()) name = system::getStem(module->reelNames[sel]);
			}
			if (sel >= n) name = "NEW REEL";
			nvgFillColor(vg, nvgRGB(0xff, 0x8a, 0x1e));
			nvgFontSize(vg, 12.f);
			nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
			nvgText(vg, W / 2, H / 2 - 5, name.c_str(), NULL);
			nvgFontSize(vg, 8.f);
			nvgFillColor(vg, nvgRGB(0xd8, 0xc3, 0x9a));
			std::string sub = string::f("REEL %d / %d   SPLICE+REC: LOAD", std::min(sel + 1, n + 1), n + 1);
			nvgText(vg, W / 2, H / 2 + 8, sub.c_str(), NULL);
			nvgResetScissor(vg);
			return;
		}
		Reel& r = e.reel;
		int len = r.len;
		if (len <= 0) {
			nvgFillColor(vg, nvgRGB(0x8a, 0x82, 0x78));
			nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
			nvgText(vg, W / 2, H / 2, e.recMode != TapeEngine::REC_OFF ? "REC" : "EMPTY REEL  -  REC OR RIGHT-CLICK > LOAD", NULL);
		}
		else {
			float span = (float) std::max(len, (int) (r.cap * 0.02f));
			auto X = [&](double pos) { return (float) (pos / span * W); };
			int cur = std::min(e.cur, std::max(0, r.nSplices - 1));
			float x0 = X(r.start(cur)), x1 = X(r.end(cur));
			nvgBeginPath(vg);
			nvgRect(vg, x0, 0, std::max(1.f, x1 - x0), H);
			nvgFillColor(vg, nvgRGBA(0xff, 0x8a, 0x1e, 40));
			nvgFill(vg);
			nvgBeginPath(vg);
			int bins = std::min(OV_BINS, len / r.binFrames + 1);
			int perCol = std::max(1, (int) (bins / (W * (len / span)) + 0.5f));
			for (int b = 0; b < bins; b += perCol) {
				float mx = 0.f;
				for (int q = b; q < std::min(bins, b + perCol); q++) mx = std::max(mx, r.ov[q]);
				float a = std::min(1.f, mx / 5.f) * (H / 2 - 1.f);
				float x = X((double) b * r.binFrames);
				nvgMoveTo(vg, x, H / 2 - a);
				nvgLineTo(vg, x, H / 2 + a + 0.5f);
			}
			nvgStrokeColor(vg, nvgRGB(0xd8, 0xc3, 0x9a));
			nvgStrokeWidth(vg, 1.f);
			nvgStroke(vg);
			for (int i = 1; i < r.nSplices; i++) {
				float x = X(r.marks[i]);
				for (float y = 1.f; y < H - 1.f; y += 3.f) {
					nvgBeginPath(vg);
					nvgMoveTo(vg, x, y);
					nvgLineTo(vg, x, std::min(H - 1.f, y + 1.6f));
					nvgStrokeColor(vg, nvgRGB(0xff, 0xff, 0xff));
					nvgStrokeWidth(vg, 0.8f);
					nvgStroke(vg);
				}
			}
			for (int i = 0; i < MAX_VOICES; i++) {
				const Voice& v = e.voice[i];
				if (!v.active) continue;
				float x = X(v.pos);
				nvgBeginPath(vg);
				nvgMoveTo(vg, x, 0);
				nvgLineTo(vg, x, H);
				nvgStrokeColor(vg, nvgRGBA(0xff, 0x8a, 0x1e, i == e.lead ? 255 : 120));
				nvgStrokeWidth(vg, 1.2f);
				nvgStroke(vg);
			}
			if (e.recMode != TapeEngine::REC_OFF) {
				float x = X(e.recPos);
				nvgBeginPath(vg);
				nvgMoveTo(vg, x, 0);
				nvgLineTo(vg, x, H);
				nvgStrokeColor(vg, nvgRGB(0xff, 0x30, 0x2a));
				nvgStrokeWidth(vg, 1.4f);
				nvgStroke(vg);
			}
			nvgFontSize(vg, 8.f);
			nvgFillColor(vg, nvgRGB(0xf4, 0xf1, 0xea));
			nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
			std::string s = string::f("%d/%d", cur + 1, r.nSplices);
			nvgText(vg, 2, 1, s.c_str(), NULL);
			nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_TOP);
			float sec = len / e.sr;
			s = string::f("%d:%04.1f", (int) (sec / 60), std::fmod(sec, 60.f));
			nvgText(vg, W - 2, 1, s.c_str(), NULL);
		}
		float sp = module->in.speed;
		NVGcolor sc = ClassicLights::speedColor(sp);
		for (int q = 0; q < 2; q++) {
			bool on = (q == 0) ? sp < 0.f : sp >= 0.f;
			nvgBeginPath(vg);
			nvgRoundedRect(vg, 2 + q * 7, H - 6, 5, 4, 1);
			nvgFillColor(vg, on ? sc : nvgRGB(0x22, 0x26, 0x2e));
			nvgFill(vg);
		}
		NVGcolor mc = ClassicLights::morphColor(e, module->in.morph);
		nvgBeginPath(vg);
		nvgRoundedRect(vg, W - 7, H - 6, 5, 4, 1);
		nvgFillColor(vg, mc);
		nvgFill(vg);
		if (e.clocked && e.sinceClock < (int) (0.04f * e.sr)) {
			nvgBeginPath(vg);
			nvgCircle(vg, W - 12, H - 4, 1.6f);
			nvgFillColor(vg, nvgRGB(0xf4, 0xf1, 0xea));
			nvgFill(vg);
		}
		nvgBeginPath(vg);
		nvgRect(vg, 18, H - 5, (W - 50) * std::min(1.f, e.cvOut / 8.f), 2);
		nvgFillColor(vg, nvgRGBA(0x5f, 0xf2, 0xe6, 160));
		nvgFill(vg);
		nvgResetScissor(vg);
	}
};

struct OrangeLight : GrayModuleLightWidget { OrangeLight() { addBaseColor(nvgRGB(0xff, 0x8a, 0x1e)); } };

struct MetchaFerroWidget : ModuleWidget {
	int style = -1;
	std::vector<DualKnob*> knobs;
	std::vector<DualButton*> buttons;
	std::vector<std::pair<PortWidget*, Vec>> ports[2];
	std::vector<std::pair<PortWidget*, int>> portList;
	Widget* screws[4];
	FerroDisplay* display = nullptr;
	ClassicLights* classic = nullptr;

	MetchaFerroWidget(MetchaFerro* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/MetchaFerroPhoto.svg")));
		using M = MetchaFerro;
		namespace L = ferro_layout;
		namespace C = ferro_photo;

		display = createWidget<FerroDisplay>(L::DISPLAY_POS);
		display->box.size = L::DISPLAY_SIZE;
		display->module = module;
		addChild(display);
		classic = createWidget<ClassicLights>(Vec(0, 0));
		classic->box.size = box.size;
		classic->module = module;
		addChild(classic);

		// knob: (param, panel clásico, pos clásica, panel FERRO, pos FERRO)
		auto knob = [&](int id, const char* c0, Vec p0, const char* c1, Vec p1) {
			DualKnob* k = createParam<DualKnob>(Vec(0, 0), module, id);
			k->names[0] = c0; k->names[1] = c1;
			k->pos[0] = p0; k->pos[1] = p1;
			knobs.push_back(k);
			addParam(k);
		};
		knob(M::SOS_PARAM, "FerroPhotoKnobSmall", C::SOS_PARAM, "FerroKnobMedium", L::SOS_PARAM);
		knob(M::VARI_PARAM, "FerroPhotoKnobBig", C::VARI_PARAM, "FerroKnobLarge", L::VARI_PARAM);
		knob(M::ORGANIZE_PARAM, "FerroPhotoKnobBig", C::ORGANIZE_PARAM, "FerroKnobMedium", L::ORGANIZE_PARAM);
		knob(M::GENE_PARAM, "FerroPhotoKnobBig", C::GENE_PARAM, "FerroKnobMedium", L::GENE_PARAM);
		knob(M::SLIDE_PARAM, "FerroPhotoKnobBig", C::SLIDE_PARAM, "FerroKnobMedium", L::SLIDE_PARAM);
		knob(M::MORPH_PARAM, "FerroPhotoKnobBig", C::MORPH_PARAM, "FerroKnobMedium", L::MORPH_PARAM);
		knob(M::GENE_ATT_PARAM, "FerroPhotoKnobSmall", C::GENE_ATT_PARAM, "FerroKnobSmall", L::GENE_ATT_PARAM);
		knob(M::VARI_ATT_PARAM, "FerroPhotoKnobSmall", C::VARI_ATT_PARAM, "FerroKnobSmall", L::VARI_ATT_PARAM);
		knob(M::SLIDE_ATT_PARAM, "FerroPhotoKnobSmall", C::SLIDE_ATT_PARAM, "FerroKnobSmall", L::SLIDE_ATT_PARAM);

		addButton<RedGreenBlueLight>(M::REC_PARAM, M::REC_LIGHT, "FerroPhotoLedButton", C::REC_PARAM, mm2px(Vec(3.6f, 3.6f)), L::REC_PARAM);
		addButton<WhiteLight>(M::SPLICE_PARAM, M::SPLICE_LIGHT, "FerroPhotoLedButton", C::SPLICE_PARAM, mm2px(Vec(3.6f, 3.6f)), L::SPLICE_PARAM);
		addButton<WhiteLight>(M::SHIFT_PARAM, M::SHIFT_LIGHT, "FerroPhotoShiftButton", C::SHIFT_PARAM, mm2px(Vec(4.6f, 4.6f)), L::SHIFT_PARAM);

		auto in = [&](int id, Vec p0, Vec p1) {
			PortWidget* w = createInputCentered<PJ301MPort>(p0, module, id);
			addInput(w);
			ports[0].push_back({w, p0});
			ports[1].push_back({w, p1});
		};
		auto out = [&](int id, Vec p0, Vec p1) {
			PortWidget* w = createOutputCentered<PJ301MPort>(p0, module, id);
			addOutput(w);
			ports[0].push_back({w, p0});
			ports[1].push_back({w, p1});
		};
		in(M::SOS_INPUT, C::SOS_INPUT, L::SOS_INPUT);
		in(M::GENE_INPUT, C::GENE_INPUT, L::GENE_INPUT);
		in(M::VARI_INPUT, C::VARI_INPUT, L::VARI_INPUT);
		in(M::SLIDE_INPUT, C::SLIDE_INPUT, L::SLIDE_INPUT);
		in(M::MORPH_INPUT, C::MORPH_INPUT, L::MORPH_INPUT);
		in(M::ORGANIZE_INPUT, C::ORGANIZE_INPUT, L::ORGANIZE_INPUT);
		in(M::REC_INPUT, C::REC_INPUT, L::REC_INPUT);
		in(M::SPLICE_INPUT, C::SPLICE_INPUT, L::SPLICE_INPUT);
		in(M::SHIFT_INPUT, C::SHIFT_INPUT, L::SHIFT_INPUT);
		in(M::CLK_INPUT, C::CLK_INPUT, L::CLK_INPUT);
		in(M::PLAY_INPUT, C::PLAY_INPUT, L::PLAY_INPUT);
		in(M::IN_L_INPUT, C::IN_L_INPUT, L::IN_L_INPUT);
		in(M::IN_R_INPUT, C::IN_R_INPUT, L::IN_R_INPUT);
		out(M::EOSG_OUTPUT, C::EOSG_OUTPUT, L::EOSG_OUTPUT);
		out(M::CV_OUTPUT, C::CV_OUTPUT, L::CV_OUTPUT);
		out(M::OUT_L_OUTPUT, C::OUT_L_OUTPUT, L::OUT_L_OUTPUT);
		out(M::OUT_R_OUTPUT, C::OUT_R_OUTPUT, L::OUT_R_OUTPUT);

		for (int i = 0; i < 4; i++) {
			screws[i] = createWidget<ScrewBlack>(Vec(0, 0));
			addChild(screws[i]);
		}
		applyStyle(module ? module->panelStyle : 0);
	}

	template <typename TLight>
	void addButton(int param, int lightId, const char* c0, Vec p0, Vec ls0, Vec p1) {
		DualButton* b = createParam<DualButton>(Vec(0, 0), module, param);
		b->names[0] = c0;
		b->names[1] = "FerroButton";
		b->pos[0] = p0;
		b->pos[1] = p1;
		b->lightSize[0] = ls0;
		b->lightSize[1] = ferro_layout::BUTTON_LIGHT;
		DualLight* l = createLight<DualLight>(Vec(0, 0), module, lightId);
		for (NVGcolor c : TLight().baseColors) l->addBaseColor(c);
		b->light = l;
		b->addChild(l);
		buttons.push_back(b);
		addParam(b);
	}

	void applyStyle(int s) {
		if (s == style) return;
		style = s;
		SvgPanel* sp = dynamic_cast<SvgPanel*>(getPanel());
		if (sp) sp->setBackground(Svg::load(asset::plugin(pluginInstance, s == 0 ? "res/MetchaFerroPhoto.svg" : "res/MetchaFerro.svg")));
		for (DualKnob* k : knobs) k->setStyle(s);
		for (DualButton* b : buttons) b->setStyle(s);
		for (auto& p : ports[s]) p.first->box.pos = p.second.minus(p.first->box.size.div(2));
		display->visible = (s == 1);
		classic->visible = (s == 0);
		// tornillos: en el clásico van en los agujeros de la foto
		Vec sc[4];
		if (s == 0) {
			sc[0] = mm2px(Vec(7.26f, 2.75f)); sc[1] = mm2px(Vec(101.6f - 7.26f, 2.75f));
			sc[2] = mm2px(Vec(7.26f, 128.5f - 2.75f)); sc[3] = mm2px(Vec(101.6f - 7.26f, 128.5f - 2.75f));
		}
		else {
			float sw = RACK_GRID_WIDTH;
			sc[0] = Vec(sw * 1.5f, sw / 2); sc[1] = Vec(box.size.x - sw * 1.5f, sw / 2);
			sc[2] = Vec(sw * 1.5f, RACK_GRID_HEIGHT - sw / 2); sc[3] = Vec(box.size.x - sw * 1.5f, RACK_GRID_HEIGHT - sw / 2);
		}
		for (int i = 0; i < 4; i++) screws[i]->box.pos = sc[i].minus(screws[i]->box.size.div(2));
	}

	void step() override {
		MetchaFerro* m = dynamic_cast<MetchaFerro*>(module);
		if (m) applyStyle(m->panelStyle);
		ModuleWidget::step();
	}

	void appendContextMenu(Menu* menu) override {
		MetchaFerro* m = dynamic_cast<MetchaFerro*>(module);
		if (!m) return;
		menu->addChild(new MenuSeparator);
		menu->addChild(createIndexSubmenuItem("Panel", {"Classic", "Ferro"},
			[=] { return m->panelStyle; }, [=](int i) { m->panelStyle = i; }));

		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuLabel("Reel"));
		menu->addChild(createMenuItem("Load reel (WAV)…", "", [=] {
			osdialog_filters* filters = osdialog_filters_parse("WAV:wav,WAV");
			std::string dir = MetchaFerro::reelsDir();
			system::createDirectories(dir);
			char* path = osdialog_file(OSDIALOG_OPEN, dir.c_str(), NULL, filters);
			osdialog_filters_free(filters);
			if (!path) return;
			std::string p = path;
			std::free(path);
			m->post([=] {
				if (m->loadReel(p)) {
					{
						std::lock_guard<std::mutex> lk(m->namesMutex);
						m->currentReelFile = p;
					}
					m->eng.dirty = true;
				}
				m->refreshReelList();
			});
		}));
		menu->addChild(createMenuItem("Save reel as (WAV)…", "", [=] {
			osdialog_filters* filters = osdialog_filters_parse("WAV:wav,WAV");
			std::string dir = MetchaFerro::reelsDir();
			system::createDirectories(dir);
			char* path = osdialog_file(OSDIALOG_SAVE, dir.c_str(), "reel.wav", filters);
			osdialog_filters_free(filters);
			if (!path) return;
			std::string p = path;
			std::free(path);
			if (string::lowercase(system::getExtension(p)) != ".wav") p += ".wav";
			m->post([=] {
				m->saveReel(p);
				std::lock_guard<std::mutex> lk(m->namesMutex);
				m->currentReelFile = p;
			});
		}));
		menu->addChild(createMenuItem("Open reels folder", "", [=] {
			std::string dir = MetchaFerro::reelsDir();
			system::createDirectories(dir);
			system::openDirectory(dir);
		}));
		menu->addChild(createMenuItem("Clear reel", "", [=] {
			std::lock_guard<std::mutex> lk(m->reelMutex);
			m->eng.clearReel();
		}));

		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuLabel(string::f("Input gain: %.1f dB", 20.f * std::log10(m->inputGain))));
		menu->addChild(createIndexSubmenuItem("Input level", {"Hot (-3 dB)", "Modular (0 dB)", "+6 dB", "Line (+12 dB)"},
			[=] {
				int best = 1;
				for (int i = 0; i < 4; i++) if (std::fabs(m->inputGain - MetchaFerro::GAINS[i]) < std::fabs(m->inputGain - MetchaFerro::GAINS[best])) best = i;
				return best;
			},
			[=](int i) { m->inputGain = MetchaFerro::GAINS[i]; }));

		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuLabel("Options"));
		menu->addChild(createIndexSubmenuItem("Vari-Speed mode", {"Classic (bipolar)", "Bipolar, CV 1 V/oct", "Forward only, CV 1 V/oct"},
			[=] { return m->vsop; }, [=](int i) { m->vsop = i; }));
		menu->addChild(createIndexSubmenuItem("Play input", {"Classic (high loops, low stops at end)", "Momentary (plays while high)", "Trigger loop (ignores low)"},
			[=] { return m->eng.pmod; }, [=](int i) { m->eng.pmod = i; }));
		menu->addChild(createIndexSubmenuItem("Clock input", {"Hybrid (Morph picks)", "Gene shift only", "Time stretch only"},
			[=] { return m->eng.ckop; }, [=](int i) { m->eng.ckop = i; }));
		menu->addChild(createIndexSubmenuItem("CV output", {"Envelope follower", "Gene ramp"},
			[=] { return m->eng.cvop; }, [=](int i) { m->eng.cvop = i; }));
		menu->addChild(createBoolPtrMenuItem("Record input only (not the S.O.S. mix)", "", &m->eng.inop));
		menu->addChild(createBoolPtrMenuItem("Organize / Shift change immediately", "", &m->eng.omod));
		menu->addChild(createBoolPtrMenuItem("Smoother gene windows", "", &m->eng.gnsm));
		menu->addChild(createBoolPtrMenuItem("Phase modulation from IN R (IN L empty)", "", &m->pmin));
		menu->addChild(createBoolPtrMenuItem("Swap REC / REC+SPLICE", "", &m->rsop));
		// afinación de los genes 2..4 con MORPH alto (valores negativos = al revés)
		static const float R[] = {-2.f, -1.f, -0.5f, 0.25f, 0.5f, 0.75f, 1.f, 1.5f, 2.f, 3.f, 4.f, 8.f};
		static const std::vector<std::string> RN = {"−2 (reverse, +1 oct)", "−1 (reverse)", "−0.5 (reverse, −1 oct)", "0.25 (−2 oct)", "0.5 (−1 oct)",
			"0.75 (−4th)", "1 (unison)", "1.5 (+5th)", "2 (+1 oct)", "3 (+1 oct + 5th)", "4 (+2 oct)", "8 (+3 oct)"};
		for (int g = 0; g < 3; g++) {
			menu->addChild(createIndexSubmenuItem(string::f("Morph gene %d pitch", g + 2), RN,
				[=] {
					int best = 0;
					for (int i = 0; i < 12; i++) if (std::fabs(m->eng.mcr[g] - R[i]) < std::fabs(m->eng.mcr[g] - R[best])) best = i;
					return best;
				},
				[=](int i) { m->eng.mcr[g] = R[i]; }));
		}
	}
};

constexpr float MetchaFerro::GAINS[4];

Model* modelMetchaFerro = createModel<MetchaFerro, MetchaFerroWidget>("MetchaFerro");
