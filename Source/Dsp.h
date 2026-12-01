// PsyLock - DSP core (no JUCE dependency, so it can be unit-tested offline)
// (c) SHAMAN APE
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace psy {

constexpr double kPi = 3.14159265358979323846;

inline double clampd(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline double dbToLin(double db) { return std::pow(10.0, db / 20.0); }

//==============================================================================
struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void reset() { z1 = z2 = 0; }
    void copyCoeffs(const Biquad& o) { b0 = o.b0; b1 = o.b1; b2 = o.b2; a1 = o.a1; a2 = o.a2; }

    inline float process(float x) {
        const double xd = x;
        const double y = b0 * xd + z1;
        z1 = b1 * xd - a1 * y + z2;
        z2 = b2 * xd - a2 * y;
        return (float) y;
    }

    void setLowpass(double sr, double fc, double q = 0.70710678118654752) {
        fc = clampd(fc, 5.0, sr * 0.45);
        const double w0 = 2.0 * kPi * fc / sr, cs = std::cos(w0), sn = std::sin(w0);
        const double al = sn / (2.0 * q), a0 = 1.0 + al;
        b0 = ((1.0 - cs) * 0.5) / a0; b1 = (1.0 - cs) / a0; b2 = b0;
        a1 = (-2.0 * cs) / a0; a2 = (1.0 - al) / a0;
    }
    void setHighpass(double sr, double fc, double q = 0.70710678118654752) {
        fc = clampd(fc, 5.0, sr * 0.45);
        const double w0 = 2.0 * kPi * fc / sr, cs = std::cos(w0), sn = std::sin(w0);
        const double al = sn / (2.0 * q), a0 = 1.0 + al;
        b0 = ((1.0 + cs) * 0.5) / a0; b1 = -(1.0 + cs) / a0; b2 = b0;
        a1 = (-2.0 * cs) / a0; a2 = (1.0 - al) / a0;
    }
};

// Linkwitz-Riley 4th order split (LP+HP sum is flat / all-pass)
struct LR4Split {
    Biquad lp1, lp2, hp1, hp2;
    void set(double sr, double fc) {
        lp1.setLowpass(sr, fc); lp2.copyCoeffs(lp1);
        hp1.setHighpass(sr, fc); hp2.copyCoeffs(hp1);
    }
    void reset() { lp1.reset(); lp2.reset(); hp1.reset(); hp2.reset(); }
    inline void split(float x, float& lo, float& hi) {
        lo = lp2.process(lp1.process(x));
        hi = hp2.process(hp1.process(x));
    }
};

// 4th order lowpass (used for sub-band metering / capture)
struct LP4 {
    Biquad a, b;
    void set(double sr, double fc) { a.setLowpass(sr, fc); b.copyCoeffs(a); }
    void reset() { a.reset(); b.reset(); }
    inline float process(float x) { return b.process(a.process(x)); }
};

// First-order all-pass tuned so that the phase LAG at f0 equals phaseDeg (0..180)
struct PhaseRotator {
    double a = 0, x1 = 0, y1 = 0;
    bool active = false;
    void reset() { x1 = y1 = 0; }
    void set(double sr, double f0, double phaseDeg) {
        if (phaseDeg < 0.25) { active = false; return; }
        active = true;
        const double ph = clampd(phaseDeg, 0.25, 179.0) * kPi / 180.0;
        const double t0 = std::tan(kPi * clampd(f0, 10.0, sr * 0.2) / sr);
        const double t = t0 / std::tan(ph * 0.5);
        a = (t - 1.0) / (t + 1.0);
    }
    inline float process(float x) {
        const double xd = x;
        const double y = a * xd + x1 - a * y1;
        x1 = xd; y1 = y;
        return (float) y;
    }
};

struct DelayLine {
    std::vector<float> buf;
    int mask = 0, w = 0;
    void init(int maxSamples) {
        int sz = 1;
        while (sz < maxSamples + 4) sz <<= 1;
        buf.assign((size_t) sz, 0.0f);
        mask = sz - 1; w = 0;
    }
    void clear() { std::fill(buf.begin(), buf.end(), 0.0f); w = 0; }
    inline void push(float x) { w = (w + 1) & mask; buf[(size_t) w] = x; }
    inline float tap(int d) const { return buf[(size_t) ((w - d) & mask)]; }
    inline float tapFrac(float d) const {
        const int di = (int) d;
        const float f = d - (float) di;
        const float a = buf[(size_t) ((w - di) & mask)];
        const float b = buf[(size_t) ((w - di - 1) & mask)];
        return a + (b - a) * f;
    }
};

struct Smoother {
    double v = 0; bool init = false;
    double step(double target, double c) {
        if (!init) { v = target; init = true; } else v += (target - v) * c;
        return v;
    }
    void reset() { init = false; }
};

//==============================================================================
struct Params {
    int mode = 0;                 // 0 Auto, 1 Sidechain, 2 BPM grid
    float threshDb = -30.0f, scFilterHz = 220.0f;
    float gridDivPerBeat = 1.0f, gridOffsetMs = 0.0f;
    float subDepth = 0.92f, topDepth = 0.40f;   // 0..1
    float attackMs = 0.5f, holdMs = 30.0f, releaseMs = 110.0f, shape = 1.5f, lookaheadMs = 1.0f;
    float xoverHz = 140.0f, monoBelowHz = 120.0f;
    bool polarity = false;
    float phaseDeg = 0.0f, phaseHz = 55.0f, subDelayMs = 0.0f;
    float trimDb = 0.0f, mix = 1.0f, outDb = 0.0f;
    bool listen = false, bypass = false;
};

struct Transport {
    bool valid = false, playing = false;
    double bpm = 140.0, ppq = 0.0;
};

//==============================================================================
class Engine {
public:
    static constexpr int kCap = 1 << 17;     // capture length (samples)
    static constexpr int kScopeN = 256;      // scope columns
    static constexpr double kMaxLookMs = 2.0;
    static constexpr double kMaxSubDelayMs = 6.0;
    static constexpr int kChunk = 32;

    // ---- monitors (written by audio thread, read by UI) ----
    std::atomic<float> grSubDb{0.0f}, grTopDb{0.0f}, corr{0.0f};
    std::atomic<bool> scActive{false}, corrValid{false};
    std::atomic<int> scopeHead{0};
    std::array<std::atomic<float>, kScopeN> scopeKick{}, scopeDry{}, scopeOut{}, scopeGain{};
    std::array<std::atomic<float>, kCap> capK{}, capB{}, capG{};
    std::atomic<int> capHead{0};

    // ---- test hooks ----
    int dbgTriggers = 0;
    std::vector<long long>* dbgTickLog = nullptr;
    long long absSample = 0;

    double sampleRate = 48000.0;
    int D = 96;   // fixed latency in samples

    int latencySamples() const { return D; }
    int lookaheadSamples(float ms) const { return clampi((int) std::lround(ms * 0.001 * sampleRate), 0, D); }

    void prepare(double sr) {
        sampleRate = sr > 8000.0 ? sr : 48000.0;
        D = (int) std::lround(kMaxLookMs * 0.001 * sampleRate);
        const int maxD = D + 8;
        for (int c = 0; c < 2; ++c) {
            look[c].init(maxD);
            subDly[c].init((int) (kMaxSubDelayMs * 0.001 * sampleRate) + 8);
        }
        gainSub.init(maxD); gainTop.init(maxD); kickDly.init(maxD);
        for (auto& a : capK) a.store(0.0f, std::memory_order_relaxed);
        for (auto& a : capB) a.store(0.0f, std::memory_order_relaxed);
        for (auto& a : capG) a.store(1.0f, std::memory_order_relaxed);
        for (int i = 0; i < kScopeN; ++i) {
            scopeKick[(size_t) i].store(0.f); scopeDry[(size_t) i].store(0.f);
            scopeOut[(size_t) i].store(0.f); scopeGain[(size_t) i].store(1.f);
        }
        capHead.store(0); scopeHead.store(0);
        colSamples = std::max(1, (int) std::lround(0.004 * sampleRate));
        reset();
    }

    void reset() {
        for (int c = 0; c < 2; ++c) {
            look[c].clear(); subDly[c].clear();
            xo[c].reset(); ap[c].reset(); monoSp[c].reset();
        }
        gainSub.clear(); gainTop.clear(); kickDly.clear();
        scHp.reset(); scLp.reset();
        kLp.reset(); bLp.reset(); oLp.reset();
        env2 = 0.0; gateOpen = false; holdCounter = 0; lin = 0.0; scHold = 0;
        gridValid = false; lastK = 0; lastUseSc = false;
        smXo.reset(); smMono.reset(); smPhase.reset(); smPhaseHz.reset(); smSubDelay.reset();
        smSubD.reset(); smTopD.reset(); smTrim.reset(); smWet.reset(); smOut.reset();
        lastXo = lastMono = lastPhase = lastPhaseHz = -1.0; lastScF = -1.0;
        colCount = 0; colK = colD = colO = 0.f; colG = 1.f; wCap = capHead.load();
        corrAge = 1 << 30; prevInit = false;
    }

    void process(float* L, float* R, const float* scL, const float* scR, int n,
                 const Params& p, const Transport& tr)
    {
        if (n <= 0) return;
        const double sr = sampleRate;

        // ---- sidechain presence (1.5 s holdover so Auto mode doesn't flicker) ----
        float scPeak = 0.0f;
        if (scL) {
            for (int i = 0; i < n; ++i) {
                scPeak = std::max(scPeak, std::fabs(scL[i]));
                if (scR) scPeak = std::max(scPeak, std::fabs(scR[i]));
            }
        }
        if (scPeak > 0.001f) scHold = (int) (1.5 * sr);
        else if (scHold > 0) scHold = std::max(0, scHold - n);
        scActive.store(scHold > 0, std::memory_order_relaxed);

        const bool useSc = (p.mode == 1) || (p.mode == 0 && scHold > 0);
        if (useSc != lastUseSc) { lastUseSc = useSc; gateOpen = false; holdCounter = 0; gridValid = false; }

        // ---- block constants ----
        const float thrLin = (float) dbToLin(p.threshDb);
        const int holdSamp = (int) (p.holdMs * 0.001 * sr);
        const double attInc = 1.0 / std::max(1.0, (double) p.attackMs * 0.001 * sr);
        const double relDec = 1.0 / std::max(1.0, (double) p.releaseMs * 0.001 * sr);
        const double shape = clampd(p.shape, 0.2, 4.0);
        const int laSamp = lookaheadSamples(p.lookaheadMs);
        const int gainDelay = D - laSamp;
        const double bpm = clampd(tr.bpm, 20.0, 400.0);
        const double beatsPerSample = bpm / 60.0 / sr;
        const double offBeats = (double) p.gridOffsetMs * 0.001 * bpm / 60.0;
        const double div = p.gridDivPerBeat;
        const double aAtt = 1.0 - std::exp(-1.0 / (0.0002 * sr));
        const double aRel = 1.0 - std::exp(-1.0 / (0.005 * sr));
        const double smC = 1.0 - std::exp(-(double) kChunk / (sr * 0.025));
        const double wetC = 1.0 - std::exp(-(double) kChunk / (sr * 0.010));

        if (std::fabs((double) p.scFilterHz - lastScF) > 1e-3) {
            lastScF = p.scFilterHz;
            scLp.a.setLowpass(sr, p.scFilterHz); scLp.b.copyCoeffs(scLp.a);
            scHp.setHighpass(sr, 30.0);
        }
        if (!kLpInit) {
            kLp.set(sr, 120.0); bLp.set(sr, 120.0); oLp.set(sr, 120.0); kLpInit = true;
        }

        const double trimLin = dbToLin(p.trimDb), outLin = dbToLin(p.outDb);
        const double wetTarget = p.bypass ? 0.0 : (double) p.mix;
        const double actTarget = p.bypass ? 0.0 : 1.0;
        const bool monoWanted = p.monoBelowHz > 20.5f;

        float maxSubDuck = 0.f, maxTopDuck = 0.f;
        double cDot = 0.0, cEk = 0.0, cEb = 0.0;
        int wIdx = wCap;

        int pos = 0;
        while (pos < n) {
            const int len = std::min(kChunk, n - pos);

            // ---- smoothed parameter update (once per chunk) ----
            const double xoV = smXo.step(p.xoverHz, smC);
            const double monoV = smMono.step(p.monoBelowHz, smC);
            const double phV = smPhase.step(p.phaseDeg, smC);
            const double phHzV = smPhaseHz.step(p.phaseHz, smC);
            const double sdV = smSubDelay.step(p.subDelayMs, smC);
            const double subD = smSubD.step(p.subDepth, smC);
            const double topD = smTopD.step(p.topDepth, smC);
            const double trimV = smTrim.step(trimLin, smC);
            const double act1 = smOut.step(actTarget, wetC);
            const double wet1 = smWet.step(wetTarget, wetC);
            if (!prevInit) { wetPrev = wet1; actPrev = act1; prevInit = true; }
            const double wet0 = wetPrev, act0 = actPrev;
            wetPrev = wet1; actPrev = act1;

            if (std::fabs(xoV - lastXo) > 1e-4 * xoV) {
                lastXo = xoV; xo[0].set(sr, xoV); xo[1].set(sr, xoV);
            }
            if (std::fabs(monoV - lastMono) > 1e-4 * monoV) {
                lastMono = monoV; monoSp[0].set(sr, monoV); monoSp[1].set(sr, monoV);
            }
            if (std::fabs(phV - lastPhase) > 0.01 || std::fabs(phHzV - lastPhaseHz) > 0.01) {
                lastPhase = phV; lastPhaseHz = phHzV;
                ap[0].set(sr, phHzV, phV); ap[1].set(sr, phHzV, phV);
            }
            const float subDelaySamp = (float) clampd(sdV * 0.001 * sr, 0.0, kMaxSubDelayMs * 0.001 * sr);

            for (int i = 0; i < len; ++i) {
                const int s = pos + i;
                const float inL = L[s], inR = R[s];
                const float scMono = scL ? 0.5f * (scL[s] + (scR ? scR[s] : scL[s])) : 0.0f;

                // ---- detector ----
                const float scf = scLp.process(scHp.process(scMono));
                const double e = (double) scf * (double) scf;
                env2 += (e - env2) * (e > env2 ? aAtt : aRel);
                const float det = (float) std::sqrt(env2);

                if (useSc) {
                    if (!gateOpen) {
                        if (det > thrLin) { gateOpen = true; ++dbgTriggers; logTick(); }
                    } else if (det < thrLin * 0.5f) {
                        gateOpen = false;
                    }
                    if (gateOpen) holdCounter = holdSamp;
                } else {
                    bool tick = false;
                    if (tr.valid && tr.playing) {
                        const double gp = (tr.ppq + (double) s * beatsPerSample + offBeats) * div;
                        const long long k = (long long) std::floor(gp);
                        if (!gridValid) {
                            gridValid = true; lastK = k;
                            if (gp - (double) k < 1e-6) tick = true;
                        } else if (k != lastK) {
                            lastK = k; tick = true;
                        }
                    } else {
                        gridValid = false;
                    }
                    if (tick) { holdCounter = holdSamp + 1; ++dbgTriggers; logTick(); }
                    gateOpen = false;
                }

                const bool ducking = gateOpen || holdCounter > 0;
                if (!gateOpen && holdCounter > 0) --holdCounter;

                if (ducking) lin = std::min(1.0, lin + attInc);
                else         lin = std::max(0.0, lin - relDec);
                const double amt = (shape == 1.0) ? lin : std::pow(lin, shape);

                const float gS = (float) (1.0 - subD * amt);
                const float gT = (float) (1.0 - topD * amt);
                maxSubDuck = std::max(maxSubDuck, 1.0f - gS);
                maxTopDuck = std::max(maxTopDuck, 1.0f - gT);
                gainSub.push(gS); gainTop.push(gT);
                const float gSd = gainSub.tap(gainDelay);
                const float gTd = gainTop.tap(gainDelay);

                // ---- bass path (delayed by D so ducking can lead the bass) ----
                const float in2[2] = { inL, inR };
                float v[2];
                for (int c = 0; c < 2; ++c) {
                    look[c].push(in2[c]);
                    const float d = look[c].tap(D);
                    float lo, hi;
                    xo[c].split(d, lo, hi);
                    float sb = lo;
                    if (ap[c].active) sb = ap[c].process(sb);
                    if (p.polarity) sb = -sb;
                    subDly[c].push(sb);
                    sb = subDly[c].tapFrac(subDelaySamp);
                    v[c] = sb * gSd + hi * gTd;
                }

                // ---- mono below X Hz ----
                float pL = v[0], pR = v[1];
                {
                    float loL, hiL, loR, hiR;
                    monoSp[0].split(v[0], loL, hiL);
                    monoSp[1].split(v[1], loR, hiR);
                    if (monoWanted) {
                        const float m = 0.5f * (loL + loR);
                        pL = m + hiL; pR = m + hiR;
                    }
                }
                pL *= (float) trimV; pR *= (float) trimV;

                // ---- dry (latency-aligned) / wet / output ----
                const float dryL = look[0].tap(D), dryR = look[1].tap(D);
                const double t = (double) (i + 1) / (double) len;
                const float wet = (float) (wet0 + (wet1 - wet0) * t);
                const double act = act0 + (act1 - act0) * t;
                const float og = (float) (1.0 + (outLin - 1.0) * act);
                float oL = (dryL * (1.0f - wet) + pL * wet) * og;
                float oR = (dryR * (1.0f - wet) + pR * wet) * og;
                if (p.listen) { oL = oR = scf; }
                L[s] = oL; R[s] = oR;

                // ---- metering / capture ----
                const float kSub = kLp.process(scMono);
                const float bSub = bLp.process(0.5f * (inL + inR));
                const float oSub = oLp.process(0.5f * (oL + oR));
                kickDly.push(kSub);
                const float kD = kickDly.tap(D);
                cDot += (double) kD * oSub; cEk += (double) kD * kD; cEb += (double) oSub * oSub;

                capK[(size_t) wIdx].store(kSub, std::memory_order_relaxed);
                capB[(size_t) wIdx].store(bSub, std::memory_order_relaxed);
                capG[(size_t) wIdx].store(gS, std::memory_order_relaxed);
                wIdx = (wIdx + 1) & (kCap - 1);

                colK = std::max(colK, std::fabs(scMono));
                colD = std::max(colD, std::fabs(0.5f * (inL + inR)));
                colO = std::max(colO, std::fabs(0.5f * (oL + oR)));
                colG = std::min(colG, gS);
                if (++colCount >= colSamples) {
                    int h = scopeHead.load(std::memory_order_relaxed);
                    scopeKick[(size_t) h].store(colK, std::memory_order_relaxed);
                    scopeDry[(size_t) h].store(colD, std::memory_order_relaxed);
                    scopeOut[(size_t) h].store(colO, std::memory_order_relaxed);
                    scopeGain[(size_t) h].store(colG, std::memory_order_relaxed);
                    scopeHead.store((h + 1) % kScopeN, std::memory_order_release);
                    colCount = 0; colK = colD = colO = 0.f; colG = 1.f;
                }
                ++absSample;
            }
            pos += len;
        }
        wCap = wIdx;
        capHead.store(wIdx, std::memory_order_release);

        grSubDb.store((float) (20.0 * std::log10(std::max(1e-3f, 1.0f - maxSubDuck))), std::memory_order_relaxed);
        grTopDb.store((float) (20.0 * std::log10(std::max(1e-3f, 1.0f - maxTopDuck))), std::memory_order_relaxed);

        const double rmsK = std::sqrt(cEk / n), rmsB = std::sqrt(cEb / n);
        if (rmsK > 0.01 && rmsB > 0.01) {
            const float c = (float) (cDot / std::sqrt(cEk * cEb));
            corr.store(corr.load() * 0.7f + c * 0.3f, std::memory_order_relaxed);
            corrAge = 0;
        } else if (corrAge < (1 << 30)) {
            corrAge += n;
        }
        corrValid.store(corrAge < (int) (0.4 * sr), std::memory_order_relaxed);
    }

    void snapshotCapture(std::vector<float>& k, std::vector<float>& b, std::vector<float>& g) const {
        const int head = capHead.load(std::memory_order_acquire);
        k.resize(kCap); b.resize(kCap); g.resize(kCap);
        for (int i = 0; i < kCap; ++i) {
            const size_t idx = (size_t) ((head + i) & (kCap - 1));
            k[(size_t) i] = capK[idx].load(std::memory_order_relaxed);
            b[(size_t) i] = capB[idx].load(std::memory_order_relaxed);
            g[(size_t) i] = capG[idx].load(std::memory_order_relaxed);
        }
    }

private:
    void logTick() { if (dbgTickLog) dbgTickLog->push_back(absSample); }

    DelayLine look[2], subDly[2], gainSub, gainTop, kickDly;
    LR4Split xo[2], monoSp[2];
    PhaseRotator ap[2];
    Biquad scHp; LP4 scLp;
    LP4 kLp, bLp, oLp; bool kLpInit = false;

    double env2 = 0.0, lin = 0.0;
    bool gateOpen = false, gridValid = false, lastUseSc = false;
    int holdCounter = 0, scHold = 0;
    long long lastK = 0;

    Smoother smXo, smMono, smPhase, smPhaseHz, smSubDelay, smSubD, smTopD, smTrim, smWet, smOut;
    double lastXo = -1, lastMono = -1, lastPhase = -1, lastPhaseHz = -1, lastScF = -1;
    double wetPrev = 1.0, actPrev = 1.0; bool prevInit = false;

    int colCount = 0, colSamples = 192; float colK = 0, colD = 0, colO = 0, colG = 1;
    int wCap = 0;
    int corrAge = 1 << 30;
};

//==============================================================================
// Auto-Align: finds polarity / phase rotation / micro-delay of the bass SUB that
// maximises the coherent sum with the kick, weighted by the ducking that is
// actually applied (so it only "listens" where kick and bass are both audible).
enum class AlignStatus { Ok, NoSignal, NoOverlap };

struct AlignResult {
    AlignStatus status = AlignStatus::NoSignal;
    bool invert = false;
    float phaseDeg = 0.0f, delayMs = 0.0f;
    double cohBefore = 0.0, cohAfter = 0.0, overlap = 0.0, sumGainDb = 0.0;
};

inline AlignResult alignAnalyze(const std::vector<float>& k, const std::vector<float>& b,
                                const std::vector<float>& g, int laSamp, double sr, double phaseHz,
                                bool curInv, double curPhase, double curDelayMs)
{
    AlignResult res;
    res.invert = curInv; res.phaseDeg = (float) curPhase; res.delayMs = (float) curDelayMs;
    const int N = (int) std::min({ k.size(), b.size(), g.size() });
    const int dMax = (int) std::lround(0.006 * sr) + 1;
    if (N < dMax + laSamp + 4096) return res;
    const int t0 = dMax, t1 = N - laSamp;

    double eK = 0.0, eB = 0.0;
    for (int t = t0; t < t1; ++t) { eK += (double) k[(size_t) t] * k[(size_t) t]; eB += (double) b[(size_t) t] * b[(size_t) t]; }
    const double cnt = (double) (t1 - t0);
    if (eK < 1e-6 * cnt || eB < 1e-6 * cnt) { res.status = AlignStatus::NoSignal; return res; }

    std::vector<float> rb((size_t) N);
    auto rotate = [&](bool inv, double ph) {
        PhaseRotator pr; pr.set(sr, phaseHz, ph);
        for (int i = 0; i < N; ++i) {
            float v = b[(size_t) i];
            if (pr.active) v = pr.process(v);
            if (inv) v = -v;
            rb[(size_t) i] = v;
        }
    };
    struct Sc { double dot, eBw; };
    auto score = [&](int d) {
        double dot = 0.0, eBw = 0.0;
        for (int t = t0; t < t1; ++t) {
            const double ob = (double) rb[(size_t) (t - d)] * (double) g[(size_t) (t + laSamp)];
            dot += (double) k[(size_t) t] * ob; eBw += ob * ob;
        }
        return Sc { dot, eBw };
    };
    auto coh = [&](const Sc& s) { return s.dot / std::sqrt(eK * s.eBw + 1e-30); };

    // current setting
    rotate(curInv, curPhase);
    const int dCur = clampi((int) std::lround(curDelayMs * 0.001 * sr), 0, dMax);
    const Sc cur = score(dCur);
    res.cohBefore = coh(cur);
    const double eKr = eK;

    // search
    double bestDot = -1e300, bestCoh = 0.0, bestEBw = 0.0; bool bestInv = false; double bestPh = 0.0; int bestD = 0;
    for (int inv = 0; inv < 2; ++inv) {
        for (int ph = 0; ph <= 165; ph += 15) {
            rotate(inv == 1, (double) ph);
            for (int ds = 0; ds <= 24; ++ds) {
                const int d = clampi((int) std::lround(0.25e-3 * ds * sr), 0, dMax);
                const Sc s = score(d);
                if (s.dot > bestDot) { bestDot = s.dot; bestEBw = s.eBw; bestCoh = coh(s); bestInv = inv == 1; bestPh = ph; bestD = d; }
            }
        }
    }

    // overlap check with the best setting
    rotate(bestInv, bestPh);
    double ov = 0.0;
    for (int t = t0; t < t1; ++t)
        ov += std::fabs((double) k[(size_t) t]) * std::fabs((double) rb[(size_t) (t - bestD)]) * (double) g[(size_t) (t + laSamp)];
    res.overlap = ov / std::sqrt(eK * eB + 1e-30);
    if (res.overlap < 0.003) { res.status = AlignStatus::NoOverlap; return res; }

    res.status = AlignStatus::Ok;
    if (bestCoh > res.cohBefore + 0.02) {
        res.invert = bestInv; res.phaseDeg = (float) bestPh;
        res.delayMs = (float) (bestD * 1000.0 / sr);
        res.cohAfter = bestCoh;
        const double before = eKr + cur.eBw + 2.0 * cur.dot, after = eKr + bestEBw + 2.0 * bestDot;
        res.sumGainDb = 10.0 * std::log10(std::max(1e-12, after) / std::max(1e-12, before));
    } else {
        res.cohAfter = res.cohBefore;   // already aligned: leave as is
    }
    return res;
}

} // namespace psy
