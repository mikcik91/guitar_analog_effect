#pragma once

#include <algorithm>
#include <cmath>

namespace dk {

/** Peak envelope follower driving the dynamic power sag.

    Tracks the input level with fast attack and slow release (fixed time
    constants) and converts it to a supply-voltage multiplier in [0, 1]:
    loud passages sag the supply down, quiet playing keeps it at full
    voltage, which keeps the circuit punchy and open.

    Pure C++ (no JUCE dependency) so it can be unit tested headlessly.
*/
class EnvelopeSag {
  public:
    /** Maximum relative supply drop at full envelope, before the Sag
        amount parameter scales it down. */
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

    /** Sag amount in [0, 1]: 0 keeps the supply constant, 1 sags it down
        to (1 - maxDrop) at full envelope. */
    void setAmount(float newAmount) {
        amount = std::clamp(newAmount, 0.0f, 1.0f);
    }

    /** Processes one input sample, returns the supply multiplier for it. */
    float processSample(float input) {
        const float magnitude = std::abs(input);

        // One-pole smoother: coefficient is the memory weight, so
        // exp(-1 / (tau * fs)) really yields the requested time constant.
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
