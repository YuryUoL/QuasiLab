#include "quasilab/groups/Permutation.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <unordered_set>

namespace QuasiLab::Groups
{

namespace
{

std::string_view trimView(std::string_view text)
{
    std::size_t begin = 0;
    while (begin < text.size() && std::isspace(static_cast<unsigned char>(text[begin])))
        ++begin;
    std::size_t end = text.size();
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])))
        --end;
    return text.substr(begin, end - begin);
}

std::string toLowerAscii(std::string_view text)
{
    std::string out;
    out.reserve(text.size());
    for (char ch : text)
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
    return out;
}

void setError(std::string* error, std::string message)
{
    if (error != nullptr)
        *error = std::move(message);
}

} // namespace

Image identityPermutation(std::size_t degree)
{
    Image result(degree);
    for (std::size_t i = 0; i < degree; ++i)
        result[i] = static_cast<Point>(i);
    return result;
}

bool isValidPermutation(const Image& permutation, std::size_t degree, std::string* error)
{
    if (permutation.size() != degree)
    {
        setError(error, "permutation has length " + std::to_string(permutation.size()) +
                            " but degree is " + std::to_string(degree));
        return false;
    }

    std::vector<bool> seen(degree, false);
    for (std::size_t i = 0; i < degree; ++i)
    {
        const Point value = permutation[i];
        if (value >= degree)
        {
            setError(error, "value " + std::to_string(value) + " at position " +
                                std::to_string(i) + " is outside [0, " +
                                std::to_string(degree) + ")");
            return false;
        }
        if (seen[value])
        {
            setError(error, "image value " + std::to_string(value) +
                                " occurs more than once (not a bijection)");
            return false;
        }
        seen[value] = true;
    }
    return true;
}

Image composePermutations(const Image& first, const Image& second)
{
    if (first.size() != second.size())
        throw std::invalid_argument("Cannot compose permutations of different degrees.");

    Image result(first.size());
    for (std::size_t i = 0; i < first.size(); ++i)
    {
        const Point mid = first[i];
        if (static_cast<std::size_t>(mid) >= second.size())
            throw std::invalid_argument("Invalid permutation entry in composition.");
        result[i] = second[mid];
    }
    return result;
}

Image inversePermutation(const Image& permutation)
{
    Image result(permutation.size());
    for (std::size_t i = 0; i < permutation.size(); ++i)
    {
        const Point value = permutation[i];
        if (static_cast<std::size_t>(value) >= permutation.size())
            throw std::invalid_argument("Invalid permutation entry in inverse.");
        result[value] = static_cast<Point>(i);
    }
    return result;
}

bool isIdentityPermutation(const Image& permutation)
{
    for (std::size_t i = 0; i < permutation.size(); ++i)
    {
        if (permutation[i] != static_cast<Point>(i))
            return false;
    }
    return true;
}

std::vector<Point> movedPoints(const Image& permutation)
{
    std::vector<Point> result;
    for (std::size_t i = 0; i < permutation.size(); ++i)
    {
        if (permutation[i] != static_cast<Point>(i))
            result.push_back(static_cast<Point>(i));
    }
    return result;
}

std::vector<Point> fixedPoints(const Image& permutation)
{
    std::vector<Point> result;
    for (std::size_t i = 0; i < permutation.size(); ++i)
    {
        if (permutation[i] == static_cast<Point>(i))
            result.push_back(static_cast<Point>(i));
    }
    return result;
}

std::optional<Image> parseCycleNotation(std::string_view text, std::size_t degree, std::string* error)
{
    const std::string_view trimmed = trimView(text);
    if (trimmed.empty())
        return identityPermutation(degree);

    const std::string lowered = toLowerAscii(trimmed);
    if (lowered == "id" || lowered == "identity")
        return identityPermutation(degree);

    Image result = identityPermutation(degree);
    std::vector<bool> seen(degree, false);

    std::size_t pos = 0;
    bool sawCycle = false;

    auto skipSpace = [&]()
    {
        while (pos < trimmed.size() && std::isspace(static_cast<unsigned char>(trimmed[pos])))
            ++pos;
    };

    while (true)
    {
        skipSpace();
        if (pos >= trimmed.size())
            break;

        if (trimmed[pos] != '(')
        {
            setError(error, "expected '(' at position " + std::to_string(pos) +
                                " of cycle notation");
            return std::nullopt;
        }
        ++pos;
        sawCycle = true;

        std::vector<Point> cycle;
        std::vector<bool> inCycle(degree, false);

        while (true)
        {
            skipSpace();
            if (pos >= trimmed.size())
            {
                setError(error, "unclosed '(' in cycle notation");
                return std::nullopt;
            }
            if (trimmed[pos] == ')')
            {
                ++pos;
                break;
            }
            if (trimmed[pos] == '(')
            {
                setError(error, "nested '(' is not allowed in cycle notation");
                return std::nullopt;
            }
            if (trimmed[pos] == ',')
            {
                setError(error, "unexpected ',' without a point at position " +
                                    std::to_string(pos));
                return std::nullopt;
            }
            if (!std::isdigit(static_cast<unsigned char>(trimmed[pos])))
            {
                setError(error, "expected a non-negative point index at position " +
                                    std::to_string(pos));
                return std::nullopt;
            }

            std::size_t end = pos;
            while (end < trimmed.size() &&
                   std::isdigit(static_cast<unsigned char>(trimmed[end])))
                ++end;

            const std::string_view token = trimmed.substr(pos, end - pos);
            unsigned long long value = 0;
            const auto parseResult = std::from_chars(token.data(), token.data() + token.size(), value);
            if (parseResult.ec != std::errc{} || parseResult.ptr != token.data() + token.size())
            {
                setError(error, "invalid point index '" + std::string(token) + "'");
                return std::nullopt;
            }
            if (value >= static_cast<unsigned long long>(degree))
            {
                setError(error, "point " + std::to_string(value) +
                                    " is outside [0, " + std::to_string(degree) + ")");
                return std::nullopt;
            }
            const Point point = static_cast<Point>(value);
            if (inCycle[point])
            {
                setError(error, "point " + std::to_string(point) +
                                    " is repeated inside a cycle");
                return std::nullopt;
            }
            if (seen[point])
            {
                setError(error, "point " + std::to_string(point) +
                                    " occurs in more than one cycle (cycles must be disjoint)");
                return std::nullopt;
            }
            inCycle[point] = true;
            seen[point] = true;
            cycle.push_back(point);
            pos = end;

            skipSpace();
            if (pos < trimmed.size() && trimmed[pos] == ',')
            {
                ++pos;
                skipSpace();
                if (pos >= trimmed.size() || trimmed[pos] == ')' || trimmed[pos] == ',')
                {
                    setError(error, "expected a point after ',' at position " +
                                        std::to_string(pos) + " of cycle notation");
                    return std::nullopt;
                }
            }
        }

        if (cycle.empty())
            continue;

        const std::size_t length = cycle.size();
        for (std::size_t i = 0; i < length; ++i)
            result[cycle[i]] = cycle[(i + 1) % length];
    }

    if (!sawCycle)
    {
        setError(error, "expected cycle notation such as '(0 1 2)'");
        return std::nullopt;
    }

    std::string validationError;
    if (!isValidPermutation(result, degree, &validationError))
    {
        setError(error, "parsed permutation is invalid: " + validationError);
        return std::nullopt;
    }
    return result;
}

std::string formatCycleNotation(const Image& permutation)
{
    const std::size_t n = permutation.size();
    std::vector<bool> visited(n, false);
    std::ostringstream out;
    bool any = false;

    for (std::size_t start = 0; start < n; ++start)
    {
        if (visited[start] || permutation[start] == static_cast<Point>(start))
            continue;

        std::vector<Point> cycle;
        Point current = static_cast<Point>(start);
        while (!visited[current])
        {
            visited[current] = true;
            cycle.push_back(current);
            const Point next = permutation[current];
            if (next >= n)
            {
                // Malformed input; fall back to a safe rendering.
                return "<invalid>";
            }
            current = next;
        }

        // Rotate so the smallest point is first. Since `start` was the first
        // unvisited point in increasing order, it should already be smallest,
        // but rotate explicitly for robustness if input contains a malformed
        // pseudo-cycle.
        const auto minIt = std::min_element(cycle.begin(), cycle.end());
        std::rotate(cycle.begin(), minIt, cycle.end());

        if (any)
            out << ' ';
        any = true;
        out << '(';
        for (std::size_t i = 0; i < cycle.size(); ++i)
        {
            if (i > 0)
                out << ' ';
            out << cycle[i];
        }
        out << ')';
    }

    if (!any)
        return "()";
    return out.str();
}

} // namespace QuasiLab::Groups
