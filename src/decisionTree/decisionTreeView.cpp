#include <decisionTreeView.hpp>

#include <cinttypes>
#include <exception>
#include <imgui.h>
#include <raylib.h>

namespace decision_tree {
namespace {
constexpr auto fileName = "Play_Voley_50_samples.csv";
constexpr ImGuiTableFlags tableFlags = ImGuiTableFlags_BordersInner | ImGuiTableFlags_RowBg
    | ImGuiTableFlags_SizingStretchSame;

const char* playLabel(bool play) { return play ? "Yes" : "No"; }

void printMetric(std::optional<double> value) {
    if (value) ImGui::Text("%.1f%%", *value * 100.0);
    else ImGui::TextDisabled("N/A");
}

void printBranch(ClassCounts counts) {
    ImGui::Text("%zu, %.4f", counts.total(), gini(counts));
    ImGui::SetItemTooltip("%zu Yes / %zu No\nGini = 1 - (%zu/%zu)^2 - (%zu/%zu)^2",
        counts.yes, counts.no, counts.yes, counts.total(), counts.no, counts.total());
}

void matrixRow(const char* label, std::size_t predictedYes, std::size_t predictedNo) {
    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    ImGui::TextUnformatted(label);
    ImGui::TableSetColumnIndex(1);
    ImGui::Text("%zu", predictedYes);
    ImGui::TableSetColumnIndex(2);
    ImGui::Text("%zu", predictedNo);
}
} // namespace

void DecisionTreeView::train() {
    try {
        experiment = runExperiment(samples, seed);
        activeSeed = seed;
        selectedNode = 0;
        if (prediction) prediction = experiment->tree.predict(input);
        error.clear();
    } catch (const std::exception& exception) {
        error = exception.what();
    }
}

void DecisionTreeView::draw() {
    if (!initialized) {
        initialized = true;
        try {
            const auto path = std::filesystem::path(GetApplicationDirectory())
                / "data" / "decision tree" / fileName;
            samples = loadWeather(path);
            datasetAnalysis = analyzeSplits(samples);
            train();
        } catch (const std::exception& exception) {
            error = exception.what();
        }
    }
    ImGui::PushID("DecisionTree");
    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(8, 5));
    ImGui::TextUnformatted("Play volleyball outdoors?");
    if (!error.empty()) {
        ImGui::TextWrapped("%s", error.c_str());
        if (ImGui::Button("Retry CSV load")) initialized = false;
    }
    if (experiment) {
        ImGui::TextDisabled("%s  |  %zu training  /  %zu validation",
            fileName, experiment->tree.nodes().front().analysis.counts.total(), experiment->validation.size());
        if (ImGui::BeginTabBar("DecisionTreeTabs")) {
            if (ImGui::BeginTabItem("Tree")) {
                drawTree();
                ImGui::EndTabItem();
            }
            const auto giniFlags = showGini ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None;
            showGini = false;
            if (ImGui::BeginTabItem("Gini", nullptr, giniFlags)) {
                drawGini();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Predict")) {
                drawPredict();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Evaluation")) {
                drawEvaluation();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Dataset")) {
                drawDataset();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
    }
    ImGui::PopStyleVar();
    ImGui::PopID();
}

void DecisionTreeView::drawGini() {
    const auto& nodes = experiment->tree.nodes();
    std::string scope = "Full dataset";
    if (selectedNode) scope = *selectedNode == 0 ? "Training root" : "Training node " + std::to_string(*selectedNode + 1);
    ImGui::SetNextItemWidth(190);
    if (ImGui::BeginCombo("Samples", scope.c_str())) {
        if (ImGui::Selectable("Full dataset", !selectedNode)) selectedNode.reset();
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            const auto label = i == 0 ? "Training root" : "Training node " + std::to_string(i + 1);
            if (ImGui::Selectable(label.c_str(), selectedNode == i)) selectedNode = i;
        }
        ImGui::EndCombo();
    }
    const auto& analysis = selectedNode ? nodes[*selectedNode].analysis : datasetAnalysis;
    const auto counts = analysis.counts;
    ImGui::TextWrapped("Gini = 1 - (%zu/%zu)^2 - (%zu/%zu)^2 = %.6f",
        counts.yes, counts.total(), counts.no, counts.total(), gini(counts));

    if (!analysis.best) {
        ImGui::TextWrapped(counts.yes == 0 || counts.no == 0
            ? "Pure leaf. All records have the same label."
            : "Leaf: no weather attribute can separate these records. Prediction uses the majority label.");
        return;
    }
    const auto& best = analysis.candidates[*analysis.best];
    ImGui::TextWrapped("Highest gain: %s in {%s}  (%.6f)",
        features[best.feature].name.data(), best.values().c_str(), best.gain);
    ImGui::TextWrapped("Weighted Gini uses each branch's share of samples. Gain is the reduction from parent Gini.");
    if (ImGui::BeginTable("GiniCandidates", 5, tableFlags)) {
        ImGui::TableSetupColumn("Binary test", ImGuiTableColumnFlags_WidthStretch, 1.7f);
        ImGui::TableSetupColumn("True (n, Gini)");
        ImGui::TableSetupColumn("False (n, Gini)");
        ImGui::TableSetupColumn("Weighted Gini");
        ImGui::TableSetupColumn("Gain");
        ImGui::TableHeadersRow();
        for (std::size_t i = 0; i < analysis.candidates.size(); ++i) {
            const auto& split = analysis.candidates[i];
            ImGui::TableNextRow();
            if (i == *analysis.best) ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0,
                ImGui::GetColorU32(ImGuiCol_Header));
            ImGui::TableSetColumnIndex(0);
            ImGui::TextWrapped("%s = %s", features[split.feature].name.data(), split.values().c_str());
            ImGui::TableSetColumnIndex(1);
            printBranch(split.match);
            ImGui::TableSetColumnIndex(2);
            printBranch(split.other);
            ImGui::TableSetColumnIndex(3);
            ImGui::Text("%.6f", split.weightedGini);
            ImGui::TableSetColumnIndex(4);
            ImGui::Text("%.6f", split.gain);
        }
        ImGui::EndTable();
    }
}

void DecisionTreeView::drawPredict() {
    ImGui::SeparatorText("Weather");
    ImGui::TextWrapped("Edit the categories or load one of the three manual examples.");
    constexpr std::array<Weather, 3> examples{{{1, 2, 1, 0}, {0, 0, 0, 0}, {2, 2, 0, 1}}};
    if (ImGui::Button("Overcast / weak")) {
        input = examples[0];
        prediction = experiment->tree.predict(input);
    }
    ImGui::SameLine();
    if (ImGui::Button("Sunny / humid")) {
        input = examples[1];
        prediction = experiment->tree.predict(input);
    }
    ImGui::SameLine();
    if (ImGui::Button("Rain / strong")) {
        input = examples[2];
        prediction = experiment->tree.predict(input);
    }

    for (std::size_t i = 0; i < features.size(); ++i) {
        const auto& feature = features[i];
        ImGui::SetNextItemWidth(180);
        if (ImGui::BeginCombo(feature.name.data(), feature.categories[input[i]].data())) {
            for (std::size_t category = 0; category < feature.categories.size(); ++category) {
                if (ImGui::Selectable(feature.categories[category].data(), category == input[i])) {
                    input[i] = category;
                    prediction.reset();
                }
            }
            ImGui::EndCombo();
        }
    }

    if (ImGui::Button("Predict")) prediction = experiment->tree.predict(input);
    if (!prediction) return;
    ImGui::SeparatorText("Prediction path");
    const auto& nodes = experiment->tree.nodes();
    for (const auto index : prediction->path) {
        if (const auto* split = nodes[index].split()) {
            ImGui::BulletText("%s = %s? %s", features[split->feature].name.data(),
                split->values().c_str(), split->matches(input) ? "True" : "False");
        }
    }
    ImGui::Text("PlayVoley = %s", playLabel(prediction->play));
    ImGui::TextDisabled("The Tree tab highlights this path.");
}

void DecisionTreeView::drawEvaluation() {
    ImGui::SetNextItemWidth(110);
    ImGui::InputScalar("Seed", ImGuiDataType_U32, &seed);
    ImGui::SameLine();
    if (ImGui::Button("Resplit and train")) train();

    const auto& result = *experiment;
    ImGui::TextWrapped("Held-out validation (seed %" PRIu32 "). Baseline predicts %s, the training-set majority.",
        activeSeed, playLabel(result.baselinePlay));
    ImGui::SeparatorText("Confusion matrix");
    const auto& model = result.model;
    if (ImGui::BeginTable("ConfusionMatrix", 3, tableFlags)) {
        ImGui::TableSetupColumn("Actual class");
        ImGui::TableSetupColumn("Predicted Yes");
        ImGui::TableSetupColumn("Predicted No");
        ImGui::TableHeadersRow();
        matrixRow("Yes", model.truePositive, model.falseNegative);
        matrixRow("No", model.falsePositive, model.trueNegative);
        ImGui::EndTable();
    }

    if (ImGui::BeginTable("Metrics", 3, tableFlags)) {
        ImGui::TableSetupColumn("Metric (Yes is positive)", ImGuiTableColumnFlags_WidthStretch, 1.6f);
        ImGui::TableSetupColumn("Decision tree");
        ImGui::TableSetupColumn("Baseline");
        ImGui::TableHeadersRow();
        const auto row = [](const char* label, std::optional<double> score, std::optional<double> baseline) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(label);
            ImGui::TableSetColumnIndex(1);
            printMetric(score);
            ImGui::TableSetColumnIndex(2);
            printMetric(baseline);
        };
        row("Accuracy", model.accuracy(), result.baseline.accuracy());
        row("Precision (PPV)", model.precision(), result.baseline.precision());
        row("Sensitivity", model.sensitivity(), result.baseline.sensitivity());
        row("Specificity", model.specificity(), result.baseline.specificity());
        ImGui::EndTable();
    }

    ImGui::SeparatorText("Validation predictions");
    if (ImGui::BeginTable("ValidationRecords", 4, tableFlags)) {
        ImGui::TableSetupColumn("CSV record");
        ImGui::TableSetupColumn("Actual");
        ImGui::TableSetupColumn("Predicted");
        ImGui::TableSetupColumn("Result");
        ImGui::TableHeadersRow();
        for (const auto& test : result.validation) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::Text("%zu", test.sample.record);
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(playLabel(test.sample.play));
            ImGui::TableSetColumnIndex(2);
            ImGui::TextUnformatted(playLabel(test.predicted));
            ImGui::TableSetColumnIndex(3);
            ImGui::TextUnformatted(test.sample.play == test.predicted ? "Correct" : "Incorrect");
        }
        ImGui::EndTable();
    }
}

void DecisionTreeView::drawDataset() const {
    const auto counts = datasetAnalysis.counts;
    ImGui::TextWrapped("%zu Yes / %zu No   |   Full-dataset Gini %.6f", counts.yes, counts.no, gini(counts));
    const auto columns = static_cast<int>(features.size()) + 2;
    if (ImGui::BeginTable("WeatherRecords", columns, tableFlags | ImGuiTableFlags_ScrollY, ImVec2(0, -1))) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("Record");
        for (const auto& feature : features) ImGui::TableSetupColumn(feature.name.data());
        ImGui::TableSetupColumn(targetName.data());
        ImGui::TableHeadersRow();
        for (const auto& sample : samples) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::Text("%zu", sample.record);
            for (std::size_t i = 0; i < features.size(); ++i) {
                ImGui::TableSetColumnIndex(static_cast<int>(i) + 1);
                ImGui::TextUnformatted(features[i].categories[sample.weather[i]].data());
            }
            ImGui::TableSetColumnIndex(columns - 1);
            ImGui::TextUnformatted(playLabel(sample.play));
        }
        ImGui::EndTable();
    }
}
} // namespace decision_tree
