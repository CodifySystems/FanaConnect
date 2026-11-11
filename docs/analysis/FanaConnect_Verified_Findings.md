# FanaConnect - Verified Hardware Findings

**Status:** All data in this document was obtained through direct measurement (DMM + oscilloscope) against genuine Fanatec hardware, or through direct continuity testing. Nothing here is sourced from unverified documentation or assumption.

**Supersedes:** the handbrake figures in the project's earliest documents (0.4V–5.0V range, specific impedance/current claims, "verified by manufacturer" current limits). Those were **fabricated** during earlier AI-assisted drafting and never came from a real reference. The documents that carried them have been removed; `docs/Design.md` now holds the design.

**Design status (2026-11):** the measurements below stand unchanged. Three design conclusions drawn from them have since moved on, and `docs/Design.md` is authoritative for the circuit:
- The MCP6002 buffer described in Section 4.2.1 as a future option is now part of the design; firmware duty compensation remains only as a fallback (`HB_BUFFERED 0`).
- Section 4.3's shifter logic was changed to one shift per lever pull (the earlier code repeated while the lever was held), and the series resistor is 220Ω.
- Section 6's action items are superseded by `docs/Remaining_Tasks.md`. (Item 4 there says "Timer1"; the PWM is Timer2/OC2B on D3, as Section 4.2 states.)

---

## 1. RJ12 Common Pins (Both Shifter & Handbrake Ports)

| Pin | Function | Measured Value |
|-----|----------|-----------------|
| 1   | GND      | 0V (reference) |
| 6   | +5V supply | **+5.23 to +5.24 VDC** (measured under load, both ports) |

Confirmed via continuity + DMM using an inline 6P6C breakout board between the Fanatec wheel base and genuine peripherals.

---

## 2. Handbrake — RJ12 Pinout (Genuine Unit, via 3.5mm-to-RJ12 Adapter Cable)

The genuine Fanatec handbrake terminates in a 3.5mm TRS jack; the supplied adapter cable converts this to RJ12. Confirmed 3-conductor mapping:

| 3.5mm Conductor | RJ12 Pin | Function |
|---|---|---|
| Tip    | Pin 1 | GND |
| Ring (center) | Pin 6 | +5V supply |
| Sleeve (base/top) | Pin 5 | Sweep signal (analog, variable VDC) |

Only 3 of 6 RJ12 pins are active on the handbrake port, consistent with the 3-conductor 3.5mm jack.

### 2.1 Sensor Type (Inferred)

Resting voltage shifts measurably depending on direction of light pressure applied (pushing opposite the pull direction lowers resting voltage). This behavior is inconsistent with a simple linear potentiometer and is consistent with a **hall-effect sensor** with a mechanical preload/deflection response around a center point. Treat the "rest" voltage as nominal, not fixed — expect minor unit-to-unit and session-to-session variance.

### 2.2 Measured Voltage Range (DMM)

Two independent full-sweep measurements were taken (power-cycled between sets), using hand-estimated travel percentage (no positional indicator on the device):

**Sweep 1:**
| Travel % | Voltage |
|---|---|
| 0%   | 1.4V |
| 25%  | 2.1V |
| 50%  | 2.8V |
| 75%  | 3.5V |
| 100% | 4.14V |

**Sweep 2:**
| Travel % | Voltage |
|---|---|
| 0%   | 1.3V |
| 25%  | 2.03V |
| 50%  | 2.95V |
| 75%  | 3.2V ⚠️ (likely hand-estimation error — inconsistent with Sweep 1 and Fanatec-software-confirmed data below) |
| 100% | 4.15V |

**Conclusion:** Raw sensor output is approximately **linear** across full travel. The apparent slope irregularity at the 75% mark in Sweep 2 is attributed to imprecise manual positioning (no travel indicator available), not a real nonlinearity in the sensor.

### 2.3 Fanatec Driver Software — Confirmed Range (Ground Truth)

Cross-referenced against the Fanatec driver software's live voltage display, under **auto-calibration** (base's default calibration mode, triggered by first full pull after connection):

| Reported % | Voltage |
|---|---|
| 0%  | 1.299V |
| 1%  | 1.51V |
| 25% | 1.78V |
| 50% | 2.73V |
| 75% | 3.45V |
| 99% (never reached 100%) | 4.15V |

This data initially appeared to show a nonlinear response (disproportionate voltage jump in the first 1% of travel). **This was later determined to be a calibration artifact, not a real sensor or base behavior** — see Section 2.4.

### 2.4 Manual Calibration Test (Resolves the Nonlinearity)

A manual calibration was performed in the Fanatec driver software, explicitly setting 0% and 100% reference points. Result:

- **Manual calibration range: 1.4V (0%) to 4.15V (100%)**
- Response is **linear** across the full range once properly calibrated
- Setting persists even when switching the driver back to "Auto" calibration mode — **the base retains the manually-set calibration and does not silently revert or re-learn on its own**

**Root cause of earlier apparent nonlinearity:** The auto-calibration routine had picked a "0%" reference point slightly *above* the sensor's true resting voltage (likely to reject noise/vibration near rest), producing an artificial dead-zone-like appearance in the reported curve. This is a **calibration artifact, not a hardware or firmware deadzone.** The underlying sensor and base analog input are linear.

### 2.5 Verified Reference Values for Firmware Target

| Parameter | Value |
|---|---|
| Supply voltage | 5.23–5.24V |
| Rest voltage (calibration reference) | ~1.4V |
| Full-pull voltage (calibration reference) | ~4.15V |
| Usable signal swing | ~2.75V |
| Response linearity | Linear (confirmed both raw sensor sweep and post-manual-cal driver display) |
| Max reported travel | 98–99% (never reliably reached 100% even on hard pulls — not considered a functional issue) |

### 2.6 Fast-Transition Behavior (Oscilloscope-Confirmed)

An early DMM measurement showed an **O.L. (overload)** reading during a rapid brake pull, initially raising concern about a possible voltage transient or overshoot.

**Resolution:** Verified via Hantek 6022BE oscilloscope capture (wide vertical range, free-run, slow timebase spanning full pull). The oscilloscope trace showed a **smooth, monotonic voltage ramp with no discontinuities, spikes, or excursions outside the normal 1.4–4.15V range.**

**Conclusion: the O.L. reading was a DMM sampling-rate artifact** (handheld DMMs typically sample 2–4 times/second and can momentarily lose lock during fast slew rates), **not a real electrical event.** No design implication — confirmed clean signal behavior at full pull speed.

### 2.7 Native Noise Floor on Genuine Handbrake Signal Lines (Oscilloscope-Confirmed)

During DC-coupled monitoring of the genuine handbrake's supply (CH1) and sweep (CH2) lines at 100mV/div, both traces appeared visually noisy/fuzzy on-screen. This raised an initial question about how much tolerance the wheel base's analog input actually requires.

**Measurement method:** CH1 (supply line) monitored directly; a MATH channel was configured as **CH1 AC** (AC-coupled, DC offset removed) to isolate and measure the true ripple/noise component, independent of the signal's DC level or slope.

![Hantek 6022BE capture of the genuine handbrake signal lines: CH1 (supply) DC-coupled, CH2 (sweep) DC-coupled, MATH = CH1 AC (isolated ripple)](./handbrake-signal.png)

**Result:**

| Channel | Measurement | Value |
|---|---|---|
| CH1 (supply, DC-coupled) | Vpp | 8.59 mVpp |
| CH1 (supply, DC-coupled) | Vrms | 606 mVrms *(reflects DC offset, not noise)* |
| CH2 (sweep, DC-coupled) | Vpp | 287 mVpp *(reflects signal slope during capture window, not noise)* |
| **MATH (CH1 AC — true ripple)** | **Vpp** | **8.59 mVpp** |
| MATH (CH1 AC) | Vrms | 20.0 mVrms |

**Conclusion:** The visually "noisy" appearance of the DC-coupled traces at 100mV/div was largely an artifact of viewing a slowly-ramping signal at a fine vertical scale, not evidence of a genuinely dirty signal. Once AC-coupled to isolate ripple alone, **the true noise floor on the genuine handbrake's signal line is ~8.6 mVpp.**

The supply line (CH1, yellow) was visually flat and clean across the capture, confirming the wheel base's own supply rail is not a contributor to sensor noise — the ripple is inherent to the sensor/signal path itself, not the power source.

**Design implication:** This measured 8.6 mVpp figure is the genuine handbrake's real-world noise floor. The project's RC filter (Section 4.2: 10kΩ + 100nF / 2A104K, ~62.5kHz PWM) predicts about 16 mVpp at rest and 11 mVpp at full pull, roughly twice the genuine figure. Earlier text said this matched the genuine noise floor; that was an arithmetic error (corrected 2026-11-11). The filter is still inside the ≤20 mVpp target in Section 4.2, but it has not been checked against real hardware.

---

## 3. Sequential Shifter — RJ12 Pinout (Genuine Unit)

| Pin | Function | Signal Type |
|---|---|---|
| 1 | GND | Ground |
| 4 | Downshift | Switch-to-GND (no voltage sweep) |
| 5 | Upshift | Switch-to-GND (no voltage sweep) |
| 6 | +5V | Supply (shared with handbrake port spec, see Section 1) |

**Confirmed via DMM:** Both shift pins produce **no analog voltage** — they are simple momentary switches shorting to ground when actuated. There is no sweep, no intermediate value, and no timing-sensitive analog behavior on this port.

**Design implication:** The existing GPIO approach (Arduino drives pin LOW to activate, releases to INPUT/floating to deactivate, relying on the base's internal pull-up to return the line HIGH) is **confirmed correct** and requires no changes based on this verification pass.

---

## 3.5 Shifter Mode Select & H-Pattern Encoding (RJ12 Pin 3/4/5, Genuine Units)

This resolves the "conflicting information" item previously listed in Section 5 for RJ12 pin 3, and adds newly-verified data on how a genuine H-pattern shifter encodes gear position — neither of which was previously measured against real hardware.

### 3.5.1 Pin 3 — Mode Select (Verified)

Direct measurement against genuine hardware **confirms** the behavior described in the external reference [FendtXerion3800/Fanatec-Pinout wiki, "3. Shifters"](https://github.com/FendtXerion3800/Fanatec-Pinout/wiki/3.-Shifters):

| Pin 3 State | Mode |
|---|---|
| HIGH (pulled up by base, floating/unconnected) | Sequential |
| LOW (shorted to Pin 1 / GND) | H-Pattern |

This is a static mode line, not a per-gear signal — it does not vary with stick position.

### 3.5.2 Pins 4/5 — H-Pattern Analog Axis Encoding (Verified)

With Pin 3 held LOW (H-Pattern mode), RJ12 pins 4 and 5 stop behaving as momentary switches (their Sequential-mode role, see Section 3) and instead become two independent **continuous analog** signals — confirmed directly by DMM sweep across all 8 positions (R, 1–7), cross-referenced against the Fanatec driver software's live gear display (same cross-validation method as Section 2.3).

**Method:** genuine 7-speed + Reverse H-pattern shifter connected, base powered, stick moved to each settled gear position; DMM on Pin 4 and Pin 5 independently; driver software's displayed gear used to confirm the base was reading the intended position at each measurement.

**Pin 4 (X-axis / gate select) — measured voltage per gate:**

| Gate (physical, left→right) | Gear(s) | Voltage |
|---|---|---|
| Leftmost, past spring lockout | Reverse | ~2.58–2.65V |
| Left | 1, 2 | ~2.03–2.14V |
| Center | 3, 4 (Neutral: ~1.533V, close but distinct) | ~1.48–1.53V |
| Right | 5, 6 | ~0.88–0.90V |
| Rightmost, past spring lockout | 7 | ~0.37–0.38V |

**Pin 5 (Y-axis / up-down within gate) — measured voltage per state:**

| State | Gear(s) | Voltage |
|---|---|---|
| Up | Reverse, 1, 3, 5, 7 | ~3.27V |
| Center | Neutral | ~2.066V |
| Down | 2, 4, 6 | ~0.014V |

**Interpretation:** the genuine H-pattern shifter has 5 physical gates (R / 1-2 / 3-4 / 5-6 / 7 — a common 7-speed "H+1" layout), selected by a continuous X-axis position (Pin 4), with the two outer gates (Reverse, 7) requiring pushing past a spring-loaded lockout to reach a further voltage extreme. Within a gate, Y-axis (Pin 5) is effectively tri-state (up/center/down) because the stick is spring-detented to those three positions — the signal is still electrically analog, but mechanically it never rests anywhere else. Neutral is the unique combination of the center-gate X voltage (~1.533V, distinct from but close to the 3/4 gate's ~1.48V) with the centered Y voltage (~2.066V).

**Oscilloscope corroboration:** a DC-coupled scope capture across a shift sequence showed exactly this asymmetry — Pin 4 (CH1, yellow) traced a smooth, gradual ramp between gate levels (consistent with a real sliding X-axis potentiometer), while Pin 5 (CH2, blue; MATH trace is CH2 AC) showed crisp, square-edged transitions between just two extremes (consistent with a spring-detented Y-axis that snaps rather than slides). DMM is the source of truth for the voltage values above; the scope capture is qualitative confirmation of the underlying mechanism.

![Oscilloscope capture of the H-pattern shifter: CH1 (Pin 4, X-axis/gate select) shows a smooth analog ramp between gates; CH2 (Pin 5, Y-axis/up-down) shows crisp square transitions between the up/down detent positions](./h-pattern-capture.png)

**Caution — tightest margin:** Neutral's Pin 4 reading (~1.533V) is only ~45–56mV from the Gear 3/4 gate voltage (~1.477–1.488V) — tighter than the ~10–20mV spacing seen within a single gate's own gear pair. Neutral is still reliably distinguishable in practice because Pin 5 disambiguates it (2.066V vs. 3.27V/0.014V), but a decoder that looks at Pin 4 in isolation would not reliably separate Neutral from Gear 3/4.

**Not yet verified:** exact voltages will vary with manufacturing tolerance on other units (same caveat as the handbrake, Section throughout); current draw on pins 4/5 in H-Pattern mode has not been measured.

---

## 4. Design Implications & Firmware Requirements

### 4.1 Handbrake Output Stage (PWM + RC Filter)

**Priority order for the adapter's analog output design** (per project decision — repeatability over exact voltage matching):

1. **Repeatability** — identical PWM duty cycle must always produce identical output voltage, session to session and power-cycle to power-cycle. This is the top priority, since the base's calibration is sticky (see 2.4) and does not want to be re-learned every session.
2. **Monotonicity** — no dips, steps, or reversals across the full sweep range. Required for both auto-cal and manual-cal to behave sensibly.
3. **Reasonable linearity** — smooth feel across travel; does not need to be mathematically perfect.
4. **Approximate target range (1.4V–4.15V)** — desirable for a good out-of-box auto-calibration experience matching genuine hardware, but **not strict** — the base's calibration (auto or manual) can adapt to whatever consistent range the adapter actually produces. Manufacturing variance in real Fanatec units means these numbers are a target, not a spec.

**Explicitly not required:** Replicating the auto-cal dead-zone-like curve seen in Section 2.3. That behavior originates in the base's calibration logic, not the sensor — the adapter should output a clean linear signal and let the base's own calibration (auto or manual) handle the rest, exactly as it does with the genuine handbrake.

### 4.2 RC Filter Component Values (Derived, Not Assumed)

Rather than carrying forward unsourced values from earlier drafting, the filter was derived bottom-up from an explicit ripple target, then cross-checked against real measured hardware tolerance (Section 2.7).

**PWM frequency:** Configure Timer2 (8-bit, pin D3/OC2B) in Fast PWM mode, no prescaling — Timer1's pins (D9/D10) aren't available since D9 is the USB Host Shield's INT line, and D5/D6 (Timer0) share the millis() timer, so Timer2/D3 is the pin actually used in the implemented firmware:
```
f_PWM = F_CPU / 256 = 16,000,000 / 256 = 62,500 Hz
```
This is derived from the ATmega328P's clock and 8-bit resolution — not an arbitrary figure. The default `analogWrite()` PWM (~490Hz) is too low to filter cleanly with reasonable component values and was rejected for this reason.

**Filter component derivation:**
- Worst-case pre-filter PWM ripple (50% duty): ≈3.18V peak (fundamental of a 0–5V square wave; 6.4V pk-pk)
- Initial ripple target: ≤20mV pk-pk (≈44dB attenuation required)
- Required corner frequency: ≈2.2 decades below 62.5kHz → ≈300-400Hz range, with margin
- Resistor: **10kΩ** (on-hand part)
- Capacitor: **100nF** (on-hand part: 2A104K, EIA code confirmed as 10×10⁴ pF = 100,000pF = 100nF)
- Resulting corner frequency: **≈159Hz**
- Predicted output ripple at 62.5kHz: **≈8.1mV peak, i.e. ≈16mV pk-pk at 50% duty** (fundamental method). The sawtooth estimate ΔV = Vs·D(1−D)·T/RC gives **≈16mVpp at rest and ≈11mVpp at full pull** (corrected 2026-11-11; the earlier "8.1mV pk-pk" compared a peak value with a pk-pk one)
- Filter time constant: τ = RC = 1ms; settles to <1% in ~5ms — confirmed negligible against real handbrake pull speed (Section 2.6)

**Empirical validation (Section 2.7):** The genuine Fanatec handbrake's own signal line was measured via oscilloscope (AC-coupled) to have a native noise floor of **8.59 mVpp**. The derived filter's predicted ripple (11–16 mVpp, §4.2) is about twice this figure. An earlier version of this section claimed a close match; that claim came from comparing a peak value with a peak-to-peak one and is withdrawn. Whether the extra ripple matters to the base is not yet known; it is a bench question (`Remaining_Tasks.md` A5, A6).

**Superseded:** An earlier draft specified an additional 1kΩ "impedance matching" resistor in series after the filter, justified by an unverified claim about Fanatec's expected source impedance. That was removed pending an empirical loading test — see Section 4.2.1 below for the completed test and its result, which took the design in a different direction than either the original 1kΩ resistor or "no compensation needed."

**Still requires bench validation once built:** Measure actual output ripple with the Hantek 6022BE once the PWM+RC output stage is constructed, and confirm it lands in the predicted 11–16 mVpp range. The genuine unit's 8.59 mVpp is a reference only.

### 4.2.1 Handbrake Input Impedance — Loading Test (Verified 2026-07-31)

**Method:** a variable/fixed resistor in series from a 5V test source into RJ12 pin 5 (AOUT), with the test source's ground tied to RJ12 pin 1, forms a voltage divider between the test resistor and the Fanatec base's own input impedance. Comparing the divider's loaded vs. unloaded voltage (corrected for the DMM's own ~10MΩ input impedance, which is not negligible once test resistors approach the MΩ range) solves for the base's input impedance.

**False leads encountered and resolved, in order:**
1. **Wrong pin.** Initial trials were inadvertently probing RJ12 **pin 2** instead of **pin 5** — pin 2 is not the AOUT signal (Section 2: only pins 1, 5, 6 are active on the genuine unit), so those readings reflected an unconnected/floating pin, not the handbrake input. Produced wildly inconsistent, non-Ohmic results (computed "impedance" scaled with test resistor value rather than converging on a single number) — the signature of not measuring a real fixed load at all.
2. **Test source voltage exceeded the pin's normal operating ceiling.** With the source at ~4.6V open-circuit (above the verified ~4.15V full-pull maximum, Section 2.5), voltage sag stayed roughly constant (~0.9–1.3V) across resistor values spanning 8kΩ to 1MΩ — inconsistent with simple resistive loading, consistent with driving current into a clamp/protection element outside the pin's designed input range. Retesting at ~3.1V (safely inside the verified 1.4–4.15V range) resolved this.
3. **Breadboard prototype sharing the test's 5V rail.** The Nano/breadboard circuit still connected to the same supply used for the test introduced its own variable loading, causing the "open circuit" reference voltage to drift between sessions in a way unrelated to the test resistor. Resolved by isolating the test circuit onto its own supply with nothing else connected to it.

**Final clean measurement** (isolated 3.145V source, correct pin, DMM-loading-corrected):

| Test resistor | Corrected Zin |
|---|---|
| 8kΩ | ~52.4kΩ |
| 100kΩ | ~54.9kΩ |
| 1MΩ | ~54.6kΩ |

All three converge within ~5% of each other — **Fanatec handbrake AOUT input impedance ≈ 54kΩ** (range ~52–55kΩ across trials).

**Design implication:** this is *not* a high-impedance input. It's only ~5x the adapter's own 10kΩ RC filter resistor, meaning the filter and the Fanatec input form a real voltage divider:

```
Attenuation = Zin/(R_filter + Zin) = 54k/(10k+54k) ≈ 84.4% delivered
```

An uncompensated design would deliver roughly 15–16% less voltage than intended once actually connected to the base — enough to meaningfully undershoot the 1.4–4.15V target. **Resolved by firmware compensation rather than a hardware buffer**: `HB_DUTY_MIN`/`HB_DUTY_MAX` in `src/firmware/FanaConnect_Firmware` now target the filter's *unloaded* output (~1.66V / ~4.92V, duty ≈85/251) so that after the ~84.4% attenuation, the delivered voltage lands back at the verified ~1.4V/~4.15V targets. This is a linear rescale of the same range and does not affect monotonicity or linearity.

**Caveat this introduces:** duty 251/255 leaves very little headroom below the PWM's 255 ceiling. The compensated design needs the Nano's actual 5V rail to be at least ~4.92V to reach the full 4.15V target — if the rail sags below that (cable/regulator variance), the top end will fall a little short rather than clip cleanly. Consistent with the project's existing priority order (repeatability/monotonicity over hitting exact voltages, Section 4.1) this isn't considered blocking, but the actual Nano 5V rail voltage should be bench-verified once assembled.

**Future option — hardware buffer instead of compensation:** a unity-gain op-amp buffer between the RC filter and RJ12 pin 5 would eliminate the loading problem entirely regardless of the exact impedance, removing the headroom caveat above. A TL082 was evaluated and rejected for this — as a split-rail-oriented BiFET part with no documented single-supply minimum, it's not confirmed suitable for a bare 5V single rail. **MCP6002** is recommended instead: genuinely rail-to-rail input/output, explicitly spec'd for single-supply operation from 1.8–6V, cheap, DIP-8, easily sourced. Not yet acquired or implemented as of this writing.

### 4.3 Shifter Output Stage

No changes required. Confirmed design:
- Drive target pin (A3 for Upshift → RJ12 Pin 5, A5 for Downshift → RJ12 Pin 4) LOW via `OUTPUT` mode for a 50–75ms pulse
- Release pin to `INPUT` (floating) to allow the base's internal pull-up to return the line HIGH
- No analog components needed on this signal path

### 4.4 Power Architecture Note

RJ12 Pin 6 (+5V) measured consistently at **5.23–5.24V** across both handbrake and shifter ports. This confirms the wheel base is a viable 5V supply source for a future integrated build (Nano + shield powered directly from the base rather than USB), pending confirmation of available current budget per port (not yet measured — recommend a current-draw test before relying on this for the final enclosure build).

### 4.5 H-Pattern Shifter Output Stage (Future — Not Yet Implemented)

This is a **design implication for a future firmware revision**, not something the current adapter builds or drives. It's recorded here so the eventual implementation starts from verified numbers instead of another round of placeholder guesses.

To emulate a genuine H-pattern shifter (Section 3.5) from a USB H-pattern input device, the adapter would need to depart from the current switch/pulse model entirely:

1. **Pin 3 (mode select):** drive LOW (short-equivalent to GND) to select H-Pattern mode, instead of the current design's floating/HIGH (Sequential). This must be switched dynamically if the adapter is expected to support both a sequential and an H-pattern USB shifter depending on what's plugged in — it cannot be a fixed strap.
2. **Pins 4 and 5 become analog outputs, not switches.** This means **two independent PWM+RC output stages**, structurally identical to the handbrake's (Section 4.2) — Timer-driven PWM through an RC low-pass — rather than the simple drive-LOW/release-to-INPUT pattern used for sequential up/down. The existing shifter GPIO code (Section 4.3, `A3`/`A5`) does not carry over to H-Pattern mode.
3. **Target voltages come directly from Section 3.5's tables** — 5 gate levels on the X output (Pin 4) and 3 levels on the Y output (Pin 5), reproducing the Reverse / 1-2 / 3-4 / 5-6 / 7 gate structure and the up/center/down Y positions.
4. **Given the Neutral/Gear-3-4 margin caution in Section 3.5**, firmware decoding the *incoming* USB H-pattern signal (if the USB device itself is analog) — or choosing exact output levels when *generating* the RJ12-side signal — should keep Neutral's X output comfortably separated from the 3/4 gate's, not just at the measured ~50mV gap; there's no hardware reason the adapter's own output needs to reproduce the genuine unit's tight margin.
5. **Repeatability and monotonicity-per-gate** matter here the same way they do for the handbrake (Section 4.1) — the base does not calibrate the shifter port the way it calibrates the handbrake, but consistent PWM→voltage mapping session-to-session is still required for reliable gear detection.
6. **Not yet measured:** current draw on pins 4/5 while driving analog levels in H-Pattern mode.

No firmware or circuit work has been done against this section yet — it documents the target, not an implementation.

---

## 5. Outstanding / Not Yet Verified

- **Current budget per RJ12 port** — voltage confirmed, available current not yet measured. Needed before finalizing whether the base can power the full adapter (Nano + USB Host Shield + peripherals) directly.
- **Behavior at the 98–99% travel ceiling** — not fully explained; considered benign (likely human grip-strength variance during calibration pull) but not deeply investigated. Not considered blocking.
- ~~**RJ12 pin 3 (shifter mode select)**~~ — **RESOLVED**, see Section 3.5.1. Confirmed via direct measurement: HIGH/floating = Sequential, LOW (shorted to Pin 1/GND) = H-Pattern, matching the external reference.
- **H-Pattern current draw** (pins 4/5) — not yet measured, see Section 4.5.
- ~~**Handbrake analog input impedance at RJ12 pin 5**~~ — **RESOLVED**, see Section 4.2.1. Measured ≈54kΩ; addressed via firmware duty compensation rather than a hardware buffer. An MCP6002-based buffer remains a documented future option (Section 4.2.1) but is not sourced or implemented.

---

## 6. Action Items for Implementation

1. **Update `Fanatec_USB_Adapter_Scope.md`** in the FanaConnect repo — replace fabricated handbrake voltage/pinout claims with the verified data in Section 2 of this document. Clearly mark previously-fabricated figures as corrected.
2. **Firmware:** Implement PWM+RC handbrake output targeting ~1.4V rest / ~4.15V full pull **delivered** voltage, prioritizing repeatability and monotonicity over exact voltage matching (see Section 4.1). Implemented via compensated duty targets (`HB_DUTY_MIN`=85, `HB_DUTY_MAX`=251) that account for the measured ~54kΩ input loading — see Section 4.2.1.
3. **Firmware:** No changes needed to shifter GPIO logic for **Sequential** mode — already correct per Section 3.
4. **Circuit:** Implement RC filter using 10kΩ + 100nF (2A104K) per Section 4.2, paired with Timer1-based 62.5kHz PWM (Fast PWM 8-bit, no prescale) rather than default `analogWrite()`. These values are derived and empirically cross-validated against genuine hardware — see Section 2.7.
5. **Circuit:** No impedance-matching resistor is added on the handbrake output — the loading test (Section 4.2.1) found ~54kΩ, and rather than fix this in hardware, it's compensated in firmware (Action Item 2). Revisit with an MCP6002 unity-gain buffer if the duty-251 headroom margin (Section 4.2.1) proves insufficient on real hardware.
6. **Testing:** Once adapter output circuit is built, measure actual output ripple with the Hantek 6022BE (AC-coupled, same method as Section 2.7) and confirm it lands in the predicted 11–16 mVpp range (genuine-hardware reference: 8.59 mVpp). Also validate calibration behavior (auto and manual) in the Fanatec driver software — not just DMM, per lessons learned in Section 2.6. **Additionally verify the compensated handbrake output actually delivers ~1.4V/~4.15V once connected to a real base** (not just into an open probe), since that's the whole point of the compensation.
7. **Future firmware (H-Pattern support):** if/when a USB H-pattern shifter is added to the project's scope, implement the two-axis analog output design in Section 4.5 using the verified voltage tables in Section 3.5 — this is a materially different design from the current sequential-only GPIO logic, not an extension of it.
8. **Testing (H-Pattern):** once implemented, cross-validate against the Fanatec driver's live gear display the same way this measurement session did (Section 3.5.2), not just DMM readings in isolation.
9. **Circuit (future, optional):** if duty-251 headroom proves too tight on real hardware, source an **MCP6002** and add a unity-gain buffer between the RC filter and RJ12 pin 5, then revert `HB_DUTY_MIN`/`HB_DUTY_MAX` to the uncompensated 71/212 values (Section 4.2.1).

---

**Document prepared from direct hardware measurement session.** All values should be treated as authoritative for this specific genuine handbrake/shifter/base combination; expect minor variance on other units due to manufacturing tolerance.
