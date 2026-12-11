#pragma once

#include <decisionTree.hpp>

namespace decision_tree {
class DecisionTreeView {
public:
    void draw();

private:
    void train();
    void drawTree();
    void drawGini();
    void drawPredict();
    void drawEvaluation();
    void drawDataset() const;

    std::vector<Sample> samples;
    SplitAnalysis datasetAnalysis{};
    std::optional<Experiment> experiment;
    std::optional<Prediction> prediction;
    Weather input{};
    std::uint32_t seed = defaultSeed;
    std::uint32_t activeSeed = defaultSeed;
    std::optional<std::size_t> selectedNode = 0;
    bool showGini = false;
    bool initialized = false;
    std::string error;
};
} // namespace decision_tree
