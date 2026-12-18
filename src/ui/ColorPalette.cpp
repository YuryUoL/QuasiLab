#include "quasilab/ui/ColorPalette.h"

#include <algorithm>
#include <cmath>

namespace QuasiLab::UI {

namespace {

constexpr float GoldenAngleDegrees = 137.50776405003785f;

QColor makeColor(Graph::ColorId id, float hueOffset, float baseSaturation, float baseValue)
{
    const float sequence = static_cast<float>(id) * GoldenAngleDegrees + hueOffset;
    float hue = std::fmod(sequence, 360.0f);
    if (hue < 0.0f)
        hue += 360.0f;

    // Small periodic variation in saturation/value keeps colours separated
    // even when two class IDs land on nearby hues.
    const float saturation = std::clamp(baseSaturation + 0.08f * static_cast<float>((id / 3) % 3) - 0.08f, 0.35f, 0.95f);
    const float value = std::clamp(baseValue + 0.06f * static_cast<float>((id / 7) % 3) - 0.06f, 0.50f, 0.95f);

    return QColor::fromHsvF(hue / 360.0f, saturation, value);
}

} // namespace

QColor classColor(Graph::ColorId classId)
{
    return makeColor(classId, 210.0f, 0.68f, 0.84f);
}

QColor relationColor(Graph::ColorId relationId)
{
    return makeColor(relationId, 30.0f, 0.74f, 0.74f);
}

QColor orbitColor(Graph::ColorId orbitId)
{
    return makeColor(orbitId, 135.0f, 0.72f, 0.78f);
}

} // namespace QuasiLab::UI
