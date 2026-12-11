#include <decisionTree.hpp>

#include <algorithm>
#include <bit>
#include <random>
#include <stdexcept>

namespace decision_tree {
namespace {
constexpr double gainTolerance = 1e-12;

void validateWeather(const Weather& weather) {
    for (std::size_t i = 0; i < features.size(); ++i) {
        if (weather[i] >= features[i].categories.size())
            throw std::invalid_argument("Invalid category index for " + std::string(features[i].name));
    }
}

std::optional<double> ratio(std::size_t numerator, std::size_t denominator) {
    if (denominator == 0) return std::nullopt;
    return static_cast<double>(numerator) / static_cast<double>(denominator);
}
} // namespace

void ClassCounts::add(bool play) {
    ++(play ? yes : no);
}

ClassCounts countClasses(std::span<const Sample> samples) {
    ClassCounts counts;
    for (const auto& sample : samples) counts.add(sample.play);
    return counts;
}

double gini(ClassCounts counts) {
    if (counts.total() == 0) return 0.0;
    const auto total = static_cast<double>(counts.total());
    const auto yes = static_cast<double>(counts.yes) / total;
    const auto no = static_cast<double>(counts.no) / total;
    return 1.0 - (yes * yes + no * no);
}

bool Split::matches(const Weather& weather) const {
    return (categories & (1u << weather[feature])) != 0;
}

std::string Split::values() const {
    std::string result;
    const auto names = features[feature].categories;
    for (std::size_t i = 0; i < names.size(); ++i) {
        if ((categories & (1u << i)) == 0) continue;
        if (!result.empty()) result += ", ";
        result += names[i];
    }
    return result;
}

SplitAnalysis analyzeSplits(std::span<const Sample> samples) {
    for (const auto& sample : samples) validateWeather(sample.weather);

    SplitAnalysis analysis{countClasses(samples), {}, std::nullopt};
    const double parentGini = gini(analysis.counts);
    const double total = static_cast<double>(analysis.counts.total());

    for (std::size_t feature = 0; feature < features.size(); ++feature) {
        unsigned observed = 0;
        for (const auto& sample : samples) observed |= 1u << sample.weather[feature];

        const unsigned limit = 1u << features[feature].categories.size();
        for (unsigned mask = 1; mask < limit; ++mask) {
            if ((mask & observed) != mask || mask == observed) continue;
            const unsigned complement = observed ^ mask;
            // Score each unordered partition once, with the smaller subset on the match branch.
            const auto size = std::popcount(mask);
            const auto otherSize = std::popcount(complement);
            if (size > otherSize || (size == otherSize && mask > complement)) continue;

            Split candidate{feature, mask, {}, {}, 0.0, 0.0};
            for (const auto& sample : samples)
                (candidate.matches(sample.weather) ? candidate.match : candidate.other).add(sample.play);

            const auto weight = static_cast<double>(candidate.match.total()) / total;
            candidate.weightedGini = weight * gini(candidate.match) + (1.0 - weight) * gini(candidate.other);
            candidate.gain = parentGini - candidate.weightedGini;
            if (!analysis.best || candidate.gain > analysis.candidates[*analysis.best].gain + gainTolerance)
                analysis.best = analysis.candidates.size();
            analysis.candidates.push_back(candidate);
        }
    }
    return analysis;
}

const Split* Node::split() const {
    return analysis.best ? &analysis.candidates[*analysis.best] : nullptr;
}

Tree::Tree(std::span<const Sample> samples) {
    if (samples.empty()) throw std::invalid_argument("A tree needs at least one training record.");
    for (const auto& sample : samples) validateWeather(sample.weather);
    grow(samples);
}

std::size_t Tree::grow(std::span<const Sample> samples) {
    const auto index = nodes_.size();
    const auto counts = countClasses(samples);
    // Pure nodes are terminal even when their weather categories still vary.
    if (counts.yes == 0 || counts.no == 0) {
        nodes_.push_back({{counts, {}, std::nullopt}});
        return index;
    }

    nodes_.push_back({analyzeSplits(samples)});
    const Split* split = nodes_[index].split();
    // With identical features and conflicting labels, use the node majority.
    if (!split) return index;

    std::vector<Sample> matches;
    std::vector<Sample> others;
    for (const auto& sample : samples)
        (split->matches(sample.weather) ? matches : others).push_back(sample);

    // A zero-gain split can expose informative splits one level deeper (e.g. XOR).
    const auto match = grow(matches);
    const auto other = grow(others);
    nodes_[index].matchChild = match;
    nodes_[index].otherChild = other;
    return index;
}

Prediction Tree::predict(const Weather& weather) const {
    validateWeather(weather);
    Prediction result{};
    std::size_t index = 0;
    while (true) {
        result.path.push_back(index);
        const auto& node = nodes_[index];
        const Split* split = node.split();
        if (!split) {
            result.play = node.analysis.counts.majority();
            return result;
        }
        index = split->matches(weather) ? node.matchChild : node.otherChild;
    }
}

void ConfusionMatrix::add(bool actual, bool predicted) {
    if (actual) ++(predicted ? truePositive : falseNegative);
    else ++(predicted ? falsePositive : trueNegative);
}

std::optional<double> ConfusionMatrix::accuracy() const {
    return ratio(truePositive + trueNegative, truePositive + trueNegative + falsePositive + falseNegative);
}

std::optional<double> ConfusionMatrix::precision() const {
    return ratio(truePositive, truePositive + falsePositive);
}

std::optional<double> ConfusionMatrix::sensitivity() const {
    return ratio(truePositive, truePositive + falseNegative);
}

std::optional<double> ConfusionMatrix::specificity() const {
    return ratio(trueNegative, trueNegative + falsePositive);
}

Experiment runExperiment(std::span<const Sample> samples, std::uint32_t seed) {
    if (samples.size() < 2) throw std::invalid_argument("Validation needs at least two records.");
    std::mt19937 generator(seed);
    const std::uint64_t range = std::uint64_t{generator.max()} + 1;
    if (samples.size() > range) throw std::invalid_argument("Too many records to shuffle.");
    std::vector<Sample> shuffled(samples.begin(), samples.end());
    // Fisher–Yates with rejection sampling keeps the seed portable across standard libraries.
    for (std::size_t remaining = shuffled.size(); remaining > 1; --remaining) {
        const auto limit = range - range % remaining;
        std::uint64_t index;
        do { index = generator(); } while (index >= limit);
        std::swap(shuffled[remaining - 1], shuffled[index % remaining]);
    }
    const auto validationSize = std::max<std::size_t>(1, samples.size() / 5);
    const std::span<const Sample> partition(shuffled);
    const auto training = partition.subspan(validationSize);
    Experiment experiment{Tree(training), {}, {}, {}, countClasses(training).majority()};
    experiment.validation.reserve(validationSize);
    for (const auto& sample : partition.first(validationSize)) {
        const bool predicted = experiment.tree.predict(sample.weather).play;
        experiment.validation.push_back({sample, predicted});
        experiment.model.add(sample.play, predicted);
        experiment.baseline.add(sample.play, experiment.baselinePlay);
    }
    return experiment;
}
} // namespace decision_tree
