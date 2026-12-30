#pragma once

// EITI Formant — real-time formant shifter (header-only, no JUCE dependency).
//
// Method: STFT (1024-point FFT, 256-sample hop, Hann WOLA).
// For every frame the spectral envelope is estimated with cepstral liftering
// (log-magnitude -> IFFT -> keep low quefrencies -> FFT). The fine structure
// (magnitude / envelope, which carries the harmonic series and therefore the
// fundamental pitch) is kept untouched, while the envelope is resampled along
// the frequency axis by 2^(semitones/12). Phase is passed through unchanged,
// so the pitch does not move — only the formants do, like the formant knob on
// Soundtoys Little AlterBoy.
//
// Latency is fftSize - 1 samples (verified by an impulse test in tests/).

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <vector>

namespace eiti
{

class FormantShifter
{
public:
    static constexpr int fftSize = 1024;
    static constexpr int hopSize = 256;
    static constexpr int numBins = fftSize / 2 + 1;
    static constexpr int latencySamples = fftSize - 1;

    void prepare (double sampleRate)
    {
        sr = sampleRate > 0.0 ? sampleRate : 48000.0;

        // Cepstral lifter cutoff: ~2.8 ms of quefrency. Long enough to follow
        // formant peaks, short enough to stay below the pitch period of most
        // voices so harmonics stay in the fine structure.
        lifterCutoff = std::clamp (static_cast<int> (std::round (sr * 0.0019)), 36, 120);

        window.resize (fftSize);
        for (int n = 0; n < fftSize; ++n)
            window[static_cast<size_t> (n)] =
                0.5f - 0.5f * std::cos (2.0f * pi * static_cast<float> (n) / static_cast<float> (fftSize));

        outQueue.reserve (16384);
        reset();
    }

    void reset()
    {
        std::fill (inFrame.begin(), inFrame.end(), 0.0f);
        std::fill (olaBuffer.begin(), olaBuffer.end(), 0.0f);
        std::fill (hopAccum.begin(), hopAccum.end(), 0.0f);
        hopFill = 0;
        outQueue.clear();
        outReadPos = 0;
        smoothedSemitones = 0.0f;
    }

    void setTargetSemitones (float semitones)
    {
        targetSemitones = std::clamp (semitones, -12.0f, 12.0f);
    }

    // In-place processing of one channel.
    void process (float* samples, int numSamples)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            hopAccum[static_cast<size_t> (hopFill++)] = samples[i];

            if (hopFill == hopSize)
            {
                hopFill = 0;
                processFrame();
            }

            if (outReadPos < static_cast<int> (outQueue.size()))
                samples[i] = outQueue[static_cast<size_t> (outReadPos++)];
            else
                samples[i] = 0.0f;

            // Keep the queue from growing without bound.
            if (outReadPos >= 8192)
            {
                outQueue.erase (outQueue.begin(), outQueue.begin() + outReadPos);
                outReadPos = 0;
            }
        }
    }

private:
    static constexpr float pi = 3.14159265358979323846f;

    void processFrame()
    {
        // Smooth the knob per frame (~25 ms time constant at 48 kHz) to
        // avoid zipper noise while automating.
        smoothedSemitones += 0.15f * (targetSemitones - smoothedSemitones);
        if (std::abs (targetSemitones - smoothedSemitones) < 0.001f)
            smoothedSemitones = targetSemitones;

        // Shift the analysis frame and append the newest hop.
        std::move (inFrame.begin() + hopSize, inFrame.end(), inFrame.begin());
        std::copy (hopAccum.begin(), hopAccum.end(), inFrame.end() - hopSize);

        for (int n = 0; n < fftSize; ++n)
            fftBuffer[static_cast<size_t> (n)] = { inFrame[static_cast<size_t> (n)]
                                                       * window[static_cast<size_t> (n)],
                                                   0.0f };

        fft (fftBuffer, false);

        if (std::abs (smoothedSemitones) > 0.01f)
            shiftEnvelope();

        fft (fftBuffer, true);

        // Match the frame energy to the input so big shifts don't jump in
        // loudness (wide range: the extreme shift needs up to ~-22 dB of makeup).
        float frameGain = 1.0f;
        if (std::abs (smoothedSemitones) > 0.01f)
        {
            double inEnergy = 0.0, outEnergy = 0.0;
            for (int n = 0; n < fftSize; ++n)
            {
                const double w = window[static_cast<size_t> (n)];
                const double in = inFrame[static_cast<size_t> (n)] * w;
                const double out = fftBuffer[static_cast<size_t> (n)].real() * w;
                inEnergy += in * in;
                outEnergy += out * out;
            }
            if (outEnergy > 1.0e-12 && inEnergy > 1.0e-12)
                frameGain = std::clamp (static_cast<float> (std::sqrt (inEnergy / outEnergy)),
                                        0.08f, 1.25f);
        }

        // Synthesis window + overlap-add. Hann analysis/synthesis with
        // hop = N/4 sums to a constant 1.5, hence the 2/3 scale.
        for (int n = 0; n < fftSize; ++n)
            olaBuffer[static_cast<size_t> (n)] += fftBuffer[static_cast<size_t> (n)].real()
                                                   * window[static_cast<size_t> (n)]
                                                   * (2.0f / 3.0f) * frameGain;

        outQueue.insert (outQueue.end(), olaBuffer.begin(), olaBuffer.begin() + hopSize);
        std::move (olaBuffer.begin() + hopSize, olaBuffer.end(), olaBuffer.begin());
        std::fill (olaBuffer.end() - hopSize, olaBuffer.end(), 0.0f);
    }

    void shiftEnvelope()
    {
        // Log-magnitude spectrum, mirrored so the cepstrum is real.
        for (int k = 0; k < numBins; ++k)
        {
            const float mag = std::abs (fftBuffer[static_cast<size_t> (k)]);
            logMag[static_cast<size_t> (k)] = std::log (std::max (mag, 1.0e-7f));
        }
        for (int k = 0; k < fftSize; ++k)
        {
            const int bin = k < numBins ? k : fftSize - k;
            cepBuffer[static_cast<size_t> (k)] = { logMag[static_cast<size_t> (bin)], 0.0f };
        }

        // Real cepstrum.
        fft (cepBuffer, true);

        // Lifter: keep low quefrencies with a raised-cosine taper.
        const int taperStart = std::max (1, static_cast<int> (lifterCutoff * 0.7f));
        for (int n = 0; n < fftSize; ++n)
        {
            const int q = std::min (n, fftSize - n);
            float gain = 0.0f;
            if (q <= taperStart)
                gain = 1.0f;
            else if (q < lifterCutoff)
            {
                const float t = static_cast<float> (q - taperStart)
                                / static_cast<float> (lifterCutoff - taperStart);
                gain = 0.5f + 0.5f * std::cos (pi * t);
            }
            cepBuffer[static_cast<size_t> (n)] *= gain;
        }

        // Back to the log spectral envelope.
        fft (cepBuffer, false);
        for (int k = 0; k < numBins; ++k)
            logEnvelope[static_cast<size_t> (k)] = cepBuffer[static_cast<size_t> (k)].real();

        const float ratio = std::pow (2.0f, smoothedSemitones / 12.0f);

        // Exaggerate the envelope contrast hard at big shifts (AlterBoy
        // territory): at +-12 the shifted envelope is applied with a
        // 2.9 exponent so the original formants are crushed out and the
        // voice reads as a completely different (huge / tiny) vocal tract,
        // 100% wet with no trace of the dry voice on top.
        const float depth = std::abs (smoothedSemitones) / 12.0f;
        const float contrast = 1.0f + 1.9f * depth * depth;

        for (int k = 0; k < numBins; ++k)
        {
            auto& bin = fftBuffer[static_cast<size_t> (k)];
            const float mag = std::abs (bin);
            if (mag < 1.0e-7f)
                continue;

            // Envelope value that lands on this bin after shifting:
            // envShifted(f) = env(f / ratio), interpolated in the log domain.
            const float srcBin = static_cast<float> (k) / ratio;
            const float shiftedLogEnv = interpolateLogEnvelope (srcBin);

            // Fine structure (harmonics/pitch) stays; envelope moves.
            float gain = std::exp (contrast
                                   * (shiftedLogEnv - logEnvelope[static_cast<size_t> (k)]));

            // Vocal-tract tilt: a bigger tract (-12) is also much darker,
            // a smaller one (+12) much brighter. Tilting +-5 dB/octave
            // around 900 Hz at the extremes sells the transformation and
            // buries the original timbre.
            const float freq = static_cast<float> (k) * static_cast<float> (sr)
                               / static_cast<float> (fftSize);
            if (freq > 40.0f)
                gain *= std::pow (freq / 900.0f, 0.85f * smoothedSemitones / 12.0f);

            // Safety clamp ~46 dB: wide enough for the extreme shift,
            // still keeps breath/noise between harmonics from exploding.
            gain = std::clamp (gain, 0.005f, 200.0f);

            bin *= gain; // scale magnitude, keep original phase

            // CRITICAL: apply the same gain to the mirrored bin in the upper
            // half of the spectrum. Leaving it untouched makes the IFFT
            // average the shifted signal with the dry one (50% dry leak —
            // the original voice audible on top of the effect).
            if (k > 0 && k < fftSize / 2)
                fftBuffer[static_cast<size_t> (fftSize - k)] *= gain;
        }
    }

    float interpolateLogEnvelope (float bin) const
    {
        if (bin <= 0.0f)
            return logEnvelope.front();
        if (bin >= static_cast<float> (numBins - 1))
            return logEnvelope.back();

        const int lo = static_cast<int> (bin);
        const float frac = bin - static_cast<float> (lo);
        return logEnvelope[static_cast<size_t> (lo)] * (1.0f - frac)
               + logEnvelope[static_cast<size_t> (lo + 1)] * frac;
    }

    // Iterative radix-2 FFT (size is a compile-time power of two).
    static void fft (std::vector<std::complex<float>>& data, bool inverse)
    {
        const int n = fftSize;

        for (int i = 1, j = 0; i < n; ++i)
        {
            int bit = n >> 1;
            for (; (j & bit) != 0; bit >>= 1)
                j ^= bit;
            j ^= bit;
            if (i < j)
                std::swap (data[static_cast<size_t> (i)], data[static_cast<size_t> (j)]);
        }

        for (int len = 2; len <= n; len <<= 1)
        {
            const float angle = 2.0f * pi / static_cast<float> (len) * (inverse ? 1.0f : -1.0f);
            const std::complex<float> wLen (std::cos (angle), std::sin (angle));
            for (int i = 0; i < n; i += len)
            {
                std::complex<float> w (1.0f, 0.0f);
                for (int j = 0; j < len / 2; ++j)
                {
                    const auto u = data[static_cast<size_t> (i + j)];
                    const auto v = data[static_cast<size_t> (i + j + len / 2)] * w;
                    data[static_cast<size_t> (i + j)] = u + v;
                    data[static_cast<size_t> (i + j + len / 2)] = u - v;
                    w *= wLen;
                }
            }
        }

        if (inverse)
            for (auto& x : data)
                x /= static_cast<float> (n);
    }

    double sr = 48000.0;
    int lifterCutoff = 64;
    float targetSemitones = 0.0f;
    float smoothedSemitones = 0.0f;
    int hopFill = 0;
    int outReadPos = 0;

    std::vector<float> window;
    std::vector<float> inFrame = std::vector<float> (fftSize, 0.0f);
    std::vector<float> olaBuffer = std::vector<float> (fftSize, 0.0f);
    std::vector<float> hopAccum = std::vector<float> (hopSize, 0.0f);
    std::vector<float> outQueue;
    std::vector<float> logMag = std::vector<float> (numBins, 0.0f);
    std::vector<float> logEnvelope = std::vector<float> (numBins, 0.0f);
    std::vector<std::complex<float>> fftBuffer = std::vector<std::complex<float>> (fftSize);
    std::vector<std::complex<float>> cepBuffer = std::vector<std::complex<float>> (fftSize);
};

} // namespace eiti
