#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace QuasiLab::Groups
{

using Point = std::uint32_t;
using Image = std::vector<Point>;

// Compose permutations p and q by applying p first and then q:
//     (p * q)(i) = q(p(i))
// This is the right-action convention used by Permutalib/GAP and is the
// convention used throughout QuasiLab.
[[nodiscard]] Image composePermutations(const Image& first, const Image& second);
[[nodiscard]] Image inversePermutation(const Image& permutation);
[[nodiscard]] Image identityPermutation(std::size_t degree);

// Checks that image has length `degree`, all entries are in [0, degree), and
// that the image vector is a bijection. On failure returns false and, when
// `error` is non-null, stores a human-readable reason.
[[nodiscard]] bool isValidPermutation(const Image& permutation,
                                      std::size_t degree,
                                      std::string* error = nullptr);

[[nodiscard]] bool isIdentityPermutation(const Image& permutation);
[[nodiscard]] std::vector<Point> movedPoints(const Image& permutation);
[[nodiscard]] std::vector<Point> fixedPoints(const Image& permutation);

// Parses disjoint-cycle notation such as "(0 1 2)(3 4)".
//  - `()` / "id" / "identity" / an empty string denote the identity.
//  - Single-element cycles denote fixed points and are accepted.
//  - Points not mentioned are fixed.
//  - Every point must lie in [0, degree); entries in a cycle must be distinct
//    and cycles must be disjoint.
// On failure returns std::nullopt and fills `error` when supplied.
[[nodiscard]] std::optional<Image> parseCycleNotation(std::string_view text,
                                                      std::size_t degree,
                                                      std::string* error = nullptr);

// Formats a permutation in canonical cycle notation. Fixed points are omitted,
// cycles start at their smallest point, and cycles are ordered by smallest
// point. The identity is formatted as "()".
[[nodiscard]] std::string formatCycleNotation(const Image& permutation);

} // namespace QuasiLab::Groups
