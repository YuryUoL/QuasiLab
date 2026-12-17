#include "quasilab/execution/AlgorithmRunner.h"
#include <format>

namespace QuasiLab::Execution {

void AlgorithmRunner::setAlgorithm(std::unique_ptr<ISteppableAlgorithm> algorithm) {
    m_algorithm = std::move(algorithm);
    m_history.clear();

    if (m_algorithm) {
        emitEvent(AlgorithmEvent{
            .type = EventType::Started,
            .stepIndex = 0,
            .description = std::format("Algorithm '{}' loaded and ready.", m_algorithm->name()),
            .numClasses = m_algorithm->numClasses(),
            .isStable = false
        });
    }
}

std::string AlgorithmRunner::algorithmName() const {
    return m_algorithm ? m_algorithm->name() : "None";
}

void AlgorithmRunner::setEventCallback(EventCallback callback) {
    m_callback = std::move(callback);
}

void AlgorithmRunner::emitEvent(const AlgorithmEvent& event) {
    m_history.push_back(event);
    if (m_callback) {
        m_callback(event);
    }
}

void AlgorithmRunner::step() {
    if (!m_algorithm) return;

    if (m_algorithm->isFinished()) {
        emitEvent(AlgorithmEvent{
            .type = EventType::Converged,
            .stepIndex = m_algorithm->currentStep(),
            .description = "Partition is already stable. No further refinement possible.",
            .numClasses = m_algorithm->numClasses(),
            .isStable = true
        });
        return;
    }

    bool refined = m_algorithm->step();
    std::size_t step = m_algorithm->currentStep();
    std::size_t classes = m_algorithm->numClasses();
    bool finished = m_algorithm->isFinished();

    if (refined) {
        emitEvent(AlgorithmEvent{
            .type = EventType::Stepped,
            .stepIndex = step,
            .description = std::format("Step {}: Partition refined into {} distinct classes.", step, classes),
            .numClasses = classes,
            .isStable = false
        });
    } else {
        emitEvent(AlgorithmEvent{
            .type = EventType::Converged,
            .stepIndex = step,
            .description = std::format("Step {}: Fixed point reached. Partition converged with {} classes.", step, classes),
            .numClasses = classes,
            .isStable = finished
        });
    }
}

void AlgorithmRunner::run() {
    if (!m_algorithm) return;
    while (!m_algorithm->isFinished()) {
        step();
    }
}

void AlgorithmRunner::reset() {
    if (!m_algorithm) return;
    m_algorithm->reset();
    emitEvent(AlgorithmEvent{
        .type = EventType::Reset,
        .stepIndex = 0,
        .description = "Algorithm state reset.",
        .numClasses = m_algorithm->numClasses(),
        .isStable = false
    });
}

} // namespace QuasiLab::Execution