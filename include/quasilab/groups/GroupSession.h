#pragma once

#include "quasilab/groups/PermutationGroup.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace QuasiLab::Graph
{
class Graph;
}

namespace QuasiLab::Groups
{

struct ActiveGraphInfo
{
    std::string id;
    std::string name;
    const Graph::Graph* graph{nullptr};
    std::uint64_t revision{0};

    [[nodiscard]] bool hasGraph() const noexcept { return graph != nullptr; }
};

enum class GraphVerificationState
{
    NoActiveGroup,
    NoActiveGraph,
    UnverifiedForActiveGraph,
    VerifiedSubgroupOfActiveGraph,
    InvalidatedByGraphChange
};

enum class GeneratorInsertionOutcomeStatus
{
    NoActiveGroup,
    InvalidPermutation,
    NotGraphAutomorphism,
    AcceptedEnlarging,
    AcceptedRedundant
};

struct GeneratorInsertionOutcome
{
    GeneratorInsertionOutcomeStatus status{GeneratorInsertionOutcomeStatus::NoActiveGroup};
    std::string message;
    std::optional<std::size_t> generatorIndex;
    std::string orderBefore;
    std::string orderAfter;
    bool graphValidated{false};
    bool groupVerifiedAfter{false};

    [[nodiscard]] bool accepted() const noexcept
    {
        return status == GeneratorInsertionOutcomeStatus::AcceptedEnlarging ||
               status == GeneratorInsertionOutcomeStatus::AcceptedRedundant;
    }
};

struct StabilizerPointInfo
{
    Point point{0};
    std::size_t orbitSize{0};
    std::string order;
    std::string stabilizerOrder;
    std::vector<std::vector<Point>> stabilizerOrbits;
    bool trivial{false};
    std::string orbitStabilizerIdentity;
    bool orbitStabilizerHolds{false};
};

struct StabilizerChainLevel
{
    std::size_t index{0};
    std::optional<Point> basePoint;
    std::string order;
    std::vector<std::vector<Point>> orbits;
    bool trivial{false};

    // Step data for the stabilizer that fixed the previous base point.
    std::vector<Point> previousOrbit;
    std::size_t orbitSize{0};
    std::string orbitStabilizerIdentity;
    bool orbitStabilizerHolds{false};
};

/**
 * @brief Shared algebra-laboratory state independent of Qt.
 *
 * Owns the active permutation group, keeps the active graph context used for
 * exact automorphism verification, tracks graph-verification invalidation when
 * the active graph changes, and maintains the user-selected manual stabilizer
 * chain. Permutalib-specific facts stay inside PermutationGroup.
 */
class GroupSession
{
public:
    GroupSession() = default;

    void setActiveGraph(ActiveGraphInfo info);
    [[nodiscard]] const ActiveGraphInfo& activeGraph() const noexcept { return m_activeGraph; }

    [[nodiscard]] bool hasGroup() const noexcept { return m_group.has_value(); }
    [[nodiscard]] const PermutationGroup* groupPtr() const noexcept
    {
        return m_group.has_value() ? &*m_group : nullptr;
    }
    [[nodiscard]] const PermutationGroup& group() const;
    [[nodiscard]] const std::string& groupName() const noexcept { return m_groupName; }

    // Creates a trivial group on `degree` points and clears manual base.
    void createGroup(std::size_t degree, std::string name = {});

    // Parses cycle notation and inserts it transactionally. When an active
    // graph exists, the exact graph-automorphism check is mandatory.
    [[nodiscard]] GeneratorInsertionOutcome addGeneratorText(const std::string& cycleText);

    // Transactional insertion with provenance. This is the common interface
    // usable by manual entry and future automorphism discovery. If an active
    // graph exists, the exact graph automorphism check is still performed.
    [[nodiscard]] GeneratorInsertionOutcome addGenerator(
        const Image& permutation,
        const GeneratorOrigin& origin = GeneratorOrigin::manual());

    // Convenience entry point for externally verified automorphisms (future
    // individualization-refinement search integration). It goes through the
    // same validation and generator interface as manual insertion.
    [[nodiscard]] GeneratorInsertionOutcome addVerifiedGenerator(
        const Image& permutation,
        const GeneratorOrigin& origin);

    [[nodiscard]] GraphVerificationState graphVerificationState() const noexcept;
    [[nodiscard]] std::string graphVerificationDescription() const;
    [[nodiscard]] bool isGeneratorVerifiedForActiveGraph(const GeneratorRecord& record) const noexcept;

    [[nodiscard]] std::optional<StabilizerPointInfo> pointStabilizer(
        Point point,
        std::string* error = nullptr) const;

    [[nodiscard]] const std::vector<Point>& manualBase() const noexcept { return m_manualBase; }
    [[nodiscard]] bool addBasePoint(Point point, std::string* error = nullptr);
    [[nodiscard]] bool removeLastBasePoint(std::string* error = nullptr);
    void clearManualBase() noexcept { m_manualBase.clear(); }
    [[nodiscard]] std::vector<StabilizerChainLevel> manualChain() const;
    [[nodiscard]] bool manualChainIsBase() const noexcept;

    [[nodiscard]] BsgsInfo bsgsInfo() const;

private:
    void attachGraphVerification(GeneratorOrigin& origin) const;
    void updateVerificationClaimFromRecords() noexcept;
    [[nodiscard]] GeneratorInsertionOutcome insertPrepared(
        const Image& permutation,
        GeneratorOrigin origin,
        bool graphValidated);

    std::optional<PermutationGroup> m_group;
    std::string m_groupName{"G"};
    ActiveGraphInfo m_activeGraph;
    std::optional<std::uint64_t> m_verifiedRevision;
    std::string m_verifiedGraphId;
    std::vector<Point> m_manualBase;
};

[[nodiscard]] const char* insertionStatusName(GeneratorInsertionOutcomeStatus status) noexcept;
[[nodiscard]] const char* graphVerificationStateName(GraphVerificationState state) noexcept;

} // namespace QuasiLab::Groups
