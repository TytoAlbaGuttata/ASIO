#include "asio/audio/spectrum_analyzer.hpp"
#include "asio/core/types.hpp"
#include "asio/render/post_processor.hpp"
#include "asio/render/renderer.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numbers>
#include <numeric>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

struct BenchStats {
    std::string name;
    int width = 0;
    int height = 0;
    std::size_t iterations = 0;
    double mean_ms = 0.0;
    double median_ms = 0.0;
    double p95_ms = 0.0;
    double fps = 0.0;
    double mpix_per_sec = 0.0;
};

asio::AudioData make_composite_audio(float duration_sec, int sample_rate = 44100) {
    asio::AudioData audio;
    audio.sample_rate = sample_rate;
    const auto total = static_cast<std::size_t>(duration_sec * static_cast<float>(sample_rate));
    audio.samples.resize(total);

    constexpr double kTwoPi = 2.0 * std::numbers::pi;
    for (std::size_t i = 0; i < total; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(sample_rate);
        const double beat = 0.5 + 0.5 * std::sin(kTwoPi * 2.0 * t);
        const double low = 0.45 * beat * std::sin(kTwoPi * 75.0 * t);
        const double mid = 0.30 * std::sin(kTwoPi * 1100.0 * t);
        const double high = 0.20 * std::sin(kTwoPi * 7200.0 * t);
        audio.samples[i] = static_cast<float>(low + mid + high);
    }
    return audio;
}

BenchStats compute_stats(std::string name,
                         int width,
                         int height,
                         std::vector<double>& samples_ms) {
    std::sort(samples_ms.begin(), samples_ms.end());
    const std::size_t n = samples_ms.size();
    const double sum = std::accumulate(samples_ms.begin(), samples_ms.end(), 0.0);
    const double mean = sum / static_cast<double>(n);
    const double median = (n % 2 == 0)
                              ? 0.5 * (samples_ms[n / 2 - 1] + samples_ms[n / 2])
                              : samples_ms[n / 2];
    const auto p95_idx = std::min(n - 1, static_cast<std::size_t>(static_cast<double>(n) * 0.95));
    const double p95 = samples_ms[p95_idx];

    const double fps = (mean > 0.0) ? (1000.0 / mean) : 0.0;
    const double mpix = (static_cast<double>(width) * static_cast<double>(height)) / 1e6;
    const double mpix_per_sec = mpix * fps;

    return BenchStats{std::move(name), width, height, n, mean, median, p95, fps, mpix_per_sec};
}

template <typename Fn>
BenchStats run_benchmark(std::string name,
                         int width,
                         int height,
                         std::size_t warmup,
                         std::size_t iterations,
                         Fn&& fn) {
    for (std::size_t i = 0; i < warmup; ++i) {
        fn(i);
    }

    std::vector<double> durations_ms;
    durations_ms.reserve(iterations);

    for (std::size_t i = 0; i < iterations; ++i) {
        const auto t0 = Clock::now();
        fn(i);
        const auto t1 = Clock::now();
        durations_ms.push_back(std::chrono::duration<double, std::milli>(t1 - t0).count());
    }

    return compute_stats(std::move(name), width, height, durations_ms);
}

void print_table(const std::vector<BenchStats>& results) {
    std::cout << std::left << std::setw(30) << "Benchmark"
              << std::right << std::setw(12) << "Resolution"
              << std::setw(11) << "Mean (ms)"
              << std::setw(11) << "Med (ms)"
              << std::setw(11) << "P95 (ms)"
              << std::setw(11) << "FPS"
              << std::setw(12) << "MPix/s" << '\n';
    std::cout << std::string(98, '-') << '\n';

    std::cout << std::fixed << std::setprecision(2);
    for (const auto& r : results) {
        const std::string res =
            (r.width > 0) ? (std::to_string(r.width) + "x" + std::to_string(r.height)) : "-";
        std::cout << std::left << std::setw(30) << r.name
                  << std::right << std::setw(12) << res
                  << std::setw(11) << r.mean_ms
                  << std::setw(11) << r.median_ms
                  << std::setw(11) << r.p95_ms
                  << std::setw(11) << r.fps
                  << std::setw(12) << r.mpix_per_sec << '\n';
    }
}

void write_json(const std::string& path, const std::vector<BenchStats>& results) {
    std::ofstream out(path);
    if (!out) {
        throw std::runtime_error("Failed to open benchmark output file: " + path);
    }

    out << std::fixed << std::setprecision(4) << "{\n  \"benchmarks\": [\n";
    for (std::size_t i = 0; i < results.size(); ++i) {
        const auto& r = results[i];
        out << "    {\n"
            << "      \"name\": \"" << r.name << "\",\n"
            << "      \"width\": " << r.width << ",\n"
            << "      \"height\": " << r.height << ",\n"
            << "      \"iterations\": " << r.iterations << ",\n"
            << "      \"mean_ms\": " << r.mean_ms << ",\n"
            << "      \"median_ms\": " << r.median_ms << ",\n"
            << "      \"p95_ms\": " << r.p95_ms << ",\n"
            << "      \"fps\": " << r.fps << ",\n"
            << "      \"mpix_per_sec\": " << r.mpix_per_sec << "\n"
            << "    }" << (i + 1 < results.size() ? "," : "") << "\n";
    }
    out << "  ]\n}\n";
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        std::size_t iterations = 40;
        std::optional<std::string> json_out;

        for (int i = 1; i < argc; ++i) {
            const std::string_view arg = argv[i];
            if ((arg == "-n" || arg == "--iterations") && i + 1 < argc) {
                iterations = static_cast<std::size_t>(std::stoul(argv[++i]));
                if (iterations == 0) {
                    throw std::invalid_argument("Iterations must be positive");
                }
            } else if (arg == "--json" && i + 1 < argc) {
                json_out = argv[++i];
            } else {
                std::cerr << "Usage: asio_bench [-n <iterations>] [--json <output.json>]\n";
                return 1;
            }
        }

        const auto audio = make_composite_audio(10.0f, 44100);
        asio::RenderConfig base_cfg;
        const auto frames = asio::SpectrumAnalyzer::analyze(audio, base_cfg);

        std::uint64_t sink = 0;
        std::vector<BenchStats> results;
        asio::PostProcessor post_processor;

        // 1. Analyse FFT (600 frames = 10s @ 60 fps)
        results.push_back(run_benchmark("fft_analyze_600f", 0, 0, 2, 15, [&](std::size_t) {
            const auto out = asio::SpectrumAnalyzer::analyze(audio, base_cfg);
            sink += out.size();
        }));

        // 2. Rendu géométrique et glow par résolution
        const std::vector<std::pair<int, int>> resolutions = {
            {1280, 720},
            {1920, 1080},
            {3840, 2160},
        };

        const auto circle_renderer = asio::create_renderer(asio::ShapeType::Circle);
        const auto line_renderer = asio::create_renderer(asio::ShapeType::Line);

        for (const auto& [w, h] : resolutions) {
            asio::RenderConfig cfg = base_cfg;
            cfg.width = w;
            cfg.height = h;
            asio::ImageBuffer buffer(w, h, cfg.background_color);

            const std::size_t iter_scaled = (w >= 3840) ? std::max<std::size_t>(10, iterations / 3)
                                                        : iterations;

            results.push_back(
                run_benchmark("circle_render", w, h, 3, iter_scaled, [&](std::size_t i) {
                    const auto& frame = frames[i % frames.size()];
                    circle_renderer->render(frame, cfg, buffer);
                    sink += buffer.data()[0];
                }));

            results.push_back(
                run_benchmark("line_render", w, h, 3, iter_scaled, [&](std::size_t i) {
                    const auto& frame = frames[i % frames.size()];
                    line_renderer->render(frame, cfg, buffer);
                    sink += buffer.data()[0];
                }));

            results.push_back(
                run_benchmark("post_glow_r12", w, h, 3, iter_scaled, [&](std::size_t i) {
                    const auto& frame = frames[i % frames.size()];
                    circle_renderer->render(frame, cfg, buffer);
                    const auto t0 = Clock::now();
                    post_processor.process(buffer, cfg);
                    const auto t1 = Clock::now();
                    (void)t0;
                    (void)t1;
                    sink += buffer.data()[0];
                }));
        }

        // 3. Pipeline image complet en 1080p (render + glow)
        {
            asio::RenderConfig cfg = base_cfg;
            asio::ImageBuffer buffer(cfg.width, cfg.height, cfg.background_color);

            results.push_back(run_benchmark(
                "frame_full_circle", cfg.width, cfg.height, 3, iterations, [&](std::size_t i) {
                    const auto& frame = frames[i % frames.size()];
                    circle_renderer->render(frame, cfg, buffer);
                    post_processor.process(buffer, cfg);
                    sink += buffer.data()[0];
                }));

            results.push_back(run_benchmark(
                "frame_full_line", cfg.width, cfg.height, 3, iterations, [&](std::size_t i) {
                    const auto& frame = frames[i % frames.size()];
                    line_renderer->render(frame, cfg, buffer);
                    post_processor.process(buffer, cfg);
                    sink += buffer.data()[0];
                }));
        }

        print_table(results);
        if (json_out) {
            write_json(*json_out, results);
            std::cout << "\nSaved JSON baseline to " << *json_out << '\n';
        }
        if (sink == 0) {
            std::cout << "";
        }
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Benchmark error: " << e.what() << '\n';
        return 1;
    }
}