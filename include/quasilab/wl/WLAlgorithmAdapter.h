#pragma once

#include "quasilab/execution/AlgorithmRunner.h"
#include "quasilab/wl/WeisfeilerLeman.h"

namespace QuasiLab::Algorithms::WL {

class WLAlgorithmAdapter : public Execution::ISteppableAlgorithm {
public:
    explicit WLAlgorithmAdapter(Graph::Graph& graph)
        : m_refinement(graph) {}

    std::string name() const override { return "1-WL Color Refinement"; }
    bool step() override { return m_refinement.step(); }
    void reset() override { m_refinement.reset(); }
    bool isFinished() const override { return m_refinement.isStable(); }
    std::size_t currentStep() const override { return m_refinement.currentRound(); }
    std::size_t numClasses() const override { return m_refinement.numColorClasses(); }

private:
    ColorRefinement m_refinement;
};

} // namespace QuasiLab::Algorithms::WL