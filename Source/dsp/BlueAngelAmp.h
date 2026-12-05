// BlueAngelAmp.h — component-level model of the MESA/Boogie Blue Angel (Dual Rectifier
// Blue Angel) combo / head. JUCE-free; used by the plugin and the tests.
//
// Source: MESA's factory drawings "Blue Angel preamp", "Power amp" (BLUAPUR.S01) and
// "Power supplies" (BLUASUPP.S01), with the voltages printed on them; owner's manual.
// See docs/CIRCUIT_NOTES.md for how the drawings were read and which parts are estimated.
//
// Blocks (each a nonlinear nodal circuit, see Circuit.h):
//  PRE: input jacks (1M5 || 180p / 3M3 || 47p, 1M || 500p) - V1a - V1b (cathode follower) -
//       tone stack (250p treble cap, 180K slope, .1 / .047, 250KA treble, 250KA bass, 25KL mid,
//       Fat 180p) - VOLUME 1M (120p bright cap, Bright: .005 + 330K to V2a's cathode) - V2a -
//       .047 / 220K / 470K - V2b - .047 - [100 / 3M3 || (1K8 + 250p) -> V3 grid (reverb send)]
//       [680K - REVERB 100KL (return on the wiper) - 680 - 3K3 - factory trim 20KL (6K6) -
//       .01 - Mojo module (MPSA63 emitter follower) - FX loop - .02 - 470 - V4b - 100K - .047 - 93K - 100 - .02] -> V5a grid
//  RD / RR (host rate): reverb driver V3 (both halves in parallel) - transformer - 3-spring
//       tank - recovery V4a
//  PA:  long-tail phase inverter V5a / V5b with the negative feedback (33K / 4K7 from the 8 Ω
//       tap) - .047 / 220K - 1K5 stoppers - 4 x EL84 + 2 x 6V6 in push-pull on one output
//       transformer, cathode-biased (75 Ω || 220 µF for the EL84s, 270 Ω || 220 µF for the 6V6s,
//       Progressive Linkage switches the networks) - OT (leakage, winding C, DCR, core loss,
//       saturation) - speaker load, all solved together (no delay inside the feedback loop).
//  Supply: 275-0-275 VAC, 5AR4 -> A (315 V, OT centre tap) - choke - B (313 V, screens, V3)
//       - 2K7 - C (306 V, PI) - 17K1 - D (265 V, V4b); E (180 V, preamp) from its own diodes.
#pragma once
#include "Circuit.h"
#include "Tubes.h"
#include "Parts.h"
#include <array>
#include <memory>

namespace tov {

struct BASettings {
    int input = 0;                 // 0 = Input 1, 1 = Input 2 (pad)
    bool fat = false;              // Bright / Fat toggle (false = Bright)
    double volume = 0.5, treble = 0.5, mid = 0.5, bass = 0.5, reverb = 0.0;   // 0..1 rotation
    int linkage = 2;               // Progressive Linkage: 0 = 2 x 6V6, 1 = 4 x EL84, 2 = Simul-Link
    int load = 1;                  // 0 = resistive (tests), 1 = 1x12 Custom 90, 2 = 2x12 V30, 3 = 4x10 Jensen P10R
    int jack = 1;                  // speaker jack: 0 = 4 Ω, 1 = 8 Ω, 2 = 16 Ω
    int output = 0;                // 0 = Speaker, 1 = DI Out (the amp's slave jack), 2 = Preamp Out
    double diLevel = 0.5;          // DI Level (the slave pot, 25KL across the 8 Ω tap), 0..1
    double sag = 1.0;              // supply-impedance scale: 0 = stiff, 1 = stock, 2 = double
};

//--------------------------------------------------------------------------
// Output stage: per side two EL84s (in parallel) and one 6V6, all plates on the ends of one
// primary. Each tube type has its own cathode node (K84 / K66). Referred to the full primary
// (node P = plate-to-plate voltage): side-1 plates at A - V/2, side-2 at A + V/2.
// Ctrl: [V(P), gE1, gE2, gS1, gS2, K84, K66] (all to ground)
// Currents: [primary (into P), cathode 84 (into K84), cathode 66 (into K66),
//            grid E1 -> K84, grid E2 -> K84, grid S1 -> K66, grid S2 -> K66]
struct BAStage : Device {
    Pentode el, v6; GridLaw gl{2.0e-3, 0.3, 0.1};
    double vA = 315.0;
    std::array<double, 4> vg2 { 311, 311, 311, 311 };   // E1, E2, S1, S2 (absolute, lagged)
    std::array<double, 4> ig2 {};                        // screen currents (lagged), per tube
    std::array<double, 4> Ia {}, vg1k {}, vak {}, vg2k {};
    double vK84 = 10.0, vK66 = 20.0;
    BAStage(int P, int gE1, int gE2, int gS1, int gS2, int K84, int K66) {
        el.P = kEL84(); v6.P = k6V6();
        ctrlA = {P, gE1, gE2, gS1, gS2, K84, K66}; ctrlB = {0, 0, 0, 0, 0, 0, 0};
        curA = {0, 0, 0, gE1, gE2, gS1, gS2}; curB = {P, K84, K66, K84, K84, K66, K66};
    }
    // Koren pentode plate current with all three derivatives (same law as Pentode::plate)
    static inline void pent(const PentodeParams& P, double vg1, double vg2, double va,
                            double& I, double& dva, double& dvg1, double& dvg2) {
        const double vg2e = std::max(vg2, 1.0);
        const double a = P.kp * (1.0 / P.mu + vg1 / vg2e);
        double sp, sg; softplusSig(a, sp, sg);
        const double E1 = vg2e / P.kp * sp;
        const double Ep = E1 > 1e-12 ? fexp((P.ex - 1.0) * flog(E1)) : 0.0;
        const double base = 2.0 / P.kg1 * Ep * E1;
        const double dbdE = 2.0 / P.kg1 * P.ex * Ep;
        const double x = va / P.kvb;
        const double vaC = va > 0 ? std::atan(x) : 0.0;
        const double ea = va > 0 ? 1.0 + va / P.vEarly : 1.0;
        I = base * vaC * ea + 1e-7 * va;
        dva = (va > 0 ? base / (P.kvb * (1 + x * x)) * ea + base * vaC / P.vEarly : 0.0) + 1e-7;
        dvg1 = dbdE * sg * vaC * ea;
        dvg2 = vg2 > 1.0 ? dbdE * (sp / P.kp - sg * vg1 / vg2e) * vaC * ea : 0.0;
    }
    void eval(const double* v, double* i, double* J) override {
        const double V = v[0], k84 = v[5], k66 = v[6];
        const double va[2] = { vA - 0.5 * V, vA + 0.5 * V };
        const double kk[4] = { k84, k84, k66, k66 };
        const int side[4] = { 0, 1, 0, 1 };
        const double npar[4] = { 2.0, 2.0, 1.0, 1.0 };
        for (int r = 0; r < 7 * 7; ++r) J[r] = 0.0;
        for (int r = 0; r < 7; ++r) i[r] = 0.0;
        for (int t = 0; t < 4; ++t) {
            const auto& P = t < 2 ? el.P : v6.P;
            const double g1 = v[1 + t] - kk[t], g2 = vg2[t] - kk[t], a = va[side[t]] - kk[t];
            double I, dA, dG1, dG2; pent(P, g1, g2, a, I, dA, dG1, dG2);
            I *= npar[t]; dA *= npar[t]; dG1 *= npar[t]; dG2 *= npar[t];
            Ia[t] = I; vg1k[t] = g1; vak[t] = a; vg2k[t] = g2;
            const double s = side[t] == 0 ? -0.5 : 0.5;       // d(va)/dV
            const double w = side[t] == 0 ? 0.5 : -0.5;       // weight in the primary current
            const int kc = t < 2 ? 5 : 6;                     // cathode control index
            const int kr = t < 2 ? 1 : 2;                     // cathode current row
            const double dK = -(dA + dG1 + dG2);              // d I / d Vk
            // primary
            i[0] += w * I;
            J[0 * 7 + 0] += w * dA * s; J[0 * 7 + 1 + t] += w * dG1; J[0 * 7 + kc] += w * dK;
            // cathode: plate + screen current (screen lagged, constant in the solve)
            i[kr] += I + npar[t] * ig2[t];
            J[kr * 7 + 0] += dA * s; J[kr * 7 + 1 + t] += dG1; J[kr * 7 + kc] += dK;
            // control grid conduction (two EL84 grids per node)
            double ig, dig; gl.eval(g1, ig, dig);
            i[3 + t] = npar[t] * ig;
            J[(3 + t) * 7 + 1 + t] = npar[t] * dig; J[(3 + t) * 7 + kc] = -npar[t] * dig;
        }
    }
    void commit(const double* v) override { vK84 = v[5]; vK66 = v[6]; }
};

class BlueAngelAmp {
public:
    static constexpr double kFbSign = -1.0;       // negative feedback (checked: gain falls with the loop closed)
    double fbSign = kFbSign;
    explicit BlueAngelAmp(double fbSign_ = kFbSign) : fbSign(fbSign_) { build(); }
    void setDiagnostics(bool on) { diag = on; for (auto* c : all()) c->allOutputs = on; }

    // fsOS = rate the circuit runs at; os = oversampling factor (host rate = fsOS / os)
    void prepare(double fsOS_, int os_) {
        fsOS = fsOS_; os = std::max(1, os_);
        tank.prepare(fsOS / os);
        aaLP1.lp(5500.0, 0.6, fsOS); aaLP2.lp(5500.0, 0.6, fsOS);
        rvLP1.lp(6000.0, 0.6, fsOS); rvLP2.lp(6000.0, 0.6, fsOS);
        dcOut.setLP(5.0, fsOS);
        warmup();
    }
    void setSettings(const BASettings& s) { Tg = s; if (!initialised) S = s; }
    const BASettings& settings() const { return S; }

    // one sample at the circuit rate: volts at the guitar input -> volts at the chosen output:
    // Speaker: across the speaker; DI Out: at the slave jack (into a 10K input); Preamp Out:
    // the signal at V5a's grid, where the preamp hands off to the power amp
    double process(double vin) {
        if (--ctrlCount <= 0) { controlTick(kCtrl / fsOS, false); ctrlCount = kCtrl; }
        updateRails(1.0 / fsOS);
        return step(vin);
    }

    struct OpPoint {
        double v1ap, v1ak, cf, v2ap, v2ak, v2bp, v2bk, v4bp, v4bk, v3p, v3k, v4ap, v4ak,
               v5ap, v5bp, v5k, X, mojoE, mojoIe, gE1, gS1, K84, K66, IaE, IaS, Ig2E, Ig2S, vA, vB, vC, vD, vE;
    };
    OpPoint opPoint() const;
    int newtonFailures() const;
    bool powerAmpTest = false;            // test hook: vin drives V5a's grid directly
    bool debugStaticRails = false;
    double prePlateV2b() const { return PRE.out(oP_p2b); }
    double preOut() const { return PRE.out(oP_g5); }        // signal at V5a's grid
    double lastSpeaker = 0.0;
    double speakerScale() const;          // speaker volts per referred volt at node N2

    // ---- estimated parts (not on the drawings); public for the checks
    static constexpr double kRaa = 4000.0;    // OT: plate-to-plate impedance at the 8 Ω tap
    static constexpr double kTrimLo = 6.6e3;  // "factory preset 6K6": wiper to the bottom end
    static constexpr double kVpk = 389.0;     // 275 VAC peak
    static constexpr double kReq = 300.0;     // rectifier + winding (fitted: A = 315 V in Simul-Link)

private:
    BASettings S, Tg; bool initialised = false, diag = false;
    double fsOS = 96000; int os = 1;
    static constexpr int kCtrl = 32;
    int ctrlCount = 0;

    // ---- PRE
    Circuit PRE;
    std::unique_ptr<Triode> tV1a, tV1b, tV2a, tV2b, tV4b; std::unique_ptr<GridDiode> dG3, dG5;
    std::unique_ptr<PnpDarlington> qMojo;
    int uP_in, uP_E, uP_D, uP_rv, uP_V;
    int rP_in1, rP_g1, rP_in2, rP_fat, rP_trU, rP_trL, rP_bass, rP_mid, rP_volU, rP_volL, rP_brt, rP_rvU, rP_rvL;
    int oP_em, oP_g3, oP_g5, oP_p1, oP_k1, oP_cf, oP_p2a, oP_k2a, oP_p2b, oP_k2b, oP_p4b, oP_k4b;
    // ---- reverb drive & recovery (host rate)
    Circuit RD; std::unique_ptr<Triode> tV3; int uRD_g, uRD_B, oRD_t, oRD_p, oRD_k;
    Circuit RR; std::unique_ptr<Triode> tV4a; int uRR_g, uRR_E, oRR_p, oRR_k;
    SpringTank tank; Biquad aaLP1, aaLP2, rvLP1, rvLP2;
    double revAcc = 0, vRevHost = 77, revDC = 77, vRev = 77, kV3 = 3.0; int tankPhase = 0;
    double revOffTime = 0.0; bool warming = false;
    static constexpr double kRevSleep = 8.0;
    // ---- PA
    Circuit PA;
    std::unique_ptr<Triode> tV5a, tV5b; std::unique_ptr<BAStage> st; std::unique_ptr<SatCore> core;
    int uPA_g, uPA_C, rPA_sw84, rPA_sw66;
    int rSp_Re, rSp_LeS, lSp_Le, lSp_L2, rSp_R2, rSp_Res, lSp_Lces, cSp_Ces;
    int oPA_X, oPA_K, oPA_pa, oPA_pb, oPA_gE1, oPA_gS1, oPA_K84, oPA_K66, oPA_N2, oPA_P;
    double tLP = 22.0, kPI = 24.0, vPrim = 0.0;
    OnePole tFilt, dcOut;
    // switch glides (log resistance, pop-free)
    double gIn = 0, gFat = 0, gBrt = 0, g84 = 0, g66 = 0;
    bool allCathodes = false;      // warm-up: the first DC step starts with every cathode connected
    // rails
    double vA = 315, vB = 313, vC = 306, vD = 265, vE = 180;
    double lastIA = 0.24, IB = 0.033, I0E = 0.0035, IE = 0.0035;

    std::vector<Circuit*> all() { return {&PRE, &RD, &RR, &PA}; }
    void build(); void buildPRE(); void buildRev(); void buildPA();
    void applyValues(bool instant, double dt);
    void controlTick(double dt, bool instant);
    void updateRails(double dt);
    void railsStatic();
    double step(double vin);
    void warmup();
    void setVar(Circuit& c, int id, double R) { double cur = c.getR(id); if (std::fabs(cur - R) > 2e-3 * cur) c.setR(id, R); }
};

//============================================================================
inline void BlueAngelAmp::build() { buildPRE(); buildRev(); buildPA(); for (auto* c : all()) c->finalize(); }

// 12AX7 per section: grid-plate 1.7 pF (+0.3 pF wiring), grid-cathode 1.6 pF, 1 pF wiring at the grid
constexpr double kCgp = 2.0e-12, kCgk = 1.6e-12, kCwire = 1.0e-12;
inline void addTriodeCaps(Circuit& c, int g, int p, int k, bool gridIsSource = false) {
    c.addC(g, p, kCgp); c.addC(g, k, kCgk); if (!gridIsSource) c.addC(g, 0, kCwire);
}
constexpr double kOn = 0.5, kOff = 1e10;       // switch contact: closed / open

// ------------------------------------------------------------------ preamp
inline void BlueAngelAmp::buildPRE() {
    auto& c = PRE;
    int in = c.addNode(), nE = c.addNode(), nD = c.addNode(), rv = c.addNode();
    uP_in = c.addVsrc(in, 0); uP_E = c.addVsrc(nE, 0); uP_D = c.addVsrc(nD, 0); uP_rv = c.addVsrc(rv, 0);
    // ---- input jacks. Input 1's switch grounds its tip when nothing is plugged in.
    int j1 = c.addNode(), j2 = c.addNode(), g1 = c.addNode();
    rP_in1 = c.addR(in, j1, kOn); rP_g1 = c.addR(j1, 0, kOff); rP_in2 = c.addR(in, j2, kOff);
    c.addR(j1, g1, 1.5e6); c.addC(j1, g1, 180e-12);
    c.addR(j2, g1, 3.3e6); c.addC(j2, g1, 47e-12);
    c.addR(g1, 0, 1e6); c.addC(g1, 0, 500e-12);
    // ---- V1a: 100K plate, 1K5 || 3.3 µF; V1b cathode follower, 100K
    int p1 = c.addNode(), k1 = c.addNode(), cf = c.addNode();
    c.addR(nE, p1, 100e3); c.addR(k1, 0, 1.5e3); c.addC(k1, 0, 3.3e-6);
    c.addR(cf, 0, 100e3);
    addTriodeCaps(c, g1, p1, k1);
    c.addC(p1, 0, 3e-12);
    // ---- tone stack (fed from the follower; see the notes)
    int T = c.addNode(), y = c.addNode(), f1 = c.addNode(), L = c.addNode(), W = c.addNode(), B = c.addNode(), M = c.addNode();
    c.addC(cf, T, 250e-12);                                   // treble cap
    c.addC(cf, y, 250e-12); c.addR(y, T, 10e6);              // drawn: cap + 10M from the feed to the treble pot
    c.addC(cf, f1, 180e-12); rP_fat = c.addR(f1, T, kOff);    // FAT: 180 pF
    c.addR(cf, L, 180e3);                                     // slope
    c.addC(L, B, 0.1e-6); c.addC(L, M, 0.047e-6);
    rP_trU = c.addR(T, W, 125e3); rP_trL = c.addR(W, B, 125e3);   // TREBLE 250KA
    rP_bass = c.addR(B, M, 125e3);                                 // BASS 250KA (rheostat)
    rP_mid = c.addR(M, 0, 12.5e3);                                 // MID 25KL (rheostat)
    // ---- VOLUME 1M (audio), 120 pF bright cap; BRT: .005 + 330K from the wiper to V2a's cathode
    int g2a = c.addNode(), b1 = c.addNode(), b2 = c.addNode();
    rP_volU = c.addR(W, g2a, 500e3); rP_volL = c.addR(g2a, 0, 500e3);
    c.addC(W, g2a, 120e-12);
    int p2a = c.addNode(), k2a = c.addNode();
    rP_brt = c.addR(g2a, b1, kOff); c.addC(b1, b2, 0.005e-6); c.addR(b2, k2a, 330e3);
    c.addR(nE, p2a, 100e3); c.addR(k2a, 0, 1.5e3); c.addC(k2a, 0, 1e-6);
    addTriodeCaps(c, g2a, p2a, k2a);
    // ---- .047 / 220K / 470K || 47p -> V2b: 100K plate, 1K5 || 16 µF
    int x2 = c.addNode(), g2b = c.addNode(), p2b = c.addNode(), k2b = c.addNode();
    c.addC(p2a, x2, 0.047e-6); c.addR(x2, g2b, 220e3); c.addR(g2b, 0, 470e3); c.addC(g2b, 0, 47e-12);
    c.addR(nE, p2b, 100e3); c.addR(k2b, 0, 1.5e3); c.addC(k2b, 0, 16e-6);
    addTriodeCaps(c, g2b, p2b, k2b);
    // ---- V2b plate -> .047 -> N: reverb send and dry path
    int N = c.addNode(), s1 = c.addNode(), s2 = c.addNode(), g3 = c.addNode();
    c.addC(p2b, N, 0.047e-6);
    c.addR(N, s1, 100.0);
    c.addR(s1, g3, 3.3e6); c.addR(s1, s2, 1.8e3); c.addC(s2, g3, 250e-12);
    // V3 (both halves in parallel) runs at the host rate in its own block, so its input
    // capacitance is a fixed estimate: 2 x (Cgk + Cgp (1 + gain ≈ 10)) + wiring
    c.addR(g3, 0, 1e6); c.addC(g3, 0, 45e-12);
    // dry: 680K into REVERB 100KL; the return (V4a, Thevenin 94K) comes in through .005 on the wiper
    int Pn = c.addNode(), rw = c.addNode(), r1 = c.addNode();
    c.addR(N, Pn, 680e3);
    rP_rvU = c.addR(Pn, rw, 50e3); rP_rvL = c.addR(rw, 0, 50e3);
    c.addR(rv, r1, 94e3); c.addC(r1, rw, 0.005e-6);
    // 680 - 3K3 - factory trim 20KL (set to 6K6) - 330 to ground; .001 on the wiper; .01 out
    int t1 = c.addNode(), tt = c.addNode(), tw = c.addNode(), tb = c.addNode(), mo = c.addNode();
    c.addR(Pn, t1, 680.0); c.addR(t1, tt, 3.3e3);
    c.addR(tt, tw, 20e3 - kTrimLo); c.addR(tw, tb, kTrimLo); c.addR(tb, 0, 330.0);
    c.addC(tw, 0, 0.001e-6);
    c.addC(tw, mo, 0.01e-6);
    // ---- "Mojo module" (board "SUB BLUES", traced from photos of a real module): PNP
    // Darlington emitter follower on the -15 V supply. IN (= mo) straight to the base;
    // base 1M to ground and 475K to the bias node; bias node 3K32 from -15 V, filtered by
    // the electrolytic (value not legible: 10 µF); collector on -15 V; emitter 3K32 to
    // ground; disc cap base-emitter (not legible: 100 pF); 1 µF out, 22K1 to ground at OUT.
    int nV = c.addNode(), bn = c.addNode(), em = c.addNode(), mout = c.addNode();
    uP_V = c.addVsrc(nV, 0);
    c.addR(mo, 0, 1e6); c.addR(mo, bn, 475e3);
    c.addR(bn, nV, 3.32e3); c.addC(bn, 0, 10e-6);
    c.addR(em, 0, 3.32e3); c.addC(mo, em, 100e-12);
    c.addC(em, mout, 1e-6); c.addR(mout, 0, 22.1e3);
    c.addC(mo, 0, 5e-12); c.addC(em, 0, 5e-12);
    // FX loop with nothing plugged in: both ends of FX MIX at the dry signal (the module's
    // OUT), so the wiper is the dry signal.
    int f2 = c.addNode(), g4b = c.addNode();
    c.addC(mout, f2, 0.02e-6); c.addR(f2, g4b, 470.0); c.addR(g4b, 0, 47e3);
    // ---- V4b (FX return): 220K plate from D, 1K5 || 1 µF
    int p4b = c.addNode(), k4b = c.addNode();
    c.addR(nD, p4b, 220e3); c.addR(k4b, 0, 1.5e3); c.addC(k4b, 0, 1e-6);
    addTriodeCaps(c, g4b, p4b, k4b);
    // 100K - .047 - Q (1K + 10K + 82K to ground) - 100 - .02 -> V5a grid
    int q0 = c.addNode(), Q = c.addNode(), q1 = c.addNode(), g5 = c.addNode();
    c.addR(p4b, q0, 100e3); c.addC(q0, Q, 0.047e-6); c.addR(Q, 0, 93e3);
    c.addR(Q, q1, 100.0); c.addC(q1, g5, 0.02e-6);
    // V5a grid: 1M to the tail tap X (AC: the tail follows the grid; see step()), and its
    // input capacitance (fixed estimate; V5a itself is solved in PA)
    c.addR(g5, 0, 1e6); c.addC(g5, 0, 40e-12);
    // ---- tubes
    tV1a = std::make_unique<Triode>(p1, g1, k1, true);   c.addDevice(tV1a.get());
    tV1b = std::make_unique<Triode>(nE, p1, cf, true);   c.addDevice(tV1b.get());
    tV2a = std::make_unique<Triode>(p2a, g2a, k2a, true); c.addDevice(tV2a.get());
    tV2b = std::make_unique<Triode>(p2b, g2b, k2b, true); c.addDevice(tV2b.get());
    tV4b = std::make_unique<Triode>(p4b, g4b, k4b, true); c.addDevice(tV4b.get());
    qMojo = std::make_unique<PnpDarlington>(em, mo, nV); c.addDevice(qMojo.get());
    dG3 = std::make_unique<GridDiode>(g3); dG3->mult = 2.0; c.addDevice(dG3.get());
    dG5 = std::make_unique<GridDiode>(g5); c.addDevice(dG5.get());
    oP_g3 = c.addOutput(g3); oP_g5 = c.addOutput(g5);
    oP_p4b = c.addOutput(p4b, false); oP_k4b = c.addOutput(k4b, false); oP_em = c.addOutput(em, false);
    oP_p1 = c.addOutput(p1); oP_k1 = c.addOutput(k1, false); oP_cf = c.addOutput(cf);
    oP_p2a = c.addOutput(p2a); oP_k2a = c.addOutput(k2a, false); oP_p2b = c.addOutput(p2b);
    oP_k2b = c.addOutput(k2b, false);
}

// ---------------------------------------------------- reverb drive & recovery
inline void BlueAngelAmp::buildRev() {
    {   auto& c = RD;
        int g = c.addNode(), nB = c.addNode(), t = c.addNode(), p = c.addNode(), k = c.addNode();
        uRD_g = c.addVsrc(g, 0); uRD_B = c.addVsrc(nB, 0);
        c.addR(nB, t, 2.3e3);                     // primary DCR (313 V -> 306 V at 3 mA, drawing)
        c.addL(t, p, 5.0); c.addR(t, p, 22e3);    // primary inductance || reflected tank load (est.)
        c.addR(k, 0, 1e3); c.addC(p, k, 0.002e-6);
        tV3 = std::make_unique<Triode>(p, g, k, false);
        tV3->P = k12AX7(); tV3->P.kg1 *= 0.5;    // two sections in parallel
        c.addDevice(tV3.get());
        oRD_t = c.addOutput(t); oRD_p = c.addOutput(p); oRD_k = c.addOutput(k);
    }
    {   auto& c = RR;
        int g = c.addNode(), nE = c.addNode(), p = c.addNode(), k = c.addNode();
        uRR_g = c.addVsrc(g, 0); uRR_E = c.addVsrc(nE, 0);
        c.addR(nE, p, 220e3); c.addR(k, 0, 1e3); c.addC(p, 0, 30e-12);
        tV4a = std::make_unique<Triode>(p, g, k, false); c.addDevice(tV4a.get());
        oRR_p = c.addOutput(p); oRR_k = c.addOutput(k);
    }
}

// ------------------------------------------------------------ speaker loads
// Impedance at the tap the speaker is plugged into. Electrical analogue of a speaker in its
// cabinet: Re ─ Le ─ (L2 || R2) ─ (Res || Lces || Ces). Open-back cabinets: no box
// compliance, only the baffle's air-load mass.
struct SpeakerLoad { double Re, Le, L2, R2, Res, Lces, Ces; };
struct DriverData { double Re, Bl2, Mms, fs, Sd, Qmc, Lk; };   // Lk: voice-coil inductance scale (V30 = 1)
inline SpeakerLoad makeCab(const DriverData& d, double litresPerDriver, double addedMass_g, double scale) {
    const double rho_c2 = 1.42e5;
    const double Cms = 1.0 / (std::pow(2 * kPi * d.fs, 2) * d.Mms);
    const double Mms = d.Mms + addedMass_g * 1e-3;
    const double Cmt = litresPerDriver > 0 ? [&] { const double Cab = litresPerDriver * 1e-3 / (rho_c2 * d.Sd * d.Sd); return Cms * Cab / (Cms + Cab); }() : Cms;
    const double wc = 1.0 / std::sqrt(Mms * Cmt);
    const double Rms = wc * Mms / d.Qmc;
    SpeakerLoad L;
    L.Re = d.Re * scale; L.Le = 0.25e-3 * d.Lk * scale; L.L2 = 0.70e-3 * d.Lk * scale; L.R2 = 18.0 * d.Lk * scale;
    L.Res = d.Bl2 / Rms * scale; L.Lces = Cmt * d.Bl2 * scale; L.Ces = Mms / d.Bl2 / scale;
    return L;
}
// Celestion Vintage 30 (as in Trom-A-Verb): fs 75 Hz, Re 7.3 Ω; Bl, Mms, Sd of a measured
// V30-type driver. Mesa 2x12: two 16 Ω V30s in parallel = 8 Ω, ≈ 45 L per driver.
inline DriverData v30() { return {7.3, 13.88 * 13.88 * (7.3 / 6.9), 0.0277, 75.0, 0.0532, 3.5, 1.0}; }
// Celestion Custom 90 (MESA "Black Shadow" C90), 8 Ω: MESA's data Re 6.9 Ω, fs 85 Hz,
// 99 dB, 1.75" coil, 50 oz ceramic magnet. Same build as the V30 (1.75" coil, 50 oz), so Bl,
// Mms and Sd are the V30-type driver's; compliance set for fs = 85 Hz.
inline DriverData c90() { return {6.9, 13.88 * 13.88, 0.0277, 85.0, 0.0532, 3.5, 1.0}; }
// Jensen P10R (alnico), 8 Ω, Jensen's data sheet: Re 6.68 Ω, fs 97 Hz, Qms 14.83, Mms 15.2 g,
// Bl 5.83 T·m, Sd 330 cm², Le 0.54 mH at 1 kHz (0.6 x the V30's).
inline DriverData p10r() { return {6.68, 5.83 * 5.83, 0.0152, 97.0, 0.0330, 14.83, 0.6}; }
inline SpeakerLoad cabC90_1x12() { return makeCab(c90(), 0.0, 2.0, 1.0); }                // open back, single driver
inline SpeakerLoad cabV30_2x12() { auto d = v30(); d.Re = 7.3; return makeCab(d, 45.0, 3.0, 12.9 / 7.3 / 2.0); }
inline SpeakerLoad cabP10R_4x10() { return makeCab(p10r(), 0.0, 2.5, 1.0); }               // open back; 4 x 8 Ω series-parallel = 8 Ω

// --------------------------------------------- output transformer (a-a), estimates
// MESA's Blue Angel OT: no published data. Plate-to-plate impedance 4 kΩ at the 8 Ω tap
// (4 x EL84 class A; with an 8 Ω speaker on the 4 Ω jack the 6V6 pair sees 8 kΩ, which is
// what the manual recommends for the 6V6 position). Values typical of a 40 W guitar OT,
// HF corner ≈ 25 kHz into the rated load.
constexpr double kOT_Rp = 180.0, kOT_Rs = 0.25 * (BlueAngelAmp::kRaa / 8.0);
constexpr double kOT_Ll1 = 8.0e-3, kOT_Ll2 = 8.0e-3;
constexpr double kOT_Cp = 300e-12, kOT_Cs = 5e-12;
constexpr double kOT_Rc = 80e3;
constexpr double kOT_Rac1 = 8e3, kOT_Rac2 = 16e3;
constexpr double kOT_Lm = 30.0, kOT_phiS = 2.4;
// tube capacitances (data sheets): EL84 cin 10.8 pF, cgp 0.5 pF, cout 6.5 pF; 6V6GT cin 9 pF,
// cgp 0.9 pF, cout 7.5 pF; +5 pF socket / wiring per grid
constexpr double kEcin = 10.8e-12, kEcgp = 0.5e-12, kEcout = 6.5e-12, kScin = 9.0e-12, kScgp = 0.9e-12, kScout = 7.5e-12;

// ----------------------------------------- PI + output stage + OT + load + NFB
inline void BlueAngelAmp::buildPA() {
    auto& c = PA;
    int gA = c.addNode(), nC = c.addNode();
    uPA_g = c.addVsrc(gA, 0); uPA_C = c.addVsrc(nC, 0);
    int pA = c.addNode(), pB = c.addNode(), gB = c.addNode(), K = c.addNode(), X = c.addNode(), F = c.addNode(), fb = c.addNode();
    c.addR(nC, pA, 82e3); c.addC(nC, pA, 120e-12);
    c.addR(nC, pB, 100e3); c.addC(nC, pB, 120e-12);
    c.addC(pA, pB, 250e-12);
    c.addR(K, X, 1.2e3); c.addR(X, F, 10e3); c.addR(F, 0, 4.7e3);
    c.addR(gB, X, 1e6); c.addC(gB, F, 0.1e-6);
    addTriodeCaps(c, gA, pA, K, true);
    addTriodeCaps(c, gB, pB, K);
    // couplings, 220K grid leaks, 1K5 stoppers (EL84 pair: 750 Ω)
    int cA = c.addNode(), cB = c.addNode(), gE1 = c.addNode(), gS1 = c.addNode(), gE2 = c.addNode(), gS2 = c.addNode();
    c.addC(pA, cA, 0.047e-6); c.addR(cA, 0, 220e3); c.addR(cA, gE1, 750.0); c.addR(cA, gS1, 1.5e3);
    c.addC(pB, cB, 0.047e-6); c.addR(cB, 0, 220e3); c.addR(cB, gE2, 750.0); c.addR(cB, gS2, 1.5e3);
    // cathode networks behind the Progressive Linkage switch
    int K84 = c.addNode(), K66 = c.addNode(), N84 = c.addNode(), N66 = c.addNode();
    rPA_sw84 = c.addR(K84, N84, kOn); rPA_sw66 = c.addR(K66, N66, kOn);
    c.addR(N84, 0, 75.0); c.addC(N84, 0, 220e-6);
    c.addR(N66, 0, 270.0); c.addC(N66, 0, 220e-6);
    c.addC(K84, 0, 20e-12); c.addC(K66, 0, 20e-12);
    // output tubes: input capacitance (g1 to cathode, the cathode is AC ground in operation)
    c.addC(gE1, K84, 2 * kEcin + 5e-12); c.addC(gE2, K84, 2 * kEcin + 5e-12);
    c.addC(gS1, K66, kScin + 5e-12);     c.addC(gS2, K66, kScin + 5e-12);
    int P = c.addNode(), p1 = c.addNode(), p2 = c.addNode();
    c.addVCVS(p1, 0, P, 0, -0.5); c.addVCVS(p2, 0, P, 0, 0.5);
    c.addC(gE1, p1, 2 * kEcgp); c.addC(gE2, p2, 2 * kEcgp); c.addC(gS1, p1, kScgp); c.addC(gS2, p2, kScgp);
    // output transformer
    int P1 = c.addNode(), Mg = c.addNode(), S1 = c.addNode(), N2 = c.addNode();
    c.addC(P, 0, kOT_Cp + 0.5 * (2 * kEcout + kScout));
    c.addR(P, P1, kOT_Rp);
    c.addL(P1, Mg, kOT_Ll1); c.addR(P1, Mg, kOT_Rac1);
    st = std::make_unique<BAStage>(P, gE1, gE2, gS1, gS2, K84, K66); c.addDevice(st.get());
    core = std::make_unique<SatCore>(Mg); core->Lm = kOT_Lm; core->phiS = kOT_phiS; c.addDevice(core.get());
    c.addR(Mg, 0, kOT_Rc);
    c.addL(Mg, S1, kOT_Ll2); c.addR(Mg, S1, kOT_Rac2); c.addR(S1, N2, kOT_Rs);
    c.addC(N2, 0, kOT_Cs);
    // speaker load (values in applyValues)
    const double n2 = kRaa / 8.0;
    auto sp = cabC90_1x12();
    int a1 = c.addNode(), a2 = c.addNode(), a3 = c.addNode();
    rSp_Re = c.addR(N2, a1, sp.Re * n2);
    lSp_Le = c.addL(a1, a2, sp.Le * n2); rSp_LeS = c.addR(a1, a2, 1e9);
    lSp_L2 = c.addL(a2, a3, sp.L2 * n2); rSp_R2 = c.addR(a2, a3, sp.R2 * n2);
    rSp_Res = c.addR(a3, 0, sp.Res * n2); lSp_Lces = c.addL(a3, 0, sp.Lces * n2); cSp_Ces = c.addC(a3, 0, sp.Ces / n2);
    // negative feedback: 8 Ω tap (= V(N2)/n) -> 33K -> F (4K7 to ground)
    c.addVCVS(fb, 0, N2, 0, fbSign / std::sqrt(n2));
    c.addR(fb, F, 33e3);
    tV5a = std::make_unique<Triode>(pA, gA, K, false); c.addDevice(tV5a.get());
    tV5b = std::make_unique<Triode>(pB, gB, K, true);  c.addDevice(tV5b.get());
    oPA_X = c.addOutput(X); oPA_K = c.addOutput(K); oPA_N2 = c.addOutput(N2); oPA_P = c.addOutput(P);
    oPA_pa = c.addOutput(pA, false); oPA_pb = c.addOutput(pB, false);
    oPA_gE1 = c.addOutput(gE1, false); oPA_gS1 = c.addOutput(gS1, false);
    oPA_K84 = c.addOutput(K84, false); oPA_K66 = c.addOutput(K66, false);
}

//============================================================================
inline double BlueAngelAmp::speakerScale() const {
    const double tap = S.jack == 0 ? 4.0 : (S.jack == 2 ? 16.0 : 8.0);
    return std::sqrt(tap / 8.0) / std::sqrt(kRaa / 8.0);
}

inline void BlueAngelAmp::applyValues(bool instant, double dt) {
    double up, lo;
    // ---- switches: contacts glide in log resistance (≈ 15 ms) instead of jumping
    const double a = instant ? 1.0 : 1.0 - std::exp(-dt / 0.015);
    auto glide = [&](double& g, bool closed) { g += ((closed ? 1.0 : 0.0) - g) * a; };
    auto Rsw = [](double g) { return std::exp(std::log(kOff) + (std::log(kOn) - std::log(kOff)) * std::clamp(g, 0.0, 1.0)); };
    glide(gIn, S.input == 1);
    {   // Bright / Fat: slower (80 ms), the .005 µF of the Bright network charges to V2a's cathode
        const double a2 = instant ? 1.0 : 1.0 - std::exp(-dt / 0.08);
        gFat += ((S.fat ? 1.0 : 0.0) - gFat) * a2; gBrt += ((S.fat ? 0.0 : 1.0) - gBrt) * a2;
    }
    setVar(PRE, rP_in1, Rsw(1.0 - gIn)); setVar(PRE, rP_g1, Rsw(gIn)); setVar(PRE, rP_in2, Rsw(gIn));
    setVar(PRE, rP_fat, Rsw(gFat)); setVar(PRE, rP_brt, Rsw(gBrt));
    // Progressive Linkage: deck 1 connects the EL84 cathodes (Simul, EL84), deck 2 the 6V6s
    // (Simul, 6V6). Slower glide (120 ms): an open cathode floats up and cuts its tubes off.
    const double b = instant ? 1.0 : 1.0 - std::exp(-dt / 0.12);
    g84 += ((S.linkage != 0 || allCathodes ? 1.0 : 0.0) - g84) * b;
    g66 += ((S.linkage != 1 || allCathodes ? 1.0 : 0.0) - g66) * b;
    auto RswL = [](double g) { return std::exp(std::log(1e7) + (std::log(kOn) - std::log(1e7)) * std::clamp(g, 0.0, 1.0)); };
    setVar(PA, rPA_sw84, RswL(g84)); setVar(PA, rPA_sw66, RswL(g66));
    // ---- pots
    potSplit(250e3, taperAudio(S.treble), up, lo); setVar(PRE, rP_trU, up); setVar(PRE, rP_trL, lo);
    setVar(PRE, rP_bass, std::max(250e3 * taperAudio(S.bass), 20.0));
    setVar(PRE, rP_mid, std::max(25e3 * taperLin(S.mid), 20.0));
    potSplit(1e6, taperAudio(S.volume), up, lo); setVar(PRE, rP_volU, up); setVar(PRE, rP_volL, lo);
    potSplit(100e3, taperLin(S.reverb), up, lo); setVar(PRE, rP_rvU, up); setVar(PRE, rP_rvL, lo);
    // ---- speaker load, referred to the full primary through the jack's tap
    const double tap = S.jack == 0 ? 4.0 : (S.jack == 2 ? 16.0 : 8.0);
    const double n2 = kRaa / tap;
    if (S.load == 0) {
        setVar(PA, rSp_Re, 8.0 * n2); setVar(PA, rSp_LeS, 1e-3); setVar(PA, rSp_R2, 1e-3); setVar(PA, rSp_Res, 1e-3);
    } else {
        auto sp = S.load == 3 ? cabP10R_4x10() : (S.load == 2 ? cabV30_2x12() : cabC90_1x12());
        setVar(PA, rSp_Re, sp.Re * n2); setVar(PA, rSp_LeS, 1e9);
        PA.setL(lSp_Le, sp.Le * n2); PA.setL(lSp_L2, sp.L2 * n2); setVar(PA, rSp_R2, sp.R2 * n2);
        setVar(PA, rSp_Res, sp.Res * n2); PA.setL(lSp_Lces, sp.Lces * n2); PA.setC(cSp_Ces, sp.Ces / n2);
    }
}

inline void BlueAngelAmp::controlTick(double dt, bool instant) {
    const double k = instant ? 1.0 : 1.0 - std::exp(-dt / 0.025);
    auto sm = [&](double& c, double t) { c += (t - c) * k; };
    sm(S.volume, Tg.volume); sm(S.treble, Tg.treble); sm(S.mid, Tg.mid); sm(S.bass, Tg.bass); sm(S.reverb, Tg.reverb);
    sm(S.diLevel, Tg.diLevel); sm(S.sag, Tg.sag);
    S.input = Tg.input; S.fat = Tg.fat; S.linkage = Tg.linkage; S.load = Tg.load; S.jack = Tg.jack; S.output = Tg.output;
    applyValues(instant, dt);
}

//============================================================================
// Power supply. 275-0-275 VAC into a 5AR4: average-value model, 60 µF reservoir charged
// from the winding peak through the rectifier / winding resistance (fitted so A = 315 V
// with all six output tubes idling, as drawn). With fewer tubes on, A rises (as on the amp).
// Choke (≈ 60 Ω DCR) -> B; RC chain 2K7 -> C, 17K1 -> D (30 µF each). E: separate diodes,
// 100 / 33K / 15K, 30 µF each; held at 180 V idle, sags with the preamp's current.
inline void BlueAngelAmp::railsStatic() { vA = 315.0; vB = 313.0; vC = 306.0; vD = 265.0; vE = 180.0; }
// Sag (as in Trom-A-Verb) scales the rectifier / winding resistance and the choke's DCR. The
// source voltage is re-referenced so the idle rails stay where they are for every setting
// (idle currents per Progressive Linkage position, measured, following the switch's glide):
// only the drop under playing changes.
inline void BlueAngelAmp::updateRails(double dt) {
    if (debugStaticRails) { railsStatic(); return; }
    const double k = std::clamp(S.sag, 0.0, 2.0);
    const double I0A = 0.0290 + 0.1388 * g84 + 0.0657 * g66;     // idle: 6V6s 94.7 mA, EL84s 167.8 mA, both 233.5 mA
    const double I0B = 0.0084 + 0.0141 * g84 + 0.0052 * g66;
    const double Req = std::max(kReq * k, 2.0);
    const double Vpk = kVpk + I0A * (Req - kReq);
    vA += dt / 60e-6 * (std::max(0.0, Vpk - vA) / Req - lastIA);
    vB += (vA - 60.0 * I0B - 60.0 * k * (IB - I0B) - vB) * (1.0 - std::exp(-dt / 0.005));
    const double IC = 0.0039, ID = 0.0024;
    vC += (vB - IC * 2.7e3 - vC) * (1.0 - std::exp(-dt / (2.7e3 * 30e-6)));
    vD += (vC - ID * 17.1e3 - vD) * (1.0 - std::exp(-dt / (17.1e3 * 30e-6)));
    vE += (180.0 - 48e3 * (IE - I0E) - vE) * (1.0 - std::exp(-dt / 0.7));
}

//============================================================================
inline double BlueAngelAmp::step(double vin) {
    // ---- preamp
    dG3->vref = kV3;
    dG5->vref = kPI - tLP;
    dG5->enabled = S.output != 2 || warming;                   // Preamp Out: nothing loads V5a's grid
    PRE.setInput(uP_in, vin); PRE.setInput(uP_E, vE); PRE.setInput(uP_D, vD); PRE.setInput(uP_rv, vRev); PRE.setInput(uP_V, -15.0);
    PRE.process();
    // preamp current from E (for its sag): V1a, V2a, V2b plates, the follower, V4a
    IE = (3.0 * vE - PRE.out(oP_p1) - PRE.out(oP_p2a) - PRE.out(oP_p2b)) / 100e3 + PRE.out(oP_cf) / 100e3
         + (vE - vRevHost) / 220e3;
    // ---- reverb send -> V3 -> tank -> V4a, at the host rate (the tank passes < 5 kHz)
    revAcc += aaLP2.proc(aaLP1.proc(PRE.out(oP_g3)));
    if (++tankPhase >= os) {
        RD.setInput(uRD_g, revAcc / os); RD.setInput(uRD_B, vB); RD.process();
        kV3 = RD.out(oRD_k);
        const double drive = RD.out(oRD_t) - RD.out(oRD_p);
        // Reverb at 0 for 8 s (longer than the springs ring): tank and V4a sleep (see Trom-A-Verb)
        const bool revOff = S.reverb <= 1e-6 && Tg.reverb <= 1e-6;
        revOffTime = revOff ? std::min(revOffTime + os / fsOS, 2.0 * kRevSleep) : 0.0;
        if (warming || revOffTime < kRevSleep) {
            const double coil = tank.process(drive / 53.0) * 0.12;
            RR.setInput(uRR_g, coil); RR.setInput(uRR_E, vE); RR.process();
            vRevHost = RR.out(oRR_p);
        }
        revAcc = 0; tankPhase = 0;
    }
    vRev = rvLP2.proc(rvLP1.proc(vRevHost - revDC)) + revDC;
    double g5 = PRE.out(oP_g5);
    if (S.output == 2 && !warming) return lastSpeaker = dcOut.hp(g5);     // Preamp Out: no power amp
    if (powerAmpTest) g5 = vin;
    // ---- phase inverter + output stage + NFB
    PA.setInput(uPA_g, g5 + tLP); PA.setInput(uPA_C, vC);
    auto& s = *st;
    s.vA = vA;
    {   // screens: 470 Ω per tube from B, currents from the previous sample
        const double V = vPrim;
        const double va[4] = { vA - 0.5 * V, vA + 0.5 * V, vA - 0.5 * V, vA + 0.5 * V };
        const double kk[4] = { s.vK84, s.vK84, s.vK66, s.vK66 };
        double sum = 0;
        for (int t = 0; t < 4; ++t) {
            const auto& tube = t < 2 ? s.el : s.v6;
            const double ig2 = tube.screen(s.vg1k[t] / 1.0, s.vg2[t] - kk[t], va[(t & 1)] - kk[t]);
            s.ig2[t] = ig2;
            s.vg2[t] = vB - 470.0 * ig2;
            sum += (t < 2 ? 2.0 : 1.0) * ig2;
        }
        IB = sum + 0.003 + 0.0039;      // + reverb driver + C branch
    }
    PA.process();
    kPI = PA.out(oPA_K);
    tLP = tFilt.lp(PA.out(oPA_X));
    vPrim = PA.out(oPA_P);
    lastIA = s.Ia[0] + s.Ia[1] + s.Ia[2] + s.Ia[3] + IB;
    if (S.output == 1) {
        // DI Out: the slave jack. DI Level = 25KL (linear) across the 8 Ω tap (whichever speaker
        // jack is used), wiper into the next device's 10K input
        const double v8 = PA.out(oPA_N2) / std::sqrt(kRaa / 8.0);
        const double x = std::clamp(S.diLevel, 0.0, 1.0);
        const double rl = std::max(25e3 * x, 1.0), ru = std::max(25e3 * (1.0 - x), 1.0);
        const double rlL = rl * 10e3 / (rl + 10e3);
        lastSpeaker = dcOut.hp(v8 * rlL / (ru + rlL));
    } else lastSpeaker = dcOut.hp(PA.out(oPA_N2) * speakerScale());
    return lastSpeaker;
}

//============================================================================
inline void BlueAngelAmp::warmup() {
    S = Tg; initialised = true;
    warming = true; revOffTime = 0.0;
    for (auto* c : all()) c->allOutputs = true;
    railsStatic();
    allCathodes = true;
    controlTick(0.0, true);
    tFilt.setLP(2.0, fsOS);
    tank.reset(); revAcc = 0; tankPhase = 0;
    static constexpr double kStages[][2] = { {1.0, 40}, {0.1, 40}, {0.01, 60}, {2e-3, 150}, {5e-4, 200} };
    for (auto* c : all()) { c->resetStates(); c->setTimeStep(kStages[0][0], false); c->rebuild(); }
    tLP = 22.0; kPI = 24.0; vPrim = 0;
    const int osSave = os; os = 1;
    const bool dbg = debugStaticRails;
    for (int st_ = 0; st_ < 5; ++st_) {
        const double dt = kStages[st_][0];
        if (st_ > 0) for (auto* c : all()) c->switchMethod(dt, false);
        if (st_ == 1) allCathodes = false;
        const int sub = std::max(1, (int) std::ceil(dt / 2e-4));
        debugStaticRails = st_ < 2 || dbg;
        for (int n = 0; n < (int) kStages[st_][1]; ++n) {
            if (st_ == 1 && n <= 30) {
                // an unused tube group's cathode is opened step by step (log resistance)
                // and floats up until its tubes cut off
                const double w = 1.0 - n / 30.0;
                if (S.linkage == 0) g84 = w; else g84 = 1.0;
                if (S.linkage == 1) g66 = w; else g66 = 1.0;
                auto RswL = [](double g) { return std::exp(std::log(1e7) + (std::log(kOn) - std::log(1e7)) * g); };
                setVar(PA, rPA_sw84, RswL(g84)); setVar(PA, rPA_sw66, RswL(g66));
            }
            for (int k = 0; k < sub; ++k) updateRails(dt / sub);
            revDC = vRevHost; rvLP1.reset(); rvLP2.reset();
            step(0.0);
            tLP = PA.out(oPA_X);
        }
#ifdef BA_DEBUG_WARMUP
        std::printf("stage %d: fails PRE %d RD %d RR %d PA %d\n", st_, PRE.newtonFailures, RD.newtonFailures, RR.newtonFailures, PA.newtonFailures);
#endif
    }
    debugStaticRails = dbg;
    os = osSave;
    for (auto* c : all()) c->switchMethod(1.0 / fsOS, true);
    RD.switchMethod(os / fsOS, true); RR.switchMethod(os / fsOS, true);
    revDC = vRevHost; rvLP1.reset(); rvLP2.reset(); aaLP1.reset(); aaLP2.reset();
    tFilt.reset(tLP);
    dcOut.reset(0.0);
    for (int n = 0; n < 8192; ++n) { updateRails(1.0 / fsOS); step(0.0); }
    dcOut.reset(0.0);
    for (auto* c : all()) c->allOutputs = diag;
    ctrlCount = kCtrl;
    warming = false;
    revOffTime = S.reverb <= 1e-6 ? kRevSleep : 0.0;
}

inline BlueAngelAmp::OpPoint BlueAngelAmp::opPoint() const {
    OpPoint o{};
    o.v1ap = PRE.out(oP_p1); o.v1ak = PRE.out(oP_k1); o.cf = PRE.out(oP_cf);
    o.v2ap = PRE.out(oP_p2a); o.v2ak = PRE.out(oP_k2a); o.v2bp = PRE.out(oP_p2b); o.v2bk = PRE.out(oP_k2b);
    o.v4bp = PRE.out(oP_p4b); o.v4bk = PRE.out(oP_k4b);
    o.mojoE = PRE.out(oP_em); o.mojoIe = qMojo->Ie;
    o.v3p = RD.out(oRD_p); o.v3k = RD.out(oRD_k); o.v4ap = RR.out(oRR_p); o.v4ak = RR.out(oRR_k);
    o.v5ap = PA.out(oPA_pa); o.v5bp = PA.out(oPA_pb); o.v5k = PA.out(oPA_K); o.X = PA.out(oPA_X);
    o.gE1 = PA.out(oPA_gE1); o.gS1 = PA.out(oPA_gS1); o.K84 = PA.out(oPA_K84); o.K66 = PA.out(oPA_K66);
    o.IaE = st->Ia[0] / 2.0; o.IaS = st->Ia[2]; o.Ig2E = st->ig2[0]; o.Ig2S = st->ig2[2];
    o.vA = vA; o.vB = vB; o.vC = vC; o.vD = vD; o.vE = vE;
    return o;
}
inline int BlueAngelAmp::newtonFailures() const {
    int n = 0; for (auto* c : const_cast<BlueAngelAmp*>(this)->all()) n += c->newtonFailures; return n;
}

} // namespace tov
