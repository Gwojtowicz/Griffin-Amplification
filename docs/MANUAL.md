# Griffin Amplification: the full manual

Everything about how each part works, from the signal chain to the Tube Lab's circuit math. For a quick
tour with pictures, see the [README](../README.md).

A guitar amp app and VST3 plug-in built with [iPlug2](https://iplug2.github.io). Alongside neural amp
captures (`.nam` files), it has a pedal rack, A/B amp
slots, a tuner, an FX loop, a cab IR loader, and two physics-based blocks: the **Tube Lab**, a
simulated tube preamp and power amp, and **CAB LAB**, a speaker cab with mics and a room. The Tube
Lab's options go from the parts of real amps (cathode follower, cathode bias, feedback from the
speaker, Resonance) to exaggerated "Real Feel" effects, and it uses almost no CPU while it's switched
off. It has a debug page with an oscilloscope on its circuit, a live schematic, a plain-English readout
of what each setting does, and a CSV log.

The **AMP** block is drawn as the amp it runs: a rendered head (the capture head, or the Tube Lab preset its
circuit is closest to) standing on CAB LAB's cab. Its popup is that head's front (1.90.0): the tubes behind
the cage across the top, and every AMP control on the gold panel (engine, placement, the eight knobs and their
switches, the capture and PACK rows).

The two **LABS** have their own section in the AMP NEST, apart from the pedals:
- **TUBE LAB** has a **chassis** page (its CHASSIS tab): the whole amp in 3D, turned with the mouse. Its six preamp
  tubes, four power tubes, transformers, turret-board parts and front panel can all be clicked and set,
  and each leads to its tab, the debug scope or the SPEAKER LAB. Two of the preamp tubes are sockets
  you fill: another gain stage, a cathode follower or a boost, on a 12AX7, 12AT7, 12AU7 or 5751.
  **4 Tubes** makes the power amp a quad. It also has a bench (a Variac, a power-tube bias pot, tube
  age), power tubes that red-plate and fail, and **AMP Capture**, which runs the AMP block's capture
  as the Tube Lab's preamp so all of its power amp and physics work on any capture.
  Its **Chassis** dropdown switches to the **MODULAR** chassis (1.72.0): two bays of plug-in preamp
  **modules**, each a whole amp's preamp simulated stage by stage from its schematic, swapped in like
  memory sticks.

![The Tube Lab's chassis in 3D](images/tube-lab-chassis.png)

![The MODULAR chassis: two bays of preamp modules](images/tube-lab-modular-chassis.png)
- **CAB LAB** has the **SPEAKER LAB**: 4x12, 2x12, 1x12 or 4x10 cabs, one or two at once, and up to
  four mics placed in X, Y and Z, each hearing every cone with its real delay and angle.

The pedals open from a drawer you drag them out of. The **OUTPUT** page has the limiter's Ceiling and
Release, and stereo Width / Widen.

For dynamics there's a **GATE** that stays solid after a high-gain amp (it can listen to your clean
guitar wherever it sits) and a **PRO COMP** studio compressor (Clean, Opto or FET).

Footswitches and pedals on a MIDI controller can drive any knob or switch: click **MIDI** in the
top bar and map them Ableton-style (see [MIDI control](#midi-control)).

For bigger rigs, **Settings > DSP** has **EXTENDED DSP**: a 6 x 20 grid, and parallel blocks processed on
several CPU cores at once. It also puts the **FX loop** on spare channels of your audio interface in the
standalone app, so your own pedals or rack can sit in the middle of the chain (see
[Settings > DSP](#settings--dsp-extended-dsp-cpu-cores-and-the-fx-loop-1810)).

The version number appears in the main window's bottom-right corner, and on Settings > About. [CHANGELOG.md](../CHANGELOG.md)
describes every version, with measurements.

- [Signal chain](#signal-chain)
- [The Tube Lab: how the math works](#the-tube-lab-how-the-math-works)
  - [Why simulate the circuit](#why-simulate-the-circuit)
  - [Stage 1: one 12AX7 gain stage](#stage-1-one-12ax7-gain-stage)
  - [Stage 2: the cascaded stage](#stage-2-the-cascaded-stage)
  - [The power amp](#the-power-amp)
  - [Speaker load](#speaker-load)
  - [Real Feel switches](#real-feel-switches)
  - [60 Hz: supply ripple, grind and hum](#60-hz-supply-ripple-grind-and-hum-1390-grind-1400)
  - [Circuit+ (1.45.0)](#circuit-1450): cathode follower, cathode bias, speaker feedback, Resonance, 8x
  - [The bench: Variac, bias pot, tube age](#the-bench-variac-bias-pot-tube-age-1580)
  - [Power tubes that fail](#power-tubes-that-fail-1620)
  - [AMP Capture: a capture as the preamp](#amp-capture-a-capture-as-the-preamp-1640)
  - [Presets](#presets-1630)
  - [Oversampling](#oversampling) (and the solver's cost, sleep when off)
  - [Levels](#levels)
  - [The Classic engine](#the-classic-engine)
  - [Debug page: seeing what the circuit does](#debug-page-seeing-what-the-circuit-does)
  - [The panel: tabs and rack (1.73.0)](#the-panel-tabs-and-rack-1730)
  - [The chassis: the amp in 3D, sockets and a quad](#the-chassis-the-amp-in-3d-sockets-and-a-quad-1620-3d-1680)
  - [The MODULAR chassis: preamp modules (1.72.0)](#the-modular-chassis-preamp-modules-1720)
- [EQ and live spectrum](#eq-and-live-spectrum-1460)
- [Themes](#themes-1480)
- [Audio buffer and your interface](#audio-buffer-and-your-interface-1510)
- [Settings > DSP: EXTENDED DSP, CPU cores and the FX loop](#settings--dsp-extended-dsp-cpu-cores-and-the-fx-loop-1810)
- [LOW GPU and live cables](#low-gpu-and-live-cables-1790-1800)
- [CAB LAB](#cab-lab)
  - [SPEAKER LAB: cabs and mics in 3D](#speaker-lab-cabs-and-mics-in-3d-1590)
  - [Dual cabs](#dual-cabs-1610)
- [GATE and PRO COMP](#gate-and-pro-comp-1520)
- [TRACK GATE, delays and spring reverb](#track-gate-delays-and-spring-reverb-1660)
- [PITCH RACK](#pitch-rack-1760)
- [BEND, PITCH SHIFT, DUAL DELAY and AMBIENT DLY](#bend-pitch-shift-dual-delay-and-ambient-dly-1840)
- [More copies: WAH, PRO EQ and the delays](#more-copies-wah-pro-eq-and-the-delays-1820)
- [Second copies of fifteen more pedals](#second-copies-of-fifteen-more-pedals-1930)
- [Three of nearly every pedal](#three-of-nearly-every-pedal-1960)
- [LOOPER](#looper-1940)
- [FUZZ, VIBE, ROTARY and FREEZE](#fuzz-vibe-rotary-and-freeze-1950)
- [CIRCUIT DRIVE](#circuit-drive-1950)
- [TUBE LAB 2: dual amps](#tube-lab-2-dual-amps-1670)
- [OUTPUT page: limiter and stereo width](#output-page-limiter-and-stereo-width-1580)
- [LABS and the PEDALS drawer](#labs-and-the-pedals-drawer-1600)
- [Other blocks](#other-blocks)
- [Building](#building)
- [A/B slots and the cab IR](#ab-slots-and-the-cab-ir)
- [MIDI control](#midi-control)
- [Saved-state format](#saved-state-format)
- [Credits](#credits)

## Signal chain

The chain is a grid ([`ChainGrid.h`](../NeuralAmpModeler/ChainGrid.h)), 4 rows by 14 columns (6 by 20
with [EXTENDED DSP](#settings--dsp-extended-dsp-cpu-cores-and-the-fx-loop-1810)), between IN and OUT. AMP (an amp capture with A/B slots, then the noise gate and tone stack), CAB
(the IR loader), the FX loop's Send and Return, and the pedals are all blocks on it.

```
 IN --> COMP --> OD --> AMP --+--> CAB -------+--> REVERB --> OUT
                              |               |
                              +--> CAB LAB ---+        (same column = parallel)
```

- **Column = order.** Signal flows left to right, and cables only run from one column to a later
  one, so the columns are the processing order. Dropping a block into an empty column splices it in
  series into the cable that crosses that column.
- **Same column = parallel.** Dropping a block into a column that already has blocks puts it in
  parallel with the nearest one: it gets the same input and feeds the same blocks. A block (or OUT)
  with several cables coming in gets their **average**, so two identical paths come out at the
  level of one.
- **Cables:** drag from a block's port (the dot on either side) to another block, or to IN / OUT, to
  add a cable or remove one that's already there. Click a cable to remove it. Cables are routed at
  right angles through the gaps between cells. Bright cables carry signal from IN to OUT; dim ones
  are dead ends, such as the FX Loop Send, which is a tap. A live cable also shows its level as you
  play (see [live cables](#low-gpu-and-live-cables-1790-1800)).
- **Latency:** each path's latency is tracked, and where paths merge the faster ones are delayed
  (from a short history buffer per block) to line up with the slowest, so parallel paths never
  comb-filter. The DAW is told the latency of the longest path into OUT.
- **Mono and stereo:** the amp model and capture pedals are mono, so they get a mono mix. Other
  blocks run in stereo once AMP or a stereo block is upstream of them, and in mono before that.
- The tuner always reads the raw input, and the noise gate's detector reads IN.

Presets from before 1.17 are laid out automatically on load: their old Slot order goes on the top
row, with the FX Loop Send just below it as a tap. They sound identical.

## The Tube Lab: how the math works

Source files: [`TubeStage.h`](../NeuralAmpModeler/TubeStage.h) (the block: oversampling, knobs, both
engines), [`TubeCircuit.h`](../NeuralAmpModeler/TubeCircuit.h) (the 12AX7 stage), and
[`PowerAmp.h`](../NeuralAmpModeler/PowerAmp.h) (the push-pull power amp and speaker load).

### Why simulate the circuit

The simple way to model a tube is a static curve, output = f(input), with effects such as "sag" or
"bloom" added on top as envelope followers. That approach produces the tube's distortion, but the
added effects behave like a compressor. In a real amp the feel comes from the parts interacting:
- a coupling cap charges when the grid conducts,
- the cathode cap sets which frequencies get full gain,
- the supply droops when the tubes draw more current.

The default **Circuit** engine therefore does not script any of these behaviors. It describes the
actual schematic and solves it for the node voltages at every sample, and the behaviors come out of
that solution. The knobs set component values (resistors and caps).

### Stage 1: one 12AX7 gain stage

```
 Vin --Cin--+--Rstop(68k)--G            B+ --Ra-- P --Cc(22n)--+-- out
            |              | \                    |            |
          Rgl(1M)        Cgk  Cgp                 |          Rl(1M)  (next stage's grid leak)
            |              |    \                 |            |
           gnd             K-----+--- 12AX7 ------+           gnd
                           |
                        Rk || Ck   (cathode bias + bypass cap)
                           |
                          gnd
```

**The tube model.** The stage uses the Dempwolf & Zoelzer 12AX7 model (*"A Physically-motivated
Triode Model for Circuit Simulations"*, DAFx 2011). It was fitted to measured tubes, and it includes
**grid current**:

```math
I_k = G\left(\frac{\ln\left(1 + e^{C\,(V_{pk}/\mu + V_{gk})}\right)}{C}\right)^{\gamma}
\qquad
I_g = G_g\left(\frac{\ln\left(1 + e^{C_g V_{gk}}\right)}{C_g}\right)^{\xi} + I_{g0}
\qquad
I_p = I_k - I_g
```

with G = 2.242e-3, C = 3.40, μ = 103.2, γ = 1.26, G<sub>g</sub> = 6.177e-4, C<sub>g</sub> = 9.901,
ξ = 1.314, I<sub>g0</sub> = 8.025e-8.

The `ln(1 + e^x)` term (softplus) is a smooth version of `max(0, x)`. Where it is positive, the
current follows a 3/2-type power law. Where it is negative, the tube cuts off smoothly with no hard
corner, which matters because Newton's method needs smooth derivatives. Grid current is near zero
while the grid is negative. Once the grid goes above the cathode it rises steeply, so the grid acts
like a diode. That diode clamps the input signal and charges the input cap.

**Lookup tables.** The cathode current depends only on one combined voltage,
`u = Vpk/μ + Vgk`. The grid current depends only on `Vgk`. Both are therefore functions of a single
variable, and each is tabulated once at startup (16,384 points over u in [-8, 8] V and V<sub>gk</sub>
in [-3, 6] V). Each table stores the value and its derivative, and lookups interpolate linearly. Per
sample, no `exp`/`log`/`pow` call is made. Values outside the tables use the exact formula.

**Capacitors: trapezoidal companion models.** For one sample step T, each capacitor C is replaced
by a resistor in parallel with a current source:

```math
i_n = g\,v_n - i_{eq},\qquad g = \frac{2C}{T},\qquad i_{eq} \leftarrow g\,v_n + i_n
```

This is the trapezoidal rule (the same as the bilinear transform). It is stable at any step size, so
it doesn't blow up on a stiff circuit. After this replacement, each sample is a purely
**resistive** circuit with known current sources, plus the tube.

**Modified nodal analysis + Newton-Raphson.** The circuit has five unknown node voltages: A (after
Cin), G (grid), K (cathode), P (plate) and O (output). Kirchhoff's current law says the currents
leaving each node add up to zero:

```math
F(\mathbf{v}) = G_{lin}\,\mathbf{v} - \mathbf{s} + \mathbf{i}_{tube}(\mathbf{v}) = 0
```

- G<sub>lin</sub> is the conductance matrix of the resistors and cap companions. It is built once,
  when a knob changes.
- **s** holds the sources: the input voltage, the cap histories, and B+ through R<sub>a</sub>.
- **i**<sub>tube</sub> is the triode: I<sub>g</sub> leaves G, I<sub>p</sub> leaves P, and I<sub>k</sub>
  arrives at K.

Each sample, Newton's method solves `J Δv = -F` with a 5x5 Gaussian elimination. The Jacobian J is
G<sub>lin</sub> plus the tube's partial derivatives (∂I<sub>k</sub>/∂V<sub>gk</sub>,
∂I<sub>k</sub>/∂V<sub>pk</sub>, ∂I<sub>g</sub>/∂V<sub>gk</sub>), which come straight from the
tables. The solver details:
- It starts from the previous sample's voltages. At 176-192 kHz consecutive samples are close, so it
  needs only a few iterations, with a maximum of 8.
- Each node's step is limited to 100 V per iteration, only as a sanity limit. (Until 1.32.3 the
  input, grid and cathode were held to 2 V per iteration. A cascaded stage 2's input follows stage
  1's plate, which can move tens of volts in one sample, and 8 iterations of 2 V couldn't catch up.
  The solve stopped short, by up to -20 dB re the peak on Modern High Gain. The Dempwolf model grows
  only polynomially past its knees, so plain Newton steps are safe there.)
- It stops when no node moves by more than 10 µV.

**Bias.** The **Bias** knob sets the resting grid-to-cathode voltage. The code then finds the
cathode resistor that produces it, as an amp designer would. It bisects on the plate current until
the load line `Vp = B+ - Ra·Ip` and the tube agree at that V<sub>gk</sub>, then sets
`Rk = -Vbias / Ik`. At the default -1.5 V with a 100k plate, this gives the textbook operating point:
R<sub>k</sub> ≈ 2.3k, plate ≈ 187 V, 0.65 mA, and a gain of about 60.

On reset, the DC operating point is solved with the caps open (40 Newton iterations), and each cap
is pre-charged to its resting voltage. The stage therefore starts silent, with no turn-on thump.

**What each part does, and which knob sets it:**

| Part | Knob | What it does |
|---|---|---|
| Input coupling cap C<sub>in</sub> | **Bloom** (2.2-220 nF, log) | When the grid conducts, I<sub>g</sub> charges C<sub>in</sub>, which pushes the grid colder. The cap then bleeds back through the 1M grid leak. This is **blocking**: the choke after a hard pick and the "bloom" as the note recovers. A bigger cap blocks for longer. |
| Grid stopper 68k + C<sub>gk</sub> 1.6 pF, C<sub>gp</sub> 1.7 pF | (fixed) | C<sub>gp</sub> is multiplied by the stage gain (**Miller effect**), which creates a treble roll-off. The stopper limits grid current, which softens the clamp. |
| Cathode R<sub>k</sub> | **Bias** | The operating point, and therefore headroom and how symmetrically the stage clips. |
| Cathode bypass C<sub>k</sub> | **Cap** (None, 0.68-25 µF) | Above the corner frequency `1/(2π Rk Ck)`, the cathode is grounded for AC and the stage has full gain. Below it, R<sub>k</sub> applies local negative feedback, so the bass gets less gain. A small cap gives a tight, bright stage. With no cap the stage is about 8 dB quieter and cleaner. |
| Plate load R<sub>a</sub> | **Plate** (47-220k) | Gain and headroom (the slope of the load line). |
| Plate cap (across R<sub>a</sub>) | **Plate Cap** (None, 47 pF-1 nF) | Rolls off fizz. With R<sub>a</sub> ‖ r<sub>p</sub> ‖ load ≈ 38k, 470 pF gives a corner near 9 kHz. |
| Supply resistance + reservoir | **Sag**, **Supply**, **Recovery** | B+ is a node fed through R<sub>s</sub>. Its time constant is tenths of a second, about 10,000 samples, so it is updated explicitly after each solve: `V_rail += k·(V_supply - Rs·I - V_rail)`. A single preamp stage barely sags, as in a real amp. Real sag comes from the power amp. |
| Output coupling cap 22 nF into 1M | (fixed) | Blocks the DC from the plate. Asymmetric clipping shifts the average voltage, and this cap is what lets that shift move the next stage's bias. |

**Grid current** is the most important part of the model. Most tube models leave it out, and
without it there is no clamping, no blocking, and no dynamic bias shift.

### Stage 2: the cascaded stage

With **Stage 2** on, stage 1's plate swing goes through the **Gain 2** pot into a second, identical
circuit. The pot uses an audio taper, gain = position², which approximates a log pot. The two stages
interact in two ways:

- **Interstage blocking.** Stage 2's input cap (**Couple**) is driven from stage 1's real output
  resistance, R<sub>a</sub> ‖ r<sub>p</sub> ≈ 38k. In the code, C<sub>in</sub> becomes one conductance
  in series with that source resistance: `g = 1 / (Rsource + 1/g_Cin)`. When stage 2's grid conducts,
  the cap therefore charges at the real circuit's rate. This is where high-gain preamp choke comes
  from. Measured at the default 22 nF: a soft note after a hard hit dips about 10 dB for 20 ms. At
  220 nF it chokes by about 30 dB and recovers over about 0.5 s.
- **Shared supply.** Both stages draw from the same B+ node. Stage 2 reads stage 1's rail voltage
  each sample and reports its own current draw back, so with Sag on, playing harder through stage 2
  also sags stage 1.

Stage 2 defaults to a slightly colder bias (-2.0 V), a small 0.68 µF cathode cap and a 470 pF plate
cap. These are the classic tight, fizz-tamed second stage of high-gain designs.

### The power amp

```
 in --Master--> phase inverter (long-tail pair) --+--> grid 1 (+) --> pentode 1 --+
                     ^                            +--> grid 2 (-) --> pentode 2 --+--> output transformer --> out
                     |                                                            |
                     +------ negative feedback (Feedback; Presence = less of it up top) ---+
 B+  <-- rectifier + supply R + 40 uF reservoir (Sag)    -- drawn on by both plates
 Vg2 <-- screen resistor + 40 uF                         -- drawn on by both screens
```

**Pentode model (Koren).**

```math
I_p = \frac{2}{K_{g1}}\,E_1^{E_x}\,\arctan\!\left(\frac{V_p}{K_{vb}}\right),
\qquad
E_1 = \frac{V_{g2}}{K_p}\,\ln\!\left(1 + e^{K_p\left(\frac{1}{\mu} + \frac{V_{g1}}{V_{g2}}\right)}\right)
```

This factors into three parts: `(V_g2/K_p)^Ex`, a function of the single variable
`x = 1/μ + V_g1/V_g2`, and `arctan(V_p/K_vb)`, the plate "knee" below which current collapses. The
two 1-D functions are tabulated with their slopes, and the V<sub>g2</sub> factor is computed once
per sample. The EL34 and 6L6 use Koren's published constants. The bias is found by bisection so that
each tube idles at 35 mA (EL34) or 40 mA (6L6). This is a fixed, cold-ish class AB bias, so on big
swings one tube cuts off: crossover.

**Push-pull through the transformer.** Each plate sees a quarter of the 3.4k plate-to-plate load
(R<sub>L</sub> = 850 Ω), with opposite signs:

```math
V_{p1} = B^+ - R_L D,\qquad V_{p2} = B^+ + R_L D,\qquad D = I_{p1} - I_{p2}
```

The difference current D is what drives the speaker. The only unknown per sample is D, so Newton
solves the scalar equation `f(D) = D - (Ip1(D) - Ip2(D)) = 0`, warm-started. Since 1.33.0 it's a
safeguarded Newton: each grid's equation is solved exactly for the current D (it falls monotonically
in the grid voltage and is concave, so Newton converges from anywhere, and below -2 V it's linear and
solved directly). That leaves f rising monotonically in D, so once f has been seen on both sides of
zero, the root is bracketed and any step that reaches the bracket's far end bisects it instead. It
takes up to 16 iterations; most samples need 2-4. The old solver, a plain Newton with a fixed ±50 mA
step limit, could bounce between two points forever when one tube was cut off and the other's grid
was conducting. Classic Crunch's output was off by up to -17 dB re its peak.

The second tube is scaled by 0.96. Real pairs are never perfectly matched, and a perfect pair cancels
the even harmonics completely (measured at -134 dB). The 4% mismatch keeps a little even-harmonic
warmth.

**Phase inverter.** The long-tail pair is modeled as `PI = 70 V · tanh(u / 70 V)`. It feeds +PI to
one grid and -PI to the other, and soft-clips when pushed. **Master** sets
`u = (2 + 78·master²) · (input - feedback)`, a quadratic taper like a real pot.

**Negative feedback is implicit.** Feedback is part of the Newton equation for *this* sample:
`u = drive · (in - β·y(D))`, where the output y depends on the D being solved for. Its derivative
enters the Jacobian (`dU/dD`). A one-sample-delayed feedback loop would ring or go unstable at high
feedback. The implicit version can't. **Feedback** sets β from 0 to 2 (a loop gain of up to about
10 dB). The output is multiplied by `(1 + β)` to make up the closed-loop gain loss, so Feedback
changes feel and tone rather than volume. **Presence** subtracts a 1.5 kHz high-pass of the output
from the fed-back signal, so there is less feedback, and more gain and bite, in the treble.

**Sag.** Class AB tubes draw more average current the harder they're driven, so the supplies are
modeled as RC nodes updated each sample:

```math
V_B \mathrel{+}= k_s\,(V_{supply} - R_s\,(I_{plates} + I_{screens}) - V_B),
\qquad
V_{g2} \mathrel{+}= k_{g2}\,(V_B - R_{g2}\,I_{screens} - V_{g2})
```

**Sag** sets R<sub>s</sub> from 20 Ω (solid-state rectifier) to 600 Ω (tube rectifier and soft
transformer), and the screen resistor from 500 Ω to 2.2k. The screen current is taken as 12% of the
plate current. V<sub>g2</sub> feeds back into the pentode equation, so a sagging screen lowers the
gain. That is the compression and bloom on big chords. Measured: B+ falls from 450 to 390 V and the
screens from 432 to 350 V, about 3 dB of compression.

**Power-tube blocking.** A grid driven above 0 V conducts. Grid current is modeled as a tanh soft
limit near +4 V. The conducting grid charges its coupling cap in about 1 ms, which shifts that tube's
bias colder, and the charge bleeds off over about 20 ms. After loud playing, a soft note dips about
4 dB and blooms back.

**Output transformer.** A 40 Hz high-pass (primary inductance) and a 12 kHz low-pass (leakage
inductance).

### Speaker load

With **Spkr Load** on, the plates drive an 8 Ω 12" speaker's electrical equivalent circuit, scaled
through the transformer (×850/8), instead of a resistor:

```
 Re (6.4 Ω) -- [ Le 0.6 mH || R2 25 Ω ] -- [ Lm || Cm || Rm 39 Ω ]
  voice coil    coil inductance + eddy loss   cone resonance, fs = 95 Hz, Qms = 3.5
```

The parallel RLC follows from `ω0 = 1/√(LC)` and `Q = R·√(C/L)`. The impedance peaks at about 45 Ω
at 95 Hz and rises at the top end. Pentodes have a high output impedance, so they act like current
sources, and the voltage across the speaker follows its impedance curve. Measured with no feedback:
+14 dB at 95 Hz and +7.6 dB by 6 kHz. This is the low-feedback "thump and bite".

The network is linear in D. Every L and C is replaced by a trapezoidal companion, so the plate swing
becomes `u = z_eq·D + u0`, which is the same form as the resistor case (`u = R_L·D`). It folds into
the same scalar Newton solve at no extra cost. The feedback is taken from that voltage, so turning
Feedback up flattens the bump, as it does on a real amp.

### Real Feel switches

Four switches and a Depth knob along the bottom of the Tube Lab (1.33.0, Depth 1.33.1). They're off by default, and every preset
turns them off (the presets were voiced without them). With all four off, the output is exactly what
it was without them. All need **Power Amp** on.

- **Squish (screen squish).** A pentode's cathode current is split between plate and screen. It's set
  by the grid and screen, and is about `a·F(x)·π/2` whatever the plate voltage is. The plate collects
  the `atan(Vp/Kvb)` part of it (Koren's knee). When the plate swings down near the screen voltage,
  the rest lands on the screen: `Ig2 = 0.08·Ip + a·F(x)·(π/2 - atan(Vp/Kvb))`. At idle that's about
  the fixed 12% used without the switch. On big swings the screen current jumps, the screen supply
  sags, and the tubes' gain drops with it. On Classic Crunch with Master at 10, the screens sag to
  390 V instead of 422 V. With a sustained loud 82 Hz note they reach 289 V.
- **Shared B+ (shared supply).** In a real amp, the preamp's B+ is the far end of the power supply:
  B+, then the screens, then the phase inverter and preamp nodes, each through a decoupling RC. The
  preamp's rail follows the power amp's screen node (relative to rest) through a 0.1 s decoupling
  filter. A hard power-amp hit then sags the preamp too. Cranked, Classic Crunch's preamp rail dips to 242 V
  (249 V without it).
- **OT Iron (transformer saturation).** The 40 Hz high-pass of the transformer's primary inductance
  becomes a saturating inductor. Its current is `h(λ) = λ(1 + (λ/λs)⁴)`, where λ is the flux (the
  integral of the voltage across it). λs = 0.6 V·s of plate swing is where the inductance has halved,
  which is a full 400 V swing at about 106 Hz: a modestly sized guitar-amp transformer. It's solved
  per sample, by Newton on one monotonic equation. Only sustained, loud low notes reach it. With
  the presets' bass cuts, played material peaks at about 17% of λs. A held 82 Hz note at your level
  reaches it.
- **Coil Heat (voice coil heating).** Needs **Spkr Load** too. The coil warms with the power in its
  resistance, `ΔT' = (6 K/W · D²·Re - ΔT) / 3 s`, and `Re = Re₀(1 + 0.0039·ΔT)`. The tubes and the
  feedback see the hotter, higher resistance. The output takes the extra voltage drop back out,
  because what you hear follows the coil's current (the cone's force), not the voltage across it.
  With feedback holding the voltage, the coil's current drops (compression). Without feedback, the
  bass resonance loosens. Cranked, Classic Crunch heats the coil by 20 K over a few seconds. After the switch
  is turned off, the coil keeps cooling, so the load doesn't jump back.

**Depth** (1.33.1, a knob at the end of the row, 1x-10x, default 4x) exaggerates all four together.
At k×, the Squish screen supply is k times softer (4.7k·k through 22 µF/k, so it recovers just as
fast). The transformer saturates at λs/k. The coil heats k times faster per watt. The preamp's and
phase inverter's supplies move k times the screens' relative sag (never below 25%). 1x is the real
parts. Squish's supply feed is set so the screens idle where they do without it (only the squish
moves them). Shared B+ also scales the phase inverter's swing with its supply: `S(u)` becomes
`k·S(u/k)`, so it clips earlier at the same small-signal gain.

Since 1.33.2 Depth's strength is Depth² (1x = the real parts, 4x = 16, 10x = 100). Squish's knee
(Kvb·√strength) and screen pull (×√strength) grow with it. OT Iron saturates at λs/(2·strength - 1).

**Feedback-proof (1.33.2).** Negative feedback restores most of the gain a sagging supply takes, which
kept Squish and Shared B+ near-silent on high-Feedback settings. With either on, the power amp's
output is multiplied by the open-loop gain change, raised to `beta/(1+beta)`, the share the feedback
cancelled: `(Vg2/rest)^Ex` for Squish, the phase inverter's supply scale for Shared B+. With no
feedback it's exactly 1. It glides through two ~2.5 ms one-poles. This isn't how a real amp behaves;
it's there so the switches can be heard at any Feedback. On Feedback 8.2 settings, all four on, the
attack of a hard chord drops 0.2 dB at 1x, 3.8 dB at 4x and 7.9 dB at 7-10x.

**Squish emphasis (1.33.3).** Above 1x, Squish's gain pull is `(Vg2/rest)^Ex` raised to
`beta/(1+beta) + 2·(Depth - 1)`, soft-capped at 7 dB (`0.8·tanh(x/0.8)` nepers), with or without
feedback. At moderate levels the screens only sag ~10%, so without this the pick's squash was under
1 dB. Squish's Depth-dependent parts glide (two 30 ms one-poles) so turning Depth doesn't click.

Flipping any of them while playing doesn't click: measured on a clean 82 Hz sine and on a cranked
Classic Crunch, the high-frequency step at the flip is no bigger than the signal's own.

**The REAL FEEL pedal (1.34.0).** Inside the Tube Lab, the switches shape the Tube Lab's own power
amp. When an AMP block (an amp capture) comes after the Tube Lab, a high-gain capture saturates its
input and flattens what they did: measured on a real rig (Tube Lab into a high-gain capture), Squish at
4x moved the final output's pick level by +0.3 dB. The REAL FEEL pedal puts the same four switches
after the AMP block, where a real amp's power section is. It's a tandem pedal: its On switch is the
Tube Lab's, and its controls are the Tube Lab's Real Feel switches and Depth (either popup sets
both). While it's on the grid, the switches act in the pedal and not in the Tube Lab (they'd
otherwise act twice).

It's a behavioural model (`RealFeel.h`), driven by the finished amp signal rather than a circuit:

- **Full power** is the loudest you've played lately: a peak follower that jumps to every new peak
  and falls 6 dB a minute (never below -40 dBFS). The draw is the signal relative to it, so it works
  at any AMP output level, and harder picks sag more than soft ones.
- **Squish:** the screen supply sags by `0.12·d·(0.3 + 0.7·d²)` at full power (d = draw), steeper
  near full power, as a pentode's screen takes the current its plate can't. A hard pick drains it in
  about 20 ms; it recovers over about 150 ms. The gain follows `(1 - sag)^(1.35·Depth²)`. Above 1x,
  the steady part of the sag (a 1.5 s average) is taken back out, and what's left pulls up to 6
  times harder by 4x. That leaves the pick's squash and bloom rather than a quieter amp. Soft-capped
  at 7 dB.
- **Shared B+:** the preamp's supply follows the sag through a 50 ms decoupling filter. It turns down
  the signal into the AMP block, `1 - 1.2·Depth²·sag`, floored at -6 dB and ramped across each
  block. It reads the pedal's sag from the previous block (~5 ms), far quicker than the sag moves.
- **OT Iron:** the saturating part of the transformer primary's magnetizing current,
  `40 Hz·2π·λ·(λ/λs)^4`, shunts the signal, with the flux λ the (5 Hz-leaky) integral of the output.
  It's solved implicitly per sample. At 1x, full power saturates it only below 30 Hz; the frequency
  scales with `2·Depth² - 1`. The AMP block's capture already has the linear transformer, so only
  the saturation is added.
- **Coil Heat:** the coil's temperature rises with the mean-square power, `40·Depth²` K at sustained
  full power (3 s time constant, 250 K ceiling). The resistance rises 0.39%/K, and the output drops
  by the same ratio except in a band-pass around the cone's 100 Hz resonance, which keeps its level.
- Every switch crossfades over 20 ms (smootherstep) and Depth glides (two 30 ms one-poles). The
  Tube Lab's On switch fades the pedal rather than bypassing it.
- **Mix (1.39.0)** is the pedal's dry/wet: `out = in + mix·(pedal − in)`, gliding over 30 ms. The
  pedal adds no delay, so the two line up. Shared B+'s turn-down of the AMP block's input is scaled
  the same way. At 100% the output is exactly the pedal's.

On a typical chain (Tube Lab > AMP (a high-gain capture) > REAL FEEL > CAB > reverbs), at a normal playing
level, a hard chord's pick drops by:

| Depth | Squish | Coil Heat | All four | OT Iron (low end, held chord) |
|---|---|---|---|---|
| 1x | 0.4 dB | 0.1 dB | 0.4 dB | 0.0 dB |
| 4x | 2.3 dB (2.9 dB at 0.3-1 s) | 1.0 dB | 4.0 dB | -1.4 dB |
| 7x | 2.7 dB (5.3 dB) | 1.8 dB | 5.7 dB | -7.5 dB |
| 10x | 2.8 dB (6.2 dB) | 2.2 dB | 6.4 dB | -12.8 dB |

Shared B+ at 4x changes the sound by -14 dB (level-matched) through the capture. With the pedal
placed and every switch off, the output is bit-identical to not having it.

**Touch (1.38.0)**, the knob between Coil Heat and Depth, makes softer picks clean up. It isn't part
of a real amp. The circuit goes from clean to fully dirty over only about 6-12 dB of input. With
Drive set high, every pick you play lands past that point and sounds the same. Touch tracks your
picking (`TubeStage::_TouchGain`):

- An envelope follows the input. It has an instant attack, a 15 ms hold (longer than a low E's
  period) and a 150 ms release.
- A reference follows your hardest recent picks: instantly up, down 0.3 dB/s, never below -40 dBFS.
- The drive into the first tube is scaled by (envelope / reference)^(0.3 x Touch). At Touch 3, each
  dB softer than your hardest pick takes about 0.9 dB more off the drive.
- The same gain is undone after the tubes, delayed to line up with the oversampler. Where the
  circuit is clean, loudness and sustain don't change. Touch only changes how dirty a note is.
  Undoing just half of it made fading notes decay about 30% faster in dB.

It works in both engines, with or without the power amp and the REAL FEEL pedal. Presets and
pre-1.38 states load with Touch at 0, which is bit-identical to 1.37. Lab harness, held note at
-19 dBFS peaks for a hard pick (THD by pick level re hard):

| | -24 dB | -18 | -12 | -6 | 0 |
|---|---|---|---|---|---|
| Drive 24, Touch 0 | -36 | -20 | -16 | -14 | -15 |
| Drive 12, Touch 0 | -53 | -46 | -36 | -20 | -16 |
| Drive 12, Touch 3 | -73 | -62 | -50 | -31 | -16 |

Touch moves the clean-to-dirty change into your playing range but makes it a little steeper. A
version that compressed the drive instead (wider change) was tried. Soft notes never fully cleaned
up and the clean/dirty contrast shrank, so it wasn't kept.

### 60 Hz: supply ripple, grind and hum (1.39.0, grind 1.40.0)

The **60 Hz** switch and its **Amount** and **Mix** knobs, at the end of the REAL FEEL row, add
what a real amp's power supply puts into the sound (`mains::Ripple` in `MainsHum.h`). The B+ is
60 Hz mains through a full-wave rectifier into a reservoir cap, so it carries a 120 Hz ripple. The
ripple is modelled as `r = 2·(|sin(2π·60t)| − 2/π)` (zero mean, -1.27 .. +0.73) and applied to the
Tube Lab's wet signal (A = Amount/10):

- **Grind (1.40.0):** a supply-starved clipping stage. Its headroom is
  `h0 = 4·ref·10^(−(18·A + 12·A⁴)/20)`, where ref is your recent loudest (a peak follower, as REAL
  FEEL uses for full power). That's 4x over your loudest at Amount 0, 30 dB lower at 10; the A⁴ term
  (1.41.0) leaves Amount up to about 6 as it was and makes the top much heavier. The ripple moves it:
  `h = h0·max(0.1, 1 + (0.45·A + 0.4·A⁴)·(0.3 + 0.7·load)·r)`, where load is the envelope against ref,
  because a cap discharges further between peaks the more current is drawn. The stage is
  `h·(tanh(x/h + 0.4) − tanh(0.4))`, which is lopsided and still 0 at 0. A make-up gain brings a
  peak at ref back to ref (set by the side that clips later), computed at the wobble's highest
  headroom (full load, ripple peak) so no peak comes out hotter.
- **Hum:** `0.0024·A·(0.5·r + 0.15·sin(2π·60t))` is added. It peaks about -56 dBFS at Amount 10,
  at the Tube Lab's output. The 60 Hz part stands in for heater and ground hum.
- **Mix:** `out = x + w·(grind − x + hum)`, `w = Mix·min(1, 10·A)`. It's a parallel blend with no
  delay between the two. The `10·A` term fades the stage out as Amount glides to 0 when switched off,
  so the switch lands on the untouched signal without a step.

1.39.0's version only multiplied the gain by `1 + 0.16·A·(0.25 + 0.75·load)·r` (±8% at most),
which changed a typical chain by -33 dB at Amount 5. The grind changes it by -19 dB (-11 at 10),
and loudness stays within 1 dB.

This is a behavioural model, not a supply simulation. The ripple acts after the tubes, not inside
the circuit. It works in both engines, with or without the power amp. It stays in the Tube Lab even
with the REAL FEEL pedal placed. On/off and Amount glide over 20 ms; off is bit-identical.
Presets turn it off. Everything after the Tube Lab amplifies the hum too: in a typical chain (Twin
capture, Master Out) it's about 14 dB louder at the output. The AMP's gate shuts it off between notes.

The **Hum Filter** switch (AMP popup, under Bass) does the opposite, for real hum on the guitar
signal (`mains::HumFilter`). It applies eight RBJ notches at 60, 120 ... 480 Hz, each 2.5 Hz wide
at -3 dB, to the mono input after Master In and before the gate and the chain. Measured: the
harmonics drop by over 150 dB. Notes near them barely move: low E -0.02 dB, A2 -0.07 dB,
B2 (123.5 Hz, the closest) -0.55 dB, B3 (246.9 Hz) -0.15 dB. Injected hum at the output went from
-43 to -87 dB rms. It crossfades on and off over 20 ms. The tuner still reads the raw input.

### Circuit+ (1.45.0)

Five controls, all off by default. Since 1.46.0 they live on the Tube Lab's tabs: Follower on PREAMP, Cath Bias, Spkr FB and Resonance on POWER AMP, and 8x in the top row next to Economy. Off is bit-identical to the circuit
without them. Presets and older saved states turn the four sound controls off; 8x is left alone,
like Economy. Unlike Real Feel's Depth, nothing here is exaggerated: these are real parts
behaving as they do in real amps. Each was checked against a 200-iteration solve of the same
circuit (-120 dB or better re the signal) and for stability at extreme settings.

**Follower: the cathode follower** (`TubeCircuit.h`, `CathodeFollower`). This is the stage that
British and high-gain amps put between the last gain stage and the tone stack. It is a 12AX7 whose grid is
wired straight (DC) to the gain stage's plate through a 100k stopper, with its cathode driving the
stack.
- **Parts:** 350 V on its plate, a node above the gain stages' 250 V, as in those amps, and 220k
  from cathode to ground. With the British amps' 100k, a 12AX7 here would need its grid above its cathode
  just to carry the resting current, because our gain stages rest about 35 V higher than theirs.
  220k rests it 0.85 V under its grid at about 1 mA, as theirs do.
- **The stack's load:** taken as 100k for the signal, the stack's input impedance at guitar mids,
  from the cathode's resting voltage.
- **Solve:** it has no caps, so it is solved each sample: Newton on its grid and cathode voltages,
  warm-started. Its grid current is a load on the gain stage's plate node, with its slope from
  implicit differentiation, inside that stage's own Newton solve, so the coupling is implicit.
- **What it does:** small-signal gain 0.983. On a downward plate swing of more than about 67 V,
  the stack's load cuts it off and the bottom of the wave flattens. When the gain stage's plate
  nears its supply, the follower's grid conducts and rounds the top over.
- **Output:** the cathode's swing through the same ~7 Hz bilinear high-pass as the coupling cap it
  replaces. Without that high-pass, switching it on clicked at -37 dB.
- **Measured:** -0.9 dB at the test settings and -4.3 dB at hot ones (it clips). The difference
  is -12.8 dB re the signal at the test settings. It costs +3.5% CPU.

**Cath Bias: cathode-biased power amp** (`PowerAmp.h`).
- **Circuit:** the grid leaks return to 0 V, and the pair shares a cathode resistor with a 100 µF
  bypass cap. The resistor is chosen so the resting current is the same as with the fixed bias:
  the cathode rests at 41 V with the 6L6s, Rk ≈ 460 Ω, τ = 46 ms.
- **Solve:** the cap is slow, so the cathode node is updated explicitly after each sample's solve,
  like the supplies. Everything the tubes see (grid, plate and screen voltages, grid current) is
  taken relative to it.
- **What it does:** class AB rectifies, so dig in and the pair's average current rises, the cathode
  rises, and the tubes bias colder. On a hard burst at Master 8 the cathode went 41 → 47 V, and the
  amp came out of the burst ~1 dB quieter than with fixed bias, recovering over ~50 ms. At low Master
  (2 here) the tubes stay in class A and nothing moves (-55 dB difference), as on a real amp.

**Spkr FB: feedback from the speaker side** (`PowerAmp.h`). Real amps take the negative feedback
from the output transformer's secondary. Before this, the loop here ended at the plates, and the
transformer's 40 Hz high-pass and 12 kHz low-pass came after it.
- **Solve:** both filters are linear, so the fed-back signal is still a known linear function of
  this sample's output, `fbA·y + fbB`, and the solve stays implicit (no one-sample delay in the loop).
  The filters run on their own state, from the plate voltage the secondary actually carries, so Coil
  Heat's correction stays out of the loop. OT Iron's saturation stays outside the loop.
- **Measured:** +2 dB at 40-70 Hz at the test settings, +0.4 dB at 8 kHz. The feedback no longer
  flattens what the transformer rolls off.

**Resonance** (`PowerAmp.h`). It takes a low-pass part (150 Hz) of the fed-back signal away, up to
75%, the way the Resonance/Depth control on a modern high-gain amp does, so the low end and the speaker's
resonance come back. It acts on the signal only (the fed-back signal's swing from rest): taking
away part of the DC feedback moved the operating point, and a knob jump clicked at -20 dB. It
glides over ~10 ms.
- **Measured:** with Spkr FB, +3.5 dB at 70 Hz at 10; Spkr FB and Resonance 10 together give
  about +6 dB at 70 Hz.
- **Why the limits (150 Hz, 75%):** the first design was 100 Hz and 90%. With Spkr FB, three phase
  leads sat inside the loop: the transformer's 40 Hz high-pass, the power grids' coupling caps
  (33 Hz with the EL34s' 22 nF), and the subtraction's own lead below its corner. Together they
  passed 180° with loop gain to spare. At Feedback 10 / Master 10 with EL34s and speaker load it
  motorboated at 32 Hz and never stopped, as a real amp would. 150 Hz / 75% was stable in all 64
  extreme combinations tested (tube type, speaker load, Presence, Cath Bias, Follower, Master),
  at 44.1, 96 and 192 kHz.

**8x** (`TubeStage.h`). Twice the oversampling (8x at 44.1/48 kHz, ~384 kHz), with filters twice as
long, so the latency stays 15 samples.
- **Cost:** 8.6% → 16.6% of a core at the test settings.
- **Measured:** in-band aliasing on a hard-clipping Stage 2 (Drive 30, Gain 2 at 9): -38 → -52 dB
  on a 2.5 kHz note. No audible change at moderate gain.
- Economy halves the factor and 8x doubles it, so both on cancel out.

**Switching them.**
- Follower, Cath Bias and Spkr FB crossfade over 10 ms, like the other switches. 8x restarts the
  Tube Lab like Economy.
- Measured on a held 110 Hz note (>2 kHz transient re the note's peak): -56 to -58 dB, the same as
  flipping 6L6/EL34.
- The same test found an old bug: **Spkr Load clicked at -13 dB**. It had no crossfade; it now has
  one (-58 dB).

### The bench: Variac, bias pot, tube age (1.58.0)

[`TubeBench.h`](../NeuralAmpModeler/TubeBench.h), on the debug page's BENCH row. These are the things an
amp tech changes on the bench rather than on the front panel. Stock (120 V, bias 100%, new tubes) is
exactly the sound without them: every part is skipped.

- **Variac** (90-135 V): the wall voltage, as `m = V / 120`. Everything the power transformer makes
  follows it:
  - the power amp's B+ supply target `V_supply · m`, so the screens follow too
  - the fixed-bias supply `V_bias · m`, which comes off the same transformer, so the tubes stay
    roughly as hot as they were
  - the phase inverter's headroom: its tabulated transfer `S(u)` becomes `k · S(u / k)` with `k = m`
  - the preamp's rail, through the same `SetSupplyTarget` path as Shared B+ (a 0.1 s decoupling RC)

  The supplies glide to a new setting with a 0.25 s time constant.
- **Heaters and emission.** The heater voltage is `6.3 · m`.
  - The cathode's temperature follows the heater power, roughly `T = T0 · √(Vh / 6.3)` with
    `T0 = 1050 K`. It lags with a 4 s time constant.
  - An oxide cathode emits by **Richardson's law**, `J ∝ T² · e^(−W/kT)`. Relative to rated:
    `E(h) = (T/T0)² · e^(W/k·(1/T0 − 1/T))`, with `W/k = 7000 K`. That gives `E` = 0.27 at 90 V,
    0.44 at 100 V and 1.65 at 135 V.
  - A healthy tube can emit `R0 = 8` times the most current its circuit asks for:
    2 mA for a 12AX7 on a 100k load, 0.12 A for the power tubes here (measured with the probes).
- **Tube age** (0-100%, preamp and power separately):
  - Perveance: `P = 1 − 0.3 · age`, so a worn-out tube keeps 70% of its gain and current.
  - Emission reserve: `R = R0 · (1 − 0.85 · age) · E(h)`.
- **The emission ceiling.** The reserve becomes a soft limit on each tube's current,
  `i' = i / (1 + (i/c)⁴)^(1/4)`, with `c = R · I_peak` and slope `di'/di = (1 + (i/c)⁴)^(−5/4)`.
  - It runs inside the circuits' Newton solves (the preamp's on its plate current, the pentodes' in
    `_Tube`), so the solves stay exact.
  - Two square roots and a division per evaluation cost about 40% of the Tube Lab, so wherever
    `x = (i/c)⁴ < 0.05` (almost everywhere) a cubic series is used instead:
    `(1+x)^(−1/4) ≈ 1 − x/4 + 5x²/32 − 15x³/128`, error under 1e-6.
  - The Newton loops are compiled twice (a template on whether the bench is in), so a stock tube's
    loop carries none of it.
- **Bias pot** (50-150% of stock idle current): the fixed bias, or the cathode resistor with cathode
  bias, is re-solved by bisection for `I_idle · trim`. It is set at 120 V with new tubes, as you'd set
  it on the bench, so worn tubes or a lowered Variac then idle wherever the circuit puts them. The
  output is normalized at the stock bias, so a cold bias sounds colder instead of being made up.
- **Readout** (debug page):
  - mains volts, heater volts, cathode temperature
  - each section's reserve and perveance (healthy / peaks soften / peaks limited / starved)
  - the preamp's B+ range, the power B+ and screens at their lowest, and the bias supply
  - each power tube's average current and plate dissipation `(Vp − Vk) · Ip`, against its rating
    (EL34 25 W, 6L6 30 W), on a bar from cold to RED PLATING. With nothing playing, the average
    current is the idle.

Measured on the test settings (a -19 dBFS strum into the Tube Lab), as level and level-matched
difference from stock:

| Setting | Level | Difference |
|---|---|---|
| Variac 90 V | -1.5 dB | -28 dB |
| Variac 135 V | +0.6 dB | -35 dB |
| Bias 50% | -2.4 dB | -26 dB |
| Power age 100% | -1.3 dB | -32 dB |
| 90 V with both tube sets worn out | -5.2 dB (peaks -8.4) | -17 dB |

A clean power amp mostly shows the Variac as headroom and level, as a real one at that volume does.
All bench moves glide, and switching between settings on a held note was click-free.

### Power tubes that fail (1.62.0)

With **Power tubes can fail** on (the chassis page; off by default), each power tube wears while its
plate dissipation is over its rating:

- The dissipation `D_k = (Vp_k − Vk) · Ip_k` is averaged per block, smoothed over 0.3 s, and taken
  as a share `ρ` of the rating.
- When `ρ > 1` (red-plating), the life left falls by
  `dL/dt = 0.02 · ((ρ − 1) / 0.1)² · (1 + 12 · max(0, h − 1))` per second. That's about a minute at
  110%, a few seconds at 130%, and up to 2.5x faster with the heaters over-run (135 V). Under its
  rating a tube doesn't wear at all.
- This is accelerated a lot (real red-plating takes minutes to hours) so you can hear it happen.
- At `L = 0` the tube goes **open**: its current and slopes are zero in the power amp's solve
  (`SetTubeDead`). The amp carries on through the other tube alone: every other half-cycle crosses
  over, thin and fizzy. With both gone it's silent.
- The failure is a bang: a sharp crack, then noise decaying over about 8 ms.
- **REPLACE** puts in a new tube, and the output warms back up over 2 s (smoothstep).
- Channel 0 wears the tubes; channel 1 follows it.

Measured (user's EL34 settings):
- At stock, the tubes sit at 59% of their rating and never wear.
- At 135 V with the bias pot at 150%, one fails in 24 s and its partner 3 s later: with one tube
  gone, B+ rises and the other runs hotter.
- 6L6s last about 107 s at the same settings.

### AMP Capture: a capture as the preamp (1.64.0)

A neural capture is a fixed snapshot of one amp at one setting. It has no bias, caps or tubes inside
to change. **AMP Capture** puts the capture where the Tube Lab's preamp tubes are, so everything the
Tube Lab does after its preamp works on it:
- the tone stack, if one is on
- the phase inverter and push-pull power amp: Master, Sag, Feedback, Presence, EL34/6L6
- the bench, Real Feel, the speaker load, and failing tubes

How it runs:
- The AMP block's model runs inside the Tube Lab's block on the mono mix of its input, through
  **Drive** as an input gain (`10^((Drive − 12)/20)`, so 12 dB is unity, ramped across the block).
- The AMP block's own noise gate and Bass / Mid / Treble follow, as in the AMP block.
- The result goes into the oversampled Tube Lab with the preamp skipped (no bright cap, Touch or
  triodes), straight to the tone stack and the power amp's phase inverter. A capture's output peaks
  in the same range the circuit preamp's does (0.4-1.5 of the power amp's normalized input at the
  presets' settings), so it goes in at unity, and **Master** sets how hard it drives the power tubes.
- The AMP block on the grid steps aside (its chip says AMP IN LAB), so the capture runs once.

Checked through the whole plugin:
- With the Tube Lab's power amp off, it matches the AMP block alone at 0.00 dB. The rest of the
  difference, -26 dB, is the Tube Lab's resampling filters and 15 Hz output coupling cap.
- With it on, the Variac (90 V) and bias pot (60%) change a capture's sound by -39 and -27 dB
  level-matched.

It's most real with preamp or DI captures. A full-amp capture already has a power amp in it.

### Presets (1.63.0)

The ten presets (PRESETS on the card) were voiced at the level the Tube Lab really gets here: hard
picks around -19 dBFS, soft ones -31. They used to be voiced with a signal about 9 dB hotter. At a
real playing level that left the drive presets under-driven (Cascade Lead broke up less than Classic
Crunch, Edge of Breakup barely at all) and let their levels jump by up to 16 dB.

How they were voiced:
- Each preset was measured on test tones and on a strum filtered like a real pickup (a resonance
  near 4 kHz, then 12 dB/oct). The synthetic strum alone was 7 dB too bright to judge fizz by.
- The measurements went through a real 4x12 IR (a British 4x12, blended mics).
- A coordinate search moved each preset's own knobs toward targets for its name:
  - how much it breaks up: distortion on a hard and a soft pick at 110 Hz
  - its low end: 80-250 Hz against 500-2000 Hz
  - its top end: 4-8 kHz against 1-3 kHz, compared with the clean preset's own value through the
    same IR
- Each Output then matches the preset's RMS to the dry strum's (Tight Boost: +6 dB, it's a boost).

| Preset | Hard pick | Soft pick |
|---|---|---|
| Glass Clean | 2.5% | 0.6% |
| Edge of Breakup | 10% | 1% |
| Class A Chime | 12% | 2% |
| Classic Crunch | 32% | 11% |
| Cascade Lead | saturated | saturated |
| Modern High Gain | saturated | saturated |
| Singing Lead | saturated | saturated |

Two things worth knowing:
- A "fizz" measure from the 7th harmonic up of a 110 Hz tone measures the distortion's body
  (770 Hz-3 kHz), not fizz. Fizz is judged at 4-8 kHz, after the cab.
- A preset also resets the bench to stock, since that's what it was voiced on.

### Oversampling

Each saturating stage creates harmonics well above the host's Nyquist frequency. If the stages ran
at 48 kHz, those harmonics would fold back as aliasing: inharmonic ringing and a metallic sheen. The
Tube Lab runs at about 176-192 kHz whatever the host rate:

| Host rate | Factor | FIR taps | Latency |
|---|---|---|---|
| 44.1 / 48 kHz | 4x | 61 | 15 samples |
| 88.2 / 96 kHz | 2x | 31 | 15 samples |
| 176.4 / 192 kHz | 1x | none | 0 |

The **8x** switch doubles the factor and **Economy** halves it. Since 1.63.1 a hot setting (Stage 2
on) doubles it by itself: two cascaded clipping stages make harmonics past the 4x rate's Nyquist. On
a high E (1318.5 Hz, chosen so its harmonics don't land on 48 kHz's multiples) at the Cascade Lead preset,
the inharmonic (aliased) energy relative to the note was:

| Oversampling | Aliasing |
|---|---|
| 2x (Economy, before 1.63.1) | -40 dB |
| 4x (Economy, now) | -43 dB |
| 8x (now the default with Stage 2 on) | -53 dB |

With the second stage on, the Tube Lab costs about 13% of a core instead of 7% on the test PC.

How it works:
- Upsampling is zero-stuffing followed by a Kaiser-windowed (β = 7) sinc low-pass with gain × factor.
  Downsampling is the same filter, then decimation. The cutoff sits at 0.87 × the host Nyquist
  (1.45.0). Before that it was a Blackman window cut off exactly at Nyquist, which is only -6 dB at
  24 kHz and -21 dB at 28 kHz, so harmonics the tubes made at 24-32 kHz folded back into 16-24 kHz.
  The new filter has the same length, latency and cost, and rejects 71 dB from 28 kHz up (was
  21 dB), so nothing folds below 20 kHz at full level. Aliasing at 18-24 kHz dropped 13-15 dB on
  every test tone. The price is the very top of the band: flat to 12 kHz, -0.5 dB at 16 kHz and
  -2.7 dB at 18 kHz through both filters, where a guitar speaker is already 30 dB or more down.
- Aliasing inside the band (below 12 kHz) is made by the circuit itself at its ~192 kHz rate, mostly
  by a hard-clipping Stage 2. At hot settings (Drive 30, Gain 2 at 9) a 2.5 kHz tone aliases at
  -38 dB, and 8x oversampling would take that to -52 dB at twice the CPU. At the test settings it
  is -54 to -84 dB.
- The tap count is `factor × 15 + 1`, so the total delay is always a whole number of host samples. The
  dry path is delayed by the same amount, so **Mix** and the on/off crossfade stay phase-aligned.
- The on/off switch fades to that delayed dry signal instead of removing the block. The latency
  reported to the DAW therefore stays the same when you stomp it.
- Switch flips (engine, Stage 2, caps, power amp, tube type) crossfade over 10 ms. The old circuit
  keeps running in its current state until the fade ends, so there are no clicks. Knob turns don't
  need a crossfade, because the circuit keeps its node voltages and cap charges and moves to the new
  values the way a real pot does.


**Economy (1.35.0)** halves the factor (2x at 44.1/48 kHz, 1x at 88.2/96 kHz) for about half the
Tube Lab's CPU. The FIRs are rebuilt for the new factor, so the latency stays 15 host samples
(none at 1x). Flipping it restarts the stage at the new rate. The output fades out over 15 ms (an
S-curve), stays silent 10 ms while the restarted circuits settle, then fades back in.

**Cost (1.35.0).** The preamp's Newton step reduces the five-node system to the tube's three nodes:
the input-cap node A and output node O are linear and each tied to one tube node, so they're folded
into a 3x3 matrix once per parameter change, solved by Cramer's rule, with A and O
back-substituted. The upsampler sums only the taps that meet non-zero (zero-stuffed) input, which
is bit-identical. Together these halved the Tube Lab's cost; the stock presets match the old solver
to -234 dB.

**Cost (1.45.0).** Another 36% off when it's on, and nearly all of it when it's off. Measured on the
test settings (two stages, Brit stack, 6L6 power amp, speaker load) and checked against a
200-iteration solve. The circuit used to match that solve to -155..-185 dB re the signal, far below
what 24-bit audio can hold. It now matches it to -157..-179 dB.
- **Newton's predictor.** Each solve starts from the last two samples' solutions extrapolated in a
  straight line instead of the last one. At the oversampled rate that lands within a fraction of a
  millivolt.
- **Tolerances matched to Newton's quadratic convergence.** The preamp stops once a step moves no node
  more than 0.1 mV (was 0.01 mV, which cost an extra confirming iteration). The power amp stops once
  its step in the difference current is under 1 µA. It then moves the last evaluation along its own
  slopes instead of solving the phase inverter, both grids and both tubes again at the final point
  (a fifth of the power amp's time).
- **Divisions off the serial chains.** Table lookups, the tubes' 1/µ and 1/Vg2, and the input cap's
  companion model now multiply by reciprocals computed once.
- **`pow()` and `exp()` out of the per-sample path.** The pentode's screen factor (Vg2/Kp)^Ex comes from
  a second-order expansion re-anchored when Vg2 drifts 1% (error < 1e-7). The tone stack no longer
  re-derives every pot's resistance, with two `exp()` calls, on every sample.
- **Sleep when off.** Switched off, the Tube Lab is its delayed dry signal (Mix glides to 0), but the
  whole oversampled circuit used to keep running unheard. Once Mix has glided all the way down, it
  stops. Switched back on, it restarts from rest with its input faded in over 20 ms, and runs unheard
  for 50 ms before Mix glides up. Without that pre-roll, a rested circuit hit mid-note made a click
  10-12 dB over the old switch-on while its coupling caps charged. With it, switch-on measures as
  clean as before or cleaner (a held note into the amp: -37 → -50 dB of >2 kHz transient). Switching
  on takes effect 50 ms later; switching off is instant, as before.

Tube Lab alone, test settings, 48 kHz: 13.4% → 8.6% of a core when on, 8.6% → 0.07% when off. In the
whole plugin on a typical chain at a 128-sample buffer: 33.7% → 19.7% as saved (Tube Lab
footswitched off), and 34.1% → ~28.5% with it on.

A thing that measured worse and was not kept: cubic-Hermite tables (1024 points, interleaved value
and slope) instead of the 16384-point linear ones. The hypothesis was that the 512 KB of tables
missed the CPU's cache. They don't, because the voltages move only a little per sample, and the
extra arithmetic made it 6-11% slower.

### Levels

- **Drive** is real gain staging. 0 dB means a guitar's own level at the grid. Half of the Drive gain
  (in dB) is compensated afterward (`÷ √drive`), so turning Drive up also pushes the amp after it
  harder, as a boost should.
- The stage output is divided by one **fixed reference gain**: the small-signal gain of the default
  stage (-1.5 V bias, 100k plate, bypassed cathode), which is `gm · (rp ‖ Ra ‖ Rl)` ≈ 60. It is not
  re-normalized per setting. Colder bias, a smaller plate resistor or no cathode cap make the stage
  quieter, as on a real amp, and the output stays bounded at extreme settings.
- The power amp is normalized so that small signals come out at unity at Master 5 with no feedback.

### The Classic engine

Turning the **Circuit** switch off selects the 1.8 engine, which is useful for A/B comparisons. It
uses the Koren triode equation solved on a 100k / 250 V load line by bisection into a 4096-point
table, plus a grid-current limit through a 33k stopper. Bloom is a peak follower on the grid
conduction voltage that shifts the bias, with a 2 ms attack and a 150 ms release. It costs about 0.9%
CPU per channel, against about 7% for one circuit stage.

### Debug page: seeing what the circuit does

The **DEBUG** button (under PRESETS in the Tube Lab) opens a full-window page that measures the
circuit simulation while you play. It reads the simulation's real node voltages and currents; it
doesn't model anything separately. Close it with the X in the corner.

- **Circuit map** (top left): the Tube Lab drawn as a schematic, from the input cap through V1, Gain
  2 and V2, the tone stack, the phase inverter and both power tubes, to the output transformer and
  speaker. Each probe point shows its live value over the last 50 ms:
  - **Signal points** (IN, the tone stack's out, OUT) show their peak, for example `OUT ±0.38 FS`.
  - **Points that sit at a voltage and swing around it** (grids, plates, cathode, plate currents)
    show the voltage plus how far the signal swings it, for example `P 188 ±79 V` for V1's plate.
    The swing is left off when it's under 3% of the voltage.
  - **Supply rails, screens and blocking** show the voltage only, for example a power tube's screen
    at `G2 438 V`.

  Hover over a point for its average and its min-to-max range. A point turns **amber** when that
  part is clipping right now: its grid is drawing current, or its tube has cut off. Sections that
  are switched off are greyed out. **Click** a point to put it on scope channel A. **Right-click**
  puts it on channel B.
- **Readout** (top right): plain-English lines, updated 4 times a second. The first line is the
  overall feel, picked from how much of the time any stage is clipping:

  | Feel | Clipping |
  |---|---|
  | Clean | under 0.5% of the time |
  | Edge of breakup | 0.5-5% |
  | Crunch | 5-20% |
  | Overdrive | 20-45% |
  | Saturated | over 45% |

  After that, for each stage: where the bias sits and what that means for the sound, the cathode
  cap's bass corner, the plate cap's treble corner, how far the grid and plate swing, how much of the
  time it clips and on which side, and blocking. Blocking is how far the coupling cap pushes the bias
  colder after hard hits, and how long it takes to recover. Then preamp sag, the tone stack, the
  power amp (bias, grid current, crossover, B+ and screen sag, feedback), the output level, and CPU
  use. Between notes, it keeps showing the last thing you played for 10 seconds. Scroll it with the
  mouse wheel.
- **Oscilloscope** (bottom): two channels, A and B, each on any of 20 probe points. Pick them from
  the menus or from the map. Each channel scales itself and shows its range on its own side.
  - **0.5 to 20 ms/div** is triggered on channel A, so a sustained note stands still.
  - **50 to 200 ms/div** scrolls (roll mode), for slow changes like sag and blocking recovery.
  - **FREEZE** holds the picture.
- **CSV LOG** (bottom left): writes one row every 0.25 s to
  `%LOCALAPPDATA%\GriffinAmplification\debug-logs\griffin-debug-<date>-<time>.csv`. **OPEN LOG FOLDER**
  opens that folder. Each row has:
  - every Tube Lab setting, plus a `changes` column, for example `Drive 12.0 -> 18.0`
  - the measurements from the readout, the feel, and CPU
  - sample rate, buffer, latency and the signal chain

  While you aren't playing, it writes a row only when a setting changes, or every 5 s. Logging keeps
  going with the page closed.

How it measures:
- **Grid conducting** means the grid is more than -0.2 V from the cathode, where a 12AX7 starts
  drawing about 1 µA of grid current.
- **Cut off** means the tube's own plate current is under 5% of its idle current.
- **Blocking** is the coupling cap's charge low-passed at 10 Hz, since the cap also carries some of
  the signal.
- It only measures channel 0, and only while the page is open or the log is on. Measuring costs about
  6% of the Tube Lab's CPU and changes nothing in the sound: the output is bit-for-bit identical with
  it on or off.

### The panel: tabs and rack (1.73.0)

The Tube Lab's popup is drawn as a rack-mount unit (`NAMRackPanelControl` in
[`NeuralAmpModelerControls.h`](../NeuralAmpModeler/NeuralAmpModelerControls.h)): a brushed faceplate with a
rack ear down each side, split into three rack units with a screw in each corner and a screw slot in the
ears for each unit.
- **Top unit, the tabs:** PREAMP, POWER AMP, FEEL and CHASSIS, all the same width. They're rack buttons
  in a recessed well; the page that's showing is pressed in with its LED lit. CHASSIS opens the chassis
  page rather than a page of the panel.
- **Middle unit:** On, Circuit, AMP Capture, Spkr Load, Economy, 8x, PRESETS / DEBUG, and the transfer
  curve.
- **Bottom unit:** the open tab's page.

It's drawn from the theme's colours, so it follows the colour theme and light mode, and it only redraws
with the popup.

### The chassis: the amp in 3D, sockets and a quad (1.62.0, 3D 1.68.0)

[`TubeChassisControls.h`](../NeuralAmpModeler/TubeChassisControls.h). It opens when you open TUBE LAB or
TUBE LAB 2; its X shows the knobs underneath, and the **CHASSIS** tab brings it back.

![The chassis: V5 as a 12AT7 gain stage, V6 a follower, four power tubes](images/tube-lab-chassis.png)

- **3D:** the chassis, its parts and the Variac on the bench are boxes and cylinders, lit from above,
  projected in perspective and drawn back to front. Drag to turn it all the way round, use the wheel to
  zoom, and press RESET VIEW (or double-click empty space) to go back.
- **The signal path:** a wire runs from the input jack through every working tube to the phase
  inverter, the power tubes and the output transformer, then out of the speaker jack. Each leg lights
  with the level its stage passes on.
- **Links:** click anything to see what it is and set it in the side panel. Double-click it, or use
  its GO TO buttons, to go to:
  - the PREAMP, POWER AMP or FEEL tab
  - the debug scope, set to that tube's node
  - the SPEAKER LAB (output transformer, speaker jack)
  - the AMP capture (input jack)

![Turned round: the tube row from V1 to V12, the front panel and the Variac](images/tube-lab-chassis-turned.png)

- **The preamp tubes:** six, in signal order along the back: V1 input, V2 gain stage, the sockets V5
  and V6, V3 cathode follower, V4 phase inverter. Each glows by its heater: brightness `∝ h⁴`, the
  colour running from dull red at 0.75 to yellow-white at 1.125. Each pulses with its own stage's
  peak signal, measured per block on the audio thread only while the page is open. A stage that's off
  sits cold.
- **The sockets V5 and V6** ([`TubeStage.h`](../NeuralAmpModeler/TubeStage.h) `SocketParams`) are
  cascaded after V2.
  - Each has a **Job**:
    - **Empty:** no sound, no CPU.
    - **Gain:** a common-cathode stage like V2 (the same circuit solve), driven by the stage before
      it through its own Gain pot and coupling cap.
    - **Follower:** a cathode follower on the stage before it. What follows is then driven from the
      follower's cathode.
    - **Boost:** a gain stage with its cathode unbypassed.
  - Each has a **Tube:** 12AX7, 12AT7 (mu 60), 12AU7 (mu 17) or 5751 (mu 70). The other types keep the
    12AX7 model's curve shape and grid diode, with their own mu. Their `G` is fitted so the plate
    current matches the datasheet at one operating point (`FitTriode` in
    [`TubeCircuit.h`](../NeuralAmpModeler/TubeCircuit.h)). Changing the tube sets Bias to where that
    tube usually runs (12AU7: -5 V).
  - Gain sockets share the preamp's supply with V1 and V2. The Follower switch (V3) follows the last
    gain stage, sockets included.
  - Each gain socket costs about 0.7% of a core.
  - The debug scope has their plates as channels.
- **The power tubes V9-V12:** a pair uses V9 and V10. **4 Tubes** (also on the POWER AMP tab) makes it
  a quad, as in a 100 W head ([`PowerAmp.h`](../NeuralAmpModeler/PowerAmp.h)):
  - two tubes per side in parallel, into half the load (1.7k plate to plate)
  - a supply with half the resistance and twice the caps
  - a bigger output transformer: a 30 Hz corner, saturating at twice the flux

  Each tube sees the same voltages as in the pair, so small signals are as loud. What changes is
  the supply and transformer holding up longer, which is clearest with OT Iron on. Each tube wears
  on its own. A failed tube in a quad halves its side: that side pushes half as hard, lopsided and
  fizzy. In a pair, the side goes silent.
- **The turret board:** the preamp's parts, drawn as the parts:
  - orange-drop input and coupling caps
  - electrolytic bypass caps
  - silver-mica plate caps
  - carbon-comp plate and cathode resistors, with their EIA colour bands for the actual value (the
    cathode resistors' come from the solved Rk)
  - the Gain 2 pot

  Clicking a part or tube says what it does and puts its control beside it.
- **The Variac** sits on the bench beside the chassis, 90-135 V with red past 125 V; drag it or
  wheel over it.
- **The power tubes' health:** life, dissipation and state, with REPLACE.
- **Drawing cost:** the page redraws only when a signature of what it shows changes (levels to
  about 1 dB, the parts' values, the tubes' health), at most every 40 ms, and while you turn it.
  Closed, it costs nothing.

**ALWAYS ON** (1.58.0, the debug page's bottom row) keeps the probes running with the page closed, so
it opens with live readouts and scope history. Measured: about 3% more of a core the whole time
(Tube Lab 18.7% → 21.9%). It asks before switching on. It's remembered in ui.ini.

### The MODULAR chassis: preamp modules (1.72.0)

Source files: [`ModuleCircuit.h`](../NeuralAmpModeler/ModuleCircuit.h) (the solver),
[`PreampModules.h`](../NeuralAmpModeler/PreampModules.h) (the circuits) and
[`ModularChassisControls.h`](../NeuralAmpModeler/ModularChassisControls.h) (the 3D page).

The chassis page's **Chassis** dropdown (top of its side column) picks what the Tube Lab's preamp is:
- **TUBE LAB:** its own preamp, as above (V1, V2, the sockets, the follower).
- **MODULAR:** the same steel chassis, power section, Variac and camera, but in place of the turret board
  and the preamp tubes, a backplane with two **bays**, A and B. Each holds a preamp **module**: a card
  standing in its slot like a memory stick, its name and family colour on its face, a chip and a cap for
  each stage, gold contacts in the slot, and its tubes along the top edge (one bottle per two triodes, as
  twin triodes are). The bay that's **playing** glows: its tubes pulse with their own stages' signal, and
  the signal wire runs from the input jack through its slot to the phase inverter. The other card sits
  cold.

![The MODULAR chassis: bay A (BRIT MV) playing, bay B (CAL MODERN) beside it, the bay's controls on the right](images/tube-lab-modular-chassis.png)

**Using it:**
- **Click a card** to set its bay in the side panel:
  - **Module:** a dropdown of the ten modules.
  - **Playing:** A or B.
  - **Gain**, **Gain 2** (greyed out for modules without a second gain pot), **Bass**, **Mid** and **Treble**.
  - **Drive.**
- **Double-click a card** to make it the bay that plays.
- **Picking a module** plugs it in: on the chassis the old card lifts out of its slot and the new one
  drops in. Its knobs go to the module's defaults. If that bay is playing, the power amp is set to the
  one on its amp's schematic: EL34s or 6L6s, a pair or a quad, feedback, presence, master and sag.
- **Flipping bays** (Playing, a double-click, or a MIDI-mapped switch) swaps the preamp and the power
  tubes (type, pair or quad). Feedback, presence and master stay as you set them.
- **Switches crossfade:** module swaps and bay flips crossfade over 10 ms, from rest, so they don't click.
  Measured on a strum: no more energy above 2 kHz at the switch than in the playing around it.
- **Knobs** are the module's own pots, in their real place in the circuit: a gain pot with its bright cap
  across it, a tone stack between two stages, and so on.
- **Drive** is the guitar's level into the module's input jack. As with the Tube Lab's own preamp, half
  of Drive's dB is made up after it.
- **Everything else stays:** the power amp, the speaker load, the bench, Real Feel, 60 Hz and failing
  tubes all work as they do on the TUBE LAB chassis.
- **TUBE LAB 2** has its own chassis setting and bays.
- **Tube Lab presets** set the chassis back to TUBE LAB (they're its preamp's settings) and leave the
  bays alone.

**The modules.** Each is a real preamp circuit at its schematic's part values, named for its family and
era only:

| Module | What it is | Stages | Power amp it brings |
|---|---|---|---|
| BRIT 45 | Vintage British 45 W, no master: two stages and a follower | 2 + follower | 2 x 6L6, tube-rectifier sag |
| BRIT 100 | British 100 W lead, late 60s, the bright channel, no master | 2 + follower | 4 x EL34 |
| BRIT MV | British master-volume lead, 80s, with the unbypassed 10k "cold clipper" stage | 3 + follower | 4 x EL34 |
| BRIT 90 | British 90s lead: four stages, two gain controls | 4 + follower | 4 x EL34 |
| BRIT ULTRA | British late-90s lead, the tone stack driven straight from a plate | 3 | 4 x EL34 |
| HG SIX | American high gain, early 90s: six cascaded stages, a cold clipper, local feedback on the last | 6 | 4 x 6L6 |
| CAL CASCADE | American cascading lead, early 80s: the tone stack right after the first tube, then five gain stages | 6 | 4 x 6L6 |
| CAL CASCADE 2 | The 90s version: a tighter input stage, hotter lead stages | 6 | 2 x 6L6 |
| CAL MODERN | American modern high gain, mid 90s, modern mode: no feedback | 4 + follower | 4 x 6L6 |
| CAL VINTAGE | The same amp's vintage mode: looser input stages, a treble roll-off, feedback on | 4 + follower | 4 x 6L6 |
| US CLEAN | Mid-60s American 22 W reverb combo, normal channel: the tone stack before the volume | 2 | 2 x 6V6 |
| US TWEED | 50s American 12 W combo: one tone knob, two interacting volumes | 2 | 2 x 6V6, cathode bias, no feedback |
| US 4X10 | Late-50s American 40 W bass amp, bright channel: a follower into a three-knob stack | 2 + follower | 2 x 6L6, 430 V, a 2k load |
| BRIT CHIME | British 30 W top-boost combo: a two-knob stack driven by a follower | 2 + follower | 4 x EL84, cathode bias, no feedback |

Where a module's schematic sets parts with relays or pull switches, it's the channel and mode named
above, switched as that mode switches them. Graphic EQs, reverb, effects loops and line outs aren't in
the modules. A master volume after the tone stack is the power amp's Master. Where a schematic marks its
tubes' resting voltages, a module's land within a few volts of them (one marks 200 / 280 / 384 V on
three stages; the module rests at 207 / 283 / 390 V).

**How a module is solved.** A module is a chain of triode stages, then an output network (usually the
tone stack and what loads it). Each stage is a small circuit built from a netlist: the linear network
from the previous plate to this grid (coupling caps, dividers, pots, bright caps, a tone stack, the grid
stopper), the triode with its Miller capacitances, the cathode resistor and bypass cap (or any other
cathode parts), and the plate resistor and plate cap to the stage's own B+.
- **The triode** is the same Dempwolf model as the Tube Lab's, read from the same tables, with grid
  current. So blocking on the coupling caps, and grid conduction limited by a divider's resistance, come
  out of the solve.
- **Caps** are trapezoidal companions, as everywhere in the Tube Lab.
- **The linear nodes are eliminated** whenever a knob moves (a Schur complement onto G, K and P), so each
  sample's Newton iterations solve only the tube's three nodes, as `TriodeStageCircuit` does. Every cap's
  new voltage is then one row over the sources plus three terms in G, K and P.
- **Newton** stops when a step moves G, K and P by under 10 mV. From the straight-line predictor that
  takes about 1.1 iterations a sample, and the output stays within -82 dB (re its RMS) of a solve to
  1e-7 V, for every module.
- **Stages are chained** through a Thevenin source: the next stage is driven by this stage's output
  swing through its small-signal output resistance. That resistance is computed at rest with the caps at
  their 1 kHz conductance, so it includes an unbypassed cathode's local feedback. Each stage is solved in
  turn rather than all at once, so the next network's loading on a plate is carried by that source
  resistance.
- **Cathode followers** are DC-coupled to their stage's plate, with the schematic's parts. A follower has
  no memory, so its grid current, slope and cathode swing are tabulated once over the plate's whole
  range, and read back inside each Newton step instead of a nested solve. The table is rebuilt when the
  Variac moves the follower's rail by more than 0.2%.
- **The Variac** scales every stage's B+.

**Levels.** Each module's output trim is measured, not part of its circuit. At its default knobs, with
its own power amp and a speaker load, every module comes out within 0.2 dB of the Tube Lab's own preamp
on the same settings (a two-stage, hot setting at Drive 20 dB). So flipping bays doesn't jump in level.

**Oversampling and CPU.** Modules run at the Tube Lab's oversampling, from the same filters, with the
same latency:
- **Higher rate** (8x at 44.1/48 kHz, the one it uses for two stages): the high-gain modules (BRIT 90,
  HG SIX, both CASCADEs, CAL MODERN). At 4x, a high E aliased at -34 to -51 dB under its harmonics there;
  at 8x, -44 to -62 dB.
- **Normal rate:** the rest, which alias under -53 dB at 4x, as one Tube Lab stage does.

The whole plugin at a 128-sample buffer on a test rig, against the Tube Lab with Stage 2 on (42%):

| Module | Whole plugin |
|---|---|
| BRIT MV | 34% |
| CAL MODERN | 51% |
| HG SIX / CAL CASCADE | 60% |
| CAL CASCADE with **Economy** | 42% |

Economy halves the oversampling. A module swap (resetting six stages from rest) takes about 0.2 ms on
the audio thread.

## EQ and live spectrum (1.46.0)

Two EQs share one engine ([`ProEQ.h`](../NeuralAmpModeler/ProEQ.h)), one analyzer
([`Spectrum.h`](../NeuralAmpModeler/Spectrum.h)) and one graph control
([`EQControls.h`](../NeuralAmpModeler/EQControls.h)):

- **PRO EQ:** a block you place anywhere on the grid. Its popup shows the spectrum going into it (IN)
  and coming out (OUT).
- **Output EQ:** the last thing before Master Out and the limiter. The strip above the meters shows
  the final output's spectrum with the Output EQ's curve; click it for the full page.

**Where to watch it (1.48.0-1.50.0).**
- **The strip** above the meters. Its left column has three buttons:
  - **X** hides it; SPECTRUM brings it back.
  - **Arrow:** about three times taller, or back.
  - **Pop out:** its own window.
- **Popups leave room for it:**
  - Pedal popups sit above the strip, and it stays live while you turn their knobs.
  - The Amp, Tube Lab, CAB LAB and PRO EQ cards end above the strip. An expanded strip drops to its
    normal size while one of those is open.
- **The spectrum window:**
  - Drag the title bar to move it, and the bottom-right corner to resize it.
  - It sits above every popup (the Tube Lab and the Amp included) and above the meters, at 60 fps.
  - DOCK returns it to the strip; X hides it.
  - Its spot and size are remembered.
- **Settings:** SPECTRUM SHOW / HIDE, next to the colour themes.

**EQ.**
- **Bands:** 8, fixed in type: low cut (12 dB/oct, Q sets the resonance), low shelf, four bells, high
  shelf, high cut. Each has On, Freq (20 Hz-20 kHz), Gain (±18 dB) and Q (0.1-18).
- **Filters:** each band is an RBJ biquad (bilinear, prewarped), in transposed direct form II.
- **Gliding:** knob moves glide (a one-pole on log frequency, gain and log Q, ~20 ms). The
  coefficients are recomputed every 16 samples, so dragging a node doesn't zipper. A band switched
  off fades to flat (cuts slide out of the range) before it's bypassed.
- **Flat means bypassed:** with every band off, the EQ is out of the path entirely.
- **Display = audio:** the graph draws the response from the same coefficients the audio runs.
  Processed and drawn agree to 0.00 dB at every test frequency. Through the whole plugin, a +9 dB
  1 kHz bell measured +9.00 dB, and +0.7 dB two octaves away.

**Spectrum.**
- **Audio side:** a lock-free ring of the newest 16384 samples per tap (the channels averaged). The
  audio thread only writes samples and publishes the position: no locks, no allocation, 0.06% of a
  core for two taps.
- **Screen side:** 4-term Blackman-Harris windows and four FFT sizes (since 1.50.0): 8192 points
  (5.9 Hz bins at 48 kHz) below 120 Hz, then 4096 to 400 Hz, 2048 to 1.4 kHz, and 1024 above. Each
  size reads its newest N samples, and neighbouring sizes cross-fade over half an octave. So the highs
  react fast (a 3 kHz note shows within 10 ms; it was 73 ms with 8192 alone), and the lows keep their
  detail (80 Hz: 87 ms). Both taps go through one complex FFT per size, separated by symmetry. It is read on a 1/48-octave log axis: the
  strongest bin in each step, interpolated at the low end where bins are sparser than steps.
- **Accuracy:** a full-scale sine reads 0 dBFS, give or take the window's scalloping (≤0.8 dB
  between bins).
- **Ballistics:** instant rise, 30 dB/s fall, and a peak-hold line that falls 6 dB/s after 1 s.
- **Cost:** 0.4 ms per frame at ~30 fps, only while a view is showing.

**1.47.0 additions.**
- **Band types:** any band can be any type: Bell, Low shelf, High shelf, Low cut, High cut, Notch.
  These are the per-band Type and Slope parameters. Older states give each band its old type by
  position.
- **Cut slopes:** 12-48 dB/oct, as 1-4 cascaded Butterworth sections with
  Q_k = 1 / (2 cos((2k-1)pi / 4n)). The sharpest section carries the resonance (its Q scaled by
  Q / 0.707). Measured: 48.2 dB per octave.
- **Notch:** a 40 dB-deep peaking cut.
- **Type or slope changes:** the band glides to neutral in its old shape (no gain, or a cut slid out
  of range), swaps, clears its state, and glides in. On a held note the largest sample-to-sample
  second difference during a Bell-to-High-shelf swap was 1.27x the steady tone's: no click.
- **Trim:** an input gain before the bands, gliding like Output.
- **Band panel** (drawn by the graph control itself, so it follows whichever band is selected): band
  buttons, Type, Slope, ON, FLIP, FREQ / BOOST-CUT / Q dials, and -1 / +1 dB.
- **ANALYZER** turns a view's spectrum off. **FREEZE** holds it.
- **Taps keep-alive:** a view that shows a live spectrum calls `Tap::KeepAlive()` every frame, and the
  audio thread writes a tap only for half a second after the last call. A hidden, frozen or switched-off
  view therefore costs nothing on either side.
- **Colours:** the output spectrum is drawn as thin slices, each a vertical two-stop gradient in a
  colour taken from a log-frequency palette. NanoVG gradients have only two stops, hence the slices.

**Editing.**
- Drag a node: frequency and gain (cuts: frequency). Shift drags finely.
- Mouse wheel: Q.
- Double-click a node: on/off. Double-click empty space: the nearest band (in octaves) jumps there,
  switched on.
- Alt-click: reset. In iPlug2 a right-click on a parameter control opens the host's menu.
- Band panel (1.47.0): pick a band (1-8 or a node), then Type / Slope / ON / FLIP, the dials, and -1 / +1 dB.
- The IN / OUT (BEFORE EQ / OUTPUT) chips show or hide each spectrum.
- Every edit is a parameter: saved, automatable and MIDI-learnable. Older states load with both EQs
  flat.

## Themes (1.48.0)

Settings has a **THEME** row: six palette swatches, **DARK / LIGHT**, and **SPECTRUM: SHOW / HIDE**
(the strip above the meters; the X on the strip's left hides it too).

- **Graphite (1.95.0).** The dark mode is a neutral graphite with a faint (3%) tint of the theme colour,
  the chain, the meters and the AMP NEST each on a rounded card (`NAM_PANEL`) instead of the old line-art
  backdrop. The main page's buttons share one rounded style (`pillStyle`, filled with `NAM_SURFACE` and lit
  in the theme colour while pressed); GET CAPTURES stays filled in the theme colour. Pedals on the grid are
  cards with their full name: on a small chip the name sits over the picture's lower half, in two lines when
  needed, otherwise in a strip under it. The meters are LED segments drawn as one path per bar. Nothing
  moved or changed what it does, and none of it costs CPU while the page is idle.
- The theme colours live in `Colors.h` as run-time values (`NAM_THEMECOLOR` accent, `NAM_THEMEFONTCOLOR`
  text, `NAM_ONACCENT`, `NAM_BG`, `NAM_CARD`, `NAM_PANEL`, `NAM_SURFACE`, `NAM_INK`), set by
  `ApplyTheme(palette, light)`.
- Controls copy colours when they're created, so a change rebuilds the whole UI on the next idle tick
  (the same deferred relayout the AMP NEST toggle uses), with the IV styles rebuilt first
  (`_RebuildStyles`). Settings reopens after the rebuild so you can keep choosing.
- Light mode turns off iPlug2's label drop shadows, leaves out the dark line art, and puts a dark
  backing behind the white icons and the logo. The EQ graphs and meters stay dark.
- The strip's arrow (1.49.0) toggles a taller size (`spectrum_big=`). The strip is attached after the
  popup chrome, next to the meters, so it draws above a pedal's card. Pedal cards are lifted to end
  above it (`_LiftAboveStrip`), and the big cards hide it (`mSpecStripControls`).
- The spectrum window (1.50.0, `NAMSpectrumWindowControl` in EQControls.h) is a container holding a
  compact `NAMEqGraphControl` at 60 fps. It's attached after the meters, and its rect is saved as
  `float_x/y/w/h`. With it floating, the strip row is gone. Otherwise every popup card ends above the
  strip: pedals via `_LiftAboveStrip`, and the big cards above the strip's small size, which the strip
  drops to while they're open (`mSpecStripCtls` keeps both rects).
- The analyzer (1.50.0) is multi-resolution: FFT sizes 8192 / 4096 / 2048 / 1024, split at 120, 400 and
  1400 Hz with half-octave cross-fades, each reading its newest N samples.
- Stored in `%LOCALAPPDATA%\GriffinAmplification\ui.ini` (`theme=`, `light=`, `spectrum=`), shared by the
  app and the plug-in and kept out of presets.

## Audio buffer and your interface (1.51.0)

In the standalone app, Settings has an **AUDIO BUFFER** row:

- **Sizes:** 32, 48, 64, 96, 128, 192, 256, 384, 512, 1024 and 2048 samples. Click one and the audio
  restarts with it. Smaller feels tighter, and bigger is safer from dropouts. With the Tube Lab on, 64
  and below can drop out on a slower PC, so 128 is the usual choice.
- **DRIVER PANEL** opens your audio interface's own settings window: typically its sample rate,
  buffer size and clock source.
  With a non-ASIO driver it opens the Windows sound settings instead.
- **DEVICE...** opens the full audio Preferences: the interface, sample rate, input and output
  channels, and MIDI input. It's the same dialog as File > Preferences (Ctrl+,).
- The note under the row shows the size and how many milliseconds it adds each way. If your interface
  runs a different size from the one you picked (some only run the size set in their own panel), the
  note says so. The latency readout at the bottom of the main window always uses the real size.

**The app and the interface's panel stay in sync.** Change Buffer Size in the interface's panel and the
app restarts its audio at that size within about a second, and the row follows it. Pick a size in the
app and the interface's panel shows it too. Either way, the size is saved to `settings.ini`.

In a DAW the row only shows the DAW's buffer size: the DAW owns the audio device, so change it in the
DAW's audio settings.

How it works:

- `NAMBufferSizeControl` (NeuralAmpModelerControls.h) draws the row. A click only sets a pending flag
  (`mPendingBufferSize`, `mPendingDriverPanel`, `mPendingDevicePrefs`). `OnIdle` acts on it, outside
  the click handler, because restarting audio or opening a modal dialog from inside a control's
  callback isn't safe.
- The audio side is a local edit of iPlug2's standalone host (`IPlugAPP_host.h`,
  `IPlugAPP_dialog.cpp`): `SetBufferSize`, `GetStreamBufferSize` (the size the open stream actually
  got), `OpenDriverControlPanel` (`ASIOControlPanel()`), `OpenPreferencesDialog` (posts
  `ID_PREFERENCES` to the main window), and `RestartAudioIfDriverAsked`.
- Keeping the panel in sync: RtAudio ignored the ASIO driver's reset request. It now remembers it
  (`RtApiAsioConsumeResetRequest` in RtAudio.cpp). Once a second, `RestartAudioIfDriverAsked` also
  reads the driver's preferred size (`ASIOGetBufferSize`). After a reset request or a change in that
  size, it reopens the stream asking for size 0, which RtAudio takes as the driver's preferred size,
  and saves the result to the INI. Asking for the old size again would just reopen at the old size,
  since some drivers accept any size the app asks for.
- With some drivers, the first `ASIOControlPanel()` call only starts the driver's helper app. If the
  app is still the foreground window about 2 s later, DRIVER PANEL
  calls it once more.
- The Preferences dialog's buffer list (`kBufferSizeOptions`) gained 48 and 384 to match.

## Settings > DSP: EXTENDED DSP, CPU cores and the FX loop (1.81.0)

Settings has a **DSP** tab, between AUDIO and DISPLAY.

**EXTENDED DSP** (off by default) gives you more to build with:

- **A bigger grid: 6 rows by 20 columns** instead of 4 by 14. Turning it on asks first, with a warning:
  everything you add costs processing power, and without enough of it, audio dropouts and crashes become
  more likely. Raise the audio buffer if you hear dropouts.
- **CPU CORES** (1 to 4, 2 by default): parallel blocks processed at the same time on several cores.

A preset made with EXTENDED DSP on still plays in full with it off: the grid grows to show any block
placed outside 4 x 14.

**How the cores share the work.** Blocks in the same column only read the columns before them, and each
writes its own buffers, so they can run at the same time. When a column holds two or more heavy blocks
(AMP, the Tube Labs, the capture pedals, the cabs and CAB LAB, the reverbs, PITCH RACK, TAPE ECHO,
HI-GAIN PRE), the audio thread publishes the column's blocks as a batch of tasks and works through them
alongside the worker threads ([`DspThreadPool.h`](../NeuralAmpModeler/DspThreadPool.h)):

- A task is claimed with a compare-and-swap on a counter tagged with the batch's number, so a worker
  still finishing one batch can never take a task from the next. Nothing on the audio path allocates,
  locks or waits on the operating system; the audio thread only spins briefly for tasks a worker is
  already running.
- Only as many workers wake as the column has tasks beyond the audio thread's own. They run at the
  audio thread's scheduling class ("Pro Audio"), flush denormals like it, spin for about 150
  microseconds after a batch (the next column's usually follows), and then sleep.
- Each worker has its own scratch buffers for the On-switch fades, and TUBE LAB and TUBE LAB 2 have their
  own capture buffers. A column that holds REAL FEEL or the FX loop, or both AMP and TUBE LAB (which
  share the AMP block's capture in AMP Capture mode), runs serially.
- The output is bit-identical to running the blocks one after another.

Measured offline at 64-sample blocks: two Tube Labs in parallel went from 14.4% of real time on one core
to about 10% on two; a rig with two reverbs in parallel from 11.8% to 9.2%. More than two cores didn't
help on the test machine, where a third and fourth worker shared physical cores with the
audio thread.

**LOOP SEND / LOOP RETURN** (standalone app) put the FX loop's two blocks on your interface. Each is a
stereo pair of channels, or OFF:

- **LOOP SEND**: the outputs LOOP OUT plays on. Cable them to your pedals, a rack unit or another amp.
- **LOOP RETURN**: the inputs LOOP IN listens to. With Mix at 100% the return replaces the signal at LOOP
  IN; lower blends the signal arriving at LOOP IN back in.
- The note under each row says what it's doing, or that the interface doesn't have that pair, or that it
  clashes with the main outputs or the guitar input.
- The trip through the hardware adds the interface's input and output latency to the loop's path, so a
  Mix below 100% can sound slightly phasey, as with a hardware loop's mix knob.

In a DAW the plug-in uses its aux bus for the loop instead, as before.

How it works: RtAudio opens one contiguous run of channels per direction, so the app's host (a local
edit of iPlug2's `IPlugAPP_host`) opens the run that covers both the main and the loop channels. The
audio callback finds the main channels and the loop's by their offsets in it, silences the rest of the
run, and hands the loop's to the plug-in through `IPlugAPP::mAppLoopIn` / `mAppLoopOut`. The choices are
saved in `settings.ini` as `loop_in` and `loop_out` (the first channel of the pair, 0 = off), and
EXTENDED DSP and CPU CORES in `ui.ini` as `extended_dsp` and `dsp_cores`.

**AVX2.** Since 1.81.0 the 64-bit app and plug-in are compiled for AVX2 + FMA (`common-win.props`).
Standard WaveNet captures run about 1.7x faster than with the default x64 build (SSE2), but not
everything gains: Measured on the whole plugin at 64-sample blocks: a rig with a standard (A1) WaveNet capture went from 23% to 18% of real time; a rig with an A2 capture (whose layers already had a run-time AVX2 kernel) and the Tube Lab got 3-5% heavier (9.5% -> 9.8%, one Tube Lab 8.4% -> 8.9%), because the Tube Lab's solver doesn't gain from AVX2. Every block's
output is the same as before to rounding (-130 dB), except PITCH RACK's Smart splice, which picks its
splice points by matching the waveform, so a rounding-sized change moves them: the waveform differs, the
sound doesn't. It needs a CPU with AVX2 (most from 2013 on). Since 1.83.0 the Windows release also has a
Compatible build for CPUs without it (see [Building](#building)).

## LOW GPU and live cables (1.79.0, 1.80.0)

**LOW GPU** (Settings > Display, off by default). Every repaint composites the whole window, so what
costs graphics power is how often something asks to repaint, not how much of the window it covers. With
LOW GPU on, the controls that animate by themselves (the live spectrum strip, the EQ analyzers and the
IN/OUT meters) repaint at most 12 times a second, all on one shared clock so they share frames
([`UiPerf.h`](../NeuralAmpModeler/UiPerf.h)), and the analyzers stop after 1.5 s of quiet. Knobs, clicks
and popups still move at the full frame rate.

**Live cables.** The audio thread keeps each block's output peak, and a cable on the live path (IN to
OUT) brightens and thickens with it as you play: full at 0 dBFS, at rest below -60 dBFS, falling back
over about 0.6 s. It's one line, showing the louder side for a stereo cable (1.82.0; 1.80.0 drew a
stereo cable as two lines). The grid repaints only while a level is moving, and with LOW GPU on, on its
12 fps clock.

## CAB LAB

[`CabLab.h`](../NeuralAmpModeler/CabLab.h): a speaker cab, two close mics and a room, mono in and stereo out.

- **Speaker:** 6 modeled cab/speaker types. Each is a set of RBJ biquads (cab resonance, presence
  peaks, HF roll-off) shaped after the manufacturer's published response chart. Alternatively, load
  your own IR.
- **Mics:** each mic type is a filter set approximating its published response. The placement
  physics is modeled directly:
  - **Distance** is a real delay, `d / 343 m/s`, and the level falls off with distance. Two mics at
    different distances therefore comb-filter like real ones. For example, two dynamics at 2.5 cm and 30 cm
    notch near 660 Hz, and flipping one turns the notch into a +7 dB peak.
  - **Proximity effect** is a bass boost that grows as the mic gets closer. It is stronger for
    figure-8 mics (the ribbon) than for cardioids.
  - **Position** runs from the bright dust cap to the darker cone edge. Position matters less at a
    distance, because a farther mic hears more of the whole cone.
- **Room:** a stereo room pair with predelay, early reflections and a diffuse tail. **Size** sets the
  decay from about 0.15 to 0.6 s.

The speaker and mic curves approximate spec charts and are not measurements. The placement physics
(delays, fall-off, proximity, phase) is real.

### SPEAKER LAB: cabs and mics in 3D (1.59.0)

CAB LAB opens on the SPEAKER LAB when its 3D mode is on; with 3D off it opens the classic card, whose
**SPEAKER LAB** button switches 3D on (presets from before it stay in the classic mode above,
bit-identical). The page's **CAB LAB** button goes back to the classic card (3D off); its X closes both.

- **Cab formats:** 4x12 (closed back), 2x12, 1x12 and 4x10 (open back). Each has its cones where
  they really sit (a 4x12's at ±16.5 cm), its cone radius (12": 0.12 m, 10": 0.10 m) and its dust
  caps 2-2.5 cm behind the grille. A mild cabinet character goes on top of the speaker voicing: the
  closed back's low resonance, an open back's lighter lows. A new **4x10 Glassy** voicing is
  added.
- **Mics:** up to four, each placed in X / Y (cm across the baffle from its centre) and Z (cm out
  from the grille). There are ten types: the six before, plus Flat Dynamic, Bright Dynamic, Tight Ribbon and Large Condenser. Each
  mic hears every cone separately. For a cone at `(cx, cy)`, with sideways offset `r` and
  `z' = z + recess`:
  - **Distance** `d = √(r² + z'²)`: the arrival is delayed by `d / 343 m/s`.
  - **Level:** the on-axis pressure of a vibrating piston, `(√(d² + a²) − d)`. It's flat within the
    cone's radius and falls 6 dB per doubling past it. It's normalized to 1 at 5 cm for any cone
    size, so a close mic hears its own cone about 15 dB over the next.
  - **Where it points on the cone:** `s = r / √(r² + (z' + a)²)`. That's 0 on the dust cap and about
    0.7 at the edge up close, and the sine of the off-axis angle far away. It sets a treble shelf
    `2 − 15.5·s` dB above 2.5 kHz (one-pole split): the bright cap, the darker edge, beaming off
    axis.
  - **The mic's polar pattern**, aimed at the baffle: `A + (1 − A)·cos φ` (cardioid 0.5,
    supercardioid 0.37, hypercardioid 0.25, figure-8 0). Off-axis treble loss of 2-6 dB at 90°
    (most for dynamics) is added to the shelf.
  - **Proximity effect** comes from the nearest cone, as in the classic mode.
  - **Mismatched cones:** they differ slightly in level and time (±30 µs), as real speakers do.

  So a mic between two cones comb-filters: a dynamic between a 4x12's top cones, 10 cm out, has
  notches near 3-6 kHz. Two mics at different distances phase-cancel like real ones.
- **Gliding:** placement is recomputed every 32 samples and ramped (delay, level, shelf), so dragging
  a mic doesn't zipper: what's left is -62 dB under the signal. One power-of-two delay line feeds
  every read.
- **CPU:** 2.2% of a core with two mics on a 4x12, 2.8% with four; mics that are off cost nothing.
- **The page:**
  - FRONT (drag X / Y, wheel for Z)
  - SIDE (Z on a square-root axis, so the first centimetres get room)
  - 3D (perspective, orbit, with path lines from each mic to each cone)
  - RESPONSE (each mic and the sum)
  - a readout of the selected mic's distance, angle, delay, level and treble from each cone

  The plot is the same math evaluated as complex transfer functions: `Σ_k g_k·(LP + s_k·(1 − LP))·e^(−jωτ_k)`
  through the mic's biquads, the proximity shelf and the speaker. It matches the audio's impulse
  response to a median 0.02 dB (it differs only above about 8 kHz in comb-filtered spots, where the
  audio's linear-interpolated delays are a little darker). The views redraw only when something
  changes.

### Dual cabs (1.61.0)

**Cabs: Single / Dual** puts a second cab beside the first.
- **Cab 2** has its own size, speaker voicing and source: the model, or **its own IR** (saved by
  path in `###CabLabIR2V1###`).
- **Mics:** each mic is on one cab (its Cab field), placed in that cab's coordinates. Moving a mic to
  the other cab keeps its spot on the matching cone. Pans stay per mic.
- **Signal:** the same signal feeds both cabs; each has its own speaker filter, character and delay
  line.
- **Colours:** cab 1 is gold and cab 2 is teal throughout: tabs, badges, the size row and the 3D
  view, which stands both side by side at their real sizes.
- **Switching to Dual** turns a mic on for cab 2 if none is.
- **The RESPONSE plot** follows the selected cab, with both together dashed.

## GATE and PRO COMP (1.52.0)

Two blocks in the AMP NEST pedal list (at the end), placed on the grid like any pedal.
([`Dynamics.h`](../NeuralAmpModeler/Dynamics.h))

**GATE** is a full noise gate:

| Control | What it does |
| --- | --- |
| Threshold | Opens when what it hears goes above this (dBFS) |
| Close | How far under the threshold it waits before closing (hysteresis, 0-20 dB, default 6) |
| Attack | How fast it opens (0.05-50 ms, default 0.5) |
| Hold | How long it stays open after the level drops under the close point (0-500 ms, default 60) |
| Release | How long it takes to close all the way (5-2000 ms, default 150) |
| Range | How far it turns down when closed: -90 is silent, -20 just lowers the hiss |
| Key HPF | A high-pass on what it listens to, for hum and rumble (20 Hz = off); the sound isn't filtered |
| Key Input | On (default): it listens to your clean guitar, wherever it sits. Off: to its own input |

**Key Input is what makes it solid.** After a high-gain amp, a gate listening to its own input has to
sit above the amp's hiss, and the amp keeps a dying note loud, so the gate cuts in late and chatters
on the tail. With Key Input on, the GATE goes after the AMP or Tube Lab but listens to the clean
signal after Master In: your picking opens and closes it, and the amp's noise can't hold it open.
This is how tracking hardware gates are used.

To set it up:

1. Place the GATE after your amp (or last before the cab).
2. Mute the strings and watch the KEY meter.
3. Set Threshold a few dB above the bar, under your softest notes.

The bright marker on the meter is the threshold and the dim one is the close point. The pill next to it
shows OPEN or CLOSED and how far the gate is turning down.

How it works: the detector is a peak follower on the key (the louder channel), rising in 0.3 ms (a lone
noise spike doesn't trip it) and falling over 10 ms (it doesn't drop out between the peaks of a low E).
Above the threshold the gate opens and the hold timer refills. Only after the level stays under the
close point for the whole Hold does it start closing. Opening is a linear ramp in amplitude over
Attack (no click); closing is a straight line in dB down to Range over Release. The key is a copy of
the input taken at the top of each block, because blocks before the GATE may process the input in
place. It isn't delayed to line up with the blocks before the GATE, so with a Tube Lab in front (about
1 ms of latency) the gate opens and closes that much early: an extra bit of lookahead on the pick,
covered by Hold at the end of a note.

**PRO COMP** is a studio compressor:

| Control | What it does |
| --- | --- |
| Threshold | Level (dBFS) above which it compresses (-60 to 0, default -24) |
| Ratio | 1:1 to 20:1; 20 is Limit (infinite ratio) |
| Attack | 0.05-100 ms (default 5). 10-30 ms lets the pick snap through, then holds the note |
| Release | 5-2000 ms (default 120) |
| Knee | 0 (hard) to 24 dB (soft), default 6 |
| Makeup | Output gain, -12 to +24 dB |
| Auto Gain | Adds back what a -12 dBFS peak loses, so Threshold and Ratio don't change the loudness much |
| Mix | Dry to compressed: 30-60% is parallel (New York) compression |
| Style | Clean, Opto or FET (below) |
| SC HPF | A high-pass on what it listens to (20 Hz = off): 80-150 Hz stops low notes pumping everything |

- **Clean:** a feed-forward VCA-style compressor with peak detection. The static curve is the standard
  soft-knee one, and the gain change is smoothed with separate attack and release (a "smooth
  branching" detector), so it's transparent and predictable.
- **Opto:** RMS detection over about 10 ms. Like an LA-2A's light cell, it remembers how hard it's
  been working (a follower rising over 2 s, falling over 5 s), and its release slows by up to 5x after
  heavy squeezing: fast on short peaks, slow and smooth on sustained compression. The knee is at
  least 6 dB.
- **FET:** fast like an 1176, and as it compresses it adds a soft clip whose drive grows with the gain
  reduction (up to 1.6x at 20 dB). It's clean at low levels; at heavy compression the 3rd harmonic is
  at about -36 dB, against -66 dB for Clean.
- Meters: IN with the threshold marked, GR from 0 to 24 dB (ticks at 3, 6, 12 and 18) and OUT.

Both blocks are stereo-linked (one detector on the louder channel, one gain for both) and add no
latency. Each uses under 0.5% of a core at 48 kHz. Their meters read atomics the audio thread fills
with the peak since the last UI frame, so a short hit always shows. The params are at the end of the
enum (`kGateActive`..`kSCompScHpf`, then `kGridCell41/42`), saved by name, and states from before
1.52.0 load with both blocks off the grid. The AMP block's built-in Gate (the original one-knob gate) and
the original COMP pedals are unchanged.

## TRACK GATE, delays and spring reverb (1.66.0)

Five pedals in `MorePedals.h`, each after a classic pedal's behaviour (not its circuit). They open
in the wide pedal popup, ring out when switched off (except the gate), and cost nothing off the grid.

**TRACK GATE.** A peak detector (instant attack, 10 ms decay) in dB, with 4 dB of hysteresis and a
Hold count. Closed, the target gain is a downward expander,
`max(Range, min(0, (env - threshold) * (Ratio - 1)))` dB, and the gain glides there in dB. The models
differ in the release:

- **Classic**: the Release knob, 5 ms to 1.5 s (`0.005 * 300^knob`).
- **Tracking**: the release follows the note. The detector's slope (dB/s, smoothed over 50 ms) is
  how fast the note is dying. The release time is `clamp(40 / rate, 25 ms, 2 s)`, times
  `0.5 + 2.5 * knob`. Before that factor, a note fading at 20 dB/s closes over 2 s, and a palm-muted stop at 800 dB/s closes
  in 50 ms.
- **Smart**: like Tracking, but only the noisy band is gated. The signal is split with two
  complementary one-poles (250 Hz and 3 kHz), so `low + mid + high` is exactly the input. Hiss gates
  `high`, Mid gates `mid + high`, Full gates everything.

Key In listens to the clean input (the same copy GATE uses).

**DIGI DELAY.** A Hermite-interpolated delay line with a one-pole in the repeats: 7 kHz, or 2.8 kHz
with a `tanh` in the loop for Warm. Mod adds a 0.6 Hz, 1.5 ms sweep, a quarter cycle apart between L
and R. Reverse reads at `T + 2p` behind the write point, where p counts 0..T-1 in each window, so the
window plays backwards, with 10 ms fades at its ends. A time change crossfades between the old and new
read points over 30 ms.

**ANALOG DLY.** The bucket-brigade chip's bandwidth falls as its clock slows for longer delays:
`clamp(2400 * (300 / T)^0.45, 1500, 6500)` Hz, two poles. The loop is `tanh(1.4 * (x + regen * wet)) / 1.4`
with regen up to 1.12, so past about 9 the loop gain is over 1 and it oscillates at a bounded level.
Time glides over 80 ms (the swoop). Mod moves the delay by `width * 0.4%` of the time.

**TAPE ECHO.** One tape loop per channel, read by three heads at 1, 2 and 3 times head 1's delay
(`300 - 230 * rate` ms). The tape's bandwidth is `3.2 + 4.5 * rate` kHz (two poles), and recording
goes through `tanh(k * x) / k` with `k = 1 + 3 * saturate`. Wow and flutter are uniform noise through
two one-poles each (0.8 Hz and 12 Hz), scaled to unit size: up to 1.5 ms of drift and 0.08 ms of
flutter. Several heads at once are scaled by `1 / sqrt(heads)`. The built-in spring is SPRING VERB's
tank at Dwell 3.5 and a 2 s decay.

**SPRING VERB.** Per side, two springs (loops of 33 and 41 ms on the left, 37 and 45.5 ms on the
right). Each spring is a delay loop with 24 first-order allpasses (`a` 0.62 to 0.68), a one-pole
low-pass (2.5-7 kHz, Tone) and a 180 Hz high-pass inside it. The allpasses delay low frequencies
more than high ones, which is the spring's dispersion: an impulse comes back as a falling chirp each
round trip. The loop gain gives an RT60 of `1 + 3 * decay` seconds. Dwell is the drive into the
transducer: gain `0.6 + 6 * dwell^2`, rolled off at 5 kHz, then `tanh`. The springs' read points wobble
by 3 samples at 0.9 Hz.

## PITCH RACK (1.76.0)

A dual-voice studio pitch shifter ([`PitchRack.h`](../NeuralAmpModeler/PitchRack.h)), modelled on how the
late-80s rack shifters worked rather than on any one unit. It opens in the big two-row card.

- **Two voices,** A (left) and B (right), each a pitch shifter followed by its own delay and feedback.
  The feedback goes back into the voice's shifter, so every repeat is shifted again: a fifth climbs in
  fifths, an octave in octaves.
- **The shifter** is the splicing kind: two read taps sweep through a short memory at the new speed and
  crossfade with `sin^2` windows (which sum to one).
- **Splice (1.78.0):** **Smart** places each new splice where the waveform best lines up with what's
  playing (normalised correlation over one guitar period), so the splices don't beat against the note.
  **Vintage** is the earliest shifters' fixed form: each tap sweeps through a fixed window and wraps
  around, unaligned. On small detunes the two taps' comb filter sweeps slowly, which gives the warble:
  about 1.1 dB of level movement on a held note, against 0.14 dB with Smart. Changing it crossfades.
- **The wet path** has the bandwidth of the converters of the time (15 kHz, steep), and Hi Cut below that.

Modes:

- **Micro:** voice A up by Fine cents and B down by the same, after short delays: the stereo detune
  thickener (about 9 cents and 10-20 ms).
- **Dual:** each voice shifted by its own semitones (up to two octaves either way); Fine spreads them.
- **Diatonic:** each voice a scale interval (a 3rd, a 5th...) above or below the note you play, in
  **Key** and **Scale** (Major, Minor, Dorian, Phrygian, Lydian, Mixolydian, Harmonic Minor), so the
  harmony stays in the key. The note tracker runs YIN on a band-limited copy decimated to about 12 kHz,
  every 4 ms; a new note counts only when it's read twice in a row, and on chords it can't read it holds
  the last one.
- **Reverse:** each voice plays its last window (Delay A / Delay B long) backwards, shifted; with
  Feedback the reversed, pitched repeats cascade.

The output is always stereo; Width sets how far apart A and B are, and Mix at 50% has dry and wet both at
full level. It comes with 18 presets.

## BEND, PITCH SHIFT, DUAL DELAY and AMBIENT DLY (1.84.0)

Four pedals in [`PitchDelayPedals.h`](../NeuralAmpModeler/PitchDelayPedals.h). Each opens in the big two-row
card. The shifters are PITCH RACK's Smart splicing kind (two `sin^2`-windowed read taps, each new splice
placed where the waveform best lines up).

- **BEND** is an expression-pedal pitch shifter. **Position** (heel 0% to toe 100%) sweeps the pitch
  between the mode's heel and toe intervals, linear in semitones. To play it with your foot, click
  **MIDI**, click the Position knob, then move your expression pedal (see [MIDI control](#midi-control)).
  No expression pedal? MIDI-learn **Ramp** to a footswitch: on, the pitch rises to the toe over **Rise**;
  off, it falls back. **Glide** smooths the pedal's steps. Modes:
  - *Bend* (your note is replaced): Up 2 Oct, Up Oct, Up 5th, Up 4th, Down 2nd, Down 4th, Down 5th, Down
    Oct, Down 2 Oct, Dive Bomb (three octaves down).
  - *Harmony* (your note plus a harmony that moves from the first interval to the second): Oct Dn/Up,
    5th/6th, 4th/5th, 3rds (minor to major), 2nd/3rd, Dn 4th/3rd, Dn 5th/4th.
  - *Detune*: your note doubled a few cents up (**Detune**).
  - *Custom*: your own **Heel** and **Toe** (-36 to +24 semitones) and **Dry** level.

  Going up, a splicing shifter has to read behind the input by (ratio - 1) x grain, so BEND shortens its
  grains as it goes up (10-45 ms) and starts each tap far enough back for where the pedal is heading. That
  keeps the lag to about 20-30 ms at an octave or two up.
- **PITCH SHIFT** is a fixed polyphonic shifter: **Voice A** and **Voice B** (+-2 octaves, their own
  **Level**s, **Detune** tunes A up and B down), **Dry**, **Window** (Smooth: long grains, cleanest on chords
  and low notes; Fast: less lag), **Tone** and **Width**. At Width 0 a voice is at unity on both sides, so a
  drop tuning or capo (Dry 0) comes out at the level it went in. **PRESETS** has 13 starting points (octaver,
  sub octaves, bass, drop half step / whole step / 4th, capo, twelve string, fifths, doubler).
- **DUAL DELAY**: **Ping-Pong** (left at Time L, right at twice that, left again, each bounce one Feedback
  step down), **Dual** (a left delay at Time L and a right one at Time R, each fed by its own side) and
  **Multi-Tap** (four taps at a **Pattern**'s beats of Time L, alternating left and right, the last one fed
  back: Quarters, Dotted 8ths, Triplets, Gallop, Swing). Tone darkens each repeat, Mod chorus-wobbles them,
  Width folds them toward the middle.
- **AMBIENT DLY**: **Reverse** (each window of Time played backwards; with Feedback each repeat turns around
  again), **Shimmer** (the feedback path is pitch-shifted by **Pitch**, so each repeat climbs), **Rev Shimmer**
  and **Echo**. **Diffuse** runs the feedback through four allpasses (a wash), the right side runs 5% longer
  and the sides cross-feed a little (width). **Swell** fades each new note in like a volume pedal (30 ms to
  2.4 s): a new pick is a fast rise well above the recent level; between notes it closes so the next pick
  starts from silence (a pick over a still-ringing note dips out over 2 ms first).

**Duck** (both delays) lowers the repeats by up to 30 dB while you play and brings them back over about
350 ms as the note dies. **Lo-Fi** (both delays) holds samples (24 kHz down to about 3.6 kHz), quantises
(12 down to 3 bits) and narrows the band. Duck, Swell and Lo-Fi's bits are relative to a peak follower of
your input (your hardest recent pick), not fixed levels, so they behave the same on a quiet or a hot input.
Both delays follow tap tempo by their **Tap** division (DUAL DELAY's Time L).

## More copies: WAH, PRO EQ and the delays (1.82.0)

**WAH, PRO EQ, DIGI DELAY, ANALOG DLY and TAPE ECHO** come in three copies each (WAH 2, WAH 3, PRO EQ
2...), handed out by the AMP NEST like the other effects' copies. Each copy has its own knobs and popup
(PRO EQ's with its own spectrum), its own DSP object, and the delays' copies follow tap tempo by their
own Tap division. A copy's output is bit-identical to its original's with the same settings.

How it works: see [Three of nearly every pedal](#three-of-nearly-every-pedal-1960).

## Second copies of fifteen more pedals (1.93.0)

**GATE, TRACK GATE, PRO COMP, FLANGER, PHASER, FLANGE DBL, SKY VERB, SPRING VERB, TIGHT DRIVE, HI-GAIN
PRE, PITCH SHIFT, DUAL DELAY, AMBIENT DLY, VOLUME and BEND** come twice: put one on the grid and the
PEDALS drawer offers the second ("GATE 2"). Each copy has its own knobs, popup and meters, PITCH SHIFT 2
its own presets, DUAL DELAY 2 and AMBIENT DLY 2 their own Tap division, GATE 2 and TRACK GATE 2 their own
Key Input. Copies are bit-identical to their originals with the same settings, and cost nothing until
placed and switched on.

1.96.0 added a third of each, below.

## Three of nearly every pedal (1.96.0)

The fifteen pedals above get a third copy ("GATE 3"), and **PITCH RACK, FUZZ, VIBE, ROTARY and FREEZE** a second and
a third. With the older copies, every effect pedal on the grid except LOOPER, REAL FEEL and the capture pedals comes
three times. PITCH RACK's copies have their own presets, and each FREEZE copy its own Hold. A copy switched off rings
out as its original does.

How it works: a copy is a grid id of its own, and the ids come in runs, one per version that added some
(`chaingrid::kCopyRuns`: ids 50-59, 65-79, 85-99 and 100-109), so older ids never move. `PedalCopyId(type, copy)`,
`PedalType(id)` and `PedalCopy(id)` convert between the two. A copy's params are copies of its original's, in the
spans listed in `kCopySpans` (On, Engaged, the knobs and the Tap division), made with `IParam::Init` and named after
the original's with " 2" or " 3" (`Wah Position 2`). `CopyParam(id, p)` is copy `id`'s version of the original's param
`p`. The audio case and the popup are the original's, reading params through `CopyParam`, and each copy has its own
DSP object (`mGateCopy[0]` is GATE 2).

A block's cables are a set of ids, saved as three params of 52 bits each (`GridIn<id>`, `GridInHi<id>` and, since
1.96.0, `GridInTop<id>`): room for 156 ids. Older states have no third word and load it as empty.

## LOOPER (1.94.0)

A phrase looper ([`LooperPedal.h`](../NeuralAmpModeler/LooperPedal.h)) that records up to **60 seconds**
(6 in 1.94.0) and goes anywhere on the grid. Find it in the PEDALS drawer and drop it in.

- **After the CAB** it loops your finished tone, so you can change presets, amps or pedals and play over it.
- **Before the AMP** it loops the dry guitar: the amp and everything after it process the loop along with
  what you play, so changing the amp changes the loop too.

**Footswitches.** Its popup has four, and each can be MIDI-learned (click **MIDI**, click the switch, press
your footswitch; leave its action on **TOGGLE**, see [MIDI control](#midi-control)):

| Switch | Empty | Recording | Playing | Overdubbing | Stopped |
|---|---|---|---|---|---|
| **REC / PLAY** | record | close the loop and play it | overdub | back to playing | play from the top |
| **STOP** | - | close the loop and stop | stop (fades out) | stop | play from the top |
| **UNDO** | - | - | take back the last overdub (press again to redo it) | end the overdub and take it back | take back the last overdub |
| **CLEAR** | - | erase | erase | erase | erase |

Recording stops by itself at 60 seconds and the loop starts playing. A loop shorter than 0.1 s is taken as
a mistake and cleared.

**Knobs.** **Level** (-30 to +6 dB) is the loop's playback level. **Feedback** (0-100%) is how much of the
loop each overdub pass keeps: 100% stacks layers, lower fades the older ones, 0% replaces the loop with
what you play. The **On** switch fades the loop out and back in without losing its place; switching off
while recording closes the loop, and ends an overdub.

**Display.** It shows the state (EMPTY, REC, PLAY, DUB, STOPPED or OFF), the time (while recording, how much
of the 60 s is used; while playing, where the loop is out of its length), whether UNDO or REDO is ready, and
the loop's position on a scale with a tick every 5 seconds.

**Mind the gates before the AMP.** GATE's **Key Input** and the AMP's noise gate listen to your live
guitar, so when you stop playing they close on the loop too. Put the LOOPER after them, or switch Key
Input off.

How it works:

- **Output = input + Level x loop.** Your live playing passes through untouched.
- **No clicks.** Every start, stop, overdub punch in/out and undo is faded over 5 ms, and the loop's seam is
  crossfaded with what you played just after closing it.
- **Memory** is set aside once, when audio starts (never on the audio thread): two stereo float buffers of
  60 s, the loop and its undo copy, 46 MB at 48 kHz. A buffer size change or audio restart keeps the loop; a
  new sample rate clears it. The loop isn't saved with presets or sessions.
- **CPU.** Playing or overdubbing is a read and a multiply-add per sample, well under 1% of a core; an empty
  or stopped looper costs almost nothing.
- **Presses.** Each footswitch is a toggle param (`LooperRecPlay`, `LooperStop`, `LooperUndo`,
  `LooperClear`), and every change of one, from a click or a MIDI message, is one press. The presses are
  read at the top of each audio block. Loading a preset or session never presses a footswitch, and with the
  LOOPER off the grid nothing is pressed. It is grid id 80 (`chaingrid::kLooper`); older presets and
  sessions load and sound exactly as before.

## TUBE LAB 2: dual amps (1.67.0)

TUBE LAB 2 is a second Tube Lab: its own `tube::TubeStage` pair (`mTubeStage2`) and its own capture
(`mLab2Model`, staged like the NAM pedals' captures). Its params are a copy of every Tube Lab sound
param, `kLab2First + i` for `kTubeLabParams[i]`, made with `IParam::Init` so the ranges, defaults and
display texts match. `LabParam(lab, p)` gives lab 0's or lab 1's copy of `p`, and
`_ReadTubeParams(lab)` reads either lab. The audio case is shared: `lab` picks the params, stages,
output buffers, capture and power-tube replace requests.

The UI is shared too. The popup, the debug page and the chassis page are built once, for TUBE LAB.
Opening TUBE LAB 2 calls `_SetUiLab(1)`, which re-binds every control on a `kTubeLabParams` param to
lab 1's copy (`SetParamIdx`, then its value). The functions that read Tube Lab params for the UI (the
greying rules, presets, the curve, the debug readout, the chassis view) go through `_TP(p)`,
`LabParam(mUiLab, p)`. The few controls only one lab has (`mLabOnly`) show for it alone: TUBE LAB's
AMP Capture switch, and TUBE LAB 2's Capture switch, LOAD CAPTURE and file name. The audio thread
attaches the probe to, and reports the chassis readings from, the lab in `mUiLabAudio`. REAL FEEL's
controls stay TUBE LAB's.

## OUTPUT page: limiter and stereo width (1.58.0)

Open it with **OUTPUT** under Master Out, OUT on the grid, or a click on the OUT meter.

- **Limiter** ([`OutputLimiter.h`](../NeuralAmpModeler/OutputLimiter.h)): the lookahead limiter described
  below, now with a **Ceiling** (-12 to -1 dBFS; its required gain is `ceiling / peak`) and a
  **Release** (5-500 ms, the one-pole's time constant). There's a gain-reduction meter (the most
  reduction in each block, falling instantly and recovering over about 0.3 s). Checked: Master Out
  +12 dB at Ceilings of -1, -6 and -12 dBFS gives peaks of exactly -1.00, -6.00 and -12.00.
- **Width and Widen** ([`StereoWidth.h`](../NeuralAmpModeler/StereoWidth.h)): mid/side on the output,
  after the Output EQ and before Master Out, with `M = (L + R)/2` and `S = (L − R)/2`.
  - **Width** scales the side: `S' = W·(S + c)`. 0% is mono (it replaces 1.55.0's Mono switch, and a
    preset saved with Mono on loads as 0%); 200% doubles it.
  - **Widen** adds a copy of the middle to the side: `c = 0.7·Widen·HP₂₅₀(M delayed 11 ms)`, so
    `L = M + S'` and `R = M − S'`. Each side gets complementary combs, which sounds wide. The bass
    stays centred (the high-pass). The mono sum `(L + R)/2 = M` is exactly unchanged (tested to
    1e-17), unlike a Haas delay.
  - There's a correlation meter `Σ L·R / √(Σ L² · Σ R²)`; on the test chain, Widen 100% takes it
    from +0.36 to +0.07.
  - At 100% / 0% it's skipped.

## FUZZ, VIBE, ROTARY and FREEZE (1.95.0)

Four pedals in [`ClassicPedals.h`](../NeuralAmpModeler/ClassicPedals.h), each modelled on how that kind of
pedal behaves rather than on any one circuit. Find them in the PEDALS drawer and drop them anywhere on the
grid (grid ids 81-84). Like every pedal, they cost nothing until placed and switched on, and old presets
load and sound exactly as before.

**FUZZ.** Two transistor-style clipping stages and a starve control.

| Knob | Range | What it does |
|---|---|---|
| **Mode** | Warm / Hard / Octave | Warm is round and thick and cleans up when you play softly or roll your guitar's volume back. Hard is brighter, flatter and more compressed. Octave rectifies the signal between the stages, which adds an octave up (strongest on single notes high on the neck, with Tone up). |
| **Fuzz** | 0-10 (18 to 60 dB of gain) | Low is a gritty overdrive, high sustains forever. |
| **Tone** | 0-10 | Dark to bright; the mids dip in the middle of its travel. |
| **Bias** | 0-10 | 10 is fully fed. Turning it down starves the circuit: the ends of notes sputter and break up, the attack squashes and the clipping gets lopsided, like a dying battery. |
| **Volume** | -30 to +20 dB | Output level. |

The clipping runs at twice the sample rate (a polyphase allpass halfband up and down) with
antiderivative anti-aliasing on each stage, so full gain stays free of digital grit, with no added latency.

**VIBE.** Four light-driven phase stages with uneven sweep ranges. The lamp glows up faster than it cools,
which makes the sweep lopsided and throbbing. **Mode** Chorus (with the dry signal) or Vibrato (only the
shifted signal, a pitch wobble), **Speed** 0.2-10 Hz, **Intensity** (how far it sweeps) and **Volume**
(-20 to +12 dB). Map Speed to an expression pedal to ramp it.

**ROTARY.** A rotating speaker: a horn and a drum, each with its own Doppler shift, loudness swing and spin-up
time, heard by two mics in stereo.

- **Fast** switches the rotors between slow and fast; map it to a footswitch with MIDI learn. The light horn
  spins up in about a second, the heavy drum takes several. **Brake** stops both, wherever they point.
- **Ramp** (0-10) is how long the rotors take to change speed. **Drive** (0-10) overdrives the speaker's amp
  before the rotors. **Balance** (0-10) is drum (lows) against horn (highs). **Width** (0-100%) is how far apart
  the mics are; 0 is mono. **Mix** (0-100%) is dry to rotary.

**FREEZE.** Holds what you just played as an endless, even drone (overlapping grains from a half-second
snapshot) to play over.

- **Hold** on takes the snapshot; off lets the drone fade over **Fall** (0.05-20 s). **Rise** (0.01-8 s) is how
  quickly it comes in. Map Hold to a footswitch with MIDI learn.
- **Stack** off replaces the drone on each new Hold; on layers it over the one already playing (older layers
  get a little quieter each time).
- **Tone** (0-10) darkens the drone, **Level** (-30 to +12 dB) sets it, and **Dry** (0-100%) sets your live
  playing. Switching the pedal off fades the drone out smoothly.

## CIRCUIT DRIVE (1.95.0)

A capture is an amp at one setting: its gain staging is baked in, so a Gain knob in front of it on its own can
only turn the level up or down. A MODULAR chassis module knows what its knobs really do on the way to the tube
that clips first. **CIRCUIT DRIVE** ([`CircuitDrive.h`](../NeuralAmpModeler/CircuitDrive.h)) lets the
module supply that part of the amp, and the capture play the rest.

**Using it.** In the AMP popup's top row, set **ENGINE** to HYBRID and **PLACEMENT** to PREAMP, put the lab
on the **MODULAR** chassis, and switch **KNOB / CIRCUIT** to CIRCUIT. (The switch is greyed out otherwise.)
Now the module's Gain, and every knob before the tube that clips, sets how hard the capture is hit, with that
circuit's own taper and its bright-cap tone shift. KNOB is the AMP as before. It's off by default.

- At the module's **default knobs** it does nothing, and the capture sounds as it was made. **Drive** still
  trims on top.
- Half of the drive change is **made up** after the capture, as the modules do in the Tube Lab, so turning Gain
  down doesn't take the amp to silence.
- With the lab's **Shared B+** (or the Variac), the capture's drive follows the preamp supply's sag as that
  circuit's would.
- A picture over the AMP head's cage shows the module's tubes, each glowing by how hard it's driven, the one
  that clips first labelled, a CAPTURE bracket where the capture takes over, and the drive, tilt and sag
  applied right now. It only appears with CIRCUIT on, and redraws only when something changes.

**How it's worked out.** The signal path is

```
input -> tilt (low + high shelf) -> drive -> capture -> make-up -> the lab's tone stack + power amp
```

All of it is relative to the module at its default knobs:

- **drive** is the change in (signal at the clipping grid) / (that grid's headroom), at 1 kHz. That's what
  turning the knob changes on a real amp, so the taper is the circuit's own: BRIT 100 gains 4 dB from noon to
  full, HG SIX 62 dB in its first quarter turn.
- **tilt** is the change in that grid's response at 100 Hz and 4 kHz against 1 kHz (a gain pot's bright cap
  thins the sound at low settings and fades out at full).
- **make-up** is half of the drive's dB, after the capture.
- **feel**: the module, solved again at a lower rail, says how its drive follows the supply
  (drive ~ rail^exponent), and the capture's input follows the lab's preamp supply as it sags.

To measure, the module's real circuit runs on a tiny three-tone signal (100 Hz, 1 kHz and 4 kHz at 10 uV, so
every tube stays linear), from rest. Per stage it finds the grid-to-cathode swing per input volt at each tone
(Goertzel), and the grid's headroom from its operating point: to grid conduction (0 V) or to cutoff (where the
cathode current falls to 1% of its resting value), whichever is nearer. The stage with the most swing per volt
of headroom is where the amp clips; the capture stands for the amp from the most driven grid on (from the Gain
pot onwards).

A solve takes tens of milliseconds, so a worker thread does it. The audio thread posts the module and knobs and
reads the latest answer, both wait-free; the worker sleeps until a knob moves, so an idle CIRCUIT DRIVE costs
nothing. Everything glides over 30 ms, so a new answer never clicks. On the audio thread it's two shelving
filters and a gain.

## LABS and the PEDALS drawer (1.60.0)

- **LABS:** the AMP NEST has a LABS section with a slot each for TUBE LAB and CAB LAB, drawn as amp
  heads with a jewel lamp. They look the same on the grid, so they stand out from the pedals.
- **PEDALS drawer:** the PEDALS button opens a drawer over the AMP NEST panel with every pedal off
  the grid. Drag one onto the grid (the drawer stays open), drag one off the grid to put it back, or
  click one for its settings.
- **CAB** can leave the grid too since 1.61.1. It then waits in the drawer's first slot.
- **CPU when off:** measured through the whole plugin on a typical chain, everything on is 7.8% of
  a core, every block switched off 0.51%, an empty grid 0.41%. A switched-off block costs next to
  nothing.

## Other blocks

**Output limiter (1.37.0)**, the Limiter switch under Master Out, is a stereo-linked lookahead peak
limiter at -1 dBFS (`OutputLimiter.h`), before the app's safety soft clip. The gain each sample
needs (`ceiling / peak`, or 1) is held at its minimum for the 0.67 ms window. It's released over 30
ms (a one-pole, instant attack), then averaged over the window. The audio is delayed by the window
less one sample. Each output sample's gain is then an average of values at or below what that
sample needs, so no output exceeds the ceiling, and below it the gain is exactly 1. It adds 31
samples of latency at 48 kHz while on. Switching it fades the output out, switches between blocks,
and fades back in. The COMP pedal is stereo-linked since 1.37.0 (one detector on the louder
channel).

**CAB 2 / CAB 3 (1.36.0)** are extra cab IR blocks for running several cabs. Each has its own IR
(saved by path in a `###ExtraCabIRsV1###` section), On, Level and Pan. It sums its input to mono,
convolves it (`FastImpulseResponse`, FFT, no added latency), and outputs stereo with a balance
pan. Use them in parallel to blend cabs, or in series. A cab with no IR passes its input through.
An amp-and-cab capture (`gear_type: amp_cab` in the `.nam` file) already includes a cab, so cab blocks after it
stack a second one.

- **Switching (1.42.0):** every block's On switch fades its *input* in or out over 20 ms
  (smoothstep) and the dry signal the other way: `out = (1 - g)·in + block(g·in)`. A delay line
  or reverb therefore fills and empties smoothly, and DELAY, REVERB, CHORUS, FLANGER, PHASER and
  the cabs ring out when switched off (they keep processing silence until their output is below
  1e-7, or 20 s). Density and Boost crossfade the same way. Pedal knobs glide (20 ms one-pole);
  DELAY's Time crossfades between the old and new read points over 30 ms. Master In/Out ramp
  across each block.
- **Pedals** ([`Pedals.h`](../NeuralAmpModeler/Pedals.h)): Compressor (envelope follower, 2:1-10:1;
  since 1.42.0 its threshold is 6-40 dB under a peak follower of your recent loudest -- up at
  once, down 1 dB/s -- with that much make-up, so Sustain acts the same at any level),
  Overdrive (tanh clip and tone tilt), Chorus, Delay, Reverb (Freeverb style: 4 damped combs and 2
  allpasses), 3-band EQ, Tremolo, and Flanger (0.25-7 ms triangle sweep, exponential in delay,
  bipolar regen, Hermite-interpolated delay line; one copy), and Phaser (4 allpass stages swept
  150 Hz to ~4 kHz, bipolar regen; one copy). There are also two **capture pedals** (CAPTURE 1 and CAPTURE 2), which load a `.nam`
  capture of a real pedal (mono, like the amp model; they can go anywhere on the grid).
- **1.44.0 pedals** ([`NewPedals.h`](../NeuralAmpModeler/NewPedals.h)), modelled on how classic pedal
  types behave (not on any circuit), each with a wider popup:
  - **SKY VERB**: an 8-line feedback delay network (Householder mixing,
    per-line one-pole damping from Tone, slow line-length modulation from Mod) after a crossfaded
    pre-delay and four input allpasses. Line gains come from RT60 (`10^(-3·len/RT60)`, with RT60 x1.2
    for the damping's own loss). Modes set the line lengths and diffusion: Hall 30-79 ms, Plate
    17-41 ms (denser), Room 7-23 ms, Cloud 61-151 ms (heavier modulation). Shimmer pitch-shifts the
    tank an octave up (two crossfaded taps reading at double speed) and feeds it back; Bloom scales
    the input by a slow envelope over a fast one, so the reverb swells in. Freeze sets the loss and
    damping to none, stops the modulation and rounds the line lengths, so the loop is lossless.
  - **FLANGE DBL**: a Hermite-interpolated delay; Flanger sweeps 0.3-4 ms up to x8 with
    a triangle; Doubler sits at 15-70 ms and wanders (a slow sine plus smoothed noise).
  - **WAH**: a TPT state-variable filter (band-pass plus some low-pass), swept exponentially: Classic
    350 Hz-2.2 kHz at Q 5.5, Smooth 450 Hz-1.6 kHz at Q 3.5; Auto drives the position from an envelope
    against a peak follower of your loudest picks.
  - **TIGHT DRIVE**: Attack high-pass (60-500 Hz) and a mid push into a
    biased tanh with first-order antiderivative anti-aliasing, a low-pass after (Bright opens it), and a
    gate keyed from the input. **HI-GAIN PRE**: three biased anti-aliased tanh stages
    with filtering between them, then shelving/peaking Bass, Mid, Treble and Presence.
- **Tuner** ([`Tuner.h`](../NeuralAmpModeler/Tuner.h)): reads the raw input, decimated to about 22-24 kHz,
  and uses the McLeod pitch method (normalized autocorrelation, first strong peak) so it doesn't jump
  an octave. It is accurate to about 0.04 cents at every sample rate and uses about 1% CPU.
- **Tone stack, noise gate, cab IR loader, FX loop:** inherited from the plug-in this app is forked from (see Credits).
- **MIDI control:** see [MIDI control](#midi-control).

## Building

Windows, with VS2019 Build Tools. The projects target v143, so override the toolset. From
`NeuralAmpModeler/`:

```
MSBuild.exe NeuralAmpModeler.sln /t:NeuralAmpModeler-app  /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=v142
MSBuild.exe NeuralAmpModeler.sln /t:NeuralAmpModeler-vst3 /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=v142
```

The app is built to `NeuralAmpModeler/build-win/app/x64/Release/NeuralAmpModeler.exe`. The VST3
post-build step copies into `C:\Program Files\Common Files\VST3`, which needs admin rights. Without
them that step fails, and the VST3 has to be copied there by hand. The build is a single DLL; copy
it over `NeuralAmpModeler.vst3\Contents\x86_64-win\NeuralAmpModeler.vst3` inside the installed
bundle, from an elevated (admin) prompt.

Compiler flags: AVX2 + FMA since 1.81.0 (`/arch:AVX2` for x64 in `common-win.props`; SSE2 before).
`/p:GA_CPU=Compat` builds without it (plain x64, SSE2), for CPUs that lack AVX2.
In 1.45.0 it measured slower on the whole plugin (19.6% → 20.9% of a core): the Tube Lab's solver
doesn't gain from it. What changed is the amp captures: standard (A1) captures are about 1.7x faster
with it. Measured on the whole plugin at 64-sample blocks: a rig with a standard (A1) WaveNet capture went from 23% to 18% of real time; a rig with an A2 capture (whose layers already had a run-time AVX2 kernel) and the Tube Lab got 3-5% heavier (9.5% -> 9.8%, one Tube Lab 8.4% -> 8.9%), because the Tube Lab's solver doesn't gain from AVX2.

**Release downloads (1.83.0).** An AVX2 build crashes at once on a CPU without AVX2 (many older and
low-power CPUs), so the Windows release ships two builds. From the repo root:

```
powershell -ExecutionPolicy Bypass -File NeuralAmpModeler\scripts\make-windows-package.ps1 [-SkipBuild]
```

builds the app and VST3 twice (AVX2 into `build-win/app` and `build-win/vst3`, Compatible into
`build-win/compat`, with separate object files), builds the launcher, and writes both zips to
`NeuralAmpModeler/build-win/package/`. It never installs anything: the post-build copy into Common Files
is pointed at a folder that doesn't exist.

- **App zip:** `Griffin Amplification.exe` is the launcher (`NeuralAmpModeler/launcher/Launcher.cpp`,
  plain x64). It checks CPUID for everything `/arch:AVX2` may use (AVX, AVX2, FMA, F16C, BMI1/2, LZCNT,
  MOVBE) and that Windows saves the 256-bit registers (XCR0), then starts
  `bin\Griffin Amplification AVX2.exe` or `bin\Griffin Amplification Compatible.exe` with the same command
  line. `--compatible` forces the Compatible build.
- **VST3 zip:** `AVX2\` and `Compatible\` bundles, same plug-in ID, so a project saved with one opens
  with the other. Install one.
- Settings > About shows `AVX2` or `Compatible` after the version.
- The Compatible build's only AVX code is behind run-time CPU checks: the C runtime's math and `memcpy`,
  and the A2 capture kernel in `a2_fast.cpp`.

Versioning: `PLUG_VERSION_STR` / `PLUG_VERSION_HEX` in `NeuralAmpModeler/config.h`, with a
[CHANGELOG.md](../CHANGELOG.md) entry for every build that gets used. A patch release is fixes only, a
minor release adds features, and a major release means older saves no longer load correctly.


## Building from a fresh clone

The libraries are git submodules pinned to the upstream commits this fork was built on. Griffin's changes to them are
kept as patch files in [`patches/`](../patches/), and you apply them after cloning. Without them, the app won't build (or
it would lose the faster amp-model kernel in `NeuralAmpModelerCore/NAM/wavenet/a2_fast.cpp`).

```
git clone --recursive https://github.com/Gwojtowicz/Griffin-Amplification.git
cd Griffin-Amplification
powershell -ExecutionPolicy Bypass -File scripts\apply-patches.ps1     # or: bash scripts/apply-patches.sh
cd iPlug2/Dependencies/IPlug && bash ./download-vst3-sdk.sh v3.8.1_build_84 && cd ../../..
cd iPlug2/Dependencies && bash ./download-prebuilt-libs.sh && cd ../..
```

| Submodule | Upstream | Pinned commit | Patch |
|---|---|---|---|
| iPlug2 | github.com/sdatkinson/iPlug2 | `de5a4fb14fd9` | `patches/iPlug2.patch` (NanoVG/GPU, RtAudio, IControl, APP dialog) |
| NeuralAmpModelerCore | github.com/sdatkinson/NeuralAmpModelerCore | `9c7b185de346` | `patches/NeuralAmpModelerCore.patch` (`a2_fast.cpp` AVX2 kernel) |
| AudioDSPTools | github.com/sdatkinson/AudioDSPTools | `e19ef4b5b3bf` | `patches/AudioDSPTools.patch` (stereo IR loading, filter speedups) |
| eigen | gitlab.com/libeigen/eigen | `ed8cda3ce4cb` | none |

Then build as described in [Building](#building). The script can be run again safely: it skips a patch that's already applied.

## A/B slots and the cab IR

- A **stereo IR** in the CAB block plays its left channel on the left and its right channel on
  the right (`dsp::wav::LoadChannels`); a mono one plays on both sides. A right-channel IR loaded
  with the **R** button overrides the file's right channel. CAB LAB and CAB 2/3 convolve mono, so
  they use the average of a stereo file's channels (`dsp::wav::Load` averages them; it used to
  refuse anything but mono).
- **A/B** (1.42.0): each slot has its own model, cab IR and right-channel IR. Switching runs on
  the audio thread: the incoming model first runs on the AMP block's input for 100 ms (unheard),
  then the AMP and CAB outputs fade out (8 ms), the slots swap at silence (the incoming cab IRs'
  convolution history is cleared), and they fade in (15 ms). Everything after AMP and CAB sees the
  fade, so a reverb doesn't ring a step.

## MIDI control

Any knob or switch can be driven from a MIDI controller (a footswitch board, an expression pedal,
a knob box). Mappings are set with an Ableton-style learn mode (1.43.0).

**Mapping a control**

1. Click **MIDI** in the top bar (left of LOAD). Every control you can map gets a blue tint; mapped
   ones turn green and show their CC.
2. Click what you want to control:
   - a **pedal block** on the grid (or in the pedal list) maps its **on/off**; its popup opens too,
     so you can click one of its knobs instead;
   - any **knob or switch** (in a popup, the AMP popup, A/B, TUNE).
   The selected control turns orange.
3. Press or move the control on your MIDI controller. The status line at the bottom right shows the
   CC it got.
4. Click **MIDI** again. That's it: the mapping is saved.

A new mapping **replaces** what that footswitch did before. **Shift-click** a control to **add** it
to a footswitch instead (several controls on one switch toggle together: if any of them is on, all
go off, otherwise all come on, so they can't get out of step). **Right-click** a control to clear
its mapping. The strip along the bottom lists every mapping and the last MIDI message received.

**How mapped controls respond**

- A **switch** (a pedal's on/off, A/B, the tuner) toggles on every message. Latching footswitches
  send 127 on one press and 0 on the next; each counts as a press.
- A **knob** follows the CC's value: 0-127 across its whole range.
- The **volume pedal** (CC 1, 4, 7 and 11 by default) is an extra output volume, not a saved setting.
- A calibrated CC (see below) uses its own heel-to-toe range instead of 0-127.

**One footswitch, several functions (the switch card)**

With MIDI learn on, press a footswitch (or click its line in the list along the bottom). Its card
opens at the bottom right. Click any controls on the screen to put them on that switch (click again
to take them off), and pick what each one does:

- **TOGGLE**: flips on every press (the usual).
- **ON** / **OFF**: every press switches it on / off.
- **OPPOSITE**: always the other way from the TOGGLE ones. One switch can turn DRIVE on and CHORUS off.
- **MOMENTARY**: on only while the footswitch is held down (for switches that send a release).
- For a knob, **FOLLOW** (it follows an expression pedal) or **SET TO**: set the knob where you want
  it, then click SET TO; every press puts it back there.

A control can be on several switches. Press another footswitch to edit it; **DONE** closes the card
and keeps your changes, **CANCEL** closes it and puts the switch back as it was when the card opened.

**Calibrating an expression pedal (Settings > MIDI)**

Many expression pedals don't send the full 0-127: one stops at 7 at the heel, another runs
backwards. Open Settings, choose the **MIDI** tab, pick what the pedal is (**BEND**, **VOLUME** or
**OTHER**), click **START** and rock the pedal from heel to toe a few times. Leave it at the heel
and click **SAVE**. From then on that CC reads 0% at the heel and 100% at the toe. BEND and VOLUME
also map the pedal to that block's Position; OTHER only calibrates, so map it with MIDI learn. If
the page says the CC only sends 0 or 127, the pedal is set up as a switch: set it to send a
continuous CC (in its own editor, if it has one) and try again. **CLEAR** puts a CC back to 0-127.

**Where mappings live**

Mappings belong to the app, not to a preset: your pedal does the same thing whatever sound you load.
They're saved in `%LOCALAPPDATA%\GriffinAmplification\midimap.txt`, shared by the app and the plug-in.
Without that file, the app starts from the original default layout: CC 76-79 = COMP, OD,
CHORUS, DELAY; CC 80 = every REVERB; CC 81 = A/B; CC 82 = tuner; CC 83 = FX loop; CC 64 (toe
switch) = Tube Lab; CC 1/4/7/11 = volume. Delete the file to go back to that layout.

**Example: a wah on the expression pedal**

Put the **WAH** first on the grid (IN -> WAH -> ...). In MIDI learn, open the WAH's popup, click
**Position** and rock the expression pedal: heel is dark, toe is bright. That takes the pedal's CC
off the volume pedal. To switch the wah on and off with the toe switch, click the WAH block, press
the toe switch, and click MIDI to finish. (Hand-written equivalent in `midimap.txt`:
`4 param <index> Wah Position` and `64 param <index> WahEngaged`; the app reads the file when it starts.)

**Connecting a foot controller**

- In the standalone, choose your controller's MIDI port under File > Preferences > MIDI input (or
  Settings > **DEVICE...**). The app lists MIDI ports when it starts, so a controller plugged in
  later needs an app restart.
- Some controllers only send MIDI while their own editor software is running and connected.
- To see which CC a switch sends, turn MIDI learn on and press it: the status line shows it.

**Troubleshooting:** with MIDI learn on, press a footswitch and watch the status line. "Last MIDI in:
CC n" means the app hears it. "No MIDI in yet" means it doesn't: check the controller is
connected (with its editor software running, if it needs one) and the MIDI input in Preferences, then restart the app.

## Saved-state format

The first 75 parameters are saved in a fixed order, as in 1.7.0. The capture-pedal file paths come next,
then a `###ExtraParamsV1###` section that holds every later parameter **by name**. New parameters go
at the end of the parameter enum and are saved by name. That way old presets and autosaves keep
loading, and older versions skip settings they don't recognize. The chain grid is saved this way
too: `GridCellN` (block N's cell, -1 = off the grid), `GridInN` and `GridOut` (bit masks of which
blocks, or bit 15 = IN, are cabled into each block and into OUT), and `ChainGridV1`, for every block
id N but 15. The masks are 64-bit since 1.34.0 (33 blocks), stored as whole-number doubles (exact up
to 53 bits). Since 1.82.0 (60 blocks) each mask is two params: `GridInN` / `GridOut` hold bits 0-51
(everything older presets have), and `GridInHiN` / `GridOutHi` the rest. Since 1.81.0 cells are numbered
on an 8 x 20 grid (row x 20 + column); `GridLayoutV2` marks a state saved that way, and a state without
it (numbered on 4 x 14) is converted on load. The 1.82.0 copies' params are saved by name, as
`<original's name> 2` and `... 3`. Blocks after id 31 have their grid params at the end of the parameter list, so adding
one never moves an existing parameter's index. A state without them is laid out from its old Slot
params on load. After the capture-pedal paths come `###CabLabIRV1###` (CAB LAB's IR path),
`###ExtraCabIRsV1###` (a count, then CAB 2 / CAB 3's IR paths), and since 1.42.0
`###CabIRRightV1###` (the right-channel cab IR's path, or empty) and `###ABSlotsV1###` (the index
of the A/B slot that isn't live, then its model, cab IR and right-channel IR paths; `ABSlot` is
the live one). The 1.66.0 pedals have grid ids 43-47 and their params are saved by name (`TrackGate*`,
`DigiDelay*`, `AnalogDelay*`, `TapeEcho*`, `SpringVerb*`). Since 1.61.0 a section, `###CabLabIR2V1###`, holds CAB LAB cab 2's IR path, and since 1.67.0 a last one,
`###TubeLab2CaptureV1###`, TUBE LAB 2's capture path. The MODULAR chassis (1.72.0) is saved by name too
(`TubeModChassis`, `TubeModBay`, `TubeModA` / `TubeModB` and each bay's knobs, and TUBE LAB 2's `Lab2TubeMod*`
copies); a state without them loads on the TUBE LAB chassis. A
state without a section clears what it holds. The autosave is in
`%LOCALAPPDATA%\GriffinAmplification\autosave.namstate`.

## Credits

- Steven Atkinson's open-source amp-modeling plug-in
  ([source](https://github.com/sdatkinson/NeuralAmpModelerPlugin), MIT) and its core library, which this
  app is forked from. It is built with [iPlug2](https://iplug2.github.io).
- K. Dempwolf and U. Zoelzer, "A Physically-motivated Triode Model for Circuit Simulations", DAFx 2011.
- N. Koren, "Improved VT models for SPICE simulations" (triode and pentode equations).
- O. W. Richardson's thermionic emission law, `J = A·T²·e^(−W/kT)` (the bench's heater model).
- The on-axis pressure of a baffled circular piston, `p ∝ √(d² + a²) − d` (the SPEAKER LAB's distance law).
- P. McLeod and G. Wyvill, "A Smarter Way to Find Pitch" (tuner).
- R. Bristow-Johnson, "Audio EQ Cookbook" (biquads).
