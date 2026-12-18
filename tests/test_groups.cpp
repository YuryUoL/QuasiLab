#include "quasilab/graph/Generators.h"
#include "quasilab/graph/Graph.h"
#include "quasilab/groups/GraphAutomorphism.h"
#include "quasilab/groups/GroupSession.h"
#include "quasilab/groups/Permutation.h"
#include "quasilab/groups/PermutationGroup.h"

#include <gmpxx.h>

#include <algorithm>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{

int g_failures = 0;
int g_checks = 0;

template <typename T>
std::ostream& operator<<(std::ostream& os, const std::vector<T>& values)
{
    os << '{';
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i > 0)
            os << ", ";
        os << values[i];
    }
    os << '}';
    return os;
}

void check(bool condition, const std::string& expression, const char* file, int line)
{
    ++g_checks;
    if (!condition) {
        ++g_failures;
        std::cerr << file << ':' << line << ": CHECK FAILED: " << expression << '\n';
    }
}

template <typename A, typename B>
void checkEqual(const A& actual, const B& expected, const std::string& expression,
                const char* file, int line)
{
    ++g_checks;
    if (!(actual == expected)) {
        ++g_failures;
        std::cerr << file << ':' << line << ": CHECK FAILED: " << expression
                  << "\n  actual:   " << actual
                  << "\n  expected: " << expected << '\n';
    }
}

#define CHECK(expr) check((expr), #expr, __FILE__, __LINE__)
#define CHECK_EQ(actual, expected) checkEqual((actual), (expected), #actual, __FILE__, __LINE__)

void testPermutationBasics()
{
    using namespace QuasiLab::Groups;

    const Image id4 = identityPermutation(4);
    CHECK_EQ(id4.size(), std::size_t{4});
    CHECK(isIdentityPermutation(id4));
    CHECK(isValidPermutation(id4, 4));
    CHECK(!isIdentityPermutation(Image{1, 0, 2}));
    CHECK_EQ(movedPoints(Image{1, 0, 2}).size(), std::size_t{2});
    CHECK_EQ(fixedPoints(Image{1, 0, 2}).size(), std::size_t{1});
    CHECK_EQ(fixedPoints(Image{1, 0, 2})[0], Point{2});

    std::string error;
    CHECK(!isValidPermutation(Image{1, 0}, 3, &error));
    CHECK(!error.empty());
    error.clear();
    CHECK(!isValidPermutation(Image{0, 0, 2}, 3, &error));
    CHECK(error.find("bijection") != std::string::npos);
    error.clear();
    CHECK(!isValidPermutation(Image{0, 1, 4}, 3, &error));
    CHECK(error.find("outside") != std::string::npos);

    // Composition: (p*q)(i) = q(p(i)), i.e. apply p first, then q.
    const Image p{1, 0, 2}; // (0 1)
    const Image q{0, 2, 1}; // (1 2)
    const Image product = composePermutations(p, q);
    CHECK_EQ(product, (Image{2, 0, 1})); // (0 2 1)
    CHECK_EQ(composePermutations(product, inversePermutation(product)), (Image{0, 1, 2}));
    CHECK(isIdentityPermutation(composePermutations(p, inversePermutation(p))));
    CHECK(isIdentityPermutation(composePermutations(inversePermutation(q), q)));

    bool threw = false;
    try {
        (void)composePermutations(Image{1, 0}, Image{0, 1, 2});
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
}

void testCycleNotation()
{
    using namespace QuasiLab::Groups;

    std::string error;
    auto parsed = parseCycleNotation("(0 1 2)(3 4)", 6, &error);
    CHECK(parsed.has_value());
    if (parsed.has_value()) {
        CHECK_EQ(*parsed, (Image{1, 2, 0, 4, 3, 5}));
        CHECK_EQ(formatCycleNotation(*parsed), std::string("(0 1 2) (3 4)"));
    }

    auto compact = parseCycleNotation("(0 1 2)(3 4)", 6, &error);
    CHECK(compact.has_value());
    CHECK_EQ(*compact, *parsed);

    auto commas = parseCycleNotation("(0, 1, 2) (3,4)", 5, &error);
    CHECK(commas.has_value());
    if (commas.has_value())
        CHECK_EQ(*commas, (Image{1, 2, 0, 4, 3}));

    auto identityEmpty = parseCycleNotation("", 4, &error);
    CHECK(identityEmpty.has_value());
    CHECK(isIdentityPermutation(*identityEmpty));
    auto identityParens = parseCycleNotation("()", 4, &error);
    CHECK(identityParens.has_value());
    CHECK(isIdentityPermutation(*identityParens));
    auto identityWord = parseCycleNotation("identity", 4, &error);
    CHECK(identityWord.has_value());
    CHECK(isIdentityPermutation(*identityWord));
    auto identitySpaces = parseCycleNotation("  id  ", 4, &error);
    CHECK(identitySpaces.has_value());
    CHECK(isIdentityPermutation(*identitySpaces));

    auto fixedCycle = parseCycleNotation("(2)", 4, &error);
    CHECK(fixedCycle.has_value());
    CHECK(isIdentityPermutation(*fixedCycle));
    CHECK_EQ(formatCycleNotation(identityPermutation(4)), std::string("()"));

    check(!parseCycleNotation("(0 3)", 3, &error).has_value(), "out-of-range point", __FILE__, __LINE__);
    check(!parseCycleNotation("(0 0)", 3, &error).has_value(), "repeated point in cycle", __FILE__, __LINE__);
    check(!parseCycleNotation("(0 1)(1 2)", 3, &error).has_value(), "overlapping cycles", __FILE__, __LINE__);
    check(!parseCycleNotation("(0 1", 3, &error).has_value(), "unclosed cycle", __FILE__, __LINE__);
    check(!parseCycleNotation("0 1", 3, &error).has_value(), "missing parentheses", __FILE__, __LINE__);
    check(!parseCycleNotation("((0 1))", 3, &error).has_value(), "nested parentheses", __FILE__, __LINE__);
    check(!parseCycleNotation("(0 a)", 3, &error).has_value(), "non-numeric entry", __FILE__, __LINE__);
    check(!parseCycleNotation("(0, )", 3, &error).has_value(), "trailing comma in cycle", __FILE__, __LINE__);
    check(!parseCycleNotation("(0,,1)", 3, &error).has_value(), "double comma in cycle", __FILE__, __LINE__);
    check(!parseCycleNotation("(0 1 999999999999999999999999999999999)", 3, &error).has_value(),
          "overflowing point index", __FILE__, __LINE__);
}

void testPermutationGroupCore()
{
    using namespace QuasiLab::Groups;

    PermutationGroup trivial(4);
    CHECK_EQ(trivial.degree(), std::size_t{4});
    CHECK_EQ(trivial.orderString(), std::string("1"));
    CHECK(trivial.isTrivial());
    CHECK(trivial.contains(identityPermutation(4)));
    CHECK(!trivial.contains(Image{1, 0, 2, 3}));
    CHECK(trivial.strongGenerators().empty());
    CHECK_EQ(trivial.orbits().size(), std::size_t{4});
    CHECK_EQ(trivial.orbits()[0], (std::vector<Point>{0}));

    // Invalid insertion is transactional.
    const std::size_t beforeCount = trivial.originalGenerators().size();
    auto bad = trivial.addGenerator(Image{0, 0, 2, 3});
    CHECK(bad.status == GeneratorInsertionStatus::InvalidPermutation);
    CHECK(!bad.accepted());
    CHECK_EQ(trivial.orderString(), std::string("1"));
    CHECK_EQ(trivial.originalGenerators().size(), beforeCount);

    bool threw = false;
    try {
        (void)trivial.withGenerator(Image{0, 0, 2, 3});
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);

    // Identity is accepted as redundant; membership is exact.
    auto redundant = trivial.addGenerator(identityPermutation(4), GeneratorOrigin::manual("test"));
    CHECK(redundant.status == GeneratorInsertionStatus::AcceptedRedundant);
    CHECK(redundant.accepted());
    CHECK(!redundant.enlargesOrder());
    CHECK(redundant.generatorIndex.has_value());
    CHECK_EQ(trivial.orderString(), std::string("1"));
    CHECK_EQ(trivial.originalGenerators().size(), std::size_t{1});
    CHECK(trivial.originalGenerators()[0].redundant);

    // S3: order, orbits, membership, stabilizer, representative action, copy.
    PermutationGroup s3 = PermutationGroup::makeS3();
    CHECK_EQ(s3.degree(), std::size_t{3});
    CHECK_EQ(s3.orderString(), std::string("6"));
    CHECK(!s3.isTrivial());
    CHECK(s3.contains(Image{2, 0, 1}));
    bool invalidContainsThrew = false;
    try {
        (void)s3.contains(Image{0, 1, 3});
    } catch (const std::invalid_argument&) {
        invalidContainsThrew = true;
    }
    CHECK(invalidContainsThrew);
    CHECK_EQ(s3.orbits().size(), std::size_t{1});
    CHECK_EQ(s3.orbits()[0], (std::vector<Point>{0, 1, 2}));

    const auto rep = s3.representativeAction(0, 2);
    CHECK(rep.has_value());
    if (rep.has_value())
        CHECK_EQ((*rep)[0], Point{2});

    const PermutationGroup stab0 = s3.stabilizerOnPoint(0);
    CHECK_EQ(stab0.orderString(), std::string("2"));
    CHECK(stab0.contains(Image{0, 2, 1}));
    CHECK(!stab0.contains(Image{1, 0, 2}));
    CHECK_EQ(stab0.orbits().size(), std::size_t{2});

    PermutationGroup copied = s3;
    CHECK_EQ(copied.orderString(), std::string("6"));
    CHECK_EQ(copied.originalGenerators().size(), std::size_t{2});
    PermutationGroup assigned(1);
    assigned = copied;
    CHECK_EQ(assigned.orderString(), std::string("6"));
    CHECK(assigned.contains(Image{1, 2, 0}));

    // Transactional enlargement and redundant addition.
    const auto enlarged = s3.addGenerator(Image{0, 2, 1}, GeneratorOrigin::manual("second swap"));
    CHECK(enlarged.status == GeneratorInsertionStatus::AcceptedRedundant);
    CHECK_EQ(s3.originalGenerators().size(), std::size_t{3});

    PermutationGroup s2(3, {Image{1, 0, 2}});
    CHECK_EQ(s2.orderString(), std::string("2"));
    const auto prolong = s2.addGenerator(Image{0, 2, 1}, GeneratorOrigin::manual("other swap"));
    CHECK(prolong.status == GeneratorInsertionStatus::AcceptedEnlarging);
    CHECK_EQ(prolong.orderBefore, std::string("2"));
    CHECK_EQ(prolong.orderAfter, std::string("6"));
    CHECK_EQ(s2.orderString(), std::string("6"));

    // Automatic BSGS data exposed by Permutalib.
    const auto bsgs = s3.bsgsInfo();
    CHECK(bsgs.available);
    CHECK_EQ(bsgs.order, std::string("6"));
    CHECK(!bsgs.base.empty());
    CHECK(!bsgs.strongGenerators.empty());
    CHECK(!bsgs.levels.empty());
    if (!bsgs.levels.empty())
        CHECK_EQ(bsgs.levels.front().levelOrder, std::string("6"));

    // Degree 0 edge case.
    PermutationGroup zero(0);
    CHECK_EQ(zero.orderString(), std::string("1"));
    CHECK(zero.isTrivial());
    CHECK(zero.orbits().empty());
    const auto zeroBsgs = zero.bsgsInfo();
    CHECK(zeroBsgs.available);
    CHECK_EQ(zeroBsgs.order, std::string("1"));
    CHECK(zeroBsgs.levels.empty());

    // Trivial stabilizers preserve the ambient degree and all orbits.
    const PermutationGroup stabTrivial = trivial.stabilizerOnPoint(2);
    CHECK_EQ(stabTrivial.degree(), std::size_t{4});
    CHECK_EQ(stabTrivial.orderString(), std::string("1"));
    CHECK_EQ(stabTrivial.orbits().size(), std::size_t{4});
    bool stabOutOfRangeThrew = false;
    try {
        (void)trivial.stabilizerOnPoint(4);
    } catch (const std::out_of_range&) {
        stabOutOfRangeThrew = true;
    }
    CHECK(stabOutOfRangeThrew);

    // intransitive S2 on {0,1} inside S4 fixes 2 and 3.
    PermutationGroup s2On4(4, {Image{1, 0, 2, 3}});
    CHECK_EQ(s2On4.orbits().size(), std::size_t{3});
    CHECK(!s2On4.representativeAction(0, 2).has_value());
    const auto rep01 = s2On4.representativeAction(0, 1);
    CHECK(rep01.has_value());
    if (rep01.has_value())
        CHECK_EQ((*rep01)[0], Point{1});
    CHECK_EQ(s2On4.stabilizerOnPoint(2).orderString(), std::string("2"));
    CHECK_EQ(s2On4.stabilizerOnPoint(0).orderString(), std::string("1"));
    const auto withGen = s2On4.withGenerator(Image{0, 2, 1, 3});
    CHECK_EQ(withGen.orderString(), std::string("6"));
    CHECK_EQ(s2On4.orderString(), std::string("2")); // withGenerator does not mutate

    const auto trivialBsgs = trivial.bsgsInfo();
    CHECK(trivialBsgs.available);
    CHECK_EQ(trivialBsgs.order, std::string("1"));
    CHECK(trivialBsgs.strongGenerators.empty());
    CHECK(trivialBsgs.levels.empty());
}

void testLargeExactOrder()
{
    using namespace QuasiLab::Groups;

    // Symmetric group S_20 has order 20! which exceeds 64-bit. Build it from
    // adjacent transpositions; computations must stay exact and not enumerate.
    constexpr std::size_t n = 20;
    std::vector<Image> gens;
    for (std::size_t i = 0; i + 1 < n; ++i) {
        Image transposition = identityPermutation(n);
        std::swap(transposition[i], transposition[i + 1]);
        gens.push_back(std::move(transposition));
    }
    PermutationGroup s20(n, gens);
    mpz_class factorial = 1;
    for (unsigned long i = 2; i <= n; ++i)
        factorial *= i;
    CHECK_EQ(s20.orderString(), factorial.get_str());
    CHECK_EQ(s20.orbits().size(), std::size_t{1});
    CHECK_EQ(s20.orbits()[0].size(), n);
}

void testGraphAutomorphismAndSession()
{
    using QGraph = QuasiLab::Graph::Graph;
    using namespace QuasiLab::Groups;

    const QGraph c4 = QuasiLab::Graph::Generators::makeCycle(4);
    const Image rotation{1, 2, 3, 0}; // (0 1 2 3)
    const Image reflection{0, 3, 2, 1}; // (1 3)
    const Image notAuto{1, 0, 2, 3}; // swaps adjacent 0 and 1

    auto ok = verifyGraphAutomorphism(c4, rotation);
    CHECK(ok.valid);
    ok = verifyGraphAutomorphism(c4, reflection);
    CHECK(ok.valid);
    auto bad = verifyGraphAutomorphism(c4, notAuto);
    CHECK(!bad.valid);
    CHECK(!bad.reason.empty());
    bad = verifyGraphAutomorphism(c4, Image{0, 1, 2});
    CHECK(!bad.valid);

    QGraph colored = c4;
    colored.setColor(0, 7);
    const auto colorBad = verifyGraphAutomorphism(colored, rotation);
    CHECK(!colorBad.valid);
    CHECK(colorBad.reason.find("colour") != std::string::npos);

    GroupSession session;
    CHECK(!session.hasGroup());
    auto noGroupOutcome = session.addGeneratorText("(0 1)");
    CHECK(noGroupOutcome.status == GeneratorInsertionOutcomeStatus::NoActiveGroup);
    CHECK(session.graphVerificationState() == GraphVerificationState::NoActiveGroup);

    // Abstract mode (no active graph): generators accepted and clearly unverified.
    session.createGroup(4, "A4?");
    CHECK(session.graphVerificationState() == GraphVerificationState::NoActiveGraph);
    const auto abstractOutcome = session.addGeneratorText("(0 1)");
    CHECK(abstractOutcome.status == GeneratorInsertionOutcomeStatus::AcceptedEnlarging);
    CHECK(!abstractOutcome.graphValidated);
    CHECK(graphVerificationStateName(session.graphVerificationState()) != nullptr);

    // Active graph mode: exact automorphism check is mandatory. A group
    // created abstractly stays unverified when an active graph appears later.
    session.setActiveGraph(ActiveGraphInfo{
        .id = "c4",
        .name = "Cycle C4",
        .graph = &c4,
        .revision = 10,
    });
    CHECK(session.graphVerificationState() == GraphVerificationState::UnverifiedForActiveGraph);

    session.createGroup(4, "C4");
    CHECK(session.graphVerificationState() == GraphVerificationState::VerifiedSubgroupOfActiveGraph);
    const auto rotOutcome = session.addGenerator(rotation, GeneratorOrigin::manual("rotation"));
    CHECK(rotOutcome.status == GeneratorInsertionOutcomeStatus::AcceptedEnlarging);
    CHECK(rotOutcome.graphValidated);
    CHECK_EQ(rotOutcome.orderBefore, std::string("1"));
    CHECK_EQ(rotOutcome.orderAfter, std::string("4"));
    CHECK(session.graphVerificationState() == GraphVerificationState::VerifiedSubgroupOfActiveGraph);

    const auto redundant = session.addGenerator(rotation, GeneratorOrigin::manual("again"));
    CHECK(redundant.status == GeneratorInsertionOutcomeStatus::AcceptedRedundant);
    CHECK_EQ(session.group().orderString(), std::string("4"));

    const std::size_t genCountBefore = session.group().originalGenerators().size();
    const auto rejected = session.addGenerator(notAuto, GeneratorOrigin::manual("not automorphism"));
    CHECK(rejected.status == GeneratorInsertionOutcomeStatus::NotGraphAutomorphism);
    CHECK(!rejected.accepted());
    CHECK_EQ(session.group().orderString(), std::string("4"));
    CHECK_EQ(session.group().originalGenerators().size(), genCountBefore);
    CHECK(session.graphVerificationState() == GraphVerificationState::VerifiedSubgroupOfActiveGraph);

    const auto invalid = session.addGeneratorText("(0 4)");
    CHECK(invalid.status == GeneratorInsertionOutcomeStatus::InvalidPermutation);
    CHECK_EQ(session.group().orderString(), std::string("4"));

    // Future verified-generator submission path uses the same interface.
    const auto verified = session.addVerifiedGenerator(
        reflection,
        GeneratorOrigin::verifiedGraphAutomorphism("c4", "Cycle C4", 10));
    CHECK(verified.status == GeneratorInsertionOutcomeStatus::AcceptedEnlarging);
    CHECK_EQ(session.group().orderString(), std::string("8"));

    // Graph change invalidates graph-specific verification.
    session.setActiveGraph(ActiveGraphInfo{
        .id = "c4",
        .name = "Cycle C4 (changed colors)",
        .graph = &colored,
        .revision = 11,
    });
    CHECK(session.graphVerificationState() == GraphVerificationState::InvalidatedByGraphChange);
    const auto& records = session.group().originalGenerators();
    CHECK(!records.empty());
    if (!records.empty()) {
        CHECK(!session.isGeneratorVerifiedForActiveGraph(records.front()));
        CHECK(!session.isGeneratorVerifiedForActiveGraph(records.back()));
    }
    // A new generator on the changed graph is itself checked and recorded with
    // the new revision, while the group's earlier claim remains invalidated
    // until re-created/re-verified.
    const auto newRevisionGen = session.addGenerator(identityPermutation(4),
                                                     GeneratorOrigin::manual("identity"));
    CHECK(newRevisionGen.status == GeneratorInsertionOutcomeStatus::AcceptedRedundant);
    CHECK(newRevisionGen.graphValidated);
    CHECK(session.group().originalGenerators().back().origin.graphRevision == 11);
    CHECK(session.graphVerificationState() == GraphVerificationState::InvalidatedByGraphChange);

    // Degree mismatch with active graph is unverified.
    session.createGroup(3, "S3 smaller");
    CHECK(session.graphVerificationState() == GraphVerificationState::UnverifiedForActiveGraph);
    const auto wrongDegree = session.addGenerator(Image{1, 0, 2}, GeneratorOrigin::manual("swap"));
    CHECK(wrongDegree.status == GeneratorInsertionOutcomeStatus::NotGraphAutomorphism);
}

void testStabilizersAndManualChain()
{
    using namespace QuasiLab::Groups;

    GroupSession session;
    session.createGroup(3, "S3");
    CHECK(session.addGeneratorText("(0 1)").status == GeneratorInsertionOutcomeStatus::AcceptedEnlarging);
    CHECK(session.addGeneratorText("(1 2)").status == GeneratorInsertionOutcomeStatus::AcceptedEnlarging);
    CHECK_EQ(session.group().orderString(), std::string("6"));

    std::string error;
    const auto stab = session.pointStabilizer(0, &error);
    CHECK(stab.has_value());
    if (stab.has_value()) {
        CHECK_EQ(stab->point, Point{0});
        CHECK_EQ(stab->order, std::string("6"));
        CHECK_EQ(stab->orbitSize, std::size_t{3});
        CHECK_EQ(stab->stabilizerOrder, std::string("2"));
        CHECK_EQ(stab->orbitStabilizerIdentity, std::string("6 = 3 * 2"));
        CHECK(stab->orbitStabilizerHolds);
        CHECK(!stab->trivial);
        CHECK(!stab->stabilizerOrbits.empty());
    }
    CHECK(!session.pointStabilizer(3, &error).has_value());
    CHECK(!error.empty());

    // Manual base [0, 1] is a base for S3 with orbit-stabilizer at every level.
    CHECK(session.addBasePoint(0, &error));
    CHECK(session.addBasePoint(1, &error));
    CHECK(!session.addBasePoint(1, &error)); // duplicate rejected
    CHECK(!session.addBasePoint(3, &error)); // out of range rejected
    CHECK(session.manualChainIsBase());
    {
        const auto chain = session.manualChain();
        CHECK_EQ(chain.size(), std::size_t{3});
        if (chain.size() == 3) {
            CHECK_EQ(chain[0].order, std::string("6"));
            CHECK_EQ(chain[1].order, std::string("2"));
            CHECK_EQ(chain[2].order, std::string("1"));
            CHECK_EQ(chain[1].orbitSize, std::size_t{3});
            CHECK_EQ(chain[1].orbitStabilizerIdentity, std::string("6 = 3 * 2"));
            CHECK(chain[1].orbitStabilizerHolds);
            CHECK_EQ(chain[2].orbitSize, std::size_t{2});
            CHECK_EQ(chain[2].orbitStabilizerIdentity, std::string("2 = 2 * 1"));
            CHECK(chain[2].orbitStabilizerHolds);
            CHECK(chain[2].trivial);
        }
    }

    CHECK(session.removeLastBasePoint(&error));
    CHECK(!session.manualChainIsBase());
    {
        const auto chain = session.manualChain();
        CHECK_EQ(chain.size(), std::size_t{2});
        if (chain.size() == 2)
            CHECK(!chain.back().trivial);
    }
    CHECK(session.removeLastBasePoint(&error));
    CHECK(!session.removeLastBasePoint(&error));
    session.clearManualBase();
    CHECK(session.manualBase().empty());

    const auto bsgs = session.bsgsInfo();
    CHECK(bsgs.available);
    CHECK_EQ(bsgs.order, std::string("6"));
    CHECK(!bsgs.levels.empty());
    if (!bsgs.levels.empty()) {
        mpz_class orbitProduct = 1;
        for (const auto& level : bsgs.levels)
            orbitProduct *= static_cast<unsigned long>(level.orbit.size());
        CHECK_EQ(orbitProduct.get_str(), std::string("6"));
        CHECK_EQ(bsgs.levels.front().levelOrder, std::string("6"));
    }
}

} // namespace

int main()
{
    try {
        testPermutationBasics();
        testCycleNotation();
        testPermutationGroupCore();
        testLargeExactOrder();
        testGraphAutomorphismAndSession();
        testStabilizersAndManualChain();
    } catch (const std::exception& ex) {
        std::cerr << "Unhandled exception in tests: " << ex.what() << '\n';
        return 2;
    }

    if (g_failures != 0) {
        std::cerr << g_failures << " of " << g_checks << " checks failed.\n";
        return 1;
    }
    std::cout << "All " << g_checks << " checks passed.\n";
    return 0;
}
