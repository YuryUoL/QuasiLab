#pragma once

#include "quasilab/execution/AlgorithmEvent.h"
#include <memory>
#include <functional>
#include <vector>
#include <string>

namespace QuasiLab::Execution {

class ISteppableAlgorithm {
public:
    virtual ~ISteppableAlgorithm() = default;

    virtual std::string name() const = 0;
    virtual bool step() = 0;
    virtual void reset() = 0;
    virtual bool isFinished() const = 0;
    virtual std::size_t currentStep() const = 0;
    virtual std::size_t numClasses() const = 0;
};

using EventCallback = std::function<void(const AlgorithmEvent&)>;

class AlgorithmRunner {
public:
    AlgorithmRunner() = default;

    void setAlgorithm(std::unique_ptr<ISteppableAlgorithm> algorithm);
    [[nodiscard]] bool hasAlgorithm() const noexcept { return m_algorithm != nullptr; }
    [[nodiscard]] std::string algorithmName() const;

    [[nodiscard]] ISteppableAlgorithm* currentAlgorithm() noexcept { return m_algorithm.get(); }
    [[nodiscard]] const ISteppableAlgorithm* currentAlgorithm() const noexcept { return m_algorithm.get(); }

    void step();
    void run();
    void reset();

    void setEventCallback(EventCallback callback);
    [[nodiscard]] const std::vector<AlgorithmEvent>& history() const noexcept { return m_history; }

private:
    void emitEvent(const AlgorithmEvent& event);

    std::unique_ptr<ISteppableAlgorithm> m_algorithm;
    EventCallback m_callback;
    std::vector<AlgorithmEvent> m_history;
};

} // namespace QuasiLab::Execution