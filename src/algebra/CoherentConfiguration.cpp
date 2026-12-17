#include "quasilab/algebra/CoherentConfiguration.h"

namespace QuasiLab::Algebra {

CoherentConfiguration::CoherentConfiguration(std::size_t n, std::vector<RelationId> pairMatrix, std::size_t numRels)
    : m_numVertices(n)
    , m_numRelations(numRels)
    , m_pairMatrix(std::move(pairMatrix))
{
}

std::optional<std::size_t> CoherentConfiguration::intersectionNumber(RelationId i, RelationId j, RelationId k) const
{
    if (m_numVertices == 0) return std::nullopt;

    std::optional<std::size_t> targetCount;

    // Find all pairs (u, v) in R_k and test count consistency
    for (Graph::VertexId u = 0; u < m_numVertices; ++u) {
        for (Graph::VertexId v = 0; v < m_numVertices; ++v) {
            if (relation(u, v) != k) continue;

            std::size_t count = 0;
            for (Graph::VertexId w = 0; w < m_numVertices; ++w) {
                if (relation(u, w) == i && relation(w, v) == j) {
                    ++count;
                }
            }

            if (!targetCount.has_value()) {
                targetCount = count;
            } else if (*targetCount != count) {
                // Not a valid intersection number (configuration is not coherent!)
                return std::nullopt;
            }
        }
    }

    return targetCount.value_or(0);
}

bool CoherentConfiguration::isHomogeneous() const
{
    if (m_numVertices == 0) return true;
    RelationId diag0 = relation(0, 0);
    for (Graph::VertexId u = 1; u < m_numVertices; ++u) {
        if (relation(u, u) != diag0) {
            return false;
        }
    }
    return true;
}

bool CoherentConfiguration::isCommutativeAssociationScheme() const
{
    // A scheme is symmetric if for all u, v: relation(u, v) == relation(v, u)
    for (Graph::VertexId u = 0; u < m_numVertices; ++u) {
        for (Graph::VertexId v = u + 1; v < m_numVertices; ++v) {
            if (relation(u, v) != relation(v, u)) {
                return false;
            }
        }
    }
    return true;
}

} // namespace QuasiLab::Algebra