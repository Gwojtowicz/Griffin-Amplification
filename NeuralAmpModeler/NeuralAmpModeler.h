#pragma once

#include <atomic>
#include <climits>
#include <chrono>

#include "../AudioDSPTools/dsp/ImpulseResponse.h"
#include "FastImpulseResponse.h" // The cab IRs are made as these (1.35.0): FFT convolution
#include "OutputLimiter.h"
#include "StereoWidth.h"
#include "../AudioDSPTools/dsp/NoiseGate.h"
#include "../AudioDSPTools/dsp/dsp.h"
#include "../AudioDSPTools/dsp/wav.h"
#include "../AudioDSPTools/dsp/ResamplingContainer/ResamplingContainer.h"
#include "../NeuralAmpModelerCore/NAM/dsp.h"
#include "../NeuralAmpModelerCore/NAM/slimmable.h"

#include "Colors.h"
#include "ToneStack.h"
#include "TubeStage.h"
#include "TubeDebug.h"
#include "CabLab.h"
#include "ChainGrid.h"
#include "DspThreadPool.h"

#include "IPlug_include_in_plug_hdr.h"
#include <future>
#include "PackScanner.h" // 1.70.0 PACK PICKER

// TEMP drag-debug log, defined in NeuralAmpModelerControls.h.
inline void NAMDragLog(const char* fmt, ...);
#include "ISender.h"

#include "Pedals.h"
#include "NewPedals.h"
#include "ProEQ.h"
#include "Dynamics.h"
#include "MorePedals.h"
#include "PitchRack.h"
#include "PitchDelayPedals.h"
#include "VolumePedal.h"
#include "LooperPedal.h"
#include "ClassicPedals.h"
#include "MidiCalibration.h"
#include "Spectrum.h"
#include "RealFeel.h"
#include "MainsHum.h"
#include "Tuner.h"
#include "CaptureAmp.h" // 1.85.2
#include "AmpRig.h" // 1.86.0
#include "Library.h" // 1.89.1
#include "StagedSwap.h" // 1.88.2


const int kNumPresets = 1;
// The plugin is mono inside
constexpr size_t kNumChannelsInternal = 1;

// NC channels; must match the NAMMeterControl<NC> it feeds.
template <int NC = 1>
class NAMSender : public iplug::IPeakAvgSender<NC>
{
public:
  NAMSender()
  // RMS over 5 ms, 1 ms attack, 100 ms decay (the meter adds its own smooth glide on top, so a
  // longer decay here would just make it lag), 500 ms peak hold.
  : iplug::IPeakAvgSender<NC>(-90.0, true, 5.0f, 1.0f, 100.0f, 500.0f)
  {
  }
};

// Extra pedal copies (1.19.0, see chaingrid::kFirstExtraPedal): each has Active, Engaged, then
// its type's knobs, in this order, starting at kExtraPedalParams0. Knob counts per type (Comp, OD,
// Chorus, Delay, Reverb, EQ, Tremolo) -- checked against kPedals in the .cpp.
constexpr int kMultiPedalKnobs[chaingrid::kNumMultiPedalTypes] = {3, 4, 3, 3, 2, 4, 3};
constexpr int ExtraPedalParamOffset(int extraIdx)
{
  int offset = 0;
  for (int i = 0; i < extraIdx; i++)
    offset += 2 + kMultiPedalKnobs[i / chaingrid::kExtraCopiesPerType];
  return offset;
}
constexpr int kNumExtraPedalParams = ExtraPedalParamOffset(chaingrid::kNumExtraPedals);
// The grid ids that had their GridCell/GridIn params laid out in the middle of the params (ids
// 0..31, less Input). Each later id's grid params were added at the end of the params with its
// block (kGridCell32, kGridCell33, ...), so adding a block never moves any param's index (a DAW
// automates params by index). See GridCellParam.
constexpr int kNumGridSlots32 = 31;

enum EParams
{
  // These need to be the first ones because I use their indices to place
  // their rects in the GUI.
  kInputLevel = 0,
  kNoiseGateThreshold,
  kToneBass,
  kToneMid,
  kToneTreble,
  kOutputLevel,
  // The rest is fine though.
  kNoiseGateActive,
  kEQActive,
  kIRToggle,
  // Input calibration
  kCalibrateInput,
  kInputCalibrationLevel,
  kOutputMode,
  kSlim,
  kABSlot,
  // Post-amp tone shaping. Bipolar: 0 = no effect, +/- adds or subtracts that frequency band.
  kDensity,
  kDensityActive,
  kPresence, // Labeled "Boost" in the GUI
  kPresenceActive,
  // AMP and CAB are draggable blocks too, each with their own Slot -- see kAmpSlotMin/Max and the
  // pedal Slot comment below for how everything's ordering interacts.
  kAmpSlot,
  kCabSlot,
  // FX Loop Send/Return: a real hardware/DAW send-return pair via an extra stereo aux bus (see
  // PLUG_CHANNEL_IO) -- Send writes the chain's current signal to the aux output (for the DAW to
  // route out to external gear or another plugin); Return replaces the chain's signal with
  // whatever comes back on the aux input. Two separate draggable blocks, same Slot mechanism as
  // everything else, so where you place them in the chain is where the loop actually taps in/out.
  kLoopSendSlot,
  kLoopReturnSlot,
  // Pedalboard. Each pedal has a Slot param, a free-form chain-order position relative to AMP's own
  // (also draggable) Slot: <= AMP's slot is before the amp model (mono), > AMP's slot is in the
  // effects loop after the tone stack (stereo; CAB's own Slot places it among these the same way).
  // Pedals are sorted by Slot value within each side to determine processing order, so dragging a
  // pedal to a new Slot value both moves it Pre<->Loop and reorders it relative to the others.
  //
  // "Active" = is this pedal in the chain at all (chip in the rack vs. the tray) -- set only by
  // dragging, never by the on/off switch or MIDI/automation.
  // "Engaged" = the actual real-time on/off (bypass) switch -- mappable to MIDI/a DAW automation
  // lane. Flipping it does NOT move the pedal; a bypassed-but-in-chain pedal just stays put in its
  // slot and reads as "off" (so a MIDI footswitch doesn't make the chip jump to the tray and back).
  kCompressorActive,
  kCompressorEngaged,
  kCompressorSlot,
  kCompressorSustain,
  kCompressorLevel,
  kCompressorMix,
  kOverdriveActive,
  kOverdriveEngaged,
  kOverdriveSlot,
  kOverdriveDrive,
  kOverdriveTone,
  kOverdriveLevel,
  kOverdriveMix,
  kChorusActive,
  kChorusEngaged,
  kChorusSlot,
  kChorusRate,
  kChorusDepth,
  kChorusMix,
  kDelayActive,
  kDelayEngaged,
  kDelaySlot,
  kDelayTime,
  kDelayFeedback,
  kDelayMix,
  kReverbActive,
  kReverbEngaged,
  kReverbSlot,
  kReverbSize,
  kReverbMix,
  kEqPedalActive,
  kEqPedalEngaged,
  kEqPedalSlot,
  kEqPedalLow,
  kEqPedalMid,
  kEqPedalHigh,
  kEqPedalLevel,
  kTremoloActive,
  kTremoloEngaged,
  kTremoloSlot,
  kTremoloRate,
  kTremoloDepth,
  kTremoloMix,
  // NAM-file pedals: downloaded stompbox/pedal .nam captures rather than a
  // coded algorithm. Mono-only (matches the amp model's own constraint), so these are restricted
  // to pre-amp slots only -- see kNamPedalSlotMin/Max below.
  kNamPedal0Active,
  kNamPedal0Engaged,
  kNamPedal0Slot,
  kNamPedal0Level,
  kNamPedal0Mix,
  kNamPedal1Active,
  kNamPedal1Engaged,
  kNamPedal1Slot,
  kNamPedal1Level,
  kNamPedal1Mix,
  // Tube Lab: a 12AX7 tube stage (TubeStage.h), a built-in pedal like the ones above (Active /
  // Engaged / Slot, any position, pre-amp or loop). These come last, after every param that's
  // saved positionally -- see kNumPositionalParams.
  kTubeActive,
  kTubeEngaged,
  kTubeSlot,
  kTubeDrive,
  kTubeBias,
  kTubeBloom,
  kTubeBright,
  kTubeMix,
  kTubeOutput,
  // Tube Lab engine and circuit parts (1.11.0): the Circuit engine simulates the whole stage; these
  // are its components. Classic (Circuit off) is the 1.8 lookup-table engine and ignores them.
  kTubeCircuit,
  kTubeCathodeCap, // Stepped: None or one of the stock bypass cap values (see kTubeCathodeCapUF)
  kTubePlate,
  kTubePlateCap, // Stepped: None or a cap across the plate resistor (see kTubePlateCapPF)
  kTubeSagOn,
  kTubeSagSupply,
  kTubeSagTime,
  // Tube Lab second, cascaded stage (1.12.0; Circuit engine only).
  kTubeStage2,
  kTubeGain2,
  kTubeBias2,
  kTubeCap2, // Stepped, like kTubeCathodeCap
  kTubePlateCap2, // Stepped, like kTubePlateCap
  kTubeCouple, // Stepped interstage coupling cap (see kTubeCoupleNF)
  // Tube Lab power amp (1.13.0; Circuit engine only).
  kTubePower,
  kTubeMaster,
  kTubePowerSag,
  kTubeFeedback,
  kTubePresence,
  kTube6L6,
  kTubeSpeakerLoad, // 1.15.0: power amp drives a real speaker's impedance
  // CAB LAB (1.15.0): speaker cab (modeled or IR), two close mics and a room, stereo out.
  kCabLabActive,
  kCabLabEngaged,
  kCabLabSlot,
  kCabSource, // Off: modeled speaker; on: the CAB LAB's own IR
  kCabSpeaker,
  kMicAType,
  kMicAPos,
  kMicADist,
  kMicALevel,
  kMicAPan,
  kMicBOn,
  kMicBType,
  kMicBPos,
  kMicBDist,
  kMicBLevel,
  kMicBPan,
  kMicBInvert,
  kRoomLevel,
  kRoomSize,
  kRoomWidth,
  kCabOutput,
  // Signal-chain grid (1.17.0, see ChainGrid.h). These replace the Slot params above for ordering:
  // each block's cell, each block's input cables, and Output's. kChainGridV1 is set once a state has
  // a grid; states saved before 1.17 lack it, and their Slot order is laid out on the grid on load.
  kChainGridV1,
  kGridCell0, // one per grid id 0..31 except Input (see GridCellParam); named by id
  kGridIn0 = kGridCell0 + kNumGridSlots32,
  kGridOut = kGridIn0 + kNumGridSlots32,
  // AMP block on/off (1.19.1): off passes the signal straight through the block (model, gate gain
  // and tone stack all skipped). MIDI/automation-mappable like a pedal's Engaged.
  kAmpEngaged,
  // Tube Lab tone stack (1.20.0, ToneStackCircuit.h): Off / US / Brit, and its knobs.
  kTubeStack,
  kTubeBass,
  kTubeMid,
  kTubeTreble,
  kExtraPedalParams0,
  // FX loop on/off and mix (1.23.0): off skips the loop (nothing is sent; the Return passes the
  // chain straight through); Mix blends the Return with the signal arriving at it (100% = the
  // Return replaces it, as before). After the extra pedal params so their indices don't move.
  kLoopEngaged = kExtraPedalParams0 + kNumExtraPedalParams,
  kLoopMix,
  // Flanger pedal (1.27.0, grid id chaingrid::kFlanger). No Slot param: it never existed before
  // the chain grid, so there's no legacy order to migrate.
  kFlangerActive,
  kFlangerEngaged,
  kFlangerRate,
  kFlangerDepth,
  kFlangerRegen,
  kFlangerMix,
  // Phaser pedal (1.28.0, grid id chaingrid::kPhaser), laid out like the Flanger's.
  kPhaserActive,
  kPhaserEngaged,
  kPhaserRate,
  kPhaserDepth,
  kPhaserRegen,
  kPhaserMix,
  // Tube Lab "Real Feel" switches (1.33.0, see PowerAmp.h and TubeCircuit.h): power-tube screen
  // squish, the preamp on the power amp's supply, output transformer saturation, voice coil heating.
  // Off by default and in every preset, so older sounds are unchanged.
  kTubeScreenSquish,
  kTubeSharedSupply,
  kTubeOTSaturation,
  kTubeCoilHeat,
  kTubeFeelDepth, // 1.33.1: how strongly the Real Feel switches act (1x = real parts .. 10x)
  // REAL FEEL pedal (1.34.0, grid id chaingrid::kRealFeel, RealFeel.h): in the chain or not. It has
  // no other params of its own: its On switch is the Tube Lab's (kTubeEngaged, a tandem pedal) and
  // its controls are the Tube Lab's Real Feel switches and Depth.
  kRealFeelActive,
  // REAL FEEL's grid params (see kNumGridSlots32), named GridCell32 / GridIn32 like the others.
  kGridCell32,
  kGridIn32,
  // Tube Lab Economy (1.35.0): half the oversampling for about half the CPU (TubeStage.h).
  kTubeEconomy,
  // CAB 2 and CAB 3 (1.36.0, grid ids chaingrid::kCab2 / kCab3): extra cab IR blocks, each with its
  // own IR (loaded by path, see mExtraCabIR), Level and Pan, for running several cabs in parallel or
  // in series.
  kCab2Active,
  kCab2Engaged,
  kCab2Level,
  kCab2Pan,
  kCab3Active,
  kCab3Engaged,
  kCab3Level,
  kCab3Pan,
  kGridCell33,
  kGridIn33,
  kGridCell34,
  kGridIn34,
  // Output limiter (1.37.0, OutputLimiter.h): a lookahead peak limiter at -1 dBFS before the
  // safety soft clip, so the master can go up without the pick transients clipping.
  kOutputLimiter,
  // Tube Lab Touch (1.38.0, TubeStage.h): softer picks also get less drive, so they clean up.
  kTubeTouch,
  // 60 Hz (1.39.0, MainsHum.h): the input's Hum Filter (60 Hz and harmonics notched out), and the
  // Tube Lab's supply ripple + hum switch and its Amount.
  kHumFilter,
  kTubeRipple,
  kTubeRippleAmount,
  // REAL FEEL pedal dry/wet (1.39.0).
  kRealFeelMix,
  // The Tube Lab 60 Hz grind's own dry/wet (1.40.0).
  kTubeRippleMix,
  // 1.44.0 pedals (NewPedals.h; grid ids chaingrid::kSkyVerb .. kHiGainPreamp), and their grid params.
  kSkyActive,
  kSkyEngaged,
  kSkyMode, // Hall / Plate / Room / Shimmer / Cloud / Bloom
  kSkyDecay,
  kSkyPredelay,
  kSkyTone,
  kSkyMod,
  kSkyMix,
  kSkyFreeze,
  kFDActive,
  kFDEngaged,
  kFDDoubler, // Off: flanger; on: doubler
  kFDManual,
  kFDWidth,
  kFDSpeed,
  kFDRegen,
  kFDMix,
  kWahActive,
  kWahEngaged,
  kWahModel, // Classic / Smooth / Auto
  kWahPosition,
  kWahQ,
  kWahSens,
  kWahLevel,
  kPDActive,
  kPDEngaged,
  kPDVolume,
  kPDDrive,
  kPDAttack,
  kPDGate,
  kPDBright,
  kHGPreActive,
  kHGPreEngaged,
  kHGPreGain,
  kHGPreBass,
  kHGPreMid,
  kHGPreTreble,
  kHGPrePresence,
  kHGPreVolume,
  kHGPreBright,
  kGridCell35,
  kGridIn35,
  kGridCell36,
  kGridIn36,
  kGridCell37,
  kGridIn37,
  kGridCell38,
  kGridIn38,
  kGridCell39,
  kGridIn39,
  // Tube Lab Circuit+ (1.45.0): a cathode follower before the tone stack (TubeCircuit.h), the power
  // amp's cathode bias, feedback from the speaker and Resonance (PowerAmp.h); and 8x oversampling.
  kTubeCathodeFollower,
  kTubeCathodeBias,
  kTubeSpeakerFeedback,
  kTubeResonance,
  kTubeHighQuality,
  // PRO EQ (1.46.0, ProEQ.h): the block (grid id chaingrid::kProEq) and its grid params, then the
  // Output EQ at the end of the chain. Each EQ's bands are 8 x {On, Freq, Gain, Q} (see EqBandParam).
  kProEqActive,
  kProEqEngaged,
  kProEqOutput,
  kProEqBandFirst,
  kProEqBandLast = kProEqBandFirst + 8 * 4 - 1,
  kGridCell40,
  kGridIn40,
  kOutEqOn,
  kOutEqOutput,
  kOutEqBandFirst,
  kOutEqBandLast = kOutEqBandFirst + 8 * 4 - 1,
  // 1.47.0: each EQ's input Trim and each band's Type and Slope (see EqBandExtParam).
  kProEqTrim,
  kOutEqTrim,
  kProEqBandExtFirst,
  kProEqBandExtLast = kProEqBandExtFirst + 8 * 2 - 1,
  kOutEqBandExtFirst,
  kOutEqBandExtLast = kOutEqBandExtFirst + 8 * 2 - 1,
  // GATE and PRO COMP (1.52.0, Dynamics.h): the blocks (grid ids chaingrid::kGate / kStudioComp), then
  // their grid params.
  kGateActive,
  kGateEngaged,
  kGateThreshold,
  kGateHysteresis,
  kGateAttack,
  kGateHold,
  kGateRelease,
  kGateRange,
  kGateKey,
  kGateKeyHpf,
  kSCompActive,
  kSCompEngaged,
  kSCompThreshold,
  kSCompRatio,
  kSCompAttack,
  kSCompRelease,
  kSCompKnee,
  kSCompMakeup,
  kSCompAutoMakeup,
  kSCompMix,
  kSCompStyle,
  kSCompScHpf,
  kGridCell41,
  kGridIn41,
  kGridCell42,
  kGridIn42,
  kOutputMono, // 1.55.0: both outputs carry the L+R mix. 1.58.0: replaced by Width (loads as Width 0%)
  // Tube Lab bench (1.58.0, TubeBench.h; on the debug page): the Variac (V), the power tubes' bias pot
  // (% of stock idle current) and the preamp's and power tubes' age (%).
  kTubeVariac,
  kTubeBiasPot,
  kTubePreampAge,
  kTubePowerAge,
  // OUTPUT page (1.58.0): the limiter's Ceiling (dBFS) and Release (ms), and the output's stereo
  // Width and Widen (StereoWidth.h).
  kLimiterCeiling,
  kLimiterRelease,
  kOutputWidth,
  kOutputWiden,
  // SPEAKER LAB (1.59.0, CabLab.h): CAB LAB's 3D placement mode, the cab's format, and four mics of
  // {On, Type, X, Y, Z, Level, Pan, Invert} each (see LabMicParam).
  kCabLab3D,
  kCabFormat,
  kLabMicFirst,
  kLabMicLast = kLabMicFirst + 4 * 8 - 1,
  // Dual cabs (1.61.0): Single / Dual, cab 2's format, speaker and source (its own IR, see
  // mCabLabIR2), and which cab each mic is on.
  kCabDual,
  kCab2Format,
  kCab2Speaker,
  kCab2SourceIR,
  kLabMicCabFirst,
  kLabMicCabLast = kLabMicCabFirst + 3,
  // 1.62.0: the Tube Lab's power tubes can fail (red-plating wears them out; TubeStage.h).
  kTubeCanFail,
  // 1.64.0: the AMP block's capture as the Tube Lab's preamp (the AMP block then steps aside).
  kTubeCapture,
  // 1.66.0 pedals (MorePedals.h; grid ids chaingrid::kTrackGate .. kSpringVerb), then their grid params.
  kTGActive,
  kTGEngaged,
  kTGModel, // Tracking / Classic / Smart
  kTGThreshold,
  kTGRelease,
  kTGHold,
  kTGRange,
  kTGRatio,
  kTGNoise, // Smart: Hiss / Mid / Full
  kTGKey,
  kDigiActive,
  kDigiEngaged,
  kDigiMode, // Standard / Mod / Warm / Reverse
  kDigiTime,
  kDigiFeedback,
  kDigiLevel,
  kAnaActive,
  kAnaEngaged,
  kAnaTime,
  kAnaRegen,
  kAnaMix,
  kAnaMod,
  kAnaRate,
  kAnaWidth,
  kTapeActive,
  kTapeEngaged,
  kTapeHeads,
  kTapeRate,
  kTapeIntensity,
  kTapeEcho,
  kTapeReverb,
  kTapeWow,
  kTapeDrive,
  kSprActive,
  kSprEngaged,
  kSprDwell,
  kSprTone,
  kSprMix,
  kSprDecay,
  kGridCell43,
  kGridIn43,
  kGridCell44,
  kGridIn44,
  kGridCell45,
  kGridIn45,
  kGridCell46,
  kGridIn46,
  kGridCell47,
  kGridIn47,
  // TUBE LAB 2 (1.67.0, grid id chaingrid::kTubeLab2): its Active (on the grid), then a copy of each
  // of the Tube Lab's sound params, in kTubeLabParams' order (see LabParam), then its grid params.
  kLab2Active,
  kLab2First,
  kLab2Last = kLab2First + 52 - 1,
  kGridCell48,
  kGridIn48,
  // 1.68.0: the chassis: its two preamp sockets V5, V6 (TubeStage.h SocketParams), kSocketFields each (see
  // SocketParam), and the quad switch (four power tubes); TUBE LAB's, then TUBE LAB 2's copies in the same
  // order (see LabParam).
  kTubeSockFirst,
  kTubeSockLast = kTubeSockFirst + 2 * 7 - 1,
  kTubeQuad,
  kLab2SockFirst,
  kLab2SockLast = kLab2SockFirst + 2 * 7 - 1,
  kLab2Quad,
  // 1.71.0: tap tempo. The tempo, then each delay's note value for it (Off = taps leave it alone; see
  // _PushTempoToDelays): DELAY, DELAY 2, DELAY 3, DIGI DELAY, ANALOG DLY, TAPE ECHO.
  kTempoBPM,
  kDelayTapDiv,
  kDelay2TapDiv,
  kDelay3TapDiv,
  kDigiTapDiv,
  kAnaTapDiv,
  kTapeTapDiv,
  // 1.72.0: the MODULAR chassis (PreampModules.h): which chassis the Tube Lab is (Tube Lab, Modular), the
  // bay that's playing (A, B), each bay's module, then each bay's knobs (kModKnobs each, module::Knob
  // order, see ModKnobParam); TUBE LAB's, then TUBE LAB 2's copies in the same order (see LabParam).
  kTubeModFirst,
  kTubeModChassis = kTubeModFirst,
  kTubeModBay,
  kTubeModA,
  kTubeModB,
  kTubeModKnobFirst,
  kTubeModKnobLast = kTubeModKnobFirst + 2 * 5 - 1,
  kTubeModLast = kTubeModKnobLast,
  kLab2ModFirst,
  kLab2ModLast = kLab2ModFirst + (kTubeModLast - kTubeModFirst),
  // 1.76.0: PITCH RACK (PitchRack.h; grid id chaingrid::kPitchRack), then its grid params.
  kPRActive,
  kPREngaged,
  kPRMode, // Micro / Dual / Diatonic / Reverse
  kPRVoiceA, // Dual / Reverse: semitones
  kPRVoiceB,
  kPRDiaA, // Diatonic: scale interval
  kPRDiaB,
  kPRKey,
  kPRScale,
  kPRFine, // cents
  kPRDelayA, // ms
  kPRDelayB,
  kPRFeedback,
  kPRMix, // %
  kPRWidth, // %
  kPRHiCut, // Hz
  kPRSplice, // 1.78.0: Smart / Vintage
  kGridCell49,
  kGridIn49,
  // 1.81.0: set once the GridCell params number cells on the 8 x 20 grid (chaingrid::kCols); states
  // saved before (4 x 14) are converted on load (chaingrid::FromLegacyCell).
  kGridLayoutV2,
  // 1.82.0: the late pedals' copies' grid params (ids 50..59: WAH 2, WAH 3, PRO EQ 2...)...
  kGridCell50,
  kGridIn50,
  kGridCell51,
  kGridIn51,
  kGridCell52,
  kGridIn52,
  kGridCell53,
  kGridIn53,
  kGridCell54,
  kGridIn54,
  kGridCell55,
  kGridIn55,
  kGridCell56,
  kGridIn56,
  kGridCell57,
  kGridIn57,
  kGridCell58,
  kGridIn58,
  kGridCell59,
  kGridIn59,
  // ...every mask's second saved word (chaingrid::Mask::SavedWord(1); by param slot, then Output's)...
  kGridInHi0,
  // (Sized for the ids before 1.88.0, so nothing after it moves; later ids' GridInHi are with their
  // other grid params, see GridInHiParam.)
  kGridOutHi = kGridInHi0 + 63,
  // ...and the copies' own params: for each copyable type, copy 2 then copy 3, each a copy of the
  // original's params in kCopySpans (see CopyParam).
  kLateCopyParams0,
  kLateCopyParamsLast = kLateCopyParams0
                        + chaingrid::kLateCopiesPerType
                            * ((kWahLevel - kWahActive + 1) + (kProEqBandLast - kProEqActive + 1) + 1
                               + (kProEqBandExtLast - kProEqBandExtFirst + 1) + (kDigiLevel - kDigiActive + 1) + 1
                               + (kAnaWidth - kAnaActive + 1) + 1 + (kTapeDrive - kTapeActive + 1) + 1)
                        - 1,
  // 1.84.0: BEND, PITCH SHIFT, DUAL DELAY and AMBIENT DLY (PitchDelayPedals.h; grid ids chaingrid::kBend ..
  // kAmbientDelay), then their grid params. Older states load these at their defaults.
  kBendActive,
  kBendEngaged,
  kBendMode, // pedals::Bend::Mode
  kBendPosition, // %: heel 0 .. toe 100 (map it to an expression pedal)
  kBendHeel, // Custom: semitones
  kBendToe,
  kBendDry, // Custom: %
  kBendDetune, // Detune: cents
  kBendGlide, // ms
  kBendRamp, // on: rise to the toe over Rise (a footswitch's alternative to the expression pedal)
  kBendRise, // ms
  kBendLevel, // dB
  kPSActive,
  kPSEngaged,
  kPSVoiceA, // semitones
  kPSVoiceB,
  kPSLevelA, // %
  kPSLevelB,
  kPSDry, // %
  kPSDetune, // cents (A up, B down)
  kPSWindow, // Fast / Smooth
  kPSTone, // Hz
  kPSWidth, // %
  kDDActive,
  kDDEngaged,
  kDDMode, // Ping-Pong / Dual / Multi-Tap
  kDDTimeL, // ms
  kDDTimeR,
  kDDFeedback, // 0..10
  kDDMix, // %
  kDDTone, // Hz
  kDDMod, // 0..10
  kDDDuck,
  kDDLoFi,
  kDDPattern, // Multi-Tap rhythm
  kDDWidth, // %
  kDDTapDiv,
  kADActive,
  kADEngaged,
  kADMode, // Reverse / Shimmer / Rev Shimmer / Echo
  kADTime, // ms
  kADFeedback, // 0..10
  kADMix, // %
  kADPitch, // Shimmer interval
  kADSwell, // 0..10
  kADDiffuse,
  kADDuck,
  kADLoFi,
  kADTone, // Hz
  kADTapDiv,
  kGridCell60,
  kGridIn60,
  kGridCell61,
  kGridIn61,
  kGridCell62,
  kGridIn62,
  kGridCell63,
  kGridIn63,
  // 1.86.0: the merged AMP (AmpRig.h). Old states load as Capture: the AMP block as before.
  kAmpEngine, // amprig::Engine: Capture, Circuit, Hybrid
  kAmpPlacement, // amprig::Placement (Hybrid): Preamp, Whole Amp + FEEL, After Preamp, Parallel
  kAmpMix, // Parallel: % of the lab
  kAmpLab, // The lab the AMP's circuit is: 0 TUBE LAB, 1 TUBE LAB 2 (that lab's own block then passes through)
  // 1.88.0: VOLUME (VolumePedal.h; grid id chaingrid::kVolume, past the 64-bit masks) and its grid params.
  kVolActive,
  kVolEngaged,
  kVolPosition, // %: heel 0 .. toe 100 (map it to an expression pedal)
  kVolHeel, // dB at full heel (-60 = silent)
  kVolTaper, // pedals::Volume::Taper
  kGridCell64,
  kGridIn64,
  kGridInHi64,
  // 1.93.0: the second copies of fifteen more pedals (ids chaingrid::kFirstLateCopy2.., "GATE 2"): their grid
  // params...
  kGridCell65,
  kGridIn65,
  kGridInHi65,
  kGridCell66,
  kGridIn66,
  kGridInHi66,
  kGridCell67,
  kGridIn67,
  kGridInHi67,
  kGridCell68,
  kGridIn68,
  kGridInHi68,
  kGridCell69,
  kGridIn69,
  kGridInHi69,
  kGridCell70,
  kGridIn70,
  kGridInHi70,
  kGridCell71,
  kGridIn71,
  kGridInHi71,
  kGridCell72,
  kGridIn72,
  kGridInHi72,
  kGridCell73,
  kGridIn73,
  kGridInHi73,
  kGridCell74,
  kGridIn74,
  kGridInHi74,
  kGridCell75,
  kGridIn75,
  kGridInHi75,
  kGridCell76,
  kGridIn76,
  kGridInHi76,
  kGridCell77,
  kGridIn77,
  kGridInHi77,
  kGridCell78,
  kGridIn78,
  kGridInHi78,
  kGridCell79,
  kGridIn79,
  kGridInHi79,
  // ...and their own params, each a copy of its original's span in kCopySpans (see CopyParam). Older
  // states load them at their defaults.
  kLateCopyParams2First,
  kLateCopyParams2Last = kLateCopyParams2First + (kGateKeyHpf - kGateActive + 1) + (kTGKey - kTGActive + 1)
                         + (kSCompScHpf - kSCompActive + 1) + (kFlangerMix - kFlangerActive + 1)
                         + (kPhaserMix - kPhaserActive + 1) + (kFDMix - kFDActive + 1) + (kSkyFreeze - kSkyActive + 1)
                         + (kSprDecay - kSprActive + 1) + (kPDBright - kPDActive + 1) + (kHGPreBright - kHGPreActive + 1)
                         + (kPSWidth - kPSActive + 1) + (kDDTapDiv - kDDActive + 1) + (kADTapDiv - kADActive + 1)
                         + (kVolTaper - kVolActive + 1) + (kBendLevel - kBendActive + 1) - 1,
  // 1.94.0: LOOPER (LooperPedal.h; grid id chaingrid::kLooper). Its four footswitches are toggles: every
  // change of one is a press (a click in the popup flips it, and so does a MIDI footswitch on TOGGLE).
  kLooperActive,
  kLooperEngaged,
  kLooperRecPlay, // footswitch: pedals::Looper::kRecPlay
  kLooperStop, // footswitch: kStop
  kLooperUndo, // footswitch: kUndo
  kLooperClear, // footswitch: kClear
  kLooperLevel, // dB, the loop's playback level
  kLooperFeedback, // %: how much of the loop an overdub pass keeps
  kGridCell80,
  kGridIn80,
  kGridInHi80,
  // 1.95.0: FUZZ, VIBE, ROTARY and FREEZE (ClassicPedals.h; grid ids chaingrid::kFuzz .. kFreeze), then their
  // grid params. Older states load them at their defaults.
  kFuzzActive,
  kFuzzEngaged,
  kFuzzMode, // pedals::Fuzz::Mode
  kFuzzFuzz, // 0..10: gain
  kFuzzTone, // 0..10: dark .. bright
  kFuzzBias, // 0..10: starved .. fully fed
  kFuzzVolume, // dB
  kVibeActive,
  kVibeEngaged,
  kVibeMode, // pedals::Vibe::Mode
  kVibeSpeed, // Hz
  kVibeIntensity, // 0..10
  kVibeVolume, // dB
  kRotActive,
  kRotEngaged,
  kRotFast, // switch: Slow / Fast (a footswitch with MIDI learn)
  kRotBrake, // switch: stops the rotors
  kRotRamp, // 0..10: how quickly the rotors change speed (0 quick)
  kRotDrive, // 0..10
  kRotBalance, // 0..10: drum .. horn
  kRotWidth, // %
  kRotMix, // %
  kFrzActive,
  kFrzEngaged,
  kFrzHold, // switch: freezes what you just played (a footswitch with MIDI learn)
  kFrzStack, // switch: a new Hold layers on the old drone
  kFrzRise, // s
  kFrzFall, // s
  kFrzTone, // 0..10
  kFrzLevel, // dB: the drone
  kFrzDry, // %: your live playing
  kGridCell81,
  kGridCell82,
  kGridCell83,
  kGridCell84,
  kGridIn81,
  kGridIn82,
  kGridIn83,
  kGridIn84,
  kGridInHi81,
  kGridInHi82,
  kGridInHi83,
  kGridInHi84,
  // 1.95.0: CIRCUIT DRIVE (HYBRID + PREAMP): the lab's module drives the capture as its circuit would
  // (amprig::Setup::circuitDrive, CircuitDrive.h). Older states load it off.
  kAmpCircuitDrive,
  // 1.96.0: the grid's third saved mask word (chaingrid::Mask::SavedWord(2): ids 104..155), for every param
  // slot a grid id up to 155 can have, then Output's. Sized for all of them now, so a later id needs no new
  // params here (and nothing after this block moves). Older states load them at 0.
  kGridInTop0,
  kGridOutTop = kGridInTop0 + 155,
  // 1.96.0: the third copies of the 1.93.0 types ("GATE 3") and two copies each of PITCH RACK and the 1.95.0
  // pedals ("FUZZ 2", "FUZZ 3"): grid ids 85..109 (chaingrid::kCopyRuns[2] and [3])...
  kGridCell85,
  kGridCell86,
  kGridCell87,
  kGridCell88,
  kGridCell89,
  kGridCell90,
  kGridCell91,
  kGridCell92,
  kGridCell93,
  kGridCell94,
  kGridCell95,
  kGridCell96,
  kGridCell97,
  kGridCell98,
  kGridCell99,
  kGridCell100,
  kGridCell101,
  kGridCell102,
  kGridCell103,
  kGridCell104,
  kGridCell105,
  kGridCell106,
  kGridCell107,
  kGridCell108,
  kGridCell109,
  kGridIn85,
  kGridIn86,
  kGridIn87,
  kGridIn88,
  kGridIn89,
  kGridIn90,
  kGridIn91,
  kGridIn92,
  kGridIn93,
  kGridIn94,
  kGridIn95,
  kGridIn96,
  kGridIn97,
  kGridIn98,
  kGridIn99,
  kGridIn100,
  kGridIn101,
  kGridIn102,
  kGridIn103,
  kGridIn104,
  kGridIn105,
  kGridIn106,
  kGridIn107,
  kGridIn108,
  kGridIn109,
  kGridInHi85,
  kGridInHi86,
  kGridInHi87,
  kGridInHi88,
  kGridInHi89,
  kGridInHi90,
  kGridInHi91,
  kGridInHi92,
  kGridInHi93,
  kGridInHi94,
  kGridInHi95,
  kGridInHi96,
  kGridInHi97,
  kGridInHi98,
  kGridInHi99,
  kGridInHi100,
  kGridInHi101,
  kGridInHi102,
  kGridInHi103,
  kGridInHi104,
  kGridInHi105,
  kGridInHi106,
  kGridInHi107,
  kGridInHi108,
  kGridInHi109,
  // ...and their own params (see CopyParam). Older states load them at their defaults.
  kLateCopyParams3First,
  kLateCopyParams3Last = kLateCopyParams3First + (kLateCopyParams2Last - kLateCopyParams2First + 1) - 1,
  kLateCopyParams4First,
  kLateCopyParams4Last = kLateCopyParams4First
                         + 2 * ((kPRSplice - kPRActive + 1) + (kFuzzVolume - kFuzzActive + 1) + (kVibeVolume - kVibeActive + 1)
                                + (kRotMix - kRotActive + 1) + (kFrzDry - kFrzActive + 1))
                         - 1,
  kNumParams
};

// A MODULAR chassis bay's module param (bay 0 = A, 1 = B) and its knobs (TUBE LAB's; LabParam gives TUBE
// LAB 2's). A bay's module param is an index into the modules, module::ModuleId - 1 (Tube Lab isn't one).
constexpr int kModKnobs = 5;
constexpr int ModBayParam(int bay) { return bay == 0 ? kTubeModA : kTubeModB; }
constexpr int ModKnobParam(int bay, int knob) { return kTubeModKnobFirst + bay * kModKnobs + knob; }
static_assert(kModKnobs == tube::module::kNumKnobs, "a bay knob per module knob");

// A chassis socket's param (1.68.0): socket k (0, 1 = V5, V6), field one of these (TUBE LAB's; LabParam
// gives TUBE LAB 2's).
enum SocketField
{
  kSockRole = 0, // Off / Gain / Follower / Boost
  kSockTube, // 12AX7 / 12AT7 / 12AU7 / 5751
  kSockGain,
  kSockBias,
  kSockCap,
  kSockPlateCap,
  kSockCouple,
  kSocketFields
};
constexpr int SocketParam(int k, int field) { return kTubeSockFirst + k * kSocketFields + field; }
static_assert(kTubeSockLast - kTubeSockFirst + 1 == 2 * kSocketFields, "2 sockets x kSocketFields");
// The chassis's own params, TUBE LAB's and TUBE LAB 2's (each block the same length, in the same order).
constexpr int kTubeChassisFirst = kTubeSockFirst, kTubeChassisLast = kTubeQuad;
constexpr int kLab2ChassisFirst = kLab2SockFirst, kLab2ChassisLast = kLab2Quad;
static_assert(kLab2ChassisLast - kLab2ChassisFirst == kTubeChassisLast - kTubeChassisFirst, "same layout");

// An EQ band's param: first = kProEqBandFirst or kOutEqBandFirst, field 0 On, 1 Freq, 2 Gain, 3 Q.
constexpr int EqBandParam(int first, int band, int field) { return first + band * 4 + field; }
// A band's Type (field 0) or Slope (field 1) param: first = kProEqBandExtFirst or kOutEqBandExtFirst.
constexpr int EqBandExtParam(int first, int band, int field) { return first + band * 2 + field; }

// A grid block's cell and input-cable params, by block id (not Input).
constexpr int kLateGridCell[] = {kGridCell32, kGridCell33, kGridCell34, kGridCell35,
                                 kGridCell36, kGridCell37, kGridCell38, kGridCell39, kGridCell40,
                                 kGridCell41, kGridCell42, kGridCell43, kGridCell44, kGridCell45,
                                 kGridCell46, kGridCell47, kGridCell48, kGridCell49, kGridCell50,
                                 kGridCell51, kGridCell52, kGridCell53, kGridCell54, kGridCell55,
                                 kGridCell56, kGridCell57, kGridCell58, kGridCell59, kGridCell60,
                                 kGridCell61, kGridCell62, kGridCell63, kGridCell64,
                                 kGridCell65, kGridCell66, kGridCell67, kGridCell68, kGridCell69, kGridCell70, kGridCell71, kGridCell72, kGridCell73, kGridCell74, kGridCell75, kGridCell76, kGridCell77, kGridCell78, kGridCell79, kGridCell80,
                                 kGridCell81, kGridCell82, kGridCell83, kGridCell84,
                                 kGridCell85, kGridCell86, kGridCell87, kGridCell88, kGridCell89, kGridCell90, kGridCell91, kGridCell92, kGridCell93, kGridCell94, kGridCell95, kGridCell96, kGridCell97, kGridCell98, kGridCell99, kGridCell100, kGridCell101, kGridCell102, kGridCell103, kGridCell104, kGridCell105, kGridCell106, kGridCell107, kGridCell108, kGridCell109};
constexpr int kLateGridIn[] = {kGridIn32, kGridIn33, kGridIn34, kGridIn35, kGridIn36,
                               kGridIn37, kGridIn38, kGridIn39, kGridIn40, kGridIn41, kGridIn42,
                               kGridIn43, kGridIn44, kGridIn45, kGridIn46, kGridIn47, kGridIn48, kGridIn49,
                               kGridIn50, kGridIn51, kGridIn52, kGridIn53, kGridIn54, kGridIn55, kGridIn56,
                               kGridIn57, kGridIn58, kGridIn59, kGridIn60, kGridIn61, kGridIn62, kGridIn63, kGridIn64,
                               kGridIn65, kGridIn66, kGridIn67, kGridIn68, kGridIn69, kGridIn70, kGridIn71, kGridIn72, kGridIn73, kGridIn74, kGridIn75, kGridIn76, kGridIn77, kGridIn78, kGridIn79, kGridIn80,
                               kGridIn81, kGridIn82, kGridIn83, kGridIn84,
                               kGridIn85, kGridIn86, kGridIn87, kGridIn88, kGridIn89, kGridIn90, kGridIn91, kGridIn92, kGridIn93, kGridIn94, kGridIn95, kGridIn96, kGridIn97, kGridIn98, kGridIn99, kGridIn100, kGridIn101, kGridIn102, kGridIn103, kGridIn104, kGridIn105, kGridIn106, kGridIn107, kGridIn108, kGridIn109};
// 1.88.0: GridInHi of the ids past the 63 slots kGridInHi0 was sized for.
constexpr int kNumGridHiSlots63 = kGridOutHi - kGridInHi0;
constexpr int kLateGridInHi[] = {kGridInHi64, kGridInHi65, kGridInHi66, kGridInHi67, kGridInHi68, kGridInHi69, kGridInHi70, kGridInHi71, kGridInHi72, kGridInHi73, kGridInHi74, kGridInHi75, kGridInHi76, kGridInHi77, kGridInHi78, kGridInHi79, kGridInHi80, kGridInHi81, kGridInHi82, kGridInHi83, kGridInHi84,
                                 kGridInHi85, kGridInHi86, kGridInHi87, kGridInHi88, kGridInHi89, kGridInHi90, kGridInHi91, kGridInHi92, kGridInHi93, kGridInHi94, kGridInHi95, kGridInHi96, kGridInHi97, kGridInHi98, kGridInHi99, kGridInHi100, kGridInHi101, kGridInHi102, kGridInHi103, kGridInHi104, kGridInHi105, kGridInHi106, kGridInHi107, kGridInHi108, kGridInHi109};
// The 1.44.0 pedals' params, first to last (older states load them at their defaults).
constexpr int kNewPedalParamsFirst = kSkyActive, kNewPedalParamsLast = kHGPreBright;
// The 1.52.0 GATE and PRO COMP params, first to last (older states load them at their defaults).
constexpr int kDynamicsParamsFirst = kGateActive, kDynamicsParamsLast = kSCompScHpf;
// The 1.66.0 pedals' params, first to last (older states load them at their defaults).
constexpr int kMorePedalParamsFirst = kTGActive, kMorePedalParamsLast = kSprDecay;
// The 1.71.0 tap tempo params, first to last (older states load them at their defaults).
constexpr int kTempoParamsFirst = kTempoBPM, kTempoParamsLast = kTapeTapDiv;
// The 1.76.0 PITCH RACK's params, first to last (older states load them at their defaults).
constexpr int kPitchRackParamsFirst = kPRActive, kPitchRackParamsLast = kPRSplice;
// The 1.84.0 BEND, PITCH SHIFT, DUAL DELAY and AMBIENT DLY params, first to last (older states load them at
// their defaults).
constexpr int kPitchDelayParamsFirst = kBendActive, kPitchDelayParamsLast = kADTapDiv;
constexpr int kAmpRigParamsFirst = kAmpEngine, kAmpRigParamsLast = kAmpLab; // 1.86.0
constexpr int kVolumeParamsFirst = kVolActive, kVolumeParamsLast = kVolTaper; // 1.88.0
constexpr int kLooperParamsFirst = kLooperActive, kLooperParamsLast = kLooperFeedback; // 1.94.0
constexpr int kClassicParamsFirst = kFuzzActive, kClassicParamsLast = kFrzDry; // 1.95.0: FUZZ .. FREEZE
// The LOOPER's footswitches, in pedals::Looper::Action order.
constexpr int kLooperSwitches[pedals::Looper::kNumActions] = {kLooperRecPlay, kLooperStop, kLooperUndo, kLooperClear};
// 1.67.0: every Tube Lab param TUBE LAB 2 has its own copy of (all but Active and the old Slot). LAB 2's
// copy of kTubeLabParams[i] is kLab2First + i.
constexpr int kTubeLabParams[] = {kTubeEngaged, kTubeDrive, kTubeBias, kTubeBloom, kTubeBright,
                                  kTubeMix, kTubeOutput, kTubeCircuit, kTubeCathodeCap, kTubePlate,
                                  kTubePlateCap, kTubeSagOn, kTubeSagSupply, kTubeSagTime, kTubeStage2,
                                  kTubeGain2, kTubeBias2, kTubeCap2, kTubePlateCap2, kTubeCouple,
                                  kTubePower, kTubeMaster, kTubePowerSag, kTubeFeedback, kTubePresence,
                                  kTube6L6, kTubeSpeakerLoad, kTubeStack, kTubeBass, kTubeMid,
                                  kTubeTreble, kTubeScreenSquish, kTubeSharedSupply, kTubeOTSaturation, kTubeCoilHeat,
                                  kTubeFeelDepth, kTubeEconomy, kTubeTouch, kTubeRipple, kTubeRippleAmount,
                                  kTubeRippleMix, kTubeCathodeFollower, kTubeCathodeBias, kTubeSpeakerFeedback, kTubeResonance,
                                  kTubeHighQuality, kTubeVariac, kTubeBiasPot, kTubePreampAge, kTubePowerAge,
                                  kTubeCanFail, kTubeCapture};
constexpr int kNumLabParams = (int)(sizeof(kTubeLabParams) / sizeof(int));
static_assert(kNumLabParams == kLab2Last - kLab2First + 1, "TUBE LAB 2 copies every kTubeLabParams entry");
// A Tube Lab param of lab 0 (TUBE LAB) or lab 1 (TUBE LAB 2). Any other param is its own.
constexpr int LabParam(int lab, int p)
{
  if (lab == 0)
    return p;
  if (p >= kTubeChassisFirst && p <= kTubeChassisLast) // 1.68.0: the chassis's
    return kLab2ChassisFirst + (p - kTubeChassisFirst);
  if (p >= kTubeModFirst && p <= kTubeModLast) // 1.72.0: the MODULAR chassis's
    return kLab2ModFirst + (p - kTubeModFirst);
  for (int i = 0; i < kNumLabParams; i++)
    if (kTubeLabParams[i] == p)
      return kLab2First + i;
  return p;
}
// TUBE LAB's param that a TUBE LAB 2 param copies, or -1.
constexpr int Lab2Base(int p)
{
  if (p >= kLab2ChassisFirst && p <= kLab2ChassisLast)
    return kTubeChassisFirst + (p - kLab2ChassisFirst);
  if (p >= kLab2ModFirst && p <= kLab2ModLast)
    return kTubeModFirst + (p - kLab2ModFirst);
  return p >= kLab2First && p <= kLab2Last ? kTubeLabParams[p - kLab2First] : -1;
}
static_assert(sizeof(kLateGridCell) / sizeof(int) == chaingrid::kNumParamSlots - kNumGridSlots32,
              "every id past 31 needs its grid params");
constexpr int GridCellParam(int id)
{
  const int slot = chaingrid::ParamSlot(id);
  return slot < kNumGridSlots32 ? kGridCell0 + slot : kLateGridCell[slot - kNumGridSlots32];
}
constexpr int GridInParam(int id)
{
  const int slot = chaingrid::ParamSlot(id);
  return slot < kNumGridSlots32 ? kGridIn0 + slot : kLateGridIn[slot - kNumGridSlots32];
}
// 1.82.0: a mask's second saved word (chaingrid::Mask::SavedWord(1)).
constexpr int GridInHiParam(int id)
{
  const int slot = chaingrid::ParamSlot(id);
  return slot < kNumGridHiSlots63 ? kGridInHi0 + slot : kLateGridInHi[slot - kNumGridHiSlots63];
}
static_assert(sizeof(kLateGridInHi) / sizeof(int) == chaingrid::kNumParamSlots - kNumGridHiSlots63,
              "every id past slot 62 needs its GridInHi");
// 1.96.0: a mask's third saved word (chaingrid::Mask::SavedWord(2)).
constexpr int GridInTopParam(int id) { return kGridInTop0 + chaingrid::ParamSlot(id); }
static_assert(kGridOutTop - kGridInTop0 >= chaingrid::kNumParamSlots, "every id has its GridInTop");
// The params a destination's cable mask is saved in (dst: a grid id, or chaingrid::kOutput), word by word.
struct GridMaskParams
{
  int word[chaingrid::Mask::kSavedWords];
};
constexpr GridMaskParams GridMaskParamsOf(int dst)
{
  return dst == chaingrid::kOutput ? GridMaskParams{{kGridOut, kGridOutHi, kGridOutTop}}
                                   : GridMaskParams{{GridInParam(dst), GridInHiParam(dst), GridInTopParam(dst)}};
}

// 1.82.0: the late pedals' copies. Each copy has its own copy of the original's params in these spans
// (On, Engaged, knobs, and its tap division); CopyParam(id, p) is copy id's version of the original's
// param p (p itself for the original, or a param the copies share).
struct ParamSpan
{
  int first, last;
};
constexpr int kMaxCopySpans = 3;
// Every late pedal type that has copies, and the spans of its params each copy has its own of.
struct CopySpans
{
  int type;
  ParamSpan spans[kMaxCopySpans];
};
constexpr CopySpans kCopySpans[] = {
  {chaingrid::kWah, {{kWahActive, kWahLevel}, {0, -1}, {0, -1}}},
  {chaingrid::kProEq, {{kProEqActive, kProEqBandLast}, {kProEqTrim, kProEqTrim}, {kProEqBandExtFirst, kProEqBandExtLast}}},
  {chaingrid::kDigiDelay, {{kDigiActive, kDigiLevel}, {kDigiTapDiv, kDigiTapDiv}, {0, -1}}},
  {chaingrid::kAnalogDelay, {{kAnaActive, kAnaWidth}, {kAnaTapDiv, kAnaTapDiv}, {0, -1}}},
  {chaingrid::kTapeEcho, {{kTapeActive, kTapeDrive}, {kTapeTapDiv, kTapeTapDiv}, {0, -1}}},
  {chaingrid::kGate, {{kGateActive, kGateKeyHpf}, {0, -1}, {0, -1}}},
  {chaingrid::kTrackGate, {{kTGActive, kTGKey}, {0, -1}, {0, -1}}},
  {chaingrid::kStudioComp, {{kSCompActive, kSCompScHpf}, {0, -1}, {0, -1}}},
  {chaingrid::kFlanger, {{kFlangerActive, kFlangerMix}, {0, -1}, {0, -1}}},
  {chaingrid::kPhaser, {{kPhaserActive, kPhaserMix}, {0, -1}, {0, -1}}},
  {chaingrid::kFlangerDoubler, {{kFDActive, kFDMix}, {0, -1}, {0, -1}}},
  {chaingrid::kSkyVerb, {{kSkyActive, kSkyFreeze}, {0, -1}, {0, -1}}},
  {chaingrid::kSpringVerb, {{kSprActive, kSprDecay}, {0, -1}, {0, -1}}},
  {chaingrid::kTightDrive, {{kPDActive, kPDBright}, {0, -1}, {0, -1}}},
  {chaingrid::kHiGainPreamp, {{kHGPreActive, kHGPreBright}, {0, -1}, {0, -1}}},
  {chaingrid::kPitchShift, {{kPSActive, kPSWidth}, {0, -1}, {0, -1}}},
  {chaingrid::kDualDelay, {{kDDActive, kDDTapDiv}, {0, -1}, {0, -1}}},
  {chaingrid::kAmbientDelay, {{kADActive, kADTapDiv}, {0, -1}, {0, -1}}},
  {chaingrid::kVolume, {{kVolActive, kVolTaper}, {0, -1}, {0, -1}}},
  {chaingrid::kBend, {{kBendActive, kBendLevel}, {0, -1}, {0, -1}}},
  // 1.96.0
  {chaingrid::kPitchRack, {{kPRActive, kPRSplice}, {0, -1}, {0, -1}}},
  {chaingrid::kFuzz, {{kFuzzActive, kFuzzVolume}, {0, -1}, {0, -1}}},
  {chaingrid::kVibe, {{kVibeActive, kVibeVolume}, {0, -1}, {0, -1}}},
  {chaingrid::kRotary, {{kRotActive, kRotMix}, {0, -1}, {0, -1}}},
  {chaingrid::kFreeze, {{kFrzActive, kFrzDry}, {0, -1}, {0, -1}}}};
// Pedal type `type`'s spans (nullptr: it has no copies).
constexpr const ParamSpan* CopySpansOf(int type)
{
  for (const CopySpans& c : kCopySpans)
    if (c.type == type)
      return c.spans;
  return nullptr;
}
// How many params each copy of `type` has.
constexpr int CopyTypeParams(int type)
{
  int n = 0;
  if (const ParamSpan* spans = CopySpansOf(type))
    for (int s = 0; s < kMaxCopySpans; s++)
      n += spans[s].last - spans[s].first + 1;
  return n;
}
// Each copy run's params (chaingrid::kCopyRuns): its copies', type by type and copy by copy, from here.
constexpr int kCopyRunParamsFirst[chaingrid::kNumCopyRuns] = {kLateCopyParams0, kLateCopyParams2First,
                                                              kLateCopyParams3First, kLateCopyParams4First};
constexpr int kCopyRunParamsLast[chaingrid::kNumCopyRuns] = {kLateCopyParamsLast, kLateCopyParams2Last,
                                                             kLateCopyParams3Last, kLateCopyParams4Last};
// Late copy `id`'s first param.
constexpr int CopyParamsFirst(int id)
{
  const int r = chaingrid::CopyRunOf(id);
  const chaingrid::CopyRun& run = chaingrid::kCopyRuns[r];
  const int t = (id - run.firstId) / run.copies, k = (id - run.firstId) % run.copies;
  int base = kCopyRunParamsFirst[r];
  for (int u = 0; u < t; u++)
    base += run.copies * CopyTypeParams(run.types[u]);
  return base + k * CopyTypeParams(run.types[t]);
}
constexpr bool CopyRunParamsFit()
{
  for (int r = 0; r < chaingrid::kNumCopyRuns; r++)
  {
    const chaingrid::CopyRun& run = chaingrid::kCopyRuns[r];
    const int last = run.firstId + run.NumIds() - 1;
    if (CopyParamsFirst(last) + CopyTypeParams(chaingrid::PedalType(last)) - 1 != kCopyRunParamsLast[r])
      return false;
    for (int t = 0; t < run.numTypes; t++)
      if (CopySpansOf(run.types[t]) == nullptr)
        return false;
  }
  return true;
}
static_assert(CopyRunParamsFit(), "every copy run's params fill its block, and every copied type has spans");
constexpr int CopyParam(int id, int p)
{
  if (!chaingrid::IsLateCopy(id))
    return p;
  const ParamSpan* spans = CopySpansOf(chaingrid::PedalType(id));
  int idx = CopyParamsFirst(id);
  for (int s = 0; s < kMaxCopySpans; s++)
  {
    if (p >= spans[s].first && p <= spans[s].last)
      return idx + (p - spans[s].first);
    idx += spans[s].last - spans[s].first + 1;
  }
  return p;
}
// The reverse: the original's param that copy param p copies (-1 if p isn't a copy's).
constexpr int CopyParamBase(int p)
{
  int r = 0;
  while (r < chaingrid::kNumCopyRuns && (p < kCopyRunParamsFirst[r] || p > kCopyRunParamsLast[r]))
    r++;
  if (r == chaingrid::kNumCopyRuns)
    return -1;
  const chaingrid::CopyRun& run = chaingrid::kCopyRuns[r];
  for (int id = run.firstId; id < run.firstId + run.NumIds(); id++)
  {
    const ParamSpan* spans = CopySpansOf(chaingrid::PedalType(id));
    int idx = p - CopyParamsFirst(id);
    if (idx < 0 || idx >= CopyTypeParams(chaingrid::PedalType(id)))
      continue;
    for (int s = 0; s < kMaxCopySpans; s++)
    {
      if (idx <= spans[s].last - spans[s].first)
        return spans[s].first + idx;
      idx -= spans[s].last - spans[s].first + 1;
    }
  }
  return -1;
}
static_assert(CopyParamBase(CopyParam(chaingrid::PedalCopyId(chaingrid::kFreeze, 2), kFrzDry)) == kFrzDry
                && CopyParamBase(CopyParam(chaingrid::PedalCopyId(chaingrid::kGate, 2), kGateKeyHpf)) == kGateKeyHpf
                && CopyParam(chaingrid::PedalCopyId(chaingrid::kFreeze, 2), kFrzDry) == kLateCopyParams4Last,
              "copy params round-trip");
// The extra cab blocks, as indices 0, 1 into mExtraCabIR etc.
constexpr int kNumExtraCabs = 2;
constexpr int ExtraCabIndex(int id) { return id == chaingrid::kCab2 ? 0 : id == chaingrid::kCab3 ? 1 : -1; }
static_assert(GridCellParam(chaingrid::kPhaser) == kGridIn0 - 1, "ids up to 31 keep their grid params");

// SerializeState writes params [0, kNumPositionalParams) positionally (as every 1.x state on disk
// already has them), and every param after that by name in its own "###ExtraParamsV1###" section,
// so states saved before a param existed still line up (and older builds just ignore the section).
constexpr int kNumPositionalParams = kTubeActive;

// The Tube Lab's Circuit+ controls (1.45.0; presets and old states turn them off).
constexpr int kTubeCircuitPlusParams[] = {kTubeCathodeFollower, kTubeCathodeBias, kTubeSpeakerFeedback,
                                          kTubeResonance};

// The SPEAKER LAB page's shared state (SpeakerLabControls.h): reading the params, moving a mic, the
// selection and the 3D camera.
namespace speakerlab
{
struct Model
{
  std::function<cab::CabLabParams()> params;
  std::function<void(int mic, double x, double y, double z)> setMic; // metres
  std::function<void(int mic)> select;
  std::function<void(int cab)> selectCab; // 1.61.0
  int* selected = nullptr;
  int* selectedCab = nullptr; // 1.61.0
  float* yaw = nullptr;
  float* pitch = nullptr;
  std::function<void()> redrawViews; // After an orbit (no param changes)
  // 1.89.0: the amp head on cab 1 (a labart::kHeads index: it follows the AMP), and whether the views draw the
  // renders (true) or the vector drawings (LINES; UI-only, not saved).
  std::function<int()> ampHead;
  bool* rendered = nullptr;
};
} // namespace speakerlab

// A SPEAKER LAB mic's param: mic 0..3, field 0 On, 1 Type, 2 X, 3 Y, 4 Z (cm), 5 Level, 6 Pan, 7 Invert.
constexpr int kNumLabMicFields = 8;
constexpr int LabMicParam(int mic, int field) { return kLabMicFirst + mic * kNumLabMicFields + field; }

// The Tube Lab bench (1.58.0): older states load it at stock, and (since 1.63.0) so do Tube Lab presets:
// they were voiced on a stock bench.
constexpr int kTubeBenchParams[] = {kTubeVariac, kTubeBiasPot, kTubePreampAge, kTubePowerAge};
// The OUTPUT page's 1.58.0 controls (older states load them at their defaults).
constexpr int kOutputPageParams[] = {kLimiterCeiling, kLimiterRelease, kOutputWidth, kOutputWiden};

// The Tube Lab's Real Feel switches (presets and old states turn them off).
constexpr int kTubeRealFeelParams[] = {kTubeScreenSquish, kTubeSharedSupply, kTubeOTSaturation, kTubeCoilHeat,
                                       kTubeRipple};

// 20 total chain blocks: room for AMP, CAB, and every pedal to be freely repositioned. This is
// just an integer range and grid layout math -- there's no real technical ceiling on slot count;
// grow it further whenever more room is actually needed.
constexpr int kPedalSlotMin = -9;
constexpr int kPedalSlotMax = 10;
constexpr int kNumChainSlots = kPedalSlotMax - kPedalSlotMin + 1;
// The rack wraps into this many rows once a single row would make every chip too cramped to
// read/hit reliably -- 20 slots in one row was the trigger for this.
constexpr int kChainRows = 2;
constexpr int kSlotsPerChainRow = (kNumChainSlots + kChainRows - 1) / kChainRows;
// Built-in pedals' (and CAB's) own Slot params stop one short of kPedalSlotMax -- not because
// anything's still reserved there (AMP and CAB both became freely draggable, so nothing is pinned
// to a fixed slot anymore), but to keep the same conservative param range that was already in use,
// since nothing forces revisiting it now that the reservation it was protecting is gone.
constexpr int kMaxDraggablePedalSlot = kPedalSlotMax - 1;
// AMP is draggable too, but only within [0, kMaxDraggablePedalSlot] -- never negative. This
// guarantees AMP's own slot is always strictly greater than any NAM-capture pedal's slot (which
// tops out at kNamPedalSlotMax = -1, see below), so the mono/stereo split in ProcessBlock (drawn at
// "<= AMP's slot" vs. "> AMP's slot") never accidentally strands a NAM pedal -- which is hard-coded
// mono internally -- on the stereo side, regardless of where AMP gets dragged to.
constexpr int kAmpSlotMin = 0;
constexpr int kAmpSlotMax = kMaxDraggablePedalSlot;
// _SelectBlock's blockId sentinel for "the CAB block's popup is open" (pedals use 0..kNumPedals-1,
// -1 means no popup open).
constexpr int kCabBlockId = -2;
// _SelectBlock's blockId sentinel for "the AMP block's popup is open". Was -3 as a bare literal
// on the AMP chip's own construction (chip IDs just need to be distinct from pedal indices and
// kCabBlockId); named now that it also drives the popup, same as kCabBlockId does for CAB.
constexpr int kAmpBlockId = -3;
// _SelectBlock's blockId sentinel for "the FX loop's popup is open" (either LOOP chip opens it;
// -4 and -5 are those chips' own ids).
constexpr int kLoopBlockId = -6;
// The Amp popup is user-resizable (see mAmpPopupWidth/Height, NAMResizeGripControl) -- these are
// just the floor so a drag can't shrink it down to something the knobs can't fit in. The ceiling
// is always "whatever's left of the current window", computed fresh each time since the window
// itself can be resized independently (host corner-resizer).
constexpr float kAmpPopupMinWidth = 360.f;
constexpr float kAmpPopupMinHeight = 200.f;
// NAM pedals are mono-only, so they're restricted to the pre-amp side of the chain -- and since
// kNamPedalSlotMax (-1) is always < kAmpSlotMin (0), they can never end up on the wrong side of
// AMP's own (now-draggable) position.
constexpr int kNamPedalSlotMin = kPedalSlotMin;
constexpr int kNamPedalSlotMax = -1;
constexpr int kNumBuiltInPedals = 9;
// The Tube Lab and CAB LAB are the last built-in pedals; the NAM-file pedals follow at
// kNumBuiltInPedals + 0/1.
constexpr int kTubePedalIdx = 7;
constexpr int kCabLabPedalIdx = 8;
constexpr int kNumNamPedals = 2;
constexpr int kNumPedals = kNumBuiltInPedals + kNumNamPedals;
// DSP-only sentinels identifying CAB and the FX Loop Send/Return blocks within ProcessBlock's
// unified pedalIdx dispatch (applyPedal) -- distinct from kCabBlockId, which is a UI-only sentinel
// for _SelectBlock's popup selection (Loop Send/Return have no popup, so need no such sentinel).
constexpr int kCabPedalIdx = kNumPedals;
constexpr int kLoopSendPedalIdx = kNumPedals + 1;
constexpr int kLoopReturnPedalIdx = kNumPedals + 2;
// The chain grid's block ids line up with the pedal indices and the DSP sentinels above.
static_assert(chaingrid::kNumPedalBlocks == kNumPedals, "grid block ids must match kPedals");
static_assert(chaingrid::kCab == kCabPedalIdx && chaingrid::kLoopSend == kLoopSendPedalIdx
                && chaingrid::kLoopReturn == kLoopReturnPedalIdx,
              "grid block ids must match the DSP sentinels");
// Loop Send/Return read/write the aux I/O bus (see PLUG_CHANNEL_IO) at whatever index the main
// bus's channel count ends at -- i.e. right after the main stereo pair.
constexpr int kLoopBusChannelOffset = 2;
// Settings > DSP (1.81.0): the most cores EXTENDED DSP spreads parallel blocks over (the audio thread
// plus kMaxDspCores - 1 workers).
constexpr int kMaxDspCores = 4;

const int numKnobs = 6;

enum ECtrlTags
{
  kCtrlTagModelFileBrowser = 0,
  kCtrlTagIRFileBrowser,
  kCtrlTagInputMeter,
  kCtrlTagOutputMeter,
  kCtrlTagInputMeterLabel,
  kCtrlTagOutputMeterLabel,
  kCtrlTagSettingsBox,
  kCtrlTagOutputMode,
  kCtrlTagCalibrateInput,
  kCtrlTagInputCalibrationLevel,
  kCtrlTagSlimmableIcon,
  kCtrlTagSlimOverlayBackdrop,
  kCtrlTagSlimKnob,
  kCtrlTagTunerBox,
  kCtrlTagTunerDisplay,
  kCtrlTagPedalboardBox,
  kCtrlTagIRFileBrowserR,
  kCtrlTagTubeCurve,
  kCtrlTagCabLabIRName,
  kCtrlTagTubeDebug,
  kCtrlTagOutEqPage, // 1.46.0: the Output EQ page
  kCtrlTagOutputPage, // 1.58.0: the OUTPUT page and its meters
  kCtrlTagSpeakerLab, // 1.59.0: the SPEAKER LAB page
  kCtrlTagPedalDrawer, // 1.60.0: the PEDALS drawer's panel
  kCtrlTagCabLabIR2Name, // 1.61.0: CAB LAB cab 2's IR name (SPEAKER LAB page)
  kCtrlTagCabLabIR1Name, // ...and cab 1's, on the same page
  kCtrlTagTubeChassis, // 1.62.0: the PREAMP CHASSIS page
  kCtrlTagLab2CaptureName, // 1.67.0: TUBE LAB 2's capture file name
  kCtrlTagLimiterGR,
  kCtrlTagOutCorrelation,
  kCtrlTagCab2IRName, // 1.36.0: CAB 2 / CAB 3's loaded IR names
  kCtrlTagCab3IRName,
  kCtrlTagTuneButton, // 1.43.0: MIDI-learnable (the tuner page)
  kCtrlTagMidiLearn, // 1.43.0: the MIDI learn overlay
  kCtrlTagTapButton, // 1.71.0: MIDI-learnable (tap tempo)
  kCtrlTagAmpPlacement, // 1.86.0: the merged AMP's engine row (enabled per engine)
  kCtrlTagAmpLab,
  kCtrlTagAmpMix,
  kCtrlTagAmpCircuitDrive, // 1.95.0
  kCtrlTagAmpEditLab,
  kNumCtrlTags
};

enum EMsgTags
{
  // These tags are used from UI -> DSP
  kMsgTagClearModel = 0,
  kMsgTagClearIR,
  kMsgTagClearIR_R,
  kMsgTagHighlightColor,
  // The following tags are from DSP -> UI
  kMsgTagLoadFailed,
  kMsgTagLoadedModel,
  kMsgTagLoadedIR,
  kMsgTagClearedDisplay,
  kMsgTagTunerUpdate,
  kNumMsgTags
};

// Number of A/B amp slots
constexpr int kNumABSlots = 2;

// Get the sample rate of a NAM model.
// Sometimes, the model doesn't know its own sample rate; this wrapper guesses 48k based on the way that most
// people have used NAM in the past.
double GetNAMSampleRate(const std::unique_ptr<nam::DSP>& model)
{
  // Some models are from when we didn't have sample rate in the model.
  // For those, this wraps with the assumption that they're 48k models, which is probably true.
  const double assumedSampleRate = 48000.0;
  const double reportedEncapsulatedSampleRate = model->GetExpectedSampleRate();
  const double encapsulatedSampleRate =
    reportedEncapsulatedSampleRate <= 0.0 ? assumedSampleRate : reportedEncapsulatedSampleRate;
  return encapsulatedSampleRate;
};

class ResamplingNAM : public nam::DSP
{
public:
  // Resampling wrapper around the NAM models
  ResamplingNAM(std::unique_ptr<nam::DSP> encapsulated, const double expected_sample_rate)
  : nam::DSP(encapsulated->NumInputChannels(), encapsulated->NumOutputChannels(), expected_sample_rate)
  , mEncapsulated(std::move(encapsulated))
  , mResampler(GetNAMSampleRate(mEncapsulated))
  {
    // Assign the encapsulated object's processing function  to this object's member so that the resampler can use it:
    auto ProcessBlockFunc = [&](NAM_SAMPLE** input, NAM_SAMPLE** output, int numFrames) {
      mEncapsulated->process(input, output, numFrames);
    };
    mBlockProcessFunc = ProcessBlockFunc;

    // Get the other information from the encapsulated NAM so that we can tell the outside world about what we're
    // holding.
    if (mEncapsulated->HasLoudness())
    {
      SetLoudness(mEncapsulated->GetLoudness());
    }
    if (mEncapsulated->HasInputLevel())
    {
      SetInputLevel(mEncapsulated->GetInputLevel());
    }
    if (mEncapsulated->HasOutputLevel())
    {
      SetOutputLevel(mEncapsulated->GetOutputLevel());
    }

    // NOTE: prewarm samples doesn't mean anything--we can prewarm the encapsulated model as it likes and be good to
    // go.
    // _prewarm_samples = 0;

    // And be ready
    int maxBlockSize = 2048; // Conservative
    Reset(expected_sample_rate, maxBlockSize);
  };

  ~ResamplingNAM() = default;

  void prewarm() override { mEncapsulated->prewarm(); };

  void process(NAM_SAMPLE** input, NAM_SAMPLE** output, const int num_frames) override
  {
    if (num_frames > mMaxExternalBlockSize)
      // We can afford to be careful
      throw std::runtime_error("More frames were provided than the max expected!");

    if (!NeedToResample())
    {
      mEncapsulated->process(input, output, num_frames);
    }
    else
    {
      mResampler.ProcessBlock(input, output, num_frames, mBlockProcessFunc);
    }
  };

  int GetLatency() const { return NeedToResample() ? mResampler.GetLatency() : 0; };

  void Reset(const double sampleRate, const int maxBlockSize) override
  {
    mExpectedSampleRate = sampleRate;
    mMaxExternalBlockSize = maxBlockSize;
    mResampler.Reset(sampleRate, maxBlockSize);

    // Allocations in the encapsulated model (HACK)
    // Stolen some code from the resampler; it'd be nice to have these exposed as methods? :)
    const double mUpRatio = sampleRate / GetEncapsulatedSampleRate();
    const auto maxEncapsulatedBlockSize = static_cast<int>(std::ceil(static_cast<double>(maxBlockSize) / mUpRatio));
    mEncapsulated->ResetAndPrewarm(sampleRate, maxEncapsulatedBlockSize);
  };

  // So that we can let the world know if we're resampling (useful for debugging)
  double GetEncapsulatedSampleRate() const { return GetNAMSampleRate(mEncapsulated); };

  nam::SlimmableModel* GetSlimmableModel() { return dynamic_cast<nam::SlimmableModel*>(mEncapsulated.get()); }
  const nam::SlimmableModel* GetSlimmableModel() const
  {
    return dynamic_cast<const nam::SlimmableModel*>(mEncapsulated.get());
  }

private:
  bool NeedToResample() const { return GetExpectedSampleRate() != GetEncapsulatedSampleRate(); };
  // The encapsulated NAM
  std::unique_ptr<nam::DSP> mEncapsulated;

  // The resampling wrapper
  dsp::ResamplingContainer<NAM_SAMPLE, 1, 12> mResampler;

  // Used to check that we don't get too large a block to process.
  int mMaxExternalBlockSize = 0;

  // This function is defined to conform to the interface expected by the iPlug2 resampler.
  std::function<void(NAM_SAMPLE**, NAM_SAMPLE**, int)> mBlockProcessFunc;
};

class NeuralAmpModeler final : public iplug::Plugin
{
public:
  NeuralAmpModeler(const iplug::InstanceInfo& info);
  ~NeuralAmpModeler();

  void ProcessBlock(iplug::sample** inputs, iplug::sample** outputs, int nFrames) override;
  void ProcessMidiMsg(const iplug::IMidiMsg& msg) override;
  void OnReset() override;
  void OnIdle() override;

  bool SerializeState(iplug::IByteChunk& chunk) const override;
  int UnserializeState(const iplug::IByteChunk& chunk, int startPos) override;
  void OnUIOpen() override;
  // 1.89.1: Escape: closes the topmost full-window page, or else the open block popup. False if nothing was open.
  bool _HandleEscape();
  void LayoutUI(iplug::igraphics::IGraphics* pGraphics) override;
  // The standalone window was resized from outside the UI (maximize, restore, dragging its frame):
  // follow it, at the current scale. iPlug2's default ignores this, which left the UI at its old
  // size inside a maximized window with a white strip beside it. (Resize relayouts, since the
  // corner resizer is attached with layoutOnResize; needsPlatformResize = false avoids feedback.)
  void OnParentWindowResize(int width, int height) override
  {
    if (auto* pGraphics = GetUI())
    {
      const float scale = pGraphics->GetDrawScale();
      NAMDragLog("parent resize %d x %d (ui %d x %d, draw %.3f, screen %.3f)", width, height, pGraphics->Width(),
                 pGraphics->Height(), scale, pGraphics->GetScreenScale());
      pGraphics->Resize(static_cast<int>(std::lround(width / scale)), static_cast<int>(std::lround(height / scale)),
                        scale, false);
    }
  }
  bool OnHostRequestingSupportedViewConfiguration(int width, int height) override { return true; }

  void OnParamChange(int paramIdx) override;
  void OnParamChangeUI(int paramIdx, iplug::EParamSource source) override;
  bool OnMessage(int msgTag, int ctrlTag, int dataSize, const void* pData) override;

  // The loaded .nam file's name for a NAM pedal slot (0 or 1), or nullptr if none is loaded.
  // Used so the pedalboard/Quick FX chip can actually show which capture is in that slot, instead
  // of just a generic "NAM 1"/"NAM 2" label regardless of what's loaded.
  const char* GetNamPedalFileName(int slot) const
  {
    if (slot < 0 || slot >= kNumNamPedals || mNamPedalPath[slot].GetLength() == 0)
      return nullptr;
    return mNamPedalPath[slot].get_filepart();
  }

private:
#ifdef APP_API
  // Standalone-only persistence: a DAW build gets its state saved/restored by the host's project
  // file, so none of this applies there -- but the bare standalone .exe has no host to do that for
  // it, and previously just lost every knob/pedal/EQ setting on close. Autosave (throttled, so it
  // doesn't touch disk on every single knob tick) plus explicit named Save/Load Preset both reuse
  // the same SerializeState/UnserializeState this plugin already uses for DAW project save/load.
  void _GetAutosavePath(WDL_String& path) const;
  void _GetPresetsDir(WDL_String& path) const;
  bool _SaveStateToFile(const char* path) const; // Atomic (1.95.1): a failed write leaves the old file; false then
  bool _LoadStateFromFile(const char* path);
  // Called every OnIdle tick; actually writes to disk only if mStateDirty and enough idle ticks
  // have passed since the last write.
  void _AutosaveIfDirty();

  bool mStateDirty = true; // true at launch so a fresh install/first run gets an initial autosave.
  int mIdleTicksSinceDirty = 0;
#endif

  // Allocates mInputPointers and mOutputPointers
  void _AllocateIOPointers(const size_t nChans);
  // Moves DSP modules from staging area to the main area.
  // Also deletes DSP modules that are flagged for removal.
  // Exists so that we don't try to use a DSP module that's only
  // partially-instantiated.
  void _ApplyDSPStaging();
  // Deallocates mInputPointers and mOutputPointers
  void _DeallocateIOPointers();
  // Fallback that just copies inputs to outputs if mDSP doesn't hold a model.
  // Sizes based on mInputArray
  size_t _GetBufferNumChannels() const;
  size_t _GetBufferNumFrames() const;
  void _InitToneStack();
  // Builds a NAM capture for a sample rate, block size and Slim setting (any thread). Throws on a bad file.
  static std::unique_ptr<ResamplingNAM> _BuildModel(const WDL_String& dspFile, double sampleRate, int blockSize,
                                                    double slim);
  // The same, for the current rate, block size and Slim.
  std::unique_ptr<ResamplingNAM> _BuildModel(const WDL_String& dspFile) const;
  // 1.88.2: where a capture goes, and loading one the user picked without stalling the UI: it's built on a worker
  // thread and posted from OnIdle (_PollModelJobs), then `done` runs on the UI thread with "" or the error. Only the
  // newest pick per target is posted.
  enum class ModelTarget
  {
    Amp,
    NamPedal0,
    NamPedal1,
    Lab2
  };
  void _LoadModelInBackground(ModelTarget target, const WDL_String& path,
                              std::function<void(const std::string& error)> done);
  void _PollModelJobs();
  // Hands a built capture to the audio thread and records its path (UI thread).
  void _PostModel(ModelTarget target, const WDL_String& path, std::unique_ptr<ResamplingNAM> built);
  struct ModelJob
  {
    ModelTarget target = ModelTarget::Amp;
    uint64_t generation = 0;
    bool pack = false;
    double sampleRate = 0.0;
    WDL_String path;
    std::unique_ptr<ResamplingNAM> model;
    std::string error;
  };
  struct PendingModelJob
  {
    std::future<ModelJob> result;
    std::function<void(const std::string&)> done;
  };
  std::vector<PendingModelJob> mModelJobs;
  uint64_t mModelJobGeneration[4] = {};
  // Loads a NAM model and posts it to the audio thread (mModelSwap).
  // Returns an empty string on success, or an error message on failure.
  std::string _StageModel(const WDL_String& dspFile);
  // Loads an IR (and builds its right-channel companion) and posts them to the audio thread (mIRSwap).
  // Return status code so that error messages can be relayed if
  // it wasn't successful.
  dsp::wav::LoadReturnCode _StageIR(const WDL_String& irPath);
  // Same, for the optional right-channel IR (stereo cab). If this is never loaded, the right
  // channel just reuses the (left) mIR -- i.e. a mono cab, the existing default behavior.
  dsp::wav::LoadReturnCode _StageIR_R(const WDL_String& irPath);

  bool _HaveModel() const { return this->mModel != nullptr; };
  // Prepare the input & output buffers
  void _PrepareBuffers(const size_t numChannels, const size_t numFrames);
  // Manage pointers
  void _PrepareIOPointers(const size_t nChans);
  // Copy the input buffer to the object, applying input level.
  // :param nChansIn: In from external
  // :param nChansOut: Out to the internal of the DSP routine
  void _ProcessInput(iplug::sample** inputs, const size_t nFrames, const size_t nChansIn, const size_t nChansOut);
  // Copy the output to the output buffer, applying output level.
  // :param nChansIn: In from internal
  // :param nChansOut: Out to external
  void _ProcessOutput(iplug::sample** inputs, iplug::sample** outputs, const size_t nFrames, const size_t nChansIn,
                      const size_t nChansOut);
  // Resetting for models and IRs, called by OnReset
  void _ResetModelAndIR(const double sampleRate, const int maxBlockSize);

  void _SetInputGain();
  void _SetOutputGain();
  void _ApplySlimParamToLoadedNAMs();
  // Swaps the live model/IR with whatever is stashed in the given A/B slot (0 or 1).
  // Safe to call from the audio thread (mirrors the existing staging pattern: moves unique_ptrs, no locks).
  void _SwitchABSlot(int newSlot);

  // NAM-file pedals ============================================
  // Loads a downloaded .nam capture into a pedal slot (mirrors _StageModel, but per-slot).
  // Returns an empty string on success, or an error message on failure.
  std::string _StageNamPedal(int slot, const WDL_String& modelPath);
  // Flags a NAM pedal slot's model for removal at a safe time (mirrors kMsgTagClearModel).
  void _RemoveNamPedal(int slot);
  // Moves staged NAM pedal models into place / removes flagged ones. Called from _ApplyDSPStaging.
  // Resets/prewarms all loaded (or staged) NAM pedal models. Called from OnReset.
  void _ResetNamPedals(double sampleRate, int maxBlockSize);
  // Sum of added latency from all loaded NAM pedal models.
  int _NamPedalLatency() const;

  // See: Unserialization.cpp
  void _UnserializeApplyConfig(nlohmann::json& config);
  // 0.7.9 and later
  int _UnserializeStateWithKnownVersion(const iplug::IByteChunk& chunk, int startPos);
  // Hopefully 0.7.3-0.7.8, but no gurantees
  int _UnserializeStateWithUnknownVersion(const iplug::IByteChunk& chunk, int startPos);

  // Update all controls that depend on a model
  void _UpdateControlsFromModel();
  // Tells the model and IR pickers what's loaded (after the editor opens, and after every relayout).
  void _SendLoadedFileNamesToUI();

  // 1.95.1: latency changes reach the host from the main thread only (VST3 requires it: SetLatency restarts the
  // component). _UpdateLatency, from any thread, records the latency to report; OnIdle's _ReportLatency tells the
  // host when it differs from what was last reported. -1 = nothing recorded yet.
  void _UpdateLatency();
  void _ReportLatency();
  std::atomic<int> mLatencyToReport{-1};

  // Update level meters
  // Called within ProcessBlock().
  // Assume _ProcessInput() and _ProcessOutput() were run immediately before.
  void _UpdateMeters(iplug::sample** inputPointer, iplug::sample** outputPointer, const size_t nFrames,
                     const size_t nChansIn, const size_t nChansOut);

  // Member data

  // Input arrays to NAM
  std::vector<std::vector<iplug::sample>> mInputArray;
  // Output from NAM
  std::vector<std::vector<iplug::sample>> mOutputArray;
  // Pointer versions
  iplug::sample** mInputPointers = nullptr;
  iplug::sample** mOutputPointers = nullptr;

  // Stereo working buffers: the chain is mono through the amp model + tone stack (NAM models are
  // mono-only), then splits into true stereo here for the effects-loop pedals, cab IR, and
  // post-amp tone shaping, so Chorus/Delay width and a dual-mic stereo IR can actually be heard.
  std::vector<iplug::sample> mStereoBufferL;
  std::vector<iplug::sample> mStereoBufferR;
  iplug::sample* mStereoChannels[2] = {nullptr, nullptr};

  // Input and output gain
  double mInputGain = 1.0;
  double mOutputGain = 1.0;

  // MIDI mappings (1.43.0: MIDI learn; the fixed footswitch map of 1.29.0 is now just the
  // default mappings). Each CC drives a list of targets: a param, the tuner page, or the volume
  // pedal. ProcessMidiMsg (audio thread) only counts messages per CC and keeps the last value (and
  // drives the volume pedal); OnIdle applies them (_ApplyMidiMappings) on the main thread, where
  // params and the GUI can be touched. Saved for the whole app in midimap.txt (see _MidiMapPath).
  // 1.92.0: each target on a CC has an action (MidiAction), chosen on the MIDI learn switch card:
  //  - Toggle (a switch's default): flips on every message -- a latching footswitch sends 127, then 0.
  //    The Toggle and Opposite switches on one CC move as a group: if any Toggle one is on (or any
  //    Opposite one off), in the chain, the group goes off, else on -- so they can't get out of step.
  //    Opposite switches always go the other way from the Toggle ones.
  //  - On / Off: every message switches it on / off. Momentary: on while the CC is 64 or more.
  //  - Follow (a knob's default): the CC's value (through its calibration, mMidiCal) across its range.
  //  - Set to: every message sets it to the value stored with the binding.
  // The volume pedal and tap tempo targets have no choice of action.
  // A target may be on several CCs (one switch turns DRIVE on, another turns it off).
  static constexpr int kMidiTargetTuner = -2, kMidiTargetVolume = -3, kMidiTargetTap = -4;
  static constexpr int kMidiNoTarget = INT_MIN;
  enum class MidiAction
  {
    kDefault = 0, // Toggle for a switch, Follow for a knob (saved in the pre-1.92.0 line format)
    kToggle,
    kOn,
    kOff,
    kOpposite,
    kMomentary,
    kFollow,
    kSetTo
  };
  struct MidiBinding
  {
    MidiBinding(int target_ = kMidiNoTarget, MidiAction action_ = MidiAction::kDefault, double value_ = 0.0)
    : target(target_), action(action_), value(value_) {}
    int target;
    MidiAction action;
    double value; // normalized, for kSetTo
  };
  std::vector<MidiBinding> mMidiMap[128]; // UI thread
  int mMidiCardCC = -1; // The CC whose switch card is open in MIDI learn, or -1
  std::vector<MidiBinding> mMidiCardBefore; // That CC's functions when its card opened (1.92.1: CANCEL)
  std::atomic<bool> mMidiCCIsVolume[128] = {}; // The audio thread's copy of the volume targets
  std::atomic<bool> mMidiCCIsTap[128] = {}; // ...and of the tap tempo targets
  std::atomic<int> mMidiCCCount[128] = {};
  std::atomic<int> mMidiCCValue[128] = {};
  std::atomic<int> mMidiLastCC{-1}, mMidiLastValue{0}, mMidiSeq{0};
  int mMidiSeqSeen = 0; // UI thread: the last message MIDI learn has looked at
  bool mMidiLearnOn = false;
  int mMidiLearnTarget = kMidiNoTarget;
  // Expression pedal = volume pedal on the output. Not a param (never saved): starts at full.
  std::atomic<double> mExprVolumeTarget = 1.0;
  double mExprVolume = 1.0; // smoothed toward the target per sample, audio thread only
  // Each CC's heel/toe range (1.92.0): every continuous use of a CC value goes through
  // mMidiCal.Normalize. Saved in midimap.txt with the mappings.
  MidiCalibration mMidiCal;
  void _ApplyMidiMappings();
  void _SetDefaultMidiMap();
  void _LoadMidiMap();
  void _SaveMidiMap() const;
  std::string _MidiMapPath() const;
  void _SyncMidiVolumeFlags();
  // Tap tempo (1.71.0). A MIDI tap is timed when it arrives, on the audio thread (steady clock, in s),
  // and queued here; OnIdle hands the queue to _TempoTap. Taps more than 2 s apart start over.
  static constexpr int kMidiTapQueue = 16;
  std::atomic<double> mMidiTapTime[kMidiTapQueue] = {};
  std::atomic<int> mMidiTapWrite{0};
  int mMidiTapRead = 0; // UI thread
  double mTapTimes[5] = {}; // The last taps, oldest first (UI thread)
  int mNumTaps = 0;
  double mBeatAnchor = -1.0; // When a beat fell (the last tap), for the BPM light; < 0 = none yet
  bool mTempoPushPending = false; // The BPM was dragged or typed: _PushTempoToDelays in OnIdle
  void _TempoTap(double t);
  void _PushTempoToDelays();
  double _BeatPhase() const;
  void _SetMidiLearn(bool on);
  void _MidiLearnAssign(int target, int cc, bool add);
  bool mMidiLearnAdd = false; // The selection was Shift-clicked: add it to the CC instead of replacing
  void _MidiClearTarget(int target);
  int _MidiCCOf(int target) const;
  std::string _MidiTargetName(int target) const;
  bool _MidiIsToggle(int target) const;
  MidiAction _MidiActionOf(const MidiBinding& b) const; // kDefault resolved for the target
  bool _MidiSwitchIsOn(int target) const; // a switch target's state (the tuner: whether it's shown)
  void _MidiSetSwitch(int target, bool on);
  bool _MidiHas(int cc, int target) const;
  void _MidiCardToggle(int target); // adds the target to the open card's CC, or takes it off
  // Opens a CC's switch card (-1 closes it), keeping the changes made on the card that was open.
  void _MidiOpenCard(int cc);
  void _MidiCancelCard(); // puts the open card's CC back as it was when the card opened, and closes it

  // Noise gates
  dsp::noise_gate::Trigger mNoiseGateTrigger;
  dsp::noise_gate::Gain mNoiseGateGain;
  // The model actually being used:
  std::unique_ptr<ResamplingNAM> mModel;
  // 1.64.0: the capture run inside the Tube Lab (kTubeCapture): its mono input and output, and the
  // input gain's ramp (Drive, re 12 dB).
  // 1.85.2: run by CaptureAmp (the AMP block's own is mAmpCapture). mCapIn: a module's mono input.
  std::vector<iplug::sample> mCapIn[2], mCapOut[2]; // per lab (1.81.0)
  CaptureAmp<iplug::sample> mLabCapture[2];
  bool _TubeTakesCapture() const; // The Tube Lab is running the AMP block's capture (so the AMP block doesn't)
  bool _TubeTakesCapture(const chaingrid::Grid& grid) const; // the same, with the grid already read
  // 1.86.0: the lab (0 TUBE LAB, 1 TUBE LAB 2) the merged AMP runs as its circuit, or -1 (engine Capture).
  // That lab's own block then passes its input through, and its stages are the AMP's.
  int _AmpBorrowedLab() const;
  amprig::Setup _ReadAmpSetup() const;
  void _UpdateAmpEngineControls(); // Enables the AMP popup's engine-row controls the engine uses
  // The lab's power tube and chassis readings for its popup / chassis page, from the stage that has them.
  void _ReportLabUi(const tube::TubeStage& stage, bool chassis);
  // And the IR (left channel, or the only channel if no R-channel IR is loaded)
  std::unique_ptr<dsp::ImpulseResponse> mIR;
  // Optional right-channel IR for a stereo (dual-mic/cab) cab sim. If null, the right channel
  // just reuses mIR (mono cab -- the original, still-default behavior).
  std::unique_ptr<dsp::ImpulseResponse> mIR_R;
  // 1.88.2: every model and IR the UI loads reaches the audio thread through a StagedSwap (built on the UI
  // side, freed on the UI side). The ones that change what you hear right away are taken at the bottom of a
  // short dip (see _ApplyDSPStaging), so swapping them doesn't click.
  using ModelPtr = std::unique_ptr<ResamplingNAM>;
  using IRPtr = std::unique_ptr<dsp::ImpulseResponse>;
  // The main CAB's IR as one hand-over: the left IR (null clears it) and the right channel that goes with it
  // when no explicit right-channel IR is loaded -- a stereo file's own right channel, or else a mirror of the
  // left with its own convolution state. Both are built on the UI side.
  struct MainCabIR
  {
    IRPtr left, right;
    bool stereoPair = false;
  };
  // The main CAB's right channel set on its own: an explicit right-channel IR, or (isExplicit false) back to
  // the left IR's companion.
  struct RightCabIR
  {
    IRPtr right;
    bool isExplicit = false, stereoPair = false;
  };
  // Builds MainCabIR for an IR file (channel 0 on the left; channel 1, or a mirror, on the right).
  dsp::wav::LoadReturnCode _BuildMainCabIR(const WDL_String& irPath, MainCabIR& out) const;
  StagedSwap<ModelPtr> mModelSwap;
  StagedSwap<MainCabIR> mIRSwap;
  StagedSwap<RightCabIR> mIR_RSwap;
  // mIR_R holds the cab IR file's own right channel (not a mirror of mIR, nor an explicit R IR).
  bool mIRStereoPair = false;
  // The blocks whose output dips while a swap waits for silence (chain grid ids), and whether the audio has
  // run since the last reset (before that, nothing is audible: swap at once).
  chaingrid::Mask mStagedDipBlocks;
  bool mStagedDip = false;
  bool mAudioRunSinceReset = false;
  // The chain blocks whose posted swaps are waiting.
  chaingrid::Mask _StagedBlocks() const;
  // Takes the posted swaps for these blocks (audio thread, or any thread while audio is stopped).
  void _TakeStaged(chaingrid::Mask blocks);
  // Frees what the audio thread swapped out (UI side).
  void _CollectStaged();
  // Back to the main IR's own right channel (or a mirror): posts it and clears the right-channel path.
  void _ClearIR_R();

  std::atomic<bool> mNewModelLoadedInDSP = false;
  std::atomic<bool> mModelCleared = false;

  // Tone stack modules
  std::unique_ptr<dsp::tone_stack::AbstractToneStack> mToneStack;

  // Post-IR filters
  recursive_linear_filter::HighPass mHighPass;
  //  recursive_linear_filter::LowPass mLowPass;

  // Post-amp tone shaping: low-end density and high-end boost.
  recursive_linear_filter::LowShelf mDensityFilter;
  recursive_linear_filter::HighShelf mPresenceFilter;

  // Path to model's config.json or model.nam
  WDL_String mNAMPath;
  // Path to IR (.wav file)
  WDL_String mIRPath;
  // Path to the optional right-channel IR. Stashed per A/B slot like mIR (1.42.0; it used to be
  // shared, so switching slots left the right channel on the other slot's cab) and saved with the
  // state in a ###CabIRRightV1### section.
  WDL_String mIRPath_R;
  // True once the user has explicitly loaded their own right-channel IR. Until then, mIR_R is
  // kept auto-mirrored from mIR (its own independent instance/state, same audio content) so the
  // right channel still gets correct, independently-stateful mono-cab processing by default --
  // ImpulseResponse's convolution history is a single stateful ring buffer per instance, so the
  // same instance can't safely be called twice per block for two different channels.
  bool mIRRExplicit = false;

  // A/B slots: whichever slot ISN'T active stashes its model/IR/paths here.
  // (mModel/mIR/mNAMPath/mIRPath above always hold the currently-active slot's state.)
  int mActiveSlot = 0;
  std::unique_ptr<ResamplingNAM> mSlotModel[kNumABSlots];
  std::unique_ptr<dsp::ImpulseResponse> mSlotIR[kNumABSlots];
  WDL_String mSlotNAMPath[kNumABSlots];
  WDL_String mSlotIRPath[kNumABSlots];
  std::atomic<bool> mSlotSwitched = false;
  // 1.42.0: the right-channel cab IR goes with its slot too.
  std::unique_ptr<dsp::ImpulseResponse> mSlotIR_R[kNumABSlots];
  WDL_String mSlotIRPath_R[kNumABSlots];
  bool mSlotIRRExplicit[kNumABSlots] = {false, false};
  bool mSlotIRStereoPair[kNumABSlots] = {false, false};
  // 1.42.0: A/B switches on the audio thread. OnParamChange only sets the target; ProcessBlock fades
  // the output out (kABFadeOutS), swaps the slots at silence, clears the incoming cab IRs'
  // convolution history (what they last heard, possibly minutes ago) and fades back in (kABFadeInS).
  // Switching instantly clicked, and it ran on whichever thread changed the param, under the audio.
  std::atomic<int> mABSlotTarget{0};
  // 0 none, 5 pre-roll, 1 fading out, 3 silent (swap at block end), 2 fading in, 4 done at block end.
  // Pre-roll: the incoming slot's model runs on the AMP block's input (unheard) for kABPrerollS
  // first, so it comes in already playing the note rather than hearing it start mid-ring.
  int mABFadeStage = 0;
  int mABFadeCount = 0;
  double mABGain = 1.0;
  static constexpr double kABFadeOutS = 0.008;
  static constexpr double kABFadeInS = 0.015;
  static constexpr double kABPrerollS = 0.1;
  bool _ABPrerolling() const { return mABFadeStage == 5 || mABFadeStage == 1 || mABFadeStage == 3; }
  // Loading a state: ABSlot names the slot the state's model and IR belong to. The audio thread
  // relabels the live slot to it (no swap, no fade) and puts the state's other slot in place.
  bool mInUnserialize = false;
  std::atomic<int> mABRelabel{-1};
  // A state's inactive A/B slot, built on the UI side and swapped into mSlot*[slot] whole.
  struct SlotLoad
  {
    int slot = 0;
    ModelPtr model;
    IRPtr ir, irR;
    WDL_String namPath, irPath, irPathR;
    bool irRExplicit = false, irStereoPair = false;
  };
  StagedSwap<SlotLoad> mSlotSwap;
  // The A/B fade is applied to the AMP and CAB blocks' outputs (mABGainBuf), so everything after
  // them -- a reverb's tail included -- sees the old amp fade out and the new one fade in.
  bool _ABBeginBlock(size_t numFrames);
  void _ABEndBlock(size_t numFrames);
  std::vector<double> mABGainBuf;
  // Loads a state's inactive A/B slot (UI thread) and posts it (mSlotSwap).
  void _StageInactiveSlot(int slot, const WDL_String& namPath, const WDL_String& irPath, const WDL_String& irPathR);

  WDL_String mHighLightColor{PluginColors::NAM_THEMECOLOR.ToColorCode()};

  std::unordered_map<std::string, double> mNAMParams = {{"Input", 0.0}, {"Output", 0.0}};

  NAMSender<1> mInputSender; // the plugin is mono in
  NAMSender<2> mOutputSender; // stereo out: L and R meters

  // Pedalboard: each can independently be routed Pre (before the amp) or Loop (effects loop,
  // after the tone stack, before the cab IR) via its own Position param.
  pedals::Compressor mCompressor;
  pedals::Overdrive mOverdrive;
  pedals::Chorus mChorus;
  pedals::Delay mDelay;
  pedals::Reverb mReverb;
  pedals::EQ mEqPedal;
  pedals::Tremolo mTremolo;
  // The extra copies of each (see chaingrid::kFirstExtraPedal).
  pedals::Compressor mCompressorCopy[chaingrid::kExtraCopiesPerType];
  pedals::Overdrive mOverdriveCopy[chaingrid::kExtraCopiesPerType];
  pedals::Chorus mChorusCopy[chaingrid::kExtraCopiesPerType];
  pedals::Delay mDelayCopy[chaingrid::kExtraCopiesPerType];
  pedals::Reverb mReverbCopy[chaingrid::kExtraCopiesPerType];
  pedals::EQ mEqPedalCopy[chaingrid::kExtraCopiesPerType];
  pedals::Tremolo mTremoloCopy[chaingrid::kExtraCopiesPerType];
  pedals::Flanger mFlanger;
  // 1.44.0 (NewPedals.h).
  pedals::SkyVerb mSkyVerb;
  pedals::FlangerDoubler mFlangerDoubler;
  pedals::Wah mWah;
  pedals::TightDrive mTightDrive;
  pedals::HiGainPreamp mHiGainPreamp;
  // PRO EQ (1.46.0, ProEQ.h): the block and the Output EQ, and the spectrum taps the UI reads
  // (Spectrum.h): each EQ's input and output (the Output EQ's "output" is the final output).
  proeq::EQ mProEq, mOutEq;
  spectrum::Tap mProEqTapIn, mProEqTapOut, mOutTapIn, mOutTapOut;
  // GATE and PRO COMP (1.52.0, Dynamics.h), and the GATE's key: the clean input (after Master In),
  // copied at the start of each block while Key is on (blocks may process the input in place).
  dynamics::Gate mGate;
  dynamics::StudioComp mStudioComp;
  std::vector<iplug::sample> mGateKeyBuf[2];
  iplug::sample* mGateKeyPtrs[2] = {nullptr, nullptr};
  int mGateKeyChannels = 0;
  // Their popups: two rows of controls and a meter.
  static bool _IsDynamicsPedal(int id)
  {
    id = chaingrid::PedalType(id); // 1.93.0: a copy is laid out as its original
    return id == chaingrid::kGate || id == chaingrid::kStudioComp;
  }
  // 1.76.0: PITCH RACK uses the dynamics pedals' bigger card, with two rows of controls.
  // 1.84.0: so do BEND, PITCH SHIFT, DUAL DELAY and AMBIENT DLY.
  static bool _IsRackPedal(int id)
  {
    id = chaingrid::PedalType(id); // 1.93.0: a copy is laid out as its original
    return id == chaingrid::kPitchRack || id == chaingrid::kBend || id == chaingrid::kPitchShift
           || id == chaingrid::kDualDelay || id == chaingrid::kAmbientDelay;
  }
  // 1.94.0: LOOPER's card is that size too: the loop display, four footswitches and two knobs.
  static bool _IsLooperPedal(int id) { return id == chaingrid::kLooper; }
  iplug::igraphics::IRECT _ComputeDynamicsPopupCardArea(const iplug::igraphics::IRECT& winBounds) const;
  // Their popups are wider than a plain pedal's (more controls).
  static bool _IsWidePedal(int id)
  {
    id = chaingrid::PedalType(id); // 1.82.0: a copy is laid out as its original
    return (id >= chaingrid::kSkyVerb && id <= chaingrid::kHiGainPreamp)
           || (id >= chaingrid::kTrackGate && id <= chaingrid::kSpringVerb)
           || (id >= chaingrid::kFuzz && id <= chaingrid::kFreeze); // 1.95.0
  }
  // 1.66.0 pedals (MorePedals.h).
  pedals::TrackGate mTrackGate;
  pedals::DigitalDelay mDigiDelay;
  pedals::AnalogDelay mAnalogDelay;
  pedals::TapeEcho mTapeEcho;
  // 1.82.0: the late pedals' copies (copy 2 at [0], copy 3 at [1]); PRO EQ's with their own spectrum
  // taps and graph view.
  pedals::Wah mWahCopy[chaingrid::kLateCopiesPerType];
  proeq::EQ mProEqCopy[chaingrid::kLateCopiesPerType];
  spectrum::Tap mProEqCopyTapIn[chaingrid::kLateCopiesPerType], mProEqCopyTapOut[chaingrid::kLateCopiesPerType];
  spectrum::EqViewState mProEqCopyView[chaingrid::kLateCopiesPerType];
  pedals::DigitalDelay mDigiDelayCopy[chaingrid::kLateCopiesPerType];
  pedals::AnalogDelay mAnalogDelayCopy[chaingrid::kLateCopiesPerType];
  pedals::TapeEcho mTapeEchoCopy[chaingrid::kLateCopiesPerType];
  // 1.93.0: the copies of chaingrid::kLateCopyTypes2 ("GATE 2", and since 1.96.0 "GATE 3": copy k at [k - 1]),
  // each its original's DSP on its own params.
  dynamics::Gate mGateCopy[chaingrid::kMaxLateCopies];
  pedals::TrackGate mTrackGateCopy[chaingrid::kMaxLateCopies];
  dynamics::StudioComp mStudioCompCopy[chaingrid::kMaxLateCopies];
  pedals::Flanger mFlangerCopy[chaingrid::kMaxLateCopies];
  pedals::Phaser mPhaserCopy[chaingrid::kMaxLateCopies];
  pedals::FlangerDoubler mFlangerDoublerCopy[chaingrid::kMaxLateCopies];
  pedals::SkyVerb mSkyVerbCopy[chaingrid::kMaxLateCopies];
  pedals::SpringVerb mSpringVerbCopy[chaingrid::kMaxLateCopies];
  pedals::TightDrive mTightDriveCopy[chaingrid::kMaxLateCopies];
  pedals::HiGainPreamp mHiGainPreampCopy[chaingrid::kMaxLateCopies];
  pedals::PitchShift mPitchShiftCopy[chaingrid::kMaxLateCopies];
  pedals::DualDelay mDualDelayCopy[chaingrid::kMaxLateCopies];
  pedals::AmbientDelay mAmbientDelayCopy[chaingrid::kMaxLateCopies];
  pedals::Volume mVolumeCopy[chaingrid::kMaxLateCopies];
  pedals::Bend mBendCopy[chaingrid::kMaxLateCopies];
  // 1.96.0: PITCH RACK's and the 1.95.0 pedals' copies (chaingrid::kLateCopyTypes4).
  pedals::PitchRack mPitchRackCopy[chaingrid::kMaxLateCopies];
  pedals::Fuzz mFuzzCopy[chaingrid::kMaxLateCopies];
  pedals::Vibe mVibeCopy[chaingrid::kMaxLateCopies];
  pedals::Rotary mRotaryCopy[chaingrid::kMaxLateCopies];
  pedals::Freeze mFreezeCopy[chaingrid::kMaxLateCopies];
  pedals::SpringVerb mSpringVerb;
  pedals::PitchRack mPitchRack; // 1.76.0
  // 1.84.0 (PitchDelayPedals.h).
  pedals::Bend mBend;
  pedals::Volume mVolume; // 1.88.0
  // 1.94.0: LOOPER. Its footswitch params as the audio thread last saw them (a change is a press), and a
  // guard so that loading a state or preset, which may change them, never presses one (see
  // _LooperPresses and UnserializeState).
  pedals::Looper mLooper;
  double mLooperSeen[pedals::Looper::kNumActions] = {};
  std::atomic<int> mLooperLoading{0};
  std::atomic<bool> mLooperResync{true};
  void _LooperPresses(bool placed);
  // 1.95.0 (ClassicPedals.h).
  pedals::Fuzz mFuzz;
  pedals::Vibe mVibe;
  pedals::Rotary mRotary;
  pedals::Freeze mFreeze;
  pedals::PitchShift mPitchShift;
  pedals::DualDelay mDualDelay;
  pedals::AmbientDelay mAmbientDelay;
  iplug::igraphics::IRECT _ComputeWidePopupCardArea(const iplug::igraphics::IRECT& winBounds) const;
  pedals::Phaser mPhaser;
  // REAL FEEL pedal (chaingrid::kRealFeel): its DSP and output buffers, and the Shared B+ gain last
  // applied to the AMP block's input (ramped from there to the pedal's latest each block).
  realfeel::RealFeel mRealFeel;
  mains::HumFilter mHumFilter; // The input's Hum Filter (kHumFilter)
  std::vector<iplug::sample> mRealFeelBuf[2];
  iplug::sample* mRealFeelPtrs[2] = {};
  amprig::AmpRig<iplug::sample> mAmpRig; // 1.86.0: the AMP block (capture, circuit or both; see AmpRig.h)
  int mAmpLabWas = -1; // The lab the AMP borrowed last block
  bool _RealFeelPedalPlaced() const;
  // 1.90.1: which cab the chain plays through, for the AMP block's picture: CAB LAB's cab format (0..) when a cab is
  // in the chain and on with something to play (CAB or CAB 2 / CAB 3 with an IR, or CAB LAB), else -1 (none).
  int _ChainCabFormat() const;

  // NAM-file pedals: like mModel, but per pedal slot, loaded from a downloaded .nam capture
  // (downloaded). Pre-amp only (mono) -- see kNamPedalSlotMin/Max. An unloaded or bypassed slot
  // costs nothing extra in ProcessBlock, so DSP resources only scale up as pedals are actually used.
  std::unique_ptr<ResamplingNAM> mNamPedalModel[kNumNamPedals];
  StagedSwap<std::unique_ptr<ResamplingNAM>> mNamPedalSwap[kNumNamPedals]; // (null clears)
  WDL_String mNamPedalPath[kNumNamPedals];
  // Dedicated scratch buffers, one per slot -- deliberately NOT mOutputPointers (which the amp
  // model writes fresh every block): a NAM pedal that's last in the pre-amp chain would otherwise
  // hand the amp model the same buffer for both its input and output, aliasing a stateful inference
  // pass against itself.
  std::vector<iplug::sample> mNamPedalBuffer[kNumNamPedals];
  double mNamPedalLevelSm[kNumNamPedals] = {-1.0, -1.0}, mNamPedalMixSm[kNumNamPedals] = {0.0, 0.0}; // (< 0: not started)
  iplug::sample* mNamPedalBufferPtr[kNumNamPedals][1] = {};

  // Tube Lab: one stage per channel, so it works on the mono pre-amp side and the stereo loop side.
  // While it's in the chain, its 15-sample oversampling latency is always reported; the on/off
  // (Engaged) switch crossfades to the equally-delayed dry signal instead of changing the latency,
  // so footswitching it doesn't make the host re-compensate mid-song.
  tube::TubeStage mTubeStage[2];
  iplug::sample* mTubeChannels[2] = {nullptr, nullptr};
  // Last "Tube Lab is in the chain" state ProcessBlock saw, so latency is updated on change.
  bool mTubeWasInChain = false;
  // Every Tube Lab sound param, as the stage takes them (also read by the debug page and log), of
  // lab 0 (TUBE LAB) or lab 1 (TUBE LAB 2).
  tube::TubeParams _ReadTubeParams(int lab = 0) const;
  // TUBE LAB 2 (1.67.0): its stages, output, capture (its own .nam, staged like the NAM pedals') and
  // capture input gain.
  tube::TubeStage mTubeStage2[2];
  iplug::sample* mTubeChannels2[2] = {nullptr, nullptr};
  bool mTube2WasInChain = false;
  std::unique_ptr<ResamplingNAM> mLab2Model;
  StagedSwap<std::unique_ptr<ResamplingNAM>> mLab2ModelSwap; // (null clears)
  WDL_String mLab2ModelPath;
  std::string _StageLab2Model(const WDL_String& path); // "" or the error
  void _ClearLab2Model(); // 1.86.1: unloads TUBE LAB 2's capture (and switches its Capture off)
  // The Tube Lab popup, debug page and chassis page edit one lab at a time: mUiLab, the one whose
  // popup was opened last. Every control bound to a kTubeLabParams param is re-bound to that lab's
  // copy (mLabRetarget: {control, TUBE LAB's param}); mLabOnly[lab] show only for that lab. The audio
  // thread feeds the probe and the chassis readings from mUiLabAudio's stages.
  int mUiLab = 0;
  std::atomic<int> mUiLabAudio{0};
  std::vector<std::pair<iplug::igraphics::IControl*, int>> mLabRetarget;
  std::vector<iplug::igraphics::IControl*> mLabOnly[2];
  void _SetUiLab(int lab);
  // CAB LAB's mode, chosen explicitly (SPEAKER LAB / CAB LAB buttons): 3D placement or the classic Mic A / Mic B,
  // then the page that goes with it. A deliberate sound change, so it informs the host.
  void _SetCabLab3D(bool use3D);
  // Shows or hides the SPEAKER LAB page only. Navigation never changes a parameter (1.88.2).
  void _ShowSpeakerLabPage(bool show);
  int _TP(int base) const { return LabParam(mUiLab, base); }
  tube::TubeStage* _UiStages() { return mUiLab == 0 ? mTubeStage : mTubeStage2; }
  bool _TubeLabSelected() const { return mSelectedBlock == kTubePedalIdx || mSelectedBlock == chaingrid::kTubeLab2; }
  // An EQ's settings from its params (EqBandParam); disabled = every band off, output 0 dB.
  proeq::Params _ReadEqParams(int firstBandParam, int firstExtParam, int trimParam, int outputParam, bool enabled) const;
  // The EQ views' analyzer/freeze/selection (1.47.0): PRO EQ's popup, the Output EQ page, the strip.
  spectrum::EqViewState mProEqView, mOutEqView, mStripView;

  // Tube Lab debug page and CSV log (1.32.0, TubeProbe.h / TubeDebug.h / TubeDebugControls.h).
  // The probe sits on mTubeStage[0]; it only captures while the page is open or the log is on.
  // Statistics are requested every kTubeStatsMs and arrive at the end of the next audio block.
  static constexpr int kTubeStatsMs = 250;
  tube::TubeProbe mTubeProbe;
  TubeScopeSettings mTubeScopeSettings;
  tube::debug::TubeDebugLog mTubeLog;
  bool mTubeDebugVisible = false; // Kept across relayouts
  bool mTubeProbesAlways = false; // 1.58.0: ALWAYS ON (ui.ini tube_probes_always)
  // 1.62.0: the PREAMP CHASSIS page: its readings (written on the audio thread after the Tube Lab, read
  // in OnIdle) and its requests (a power tube to replace: bit k).
  std::atomic<bool> mChassisOpen{false};
  // Glow levels: V1..V4, then the sockets V5..V8 (1.68.0; TubeStage::StageLevel).
  // Power tubes: V9..V12 (1.68.0: four, for the quad).
  std::atomic<float> mUiStageLevel[tube::TubeStage::kNumStageLevels] = {};
  std::atomic<float> mUiPowerLife[4] = {1.f, 1.f, 1.f, 1.f}, mUiDissRatio[4] = {};
  std::atomic<bool> mUiPowerDead[4] = {false, false, false, false};
  std::atomic<int> mReplacePowerReq{0}, mReplacePowerReq2{0}; // TUBE LAB's, TUBE LAB 2's
  // 1.72.0: the MODULAR chassis's readings: how many stages the playing module has, each one's glow.
  std::atomic<int> mUiModuleStages{0};
  std::atomic<float> mUiModuleLevel[tube::module::kMaxStages] = {};
  // A bay's module, its knobs at that module's defaults, and (if it's the bay playing) the power amp
  // its amp has; or, full = false, just the power tubes (a bay flip, the chassis switched).
  void _ApplyModuleToBay(int lab, int bay, bool full);
  void _UpdateChassis(); // OnIdle
  double mChassisGlow = 0.0; // 1.74.0: the glow as last drawn (see _UpdateChassis)
  // 1.68.0: the chassis's links to the other pages (chassis::Link).
  void _ChassisGo(int link);
  int mChassisSelected = 0; // chassis::Item
  // The side panel's controls, each with the chassis::Item it belongs to (OnIdle shows the selected one's).
  std::vector<std::pair<int, iplug::igraphics::IControl*>> mChassisFields;
  float mChassisYaw = -0.35f, mChassisPitch = 0.7f; // 1.68.0: the 3D view's camera, kept across relayouts
  // 1.72.0: the page's two scenes (TUBE LAB and MODULAR; OnIdle shows the lab's chassis).
  iplug::igraphics::IControl* mChassisTubeScene = nullptr;
  iplug::igraphics::IControl* mChassisModScene = nullptr;
  double mChassisSignature = 0.0; // What the page last drew (see _UpdateChassis)
  std::chrono::steady_clock::time_point mChassisLastDraw{};
  std::chrono::steady_clock::time_point mTubeStatsNextRequest{}, mTubeStatsLastArrived{}, mTubeLastSignalTime{};
  std::chrono::steady_clock::time_point mTubeLogStart{};
  double mTubeLogLastRowS = -1e9;
  tube::ProbeStats mTubeLastSignalStats;
  bool mTubeHaveSignalStats = false;
  std::vector<float> mTubeLiveFrames;
  // Called every OnIdle tick: feeds the page and the log.
  void _UpdateTubeDebug();
  void _SetTubeLogging(bool on);
  std::string _TubeLogDir() const;
  // The blocks the signal goes through, left to right ("TUBE LAB > AMP > CAB"), for the log.
  std::string _ChainDescription() const;

  // CAB LAB: the cab/mic/room model, plus its own (optional) speaker IR. The IR loads on the UI
  // thread into the staged slot and is swapped in by the audio thread (see _ApplyDSPStaging).
  cab::CabLab mCabLab;
  std::unique_ptr<dsp::ImpulseResponse> mCabLabIR;
  StagedSwap<IRPtr> mCabLabIRSwap;
  // CAB 2 / CAB 3 (1.36.0): their IRs (staged from the UI thread like CAB LAB's; an empty path clears
  // one), paths, output buffers, and the Level/Pan gains last applied (ramped from each block).
  std::unique_ptr<dsp::ImpulseResponse> mExtraCabIR[kNumExtraCabs];
  StagedSwap<IRPtr> mExtraCabIRSwap[kNumExtraCabs];
  WDL_String mExtraCabIRPath[kNumExtraCabs];
  std::vector<iplug::sample> mExtraCabMono[kNumExtraCabs], mExtraCabOut[kNumExtraCabs][2];
  iplug::sample* mExtraCabPtrs[kNumExtraCabs][2] = {};
  double mExtraCabGain[kNumExtraCabs][2] = {{1.0, 1.0}, {1.0, 1.0}};
  bool _StageExtraCabIR(int cab, const WDL_String& path);
  // Builds an IR (CAB LAB / extra cabs), or returns null and says why in the labels with these tags.
  std::unique_ptr<dsp::ImpulseResponse> _BuildIROrSayWhy(const WDL_String& path, std::initializer_list<int> nameTags);
  WDL_String mCabLabIRPath;
  // 1.61.0: CAB LAB's second cab's IR (dual cabs), staged like the first.
  std::unique_ptr<dsp::ImpulseResponse> mCabLabIR2;
  StagedSwap<IRPtr> mCabLabIR2Swap;
  WDL_String mCabLabIR2Path;
  bool _StageCabLabIR2(const WDL_String& path); // Empty path: none
  std::vector<double> mCabMono, mCabL, mCabR;
  iplug::sample* mCabChannels[2] = {nullptr, nullptr};
  // Loads an IR for the CAB LAB (UI thread). Returns true on success.
  bool _StageCabLabIR(const WDL_String& path); // Empty path: none (1.86.1)

  // Signal-chain grid ============================================
  // The grid as stored in params. Pedals that aren't Active read as off the grid.
  // 1.96.0: a destination's cable mask (a grid id, or chaingrid::kOutput) from its params, and back (Set, not
  // sent to the host: for loading, resetting and migrating states).
  chaingrid::Mask _ReadGridMask(int dst) const;
  void _WriteGridMask(int dst, const chaingrid::Mask& mask);
  chaingrid::Grid _ReadChainGrid() const;
  // 1.91.0: writes the grid as read back to the params when FitWideAmp moved blocks to widen AMP, so code that reads
  // a block's cell straight from its param (the chips' positions) agrees with the grid that's processed. UI thread.
  void _StoreFittedGrid();
  // UI thread: sends every grid param that differs from `grid`.
  void _WriteChainGrid(const chaingrid::Grid& grid);
  // Lays out a pre-1.17 state's Slot order on the grid (sets the params directly, not via the UI).
  void _MigrateLegacyChain();
  // Clears the grid params, so a state loaded without them gets migrated.
  void _ResetChainGridParams();
  // Sizes the grid's mix and delay buffers for blocks of up to numFrames.
  void _PrepareGridBuffers(size_t numFrames);
  // Per block (and Output, at index kNumIds): the mixed input it processes.
  std::vector<iplug::sample> mGridMix[chaingrid::kNumIds + 1][2];
  iplug::sample* mGridMixPtrs[chaingrid::kNumIds + 1][2] = {};
  // 1.80.0: live cables. Per source (blocks and Input): the loudest sample on each side since the UI
  // last took it (the audio thread raises it, the UI swaps in 0), and how many channels it ran with.
  std::atomic<float> mNodePeak[chaingrid::kNumIds][2];
  std::atomic<int> mNodeCh[chaingrid::kNumIds];
  float _TakeNodePeak(int node, int c)
  {
    return (node >= 0 && node < chaingrid::kNumIds && c >= 0 && c < 2)
             ? mNodePeak[node][c].exchange(0.f, std::memory_order_relaxed)
             : 0.f;
  }
  int _NodeChannels(int node) const
  {
    return (node >= 0 && node < chaingrid::kNumIds) ? mNodeCh[node].load(std::memory_order_relaxed) : 1;
  }
  // 1.42.0: a block's On switch crossfades (kBlockFadeS, smoothstep) between its input and its
  // output instead of switching it in or out between two samples, which clicked. mBlockFade is
  // where each block is in its fade (0 = out of the path, 1 = in it); mBlockFadeOut holds a
  // fading block's output and mBlockFadeDry a copy of its input.
  static constexpr double kBlockFadeS = 0.02;
  double mBlockFade[chaingrid::kNumIds] = {};
  bool mBlockFadeInit = false; // The first block after a reset starts every fade where it's going
  std::vector<iplug::sample> mBlockFadeOut[chaingrid::kNumIds][2];
  iplug::sample* mBlockFadeOutPtrs[chaingrid::kNumIds][2] = {};
  std::vector<iplug::sample> mBlockFadeDry[2];
  std::vector<double> mBlockFadeGain;
  // 1.81.0: the same scratch for each EXTENDED DSP worker (slot 1.. in DspThreadPool::Run).
  std::vector<iplug::sample> mBlockFadeDryW[kMaxDspCores - 1][2];
  std::vector<double> mBlockFadeGainW[kMaxDspCores - 1];
  // EXTENDED DSP's workers, and how many cores the grid may use (1 = the audio thread alone), set from
  // the UI thread (see _ApplyDspThreads).
  dsppool::ThreadPool mDspPool;
  std::atomic<int> mDspParallelCores{1};
  void _ApplyDspThreads();
  // Switched off but still ringing out (a delay's repeats, a reverb's or cab's tail): keeps
  // processing on silence until its output is, or for at most kMaxTailS.
  bool mBlockTail[chaingrid::kNumIds] = {};
  int mBlockTailSamples[chaingrid::kNumIds] = {};
  static constexpr double kMaxTailS = 20.0;
  // Density / Boost on/off (the same crossfade), and Master In/Out as last applied (ramped per block).
  double mDensityFade = 1.0, mBoostFade = 1.0;
  std::vector<iplug::sample> mShelfDry[2];
  iplug::sample* mShelfPtrs[2] = {};
  double mInputGainApplied = -1.0, mOutputGainApplied = -1.0;
  // Per source (blocks, then Input): a short history of its output, so parallel paths with
  // different latencies line up where they merge.
  static constexpr int kGridRingSize = 8192;
  std::vector<iplug::sample> mGridRing[chaingrid::kNumIds][2];
  int mGridRingPos = 0;
  // Latency of the path into Output, as reported to the host.
  int mGridLatency = 0;
  // The FX Loop Return's input, copied before anything writes the (possibly shared) output buffers.
  std::vector<iplug::sample> mLoopReturnBuf[2];
  iplug::sample* mLoopReturnPtrs[2] = {};
  // The FX Loop Send's outputs for the block in progress (nullptr = not connected; set at the top of
  // ProcessBlock from the DAW's aux bus or, 1.81.0, the standalone's loop channels).
  iplug::sample* mLoopSendOut[2] = {};
  // kLoopMix (0..1) as last applied, for ramping it across a block.
  float mLoopMixSmoothed = 1.f;
  // The FX loop's popup (On switch + Mix knob), opened from either LOOP chip.
  std::vector<iplug::igraphics::IControl*> mLoopDetailControls;

  // Output clip warning (1.19.2): the audio thread flags any output sample past full scale (checked
  // before the standalone's safety soft clip); OnIdle then shows "CLIP" in red under the OUT meter
  // for kClipHoldMs. mOutputWarningShown is what the label currently says (reset on every relayout).
  static constexpr int kClipHoldMs = 1500;
  std::atomic<bool> mOutputClipped = false;
  // Output guard (1.95.1, _GuardOutput): a block with a non-finite sample in it (a NaN from a solver that diverged
  // or a capture fed garbage) goes out as silence, and the next block first resets every DSP object (OnReset), since
  // recursive filters would otherwise stay NaN for good. OnIdle then shows "RESET" under the OUT meter for
  // kDspResetHoldMs, in place of "CLIP". A source that keeps making NaNs is reset at most every kDspResetMinGapS
  // (its blocks stay silent in between), so it can't run OnReset block after block. Audio thread's own:
  // mDspResetPending, mSamplesSinceDspReset.
  static constexpr int kDspResetHoldMs = 3000;
  static constexpr double kDspResetMinGapS = 0.25;
  std::atomic<bool> mOutputWasReset = false;
  bool mDspResetPending = false;
  double mSamplesSinceDspReset = 1e12;
  void _GuardOutput(iplug::sample** outputs, size_t nFrames, size_t nChans);
  // Output limiter (see kOutputLimiter): its DSP, whether it's in the path (it follows the switch
  // through a short fade out and back in, since switching moves the output by its lookahead), and
  // the stereo scratch it works on.
  OutputLimiter mLimiter;
  bool mLimiterOn = false;
  int mLimiterFadeStage = 0, mLimiterFadeCount = 0; // 0 idle, 1 fading out, 3 silent to block end, 2 fading in
  std::vector<double> mLimiterBuf[2];
  // Output Width / Widen (kOutputWidth, kOutputWiden; StereoWidth.h).
  StereoWidth mStereoWidth;
  // For the OUTPUT page's meters, only while it's open (mOutputPageOpen, set from OnIdle): the most
  // limiter gain reduction since the page last looked (dB, <= 0; the UI swaps in 0) and the output's
  // stereo correlation.
  std::atomic<bool> mOutputPageOpen{false};
  std::atomic<float> mLimiterGRShown{0.f}, mOutCorrelation{1.f};
  int _TotalLatency() const { return mGridLatency + (mLimiterOn ? mLimiter.Latency() : 0); }
  std::chrono::steady_clock::time_point mClipShownUntil{}, mDspResetShownUntil{};
  enum class OutputWarning { None, Clip, DspReset };
  OutputWarning mOutputWarningShown = OutputWarning::None; // What the label under the OUT meter says now
  void _UpdateClipIndicator();
  void _UpdateOutputPage(); // 1.58.0: the OUTPUT page's meters (OnIdle)
  // SPEAKER LAB (1.59.0): its params as the DSP sees them, the page's refresh after a change, a mic's
  // placement from a drag, and the selected mic (its controls are the ones showing) and 3D camera.
  cab::CabLabParams _ReadCabLabParams() const;
  // 1.87.0: which CAB LAB render shows the current setup: "dual" for the dual defaults (4x12 + 2x12), else
  // cab 1's size ("4x12", ...; a dual pair of other sizes shows cab 1).
  std::string _CabPhotoScene() const;
  // 1.89.0: the SPEAKER LAB's amp head (labart::kHeads): CAPTURE when the AMP runs a capture, else the Tube Lab
  // preset the AMP's lab is closest to, or the plain TUBE LAB head when it's near none of them.
  int _LabAmpHead() const;
  void _SpeakerLabChanged();
  void _SetLabMicPosition(int mic, double x, double y, double z);
  void _RemapLabMicsForFormat(int cab, int oldFormat, int newFormat, int onlyMic = -1);
  // 1.60.0: the PEDALS drawer (over the grid) is open.
  bool mPedalDrawerOpen = false;
  void _SetPedalDrawerOpen(bool open);
  int mLabSelectedMic = 0;
  int mLabSelectedCab = 0; // 1.61.0: the cab the FRONT / SIDE views and the cab row show
  int mLabFormat2Shown = -1;
  std::vector<iplug::igraphics::IControl*> mLabCabControls[2]; // Each cab's row on the page
  speakerlab::Model mLabModel;
  float mLabYaw = -0.55f, mLabPitch = 0.32f;
  bool mLabRendered = true; // 1.89.0
  int mLabFormatShown = -1; // The format the mics were last placed for (see OnParamChangeUI)
  std::vector<iplug::igraphics::IControl*> mLabMicControls[4]; // Each mic's controls on the page

  // Tuner: analyzes the raw input signal, independent of the rest of the chain.
  Tuner mTuner;

  // Whether the right-side AMP NEST / Quick FX panel is shown. Toggled from the main view; when
  // false, the main content area widens to reclaim the space.
  bool mShowLibraryPanel = true;
  // Set by the toggle button, consumed on the next OnIdle tick (see .cpp for why it's deferred).
  bool mLibraryPanelRelayoutPending = false;
  // UI preferences (1.48.0), kept in ui.ini next to the autosave (shared by the app and the plug-in):
  // the colour theme (palette 0-5, dark or light) and whether the spectrum strip is shown.
  int mThemeIndex = 0;
  bool mThemeLight = false;
  bool mShowSpecStrip = true;
  bool mSpecStripExpanded = false; // the strip's taller size (its arrow button)
  // Settings > Display (1.74.0), in ui.ini. The tab isn't saved, but survives a UI rebuild.
  int mUiFps = PLUG_FPS; // 30 or 60
  int mWindowResolution = -1; // NAMDisplaySettingsControl::kResolutions, -1 = as dragged
  int mPendingWindowResolution = -1; // Applied on the next OnIdle tick
  bool mReopenSettingsAfterResize = false;
  int mSettingsTab = 0;
  void _SetFrameRate(int fps);
  void _ApplyWindowResolution(); // OnIdle, standalone only
  int _WindowResolutionShown(); // The preset the window is at now, or -1
  bool _WindowResolutionFits(int index);
  // Settings > DSP (1.81.0), in ui.ini. EXTENDED DSP: the 6 x 20 grid, more pedal copies, and parallel
  // blocks spread over mDspCores cores (1 = the audio thread alone).
  bool mExtendedDsp = false;
  int mDspCores = 2;
  void _SetExtendedDsp(bool on);
  void _SetDspCores(int cores);
  // The part of the grid in use, from the last layout (chaingrid::Grid::rows / cols), and what it
  // should be now: EXTENDED DSP's size or the standard one, grown to cover any block placed outside it.
  int mGridRowsShown = chaingrid::kStandardRows;
  int mGridColsShown = chaingrid::kStandardCols;
  void _GridAreaWanted(int& rows, int& cols) const;
  iplug::igraphics::IControl* _MakeDspSettings(iplug::igraphics::IGraphics* pGraphics);
  // Settings > MIDI (1.92.0): pedal calibration (see NAMMidiCalibrateControl).
  iplug::igraphics::IControl* _MakeMidiSettings();
  std::string _MidiCalibrateSave(); // calibrates (and for BEND / VOLUME, maps) the captured CC
  int mMidiCalibratePedal = 1; // NAMMidiCalibrateControl::EPedal; VOLUME first: the commonest pedal
  // The FX loop's channels picked in Settings > DSP, applied to the standalone's audio on the next
  // OnIdle tick (-1 = nothing pending; 0 = off, else the first channel of the pair).
  int mPendingLoopReturn = -1, mPendingLoopSend = -1;
  iplug::igraphics::IRECT mSpecStripRect; // where the strip is, from the last layout
  // The strip's controls, with their rects at its current and small size (the big cards shrink it).
  struct SpecStripCtl
  {
    iplug::igraphics::IControl* control;
    iplug::igraphics::IRECT full, shrunk;
  };
  std::vector<SpecStripCtl> mSpecStripCtls;
  iplug::igraphics::IRECT mSpecStripSmallRect;
  bool mSpecFloating = false; // 1.50.0: the spectrum in its own movable window
  iplug::igraphics::IRECT mSpecFloatRect; // that window, in UI units (empty: the default spot)
  void _SetSpecFloating(bool floating);
  void _SetSpecStripExpanded(bool expanded);
  iplug::igraphics::IRECT _ComputePedalPopupCardArea(const iplug::igraphics::IRECT& winBounds) const;
  iplug::igraphics::IRECT _LiftAboveStrip(const iplug::igraphics::IRECT& card,
                                          const iplug::igraphics::IRECT& winBounds) const;
  bool mReopenSettingsAfterRelayout = false;
  void _LoadUiPrefs();
  void _SaveUiPrefs() const;
  // 1.89.1: a library menu button (Library.h) for captures or IRs: picking a file calls onFile with its path.
  // Folder changes are saved to ui.ini.
  iplug::igraphics::IControl* _LibraryButton(const iplug::igraphics::IRECT& r, griffinlib::Kind kind,
                                             const char* caption, bool showCount,
                                             std::function<void(const WDL_String&)> onFile);
  mutable griffinlib::Library mLibrary; // 1.89.1: the capture and IR folders every file menu lists
  void _SetTheme(int theme, bool light);
  void _SetSpecStripShown(bool show);
  // Scroll position (in px) of the AMP NEST panel's pedal picker list -- the panel is a fixed
  // height, and the pedal list (drag one out into the rack to activate it) can be taller than
  // that, so this is scrolled via a pair of arrow buttons rather than trying to fit everything.
  float mLibraryScrollY = 0.f;

  // Main screen IS the signal chain/routing view: the AMP block (always-visible controls below
  // it) plus pedal chips, always visible (no separate hidden "FX" page). AMP and CAB are draggable
  // (their own Slot params, see kAmpSlotMin/Max), same drag mechanic as pedals; only CAB and pedals
  // open a popup on click (AMP's controls are the always-visible ones below instead, so clicking it
  // does nothing beyond dragging). Only one popup is ever open at a time.
  // Non-owning pointers into the IGraphics control stack, rebuilt every relayout (see mLayoutFunc).
  // -1 = none (hint shown), 0..kNumPedals-1 = that pedal's popup is open, kCabBlockId = the fixed
  // CAB (IR/cabinet) block's popup is open, kAmpBlockId = the amp's own (bigger) popup is open.
  int mSelectedBlock = -1;
  // Indexed by grid id (only pedal ids are used: see chaingrid::IsPedal).
  iplug::igraphics::IControl* mPedalChips[chaingrid::kNumIds] = {};
  std::vector<iplug::igraphics::IControl*> mPedalDetailControls[chaingrid::kNumIds];
  // The Tube Lab's tabs (1.46.0): which is open (kept across relayouts), and each page control's tab.
  int mTubeTab = 0;
  std::vector<std::pair<iplug::igraphics::IControl*, int>> mTubeTabControls;
  // AMP: draggable AND clickable -- opens a popup (its own bigger card, not the shared
  // pedal/cab one) holding every one of the amp's own controls.
  iplug::igraphics::IControl* mAmpChip = nullptr;
  std::vector<iplug::igraphics::IControl*> mAmpDetailControls;
  // Amp popup size, persisted across relayouts (0 = not yet set -- computed to a wide, short,
  // amp-head-like default the first time mLayoutFunc runs) and user-adjustable via the resize
  // grip in its corner. Re-clamped against the current window every time it's used, since the
  // window itself can be resized independently of this.
  float mAmpPopupWidth = 0.f;
  float mAmpPopupHeight = 0.f;
  // The meters' normal (main-page) positions, captured in mLayoutFunc so _SelectBlock can move
  // them into the Amp popup (next to Input/Output) while it's open and put them back when it
  // closes -- "carrying" the single existing meter controls rather than trying to mirror a second
  // instance, since IGraphics only supports one control per ctrlTag (GetControlWithTag returns a
  // single match), so a second meter sharing the tag would never actually receive level updates.
  iplug::igraphics::IRECT mInputMeterHomeRect;
  iplug::igraphics::IRECT mOutputMeterHomeRect;
  iplug::igraphics::IRECT mInputMeterLabelHomeRect;
  iplug::igraphics::IRECT mOutputMeterLabelHomeRect;
  // CAB: draggable AND clickable -- it opens a popup (reusing the same card/backdrop/title/close
  // chrome as a pedal) holding the IR/cab-loading controls that used to sit in an always-visible
  // row under the amp's own knobs.
  iplug::igraphics::IControl* mCabButton = nullptr;
  std::vector<iplug::igraphics::IControl*> mCabDetailControls;
  // Loop Send/Return: draggable, no popup (nothing to adjust -- they're pure taps into the aux
  // bus), same non-clickable-but-draggable pattern as AMP.
  iplug::igraphics::IControl* mLoopSendChip = nullptr;
  iplug::igraphics::IControl* mLoopReturnChip = nullptr;
  iplug::igraphics::IControl* mBlockHintLabel = nullptr;
  // Bottom-left latency readout, and the values it last showed (see OnIdle).
  iplug::igraphics::IControl* mLatencyLabel = nullptr;
  int mShownBlockSize = -1, mShownLatency = -1;
  double mShownSampleRate = -1.;
  // Standalone only: the audio device's buffer size: what the running stream got (1.51.0), else the
  // app's settings.ini (0 = unknown). mRequestedBufferSize is the settings.ini value (what was asked for;
  // a driver may only run the size set in its own panel).
  int mDeviceBufferSize = 0;
  int mRequestedBufferSize = 0;
  int mDeviceBufferPollTicks = 1000; // > threshold, so it's read on the first idle tick
  // Standalone only (1.31.0): a buffer size picked on the Settings page, applied on the next idle
  // tick (outside the click handler) by restarting the app's audio. 0 = nothing pending.
  int mPendingBufferSize = 0;
  // Standalone only (1.51.0): Settings page DRIVER PANEL / DEVICE clicks, run on the next idle tick.
  bool mPendingDriverPanel = false;
  // Idle ticks until DRIVER PANEL tries once more if nothing came up (some drivers only start
  // their helper app on the first call). 0 = no retry pending.
  int mDriverPanelRetryTicks = 0;
  bool mPendingDevicePrefs = false;
  // The AMP NEST library panel's show/hide toggle -- hidden while any block's popup is open (see
  // _SelectBlock) so it can't float on top of a popup and trigger a relayout out from under it.
  iplug::igraphics::IControl* mLibraryToggleButton = nullptr;
  iplug::igraphics::IControl* mBlockPopupBackdrop = nullptr;
  iplug::igraphics::IControl* mBlockPopupCardBg = nullptr;
  iplug::igraphics::IControl* mBlockPopupCloseButton = nullptr;
  // 1.89.1: "< AMP" in a lab card's header when the lab was opened from the AMP's EDIT LAB (mLabFromAmp).
  iplug::igraphics::IControl* mBlockPopupBackButton = nullptr;
  bool mLabFromAmp = false;
  iplug::igraphics::IControl* mBlockPopupTitleLabel = nullptr;
  void _SelectBlock(int blockId);
  // Tube Lab presets (TubePresets.h): sets every Tube Lab sound param, as if turned in the UI.
  void _ApplyTubePreset(int index);
  iplug::igraphics::IPopupMenu mTubePresetMenu;
  void _ApplyPitchRackPreset(int index, int id); // 1.77.0 (PitchRack.h kPitchRackPresets; 1.96.0: on copy id's knobs)
  iplug::igraphics::IPopupMenu mPitchRackPresetMenu;
  // 1.84.0 (PitchDelayPedals.h kPitchShiftPresets), onto PITCH SHIFT or (1.93.0) its copy, by grid id.
  void _ApplyPitchShiftPreset(int index, int id = chaingrid::kPitchShift);
  iplug::igraphics::IPopupMenu mPitchShiftPresetMenu;
  // 1.70.0 PACK PICKER (PackScanner.h, PackPickerControl.h): switch between the captures of one
  // unzipped pack folder from the AMP block. Everything here is UI-thread state except the atomics,
  // which the audio thread reads in _SetOutputGain / _ApplyDSPStaging.
  griffinpack::Pack mPack;
  std::string mPackGroup, mPackKey, mPackSize; // The capture picked in the pack ("" = none)
  bool mPackAutoIR = true; // Pair the pack's IR with amp-only captures
  std::string mPackIRChoice; // The pack IR to pair ("" = the pack's default)
  std::string mPackIRSetPath; // The cab IR the pack itself last loaded ("" = none): the only one it replaces
  bool mPackHasRef = false; // Level match: the loudness of the first capture picked in this pack
  double mPackRefLoudness = 0.0;
  bool mPackStaging = false; // _StageModel is staging a pack capture (UI thread)
  void* mLastStagedModelPtr = nullptr; // The model _StageModel last staged (identity only, never dereferenced)
  std::atomic<void*> mPackModelPtr{nullptr}; // The pack capture's model: only it gets the level trim
  std::atomic<double> mPackTrimDB{0.0}; // Its trim (Raw output mode only; the other modes already level)
  std::atomic<bool> mPackGainDirty{false}; // Recompute the output gain on the audio thread
  iplug::igraphics::IPopupMenu mPackMenu;
  std::vector<std::pair<const void*, std::function<void()>>> mPackMenuTargets; // {menu item, what it does}
  void _PackOnMenu(iplug::igraphics::IPopupMenu* pMenu);
  // 1.70.3: .zip packs, unpacked on a worker thread into PackCache (PackZip.cpp).
  struct PackZipJob { std::string zip, dir, err, log; bool reused = false; double ms = 0.0; };
  std::future<PackZipJob> mPackZipFuture;
  std::string mPackUnpacking; // The zip being unpacked ("" = none): the dropdown says so
  std::string mPackZipPath; // The zip the open pack came from ("" = a plain folder): what presets save
  std::string mPackOpeningZip; // Set while _PackOpenFolder opens a zip's cache folder
  void _PackPollZip(); // UI thread (OnIdle): picks up a finished unpack
  void _PackOpenFolder(const std::string& folder);
  void _PackSelect(const griffinpack::Capture* c);
  void _PackReset(); // No pack: no pick, no level trim (the loaded model and IR stay)
  std::string _PackIRPath() const;
  std::string _PackLabel(int which) const; // 0 PACK, 1 capture, 2 size, 3 IR
  void _PackShowMenu(int which, iplug::igraphics::IControl* pCaller);
  // Greys out the Tube Lab's circuit-row controls that don't currently apply: all of them in the
  // Classic engine, and the cap/supply knobs while their section switch is off.
  void _RefreshTubeLabControls(iplug::igraphics::IGraphics* pGraphics);
  // Shows the open tab's page of Tube Lab controls (only while the Tube Lab's popup is open).
  void _ApplyTubeTab();
  // Greys out CAB LAB controls that don't apply (speaker selector with an IR; Mic B's with it off).
  void _RefreshCabLabControls(iplug::igraphics::IGraphics* pGraphics);
  // Shared by mLayoutFunc (initial placement) and _SelectBlock (per-selection resize) so the two
  // can never drift out of sync with each other -- previously this formula was duplicated in both
  // places by hand.
  iplug::igraphics::IRECT _ComputeAmpPopupCardArea(const iplug::igraphics::IRECT& winBounds) const;
  // Same idea for the Tube Lab, whose popup is bigger than a regular pedal's (6 knobs + a curve).
  iplug::igraphics::IRECT _ComputeTubePopupCardArea(const iplug::igraphics::IRECT& winBounds) const;
};
