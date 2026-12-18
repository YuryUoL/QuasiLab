#include "quasilab/groups/GroupSession.h"
#include "quasilab/graph/Graph.h"
#include "quasilab/groups/GraphAutomorphism.h"

#include <gmpxx.h>

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

namespace QuasiLab::Groups
{

namespace
{

void setError(std::string* error, std::string message)
{
    if (error != nullptr)
        *error = std::move(message);
}

bool verifyOrbitStabilizer(const std::string& order,
                           std::size_t orbitSize,
                           const std::string& stabilizerOrder)
{
    mpz_class total;
    mpz_class orbit;
    mpz_class stabilizer;
    if (total.set_str(order, 10) != 0 ||
        stabilizer.set_str(stabilizerOrder, 10) != 0) {
        return false;
    }
    orbit = static_cast<unsigned long>(orbitSize);
    return total == orbit * stabilizer;
}

std::string orbitStabilizerText(const std::string& order,
                                std::size_t orbitSize,
                                const std::string& stabilizerOrder)
{
    return std::format("{} = {} * {}", order, orbitSize, stabilizerOrder);
}

std::vector<Point> findOrbitContaining(
    const std::vector<std::vector<Point>>& orbits,
    Point point)
{
    for (const auto& orbit : orbits) {
        if (std::find(orbit.begin(), orbit.end(), point) != orbit.end())
            return orbit;
    }
    return {};
}

GeneratorInsertionOutcome makeRejectedOutcome(
    GeneratorInsertionOutcomeStatus status,
    std::string message,
    const std::string& orderBefore)
{
    GeneratorInsertionOutcome outcome;
    outcome.status = status;
    outcome.message = std::move(message);
    outcome.orderBefore = orderBefore;
    outcome.orderAfter = orderBefore;
    return outcome;
}

} // namespace

const char* insertionStatusName(GeneratorInsertionOutcomeStatus status) noexcept
{
    switch (status) {
    case GeneratorInsertionOutcomeStatus::NoActiveGroup:
        return "no active group";
    case GeneratorInsertionOutcomeStatus::InvalidPermutation:
        return "invalid permutation";
    case GeneratorInsertionOutcomeStatus::NotGraphAutomorphism:
        return "not a graph automorphism";
    case GeneratorInsertionOutcomeStatus::AcceptedEnlarging:
        return "accepted (enlarging subgroup)";
    case GeneratorInsertionOutcomeStatus::AcceptedRedundant:
        return "accepted (redundant)";
    }
    return "unknown";
}

const char* graphVerificationStateName(GraphVerificationState state) noexcept
{
    switch (state) {
    case GraphVerificationState::NoActiveGroup:
        return "no active group";
    case GraphVerificationState::NoActiveGraph:
        return "abstract (no active graph)";
    case GraphVerificationState::UnverifiedForActiveGraph:
        return "unverified for active graph";
    case GraphVerificationState::VerifiedSubgroupOfActiveGraph:
        return "verified subgroup of active graph";
    case GraphVerificationState::InvalidatedByGraphChange:
        return "verification invalidated by graph change";
    }
    return "unknown";
}

void GroupSession::setActiveGraph(ActiveGraphInfo info)
{
    m_activeGraph = std::move(info);
}

const PermutationGroup& GroupSession::group() const
{
    if (!m_group.has_value())
        throw std::logic_error("No permutation group is active.");
    return *m_group;
}

void GroupSession::createGroup(std::size_t degree, std::string name)
{
    m_group.emplace(degree);
    m_groupName = name.empty() ? "G" : std::move(name);
    m_manualBase.clear();
    m_verifiedRevision.reset();
    m_verifiedGraphId.clear();

    if (m_activeGraph.graph != nullptr &&
        degree == m_activeGraph.graph->numVertices()) {
        m_verifiedRevision = m_activeGraph.revision;
        m_verifiedGraphId = m_activeGraph.id;
    }
}

void GroupSession::attachGraphVerification(GeneratorOrigin& origin) const
{
    if (m_activeGraph.graph == nullptr)
        return;
    origin.graphId = m_activeGraph.id;
    origin.graphName = m_activeGraph.name;
    origin.graphRevision = m_activeGraph.revision;
}

void GroupSession::updateVerificationClaimFromRecords() noexcept
{
    if (!m_group.has_value() || m_activeGraph.graph == nullptr)
        return;
    if (m_group->degree() != m_activeGraph.graph->numVertices())
        return;

    // If every original generator is marked as verified for the current active
    // graph revision, the subgroup they generate is a verified subgroup of the
    // active graph's automorphism group. Existing invalidated/unverified claims
    // remain unless all stored generators carry matching verification metadata.
    const auto& records = m_group->originalGenerators();
    for (const auto& record : records) {
        if (record.origin.graphId != m_activeGraph.id ||
            record.origin.graphRevision != m_activeGraph.revision) {
            return;
        }
    }
    m_verifiedRevision = m_activeGraph.revision;
    m_verifiedGraphId = m_activeGraph.id;
}

GeneratorInsertionOutcome GroupSession::addGeneratorText(const std::string& cycleText)
{
    if (!m_group.has_value()) {
        return makeRejectedOutcome(
            GeneratorInsertionOutcomeStatus::NoActiveGroup,
            "No group active. Create one with 'group create <degree> [name]'.",
            {});
    }

    std::string parseError;
    const auto parsed = parseCycleNotation(cycleText, m_group->degree(), &parseError);
    if (!parsed.has_value()) {
        return makeRejectedOutcome(
            GeneratorInsertionOutcomeStatus::InvalidPermutation,
            "Invalid permutation: " + parseError + ".",
            m_group->orderString());
    }

    return addGenerator(*parsed, GeneratorOrigin::manual("cycle notation"));
}

GeneratorInsertionOutcome GroupSession::addGenerator(
    const Image& permutation,
    const GeneratorOrigin& origin)
{
    if (!m_group.has_value()) {
        return makeRejectedOutcome(
            GeneratorInsertionOutcomeStatus::NoActiveGroup,
            "No group active. Create one with 'group create <degree> [name]'.",
            {});
    }

    const std::string orderBefore = m_group->orderString();
    std::string validationError;
    if (!isValidPermutation(permutation, m_group->degree(), &validationError)) {
        return makeRejectedOutcome(
            GeneratorInsertionOutcomeStatus::InvalidPermutation,
            "Invalid permutation: " + validationError + ".",
            orderBefore);
    }

    bool graphValidated = false;
    GeneratorOrigin recordedOrigin = origin;
    if (m_activeGraph.graph != nullptr) {
        const auto check = verifyGraphAutomorphism(*m_activeGraph.graph, permutation);
        if (!check.valid) {
            return makeRejectedOutcome(
                GeneratorInsertionOutcomeStatus::NotGraphAutomorphism,
                std::format(
                    "Not a graph automorphism of active graph '{}' [{}]: {}. Generator rejected; group unchanged.",
                    m_activeGraph.name, m_activeGraph.id, check.reason),
                orderBefore);
        }
        graphValidated = true;
        if (recordedOrigin.kind == GeneratorOrigin::Kind::ManualCycleNotation) {
            // Keep the manual source text and record the graph verification
            // metadata alongside it.
            attachGraphVerification(recordedOrigin);
        } else if (recordedOrigin.kind == GeneratorOrigin::Kind::VerifiedGraphAutomorphism) {
            if (recordedOrigin.source.empty())
                recordedOrigin.source = m_activeGraph.id;
            attachGraphVerification(recordedOrigin);
        } else {
            // System/manual provenance should still reflect the exact graph
            // check performed against the active graph.
            attachGraphVerification(recordedOrigin);
        }
    }

    return insertPrepared(permutation, std::move(recordedOrigin), graphValidated);
}

GeneratorInsertionOutcome GroupSession::addVerifiedGenerator(
    const Image& permutation,
    const GeneratorOrigin& origin)
{
    return addGenerator(permutation, origin);
}

GeneratorInsertionOutcome GroupSession::insertPrepared(
    const Image& permutation,
    GeneratorOrigin origin,
    bool graphValidated)
{
    const GeneratorInsertionResult result = m_group->addGenerator(permutation, origin);

    GeneratorInsertionOutcome outcome;
    outcome.generatorIndex = result.generatorIndex;
    outcome.orderBefore = result.orderBefore;
    outcome.orderAfter = result.orderAfter;
    outcome.graphValidated = graphValidated;
    outcome.message = result.message;

    switch (result.status) {
    case GeneratorInsertionStatus::InvalidPermutation:
        outcome.status = GeneratorInsertionOutcomeStatus::InvalidPermutation;
        break;
    case GeneratorInsertionStatus::NotGraphAutomorphism:
        outcome.status = GeneratorInsertionOutcomeStatus::NotGraphAutomorphism;
        break;
    case GeneratorInsertionStatus::AcceptedEnlarging:
        outcome.status = GeneratorInsertionOutcomeStatus::AcceptedEnlarging;
        break;
    case GeneratorInsertionStatus::AcceptedRedundant:
        outcome.status = GeneratorInsertionOutcomeStatus::AcceptedRedundant;
        break;
    }

    if (result.status == GeneratorInsertionStatus::AcceptedEnlarging ||
        result.status == GeneratorInsertionStatus::AcceptedRedundant) {
        updateVerificationClaimFromRecords();
    }

    outcome.groupVerifiedAfter =
        graphVerificationState() == GraphVerificationState::VerifiedSubgroupOfActiveGraph;
    return outcome;
}

GraphVerificationState GroupSession::graphVerificationState() const noexcept
{
    if (!m_group.has_value())
        return GraphVerificationState::NoActiveGroup;
    if (m_activeGraph.graph == nullptr)
        return GraphVerificationState::NoActiveGraph;
    if (m_verifiedRevision.has_value() &&
        *m_verifiedRevision == m_activeGraph.revision &&
        m_verifiedGraphId == m_activeGraph.id) {
        return GraphVerificationState::VerifiedSubgroupOfActiveGraph;
    }
    if (m_verifiedRevision.has_value())
        return GraphVerificationState::InvalidatedByGraphChange;
    return GraphVerificationState::UnverifiedForActiveGraph;
}

std::string GroupSession::graphVerificationDescription() const
{
    switch (graphVerificationState()) {
    case GraphVerificationState::NoActiveGroup:
        return "No permutation group active.";
    case GraphVerificationState::NoActiveGraph:
        return "Abstract group — no active graph, so generator verification is unverified.";
    case GraphVerificationState::VerifiedSubgroupOfActiveGraph:
        return std::format(
            "Verified subgroup of Aut({} [{}]). This is not claimed to be the full automorphism group.",
            m_activeGraph.name, m_activeGraph.id);
    case GraphVerificationState::UnverifiedForActiveGraph:
        return std::format(
            "Unverified for active graph '{}' [{}] (not verified as a subgroup of its automorphism group).",
            m_activeGraph.name, m_activeGraph.id);
    case GraphVerificationState::InvalidatedByGraphChange:
        return std::format(
            "Graph-specific verification invalidated: active graph changed to '{}' [{}] since verification.",
            m_activeGraph.name, m_activeGraph.id);
    }
    return "Unknown verification state.";
}

bool GroupSession::isGeneratorVerifiedForActiveGraph(const GeneratorRecord& record) const noexcept
{
    if (m_activeGraph.graph == nullptr || record.origin.graphId.empty())
        return false;
    return record.origin.graphId == m_activeGraph.id &&
           record.origin.graphRevision == m_activeGraph.revision;
}

std::optional<StabilizerPointInfo> GroupSession::pointStabilizer(
    Point point,
    std::string* error) const
{
    if (!m_group.has_value()) {
        setError(error, "No group active.");
        return std::nullopt;
    }
    if (static_cast<std::size_t>(point) >= m_group->degree()) {
        setError(error, std::format("Point {} is out of range for degree {}.", point, m_group->degree()));
        return std::nullopt;
    }

    const auto orbits = m_group->orbits();
    const auto orbit = findOrbitContaining(orbits, point);
    if (orbit.empty()) {
        setError(error, "Internal error: point orbit not found.");
        return std::nullopt;
    }

    const PermutationGroup stabilizer = m_group->stabilizerOnPoint(point);
    StabilizerPointInfo info;
    info.point = point;
    info.orbitSize = orbit.size();
    info.order = m_group->orderString();
    info.stabilizerOrder = stabilizer.orderString();
    info.stabilizerOrbits = stabilizer.orbits();
    info.trivial = stabilizer.isTrivial();
    info.orbitStabilizerIdentity = orbitStabilizerText(info.order, info.orbitSize, info.stabilizerOrder);
    info.orbitStabilizerHolds = verifyOrbitStabilizer(info.order, info.orbitSize, info.stabilizerOrder);
    return info;
}

bool GroupSession::addBasePoint(Point point, std::string* error)
{
    if (!m_group.has_value()) {
        setError(error, "No group active.");
        return false;
    }
    if (static_cast<std::size_t>(point) >= m_group->degree()) {
        setError(error, std::format("Point {} is out of range for degree {}.", point, m_group->degree()));
        return false;
    }
    if (std::find(m_manualBase.begin(), m_manualBase.end(), point) != m_manualBase.end()) {
        setError(error, std::format("Point {} is already in the manual base.", point));
        return false;
    }
    m_manualBase.push_back(point);
    return true;
}

bool GroupSession::removeLastBasePoint(std::string* error)
{
    if (m_manualBase.empty()) {
        setError(error, "Manual base is already empty.");
        return false;
    }
    m_manualBase.pop_back();
    return true;
}

std::vector<StabilizerChainLevel> GroupSession::manualChain() const
{
    std::vector<StabilizerChainLevel> levels;
    if (!m_group.has_value())
        return levels;

    PermutationGroup current = *m_group;
    StabilizerChainLevel root;
    root.index = 0;
    root.order = current.orderString();
    root.orbits = current.orbits();
    root.trivial = current.isTrivial();
    root.orbitStabilizerHolds = true;
    levels.push_back(std::move(root));

    for (const Point basePoint : m_manualBase) {
        const auto currentOrbits = current.orbits();
        const auto orbit = findOrbitContaining(currentOrbits, basePoint);
        const std::string currentOrder = current.orderString();

        PermutationGroup next = current.stabilizerOnPoint(basePoint);
        const std::string nextOrder = next.orderString();

        StabilizerChainLevel level;
        level.index = levels.size();
        level.basePoint = basePoint;
        level.order = nextOrder;
        level.orbits = next.orbits();
        level.trivial = next.isTrivial();
        level.previousOrbit = orbit;
        level.orbitSize = orbit.size();
        level.orbitStabilizerIdentity = orbitStabilizerText(currentOrder, orbit.size(), nextOrder);
        level.orbitStabilizerHolds = verifyOrbitStabilizer(currentOrder, orbit.size(), nextOrder);
        levels.push_back(std::move(level));

        current = std::move(next);
    }

    return levels;
}

bool GroupSession::manualChainIsBase() const noexcept
{
    if (!m_group.has_value())
        return false;
    const auto levels = manualChain();
    return !levels.empty() && levels.back().trivial;
}

BsgsInfo GroupSession::bsgsInfo() const
{
    if (!m_group.has_value())
        return BsgsInfo{};
    return m_group->bsgsInfo();
}

} // namespace QuasiLab::Groups
