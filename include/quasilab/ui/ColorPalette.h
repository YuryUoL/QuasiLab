#pragma once

#include "quasilab/graph/Graph.h"

#include <QColor>

namespace QuasiLab::UI {

/**
 * @brief Returns a deterministic, visually distinct colour for a vertex class.
 *
 * Uses a golden-angle hue walk instead of a fixed palette modulo, so class IDs
 * do not collide after the first few classes.
 */
[[nodiscard]] QColor classColor(Graph::ColorId classId);

/**
 * @brief Returns a deterministic colour for a 2-WL edge relation.
 *
 * Uses a separate hue offset from vertex classes so edges and vertices remain
 * visually distinguishable.
 */
[[nodiscard]] QColor relationColor(Graph::ColorId relationId);

/**
 * @brief Returns a deterministic colour for an algebra point orbit.
 *
 * Shared by the Algebra View orbit list and the graph orbit highlight so the
 * same orbit always has the same visual identity in both views.
 */
[[nodiscard]] QColor orbitColor(Graph::ColorId orbitId);

} // namespace QuasiLab::UI
