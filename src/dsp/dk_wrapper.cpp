#include "dsp/dk_wrapper.hpp"

namespace dk {

void DkWrapper::setCharacter(Character newCharacter) {
    if (newCharacter == character)
        return;

    character = newCharacter;
    model.reset();
    prepared = false;
}

double DkWrapper::getSupplyVoltage() const {
    return character == Character::warm ? 300.0 : 9.0;
}

double DkWrapper::getOutputScale() const {
    // Both circuits swing far above line level at their output node.
    return 1.0 / 125.0;
}

void DkWrapper::prepare(const juce::dsp::ProcessSpec& spec) {
    buildNetlist();
    model->prepare(spec);

    steadyStateBuffer.setSize(numModelInputs, (int)spec.maximumBlockSize);
    forceSteadyState();

    prepared = true;
}

void DkWrapper::reset() {
    // dkm::Model::reset() clears the state matrices themselves (breaking the
    // solver), so restore the precomputed steady state instead. Init-time only.
    if (model != nullptr)
        forceSteadyState();
}

void DkWrapper::process(const juce::dsp::ProcessContextReplacing<double>& context) {
    jassert(prepared);
    model->process(context);
}

void DkWrapper::buildNetlist() {
    model = std::make_unique<dkm::Model>();

    if (character == Character::warm) {
        // 12AX7 common-cathode gain stage (soft, symmetric clipping).
        model->addComponent(dkm::ComponentFactory::makeResistor(68000.0, "R1", 2, 3));
        model->addComponent(dkm::ComponentFactory::makeResistor(1000000.0, "R2", 3, 0));
        model->addComponent(dkm::ComponentFactory::makeResistor(2700.0, "R3", 4, 0));
        model->addComponent(dkm::ComponentFactory::makeResistor(100000.0, "R4", 5, 6));
        model->addComponent(dkm::ComponentFactory::makeResistor(1000000.0, "R5", 7, 0));

        model->addComponent(dkm::ComponentFactory::makeCapacitor(0.00000002, "C1", 1, 2));
        model->addComponent(dkm::ComponentFactory::makeCapacitor(0.00002, "C2", 4, 0));
        model->addComponent(dkm::ComponentFactory::makeCapacitor(0.00000002, "C3", 5, 7));
        model->addComponent(dkm::ComponentFactory::makeCapacitor(0.000000000002, "C4", 3, 5));

        model->addComponent(dkm::ComponentFactory::makeTriode("T1", 3, 5, 4));

        model->addComponent(dkm::ComponentFactory::makeInput("In", 1, 0));
        model->addComponent(dkm::ComponentFactory::makeInput("Vps", 6, 0));
        model->addComponent(dkm::ComponentFactory::makeOutput("Out", 7, 0));
    } else {
        // Single NPN common-emitter stage (harder, asymmetric clipping).
        model->addComponent(dkm::ComponentFactory::makeResistor(1000000.0, "R1", 1, 0));
        model->addComponent(dkm::ComponentFactory::makeResistor(1000000.0, "R2", 2, 3));
        model->addComponent(dkm::ComponentFactory::makeResistor(10000.0, "R3", 3, 4));
        model->addComponent(dkm::ComponentFactory::makeResistor(100000.0, "R4", 2, 0));
        model->addComponent(dkm::ComponentFactory::makeResistor(390.0, "R5", 5, 0));
        model->addComponent(dkm::ComponentFactory::makeResistor(100000.0, "R6", 6, 7));

        model->addComponent(dkm::ComponentFactory::makeCapacitor(0.0000001, "C1", 1, 2));
        model->addComponent(dkm::ComponentFactory::makeCapacitor(0.0000001, "C2", 4, 6));

        model->addComponent(dkm::ComponentFactory::makeTransistor("Q1", 2, 4, 5));

        model->addComponent(dkm::ComponentFactory::makeInput("In", 1, 0));
        model->addComponent(dkm::ComponentFactory::makeInput("Vps", 3, 0));
        model->addComponent(dkm::ComponentFactory::makeOutput("Out", 7, 0));
    }
}

void DkWrapper::forceSteadyState() {
    // Cold start sits far from the operating point, so the solver needs far
    // more iterations than the real-time ceiling. Init-time only.
    model->setMaxIterations(2000);

    dsp::AudioBlock<double>              block(steadyStateBuffer);
    dsp::ProcessContextReplacing<double> context(block);

    block.getSubsetChannelBlock(1, 1).fill(getSupplyVoltage());

    // 100 blocks settle the slowest output time constant (~20 ms).
    for (int i = 0; i < 100; ++i) {
        steadyStateBuffer.clear(0, 0, steadyStateBuffer.getNumSamples());
        model->process(context);
    }

    model->setMaxIterations(dkm::Model::defaultMaxIter);
}

} // namespace dk
