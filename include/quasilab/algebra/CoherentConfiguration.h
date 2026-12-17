#pragma once

#include "quasilab/graph/Graph.h"

#include <vector>
#include <cstdint>
#include <map>
#include <optional>

namespace QuasiLab::Algebra {

using RelationId = std::uint32_t;

/**
 * @brief Representation of a Coherent Configuration (cellular algebra / association scheme).
 *
 * Partitions V x V into r binary relations R_0, R_1, ..., R_{r-1}.
 * Stored internally as a flat contiguous row-major n x n table.
 */
class CoherentConfiguration {
public:
    CoherentConfiguration() = default;
    explicit CoherentConfiguration(std::size_t n, std::vector<RelationId> pairMatrix, std::size_t numRels);

    [[nodiscard]] std::size_t numVertices() const noexcept { return m_numVertices; }
    [[nodiscard]] std::size_t numRelations() const noexcept { return m_numRelations; }

    [[nodiscard]] RelationId relation(Graph::VertexId u, Graph::VertexId v) const noexcept {
        return m_pairMatrix[static_cast<std::size_t>(u) * m_numVertices + static_cast<std::size_t>(v)];
    }

    [[nodiscard]] const std::vector<RelationId>& matrix() const noexcept { return m_pairMatrix; }

    // Computes intersection numbers p_{i,j}^k:
    // For any (u, v) in R_k, the count of w in V such that (u, w) in R_i and (w, v) in R_j.
    // If the configuration is coherent, this number is invariant over the choice of (u, v) in R_k.
    [[nodiscard]] std::optional<std::size_t> intersectionNumber(RelationId i, RelationId j, RelationId k) const;

    // Checks whether the diagonal relations are homogeneous (all (v, v) have the same color, i.e., 1 vertex orbit)
    [[nodiscard]] bool isHomogeneous() const;

    // Check if configuration is symmetric (association scheme: R_i^T = R_i for all i)
    [[nodiscard]] bool isCommutativeAssociationScheme() const;

private:
    std::size_t m_numVertices{0};
    std::size_t m_numRelations{0};
    std::vector<RelationId> m_pairMatrix;
};

} // namespace QuasiLab::Algebra