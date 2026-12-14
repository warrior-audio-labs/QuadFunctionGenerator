#!/usr/bin/env python3
"""Rewrite QuadFunctionGenerator.cpp: explicit per-control config/widget lines,
replacing loop-helper ID arithmetic there. process() already uses explicit
ID arrays. Run once; output is committed source."""
import pathlib, re

p = pathlib.Path(__file__).resolve().parent.parent / "src" / "QuadFunctionGenerator.cpp"
src = p.read_text()

cfg = ["\tQuadFunctionGenerator() {",
       "\t\tconfig(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);",
       '\t\tconfigSwitch(CLOCK_SOURCE_PARAM, 0.f, 1.f, 0.f, "Clock Source", {"Internal", "External"});',
       '\t\tconfigParam(BPM_PARAM, 20.f, 330.f, 120.f, "BPM", " BPM");',
       '\t\tconfigInput(CLOCK_INPUT, "Clock Input");']
F100 = "qfSecFrac(0.1f)"
F200 = "qfSecFrac(0.2f)"
for c in range(4):
    n = c + 1
    cfg.append(f'\t\tconfigParam<ModeQuantity>(CH{n}_MODE_PARAM, 0.f, 3.f, 0.f, "Channel {n} Mode");')
    cfg.append(f'\t\tgetParamQuantity(CH{n}_MODE_PARAM)->snapEnabled = true;')
    cfg.append(f'\t\tconfigParam<TimeQuantity>(CH{n}_RISE_PARAM, 0.f, 1.f, {F100}, "Channel {n} Rise");')
    cfg.append(f'\t\tif (auto* q = dynamic_cast<TimeQuantity*>(getParamQuantity(CH{n}_RISE_PARAM))) {{ q->chan = {c}; q->stage = 0; }}')
    cfg.append(f'\t\tconfigParam<TimeQuantity>(CH{n}_FALL_PARAM, 0.f, 1.f, {F200}, "Channel {n} Fall");')
    cfg.append(f'\t\tif (auto* q = dynamic_cast<TimeQuantity*>(getParamQuantity(CH{n}_FALL_PARAM))) {{ q->chan = {c}; q->stage = 1; }}')
    cfg.append(f'\t\tconfigSwitch(CH{n}_SHAPE_PARAM, 0.f, 2.f, 1.f, "Channel {n} Shape", {{"Log", "Linear", "Exp"}});')
    cfg.append(f'\t\tconfigParam<LevelQuantity>(CH{n}_LEVEL_PARAM, 0.f, 1.f, 1.f, "Channel {n} Level");')
    cfg.append(f'\t\tconfigInput(CH{n}_GATE_INPUT, "Channel {n} Gate Input");')
    cfg.append(f'\t\tconfigInput(CH{n}_RISE_CV_INPUT, "Channel {n} Rise CV Input");')
    cfg.append(f'\t\tconfigInput(CH{n}_FALL_CV_INPUT, "Channel {n} Fall CV Input");')
    cfg.append(f'\t\tconfigOutput(CH{n}_CV_OUTPUT, "Channel {n} CV Output");')
    cfg.append(f'\t\tconfigOutput(CH{n}_EOC_OUTPUT, "Channel {n} EOC Output");')
cfg.append("\t}")
cfg_text = "\n".join(cfg)
src2 = re.sub(r"\tQuadFunctionGenerator\(\) \{.*?\n\t\}\n", cfg_text + "\n", src, count=1, flags=re.S)
assert src2 != src, "constructor replace failed"
src = src2

ROWS = [110, 180, 250, 320]
wid = []
for c in range(4):
    n = c + 1
    y = ROWS[c]
    wid.append(f'\t\taddInput(createInputCentered<PJ301MPort>(Vec(35.f, {y}.f), module, QuadFunctionGenerator::CH{n}_GATE_INPUT));')
    wid.append(f'\t\taddParam(createParamCentered<RoundBlackSnapKnob>(Vec(95.f, {y}.f), module, QuadFunctionGenerator::CH{n}_MODE_PARAM));')
    wid.append(f'\t\taddParam(createParamCentered<RoundBlackKnob>(Vec(160.f, {y}.f), module, QuadFunctionGenerator::CH{n}_RISE_PARAM));')
    wid.append(f'\t\taddInput(createInputCentered<PJ301MPort>(Vec(215.f, {y}.f), module, QuadFunctionGenerator::CH{n}_RISE_CV_INPUT));')
    wid.append(f'\t\taddParam(createParamCentered<RoundBlackKnob>(Vec(275.f, {y}.f), module, QuadFunctionGenerator::CH{n}_FALL_PARAM));')
    wid.append(f'\t\taddInput(createInputCentered<PJ301MPort>(Vec(330.f, {y}.f), module, QuadFunctionGenerator::CH{n}_FALL_CV_INPUT));')
    wid.append(f'\t\taddParam(createParamCentered<CKSSThree>(Vec(395.f, {y}.f), module, QuadFunctionGenerator::CH{n}_SHAPE_PARAM));')
    wid.append(f'\t\taddParam(createParamCentered<RoundBlackKnob>(Vec(460.f, {y}.f), module, QuadFunctionGenerator::CH{n}_LEVEL_PARAM));')
    wid.append(f'\t\taddOutput(createOutputCentered<PJ301MPort>(Vec(530.f, {y}.f), module, QuadFunctionGenerator::CH{n}_CV_OUTPUT));')
    wid.append(f'\t\taddOutput(createOutputCentered<PJ301MPort>(Vec(590.f, {y}.f), module, QuadFunctionGenerator::CH{n}_EOC_OUTPUT));')
wid_text = "\n".join(wid)
start = src.index("\t\tconst float rowY[4]")
end = src.index("\t}\n};\n\nModel* modelQuadFunctionGenerator")
src = src[:start] + wid_text + "\n" + src[end:]

src = re.sub(r"\tstatic int chanParam\(int c, int k\)[^\n]*\n", "", src)
assert "chanParam" not in src
p.write_text(src)
print("rewrote", p, len(src.splitlines()), "lines")
