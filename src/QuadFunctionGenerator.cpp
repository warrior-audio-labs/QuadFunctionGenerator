#include "plugin.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <limits>

// Quad Function Generator (Warrior Audio Labs): four independent
// two-stage (Rise/Fall) function-generator channels in AD, AHR, Cycle and
// Bipolar LFO modes, shaped segments (Log/Linear/Exp), per-stage CV time
// law (time x 2^cv, >= 1 ms), Level, CV + End-of-Cycle outputs. Clock
// (Internal BPM knob 16th pulses / External Clock Input) restarts only
// Cycle/Bipolar channels. Mode/shape state machines mirror the Swift
// source exactly, incl. AHR fall-from-current-value via inverse shape.
// Param/input/output enum order = panel creation (tab) order.

static float qfSan(float v) { return std::isfinite(v) ? v : 0.f; }
static float qfClamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }
static int qfClampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static float qfKnobSec(float frac) { return 0.001f * std::pow(20000.f, qfClamp01(frac)); }
static float qfSecFrac(float sec) {
	sec = sec < 0.001f ? 0.001f : (sec > 20.f ? 20.f : sec);
	return qfClamp01(std::log(sec / 0.001f) / std::log(20000.f));
}
static bool qfParseFloat(const std::string& s, float* out) {
	const char* c = s.c_str();
	while (*c && !((*c >= '0' && *c <= '9') || *c == '-' || *c == '+')) c++;
	if (!*c) return false;
	char* end = nullptr;
	float v = std::strtof(c, &end);
	if (end == c || !std::isfinite(v)) return false;
	*out = v;
	return true;
}

static const char* const QF_MODE_LABELS[4] = {"AD", "AHR", "Cycle", "Bipolar LFO"};

struct QuadFunctionGenerator : Module {
	enum ParamId {
		CLOCK_SOURCE_PARAM, BPM_PARAM,
		CH1_MODE_PARAM, CH1_RISE_PARAM, CH1_FALL_PARAM, CH1_SHAPE_PARAM, CH1_LEVEL_PARAM,
		CH2_MODE_PARAM, CH2_RISE_PARAM, CH2_FALL_PARAM, CH2_SHAPE_PARAM, CH2_LEVEL_PARAM,
		CH3_MODE_PARAM, CH3_RISE_PARAM, CH3_FALL_PARAM, CH3_SHAPE_PARAM, CH3_LEVEL_PARAM,
		CH4_MODE_PARAM, CH4_RISE_PARAM, CH4_FALL_PARAM, CH4_SHAPE_PARAM, CH4_LEVEL_PARAM,
		SELECTED_CHANNEL_PARAM,
		EDIT_MODE_PARAM, EDIT_RISE_PARAM, EDIT_FALL_PARAM, EDIT_SHAPE_PARAM, EDIT_LEVEL_PARAM,
		PARAMS_LEN
	};
	enum InputId {
		CLOCK_INPUT,
		CH1_GATE_INPUT, CH1_RISE_CV_INPUT, CH1_FALL_CV_INPUT,
		CH2_GATE_INPUT, CH2_RISE_CV_INPUT, CH2_FALL_CV_INPUT,
		CH3_GATE_INPUT, CH3_RISE_CV_INPUT, CH3_FALL_CV_INPUT,
		CH4_GATE_INPUT, CH4_RISE_CV_INPUT, CH4_FALL_CV_INPUT,
		INPUTS_LEN
	};
	enum OutputId { CH1_CV_OUTPUT, CH1_EOC_OUTPUT, CH2_CV_OUTPUT, CH2_EOC_OUTPUT, CH3_CV_OUTPUT, CH3_EOC_OUTPUT, CH4_CV_OUTPUT, CH4_EOC_OUTPUT, OUTPUTS_LEN };
	enum LightId { LIGHTS_LEN };

	struct ChanState {
		int stage = 0; // 0 idle, 1 rising, 2 holding, 3 falling
		float phase = 0.f;
		float value = 0.f;
		bool lastTrigHigh = false;
		int eocRemaining = 0;
		void reset() {
			stage = 0;
			phase = 0.f;
			value = 0.f;
			lastTrigHigh = false;
			eocRemaining = 0;
		}
	};
	ChanState state[4][16];
	dsp::SchmittTrigger clockTrig;
	float clockAcc = 0.f;
	// Effective stage times, channel 0, for spoken quantities under CV.
	float effSec[4][2] = {{0.1f, 0.2f}, {0.1f, 0.2f}, {0.1f, 0.2f}, {0.1f, 0.2f}};

	int selectedChannel = 0;
	int lastSelectedChannel = -1;
	float lastEditMode=std::numeric_limits<float>::quiet_NaN();
	float lastEditRise=std::numeric_limits<float>::quiet_NaN();
	float lastEditFall=std::numeric_limits<float>::quiet_NaN();
	float lastEditShape=std::numeric_limits<float>::quiet_NaN();
	float lastEditLevel=std::numeric_limits<float>::quiet_NaN();


	struct TimeQuantity : ParamQuantity {
		int chan = 0;
		int stage = 0; // 0 rise, 1 fall
		float knobSec() { return qfKnobSec(getValue()); }
		std::string getDisplayValueString() override {
			auto* m = dynamic_cast<QuadFunctionGenerator*>(module);
			int c = (chan >= 0) ? chan : (m ? m->selectedChannel : 0);
			float v = m ? m->effSec[c][stage] : knobSec();
			if (v < 1.f) return string::f("%.0f ms", (double) std::round(v * 1000.f));
			return string::f("%.2f s", (double) v);
		}
		float getDisplayValue() override { return knobSec(); }
		void setDisplayValue(float v) override { setValue(qfSecFrac(v)); }
		void setDisplayValueString(std::string s) override {
			float v = 0.f;
			if (!qfParseFloat(s, &v)) return;
			if (s.find("ms") != std::string::npos) v /= 1000.f;
			setDisplayValue(v);
		}
	};
	struct ModeQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			return QF_MODE_LABELS[qfClampi((int) std::round(getValue()), 0, 3)];
		}
		void setDisplayValueString(std::string s) override {
			for (int i = 0; i < 4; i++) {
				if (s == QF_MODE_LABELS[i]) { setValue((float) i); return; }
			}
			float v = 0.f;
			if (qfParseFloat(s, &v)) setValue((float) qfClampi((int) std::round(v), 0, 3));
		}
	};
	struct LevelQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			return string::f("%.0f%%", (double) std::round(getValue() * 100.f));
		}
		float getDisplayValue() override { return getValue() * 100.f; }
		void setDisplayValue(float v) override { setValue(qfClamp01(v / 100.f)); }
		void setDisplayValueString(std::string s) override {
			float v = 0.f;
			if (!qfParseFloat(s, &v)) return;
			setDisplayValue(v);
		}
	};

	QuadFunctionGenerator() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configSwitch(CLOCK_SOURCE_PARAM, 0.f, 1.f, 0.f, "Clock Source", {"Internal", "External"});
		configParam(BPM_PARAM, 20.f, 330.f, 120.f, "BPM", " BPM");
		configInput(CLOCK_INPUT, "Clock Input");
		configParam<ModeQuantity>(CH1_MODE_PARAM, 0.f, 3.f, 0.f, "Channel 1 Mode");
		getParamQuantity(CH1_MODE_PARAM)->snapEnabled = true;
		configParam<TimeQuantity>(CH1_RISE_PARAM, 0.f, 1.f, qfSecFrac(0.1f), "Channel 1 Rise");
		if (auto* q = dynamic_cast<TimeQuantity*>(getParamQuantity(CH1_RISE_PARAM))) { q->chan = 0; q->stage = 0; }
		configParam<TimeQuantity>(CH1_FALL_PARAM, 0.f, 1.f, qfSecFrac(0.2f), "Channel 1 Fall");
		if (auto* q = dynamic_cast<TimeQuantity*>(getParamQuantity(CH1_FALL_PARAM))) { q->chan = 0; q->stage = 1; }
		configSwitch(CH1_SHAPE_PARAM, 0.f, 2.f, 1.f, "Channel 1 Shape", {"Log", "Linear", "Exp"});
		configParam<LevelQuantity>(CH1_LEVEL_PARAM, 0.f, 1.f, 1.f, "Channel 1 Level");
		configInput(CH1_GATE_INPUT, "Channel 1 Gate Input");
		configInput(CH1_RISE_CV_INPUT, "Channel 1 Rise CV Input");
		configInput(CH1_FALL_CV_INPUT, "Channel 1 Fall CV Input");
		configOutput(CH1_CV_OUTPUT, "Channel 1 CV Output");
		configOutput(CH1_EOC_OUTPUT, "Channel 1 EOC Output");
		configParam<ModeQuantity>(CH2_MODE_PARAM, 0.f, 3.f, 0.f, "Channel 2 Mode");
		getParamQuantity(CH2_MODE_PARAM)->snapEnabled = true;
		configParam<TimeQuantity>(CH2_RISE_PARAM, 0.f, 1.f, qfSecFrac(0.1f), "Channel 2 Rise");
		if (auto* q = dynamic_cast<TimeQuantity*>(getParamQuantity(CH2_RISE_PARAM))) { q->chan = 1; q->stage = 0; }
		configParam<TimeQuantity>(CH2_FALL_PARAM, 0.f, 1.f, qfSecFrac(0.2f), "Channel 2 Fall");
		if (auto* q = dynamic_cast<TimeQuantity*>(getParamQuantity(CH2_FALL_PARAM))) { q->chan = 1; q->stage = 1; }
		configSwitch(CH2_SHAPE_PARAM, 0.f, 2.f, 1.f, "Channel 2 Shape", {"Log", "Linear", "Exp"});
		configParam<LevelQuantity>(CH2_LEVEL_PARAM, 0.f, 1.f, 1.f, "Channel 2 Level");
		configInput(CH2_GATE_INPUT, "Channel 2 Gate Input");
		configInput(CH2_RISE_CV_INPUT, "Channel 2 Rise CV Input");
		configInput(CH2_FALL_CV_INPUT, "Channel 2 Fall CV Input");
		configOutput(CH2_CV_OUTPUT, "Channel 2 CV Output");
		configOutput(CH2_EOC_OUTPUT, "Channel 2 EOC Output");
		configParam<ModeQuantity>(CH3_MODE_PARAM, 0.f, 3.f, 0.f, "Channel 3 Mode");
		getParamQuantity(CH3_MODE_PARAM)->snapEnabled = true;
		configParam<TimeQuantity>(CH3_RISE_PARAM, 0.f, 1.f, qfSecFrac(0.1f), "Channel 3 Rise");
		if (auto* q = dynamic_cast<TimeQuantity*>(getParamQuantity(CH3_RISE_PARAM))) { q->chan = 2; q->stage = 0; }
		configParam<TimeQuantity>(CH3_FALL_PARAM, 0.f, 1.f, qfSecFrac(0.2f), "Channel 3 Fall");
		if (auto* q = dynamic_cast<TimeQuantity*>(getParamQuantity(CH3_FALL_PARAM))) { q->chan = 2; q->stage = 1; }
		configSwitch(CH3_SHAPE_PARAM, 0.f, 2.f, 1.f, "Channel 3 Shape", {"Log", "Linear", "Exp"});
		configParam<LevelQuantity>(CH3_LEVEL_PARAM, 0.f, 1.f, 1.f, "Channel 3 Level");
		configInput(CH3_GATE_INPUT, "Channel 3 Gate Input");
		configInput(CH3_RISE_CV_INPUT, "Channel 3 Rise CV Input");
		configInput(CH3_FALL_CV_INPUT, "Channel 3 Fall CV Input");
		configOutput(CH3_CV_OUTPUT, "Channel 3 CV Output");
		configOutput(CH3_EOC_OUTPUT, "Channel 3 EOC Output");
		configParam<ModeQuantity>(CH4_MODE_PARAM, 0.f, 3.f, 0.f, "Channel 4 Mode");
		getParamQuantity(CH4_MODE_PARAM)->snapEnabled = true;
		configParam<TimeQuantity>(CH4_RISE_PARAM, 0.f, 1.f, qfSecFrac(0.1f), "Channel 4 Rise");
		if (auto* q = dynamic_cast<TimeQuantity*>(getParamQuantity(CH4_RISE_PARAM))) { q->chan = 3; q->stage = 0; }
		configParam<TimeQuantity>(CH4_FALL_PARAM, 0.f, 1.f, qfSecFrac(0.2f), "Channel 4 Fall");
		if (auto* q = dynamic_cast<TimeQuantity*>(getParamQuantity(CH4_FALL_PARAM))) { q->chan = 3; q->stage = 1; }
		configSwitch(CH4_SHAPE_PARAM, 0.f, 2.f, 1.f, "Channel 4 Shape", {"Log", "Linear", "Exp"});
		configParam<LevelQuantity>(CH4_LEVEL_PARAM, 0.f, 1.f, 1.f, "Channel 4 Level");
		configInput(CH4_GATE_INPUT, "Channel 4 Gate Input");
		configInput(CH4_RISE_CV_INPUT, "Channel 4 Rise CV Input");
		configInput(CH4_FALL_CV_INPUT, "Channel 4 Fall CV Input");
		configOutput(CH4_CV_OUTPUT, "Channel 4 CV Output");
		configOutput(CH4_EOC_OUTPUT, "Channel 4 EOC Output");

		configSwitch(SELECTED_CHANNEL_PARAM, 0.f, 3.f, 0.f, "Selected Channel", {"Channel 1","Channel 2","Channel 3","Channel 4"});
		configParam<ModeQuantity>(EDIT_MODE_PARAM, 0.f, 3.f, 0.f, "Mode");
		getParamQuantity(EDIT_MODE_PARAM)->snapEnabled = true;
		configParam<TimeQuantity>(EDIT_RISE_PARAM, 0.f, 1.f, qfSecFrac(0.1f), "Rise");
		if (auto* q = dynamic_cast<TimeQuantity*>(getParamQuantity(EDIT_RISE_PARAM))) { q->chan = -1; q->stage = 0; }
		configParam<TimeQuantity>(EDIT_FALL_PARAM, 0.f, 1.f, qfSecFrac(0.2f), "Fall");
		if (auto* q = dynamic_cast<TimeQuantity*>(getParamQuantity(EDIT_FALL_PARAM))) { q->chan = -1; q->stage = 1; }
		configSwitch(EDIT_SHAPE_PARAM, 0.f, 2.f, 1.f, "Shape", {"Log","Linear","Exp"});
		configParam<LevelQuantity>(EDIT_LEVEL_PARAM, 0.f, 1.f, 1.f, "Level");
	}

	void onReset() override {
		Module::onReset();
		for (int c = 0; c < 4; c++) {
			for (int p = 0; p < 16; p++) state[c][p].reset();
			effSec[c][0] = 0.1f;
			effSec[c][1] = 0.2f;
		}
		clockTrig.reset();
		clockAcc = 0.f;
	}

	static float polyVal(Input& in, int ch) {
		if (!in.isConnected()) return 0.f;
		int n = in.getChannels();
		if (n <= 0) return 0.f;
		return qfSan(in.getVoltage(ch < n ? ch : 0));
	}

	static float shapeVal(int shapeIdx, float x) {
		float v = qfClamp01(x);
		if (shapeIdx == 0) return std::sqrt(v);
		if (shapeIdx == 2) return v * v;
		return v;
	}
	static float inverseShapeVal(int shapeIdx, float y) {
		float v = qfClamp01(y);
		if (shapeIdx == 0) return v * v;
		if (shapeIdx == 2) return std::sqrt(v);
		return v;
	}

	void syncFocusedEditor() {
		static const int modeIds[4]={CH1_MODE_PARAM,CH2_MODE_PARAM,CH3_MODE_PARAM,CH4_MODE_PARAM};
		static const int riseIds[4]={CH1_RISE_PARAM,CH2_RISE_PARAM,CH3_RISE_PARAM,CH4_RISE_PARAM};
		static const int fallIds[4]={CH1_FALL_PARAM,CH2_FALL_PARAM,CH3_FALL_PARAM,CH4_FALL_PARAM};
		static const int shapeIds[4]={CH1_SHAPE_PARAM,CH2_SHAPE_PARAM,CH3_SHAPE_PARAM,CH4_SHAPE_PARAM};
		static const int levelIds[4]={CH1_LEVEL_PARAM,CH2_LEVEL_PARAM,CH3_LEVEL_PARAM,CH4_LEVEL_PARAM};
		int sel = qfClampi((int)std::round(params[SELECTED_CHANNEL_PARAM].getValue()),0,3);
		if (sel != lastSelectedChannel) {
			selectedChannel = sel;
			params[EDIT_MODE_PARAM].setValue(params[modeIds[sel]].getValue());
			params[EDIT_RISE_PARAM].setValue(params[riseIds[sel]].getValue());
			params[EDIT_FALL_PARAM].setValue(params[fallIds[sel]].getValue());
			params[EDIT_SHAPE_PARAM].setValue(params[shapeIds[sel]].getValue());
			params[EDIT_LEVEL_PARAM].setValue(params[levelIds[sel]].getValue());
			lastSelectedChannel = sel;
			lastEditMode=params[EDIT_MODE_PARAM].getValue(); lastEditRise=params[EDIT_RISE_PARAM].getValue(); lastEditFall=params[EDIT_FALL_PARAM].getValue(); lastEditShape=params[EDIT_SHAPE_PARAM].getValue(); lastEditLevel=params[EDIT_LEVEL_PARAM].getValue();
			return;
		}
		selectedChannel = sel;
		auto syncF=[&](int editId, float& last, int dstId, float lo, float hi){
			float v=qfSan(params[editId].getValue()); v=v<lo?lo:(v>hi?hi:v);
			if(!std::isfinite(last)||v!=last){ params[dstId].setValue(v); last=v; }
		};
		syncF(EDIT_MODE_PARAM,lastEditMode,modeIds[sel],0.f,3.f);
		syncF(EDIT_RISE_PARAM,lastEditRise,riseIds[sel],0.f,1.f);
		syncF(EDIT_FALL_PARAM,lastEditFall,fallIds[sel],0.f,1.f);
		syncF(EDIT_SHAPE_PARAM,lastEditShape,shapeIds[sel],0.f,2.f);
		syncF(EDIT_LEVEL_PARAM,lastEditLevel,levelIds[sel],0.f,1.f);
	}

	void process(const ProcessArgs& args) override {
		float sr = args.sampleRate > 0.f ? args.sampleRate : 44100.f;
		syncFocusedEditor();
		static const int modeIds[4] = {CH1_MODE_PARAM, CH2_MODE_PARAM, CH3_MODE_PARAM, CH4_MODE_PARAM};
		static const int riseIds[4] = {CH1_RISE_PARAM, CH2_RISE_PARAM, CH3_RISE_PARAM, CH4_RISE_PARAM};
		static const int fallIds[4] = {CH1_FALL_PARAM, CH2_FALL_PARAM, CH3_FALL_PARAM, CH4_FALL_PARAM};
		static const int shapeIds[4] = {CH1_SHAPE_PARAM, CH2_SHAPE_PARAM, CH3_SHAPE_PARAM, CH4_SHAPE_PARAM};
		static const int levelIds[4] = {CH1_LEVEL_PARAM, CH2_LEVEL_PARAM, CH3_LEVEL_PARAM, CH4_LEVEL_PARAM};
		static const int gateIds[4] = {CH1_GATE_INPUT, CH2_GATE_INPUT, CH3_GATE_INPUT, CH4_GATE_INPUT};
		static const int riseCvIds[4] = {CH1_RISE_CV_INPUT, CH2_RISE_CV_INPUT, CH3_RISE_CV_INPUT, CH4_RISE_CV_INPUT};
		static const int fallCvIds[4] = {CH1_FALL_CV_INPUT, CH2_FALL_CV_INPUT, CH3_FALL_CV_INPUT, CH4_FALL_CV_INPUT};
		static const int cvOutIds[4] = {CH1_CV_OUTPUT, CH2_CV_OUTPUT, CH3_CV_OUTPUT, CH4_CV_OUTPUT};
		static const int eocOutIds[4] = {CH1_EOC_OUTPUT, CH2_EOC_OUTPUT, CH3_EOC_OUTPUT, CH4_EOC_OUTPUT};

		bool external = params[CLOCK_SOURCE_PARAM].getValue() > 0.5f;
		float bpm = qfSan(params[BPM_PARAM].getValue());
		bpm = bpm < 20.f ? 20.f : (bpm > 330.f ? 330.f : bpm);
		bool clockRise = false;
		if (external) {
			clockRise = clockTrig.process(qfSan(inputs[CLOCK_INPUT].getVoltage()));
			clockAcc = 0.f;
		} else {
			(void) clockTrig.process(qfSan(inputs[CLOCK_INPUT].getVoltage()));
			float samplesPer16th = sr * 60.f / bpm / 4.f;
			clockAcc += 1.f;
			if (clockAcc >= samplesPer16th) {
				clockAcc = 0.f;
				clockRise = true;
			}
		}
		int eocLen = std::max(1, (int) std::round(sr * 0.002f));

		for (int c = 0; c < 4; c++) {
			int mode = qfClampi((int) std::round(params[modeIds[c]].getValue()), 0, 3);
			float riseKnobSec = qfKnobSec(params[riseIds[c]].getValue());
			float fallKnobSec = qfKnobSec(params[fallIds[c]].getValue());
			int shapeIdx = qfClampi((int) std::round(params[shapeIds[c]].getValue()), 0, 2);
			float level = qfClamp01(params[levelIds[c]].getValue());

			int nCh = qfClampi(std::max({1, inputs[gateIds[c]].getChannels(), inputs[riseCvIds[c]].getChannels(), inputs[fallCvIds[c]].getChannels()}), 1, 16);
			outputs[cvOutIds[c]].setChannels(nCh);
			outputs[eocOutIds[c]].setChannels(nCh);

			for (int p = 0; p < nCh; p++) {
				ChanState& st = state[c][p];
				float trigV = polyVal(inputs[gateIds[c]], p);
				bool trigHigh = trigV > 0.5f;
				bool trigRise = trigHigh && !st.lastTrigHigh;
				bool trigFall = !trigHigh && st.lastTrigHigh;
				st.lastTrigHigh = trigHigh;

				float riseCv = polyVal(inputs[riseCvIds[c]], p);
				riseCv = riseCv < -10.f ? -10.f : (riseCv > 10.f ? 10.f : riseCv);
				float fallCv = polyVal(inputs[fallCvIds[c]], p);
				fallCv = fallCv < -10.f ? -10.f : (fallCv > 10.f ? 10.f : fallCv);
				float riseT = std::max(0.001f, riseKnobSec * std::pow(2.f, qfSan(riseCv)));
				float fallT = std::max(0.001f, fallKnobSec * std::pow(2.f, qfSan(fallCv)));
				if (p == 0) {
					effSec[c][0] = riseT;
					effSec[c][1] = fallT;
				}
				float riseStep = 1.f / std::max(1.f, riseT * sr);
				float fallStep = 1.f / std::max(1.f, fallT * sr);

				if (mode == 0) { // AD
					if (trigRise) {
						st.stage = 1;
						st.phase = 0.f;
					}
					if (st.stage == 1) {
						st.phase += riseStep;
						if (st.phase >= 1.f) {
							st.value = 1.f;
							st.stage = 3;
							st.phase = 0.f;
						} else {
							st.value = shapeVal(shapeIdx, st.phase);
						}
					} else if (st.stage == 3) {
						st.phase += fallStep;
						if (st.phase >= 1.f) {
							st.phase = 0.f;
							st.value = 0.f;
							st.stage = 0;
							st.eocRemaining = eocLen;
						} else {
							st.value = 1.f - shapeVal(shapeIdx, st.phase);
						}
					} else {
						st.value = 0.f;
					}
				} else if (mode == 1) { // AHR
					if (trigRise) {
						st.stage = 1;
						st.phase = 0.f;
					}
					if (trigFall && st.stage != 0 && st.stage != 3) {
						st.phase = inverseShapeVal(shapeIdx, 1.f - qfClamp01(st.value));
						st.stage = 3;
					}
					if (st.stage == 1) {
						st.phase += riseStep;
						if (st.phase >= 1.f) {
							st.value = 1.f;
							st.stage = trigHigh ? 2 : 3;
							if (st.stage == 3) st.phase = 0.f;
						} else {
							st.value = shapeVal(shapeIdx, st.phase);
						}
					} else if (st.stage == 2) {
						st.value = 1.f;
						if (!trigHigh) {
							st.stage = 3;
							st.phase = 0.f;
						}
					} else if (st.stage == 3) {
						st.phase += fallStep;
						if (st.phase >= 1.f) {
							st.phase = 0.f;
							st.value = 0.f;
							st.stage = 0;
							st.eocRemaining = eocLen;
						} else {
							st.value = 1.f - shapeVal(shapeIdx, st.phase);
						}
					} else {
						st.value = 0.f;
					}
				} else { // Cycle / Bipolar LFO
					if (trigRise || clockRise) {
						st.stage = 1;
						st.phase = 0.f;
					}
					if (st.stage == 0) {
						st.stage = 1;
						st.phase = 0.f;
					}
					if (st.stage == 1) {
						st.phase += riseStep;
						if (st.phase >= 1.f) {
							st.value = 1.f;
							st.stage = 3;
							st.phase = 0.f;
						} else {
							st.value = shapeVal(shapeIdx, st.phase);
						}
					} else if (st.stage == 3) {
						st.phase += fallStep;
						if (st.phase >= 1.f) {
							st.value = 0.f;
							st.stage = 1;
							st.phase = 0.f;
							st.eocRemaining = eocLen;
						} else {
							st.value = 1.f - shapeVal(shapeIdx, st.phase);
						}
					}
				}

				float unipolar = qfClamp01(st.value) * level;
				float out = 0.f;
				if (mode == 3) {
					out = (unipolar * 2.f - level) * 5.f;
					out = out < -10.f ? -10.f : (out > 10.f ? 10.f : out);
				} else {
					out = unipolar * 10.f;
					out = out < 0.f ? 0.f : (out > 10.f ? 10.f : out);
				}
				outputs[cvOutIds[c]].setVoltage(qfSan(out), p);

				float eocV = 0.f;
				if (st.eocRemaining > 0) {
					eocV = 10.f;
					st.eocRemaining -= 1;
				}
				outputs[eocOutIds[c]].setVoltage(eocV, p);
			}
		}
	}

};

struct QuadFunctionGeneratorWidget : ModuleWidget {
	QuadFunctionGeneratorWidget(QuadFunctionGenerator* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/QuadFunctionGenerator.svg")));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, box.size.y - RACK_GRID_WIDTH)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, box.size.y - RACK_GRID_WIDTH)));

		// Global / focused editor
		addParam(createParamCentered<CKSS>(Vec(90.f, 42.f), module, QuadFunctionGenerator::CLOCK_SOURCE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(180.f, 42.f), module, QuadFunctionGenerator::BPM_PARAM));
		addInput(createInputCentered<PJ301MPort>(Vec(270.f, 42.f), module, QuadFunctionGenerator::CLOCK_INPUT));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(360.f, 42.f), module, QuadFunctionGenerator::SELECTED_CHANNEL_PARAM));

		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(95.f, 110.f), module, QuadFunctionGenerator::EDIT_MODE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(160.f, 110.f), module, QuadFunctionGenerator::EDIT_RISE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(275.f, 110.f), module, QuadFunctionGenerator::EDIT_FALL_PARAM));
		addParam(createParamCentered<CKSSThree>(Vec(395.f, 110.f), module, QuadFunctionGenerator::EDIT_SHAPE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(460.f, 110.f), module, QuadFunctionGenerator::EDIT_LEVEL_PARAM));

		// Per-channel patch points (all visible)
		addInput(createInputCentered<PJ301MPort>(Vec(35.f, 110.f), module, QuadFunctionGenerator::CH1_GATE_INPUT));
		addInput(createInputCentered<PJ301MPort>(Vec(215.f, 110.f), module, QuadFunctionGenerator::CH1_RISE_CV_INPUT));
		addInput(createInputCentered<PJ301MPort>(Vec(330.f, 110.f), module, QuadFunctionGenerator::CH1_FALL_CV_INPUT));
		addOutput(createOutputCentered<PJ301MPort>(Vec(530.f, 110.f), module, QuadFunctionGenerator::CH1_CV_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(Vec(590.f, 110.f), module, QuadFunctionGenerator::CH1_EOC_OUTPUT));

		addInput(createInputCentered<PJ301MPort>(Vec(35.f, 180.f), module, QuadFunctionGenerator::CH2_GATE_INPUT));
		addInput(createInputCentered<PJ301MPort>(Vec(215.f, 180.f), module, QuadFunctionGenerator::CH2_RISE_CV_INPUT));
		addInput(createInputCentered<PJ301MPort>(Vec(330.f, 180.f), module, QuadFunctionGenerator::CH2_FALL_CV_INPUT));
		addOutput(createOutputCentered<PJ301MPort>(Vec(530.f, 180.f), module, QuadFunctionGenerator::CH2_CV_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(Vec(590.f, 180.f), module, QuadFunctionGenerator::CH2_EOC_OUTPUT));

		addInput(createInputCentered<PJ301MPort>(Vec(35.f, 250.f), module, QuadFunctionGenerator::CH3_GATE_INPUT));
		addInput(createInputCentered<PJ301MPort>(Vec(215.f, 250.f), module, QuadFunctionGenerator::CH3_RISE_CV_INPUT));
		addInput(createInputCentered<PJ301MPort>(Vec(330.f, 250.f), module, QuadFunctionGenerator::CH3_FALL_CV_INPUT));
		addOutput(createOutputCentered<PJ301MPort>(Vec(530.f, 250.f), module, QuadFunctionGenerator::CH3_CV_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(Vec(590.f, 250.f), module, QuadFunctionGenerator::CH3_EOC_OUTPUT));

		addInput(createInputCentered<PJ301MPort>(Vec(35.f, 320.f), module, QuadFunctionGenerator::CH4_GATE_INPUT));
		addInput(createInputCentered<PJ301MPort>(Vec(215.f, 320.f), module, QuadFunctionGenerator::CH4_RISE_CV_INPUT));
		addInput(createInputCentered<PJ301MPort>(Vec(330.f, 320.f), module, QuadFunctionGenerator::CH4_FALL_CV_INPUT));
		addOutput(createOutputCentered<PJ301MPort>(Vec(530.f, 320.f), module, QuadFunctionGenerator::CH4_CV_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(Vec(590.f, 320.f), module, QuadFunctionGenerator::CH4_EOC_OUTPUT));
	}
};

Model* modelQuadFunctionGenerator = createModel<QuadFunctionGenerator, QuadFunctionGeneratorWidget>("QuadFunctionGenerator");
