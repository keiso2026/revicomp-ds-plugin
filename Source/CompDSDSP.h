#pragma once
#include <JuceHeader.h>
#include <cmath>
// Core DSP helpers for ReviComp DS, shared by processor and tests.
// Versatile compressor with switched ratios and selectable colour:
//  - Ratio switched 1/2/3/4/6/10/20/Crush with a ratio-dependent knee
//  - 10:1 is a simplified opto-style mode: slower blended attack and
//    a two-stage release with a longer tail. This is deliberately NOT
//    the history-dependent optical memory of ReviComp 2A.
//  - The Aggressive curve alters the ratio curve (higher effective
//    ratio, narrower knee, lower threshold).
//  - Dist 2 = even-order (asymmetric) colour, Dist 3 = odd-order
//    (symmetric tanh) colour. Only this stage is oversampled (in the
//    processor); the amount follows the Input drive, no amount knob.
namespace rcds
{
// Ratio indices (order of the choice parameter / GUI buttons).
enum RatioIndex { ratio1 = 0, ratio2, ratio3, ratio4, ratio6, ratio10, ratio20, ratioCrush, numRatios };
inline float ratioValue (int idx)
{
    static const float values[numRatios] = { 1.0f, 2.0f, 3.0f, 4.0f, 6.0f, 10.0f, 20.0f, 100.0f };
    return values[juce::jlimit (0, numRatios - 1, idx)];
}
inline bool isOptoRatio (int idx) { return idx == ratio10; }
// Knee width in dB: soft at low ratios, hard at high ratios / Crush.
inline float kneeDbForRatio (int idx, bool aggressiveCurve)
{
    static const float knees[numRatios] = { 18.0f, 16.0f, 14.0f, 12.0f, 10.0f, 8.0f, 6.0f, 3.0f };
    float k = knees[juce::jlimit (0, numRatios - 1, idx)];
    if (aggressiveCurve) k *= 0.6f;
    return k;
}
inline float effectiveRatio (int idx, bool aggressiveCurve)
{
    float r = ratioValue (idx);
    if (aggressiveCurve && r > 1.0f) r = juce::jmin (200.0f, r * 1.5f);
    return r;
}
// Base threshold -16 dBFS; Crush sits 6 dB lower (it over-compresses),
// the Aggressive curve a further 4 dB lower.
inline float thresholdDbForRatio (int idx, bool aggressiveCurve)
{
    float t = -16.0f;
    if (idx == ratioCrush) t -= 6.0f;
    if (aggressiveCurve) t -= 4.0f;
    return t;
}
// Soft-knee gain reduction (<= 0 dB). detectorDb already includes the
// Input gain. Ratio 1:1 returns exactly 0 (colour-only path).
inline float computeGainReductionDb (float detectorDb, int ratioIdx, bool aggressiveCurve)
{
    const float ratio = effectiveRatio (ratioIdx, aggressiveCurve);
    if (ratio <= 1.0f) return 0.0f;
    const float knee = kneeDbForRatio (ratioIdx, aggressiveCurve);
    const float over = detectorDb - thresholdDbForRatio (ratioIdx, aggressiveCurve);
    const float slope = 1.0f - 1.0f / ratio;
    if (over <= -knee * 0.5f) return 0.0f;
    if (over >=  knee * 0.5f) return -over * slope;
    const float x = over + knee * 0.5f;
    return -(x * x) / (2.0f * knee) * slope;
}
// --- Distortion (static waveshapers; processor oversamples this stage) ---
// Drive amount 0..1 follows the Input setting (see processor).
inline float distDriveForInputDb (float inputDb)
{
    return juce::jlimit (0.0f, 1.0f, (inputDb + 24.0f) / 48.0f + 0.25f);
}
// Dist 2: asymmetric curve -> predominantly even-order harmonics.
inline float shapeDist2 (float x, float amount)
{
    const float a = 0.15f + 0.85f * juce::jlimit (0.0f, 1.0f, amount);
    const float y = x + 0.6f * a * x * x;
    return y / (1.0f + 0.3f * a); // mild level compensation
}
// Dist 3: symmetric tanh -> odd-order harmonics only, stronger.
inline float shapeDist3 (float x, float amount)
{
    const float k = 1.5f + 3.5f * juce::jlimit (0.0f, 1.0f, amount);
    return std::tanh (k * x) / std::tanh (k * 0.5f) * 0.5f;
}
inline float shapeDistortion (float x, int distMode, float amount)
{
    if (distMode == 1) return shapeDist2 (x, amount);
    if (distMode == 2) return shapeDist3 (x, amount);
    return x;
}
// --- Detector-only shaping -------------------------------------------
// Audio HP: one-pole high-pass (~120 Hz) applied ONLY to the detector
// signal. Band Emphasis: a presence band (difference of two one-pole
// low-passes, ~1.5 kHz / ~6 kHz) added back onto the detector signal.
// The audio path never passes through this struct.
struct DetectorShaper
{
    float hpLp = 0.0f;      // low-pass state behind the high-pass
    float bpLpLow = 0.0f;   // ~1.5 kHz low-pass state
    float bpLpHigh = 0.0f;  // ~6 kHz low-pass state
    void reset() { hpLp = bpLpLow = bpLpHigh = 0.0f; }
    static float lpCoeff (float freqHz, double sampleRate)
    {
        return 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * freqHz / (float) sampleRate);
    }
    float process (float x, double sampleRate, bool audioHP, bool bandEmphasis)
    {
        float y = x;
        if (audioHP)
        {
            hpLp += lpCoeff (120.0f, sampleRate) * (x - hpLp);
            y = x - hpLp;
        }
        if (bandEmphasis)
        {
            bpLpLow  += lpCoeff (1500.0f, sampleRate) * (y - bpLpLow);
            bpLpHigh += lpCoeff (6000.0f, sampleRate) * (y - bpLpHigh);
            y += 1.5f * (bpLpHigh - bpLpLow);
        }
        return y;
    }
};
// --- Detector envelope -------------------------------------------------
// Normal mode: single attack/release branch.
// Opto mode (10:1): attack is blended towards a ~10 ms optical feel
// and the release is two-stage - a fast branch at the knob release
// plus a slow branch at 3x the knob release + 0.4 s, averaged - so
// the tail measurably outlasts the other ratios at the same settings.
// No history/memory state: unlike ReviComp 2A, a long GR burst does
// not change the time constants here.
struct DetectorEnvelope
{
    float envFast = 0.0f;
    float envSlow = 0.0f;
    void reset() { envFast = envSlow = 0.0f; }
    float process (float level, float attackSeconds, float releaseSeconds, bool opto, double sampleRate)
    {
        const float dt = (float) (1.0 / sampleRate);
        const float atkTau = opto ? (0.010f + 0.5f * attackSeconds) : attackSeconds;
        const float atk = std::exp (-dt / juce::jmax (1.0e-5f, atkTau));
        auto advance = [&] (float env, float relTau)
        {
            if (level > env) return atk * env + (1.0f - atk) * level;
            return env * std::exp (-dt / juce::jmax (1.0e-4f, relTau));
        };
        envFast = advance (envFast, releaseSeconds);
        if (opto)
        {
            envSlow = advance (envSlow, releaseSeconds * 3.0f + 0.4f);
            return 0.5f * envFast + 0.5f * envSlow;
        }
        envSlow = envFast;
        return envFast;
    }
};
} // namespace rcds
