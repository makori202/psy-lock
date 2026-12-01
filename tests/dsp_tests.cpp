#include "../Source/Dsp.h"
#include <cstdio>
#include <memory>
#include <random>

using namespace psy;
static int fails = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++fails; printf("  FAIL: "); printf(__VA_ARGS__); printf("\n"); } else { printf("  ok:   "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static const double SR = 48000.0;

static double lockinAmp(const std::vector<float>& x, int s0, int len, double f, double* phaseOut = nullptr) {
    double I = 0, Q = 0;
    for (int i = 0; i < len; ++i) {
        double t = (double) (s0 + i) / SR;
        I += x[(size_t) (s0 + i)] * std::sin(2 * kPi * f * t);
        Q += x[(size_t) (s0 + i)] * std::cos(2 * kPi * f * t);
    }
    if (phaseOut) *phaseOut = std::atan2(Q, I);
    return 2.0 * std::sqrt(I * I + Q * Q) / len;
}

static void run(Engine& e, std::vector<float>& L, std::vector<float>& R, const std::vector<float>* sc,
                const Params& p, const Transport* trStart = nullptr, int block = 512)
{
    int n = (int) L.size();
    Transport tr; if (trStart) tr = *trStart;
    for (int pos = 0; pos < n; pos += block) {
        int len = std::min(block, n - pos);
        const float* s = sc ? sc->data() + pos : nullptr;
        e.process(L.data() + pos, R.data() + pos, s, s, len, p, tr);
        tr.ppq += len * (tr.bpm / 60.0 / SR);
    }
}

static std::vector<float> kickTrain(int n, double bpm, double startSec = 0.0, double tau = 0.12) {
    std::vector<float> k((size_t) n, 0.f);
    double period = 60.0 / bpm * SR;
    for (double st = startSec * SR; st < n; st += period) {
        for (int i = 0; i < (int) (0.3 * SR) && (int) st + i < n; ++i) {
            double t = i / SR;
            double f = 50.0 + 70.0 * std::exp(-t / 0.02);
            static double ph; if (i == 0) ph = 0; ph += 2 * kPi * f / SR;
            k[(size_t) ((int) st + i)] += (float) (0.9 * std::sin(ph) * std::exp(-t / tau));
        }
    }
    return k;
}

int main() {
    // ---------------------------------------------------------------- T1
    printf("T1 crossover/allpass flatness (depth 0, mono off)\n");
    for (double f : { 30.0, 60.0, 140.0, 300.0, 1000.0, 5000.0 }) {
        auto e = std::make_unique<Engine>(); e->prepare(SR);
        Params p; p.subDepth = 0; p.topDepth = 0; p.monoBelowHz = 20; p.mode = 1;
        int n = (int) SR * 2;
        std::vector<float> L((size_t) n), R((size_t) n), ref((size_t) n);
        for (int i = 0; i < n; ++i) { L[(size_t) i] = R[(size_t) i] = ref[(size_t) i] = (float) (0.5 * std::sin(2 * kPi * f * i / SR)); }
        run(*e, L, R, nullptr, p);
        double a = lockinAmp(L, n - 24000, 24000, f), b = lockinAmp(ref, n - 24000, 24000, f);
        CHECK(std::fabs(20 * std::log10(a / b)) < 0.1, "%.0f Hz gain error %.3f dB", f, 20 * std::log10(a / b));
    }

    // ---------------------------------------------------------------- T2
    printf("T2 mono-below\n");
    {
        auto e = std::make_unique<Engine>(); e->prepare(SR);
        Params p; p.subDepth = 0; p.topDepth = 0; p.monoBelowHz = 120; p.mode = 1;
        int n = (int) SR * 2;
        std::vector<float> L((size_t) n), R((size_t) n);
        for (int i = 0; i < n; ++i) {
            double s60 = 0.4 * std::sin(2 * kPi * 40 * i / SR), s2k = 0.3 * std::sin(2 * kPi * 2000 * i / SR);
            L[(size_t) i] = (float) (s60 + s2k); R[(size_t) i] = (float) (-s60 + s2k);
        }
        run(*e, L, R, nullptr, p);
        double l60 = lockinAmp(L, n - 24000, 24000, 40), r60 = lockinAmp(R, n - 24000, 24000, 40);
        double l2k = lockinAmp(L, n - 24000, 24000, 2000);
        CHECK(l60 < 0.02 && r60 < 0.02, "out-of-phase 40Hz collapsed to mono (L=%.4f R=%.4f)", l60, r60);
        CHECK(std::fabs(l2k - 0.3) < 0.01, "2 kHz untouched (%.3f)", l2k);
    }

    // ---------------------------------------------------------------- T3
    printf("T3 phase rotator lag at f0\n");
    for (double f0 : { 55.0, 80.0 }) for (double ph : { 30.0, 90.0, 135.0, 170.0 }) {
        PhaseRotator pr; pr.set(SR, f0, ph);
        int n = (int) SR; std::vector<float> in((size_t) n), out((size_t) n);
        for (int i = 0; i < n; ++i) { in[(size_t) i] = (float) std::sin(2 * kPi * f0 * i / SR); out[(size_t) i] = pr.process(in[(size_t) i]); }
        double p1, p2; lockinAmp(in, n / 2, 24000, f0, &p1); double amp = lockinAmp(out, n / 2, 24000, f0, &p2);
        double lag = (p1 - p2) * 180 / kPi; while (lag < 0) lag += 360; while (lag > 360) lag -= 360;
        CHECK(std::fabs(lag - ph) < 1.5 && std::fabs(amp - 1) < 0.01, "f0=%.0f want %.0f deg got %.2f deg (amp %.3f)", f0, ph, lag, amp);
    }

    // ---------------------------------------------------------------- T4
    printf("T4 sidechain ducking behaviour\n");
    {
        auto e = std::make_unique<Engine>(); e->prepare(SR);
        Params p; p.mode = 1; p.subDepth = 0.9f; p.topDepth = 0.4f; p.monoBelowHz = 20; p.threshDb = -30;
        const double bpm = 145; int n = (int) (SR * 3.5);
        auto kick = kickTrain(n, bpm, 0.1, 0.05);
        std::vector<float> L((size_t) n), R((size_t) n), in((size_t) n);
        for (int i = 0; i < n; ++i) {
            // NOTE: tones below are exact multiples of 50 Hz so the lock-in window is clean
            double s = 0.5 * std::sin(2 * kPi * 50 * i / SR) + 0.2 * std::sin(2 * kPi * 400 * i / SR);
            L[(size_t) i] = R[(size_t) i] = in[(size_t) i] = (float) s;
        }
        run(*e, L, R, &kick, p);
        int kicks = 0; double period = 60.0 / bpm * SR; for (double st = 0.1 * SR; st < n; st += period) ++kicks;
        CHECK(std::abs(e->dbgTriggers - kicks) <= 1, "triggers %d vs kicks %d (no false retriggers)", e->dbgTriggers, kicks);

        int k3 = (int) (0.1 * SR + 3 * period);              // 4th kick start
        int D = e->D;
        double aOutDuck = lockinAmp(L, k3 + D + (int) (0.006 * SR), 960, 50);
        double aInDuck = lockinAmp(in, k3 + (int) (0.006 * SR), 960, 50);
        CHECK(aOutDuck / aInDuck < 0.2, "sub gain during kick %.3f (want ~0.10)", aOutDuck / aInDuck);
        double aOutRec = lockinAmp(L, k3 + D + (int) (0.385 * SR), 960, 50);
        double aInRec = lockinAmp(in, k3 + (int) (0.385 * SR), 960, 50);
        CHECK(aOutRec / aInRec > 0.97, "sub gain before next kick %.3f (want ~1.0)", aOutRec / aInRec);
        double tOut = lockinAmp(L, k3 + D + (int) (0.006 * SR), 960, 400);
        double tIn = lockinAmp(in, k3 + (int) (0.006 * SR), 960, 400);
        CHECK(std::fabs(tOut / tIn - 0.6) < 0.08, "top gain during kick %.3f (want ~0.60)", tOut / tIn);
        CHECK(e->grSubDb.load() < 0, "GR meter reads %.1f dB", e->grSubDb.load());
        bool finite = true; for (float v : L) if (!std::isfinite(v)) finite = false;
        CHECK(finite, "output finite");
    }

    // ---------------------------------------------------------------- T4b lookahead
    printf("T4b lookahead: ducking must lead the bass\n");
    {
        auto kickEdge = [&](float la) {
            auto e = std::make_unique<Engine>(); e->prepare(SR);
            Params p; p.mode = 1; p.subDepth = 1.0f; p.topDepth = 1.0f; p.monoBelowHz = 20; p.attackMs = 0.2f; p.lookaheadMs = la;
            int n = (int) SR; std::vector<float> L((size_t) n, 0.5f), R((size_t) n, 0.5f), sc((size_t) n, 0.f);
            for (int i = 24000; i < n; ++i) sc[(size_t) i] = 0.8f;
            run(*e, L, R, &sc, p);
            int idx = 24000; while (idx < n && std::fabs(L[(size_t) idx]) > 0.25f * 0.5f + 0.125f) ++idx;  // first sample below ~50%
            return idx - 24000;
        };
        int a = kickEdge(0.0f), b = kickEdge(1.0f), c = kickEdge(2.0f);
        printf("  ducking crosses 50%% at +%d / +%d / +%d samples after the kick for look=0/1/2 ms\n", a, b, c);
        CHECK(a > b && b > c && (a - c) > 80, "more lookahead -> earlier ducking");
    }

    // ---------------------------------------------------------------- T5
    printf("T5 BPM grid sample accuracy\n");
    {
        auto e = std::make_unique<Engine>(); e->prepare(SR);
        std::vector<long long> ticks; e->dbgTickLog = &ticks;
        Params p; p.mode = 2; p.gridDivPerBeat = 1; p.gridOffsetMs = 0;
        int n = (int) (SR * 4); std::vector<float> L((size_t) n, 0.f), R((size_t) n, 0.f);
        Transport tr; tr.valid = true; tr.playing = true; tr.bpm = 145; tr.ppq = 0.0;
        run(*e, L, R, nullptr, p, &tr, 480);
        double period = 60.0 / 145 * SR; bool ok = !ticks.empty();
        for (size_t i = 0; i < ticks.size(); ++i) if (std::fabs((double) ticks[i] - std::ceil(i * period)) > 1.5) ok = false;
        CHECK(ok && (int) ticks.size() >= 9, "%zu ticks, all within 1 sample of the beat", ticks.size());
        auto e2 = std::make_unique<Engine>(); e2->prepare(SR);
        std::vector<long long> t2; e2->dbgTickLog = &t2; p.gridDivPerBeat = 4; p.gridOffsetMs = 5.0f;
        std::vector<float> L2((size_t) n, 0.f), R2((size_t) n, 0.f);
        run(*e2, L2, R2, nullptr, p, &tr, 480);
        double s16 = period / 4; double expect0 = (s16 - 5e-3 * SR);
        CHECK(t2.size() > 30 && std::fabs((double) t2[0] - std::ceil(expect0)) < 2.5, "1/16 grid + 5 ms offset: first tick %lld (expect ~%.0f)", t2[0], expect0);
    }

    // ---------------------------------------------------------------- T6
    printf("T6 bypass = latency-aligned passthrough\n");
    {
        auto e = std::make_unique<Engine>(); e->prepare(SR);
        Params p; p.bypass = true; p.mode = 1;
        int n = (int) SR; std::mt19937 rng(1); std::uniform_real_distribution<float> d(-0.5f, 0.5f);
        std::vector<float> L((size_t) n), R((size_t) n), ref;
        for (auto& v : L) v = d(rng); R = L; ref = L;
        run(*e, L, R, nullptr, p);
        double maxErr = 0; for (int i = 20000; i < n; ++i) maxErr = std::max(maxErr, (double) std::fabs(L[(size_t) i] - ref[(size_t) (i - e->D)]));
        CHECK(maxErr < 1e-5, "max error vs delayed input %.2e", maxErr);
    }

    // ---------------------------------------------------------------- T7
    printf("T7 Auto-Align recovers a known phase offset\n");
    for (double thetaDeg : { 130.0, 250.0, 40.0 }) {
        auto e = std::make_unique<Engine>(); e->prepare(SR);
        Params p; p.mode = 1; p.subDepth = 0.5f; p.topDepth = 0.2f; p.monoBelowHz = 20; p.releaseMs = 150; p.phaseHz = 55;
        const double bpm = 145; int n = (int) (SR * 4); double period = 60.0 / bpm * SR;
        std::vector<float> kick((size_t) n, 0.f), L((size_t) n, 0.f), R;
        for (double st = 0.05 * SR; st < n; st += period) {
            for (int i = 0; i < (int) period && (int) st + i < n; ++i) {
                double t = i / SR;
                kick[(size_t) ((int) st + i)] = (float) (0.8 * std::sin(2 * kPi * 55 * t) * std::exp(-t / 0.15));
                L[(size_t) ((int) st + i)] = (float) (0.5 * std::sin(2 * kPi * 55 * t + thetaDeg * kPi / 180));
            }
        }
        R = L; run(*e, L, R, &kick, p);
        std::vector<float> k, b, g; e->snapshotCapture(k, b, g);
        auto r = alignAnalyze(k, b, g, e->lookaheadSamples(p.lookaheadMs), SR, 55.0, false, 0.0, 0.0);
        printf("  theta=%.0f -> status=%d inv=%d phase=%.0f delay=%.2fms coh %.2f -> %.2f overlap %.3f\n", thetaDeg, (int) r.status, r.invert, r.phaseDeg, r.delayMs, r.cohBefore, r.cohAfter, r.overlap);
        double lag = r.phaseDeg + 360.0 * 55.0 * (r.delayMs * 0.001) + (r.invert ? 180.0 : 0.0);
        double err = std::fmod(lag - thetaDeg + 540.0, 360.0) - 180.0;
        printf("  recovered total lag %.1f deg (true %.0f), sum-energy gain %+.2f dB\n", lag, thetaDeg, r.sumGainDb);
        CHECK(r.status == AlignStatus::Ok && std::fabs(err) < 12.0 && r.cohAfter > 0.7, "phase recovered within %.1f deg", err);
    }
    printf("T7b no-overlap detection\n");
    {
        auto e = std::make_unique<Engine>(); e->prepare(SR);
        Params p; p.mode = 1; p.subDepth = 1.0f; p.topDepth = 1.0f; p.monoBelowHz = 20; p.releaseMs = 10; p.holdMs = 120; p.phaseHz = 55;
        int n = (int) (SR * 4); double period = 60.0 / 145 * SR;
        std::vector<float> kick((size_t) n, 0.f), L((size_t) n, 0.f), R;
        for (double st = 0.05 * SR; st < n; st += period) for (int i = 0; i < (int) (0.1 * SR); ++i) {
            double t = i / SR; kick[(size_t) ((int) st + i)] = (float) (0.8 * std::sin(2 * kPi * 55 * t) * std::exp(-t / 0.15));
        }
        for (int i = 0; i < n; ++i) L[(size_t) i] = (float) (0.5 * std::sin(2 * kPi * 55 * i / SR));
        R = L; run(*e, L, R, &kick, p);
        std::vector<float> k, b, g; e->snapshotCapture(k, b, g);
        auto r = alignAnalyze(k, b, g, e->lookaheadSamples(p.lookaheadMs), SR, 55.0, false, 0, 0);
        CHECK(r.status == AlignStatus::NoOverlap || r.overlap < 0.05, "status=%d overlap=%.4f (100%% duck, short release)", (int) r.status, r.overlap);
    }

    printf("\n%s (%d failures)\n", fails ? "SOME TESTS FAILED" : "ALL TESTS PASSED", fails);
    return fails ? 1 : 0;
}
