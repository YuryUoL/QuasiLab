#pragma once

#include "quasilab/graph/Graph.h"

namespace QuasiLab::Graph::Generators {

Graph makeCycle(std::size_t n);
Graph makePath(std::size_t n);
Graph makeComplete(std::size_t n);
Graph makeCompleteBipartite(std::size_t n1, std::size_t n2);
Graph makePetersen();
Graph makeJohnson(std::size_t n, std::size_t k);

} // namespace QuasiLab::Graph::Generators