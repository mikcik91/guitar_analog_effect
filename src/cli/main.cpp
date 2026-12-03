#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include <dsp/dk_wrapper.hpp>
#include <dsp/effect_chain.hpp>

namespace {

constexpr double sampleRate   = 48000.0;
constexpr int    maxBlockSize = 64;
constexpr int    runs         = 5;

using Clock = std::chrono::steady_clock;

double measureMs(const std::function<void()>& action) {
    const auto start = Clock::now();
    action();
    const auto end = Clock::now();
    return std::chrono::duration<double, std::milli>(end - start).count();
}

void benchmarkDkWrapper(dk::Character character) {
    const juce::dsp::ProcessSpec spec{sampleRate, (juce::uint32)maxBlockSize, 2};

    double totalMs = 0.0;
    for (int i = 0; i < runs; ++i) {
        dk::DkWrapper wrapper;
        wrapper.setCharacter(character);
        totalMs += measureMs([&] { wrapper.prepare(spec); });
    }
    std::cout << std::fixed << std::setprecision(1) << "  DkWrapper::prepare ("
              << (character == dk::Character::warm ? "warm" : "gritty") << "): " << totalMs / runs
              << " ms avg (" << runs << " runs)" << std::endl;
}

void benchmarkEffectChain() {
    const juce::dsp::ProcessSpec spec{sampleRate, (juce::uint32)maxBlockSize, 1};

    double totalMs = 0.0;
    for (int i = 0; i < runs; ++i) {
        dk::EffectChain chain;
        totalMs += measureMs([&] { chain.prepare(spec); });
    }
    std::cout << std::fixed << std::setprecision(1) << "  EffectChain::prepare: " << totalMs / runs
              << " ms avg (" << runs << " runs)" << std::endl;
}

//==============================================================================
// Processing benchmark: real-time factor and per-block latency percentiles.

// Sine at 220 Hz with a slow amplitude envelope, so the sag stage sees
// realistic playing dynamics instead of a constant level.
void fillTestSignal(juce::AudioBuffer<float>& buffer, int sampleOffset) {
    const int numSamples = buffer.getNumSamples();
    for (int n = 0; n < numSamples; ++n) {
        const double t   = double(sampleOffset + n) / sampleRate;
        const double amp = 0.5 + 0.4 * std::sin(2.0 * juce::MathConstants<double>::twoPi * 2.0 * t);
        buffer.setSample(0, n,
                         (float)(amp * std::sin(juce::MathConstants<double>::twoPi * 220.0 * t)));
    }
}

void benchmarkProcessMode(dk::EffectChain& chain, int osMode, int numBlocks) {
    chain.setOversamplingIndex(osMode);
    chain.reset();

    juce::AudioBuffer<float> buffer(1, maxBlockSize);

    std::vector<double> blockUs((size_t)numBlocks);
    int                 sampleOffset = 0;

    // Warm-up: first blocks pay page-fault and cache costs that a running
    // DAW session would not see.
    for (int block = 0; block < 200; ++block) {
        fillTestSignal(buffer, sampleOffset);
        sampleOffset += maxBlockSize;
        chain.process(buffer);
    }

    for (int block = 0; block < numBlocks; ++block) {
        fillTestSignal(buffer, sampleOffset);
        sampleOffset += maxBlockSize;

        const auto start = Clock::now();
        chain.process(buffer);
        const auto end = Clock::now();

        blockUs[(size_t)block] = std::chrono::duration<double, std::micro>(end - start).count();
    }

    std::vector<double> sorted(blockUs);
    std::sort(sorted.begin(), sorted.end());
    auto percentile = [&](double p) {
        const auto idx =
            (size_t)std::clamp((long long)(p * sorted.size()), 0LL, (long long)sorted.size() - 1);
        return sorted[idx];
    };

    double sumUs = 0.0;
    for (double us : blockUs)
        sumUs += us;
    const double avgUs = sumUs / (double)numBlocks;

    const double audioSeconds = (double)numBlocks * maxBlockSize / sampleRate;
    const double totalSeconds = sumUs / 1e6;
    const double rtf          = audioSeconds / totalSeconds;
    const double budgetUs     = (double)maxBlockSize / sampleRate * 1e6;

    const char* modeName = osMode == 0 ? "off" : (osMode == 1 ? "2x" : "4x");
    std::cout << std::fixed << std::setprecision(1) << "  OS " << modeName << ": RTF "
              << std::setprecision(2) << rtf << " (" << std::setprecision(0) << rtf * 100.0
              << "% headroom)"
              << " | block avg " << std::setprecision(1) << avgUs << " us"
              << " | p50 " << percentile(0.50) << " us"
              << " | p99 " << percentile(0.99) << " us"
              << " | p99.9 " << percentile(0.999) << " us"
              << " | max " << sorted.back() << " us"
              << " | budget " << std::setprecision(0) << budgetUs << " us" << std::endl;
}

void benchmarkProcess() {
    constexpr int numBlocks = 45000; // 60 seconds at 48 kHz / 64 samples

    const juce::dsp::ProcessSpec spec{sampleRate, (juce::uint32)maxBlockSize, 1};
    dk::EffectChain              chain;
    chain.prepare(spec);

    chain.setDriveDecibels(12.0f);
    chain.setSagAmount(0.7f);
    chain.setTone(0.5f);
    chain.setOutputDecibels(-6.0f);

    std::cout << "Processing benchmark (60 s of audio, " << maxBlockSize
              << " samples/block):" << std::endl;
    for (int osMode = 0; osMode < 3; ++osMode)
        benchmarkProcessMode(chain, osMode, numBlocks);
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc == 2 && std::string(argv[1]) == "--startup-benchmark") {
        std::cout << "Startup benchmark (" << sampleRate << " Hz, " << maxBlockSize
                  << " samples/block):" << std::endl;
        benchmarkDkWrapper(dk::Character::warm);
        benchmarkDkWrapper(dk::Character::gritty);
        benchmarkEffectChain();
        return 0;
    }

    if (argc == 2 && std::string(argv[1]) == "--process-benchmark") {
        benchmarkProcess();
        return 0;
    }

    std::cout << "dk_cli - DK-Method effect verification tool (skeleton)\n";
    std::cout << "Usage:\n";
    std::cout << "  dk_cli --startup-benchmark\n";
    std::cout << "  dk_cli --process-benchmark\n";
    std::cout << "  dk_cli --input <wav> --output <wav>  (implemented in a later stage)\n";
    return 0;
}
