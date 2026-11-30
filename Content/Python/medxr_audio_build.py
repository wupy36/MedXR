"""
Builds the MedXR MetaSound library procedurally (no recorded audio).

Run headless (editor may stay open; close any of these assets first if you rebuild them):
  UnrealEditor-Cmd.exe MedXRSuite.uproject -run=pythonscript -script="<path>/medxr_audio_build.py" -unattended -nullrhi
or in the editor: Tools > Execute Python Script.

Each sound is a recipe of layers. A layer is one oscillator or noise source with an optional pitch sweep, an optional
state-variable filter (with optional cutoff sweep), an AD amplitude envelope, a start delay and an optional pulse train.
Every source exposes two inputs the game can set at play time:
  Gain         (float, 1 = as designed)
  Pitch Scale  (float, 1 = as designed; small random spreads stop repeated ticks sounding mechanical)
Rebuilding overwrites the assets: hand edits to these graphs are lost, so tune the recipes here instead.

Alarm patterns follow the generic priority rhythms of IEC 60601-1-8 (high: 3+2 pulses twice, medium: 3 pulses,
low: 2 pulses); they are not any manufacturer's tones. The game repeats a burst while an alarm is active.
"""
import unreal

PACKAGE = "/Game/MedXR/Audio/MetaSounds"
ATT_PATH = "/Game/MedXR/Audio"
AUTHOR = "MedXR"
LOG_PATH = None  # set by the caller to also write a report file

OK = unreal.MetaSoundBuilderResult.SUCCEEDED
_report = []


def log(msg):
    _report.append(str(msg))
    unreal.log("[medxr_audio] %s" % msg)


def cname(ns, name, variant=""):
    return unreal.MetasoundFrontendClassName(namespace=ns, name=name, variant=variant)


C_SINE = cname("UE", "Sine", "Audio")
C_TRI = cname("UE", "Triangle", "Audio")
C_SQUARE = cname("UE", "Square", "Audio")
C_SAW = cname("UE", "Saw", "Audio")
C_NOISE = cname("UE", "Noise", "Audio")
C_SVF = cname("UE", "State Variable Filter", "Audio")
C_ENV_AUDIO = cname("AD Envelope", "AD Envelope", "Audio")
C_ENV_FLOAT = cname("AD Envelope", "AD Envelope", "Float")
C_MAPRANGE = cname("MapRange", "MapRange", "Float")
C_MUL_F = cname("UE", "Multiply", "Float")
C_MUL_A = cname("UE", "Multiply", "Audio")
C_MUL_AF = cname("UE", "Multiply", "Audio by Float")
C_ADD_A = cname("UE", "Add", "Audio")
C_DELAY = cname("UE", "Trigger Delay", "")
C_REPEAT = cname("UE", "TriggerRepeat", "")

OSC = {"sine": C_SINE, "tri": C_TRI, "square": C_SQUARE, "saw": C_SAW}
FILTER_OUT = {"lp": "Low Pass Filter", "hp": "High Pass Filter", "bp": "Band Pass"}


class Graph:
    """Thin wrapper over a MetaSound source builder that records the first failure."""

    def __init__(self, name, one_shot):
        self.bs = unreal.get_engine_subsystem(unreal.MetaSoundBuilderSubsystem)
        res = self.bs.create_source_builder("MedXRAudio_" + name, unreal.MetaSoundOutputAudioFormat.MONO, one_shot)
        self.b, self.on_play, self.on_finished, self.audio_out, status = res
        self.name = name
        self.errors = []
        if status != OK:
            self.errors.append("create_source_builder")

    def _check(self, status, what):
        if status != OK:
            self.errors.append(what)

    def node(self, cls):
        h, status = self.b.add_node_by_class_name(cls, 1)
        if status != OK:
            h, status = self.b.add_node_by_class_name(cls, 2)
        self._check(status, "add %s.%s.%s" % (cls.namespace, cls.name, cls.variant))
        return h

    def pin_in(self, node, name):
        h, status = self.b.find_node_input_by_name(node, name)
        self._check(status, "input '%s'" % name)
        return h

    def pin_out(self, node, name):
        h, status = self.b.find_node_output_by_name(node, name)
        self._check(status, "output '%s'" % name)
        return h

    def connect(self, out_handle, in_handle, what=""):
        self._check(self.b.connect_nodes(out_handle, in_handle), "connect %s" % what)

    def set_float(self, node, pin, value):
        lit = self.bs.create_float_meta_sound_literal(float(value))[0]
        self._check(self.b.set_node_input_default(self.pin_in(node, pin), lit), "default %s=%s" % (pin, value))

    def set_int(self, node, pin, value):
        lit = self.bs.create_int_meta_sound_literal(int(value))[0]
        self._check(self.b.set_node_input_default(self.pin_in(node, pin), lit), "default %s=%s" % (pin, value))

    def graph_float_input(self, name, default):
        lit = self.bs.create_float_meta_sound_literal(float(default))[0]
        h, status = self.b.add_graph_input_node(name, "Float", lit, False)
        self._check(status, "graph input %s" % name)
        return h


def L(kind, f=0.0, f_end=None, sweep=0.05, filt=None, cut=1000.0, cut_end=None, res=0.3,
      a=0.002, d=0.1, level=0.5, delay=0.0, pulses=1, period=0.2, sustain=False):
    """One layer. kind: sine | tri | square | saw | noise. Times in seconds, frequencies in Hz."""
    return dict(kind=kind, f=f, f_end=f_end, sweep=sweep, filt=filt, cut=cut, cut_end=cut_end, res=res,
                a=a, d=d, level=level, delay=delay, pulses=pulses, period=period, sustain=sustain)


def sweep_value(g, trig, start, end, time):
    """Float that jumps to `start` on trig and glides to `end` over `time` (AD envelope through MapRange)."""
    env = g.node(C_ENV_FLOAT)
    g.connect(trig, g.pin_in(env, "Trigger"), "sweep trigger")
    g.set_float(env, "Attack Time", 0.001)
    g.set_float(env, "Decay Time", max(0.001, time))
    m = g.node(C_MAPRANGE)
    g.connect(g.pin_out(env, "Out Envelope"), g.pin_in(m, "In"), "sweep map")
    g.set_float(m, "In Range A", 0.0)
    g.set_float(m, "In Range B", 1.0)
    g.set_float(m, "Out Range A", end)
    g.set_float(m, "Out Range B", start)
    return g.pin_out(m, "Out Value")


def build_layer(g, layer, pitch_scale):
    trig = g.on_play
    if layer["delay"] > 0:
        dn = g.node(C_DELAY)
        g.connect(trig, g.pin_in(dn, "In"), "delay in")
        g.set_float(dn, "Delay Time", layer["delay"])
        trig = g.pin_out(dn, "Out")
    if layer["pulses"] > 1:
        rp = g.node(C_REPEAT)
        g.connect(trig, g.pin_in(rp, "Start"), "repeat start")
        g.set_float(rp, "Period", layer["period"])
        g.set_int(rp, "Num Repeats", layer["pulses"])
        trig = g.pin_out(rp, "RepeatOut")

    # Source
    if layer["kind"] == "noise":
        src = g.node(C_NOISE)
        audio = g.pin_out(src, "Audio")
    else:
        osc = g.node(OSC[layer["kind"]])
        mul = g.node(C_MUL_F)
        if layer["f_end"] is not None:
            g.connect(sweep_value(g, trig, layer["f"], layer["f_end"], layer["sweep"]), g.pin_in(mul, "PrimaryOperand"), "pitch sweep")
        else:
            g.set_float(mul, "PrimaryOperand", layer["f"])
        g.connect(pitch_scale, g.pin_in(mul, "AdditionalOperands"), "pitch scale")
        g.connect(g.pin_out(mul, "Out"), g.pin_in(osc, "Frequency"), "frequency")
        audio = g.pin_out(osc, "Audio")

    # Filter
    if layer["filt"]:
        svf = g.node(C_SVF)
        g.connect(audio, g.pin_in(svf, "In"), "filter in")
        if layer["cut_end"] is not None:
            g.connect(sweep_value(g, trig, layer["cut"], layer["cut_end"], layer["a"] + layer["d"]), g.pin_in(svf, "Cutoff Frequency"), "cutoff sweep")
        else:
            g.set_float(svf, "Cutoff Frequency", layer["cut"])
        g.set_float(svf, "Resonance", layer["res"])
        audio = g.pin_out(svf, FILTER_OUT[layer["filt"]])

    # Amplitude envelope
    if not layer["sustain"]:
        env = g.node(C_ENV_AUDIO)
        g.connect(trig, g.pin_in(env, "Trigger"), "env trigger")
        g.set_float(env, "Attack Time", max(0.0005, layer["a"]))
        g.set_float(env, "Decay Time", max(0.001, layer["d"]))
        vca = g.node(C_MUL_A)
        g.connect(audio, g.pin_in(vca, "PrimaryOperand"), "vca in")
        g.connect(g.pin_out(env, "Out Envelope"), g.pin_in(vca, "AdditionalOperands"), "vca env")
        audio = g.pin_out(vca, "Out")

    # Level
    lvl = g.node(C_MUL_AF)
    g.connect(audio, g.pin_in(lvl, "PrimaryOperand"), "level in")
    g.set_float(lvl, "AdditionalOperands", layer["level"])
    return g.pin_out(lvl, "Out")


def layer_end(layer):
    return layer["delay"] + (layer["pulses"] - 1) * layer["period"] + layer["period"] * (1 if layer["pulses"] > 1 else 0) + layer["a"] + layer["d"]


def build_sound(name, layers, one_shot=True, attenuation=None, tail=0.05):
    g = Graph(name, one_shot)
    gain = g.graph_float_input("Gain", 1.0)
    pitch = g.graph_float_input("Pitch Scale", 1.0)

    mix = None
    for layer in layers:
        out = build_layer(g, layer, pitch)
        if mix is None:
            mix = out
        else:
            add = g.node(C_ADD_A)
            g.connect(mix, g.pin_in(add, "PrimaryOperand"), "mix a")
            g.connect(out, g.pin_in(add, "AdditionalOperands"), "mix b")
            mix = g.pin_out(add, "Out")

    master = g.node(C_MUL_AF)
    g.connect(mix, g.pin_in(master, "PrimaryOperand"), "master in")
    g.connect(gain, g.pin_in(master, "AdditionalOperands"), "master gain")
    g.connect(g.pin_out(master, "Out"), g.audio_out[0], "audio out")

    if one_shot:
        # Finish after the longest layer (plus a short tail) so the voice frees itself.
        done = g.node(C_DELAY)
        g.connect(g.on_play, g.pin_in(done, "In"), "finish in")
        g.set_float(done, "Delay Time", max(layer_end(l) for l in layers) + tail)
        g.connect(g.pin_out(done, "Out"), g.on_finished, "on finished")

    if g.errors:
        log("FAIL %s: %s" % (name, "; ".join(g.errors[:6])))
        return None

    asset_name = "MS_" + name
    full = "%s/%s" % (PACKAGE, asset_name)
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        unreal.EditorAssetLibrary.delete_asset(full)
    es = unreal.get_editor_subsystem(unreal.MetaSoundEditorSubsystem)
    asset, status = es.build_to_asset(g.b, AUTHOR, asset_name, PACKAGE)
    if status != OK or not asset:
        log("FAIL %s: build_to_asset" % name)
        return None
    obj = unreal.load_asset(full)
    if obj and attenuation:
        obj.set_editor_property("attenuation_settings", attenuation)
    log("OK   %s" % asset_name)
    return obj


def make_attenuation(name, inner_cm, falloff_cm):
    full = "%s/%s" % (ATT_PATH, name)
    att = unreal.load_asset(full) if unreal.EditorAssetLibrary.does_asset_exist(full) else None
    if not att:
        att = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, ATT_PATH, unreal.SoundAttenuation, None)
    s = att.get_editor_property("attenuation")
    for prop, val in (("spatialize", True), ("attenuate", True), ("falloff_distance", float(falloff_cm)),
                      ("attenuation_shape_extents", unreal.Vector(float(inner_cm), 0.0, 0.0))):
        try:
            s.set_editor_property(prop, val)
        except Exception as e:  # property names differ between engine versions; report and keep going
            log("attenuation %s: cannot set %s (%s)" % (name, prop, e))
    att.set_editor_property("attenuation", s)
    return att


def recipes():
    """name -> (layers, one_shot, attenuation key: None = 2D UI, 'hand', 'device', 'room')."""
    R = {}
    # ---- Shared interaction ----
    R["UI_Hover"] = ([L("sine", 2400, a=0.001, d=0.025, level=0.22)], True, None)
    R["UI_Press"] = ([L("tri", 1600, f_end=1100, sweep=0.03, a=0.001, d=0.05, level=0.55),
                      L("noise", filt="hp", cut=4000, a=0.0005, d=0.012, level=0.2)], True, None)
    R["UI_Back"] = ([L("tri", 1200, f_end=700, sweep=0.08, a=0.001, d=0.09, level=0.5)], True, None)
    R["Menu_Open"] = ([L("sine", 660, a=0.005, d=0.12, level=0.4),
                       L("sine", 990, a=0.005, d=0.18, level=0.35, delay=0.07)], True, None)
    R["Menu_Close"] = ([L("sine", 990, a=0.005, d=0.12, level=0.35),
                        L("sine", 660, a=0.005, d=0.18, level=0.4, delay=0.07)], True, None)
    R["Toggle_On"] = ([L("sine", 1320, f_end=880, sweep=0.0, a=0.002, d=0.08, level=0.4)], True, None)
    R["Toggle_Off"] = ([L("sine", 880, f_end=1320, sweep=0.0, a=0.002, d=0.08, level=0.4)], True, None)
    R["Grab"] = ([L("noise", filt="bp", cut=900, res=0.5, a=0.001, d=0.04, level=0.6),
                  L("sine", 220, f_end=150, sweep=0.03, a=0.001, d=0.05, level=0.45)], True, "hand")
    R["Release"] = ([L("sine", 300, f_end=220, sweep=0.03, a=0.001, d=0.04, level=0.3),
                     L("noise", filt="bp", cut=1500, a=0.0005, d=0.02, level=0.25)], True, "hand")
    R["Dial_Tick"] = ([L("noise", filt="bp", cut=3500, res=0.7, a=0.0005, d=0.008, level=0.55),
                       L("square", 2000, a=0.0005, d=0.004, level=0.08)], True, "hand")
    R["Fade_Whoosh"] = ([L("noise", filt="bp", cut=300, cut_end=2000, res=0.4, a=0.25, d=0.45, level=0.4)], True, None)
    # ---- Anatomy ----
    R["Snap_Success"] = ([L("noise", filt="bp", cut=2500, res=0.6, a=0.0005, d=0.015, level=0.55),
                          L("sine", 1046.5, a=0.002, d=0.5, level=0.3, delay=0.02),
                          L("sine", 1568.0, a=0.002, d=0.6, level=0.2, delay=0.02),
                          L("sine", 2093.0, a=0.002, d=0.35, level=0.08, delay=0.02)], True, "device")
    R["Snap_Miss"] = ([L("tri", 180, f_end=120, sweep=0.1, filt="lp", cut=800, a=0.003, d=0.15, level=0.5)], True, "device")
    R["Hint"] = ([L("sine", 1760, a=0.005, d=0.25, level=0.25),
                  L("sine", 2637, a=0.005, d=0.3, level=0.2, delay=0.06),
                  L("sine", 3520, a=0.005, d=0.3, level=0.1, delay=0.12)], True, None)
    R["Success_Flourish"] = ([L("sine", 523.25, a=0.005, d=0.35, level=0.3),
                              L("sine", 659.25, a=0.005, d=0.35, level=0.3, delay=0.12),
                              L("sine", 783.99, a=0.005, d=0.7, level=0.32, delay=0.24),
                              L("tri", 261.63, a=0.01, d=0.9, level=0.12, delay=0.24)], True, None)
    # ---- Ventilator ----
    R["Vent_PowerOn"] = ([L("saw", 800, f_end=200, sweep=0.0, filt="lp", cut=2000, a=0.01, d=0.35, level=0.3),
                          L("sine", 1000, a=0.003, d=0.15, level=0.3, delay=0.3)], True, "device")
    R["Vent_PowerOff"] = ([L("saw", 150, f_end=800, sweep=0.4, filt="lp", cut=1500, a=0.01, d=0.45, level=0.3)], True, "device")
    R["Vent_Start"] = ([L("square", 880, filt="lp", cut=3000, a=0.003, d=0.09, level=0.3, pulses=2, period=0.14)], True, "device")
    R["Vent_Stop"] = ([L("square", 660, filt="lp", cut=3000, a=0.003, d=0.2, level=0.3)], True, "device")
    R["Setting_Confirm"] = ([L("square", 1320, filt="lp", cut=3500, a=0.002, d=0.08, level=0.25),
                             L("square", 1760, filt="lp", cut=3500, a=0.002, d=0.1, level=0.25, delay=0.09)], True, "device")
    R["Setting_Pending"] = ([L("sine", 1100, a=0.002, d=0.04, level=0.3)], True, "device")
    R["Breath_Inhale"] = ([L("noise", filt="bp", cut=600, cut_end=1100, res=0.3, a=0.35, d=0.65, level=0.35),
                           L("noise", filt="lp", cut=400, a=0.3, d=0.7, level=0.15)], True, "device")
    R["Breath_Exhale"] = ([L("noise", filt="hp", cut=3000, a=0.0005, d=0.01, level=0.35),
                           L("tri", 300, a=0.0005, d=0.02, level=0.12),
                           L("noise", filt="bp", cut=900, cut_end=450, res=0.3, a=0.05, d=1.1, level=0.28)], True, "device")
    # Alarm bursts (the game re-triggers a burst while the alarm is active).
    hi = dict(filt="lp", cut=3000, a=0.015, d=0.12, period=0.2)
    R["Alarm_High"] = ([L("square", 554, level=0.22, pulses=3, **hi),
                        L("square", 554, level=0.22, pulses=2, delay=0.85, **hi),
                        L("square", 554, level=0.22, pulses=3, delay=2.0, **hi),
                        L("square", 554, level=0.22, pulses=2, delay=2.85, **hi),
                        L("tri", 1108, level=0.1, pulses=3, **hi),
                        L("tri", 1108, level=0.1, pulses=2, delay=0.85, **hi),
                        L("tri", 1108, level=0.1, pulses=3, delay=2.0, **hi),
                        L("tri", 1108, level=0.1, pulses=2, delay=2.85, **hi)], True, "device")
    R["Alarm_Medium"] = ([L("square", 440, filt="lp", cut=2200, a=0.02, d=0.2, level=0.25, pulses=3, period=0.3),
                          L("tri", 880, a=0.02, d=0.2, level=0.1, pulses=3, period=0.3)], True, "device")
    R["Alarm_Low"] = ([L("square", 330, filt="lp", cut=1500, a=0.03, d=0.3, level=0.22, pulses=2, period=0.35)], True, "device")
    R["Alarm_Silence"] = ([L("sine", 880, f_end=660, sweep=0.1, a=0.003, d=0.2, level=0.35)], True, "device")
    R["Alarm_Cleared"] = ([L("sine", 783.99, a=0.004, d=0.18, level=0.3),
                           L("sine", 523.25, a=0.004, d=0.35, level=0.3, delay=0.12)], True, "device")
    R["Circuit_Connect"] = ([L("noise", filt="bp", cut=2200, res=0.6, a=0.0005, d=0.02, level=0.6),
                             L("noise", filt="lp", cut=3000, a=0.01, d=0.15, level=0.12, delay=0.02)], True, "device")
    R["Circuit_Disconnect"] = ([L("noise", filt="bp", cut=1800, res=0.6, a=0.0005, d=0.02, level=0.5),
                                L("noise", filt="hp", cut=2000, a=0.005, d=0.6, level=0.3)], True, "device")
    R["Scenario_Start"] = ([L("sine", 587.33, a=0.005, d=0.2, level=0.3),
                            L("sine", 880.0, a=0.005, d=0.3, level=0.3, delay=0.1)], True, None)
    # ---- Ambience (looping) ----
    R["Room_Hub"] = ([L("noise", filt="lp", cut=400, level=0.05, sustain=True),
                      L("noise", filt="bp", cut=150, res=0.4, level=0.03, sustain=True)], False, "room")
    R["Room_ICU"] = ([L("noise", filt="lp", cut=500, level=0.05, sustain=True),
                      L("sine", 120, level=0.012, sustain=True),
                      L("sine", 240, level=0.006, sustain=True)], False, "room")
    return R


def main(report_path=None):
    for p in (PACKAGE, ATT_PATH):
        if not unreal.EditorAssetLibrary.does_directory_exist(p):
            unreal.EditorAssetLibrary.make_directory(p)
    att = {
        "hand": make_attenuation("ATT_MedXR_Hand", 30, 600),
        "device": make_attenuation("ATT_MedXR_Device", 80, 1500),
        "room": None,
    }
    built, failed = 0, 0
    for name, (layers, one_shot, att_key) in recipes().items():
        obj = build_sound(name, layers, one_shot, att.get(att_key) if att_key else None)
        if obj:
            built += 1
        else:
            failed += 1
    unreal.EditorAssetLibrary.save_directory(ATT_PATH, only_if_is_dirty=False, recursive=True)
    log("built %d, failed %d" % (built, failed))
    if report_path:
        with open(report_path, "w") as f:
            f.write("\n".join(_report))


if __name__ == "__main__":
    import os
    main(os.environ.get("MEDXR_AUDIO_REPORT"))
