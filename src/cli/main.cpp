#include <chrono>
#include <functional>
#include <iomanip>
#include <iostream>
#include <string>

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

    std::cout << "dk_cli - DK-Method effect verification tool (skeleton)\n";
    std::cout << "Usage:\n";
    std::cout << "  dk_cli --startup-benchmark\n";
    std::cout << "  dk_cli --input <wav> --output <wav>  (implemented in a later stage)\n";
    return 0;
}
