#pragma once

#include "quasilab/execution/AlgorithmRunner.h"
#include "quasilab/wl/TwoWeisfeilerLeman.h"

namespace QuasiLab::Algorithms::WL {

class TwoWLAlgorithmAdapter : public Execution::ISteppableAlgorithm {
public:
    explicit TwoWLAlgorithmAdapter(const Graph::Graph& graph)
        : m_2wl(graph) {}

    TwoWLAlgorithmAdapter(const Graph::Graph& graph,
                          std::vector<Graph::ColorId> initialPairColors)
        : m_2wl(graph, std::move(initialPairColors)) {}

    std::string name() const override { return "2-WL (Coherent Configuration)"; }
    bool step() override { return m_2wl.step(); }
    void reset() override { m_2wl.reset(); }
    bool isFinished() const override { return m_2wl.isStable(); }
    std::size_t currentStep() const override { return m_2wl.currentRound(); }
    std::size_t numClasses() const override { return m_2wl.numPairClasses(); }

    [[nodiscard]] const TwoWeisfeilerLeman& solver() const noexcept { return m_2wl; }

private:
    TwoWeisfeilerLeman m_2wl;
};

} // namespace QuasiLab::Algorithms::WL