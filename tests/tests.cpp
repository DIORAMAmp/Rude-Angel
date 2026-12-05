// tests.cpp — offline checks of the Blue Angel model (no JUCE): operating points against the
// drawing's voltages, output power per Progressive Linkage position, negative feedback, tone
// controls, hard signals (solver failures), switch pops, reverb sleep, CPU.
#include "../Source/dsp/BlueAngelAmp.h"
#include <cstdio>
#include <chrono>
#include <vector>
#include <functional>
using namespace tov;

static int fails = 0;
static void check(bool ok, const char* what) { if (!ok) ++fails; std::printf("  %-74s %s\n", what, ok ? "ok" : "FAIL"); }

// amplitude of frequency f (and THD) in the last 0.1 s of a sine run
static void sine(BlueAngelAmp& a, double fs, double f, double A, double secs, double& amp, double& thd, bool pre = false) {
    const int N = (int) (secs * fs), M0 = N - (int) (0.1 * fs);
    std::vector<double> y; y.reserve((size_t) (N - M0));
    for (int n = 0; n < N; ++n) { double v = a.process(A * std::sin(2 * kPi * f * n / fs)); if (n >= M0) y.push_back(pre ? a.preOut() : v); }
    double h[10] = {};
    for (int k = 1; k < 10; ++k) {
        double re = 0, im = 0;
        for (size_t n = 0; n < y.size(); ++n) { double ph = 2 * kPi * f * k * (double) (n + (size_t) M0) / fs; re += y[n] * std::cos(ph); im += y[n] * std::sin(ph); }
        h[k] = 2 * std::sqrt(re * re + im * im) / (double) y.size();
    }
    double hs = 0; for (int k = 2; k < 10; ++k) hs += h[k] * h[k];
    amp = h[1]; thd = std::sqrt(hs) / std::max(h[1], 1e-30);
}

int main() {
#if defined(__AVX2__)
    std::printf("(this build: AVX2 / FMA)\n");
#else
    std::printf("(this build: baseline SSE2 / no AVX2)\n");
#endif
    const double fs = 96000;
    BASettings def;

    std::printf("\n== Operating points (drawing's voltages in brackets) ==\n");
    const char* lkName[3] = { "2 x 6V6", "4 x EL84", "Simul-Link" };
    for (int lk = 2; lk >= 0; --lk) {
        BlueAngelAmp a; a.setDiagnostics(true); BASettings s; s.linkage = lk; a.setSettings(s); a.prepare(fs, 1);
        for (int n = 0; n < (int) (0.5 * fs); ++n) a.process(0.0);
        auto o = a.opPoint();
        std::printf("  %-10s A %.0f [315] B %.0f [313] C %.0f [306] D %.0f [265] E %.0f [180] | EL84 K %.1f [10] Ia %.1f mA | 6V6 K %.1f [20] Ia %.1f mA\n",
                    lkName[lk], o.vA, o.vB, o.vC, o.vD, o.vE, o.K84, o.IaE * 1e3, o.K66, o.IaS * 1e3);
        if (lk == 2) {
            std::printf("  preamp plates: V1a %.0f [117] V2a %.0f [117] V2b %.0f [119] V4b %.0f [126] V3 %.0f [306] V4a %.0f [77]; follower %.0f [118]\n",
                        o.v1ap, o.v2ap, o.v2bp, o.v4bp, o.v3p, o.v4ap, o.cf);
            std::printf("  phase inverter: plates %.0f / %.0f [238], cathodes %.1f [23]\n", o.v5ap, o.v5bp, o.v5k);
            std::printf("  Mojo module (MPSA63 follower on -15 V): emitter %.2f V, %.2f mA\n", o.mojoE, o.mojoIe * 1e3);
            check(o.mojoE < -8.0 && o.mojoE > -10.0 && o.mojoIe > 2e-3 && o.mojoIe < 3.3e-3, "Mojo module biased at about -8.8 V / 2.7 mA (1M / 475K divider, 3K32 emitter)");
            check(std::fabs(o.vA - 315) < 10 && std::fabs(o.vC - 306) < 10 && std::fabs(o.vD - 265) < 10, "Simul-Link: rails within 10 V of the drawing");
            check(std::fabs(o.K84 - 10) < 2.5 && std::fabs(o.K66 - 20) < 2.5, "Simul-Link: EL84 / 6V6 cathodes within 2.5 V of the drawing");
            check(std::fabs(o.v5ap - 238) < 15 && std::fabs(o.v5k - 23) < 3, "phase inverter within 15 V / 3 V");
            check(o.v1ap > 105 && o.v1ap < 135 && o.v2bp > 105 && o.v2bp < 135, "12AX7 gain stages within 15 V of the drawing");
        } else {
            check(lk == 1 ? o.IaS < 1e-4 : o.IaE < 1e-4, lk == 1 ? "4 x EL84: 6V6 cathodes open, 6V6s off" : "2 x 6V6: EL84 cathodes open, EL84s off");
        }
        check(a.newtonFailures() == 0, "no solver failures from cold start");
    }

    std::printf("\n== Output power, 1 kHz into 8 ohm (resistive) ==\n");
    {
        double a1, t1, a2, t2;
        {   BlueAngelAmp a(-1.0); BASettings s; s.load = 0; s.reverb = 0; a.setSettings(s); a.prepare(fs, 1); a.powerAmpTest = true; sine(a, fs, 1000, 0.1, 0.3, a1, t1); }
        {   BlueAngelAmp a(+1.0); BASettings s; s.load = 0; s.reverb = 0; a.setSettings(s); a.prepare(fs, 1); a.powerAmpTest = true; sine(a, fs, 1000, 0.1, 0.3, a2, t2); }
        std::printf("  negative feedback (33K / 4K7 from the 8 ohm tap): %.1f dB\n", 20 * std::log10(a2 / a1));
        check(a2 > a1 * 2.0, "feedback is negative (gain falls with the loop closed)");
        const double mesa[3] = { 18, 33, 38 };
        for (int lk = 0; lk < 3; ++lk) for (int jack : { 1, 0 }) {
            if (lk != 0 && jack == 0) continue;
            double p5 = 0, pmax = 0;
            for (double A = 0.5; A <= 60; A *= 1.25) {
                BlueAngelAmp a; BASettings s; s.linkage = lk; s.load = 0; s.jack = jack; s.reverb = 0; a.setSettings(s); a.prepare(fs, 1); a.powerAmpTest = true;
                double amp, thd; sine(a, fs, 1000, A, 0.25, amp, thd);
                const double P = amp * amp / 2.0 / 8.0;
                if (thd < 0.05) p5 = P; pmax = std::max(pmax, P);
            }
            std::printf("  %-10s on the %s jack: %4.1f W at 5 %% THD, %4.1f W max (MESA: %g W)\n", lkName[lk], jack == 0 ? "4 ohm" : "8 ohm", p5, pmax, mesa[lk]);
            if (jack == 1 && lk > 0) check(pmax > 0.85 * mesa[lk] && pmax < 1.25 * mesa[lk], "maximum power within -15 / +25 % of MESA's rating");
            if (jack == 0) check(pmax > 0.85 * mesa[lk] && pmax < 1.25 * mesa[lk], "2 x 6V6 on the 4 ohm jack (the manual's advice) within -15 / +25 %");
        }
    }

    std::printf("\n== Preamp response at V5a's grid (dB re 1 kHz; Volume 3) ==\n");
    {
        const double F[] = { 60, 120, 250, 500, 1000, 2000, 4000, 8000 };
        auto row = [&](const char* nm, BASettings s) {
            std::vector<double> r;
            for (double f : F) { BlueAngelAmp a; a.setSettings(s); a.prepare(fs, 1); double amp, thd; sine(a, fs, f, 0.003, std::max(0.2, 12.0 / f), amp, thd, true); r.push_back(20 * std::log10(amp / 0.003)); }
            std::printf("  %-18s", nm); for (size_t i = 0; i < r.size(); ++i) std::printf(" %6.1f", r[i] - r[4]); std::printf("   (1 kHz: %.1f dB)\n", r[4]);
            return r;
        };
        std::printf("  %-18s", "Hz"); for (double f : F) std::printf(" %6.0f", f); std::printf("\n");
        BASettings s; s.reverb = 0; s.volume = 0.3;
        auto d = row("default", s);
        auto t = s; t.treble = 0; auto t0 = row("Treble 0", t); t.treble = 1; auto t1 = row("Treble 10", t);
        t = s; t.bass = 0; auto b0 = row("Bass 0", t); t.bass = 1; auto b1 = row("Bass 10", t);
        t = s; t.mid = 0; auto m0 = row("Mid 0", t); t.mid = 1; row("Mid 10", t);
        t = s; t.fat = true; auto fa = row("Fat", t);
        t = s; t.input = 1; auto i2 = row("Input 2", t);
        check(t1[4] - t0[4] > 6 && b1[0] - b1[4] > b0[0] - b0[4] + 6 && m0[4] < d[4] - 6, "Treble, Bass and Mid act as a Fender-type stack");
        check(i2[4] < d[4] - 6, "Input 2: pad (-8.3 dB at low frequencies)");
        check(fa[4] > d[4] && fa[7] - fa[4] < d[7] - d[4], "Fat: fuller (more level, less top) than Bright");
    }

    std::printf("\n== Hard signals (0.3 / 1 / 4 V plucks at 82 / 659 / 1318 Hz, all knobs at 10) ==\n");
    {
        int worst = 0; bool fin = true;
        for (double rate : { 88200.0, 96000.0, 192000.0 }) for (int lk = 0; lk < 3; ++lk) for (int load = 1; load <= 3; ++load) for (double A : { 0.3, 1.0, 4.0 }) {
            BlueAngelAmp a; BASettings s; s.linkage = lk; s.load = load; s.volume = 1; s.treble = 1; s.mid = 1; s.bass = 1; s.reverb = 1; s.fat = load == 2;
            a.setSettings(s); a.prepare(rate, rate > 100000 ? 2 : 1);
            for (double f : { 82.0, 659.0, 1318.0 }) for (int n = 0; n < (int) (0.2 * rate); ++n) {
                const double t = n / rate; const double x = A * std::sin(2 * kPi * f * t) * std::exp(-t / 0.1) * (t < 0.002 ? t / 0.002 : 1.0);
                if (!std::isfinite(a.process(x))) fin = false;
            }
            worst = std::max(worst, a.newtonFailures());
        }
        std::printf("  88.2 / 96 / 192 kHz, every linkage and speaker: most solver failures %d\n", worst);
        check(fin && worst == 0, "no solver failures, output finite");
    }

    std::printf("\n== Switching at idle (Volume 5): transient at the speaker ==\n");
    {
        struct T { const char* nm; std::function<void(BASettings&)> f; };
        T tests[] = { {"Linkage Simul -> 4 x EL84", [](BASettings& s) { s.linkage = 1; }}, {"Linkage Simul -> 2 x 6V6", [](BASettings& s) { s.linkage = 0; }},
                      {"Bright -> Fat", [](BASettings& s) { s.fat = true; }}, {"Input 1 -> 2", [](BASettings& s) { s.input = 1; }},
                      {"Speaker 1x12 -> 4x10", [](BASettings& s) { s.load = 3; }}, {"Jack 8 -> 4 ohm", [](BASettings& s) { s.jack = 0; }} };
        double worst = 0; int nf = 0;
        for (auto& t : tests) {
            BlueAngelAmp a; BASettings s; a.setSettings(s); a.prepare(fs, 1);
            for (int n = 0; n < (int) (0.2 * fs); ++n) a.process(0.0);
            t.f(s); a.setSettings(s);
            double pk = 0; for (int n = 0; n < (int) (1.0 * fs); ++n) pk = std::max(pk, std::fabs(a.process(0.0)));
            std::printf("  %-28s %6.1f dBFS (0 dBFS = 25 V)\n", t.nm, 20 * std::log10(pk / 25.0 + 1e-12));
            worst = std::max(worst, pk); nf += a.newtonFailures();
        }
        check(worst < 25.0 * 0.0018 && nf == 0, "every switch below -55 dBFS, no solver failures");
    }

    std::printf("\n== Reverb sleep (Reverb at 0 for 8 s) ==\n");
    {
        const double FS = 25.0; double tail[2] = {0, 0}, dry = 0, click = 0; bool finite = true;
        for (int k = 0; k < 3; ++k) {
            BlueAngelAmp a; BASettings s; s.volume = 0.3; s.reverb = (k == 0) ? 0.6 : 0.0; a.setSettings(s); a.prepare(fs, 1);
            const int n9 = (int) (9.0 * fs), n1 = (int) (1.0 * fs);
            for (int n = 0; n < n9; ++n) a.process(0.0);
            if (k == 1) { s.reverb = 0.6; a.setSettings(s); }
            for (int n = 0; n < n1; ++n) { double y = a.process(0.0); if (k == 1) click = std::max(click, std::fabs(y)); }
            double e = 0; int cnt = 0;
            for (int n = 0; n < 2 * n1; ++n) {
                const double t = n / fs, x = t < 0.1 ? 0.2 * std::sin(2 * kPi * 330 * t) * std::exp(-t / 0.03) : 0.0;
                const double y = a.process(x); if (!std::isfinite(y)) finite = false;
                if (t > 0.8 && t < 1.8) { e += y * y; ++cnt; }
            }
            (k == 2 ? dry : tail[k]) = std::sqrt(e / cnt);
        }
        const double dT = 20 * std::log10(tail[1] / tail[0]);
        std::printf("  tail 0.8-1.8 s after a pluck: woken %.1f dBFS, never slept %.1f dBFS (%.1f dB apart), Reverb 0 %.1f dBFS; wake-up click %.1f dBFS\n",
                    20 * std::log10(tail[1] / FS), 20 * std::log10(tail[0] / FS), dT, 20 * std::log10(dry / FS + 1e-30), 20 * std::log10(click / FS + 1e-30));
        check(finite && std::fabs(dT) < 3.0 && tail[1] > 10 * dry && click < 1e-3 * FS, "reverb wakes with its tail intact and no click");
    }


    std::printf("\n== Output modes, Sag ==\n");
    {
        auto runSine = [&](BASettings s, double A, double& rms, double& vAmin, double& vAidle) {
            BlueAngelAmp a; a.setDiagnostics(true); a.setSettings(s); a.prepare(fs, 1);
            vAidle = a.opPoint().vA; vAmin = 1e9;
            double e = 0; int n0 = (int) (0.2 * fs), N = (int) (0.5 * fs);
            for (int n = 0; n < N; ++n) {
                const double y = a.process(A * std::sin(2 * kPi * 220 * n / fs));
                if (n >= n0) { e += y * y; vAmin = std::min(vAmin, a.opPoint().vA); }
            }
            rms = std::sqrt(e / (N - n0));
        };
        double sp, di10, di5, pre, t1, t2;
        BASettings s; s.volume = 0.3;
        runSine(s, 0.05, sp, t1, t2);
        s.output = 1; s.diLevel = 1.0; runSine(s, 0.05, di10, t1, t2);
        s.diLevel = 0.5; runSine(s, 0.05, di5, t1, t2);
        s.output = 2; runSine(s, 0.05, pre, t1, t2);
        std::printf("  220 Hz, Volume 3: speaker %.2f V rms; DI Level 10 %.2f V, DI Level 5 %.2f V (%.1f dB); Preamp Out %.2f V rms\n",
                    sp, di10, di5, 20 * std::log10(di5 / di10), pre);
        check(std::fabs(20 * std::log10(di10 / sp)) < 0.2, "DI Out at DI Level 10 = the 8 ohm tap (speaker on the 8 ohm jack)");
        check(std::fabs(20 * std::log10(di5 / di10) + 10.2) < 0.5, "DI Level 5: 25KL linear into a 10K input, -10.2 dB");
        check(pre > 0.01 && std::isfinite(pre), "Preamp Out: signal at V5a's grid");
        // CPU: Preamp Out skips the power amp
        auto cpu = [&](int out) {
            BlueAngelAmp a; BASettings q; q.output = out; a.setSettings(q); a.prepare(fs, 1);
            auto t0 = std::chrono::steady_clock::now();
            for (int n = 0; n < (int) (1.0 * fs); ++n) a.process(0.2 * std::sin(2 * kPi * 220 * n / fs));
            return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() * 100.0;
        };
        const double cS = cpu(0), cP = cpu(2);
        std::printf("  CPU (96 kHz, 1x): Speaker %.0f %%, Preamp Out %.0f %% of one core\n", cS, cP);
        check(cP < 0.75 * cS, "Preamp Out uses clearly less CPU");
        // Sag: idle rails unchanged, drop under full power scales
        double r, a0, i0, a5, i5, a10, i10;
        BASettings g; g.volume = 1.0; g.load = 0;
        g.sag = 0.0; runSine(g, 0.3, r, a0, i0);
        g.sag = 1.0; runSine(g, 0.3, r, a5, i5);
        g.sag = 2.0; runSine(g, 0.3, r, a10, i10);
        std::printf("  Sag 0 / 5 / 10: idle A %.1f / %.1f / %.1f V; lowest A playing flat out %.1f / %.1f / %.1f V\n", i0, i5, i10, a0, a5, a10);
        check(std::fabs(i0 - i5) < 1.0 && std::fabs(i10 - i5) < 1.0, "Sag: idle rails the same for every setting");
        check(i0 - a0 < i5 - a5 && i5 - a5 < i10 - a10, "Sag: the supply drops more as Sag goes up");
    }
    std::printf("\n== CPU (this machine), 96 kHz, 1x ==\n");
    for (int rv = 1; rv >= 0; --rv) {
        BlueAngelAmp a; BASettings s; s.reverb = rv ? 0.5 : 0.0; a.setSettings(s); a.prepare(fs, 1);
        auto t0 = std::chrono::steady_clock::now();
        for (int n = 0; n < (int) (2.0 * fs); ++n) a.process(0.2 * std::sin(2 * kPi * 220 * n / fs));
        const double dt = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::printf("  Reverb %s: 2 s of audio in %.2f s (%.0f %% of one core)\n", rv ? "5" : "0", dt, dt / 2.0 * 100);
    }

    std::printf("\n%s (%d checks flagged)\n", fails ? "SOME CHECKS FLAGGED" : "ALL CHECKS PASSED", fails);
    return fails ? 1 : 0;
}
