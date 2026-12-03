#include <dsp/envelope_sag.hpp>

#include <gtest/gtest.h>

namespace
{
dk::EnvelopeSag makeSag (double sampleRate, float amount)
{
    dk::EnvelopeSag sag;
    sag.prepare (sampleRate);
    sag.setAmount (amount);
    return sag;
}
} // namespace

TEST (EnvelopeSag, FullAmountSagsAtMostMaxDrop)
{
    auto sag = makeSag (48000.0, 1.0f);

    float minMultiplier = 1.0f;
    // 50 ms of full-scale input: envelope reaches (nearly) 1.0.
    for (int n = 0; n < 2400; ++n)
        minMultiplier = std::min (minMultiplier, sag.processSample (1.0f));

    EXPECT_GT (minMultiplier, 1.0f - dk::EnvelopeSag::maxDrop - 0.05f);
    EXPECT_LT (minMultiplier, 1.0f - dk::EnvelopeSag::maxDrop * 0.5f);
}

TEST (EnvelopeSag, RecoversToFullSupplyAfterSilence)
{
    auto sag = makeSag (48000.0, 1.0f);

    for (int n = 0; n < 2400; ++n)
        sag.processSample (1.0f);

    // 1200 ms of silence: release (250 ms) pulls the supply back up.
    float maxMultiplier = 0.0f;
    for (int n = 0; n < 57600; ++n)
        maxMultiplier = std::max (maxMultiplier, sag.processSample (0.0f));

    EXPECT_GT (maxMultiplier, 0.98f);
    EXPECT_LE (maxMultiplier, 1.0f);
}

TEST (EnvelopeSag, ZeroAmountKeepsSupplyConstant)
{
    auto sag = makeSag (48000.0, 0.0f);

    for (int n = 0; n < 4800; ++n)
        EXPECT_FLOAT_EQ (sag.processSample (1.0f), 1.0f);
}

TEST (EnvelopeSag, AttackIsFasterThanRelease)
{
    auto sag = makeSag (48000.0, 1.0f);

    // Time to sag to halfway between 1.0 and the full-drop floor.
    int attackSamples = 0;
    const float sagTarget = 1.0f - 0.5f * dk::EnvelopeSag::maxDrop;
    while (attackSamples < 480000 && sag.processSample (1.0f) > sagTarget)
        ++attackSamples;
    EXPECT_LT (attackSamples, 24000); // well under 500 ms

    auto slow = makeSag (48000.0, 1.0f);
    for (int n = 0; n < 2400; ++n)
        slow.processSample (1.0f);

    int releaseSamples = 0;
    while (releaseSamples < 480000 && slow.processSample (0.0f) < 1.0f - 0.025f)
        ++releaseSamples;
    EXPECT_GT (releaseSamples, attackSamples); // release must take longer
}
