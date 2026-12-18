#pragma once

#include "quasilab/groups/Permutation.h"

#include <string>

namespace QuasiLab::Graph
{
class Graph;
}

namespace QuasiLab::Groups
{

struct AutomorphismCheckResult
{
    bool valid{false};
    std::string reason;
};

/**
 * @brief Exact verification that `permutation` is a color-preserving
 * automorphism of `graph`.
 *
 * Checks length/bijection, vertex degrees, vertex colors, and adjacency
 * preservation. It does not enumerate or search for automorphisms.
 */
[[nodiscard]] AutomorphismCheckResult verifyGraphAutomorphism(
    const Graph::Graph& graph,
    const Image& permutation);

} // namespace QuasiLab::Groups
