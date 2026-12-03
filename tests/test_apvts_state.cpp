#include <plugin/parameters.hpp>

#include <gtest/gtest.h>

namespace {

/** APVTS requires a processor reference; a no-op headless one is enough. */
class DummyProcessor : public juce::AudioProcessor {
  public:
    void prepareToPlay(double, int) override {}
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}

    juce::AudioProcessorEditor* createEditor() override {
        return nullptr;
    }
    bool hasEditor() const override {
        return false;
    }
    const juce::String getName() const override {
        return "Dummy";
    }
    bool isBusesLayoutSupported(const BusesLayout&) const override {
        return true;
    }
    bool acceptsMidi() const override {
        return false;
    }
    bool producesMidi() const override {
        return false;
    }
    bool isMidiEffect() const override {
        return false;
    }
    double getTailLengthSeconds() const override {
        return 0.0;
    }
    int getNumPrograms() override {
        return 1;
    }
    int getCurrentProgram() override {
        return 0;
    }
    void               setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override {
        return {};
    }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override {}
    void setStateInformation(const void*, int) override {}
};

// APVTS state roundtrip: values set on the state must survive the
// copyState -> createXml -> XML serialization -> fromXml -> replaceState
// path the processor uses in getStateInformation / setStateInformation.

class ApvtsStateTest : public ::testing::Test {
  protected:
    DummyProcessor                     processor;
    juce::AudioProcessorValueTreeState apvts{processor, nullptr, "PARAMS",
                                             dkparams::createParameterLayout()};
};

TEST_F(ApvtsStateTest, LayoutHasAllParametersWithDefaults) {
    EXPECT_FLOAT_EQ(apvts.getRawParameterValue(dkparams::ids::drive)->load(),
                    dkparams::Defaults::driveDecibels);
    EXPECT_FLOAT_EQ(apvts.getRawParameterValue(dkparams::ids::sag)->load(),
                    dkparams::Defaults::sag);
    EXPECT_FLOAT_EQ(apvts.getRawParameterValue(dkparams::ids::morph)->load(),
                    dkparams::Defaults::morph);
    EXPECT_FLOAT_EQ(apvts.getRawParameterValue(dkparams::ids::sub)->load(),
                    dkparams::Defaults::sub);
    EXPECT_FLOAT_EQ(apvts.getRawParameterValue(dkparams::ids::gate)->load(),
                    dkparams::Defaults::gate);
    EXPECT_FLOAT_EQ(apvts.getRawParameterValue(dkparams::ids::tone)->load(),
                    dkparams::Defaults::tone);
    EXPECT_FLOAT_EQ(apvts.getRawParameterValue(dkparams::ids::output)->load(),
                    dkparams::Defaults::outputDecibels);
    EXPECT_FLOAT_EQ(apvts.getRawParameterValue(dkparams::ids::oversampling)->load(),
                    (float)dkparams::Defaults::oversampling);

    // Every id must exist: getRawParameterValue returns nullptr when missing.
    for (const char* id : {dkparams::ids::drive, dkparams::ids::sag, dkparams::ids::morph,
                           dkparams::ids::sub, dkparams::ids::gate, dkparams::ids::tone,
                           dkparams::ids::output, dkparams::ids::oversampling})
        EXPECT_NE(apvts.getRawParameterValue(id), nullptr) << "missing parameter: " << id;
}

TEST_F(ApvtsStateTest, StateTagNameIsParams) {
    auto state = apvts.copyState();
    auto xml   = state.createXml();
    ASSERT_NE(xml, nullptr);
    EXPECT_TRUE(xml->hasTagName("PARAMS"));
}

TEST_F(ApvtsStateTest, ValuesSurviveXmlRoundtrip) {
    apvts.getParameter(dkparams::ids::drive)->setValueNotifyingHost(0.75f);
    apvts.getParameter(dkparams::ids::sag)->setValueNotifyingHost(0.2f);
    apvts.getParameter(dkparams::ids::morph)->setValueNotifyingHost(0.6f);
    apvts.getParameter(dkparams::ids::tone)->setValueNotifyingHost(0.1f);
    apvts.getParameter(dkparams::ids::output)->setValueNotifyingHost(0.9f);
    apvts.getParameter(dkparams::ids::oversampling)->setValueNotifyingHost(0.5f); // choice 2x

    // Serialize exactly like getStateInformation does.
    auto xml = apvts.copyState().createXml();
    ASSERT_NE(xml, nullptr);
    juce::MemoryOutputStream stream;
    xml->writeToStream(stream, {});

    // Deserialize and restore like setStateInformation does.
    auto parsed = juce::parseXML(stream.toString());
    ASSERT_NE(parsed, nullptr);
    ASSERT_TRUE(parsed->hasTagName("PARAMS"));
    apvts.replaceState(juce::ValueTree::fromXml(*parsed));

    EXPECT_FLOAT_EQ(apvts.getRawParameterValue(dkparams::ids::drive)->load(),
                    0.75f * 72.0f - 36.0f);
    EXPECT_FLOAT_EQ(apvts.getRawParameterValue(dkparams::ids::sag)->load(), 0.2f);
    EXPECT_FLOAT_EQ(apvts.getRawParameterValue(dkparams::ids::morph)->load(), 0.6f);
    EXPECT_FLOAT_EQ(apvts.getRawParameterValue(dkparams::ids::tone)->load(), 0.1f);
    EXPECT_FLOAT_EQ(apvts.getRawParameterValue(dkparams::ids::output)->load(),
                    0.9f * 42.0f - 36.0f);
    EXPECT_FLOAT_EQ(apvts.getRawParameterValue(dkparams::ids::oversampling)->load(), 1.0f);
}

TEST_F(ApvtsStateTest, ReplaceStateIgnoresForeignTag) {
    // The processor validates the tag before replaceState; without the check a
    // foreign tree would wipe the parameter values.
    juce::ValueTree foreign("OTHER_STATE");
    foreign.setProperty("drive", 99.0f, nullptr);

    auto xml = foreign.createXml();
    ASSERT_NE(xml, nullptr);
    if (xml->hasTagName("PARAMS")) // mirrors the processor's guard
        apvts.replaceState(juce::ValueTree::fromXml(*xml));

    EXPECT_FLOAT_EQ(apvts.getRawParameterValue(dkparams::ids::drive)->load(),
                    dkparams::Defaults::driveDecibels);
}

} // namespace
