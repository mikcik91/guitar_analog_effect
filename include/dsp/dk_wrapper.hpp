#pragma once

#include <juce_dkmethod/juce_dkmethod.h>
#include <juce_dsp/juce_dsp.h>

namespace dk {

/** Two circuit characters available for the Morph control. */
enum class Character {
    warm,  /**< 12AX7 common-cathode triode stage, 300 V supply. */
    gritty /**< Single NPN common-emitter stage, 9 V supply. */
};

/** Owns one fixed-topology DK-Method circuit.

    The netlist is built once in prepare() and never rebuilt afterwards,
    so the audio thread only ever runs the per-sample solver - no Armadillo
    matrix assembly, no allocations from this class.

    Block layout expected by process() (numModelInputs channels):
      - channel 0: instrument input, overwritten with the circuit output
      - channel 1: supply voltage (Vps), read only - drive it sample by
        sample to implement dynamic power sag.
*/
class DkWrapper {
  public:
    DkWrapper() = default;

    static constexpr int numModelInputs = 2;

    /** Selects the circuit. Must be called before prepare(). */
    void      setCharacter(Character newCharacter);
    Character getCharacter() const {
        return character;
    }

    /** Supply voltage (Vps) of the active circuit, in volts. */
    double getSupplyVoltage() const;

    /** Scale applied to the raw circuit output before further shaping. */
    double getOutputScale() const;

    /** Builds the netlist and computes the steady state. */
    void prepare(const juce::dsp::ProcessSpec& spec);
    void reset();

    void process(const juce::dsp::ProcessContextReplacing<double>& context);

  private:
    void buildNetlist();
    void forceSteadyState();

    Character                   character{Character::warm};
    std::unique_ptr<dkm::Model> model;
    juce::AudioBuffer<double>   steadyStateBuffer;
    bool                        prepared = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DkWrapper)
};

} // namespace dk
