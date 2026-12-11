#include <decisionTree.hpp>

#include <algorithm>
#include <csv.hpp>
#include <fstream>
#include <stdexcept>

namespace decision_tree {
std::vector<Sample> loadWeather(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("Could not open " + path.string());

    csv::CSVFormat format;
    format.delimiter(',').header_row(0).trim({' ', '\t'})
        .variable_columns(csv::VariableColumnPolicy::THROW);
    csv::CSVReader reader(file, format);

    // Resolve the header by name, so reordering columns preserves their meaning.
    const auto columns = reader.get_col_names();
    if (columns.size() != features.size() + 1)
        throw std::runtime_error("Expected four weather columns and PlayVoley.");
    const auto columnIndex = [&columns](std::string_view name) {
        const auto it = std::ranges::find(columns, name);
        if (it == columns.end())
            throw std::runtime_error("Missing CSV column: " + std::string(name));
        return static_cast<std::size_t>(it - columns.begin());
    };
    std::array<std::size_t, features.size()> featureColumns{};
    for (std::size_t i = 0; i < features.size(); ++i)
        featureColumns[i] = columnIndex(features[i].name);
    const auto target = columnIndex(targetName);

    std::vector<Sample> samples;
    for (const auto& row : reader) {
        Sample sample{};
        sample.record = samples.size() + 1;
        for (std::size_t i = 0; i < features.size(); ++i) {
            const auto value = row[featureColumns[i]].get<std::string>();
            const auto categories = features[i].categories;
            const auto category = std::ranges::find(categories, value);
            if (category == categories.end()) {
                throw std::runtime_error("Record " + std::to_string(sample.record) + ": invalid "
                    + std::string(features[i].name) + " category '" + value + "'.");
            }
            sample.weather[i] = static_cast<std::size_t>(category - categories.begin());
        }
        const auto label = row[target].get<std::string>();
        if (label != "Yes" && label != "No") {
            throw std::runtime_error("Record " + std::to_string(sample.record)
                + ": PlayVoley must be Yes or No.");
        }
        sample.play = label == "Yes";
        samples.push_back(sample);
    }
    if (samples.empty()) throw std::runtime_error("CSV contains no weather records.");
    return samples;
}
} // namespace decision_tree
