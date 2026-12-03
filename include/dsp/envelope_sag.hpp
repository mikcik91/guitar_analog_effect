#pragma once

#include <algorithm>
#include <cmath>

namespace dk {

/** Peak envelope follower driving the dynamic power sag: fast attack, slow
    release, returns a supply-voltage multiplier in [0, 1]. */
class EnvelopeSag {
  public:
    /** Maximum relative supply drop at full envelope. */
    static constexpr float maxDrop = 0.5f;

    void prepare(double sampleRate) {
        const double attackSeconds  = 0.005;
        const double releaseSeconds = 0.25;
        attackCoeff                 = (float)std::exp(-1.0 / (attackSeconds * sampleRate));
        releaseCoeff                = (float)std::exp(-1.0 / (releaseSeconds * sampleRate));
    }

    void reset() {
        envelope = 0.0f;
    }

    /** Sag amount in [0, 1]: 0 keeps the supply constant. */
    void setAmount(float newAmount) {
        amount = std::clamp(newAmount, 0.0f, 1.0f);
    }

    float processSample(float input) {
        const float magnitude = std::abs(input);

        const float coeff = magnitude > envelope ? attackCoeff : releaseCoeff;
        envelope          = coeff * envelope + (1.0f - coeff) * magnitude;

        return 1.0f - (amount * maxDrop) * envelope;
    }

  private:
    float envelope     = 0.0f;
    float attackCoeff  = 0.0f;
    float releaseCoeff = 0.0f;
    float amount       = 0.0f;
};

} // namespace dk
