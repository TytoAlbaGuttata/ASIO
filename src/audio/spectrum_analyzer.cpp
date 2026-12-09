#include "asio/audio/spectrum_analyzer.hpp"

#include "pocketfft_hdronly.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <stdexcept>

namespace asio {

namespace {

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

float compute_band_energy(float sum_sq, float peak, int count) {
    if (count <= 0) {
        return 0.0f;
    }
    const float rms = std::sqrt(sum_sq / static_cast<float>(count));
    const float energy = 0.7f * peak + 0.3f * rms;
    return std::clamp(energy, 0.0f, 1.0f);
}

} // namespace

std::vector<SpectrumFrame> SpectrumAnalyzer::analyze(const AudioData& audio,
                                                     const RenderConfig& config) {
    if (audio.sample_rate <= 0) {
        throw std::invalid_argument("Audio sample rate must be positive");
    }
    if (config.fps <= 0) {
        throw std::invalid_argument("Video FPS must be positive");
    }
    if (config.fft_size <= 0 || config.fft_size % 2 != 0) {
        throw std::invalid_argument("FFT size must be a positive even integer");
    }
    if (audio.samples.empty()) {
        return {};
    }

    const int nfft = config.fft_size;
    const int num_bins = nfft / 2;
    const float norm_scale = 4.0f / static_cast<float>(nfft);
    const float bin_hz = static_cast<float>(audio.sample_rate) / static_cast<float>(nfft);
    const float smoothing = std::clamp(config.smoothing, 0.0f, 0.99f);

    const pocketfft::shape_t shape{static_cast<std::size_t>(nfft)};
    const pocketfft::stride_t stride_in{static_cast<std::ptrdiff_t>(sizeof(float))};
    const pocketfft::stride_t stride_out{
        static_cast<std::ptrdiff_t>(sizeof(std::complex<float>))};

    const std::vector<float> window = make_hann_window(nfft);
    std::vector<float> windowed_input(static_cast<std::size_t>(nfft), 0.0f);
    std::vector<std::complex<float>> fft_out(static_cast<std::size_t>(num_bins + 1));

    const double duration_sec =
        static_cast<double>(audio.samples.size()) / static_cast<double>(audio.sample_rate);
    const int total_frames =
        std::max(1, static_cast<int>(std::ceil(duration_sec * static_cast<double>(config.fps))));

    std::vector<SpectrumFrame> frames;
    frames.reserve(static_cast<std::size_t>(total_frames));

    float prev_low = 0.0f;
    float prev_mid = 0.0f;
    float prev_high = 0.0f;

    const auto total_samples = static_cast<long long>(audio.samples.size());
    const long long half_window = static_cast<long long>(nfft / 2);

    for (int f = 0; f < total_frames; ++f) {
        const double timestamp = static_cast<double>(f) / static_cast<double>(config.fps);
        const auto center =
            static_cast<long long>(timestamp * static_cast<double>(audio.sample_rate));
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

        SpectrumFrame frame;
        frame.timestamp = timestamp;
        frame.bins.reserve(static_cast<std::size_t>(num_bins));

        for (int k = 1; k <= num_bins; ++k) {
            const float mag = std::abs(fft_out[static_cast<std::size_t>(k)]) * norm_scale;
            frame.bins.push_back(std::clamp(mag, 0.0f, 1.0f));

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

        const float raw_low = compute_band_energy(low_sq, low_peak, low_count);
        const float raw_mid = compute_band_energy(mid_sq, mid_peak, mid_count);
        const float raw_high = compute_band_energy(high_sq, high_peak, high_count);

        if (f == 0) {
            prev_low = raw_low;
            prev_mid = raw_mid;
            prev_high = raw_high;
        } else {
            prev_low = smoothing * prev_low + (1.0f - smoothing) * raw_low;
            prev_mid = smoothing * prev_mid + (1.0f - smoothing) * raw_mid;
            prev_high = smoothing * prev_high + (1.0f - smoothing) * raw_high;
        }

        frame.low = prev_low;
        frame.mid = prev_mid;
        frame.high = prev_high;
        frames.push_back(std::move(frame));
    }

    return frames;
}

} // namespace asio