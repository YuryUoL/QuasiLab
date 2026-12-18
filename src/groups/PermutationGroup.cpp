// src/groups/PermutationGroup.cpp
#include "quasilab/groups/PermutationGroup.h"

#include <gmpxx.h>
#include "Group.h"
#include "Permutation.h"
#include "StabChain.h"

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

PermElt toPermElt(std::size_t degree, const Image& img)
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

Image fromPermElt(const PermElt& elt)
{
    Image out;
    out.reserve(static_cast<std::size_t>(elt.size()));
    for (PermIdx i = 0; i < elt.size(); ++i) {
        out.push_back(static_cast<Point>(elt.at(i)));
    }
    return out;
}

PermGroup buildBackend(std::size_t degree, const std::vector<GeneratorRecord>& records)
{
    const PermIdx nIdx = toPermIdx(degree);
    const PermElt id(nIdx);
    std::vector<PermElt> permGens;
    permGens.reserve(records.size());
    for (const auto& record : records) {
        permGens.push_back(toPermElt(degree, record.permutation));
    }
    return PermGroup(permGens, id);
}

void sortUniqueImages(std::vector<Image>& images)
{
    std::sort(images.begin(), images.end());
    images.erase(std::unique(images.begin(), images.end()), images.end());
}

} // namespace

GeneratorOrigin GeneratorOrigin::manual(std::string detail)
{
    GeneratorOrigin origin;
    origin.kind = Kind::ManualCycleNotation;
    origin.source = detail.empty() ? "cycle notation" : std::move(detail);
    return origin;
}

GeneratorOrigin GeneratorOrigin::verifiedGraphAutomorphism(
    std::string graphId,
    std::string graphName,
    std::uint64_t graphRevision)
{
    GeneratorOrigin origin;
    origin.kind = Kind::VerifiedGraphAutomorphism;
    origin.source = graphId;
    origin.graphId = std::move(graphId);
    origin.graphName = std::move(graphName);
    origin.graphRevision = graphRevision;
    return origin;
}

GeneratorOrigin GeneratorOrigin::system(std::string detail)
{
    GeneratorOrigin origin;
    origin.kind = Kind::System;
    origin.source = detail.empty() ? "system" : std::move(detail);
    return origin;
}

std::string GeneratorOrigin::describe() const
{
    std::string label;
    switch (kind) {
    case Kind::ManualCycleNotation:
        label = "Manual (" + source + ")";
        break;
    case Kind::VerifiedGraphAutomorphism:
        label = "Verified graph automorphism (" + source + ")";
        break;
    case Kind::System:
        label = "System (" + source + ")";
        break;
    default:
        label = "Unknown";
        break;
    }

    if (!graphId.empty()) {
        std::string graphLabel = graphId;
        if (!graphName.empty() && graphName != graphId)
            graphLabel = graphName + " [" + graphId + "]";
        label += " — verified automorphism of " + graphLabel;
    }
    return label;
}

struct PermutationGroup::Impl
{
    std::size_t degree{0};
    PermGroup group;
    std::vector<GeneratorRecord> records;

    Impl(std::size_t deg, const std::vector<GeneratorRecord>& recs)
        : degree(deg)
        , group(buildBackend(deg, recs))
        , records(recs)
    {
    }

    Impl(std::size_t deg, std::vector<GeneratorRecord>&& recs, PermGroup&& grp)
        : degree(deg)
        , group(std::move(grp))
        , records(std::move(recs))
    {
    }

    Impl(PermGroup grp, const GeneratorOrigin& origin)
        : degree(static_cast<std::size_t>(grp.n_act()))
        , group(std::move(grp))
    {
        auto gens = group.GeneratorsOfGroup();
        for (const auto& g : gens) {
            records.push_back(GeneratorRecord{fromPermElt(g), origin, false});
        }
    }
};

PermutationGroup::PermutationGroup(std::size_t degree)
    : m_impl(std::make_unique<Impl>(degree, std::vector<GeneratorRecord>{}))
{
}

PermutationGroup::PermutationGroup(std::size_t degree, const std::vector<Image>& generators)
    : m_impl(std::make_unique<Impl>(degree, [&]() {
          std::vector<GeneratorRecord> records;
          records.reserve(generators.size());
          for (const auto& generator : generators)
              records.push_back(GeneratorRecord{generator, GeneratorOrigin::manual(), false});
          return records;
      }()))
{
}

PermutationGroup::PermutationGroup(std::size_t degree, std::vector<GeneratorRecord> generators)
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

const std::vector<GeneratorRecord>& PermutationGroup::originalGenerators() const noexcept
{
    return m_impl->records;
}

std::vector<PermutationGroup::Image> PermutationGroup::generators() const
{
    std::vector<Image> out;
    out.reserve(m_impl->records.size());
    for (const auto& record : m_impl->records) {
        out.push_back(record.permutation);
    }
    return out;
}

std::vector<PermutationGroup::Image> PermutationGroup::strongGenerators() const
{
    const auto gens = m_impl->group.GeneratorsOfGroup();
    std::vector<Image> out;
    out.reserve(gens.size());
    for (const auto& g : gens) {
        out.push_back(fromPermElt(g));
    }
    sortUniqueImages(out);
    return out;
}

GeneratorInsertionResult PermutationGroup::addGenerator(
    const Image& generator,
    const GeneratorOrigin& origin)
{
    GeneratorInsertionResult result;
    result.orderBefore = orderString();
    result.orderAfter = result.orderBefore;

    std::string validationError;
    if (!isValidPermutation(generator, m_impl->degree, &validationError)) {
        result.status = GeneratorInsertionStatus::InvalidPermutation;
        result.message = "Invalid permutation: " + validationError + ".";
        return result;
    }

    if (contains(generator)) {
        m_impl->records.push_back(GeneratorRecord{generator, origin, true});
        result.status = GeneratorInsertionStatus::AcceptedRedundant;
        result.generatorIndex = m_impl->records.size() - 1;
        result.message = "Accepted redundant generator (already belongs to the subgroup; order unchanged at " +
                         result.orderBefore + ").";
        return result;
    }

    std::vector<GeneratorRecord> candidateRecords = m_impl->records;
    candidateRecords.push_back(GeneratorRecord{generator, origin, false});
    PermGroup candidateGroup = buildBackend(m_impl->degree, candidateRecords);
    auto candidate = std::make_unique<Impl>(
        m_impl->degree, std::move(candidateRecords), std::move(candidateGroup));
    result.orderAfter = candidate->group.size().get_str();
    m_impl = std::move(candidate);

    result.status = GeneratorInsertionStatus::AcceptedEnlarging;
    result.generatorIndex = m_impl->records.size() - 1;
    result.message = "Accepted enlarging generator (order " + result.orderBefore +
                     " -> " + result.orderAfter + ").";
    return result;
}

PermutationGroup PermutationGroup::withGenerator(const Image& generator) const
{
    PermutationGroup copy(*this);
    const auto result = copy.addGenerator(generator, GeneratorOrigin::manual());
    if (result.status == GeneratorInsertionStatus::InvalidPermutation) {
        throw std::invalid_argument(result.message);
    }
    return copy;
}

std::string PermutationGroup::orderString() const
{
    return m_impl->group.size().get_str();
}

bool PermutationGroup::isTrivial() const
{
    return orderString() == "1";
}

bool PermutationGroup::contains(const Image& perm) const
{
    return m_impl->group.isin(toPermElt(m_impl->degree, perm));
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
    PermGroup stabilizer = m_impl->group.Stabilizer_OnPoints(toPermIdx(point));
    return PermutationGroup(std::make_unique<Impl>(
        std::move(stabilizer),
        GeneratorOrigin::system("Permutalib point-stabilizer generators")));
}

std::optional<PermutationGroup::Image> PermutationGroup::representativeAction(
    Point from,
    Point to) const
{
    if (static_cast<std::size_t>(from) >= m_impl->degree ||
        static_cast<std::size_t>(to) >= m_impl->degree) {
        throw std::out_of_range("Representative action point out of range.");
    }
    auto representative = m_impl->group.RepresentativeAction_OnPoints(
        toPermIdx(from), toPermIdx(to));
    if (!representative.has_value()) {
        return std::nullopt;
    }
    return fromPermElt(*representative);
}

BsgsInfo PermutationGroup::bsgsInfo() const
{
    BsgsInfo info;
    info.available = true;
    info.order = orderString();

    const auto chain = m_impl->group.stab_chain();

    const auto base = permutalib::BaseStabChain(chain);
    info.base.reserve(base.size());
    for (const auto point : base) {
        info.base.push_back(static_cast<Point>(point));
    }

    const auto strong = permutalib::StrongGeneratorsStabChain(chain);
    info.strongGenerators.reserve(strong.size());
    for (const auto& generator : strong) {
        info.strongGenerators.push_back(fromPermElt(generator));
    }
    sortUniqueImages(info.strongGenerators);

    for (auto level = chain; level != nullptr; level = level->stabilizer) {
        if (level->orbit.empty()) {
            continue;
        }

        BsgsLevel outLevel;
        outLevel.index = info.levels.size();
        outLevel.basePoint = static_cast<Point>(level->orbit.front());
        outLevel.orbit.reserve(level->orbit.size());
        for (const auto point : level->orbit) {
            outLevel.orbit.push_back(static_cast<Point>(point));
        }
        std::sort(outLevel.orbit.begin(), outLevel.orbit.end());

        if (level->comm != nullptr) {
            for (const auto labelIndex : level->genlabels) {
                if (static_cast<std::size_t>(labelIndex) < level->comm->labels.size()) {
                    outLevel.generators.push_back(
                        fromPermElt(level->comm->labels[labelIndex]));
                }
            }
        }
        sortUniqueImages(outLevel.generators);
        info.levels.push_back(std::move(outLevel));
    }

    mpz_class suffixOrder = 1;
    for (std::size_t i = info.levels.size(); i-- > 0;) {
        suffixOrder *= mpz_class(static_cast<unsigned long>(info.levels[i].orbit.size()));
        info.levels[i].levelOrder = suffixOrder.get_str();
    }

    return info;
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
