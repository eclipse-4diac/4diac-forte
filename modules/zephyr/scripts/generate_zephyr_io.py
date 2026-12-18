#!/usr/bin/env python3
# Copyright (c) 2026 KT Elektronik GmbH
# SPDX-License-Identifier: EPL-2.0

# Build-time code generator: parses Zephyr edt.pickle and emits:
#   1. forte_zephyr_io_gen.inc      - C++ descriptors, pinctrl, ZephyrSafeState_<board>, FORTE_ZephyrSafeIO_<board>
#   2. ZephyrIO_<board>.fbt         - Main IEC 61499 hardware I/O FB (GPIO, ADC, PWM, WS2812, QDEC)
#   3. ZephyrSafeState_<board>.dtp  - Structured fail-safe state type (distinct from .fbt for 4diac TypeLibrary)
#   4. ZephyrSafeIO_<board>.fbt     - Constructor FB building ZephyrSafeState_<board>
import argparse
import base64
import datetime
import hashlib
import os
import pickle
import re
import sys
from pathlib import Path
from xml.sax.saxutils import escape


def sorted_aliases(edt, prefix: str):
    pat = re.compile(rf"^{re.escape(prefix)}(\d*)$")
    out = []
    for node in edt.nodes:
        for name in getattr(node, "aliases", []):
            m = pat.match(name)
            if m:
                idx = int(m.group(1)) if m.group(1) else 0
                out.append((idx, name, node))
    out.sort(key=lambda x: (x[0], x[1]))
    return out


def resolve_pinctrl_pins(edt, node):
    pins, t = [], node
    for c in (node.parent, node.bus_node):
        if "pinctrl-0" not in t.props and c is not None and "pinctrl-0" in c.props: t = c
    gctrls = {n.unit_addr: n.dep_ordinal for n in edt.nodes if "gpio-controller" in n.props and n.unit_addr is not None}
    gid0 = gctrls.get(0, 0)
    for pc in getattr(t, "pinctrl", []) or []:
        compats = set(pc.node.parent.compats) if pc.node.parent else set()
        for g in pc.node.children.values():
            pm = g.props.get("pinmux")
            for v in (pm.val if pm and isinstance(pm.val, list) else ([pm.val] if pm else [])): 
                if hasattr(v, "dep_ordinal"):
                    m = re.match(r"gpio_(?:ad_b\d+_\d+|b\d+_\d+|emc_\d+|sd_b\d+_\d+)_gpio(\d+)_io(\d+)", v.name)
                    if not m:
                        pad = re.match(r"(gpio_(?:ad_b\d+_\d+|b\d+_\d+|emc_\d+|sd_b\d+_\d+))_", v.name)
                        sib = next((s for s in v.parent.children.values() if pad and s.name.startswith(pad.group(1)+"_gpio")), None)
                        m = re.match(r".*_gpio(\d+)_io(\d+)", sib.name) if sib else None
                    pins.append((gctrls.get(int(m.group(1)), gid0), int(m.group(2))) if m else (v.dep_ordinal, 0))
                elif isinstance(v, int):
                    if any("espressif,esp32" in c for c in compats):
                        pnum = v & 0x3F
                        pins.append((gctrls.get(pnum >> 5, gid0), pnum & 0x1F))
                    elif any("st,stm32" in c for c in compats):
                        pins.append((gctrls.get((v >> 12) & 0xF, gid0), (v >> 8) & 0xF))
                    elif any("nordic,nrf" in c for c in compats):
                        pnum = v & 0x1FF
                        pins.append((gctrls.get(pnum >> 5, gid0), pnum & 0x1F))
    return pins, (t if "pinctrl-0" in t.props else None)

def fmt_pins(pins):
    return f", pin {"/".join(str(p) for _, p in pins)}" if pins else ""

def extract_ios(edt):
    gpios, adcs, pwms, led_strips, qdecs = [], [], [], [], []
    used = set()

    for idx, alias, node in sorted_aliases(edt, "led"):
        if alias != f"led{idx}":
            continue
        port = f"LED{idx}"
        used.add(port)
        lbl = node.props["label"].val if "label" in node.props else alias
        gpios.append({
            "port": port,
            "var": f"gpio_led_{idx}",
            "decl": (
                f"static const struct gpio_dt_spec gpio_led_{idx} = "
                f"GPIO_DT_SPEC_GET(DT_ALIAS({alias}), gpios);"
            ),
            "flags": "GPIO_OUTPUT",
            "comment": f"Digital Output ({lbl})",
        })

    for idx, alias, node in sorted_aliases(edt, "sw"):
        if alias != f"sw{idx}":
            continue
        port = f"SW{idx}"
        used.add(port)
        lbl = node.props["label"].val if "label" in node.props else alias
        gpios.append({
            "port": port,
            "var": f"gpio_sw_{idx}",
            "decl": (
                f"static const struct gpio_dt_spec gpio_sw_{idx} = "
                f"GPIO_DT_SPEC_GET(DT_ALIAS({alias}), gpios);"
            ),
            "flags": "GPIO_INPUT | GPIO_INT_EDGE_BOTH",
            "comment": f"Digital Input ({lbl})",
        })

    try:
        user = edt.get_node("/zephyr,user")
    except Exception:
        user = None
    if user is not None and "digital-gpios" in user.props:
        for idx, entry in enumerate(user.props["digital-gpios"].val):
            pin = entry.data.get("pin", idx)
            cand = f"D{pin}" if f"D{pin}" not in used else f"DIO{idx}"
            port = re.sub(r"[^A-Za-z0-9_]", "_", cand)
            used.add(port)
            gpios.append({
                "port": port,
                "var": f"gpio_user_{idx}",
                "decl": (
                    f"static const struct gpio_dt_spec gpio_user_{idx} = "
                    f"GPIO_DT_SPEC_GET_BY_IDX(DT_PATH(zephyr_user), digital_gpios, {idx});"
                ),
                "flags": "GPIO_INPUT | GPIO_OUTPUT",
                "comment": f"Digital I/O ({entry.controller.name} pin {pin})",
            })

    if user is not None and "io-channels" in user.props:
        for idx, entry in enumerate(user.props["io-channels"].val):
            ch = entry.data.get("input", idx)
            adcs.append({
                "port": f"ADC_CH_{idx}",
                "decl": f"ADC_DT_SPEC_GET_BY_IDX(DT_PATH(zephyr_user), {idx}),",
                "comment": f"Analog Input ({entry.controller.name} ch {ch})",
            })

    pwm_list = [x for x in sorted_aliases(edt, "pwm") if x[1] == f"pwm{x[0]}"]
    for idx, alias, node in pwm_list:
        port = "PWM" if len(pwm_list) == 1 else f"PWM{idx}"
        pwms.append({
            "port": port,
            "var": f"pwm_spec_{idx}",
            "decl": (
                f"static const struct pwm_dt_spec pwm_spec_{idx} = "
                f"PWM_DT_SPEC_GET(DT_ALIAS({alias}));"
            ),
            "comment": f"PWM Output ({alias} -> {node.name}{fmt_pins(resolve_pinctrl_pins(edt, node)[0])})", "pins": resolve_pinctrl_pins(edt, node)[0], "pc_node": resolve_pinctrl_pins(edt, node)[1],
        })

    strip_list = sorted_aliases(edt, "led-strip")
    for idx, alias, node in strip_list:
        c_alias = alias.replace("-", "_")
        chain_len = node.props["chain-length"].val if "chain-length" in node.props else 1
        port = "LED_STRIP" if len(strip_list) == 1 else f"LED_STRIP{idx}"
        led_strips.append({
            "port": port,
            "c_alias": c_alias,
            "chain_len": chain_len,
            "comment": f"RGB LED Strip Output (0x00RRGGBB, {alias} -> {node.name}{fmt_pins(resolve_pinctrl_pins(edt, node)[0])})", "pins": resolve_pinctrl_pins(edt, node)[0], "pc_node": resolve_pinctrl_pins(edt, node)[1],
        })

    qdec_list = [x for x in sorted_aliases(edt, "qdec") if x[1] == f"qdec{x[0]}"]
    for idx, alias, node in qdec_list:
        port = "QDEC" if len(qdec_list) == 1 else f"QDEC{idx}"
        qdecs.append({"port": port, "alias": alias, "pins": (pins := ([(e.controller.dep_ordinal, e.data["pin"]) for e in node.props["gpios"].val] if "gpios" in node.props else resolve_pinctrl_pins(edt, node)[0])), "comment": f"Quadrature Decoder Input (DINT, {alias} -> {node.name}{fmt_pins(pins)})", "pc_node": resolve_pinctrl_pins(edt, node)[1]})
    return gpios, adcs, pwms, led_strips, qdecs


def get_reproducible_date(edt_pickle_path: Path) -> str:
    source_date_epoch = os.environ.get("SOURCE_DATE_EPOCH")
    if source_date_epoch is not None:
        ts = int(source_date_epoch)
    else:
        ts = edt_pickle_path.stat().st_mtime
    return datetime.datetime.fromtimestamp(ts, tz=datetime.timezone.utc).date().isoformat()


def safe_type_name(fb_name: str) -> str:
    return fb_name.replace("ZephyrIO", "ZephyrSafeIO", 1) if "ZephyrIO" in fb_name else f"{fb_name}_SafeIO"


def safe_state_type_name(fb_name: str) -> str:
    return fb_name.replace("ZephyrIO", "ZephyrSafeState", 1) if "ZephyrIO" in fb_name else f"{fb_name}_SafeState"

def extract_safe_fields(gpios, pwms):
    fields = []
    for idx, g in enumerate(gpios):
        if "GPIO_OUTPUT" in g["flags"]:
            fields.append({"port": g["port"], "kind": "gpio", "idx": idx, "type": "BOOL", "init": "FALSE"})
    for idx, p in enumerate(pwms):
        fields.append({"port": p["port"], "kind": "pwm", "idx": idx, "type": "UDINT", "init": "0"})
    return fields

def render_safe_dtp(sname: str, desc: str, vdate: str, fields) -> str:
    rows = [f'\t\t<VarDeclaration Name="{escape(f["port"])}_SAFE" Type="{f["type"]}" InitialValue="{f["init"]}"/>\n\t\t<VarDeclaration Name="{escape(f["port"])}_SAFE_EN" Type="BOOL" InitialValue="TRUE"/>' for f in fields] or ['\t\t<VarDeclaration Name="DUMMY" Type="BOOL" InitialValue="FALSE"/>']
    return f'<?xml version="1.0" encoding="UTF-8"?>\n<DataType Name="{escape(sname)}" Comment="{escape(desc)}">\n\t<Identification Standard="61499-2" Description="{escape(desc)}">\n\t</Identification>\n\t<VersionInfo Version="1.0" Author="generate_zephyr_io.py" Date="{escape(vdate)}">\n\t</VersionInfo>\n\t<CompilerInfo packageName="eclipse4diac::io::zephyr">\n\t</CompilerInfo>\n\t<StructuredType>\n{'\n'.join(rows)}\n\t</StructuredType>\n</DataType>\n'

def render_safe_fbt(sname: str, dname: str, desc: str, vdate: str, fields) -> str:
    ws, vs = [], []
    for f in fields:
        for suf, tp, ini in (("_SAFE", f["type"], f["init"]), ("_SAFE_EN", "BOOL", "TRUE")):
            vn = f'{f["port"]}{suf}'
            ws.append(f'\t\t\t\t<With Var="{escape(vn)}"/>')
            vs.append(f'\t\t\t<VarDeclaration Name="{escape(vn)}" Type="{tp}" InitialValue="{ini}"/>')
    return f'<?xml version="1.0" encoding="UTF-8"?>\n<FBType Name="{escape(sname)}" Comment="{escape(desc)}">\n\t<Identification Standard="61499-2" Description="{escape(desc)}">\n\t</Identification>\n\t<VersionInfo Version="1.0" Author="generate_zephyr_io.py" Date="{escape(vdate)}">\n\t</VersionInfo>\n\t<CompilerInfo packageName="eclipse4diac::io::zephyr">\n\t</CompilerInfo>\n\t<InterfaceList>\n\t\t<EventInputs>\n\t\t\t<Event Name="REQ" Type="Event" Comment="Build Safe IO Configuration">\n{'\n'.join(ws)}\n\t\t\t</Event>\n\t\t</EventInputs>\n\t\t<EventOutputs>\n\t\t\t<Event Name="CNF" Type="Event" Comment="Configuration Ready">\n\t\t\t\t<With Var="SAFE_CFG"/>\n\t\t\t</Event>\n\t\t</EventOutputs>\n\t\t<InputVars>\n{'\n'.join(vs)}\n\t\t</InputVars>\n\t\t<OutputVars>\n\t\t\t<VarDeclaration Name="SAFE_CFG" Type="eclipse4diac::io::zephyr::{escape(dname)}" Comment="Safe State Configuration Struct"/>\n\t\t</OutputVars>\n\t</InterfaceList>\n</FBType>\n'

# --- IEC 61499 XML (.fbt / .dtp) & C++ (.inc) Renderers ---
def render_fbt(fb_name: str, desc: str, version_date: str, gpios, adcs, pwms, led_strips, qdecs) -> str:
    ports = [x["port"] for x in gpios + adcs + pwms + led_strips + qdecs]
    withs = ['\t\t\t\t<With Var="QI"/>']
    withs += [f'\t\t\t\t<With Var="{escape(p)}"/>' for p in ports]
    withs += ['\t\t\t\t<With Var="UpdateInterval"/>', '\t\t\t\t<With Var="SAFE_CFG"/>', '\t\t\t\t<With Var="WDT_DEV_MODE"/>', '\t\t\t\t<With Var="SWAP_TIMEOUT"/>']

    vars_xml = [
        '\t\t\t<VarDeclaration Name="QI" Type="BOOL" '
        'Comment="Event Input Qualifier"/>'
    ]
    for item in gpios + adcs + pwms + led_strips + qdecs:
        vars_xml.append(
            f'\t\t\t<VarDeclaration Name="{escape(item["port"])}" '
            f'Type="STRING" Comment="{escape(item["comment"])}"/>'
        )
    vars_xml.append(
        '\t\t\t<VarDeclaration Name="UpdateInterval" Type="TIME" '
        'Comment="Poll Interval for Analog Inputs" InitialValue="T#40ms"/>'
    )
    dname = safe_state_type_name(fb_name)
    vars_xml.append(f'\t\t\t<VarDeclaration Name="SAFE_CFG" Type="eclipse4diac::io::zephyr::{escape(dname)}" Comment="Safe Output State Configuration"/>')
    vars_xml.append('\t\t\t<VarDeclaration Name="WDT_DEV_MODE" Type="BOOL" Comment="Disable Watchdog Reset When All Apps Stopped" InitialValue="FALSE"/>')
    vars_xml.append('\t\t\t<VarDeclaration Name="SWAP_TIMEOUT" Type="TIME" Comment="Watchdog Grace Window During App Swap" InitialValue="T#5s"/>')

    return (
        '<?xml version="1.0" encoding="UTF-8"?>\n'
        f'<FBType Name="{escape(fb_name)}" Comment="{escape(desc)}">\n'
        f'\t<Identification Standard="61499-2" Description="{escape(desc)}">\n'
        '\t</Identification>\n'
        f'\t<VersionInfo Version="1.0" Author="generate_zephyr_io.py" Date="{escape(version_date)}">\n'
        '\t</VersionInfo>\n'
        '\t<CompilerInfo packageName="eclipse4diac::io::zephyr">\n'
        '\t</CompilerInfo>\n'
        '\t<InterfaceList>\n'
        '\t\t<EventInputs>\n'
        '\t\t\t<Event Name="INIT" Type="Event" Comment="Service Initialization">\n'
        f'{chr(10).join(withs)}\n'
        '\t\t\t</Event>\n'
        '\t\t</EventInputs>\n'
        '\t\t<EventOutputs>\n'
        '\t\t\t<Event Name="INITO" Type="Event" Comment="Initialization Confirm">\n'
        '\t\t\t\t<With Var="QO"/>\n'
        '\t\t\t\t<With Var="STATUS"/>\n'
        '\t\t\t</Event>\n'
        '\t\t\t<Event Name="IND" Type="Event" Comment="Indication from Resource">\n'
        '\t\t\t\t<With Var="QO"/>\n'
        '\t\t\t\t<With Var="STATUS"/>\n'
        '\t\t\t</Event>\n'
        '\t\t</EventOutputs>\n'
        '\t\t<InputVars>\n'
        f'{chr(10).join(vars_xml)}\n'
        '\t\t</InputVars>\n'
        '\t\t<OutputVars>\n'
        '\t\t\t<VarDeclaration Name="QO" Type="BOOL" Comment="Event Output Qualifier"/>\n'
        '\t\t\t<VarDeclaration Name="STATUS" Type="STRING" Comment="Service Status"/>\n'
        '\t\t</OutputVars>\n'
        '\t</InterfaceList>\n'
        '</FBType>\n'
    )


# --- 4diac IDE v2 SHA3-512 TypeHash Calculation ---
def compute_fbt_type_hash(fbt_xml: str) -> str:
    """Compute Eclipse 4diac LibraryElementHasher v2:SHA3-512 hash from .fbt XML."""
    stripped = re.sub(
        r"\t<(?:Identification|VersionInfo)[\s\S]*?</(?:Identification|VersionInfo)>\r?\n",
        "",
        fbt_xml,
    )
    stripped = re.sub(r'\s+Comment="[^"]*"', "", stripped)
    stripped = stripped.replace("\r\n", "\n")
    digest = hashlib.sha3_512(stripped.encode("utf-8")).digest()
    return "v2:SHA3-512:" + base64.urlsafe_b64encode(digest).decode("ascii")


def render_inc(fb_name: str, type_hash: str, gpios, adcs, pwms, led_strips, qdecs) -> str:
    ports = [x["port"] for x in gpios + adcs + pwms + led_strips + qdecs]
    strids = ['"QI"_STRID'] + [f'"{p}"_STRID' for p in ports] + ['"UpdateInterval"_STRID', '"SAFE_CFG"_STRID', '"WDT_DEV_MODE"_STRID', '"SWAP_TIMEOUT"_STRID']

    out = [
        "// Auto-generated by scripts/generate_zephyr_io.py",
        f'static constexpr StringId kGeneratedTypeNameId = "eclipse4diac::io::zephyr::{fb_name}"_STRID;',
        f'static constexpr std::string_view kGeneratedTypeHash = "{type_hash}"sv;',
        f"static constexpr size_t kNumGPIOs = {len(gpios)};",
        f"static constexpr size_t kNumADCChannels = {len(adcs)};",
        f"static constexpr size_t kNumPWMs = {len(pwms)};",
        f"static constexpr size_t kNumLEDStrips = {len(led_strips)};",
        f"static constexpr size_t kNumQDECs = {len(qdecs)};",
        f"static constexpr size_t kNumIOPorts = {len(ports)};",
        f"static constexpr size_t kTotalDataInputs = {len(ports) + 5};",
        f"const auto cDataInputNames = std::array{{{', '.join(strids)}}};",
        "",
    ]

    for g in gpios:
        out.append(g["decl"])
    out.append(
        "struct ZephyrGpioSpecMod { "
        "const struct gpio_dt_spec *spec; gpio_flags_t flags; };"
    )
    if gpios:
        out.append("static const ZephyrGpioSpecMod kGpioSpecMods[] = {")
        out += [f'    {{&{g["var"]}, {g["flags"]}}},' for g in gpios]
        out.append("};")
    else:
        out.append("static const ZephyrGpioSpecMod *const kGpioSpecMods = nullptr;")

    out.append("")
    if adcs:
        out.append("static const struct adc_dt_spec kAdcChannels[] = {")
        out += [f'    {a["decl"]}' for a in adcs]
        out.append("};")
    else:
        out.append("static const struct adc_dt_spec *const kAdcChannels = nullptr;")

    out.append("")
    for p in pwms:
        out.append(p["decl"])
    if pwms:
        out.append("static const struct pwm_dt_spec *const kPwmSpecs[] = {")
        out += [f'    &{p["var"]},' for p in pwms]
        out.append("};")
    else:
        out.append("static const struct pwm_dt_spec *const *const kPwmSpecs = nullptr;")

    out.append("")
    out.append(
        "struct ZephyrLedStripSpec { "
        "const struct device *dev; size_t chainLength; };"
    )
    if led_strips:
        out.append("static const ZephyrLedStripSpec kLedStripSpecs[] = {")
        out += [
            f'    {{DEVICE_DT_GET(DT_ALIAS({s["c_alias"]})), {s["chain_len"]}}},'
            for s in led_strips
        ]
        out.append("};")
    else:
        out.append("static const ZephyrLedStripSpec *const kLedStripSpecs = nullptr;")
    out += ["", "static const struct device *const kQdecDevs[] = {"] + [f'    DEVICE_DT_GET(DT_ALIAS({q['alias']})),' for q in qdecs] + ["};"] if qdecs else ["", "static const struct device *const *const kQdecDevs = nullptr;"]
    all_ports = gpios + adcs + pwms + led_strips + qdecs
    pp_rows = [f"    {{{pidx}, {cid}, {pin}}}," for pidx, item in enumerate(all_ports) for cid, pin in item.get("pins", [])]
    out += ["", "struct ZephyrPortPin { size_t portIdx; int32_t ctrlId; int32_t pin; };", f"static constexpr size_t kNumPortPins = {len(pp_rows)};"]
    out += ["static const ZephyrPortPin kPortPins[] = {"] + pp_rows + ["};"] if pp_rows else ["static const ZephyrPortPin *const kPortPins = nullptr;"]
    seen_pc = set()
    for item in pwms + led_strips + qdecs:
        pcn = item.get("pc_node")
        if pcn is not None and pcn.dep_ordinal not in seen_pc:
            seen_pc.add(pcn.dep_ordinal)
            out.append(f"PINCTRL_DT_DEFINE(DT_NODELABEL({pcn.labels[0]}));" if pcn.labels else f"PINCTRL_DT_DEFINE(DT_PATH({pcn.path[1:]}));")
    out += ["static const struct pinctrl_dev_config *const kPwmPinctrl[] = {"] + [f"    COND_CODE_1(CONFIG_PINCTRL, (PINCTRL_DT_DEV_CONFIG_GET(DT_NODELABEL({x['pc_node'].labels[0]}))), (nullptr))," if x.get("pc_node") and x["pc_node"].labels else "    nullptr," for x in pwms] + ["};"] if pwms else ["static const struct pinctrl_dev_config *const *const kPwmPinctrl = nullptr;"]
    out += ["static const struct pinctrl_dev_config *const kLedStripPinctrl[] = {"] + [f"    COND_CODE_1(CONFIG_PINCTRL, (PINCTRL_DT_DEV_CONFIG_GET(DT_NODELABEL({x['pc_node'].labels[0]}))), (nullptr))," if x.get("pc_node") and x["pc_node"].labels else "    nullptr," for x in led_strips] + ["};"] if led_strips else ["static const struct pinctrl_dev_config *const *const kLedStripPinctrl = nullptr;"]
    out += ["static const struct pinctrl_dev_config *const kQdecPinctrl[] = {"] + [f"    COND_CODE_1(CONFIG_PINCTRL, (PINCTRL_DT_DEV_CONFIG_GET(DT_NODELABEL({x['pc_node'].labels[0]}))), (nullptr))," if x.get("pc_node") and x["pc_node"].labels else "    nullptr," for x in qdecs] + ["};"] if qdecs else ["static const struct pinctrl_dev_config *const *const kQdecPinctrl = nullptr;"]

    sname = safe_type_name(fb_name)
    dname = safe_state_type_name(fb_name)
    sfields = extract_safe_fields(gpios, pwms)
    sfbt = render_safe_fbt(sname, dname, sname, "2026-01-01", sfields)
    shash = compute_fbt_type_hash(sfbt)
    elems = [item for f in sfields for item in ((f'{f["port"]}_SAFE', "CIEC_BOOL" if f["type"] == "BOOL" else "CIEC_UDINT", "0_BOOL" if f["type"] == "BOOL" else "0_UDINT"), (f'{f["port"]}_SAFE_EN', "CIEC_BOOL", "1_BOOL"))] or [("DUMMY", "CIEC_BOOL", "0_BOOL")]
    estr = ", ".join(f'"{e[0]}"_STRID' for e in elems)
    out += ["", "class CIEC_ZephyrSafeIO final : public CIEC_STRUCT {", "  DECLARE_FIRMWARE_DATATYPE(ZephyrSafeIO)", "public:"] + [f'  {et} var_{en};' for en, et, _ in elems] + ['  CIEC_ZephyrSafeIO() : CIEC_STRUCT(), ' + ', '.join(f'var_{en}({ei})' for en, _, ei in elems) + ' {}', f'  size_t getStructSize() const override {{ return {len(elems)}; }}', "  const StringId *elementNames() const override { return scmElementNames; }", f'  StringId getStructTypeNameID() const override {{ return "eclipse4diac::io::zephyr::{dname}"_STRID; }}', f'  void setValue(const CIEC_ANY &v) override {{ if (v.getDataTypeID() == e_STRUCT && "eclipse4diac::io::zephyr::{dname}"_STRID == static_cast<const CIEC_STRUCT &>(v).getStructTypeNameID()) {{ operator=(static_cast<const CIEC_ZephyrSafeIO &>(v)); }} }}', '  CIEC_ANY *getMember(size_t i) override { switch (i) { ' + ' '.join(f'case {idx}: return &var_{en};' for idx, (en, _, _) in enumerate(elems)) + ' default: return nullptr; } }', '  const CIEC_ANY *getMember(size_t i) const override { switch (i) { ' + ' '.join(f'case {idx}: return &var_{en};' for idx, (en, _, _) in enumerate(elems)) + ' default: return nullptr; } }', "private:", "  static const StringId scmElementNames[];", "};", f'DEFINE_FIRMWARE_DATATYPE(ZephyrSafeIO, "eclipse4diac::io::zephyr::{dname}"_STRID);', f'const StringId CIEC_ZephyrSafeIO::scmElementNames[] = {{{estr}}};']
    out += ['inline void applySafeGpioConfig(const CIEC_ZephyrSafeIO &c, size_t idx, bool &en, bool &val) { en = true; val = false; ' + ' '.join(f'if (idx == {f["idx"]}) {{ en = static_cast<bool>(c.var_{f["port"]}_SAFE_EN); val = static_cast<bool>(c.var_{f["port"]}_SAFE); return; }}' for f in sfields if f["kind"] == "gpio") + ' }', 'inline void applySafePwmConfig(const CIEC_ZephyrSafeIO &c, size_t idx, bool &en, uint32_t &ns) { en = true; ns = 0; ' + ' '.join(f'if (idx == {f["idx"]}) {{ en = static_cast<bool>(c.var_{f["port"]}_SAFE_EN); ns = static_cast<uint32_t>(c.var_{f["port"]}_SAFE); return; }}' for f in sfields if f["kind"] == "pwm") + ' }']
    rlist = ' '.join(f'readData({i}, var_SAFE_CFG.var_{e[0]}, mConns[{i}]);' for i, e in enumerate(elems)); out += [f'class FORTE_ZephyrSafeIO final : public CFunctionBlock {{', f'  DECLARE_FIRMWARE_FB(FORTE_ZephyrSafeIO)', f'private:', f'  CIEC_ZephyrSafeIO var_SAFE_CFG;', f'  std::array<CDataConnection *, {len(elems)}> mConns{{}};', f'  CEventConnection conn_CNF;', f'  COutDataConnection<CIEC_ZephyrSafeIO> conn_SAFE_CFG;', f'  void executeEvent(TEventID id, CEventChainExecutionThread *const ecet) override {{ if (id == 0) {{ readInputData(0); sendOutputEvent(0, ecet); }} }}', f'  void readInputData(TEventID id) override {{ if (id == 0) {{ {rlist} }} }}', f'  void writeOutputData(TEventID id) override {{ if (id == 0) {{ writeData({len(elems)}, var_SAFE_CFG, conn_SAFE_CFG); }} }}', f'  void setInitialValues() override {{ CFunctionBlock::setInitialValues(); var_SAFE_CFG = CIEC_ZephyrSafeIO(); }}', f'public:', f'  FORTE_ZephyrSafeIO(StringId n, CFBContainer &c) : CFunctionBlock(c, scmSpec, n), conn_CNF(*this, 0), conn_SAFE_CFG(*this, 0, var_SAFE_CFG) {{}}', f'  CIEC_ANY *getDI(size_t i) override {{ return i < {len(elems)} ? var_SAFE_CFG.getMember(i) : nullptr; }}', f'  CIEC_ANY *getDO(size_t i) override {{ return i == 0 ? &var_SAFE_CFG : nullptr; }}', f'  CEventConnection *getEOConUnchecked(TPortId i) override {{ return i == 0 ? &conn_CNF : nullptr; }}', f'  CDataConnection **getDIConUnchecked(TPortId i) override {{ return i < {len(elems)} ? &mConns[i] : nullptr; }}', f'  CDataConnection *getDOConUnchecked(TPortId i) override {{ return i == 0 ? &conn_SAFE_CFG : nullptr; }}', f'private:', f'  static constexpr std::array<StringId, 1> scmEINames{{"REQ"_STRID}};', f'  static constexpr std::array<StringId, 1> scmEITypeNames{{"Event"_STRID}};', f'  static constexpr std::array<StringId, 1> scmEONames{{"CNF"_STRID}};', f'  static constexpr std::array<StringId, 1> scmEOTypeNames{{"Event"_STRID}};', f'  static constexpr std::array<StringId, {len(elems)}> scmDINames{{{{{estr}}}}};', f'  static constexpr std::array<StringId, 1> scmDONames{{"SAFE_CFG"_STRID}};', f'  static constexpr SFBInterfaceSpec scmSpec{{.mEINames = scmEINames, .mEITypeNames = scmEITypeNames, .mEONames = scmEONames, .mEOTypeNames = scmEOTypeNames, .mDINames = scmDINames, .mDONames = scmDONames, .mDIONames = {{}}, .mSocketNames = {{}}, .mPlugNames = {{}}}};', f'}};', f'DEFINE_FIRMWARE_FB(FORTE_ZephyrSafeIO, "eclipse4diac::io::zephyr::{sname}"_STRID, "{shash}"sv)']
    return "\n".join(out) + "\n"


# --- CLI Entrypoint ---
def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--zephyr-base", required=True)
    ap.add_argument("--edt-pickle", required=True)
    ap.add_argument("--board-name", required=True)
    ap.add_argument("--out-inc", required=True)
    ap.add_argument("--out-fbt", required=True)
    ap.add_argument("--fb-type-name", default="")
    args = ap.parse_args()

    dt_py = Path(args.zephyr_base) / "scripts" / "dts" / "python-devicetree" / "src"
    if dt_py.is_dir():
        sys.path.insert(0, str(dt_py))

    edt_pickle_path = Path(args.edt_pickle)
    with open(edt_pickle_path, "rb") as f:
        edt = pickle.load(f)

    fb_name = args.fb_type_name.strip()
    if not fb_name:
        board_id = re.sub(r"[^A-Za-z0-9_]", "_", args.board_name)
        fb_name = f"ZephyrIO_{board_id}"

    gpios, adcs, pwms, led_strips, qdecs = extract_ios(edt)
    desc = f"Auto-generated Zephyr Hardware I/O Configuration ({args.board_name})"
    version_date = get_reproducible_date(edt_pickle_path)
    fbt_text = render_fbt(fb_name, desc, version_date, gpios, adcs, pwms, led_strips, qdecs)
    type_hash = compute_fbt_type_hash(fbt_text)
    inc_text = render_inc(fb_name, type_hash, gpios, adcs, pwms, led_strips, qdecs)

    sname = safe_type_name(fb_name)
    dname = safe_state_type_name(fb_name); sfields = extract_safe_fields(gpios, pwms); fdir = Path(args.out_fbt).parent; items = ((args.out_inc, inc_text), (args.out_fbt, fbt_text), (str(fdir / f'{dname}.dtp'), render_safe_dtp(dname, dname, version_date, sfields)), (str(fdir / f'{sname}.fbt'), render_safe_fbt(sname, dname, sname, version_date, sfields)))
    for path_str, content in items:
        out_path = Path(path_str)
        out_path.parent.mkdir(parents=True, exist_ok=True)
        if not out_path.exists() or out_path.read_text(encoding="utf-8") != content:
            out_path.write_text(content, encoding="utf-8")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
