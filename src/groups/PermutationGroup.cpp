// src/groups/PermutationGroup.cpp
#include "quasilab/groups/PermutationGroup.h"

#include <gmpxx.h>
#include "Group.h"
#include "Permutation.h"

#include <algorithm>
#include <limits>
#include <queue>
#include <stdexcept>
#include <utility>

namespace QuasiLab::Groups
{

namespace
{

using PermIdx = std::int32_t;
using PermElt = permutalib::SingleSidedPerm<PermIdx>;
using GroupOrder = mpz_class;
using PermGroup = permutalib::Group<PermElt, GroupOrder>;

PermIdx toPermIdx(std::size_t v)
{
    if (v > static_cast<std::size_t>(std::numeric_limits<PermIdx>::max())) {
        throw std::out_of_range("Permutation degree/index exceeds int32_t range.");
    }
    return static_cast<PermIdx>(v);
}

PermElt toPermElt(std::size_t degree, const PermutationGroup::Image& img)
{
    if (img.size() != degree) {
        throw std::invalid_argument("Permutation image length must equal group degree.");
    }
    std::vector<bool> seen(degree, false);
    std::vector<PermIdx> vals(degree);
    for (std::size_t i = 0; i < degree; ++i) {
        if (img[i] >= degree || seen[img[i]]) {
            throw std::invalid_argument("Image vector is not a valid permutation on [0, degree).");
        }
        seen[img[i]] = true;
        vals[i] = toPermIdx(img[i]);
    }
    return PermElt(std::move(vals));
}

PermutationGroup::Image fromPermElt(const PermElt& elt)
{
    PermutationGroup::Image out;
    out.reserve(static_cast<std::size_t>(elt.size()));
    for (PermIdx i = 0; i < elt.size(); ++i) {
        out.push_back(static_cast<PermutationGroup::Point>(elt.at(i)));
    }
    return out;
}

} // namespace

struct PermutationGroup::Impl
{
    std::size_t degree{0};
    PermGroup group;

    Impl(std::size_t deg, const std::vector<Image>& gens)
        : degree(deg)
    {
        const PermIdx nIdx = toPermIdx(deg);
        const PermElt id(nIdx);
        std::vector<PermElt> permGens;
        permGens.reserve(gens.size());
        for (const auto& g : gens) {
            permGens.push_back(toPermElt(deg, g));
        }
        group = PermGroup(permGens, id);
    }

    explicit Impl(const PermGroup& grp)
        : degree(static_cast<std::size_t>(grp.n_act())),
          group(grp)
    {
    }
};

PermutationGroup::PermutationGroup(std::size_t degree)
    : m_impl(std::make_unique<Impl>(degree, std::vector<Image>{}))
{
}

PermutationGroup::PermutationGroup(std::size_t degree, const std::vector<Image>& generators)
    : m_impl(std::make_unique<Impl>(degree, generators))
{
}

PermutationGroup::PermutationGroup(const PermutationGroup& other)
    : m_impl(std::make_unique<Impl>(*other.m_impl))
{
}

PermutationGroup& PermutationGroup::operator=(const PermutationGroup& other)
{
    if (this != &other) {
        *m_impl = *other.m_impl;
    }
    return *this;
}

PermutationGroup::PermutationGroup(PermutationGroup&& other) noexcept = default;
PermutationGroup& PermutationGroup::operator=(PermutationGroup&& other) noexcept = default;
PermutationGroup::~PermutationGroup() = default;

std::size_t PermutationGroup::degree() const noexcept
{
    return m_impl->degree;
}

std::vector<PermutationGroup::Image> PermutationGroup::generators() const
{
    const auto gens = m_impl->group.GeneratorsOfGroup();
    std::vector<Image> out;
    out.reserve(gens.size());
    for (const auto& g : gens) {
        out.push_back(fromPermElt(g));
    }
    return out;
}

PermutationGroup PermutationGroup::withGenerator(const Image& generator) const
{
    auto nextGens = generators();
    nextGens.push_back(generator);
    return PermutationGroup(m_impl->degree, nextGens);
}

std::string PermutationGroup::orderString() const
{
    return m_impl->group.size().get_str();
}

std::vector<std::vector<PermutationGroup::Point>> PermutationGroup::orbits() const
{
    const auto gens = m_impl->group.GeneratorsOfGroup();
    std::vector<bool> visited(m_impl->degree, false);
    std::vector<std::vector<Point>> result;

    for (std::size_t start = 0; start < m_impl->degree; ++start) {
        if (visited[start]) {
            continue;
        }
        std::vector<Point> orb;
        std::queue<PermIdx> q;
        visited[start] = true;
        q.push(toPermIdx(start));

        while (!q.empty()) {
            const PermIdx cur = q.front();
            q.pop();
            orb.push_back(static_cast<Point>(cur));

            for (const auto& g : gens) {
                const PermIdx nxt = g.at(cur);
                const auto nxtIdx = static_cast<std::size_t>(nxt);
                if (nxtIdx < m_impl->degree && !visited[nxtIdx]) {
                    visited[nxtIdx] = true;
                    q.push(nxt);
                }
            }
        }

        std::sort(orb.begin(), orb.end());
        result.push_back(std::move(orb));
    }

    return result;
}

PermutationGroup PermutationGroup::stabilizerOnPoint(Point point) const
{
    if (static_cast<std::size_t>(point) >= m_impl->degree) {
        throw std::out_of_range("Stabilizer point out of range.");
    }
    return PermutationGroup(std::make_unique<Impl>(
        m_impl->group.Stabilizer_OnPoints(toPermIdx(point))));
}

bool PermutationGroup::contains(const Image& perm) const
{
    return m_impl->group.isin(toPermElt(m_impl->degree, perm));
}

PermutationGroup PermutationGroup::makeS3()
{
    // (0 1) -> [1, 0, 2], (1 2) -> [0, 2, 1]
    return PermutationGroup(3, {
        Image{1, 0, 2},
        Image{0, 2, 1},
    });
}
PermutationGroup::PermutationGroup(std::unique_ptr<Impl> impl)
    : m_impl(std::move(impl))
{
}

} // namespace QuasiLab::Groups