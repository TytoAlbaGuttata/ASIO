#include "asio/audio/spectrum_analyzer.hpp"

#include "audio_validation.hpp"
#include "asio/core/config_loader.hpp"
#include "pocketfft_hdronly.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <stdexcept>

namespace asio {

namespace {

constexpr int kLogBins = 128;

std::vector<float> make_hann_window(int size) {
    std::vector<float> window(static_cast<std::size_t>(size), 1.0f);
    if (size <= 1) {
        return window;
    }
    const double denom = static_cast<double>(size - 1);
    for (int i = 0; i < size; ++i) {
        const double phase = (2.0 * std::numbers::pi * static_cast<double>(i)) / denom;
        window[static_cast<std::size_t>(i)] = static_cast<float>(0.5 * (1.0 - std::cos(phase)));
    }
    return window;
}

float compute_band_energy(float sum_sq, float peak, int count, float gain) {
    if (count <= 0) {
        return 0.0f;
    }
    const float rms = std::sqrt(sum_sq / static_cast<float>(count));
    const float raw = (0.65f * peak + 0.35f * rms) * gain;
    // Compression douce pour garder des pics lisibles sans saturer en continu
    const float shaped = std::pow(std::max(0.0f, raw), 0.72f);
    return std::clamp(shaped, 0.0f, 1.0f);
}

std::vector<float> extract_log_spectrum(const std::vector<float>& linear_bins,
                                        float bin_hz,
                                        float max_freq_hz) {
    std::vector<float> log_bins(kLogBins, 0.0f);
    if (linear_bins.empty() || bin_hz <= 0.0f) {
        return log_bins;
    }

    const float min_hz = 25.0f;
    const float top_hz = std::max(min_hz * 2.0f, std::min(16000.0f, max_freq_hz));
    const float log_ratio = top_hz / min_hz;
    const auto max_idx = static_cast<int>(linear_bins.size()) - 1;

    for (int b = 0; b < kLogBins; ++b) {
        const float t0 = static_cast<float>(b) / static_cast<float>(kLogBins);
        const float t1 = static_cast<float>(b + 1) / static_cast<float>(kLogBins);
        const float f0 = min_hz * std::pow(log_ratio, t0);
        const float f1 = min_hz * std::pow(log_ratio, t1);

        const int k0 = std::clamp(static_cast<int>(std::floor(f0 / bin_hz)) - 1, 0, max_idx);
        const int k1 = std::clamp(static_cast<int>(std::ceil(f1 / bin_hz)) - 1, k0, max_idx);

        float peak = 0.0f;
        for (int k = k0; k <= k1; ++k) {
            peak = std::max(peak, linear_bins[static_cast<std::size_t>(k)]);
        }

        const float tilt = 1.0f + 2.4f * t0;
        const float boosted = std::pow(std::clamp(peak * tilt * 3.0f, 0.0f, 1.5f), 0.75f);
        log_bins[static_cast<std::size_t>(b)] = std::clamp(boosted, 0.0f, 1.0f);
    }

    return log_bins;
}

} // namespace

std::vector<SpectrumFrame> SpectrumAnalyzer::analyze(const AudioData& audio,
                                                     const RenderConfig& config) {
    ConfigLoader::validate(config);
    audio_detail::validate_sample_rate(audio.sample_rate);
    if (config.mid_max_hz > static_cast<float>(audio.sample_rate) * 0.5f) {
        throw std::invalid_argument("Frequency bands exceed the audio Nyquist frequency");
    }
    if (audio.samples.empty()) {
        return {};
    }
    if (std::any_of(audio.samples.begin(), audio.samples.end(), [](float sample) {
            return !std::isfinite(sample) || sample < -1.0f || sample > 1.0f;
        })) {
        throw std::invalid_argument("Audio samples must be finite and normalized to [-1, 1]");
    }
    const auto max_signed_samples =
        static_cast<std::uintmax_t>(std::numeric_limits<long long>::max()) -
        static_cast<std::uintmax_t>(audio.sample_rate) -
        static_cast<std::uintmax_t>(config.fft_size);
    if (static_cast<std::uintmax_t>(audio.samples.size()) > max_signed_samples) {
        throw std::length_error("Audio sample count exceeds the supported range");
    }

    const int nfft = config.fft_size;
    const int num_bins = nfft / 2;
    const float norm_scale = 4.0f / static_cast<float>(nfft);
    const float bin_hz = static_cast<float>(audio.sample_rate) / static_cast<float>(nfft);

    // Attaque très rapide pour éviter tout retard sur les percussions, relâchement contrôlé
    const float release = config.smoothing;
    const float attack = release * 0.12f;

    const pocketfft::shape_t shape{static_cast<std::size_t>(nfft)};
    const pocketfft::stride_t stride_in{static_cast<std::ptrdiff_t>(sizeof(float))};
    const pocketfft::stride_t stride_out{
        static_cast<std::ptrdiff_t>(sizeof(std::complex<float>))};

    const std::vector<float> window = make_hann_window(nfft);
    std::vector<float> windowed_input(static_cast<std::size_t>(nfft), 0.0f);
    std::vector<std::complex<float>> fft_out(static_cast<std::size_t>(num_bins + 1));
    std::vector<float> linear_bins(static_cast<std::size_t>(num_bins), 0.0f);

    const double duration_sec =
        static_cast<double>(audio.samples.size()) / static_cast<double>(audio.sample_rate);
    const double frame_count = std::ceil(duration_sec * static_cast<double>(config.fps));
    const auto max_frame_count = std::vector<SpectrumFrame>().max_size();
    if (!std::isfinite(frame_count) ||
        static_cast<long double>(frame_count) > static_cast<long double>(max_frame_count)) {
        throw std::length_error("Audio duration produces too many video frames");
    }
    const std::size_t total_frames =
        std::max<std::size_t>(1, static_cast<std::size_t>(frame_count));

    std::vector<SpectrumFrame> frames;
    frames.reserve(static_cast<std::size_t>(total_frames));

    float prev_low = 0.0f;
    float prev_mid = 0.0f;
    float prev_high = 0.0f;
    float bass_baseline = 0.0f;
    float prev_punch = 0.0f;
    std::vector<float> prev_bins(kLogBins, 0.0f);

    const auto total_samples = static_cast<long long>(audio.samples.size());
    const long long half_window = static_cast<long long>(nfft / 2);

    for (std::size_t f = 0; f < total_frames; ++f) {
        // Milieu temporel de la frame affichée pour une synchronisation exacte
        const double timestamp =
            (static_cast<double>(f) + 0.5) / static_cast<double>(config.fps);
        const double center_value = timestamp * static_cast<double>(audio.sample_rate);
        if (!std::isfinite(center_value) ||
            center_value >= static_cast<double>(std::numeric_limits<long long>::max()) -
                                static_cast<double>(half_window)) {
            throw std::length_error("Audio frame position exceeds the supported sample range");
        }
        const auto center = static_cast<long long>(center_value);
        const long long start = center - half_window;

        for (int i = 0; i < nfft; ++i) {
            const long long idx = start + i;
            const float sample =
                (idx >= 0 && idx < total_samples) ? audio.samples[static_cast<std::size_t>(idx)] : 0.0f;
            windowed_input[static_cast<std::size_t>(i)] = sample * window[static_cast<std::size_t>(i)];
        }

        pocketfft::r2c(shape,
                       stride_in,
                       stride_out,
                       0,
                       true,
                       windowed_input.data(),
                       fft_out.data(),
                       1.0f);

        float low_sq = 0.0f, low_peak = 0.0f;
        int low_count = 0;

        float mid_sq = 0.0f, mid_peak = 0.0f;
        int mid_count = 0;

        float high_sq = 0.0f, high_peak = 0.0f;
        int high_count = 0;

        for (int k = 1; k <= num_bins; ++k) {
            const float mag = std::abs(fft_out[static_cast<std::size_t>(k)]) * norm_scale;
            linear_bins[static_cast<std::size_t>(k - 1)] = mag;

            const float freq = static_cast<float>(k) * bin_hz;
            if (freq < 20.0f || freq > 20000.0f) {
                continue;
            }

            if (freq <= config.low_max_hz) {
                low_sq += mag * mag;
                low_peak = std::max(low_peak, mag);
                ++low_count;
            } else if (freq <= config.mid_max_hz) {
                mid_sq += mag * mag;
                mid_peak = std::max(mid_peak, mag);
                ++mid_count;
            } else {
                high_sq += mag * mag;
                high_peak = std::max(high_peak, mag);
                ++high_count;
            }
        }

        const float raw_low = compute_band_energy(low_sq, low_peak, low_count, 1.35f);
        const float raw_mid = compute_band_energy(mid_sq, mid_peak, mid_count, 1.85f);
        const float raw_high = compute_band_energy(high_sq, high_peak, high_count, 2.60f);

        auto smooth_asymmetric = [&](float prev, float current) {
            const float coeff = (current > prev) ? attack : release;
            return coeff * prev + (1.0f - coeff) * current;
        };

        if (f == 0) {
            prev_low = raw_low;
            prev_mid = raw_mid;
            prev_high = raw_high;
            bass_baseline = raw_low;
        } else {
            prev_low = smooth_asymmetric(prev_low, raw_low);
            prev_mid = smooth_asymmetric(prev_mid, raw_mid);
            prev_high = smooth_asymmetric(prev_high, raw_high);
            bass_baseline = 0.90f * bass_baseline + 0.10f * raw_low;
        }

        // Détection d'impact sur les basses ("boum")
        const float excess = std::max(0.0f, raw_low - bass_baseline * 1.05f);
        const float raw_punch = std::clamp(excess * 3.2f, 0.0f, 1.0f);
        prev_punch = (f == 0) ? raw_punch : smooth_asymmetric(prev_punch, raw_punch);

        std::vector<float> log_bins =
            extract_log_spectrum(linear_bins, bin_hz, static_cast<float>(audio.sample_rate) * 0.5f);
        for (int b = 0; b < kLogBins; ++b) {
            const auto idx = static_cast<std::size_t>(b);
            prev_bins[idx] = (f == 0) ? log_bins[idx] : smooth_asymmetric(prev_bins[idx], log_bins[idx]);
        }

        SpectrumFrame frame;
        frame.timestamp = timestamp;
        frame.low = prev_low;
        frame.mid = prev_mid;
        frame.high = prev_high;
        frame.bins = prev_bins;
        frame.punch = prev_punch;
        frames.push_back(std::move(frame));
    }

    return frames;
}

} // namespace asio