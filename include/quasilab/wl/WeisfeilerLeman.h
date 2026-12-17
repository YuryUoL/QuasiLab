#pragma once

#include "quasilab/graph/Graph.h"

#include <vector>
#include <cstdint>
#include <map>

namespace QuasiLab::Algorithms::WL {

struct RefinementStats {
    std::size_t roundNumber{0};
    std::size_t initialColorClasses{0};
    std::size_t finalColorClasses{0};
    bool isStable{false};
};

/**
 * @brief 1-Dimensional Weisfeiler-Leman (Color Refinement) engine.
 *
 * Designed for step-by-step interactive inspection in QuasiLab:
 *  - Maintains internal round counter and stability state.
 *  - Can be stepped once per call (ideal for Debugger "Step" button).
 *  - Deterministic canonical color numbering (sorted signature mapping).
 */
class ColorRefinement {
public:
    explicit ColorRefinement(Graph::Graph& graph);

    // Advances the algorithm by exactly one refinement iteration.
    // Returns true if new color classes were created (partition refined).
    // Returns false if the partition was already stable (equilibrium reached).
    bool step();

    // Runs iterations until the partition stabilizes.
    // Returns total number of rounds executed.
    std::size_t runToEquilibrium();

    // Reset algorithm state and restore graph colors to class 0
    void reset();

    [[nodiscard]] std::size_t currentRound() const noexcept { return m_round; }
    [[nodiscard]] bool isStable() const noexcept { return m_isStable; }
    [[nodiscard]] std::size_t numColorClasses() const;

    // Distribution of vertices per color class {color -> count}
    [[nodiscard]] std::map<Graph::ColorId, std::size_t> classDistribution() const;

private:
    Graph::Graph& m_graph;
    std::size_t m_round{0};
    bool m_isStable{false};
};

} // namespace QuasiLab::Algorithms::WL