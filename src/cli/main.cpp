#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include <juce_audio_formats/juce_audio_formats.h>

#include <dsp/effect_chain.hpp>
#include <plugin/parameters.hpp>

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

//==============================================================================
// Startup benchmark: measures prepare() cost, which a DAW pays on every
// instance creation.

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

    chain.setDriveDecibels(dkparams::Defaults::driveDecibels);
    chain.setSagAmount(dkparams::Defaults::sag);
    chain.setTone(dkparams::Defaults::tone);
    chain.setOutputDecibels(dkparams::Defaults::outputDecibels);

    std::cout << "Processing benchmark (60 s of audio, " << maxBlockSize
              << " samples/block):" << std::endl;
    for (int osMode = 0; osMode < 3; ++osMode)
        benchmarkProcessMode(chain, osMode, numBlocks);
}

//==============================================================================
// Signal generators (written as WAV files for offline CLI processing).

struct GenerateOptions {
    juce::String type = "sine";
    juce::String outputPath;
    double       duration  = 1.0;
    double       frequency = 220.0;
};

int generateWav(const GenerateOptions& options) {
    const int                numSamples = (int)(options.duration * sampleRate);
    juce::AudioBuffer<float> buffer(1, numSamples);

    for (int n = 0; n < numSamples; ++n) {
        const double t = double(n) / sampleRate;
        if (options.type == "sine")
            buffer.setSample(0, n,
                             (float)(0.8 * std::sin(juce::MathConstants<double>::twoPi *
                                                    options.frequency * t)));
        else if (options.type == "impulse")
            buffer.setSample(0, n, n == 0 ? 0.9f : 0.0f);
        else // silence
            buffer.setSample(0, n, 0.0f);
    }

    juce::AudioFormatManager manager;
    manager.registerBasicFormats();
    auto file = juce::File(options.outputPath);
    file.deleteRecursively();
    std::unique_ptr<juce::FileOutputStream> stream(file.createOutputStream());
    if (stream == nullptr) {
        std::cerr << "error: cannot open output file: " << options.outputPath << std::endl;
        return 1;
    }

    std::unique_ptr<juce::AudioFormatWriter> writer(
        manager.findFormatForFileExtension("wav")->createWriterFor(stream.get(), sampleRate, 1, 24,
                                                                   {}, 0));
    if (writer == nullptr) {
        std::cerr << "error: cannot create WAV writer" << std::endl;
        return 1;
    }
    stream.release(); // writer owns the stream now

    writer->writeFromAudioSampleBuffer(buffer, 0, numSamples);
    writer.reset(); // flush header
    std::cout << "wrote " << options.outputPath << " (" << options.type << ", " << options.duration
              << " s, " << numSamples << " samples)" << std::endl;
    return 0;
}

//==============================================================================
// Offline processing: read WAV, run the chain in blocks, write WAV.

struct ProcessOptions {
    juce::String inputPath;
    juce::String outputPath;
    float        driveDecibels  = dkparams::Defaults::driveDecibels;
    float        sag            = dkparams::Defaults::sag;
    float        morph          = dkparams::Defaults::morph;
    float        sub            = dkparams::Defaults::sub;
    float        gate           = dkparams::Defaults::gate;
    float        tone           = dkparams::Defaults::tone;
    float        outputDecibels = dkparams::Defaults::outputDecibels;
    int          oversampling   = dkparams::Defaults::oversampling;
};

int processWav(const ProcessOptions& options) {
    juce::AudioFormatManager manager;
    manager.registerBasicFormats();

    const juce::File                         inputFile(options.inputPath);
    std::unique_ptr<juce::AudioFormatReader> reader(manager.createReaderFor(inputFile));
    if (reader == nullptr) {
        std::cerr << "error: cannot read input file: " << options.inputPath << std::endl;
        return 1;
    }

    const juce::int64 numSamples = reader->lengthInSamples;
    const double      fileRate   = reader->sampleRate;

    // The chain is mono; downmix on the way in, duplicate on the way out is
    // not needed - the writer is created with the reader's channel count and
    // the same (mono) buffer, so a stereo input collapses to a mono file.
    juce::AudioBuffer<float> buffer(1, (int)numSamples);
    reader->read(&buffer, 0, (int)numSamples, 0, true, true);

    dk::EffectChain              chain;
    const juce::dsp::ProcessSpec spec{fileRate, (juce::uint32)maxBlockSize, 1};
    chain.prepare(spec);

    chain.setDriveDecibels(options.driveDecibels);
    chain.setSagAmount(options.sag);
    chain.setMorph(options.morph);
    chain.setSubMix(options.sub);
    chain.setGateThreshold(options.gate);
    chain.setTone(options.tone);
    chain.setOutputDecibels(options.outputDecibels);
    chain.setOversamplingIndex(options.oversampling);

    // Oversampling adds filter latency; shift the result back so the output
    // is time-aligned with the input (phase response is not compensated).
    const int latencySamples = (int)std::lround(chain.getLatencySamples());

    for (juce::int64 offset = 0; offset < numSamples; offset += maxBlockSize) {
        const int thisBlock = (int)std::min<juce::int64>(maxBlockSize, numSamples - offset);
        juce::AudioBuffer<float> block(1, thisBlock);
        block.copyFrom(0, 0, buffer, 0, (int)offset, thisBlock);
        chain.process(block);
        buffer.copyFrom(0, (int)offset, block, 0, 0, thisBlock);
    }

    if (latencySamples > 0) {
        for (juce::int64 n = latencySamples; n < numSamples; ++n)
            buffer.setSample(0, (int)(n - latencySamples), buffer.getSample(0, (int)n));
        for (juce::int64 n = std::max<juce::int64>(0, numSamples - latencySamples); n < numSamples;
             ++n)
            buffer.setSample(0, (int)n, 0.0f);
    }

    auto file = juce::File(options.outputPath);
    file.deleteRecursively();
    std::unique_ptr<juce::FileOutputStream> stream(file.createOutputStream());
    if (stream == nullptr) {
        std::cerr << "error: cannot open output file: " << options.outputPath << std::endl;
        return 1;
    }

    std::unique_ptr<juce::AudioFormatWriter> writer(
        manager.findFormatForFileExtension("wav")->createWriterFor(stream.get(), fileRate, 1, 24,
                                                                   {}, 0));
    if (writer == nullptr) {
        std::cerr << "error: cannot create WAV writer" << std::endl;
        return 1;
    }
    stream.release(); // writer owns the stream now

    writer->writeFromAudioSampleBuffer(buffer, 0, (int)numSamples);
    writer.reset(); // flush header

    std::cout << "processed " << numSamples << " samples @ " << fileRate << " Hz | oversampling "
              << (options.oversampling == 0   ? "off"
                  : options.oversampling == 1 ? "2x"
                                              : "4x")
              << " | latency compensated " << latencySamples << " samples" << std::endl;
    return 0;
}

//==============================================================================
// Argument parsing.

int printUsage() {
    std::cout << "dk_cli - DK-Method effect verification tool\n";
    std::cout << "Usage:\n";
    std::cout << "  dk_cli --input <wav> --output <wav> [--drive dB] [--sag 0..1]\n";
    std::cout << "          [--morph 0..1] [--sub 0..1] [--gate 0..1] [--tone 0..1]\n";
    std::cout << "          [--output-db dB] [--oversampling off|2x|4x]\n";
    std::cout << "  dk_cli --generate sine|impulse|silence --output <wav> [--duration s]\n";
    std::cout << "          [--frequency Hz]\n";
    std::cout << "  dk_cli --startup-benchmark\n";
    std::cout << "  dk_cli --process-benchmark\n";
    return 2;
}

} // namespace

int main(int argc, char* argv[]) {
    juce::StringArray args;
    for (int i = 1; i < argc; ++i)
        args.add(argv[i]);

    if (args.contains("--startup-benchmark")) {
        std::cout << "Startup benchmark (" << sampleRate << " Hz, " << maxBlockSize
                  << " samples/block):" << std::endl;
        benchmarkDkWrapper(dk::Character::warm);
        benchmarkDkWrapper(dk::Character::gritty);
        benchmarkEffectChain();
        return 0;
    }

    if (args.contains("--process-benchmark")) {
        benchmarkProcess();
        return 0;
    }

    const auto valueFor = [&](const juce::String& flag) -> juce::String {
        const int index = args.indexOf(flag);
        return index >= 0 && index + 1 < args.size() ? args[index + 1] : juce::String();
    };

    if (args.contains("--generate")) {
        GenerateOptions options;
        options.type       = valueFor("--generate");
        options.outputPath = valueFor("--output");
        if (options.type.isEmpty() || options.outputPath.isEmpty())
            return printUsage();
        if (options.type != "sine" && options.type != "impulse" && options.type != "silence") {
            std::cerr << "error: unknown generator '" << options.type << "'" << std::endl;
            return 1;
        }
        if (const auto duration = valueFor("--duration"); duration.isNotEmpty())
            options.duration = duration.getDoubleValue();
        if (const auto frequency = valueFor("--frequency"); frequency.isNotEmpty())
            options.frequency = frequency.getDoubleValue();
        return generateWav(options);
    }

    if (args.contains("--input") || args.contains("--output")) {
        ProcessOptions options;
        options.inputPath  = valueFor("--input");
        options.outputPath = valueFor("--output");
        if (options.inputPath.isEmpty() || options.outputPath.isEmpty())
            return printUsage();

        if (const auto v = valueFor("--drive"); v.isNotEmpty())
            options.driveDecibels = v.getFloatValue();
        if (const auto v = valueFor("--sag"); v.isNotEmpty())
            options.sag = v.getFloatValue();
        if (const auto v = valueFor("--morph"); v.isNotEmpty())
            options.morph = v.getFloatValue();
        if (const auto v = valueFor("--sub"); v.isNotEmpty())
            options.sub = v.getFloatValue();
        if (const auto v = valueFor("--gate"); v.isNotEmpty())
            options.gate = v.getFloatValue();
        if (const auto v = valueFor("--tone"); v.isNotEmpty())
            options.tone = v.getFloatValue();
        if (const auto v = valueFor("--output-db"); v.isNotEmpty())
            options.outputDecibels = v.getFloatValue();
        if (const auto v = valueFor("--oversampling"); v.isNotEmpty()) {
            if (v == "off")
                options.oversampling = 0;
            else if (v == "2x")
                options.oversampling = 1;
            else if (v == "4x")
                options.oversampling = 2;
            else {
                std::cerr << "error: --oversampling must be off, 2x or 4x" << std::endl;
                return 1;
            }
        }
        return processWav(options);
    }

    return printUsage();
}
