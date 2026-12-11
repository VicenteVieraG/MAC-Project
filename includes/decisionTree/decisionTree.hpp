#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace decision_tree {
struct Feature {
    std::string_view name;
    std::span<const std::string_view> categories;
};

inline constexpr std::string_view outlooks[]{"Sunny", "Overcast", "Rain"};
inline constexpr std::string_view temperatures[]{"Cool", "Mild", "Hot"};
inline constexpr std::string_view humidities[]{"High", "Normal"};
inline constexpr std::string_view winds[]{"Weak", "Strong"};
inline constexpr std::array features{
    Feature{"Outlook", outlooks}, Feature{"Temperature", temperatures},
    Feature{"Humidity", humidities}, Feature{"Wind", winds}
};
inline constexpr std::string_view targetName = "PlayVoley";
inline constexpr std::uint32_t defaultSeed = 42;

using Weather = std::array<std::size_t, features.size()>;

struct Sample {
    Weather weather;
    bool play;
    std::size_t record; // One-based data record, excluding the header.
};

std::vector<Sample> loadWeather(const std::filesystem::path& path);

struct ClassCounts {
    std::size_t yes = 0;
    std::size_t no = 0;

    std::size_t total() const { return yes + no; }
    bool majority() const { return yes >= no; }
    void add(bool play);
};

ClassCounts countClasses(std::span<const Sample> samples);
double gini(ClassCounts counts);

struct Split {
    std::size_t feature;
    unsigned categories;
    ClassCounts match;
    ClassCounts other;
    double weightedGini;
    double gain;

    bool matches(const Weather& weather) const;
    std::string values() const;
};

struct SplitAnalysis {
    ClassCounts counts;
    std::vector<Split> candidates;
    std::optional<std::size_t> best;
};

SplitAnalysis analyzeSplits(std::span<const Sample> samples);

struct Node {
    SplitAnalysis analysis;
    std::size_t matchChild = 0;
    std::size_t otherChild = 0;

    const Split* split() const;
};

struct Prediction {
    bool play;
    std::vector<std::size_t> path;
};

class Tree {
public:
    explicit Tree(std::span<const Sample> samples);

    Prediction predict(const Weather& weather) const;
    const std::vector<Node>& nodes() const { return nodes_; }

private:
    std::size_t grow(std::span<const Sample> samples);
    std::vector<Node> nodes_;
};

struct ConfusionMatrix {
    std::size_t truePositive = 0;
    std::size_t trueNegative = 0;
    std::size_t falsePositive = 0;
    std::size_t falseNegative = 0;

    void add(bool actual, bool predicted);
    std::optional<double> accuracy() const;
    std::optional<double> precision() const;
    std::optional<double> sensitivity() const;
    std::optional<double> specificity() const;
};

struct ValidationPrediction {
    Sample sample;
    bool predicted;
};

struct Experiment {
    Tree tree;
    std::vector<ValidationPrediction> validation;
    ConfusionMatrix model;
    ConfusionMatrix baseline;
    bool baselinePlay;
};

Experiment runExperiment(std::span<const Sample> samples, std::uint32_t seed);
} // namespace decision_tree
