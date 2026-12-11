#include <decisionTree.hpp>

#include <algorithm>
#include <array>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <set>

using namespace decision_tree;
using Catch::Approx;

namespace {
std::vector<Sample> dataset() {
    return loadWeather(std::filesystem::path(DECISION_TREE_DATA_DIR) / "Play_Voley_50_samples.csv");
}
}

TEST_CASE("Weather CSV global Gini and categorical candidates match hand calculations", "[decision-tree]") {
    const auto samples = dataset();
    REQUIRE(samples.size() == 50);
    REQUIRE(samples.front().weather == Weather{0, 0, 0, 0});
    REQUIRE_FALSE(samples.front().play);
    const auto analysis = analyzeSplits(samples);
    REQUIRE(analysis.counts.yes == 35);
    REQUIRE(analysis.counts.no == 15);
    REQUIRE(gini(analysis.counts) == Approx(0.42));
    REQUIRE(analysis.candidates.size() == 8);
    REQUIRE(analysis.best);
    const auto& best = analysis.candidates[*analysis.best];
    REQUIRE(features[best.feature].name == "Outlook");
    REQUIRE(best.values() == "Overcast");
    REQUIRE(best.match.yes == 20);
    REQUIRE(best.match.no == 0);
    REQUIRE(best.other.yes == 15);
    REQUIRE(best.other.no == 15);
    REQUIRE(best.weightedGini == Approx(0.30));
    REQUIRE(best.gain == Approx(0.12));
}

TEST_CASE("Seeded weather validation and manual paths reproduce the report", "[decision-tree]") {
    const auto samples = dataset();
    const auto result = runExperiment(samples, defaultSeed);
    const auto& nodes = result.tree.nodes();
    REQUIRE(nodes.size() == 13);
    REQUIRE(nodes.front().analysis.counts.total() == 40);
    REQUIRE(nodes.front().split()->values() == "Overcast");
    REQUIRE(result.validation.size() == 10);
    std::set<std::size_t> records;
    for (const auto& test : result.validation) REQUIRE(records.insert(test.sample.record).second);
    REQUIRE(records == std::set<std::size_t>{1, 7, 9, 11, 25, 30, 31, 33, 35, 36});
    REQUIRE(result.model.truePositive == 5);
    REQUIRE(result.model.trueNegative == 3);
    REQUIRE(result.model.falsePositive == 1);
    REQUIRE(result.model.falseNegative == 1);
    REQUIRE(result.model.accuracy() == Approx(0.8));
    REQUIRE(result.model.precision() == Approx(5.0 / 6.0));
    REQUIRE(result.model.sensitivity() == Approx(5.0 / 6.0));
    REQUIRE(result.model.specificity() == Approx(0.75));
    REQUIRE(result.baseline.accuracy() == Approx(0.6));

    const auto overcast = result.tree.predict({1, 2, 1, 0});
    const auto sunny = result.tree.predict({0, 0, 0, 0});
    const auto rain = result.tree.predict({2, 2, 0, 1});
    REQUIRE(overcast.play);
    REQUIRE(overcast.path == std::vector<std::size_t>{0, 1});
    REQUIRE(sunny.play);
    REQUIRE(sunny.path == std::vector<std::size_t>{0, 2, 3, 7});
    REQUIRE_FALSE(rain.play);
    REQUIRE(rain.path == std::vector<std::size_t>{0, 2, 8, 12});
}

TEST_CASE("Tree can learn after a zero-gain split and terminates on conflicting labels", "[decision-tree]") {
    constexpr std::array<Sample, 4> xorSamples{{
        {{0, 0, 0, 0}, false, 1}, {{0, 0, 0, 1}, true, 2},
        {{0, 0, 1, 0}, true, 3}, {{0, 0, 1, 1}, false, 4}
    }};
    const Tree xorTree(xorSamples);
    REQUIRE(xorTree.nodes().front().split());
    REQUIRE(xorTree.nodes().front().split()->gain == Approx(0));
    for (const auto& sample : xorSamples) REQUIRE(xorTree.predict(sample.weather).play == sample.play);

    const std::array<Sample, 2> conflicts{{xorSamples.front(), {xorSamples.front().weather, true, 2}}};
    const Tree majorityTree(conflicts);
    REQUIRE(majorityTree.nodes().size() == 1);
    REQUIRE(majorityTree.predict(conflicts.front().weather).play);
}

TEST_CASE("Metrics with no applicable examples are undefined", "[decision-tree]") {
    ConfusionMatrix result;
    result.add(true, false);
    REQUIRE_FALSE(result.precision().has_value());
    REQUIRE_FALSE(result.specificity().has_value());
    REQUIRE(result.sensitivity() == Approx(0.0));
}
