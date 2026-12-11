#include <decisionTreeView.hpp>

#include <algorithm>
#include <cstdio>
#include <imgui.h>

namespace decision_tree {
namespace {
struct GridPosition {
    float column = 0;
    int depth = 0;
};

// Leaves occupy consecutive columns. Each internal node is centered over its children.
float positionTree(const std::vector<Node>& nodes, std::vector<GridPosition>& positions,
    std::size_t index, int depth, int& leaves) {
    const auto& node = nodes[index];
    float column;
    if (node.split()) {
        const float left = positionTree(nodes, positions, node.matchChild, depth + 1, leaves);
        const float right = positionTree(nodes, positions, node.otherChild, depth + 1, leaves);
        column = (left + right) * 0.5f;
    } else {
        column = static_cast<float>(leaves++);
    }
    positions[index] = {column, depth};
    return column;
}

void centeredText(ImDrawList& canvas, float x, float y, ImU32 color, const char* label) {
    canvas.AddText(ImVec2(x - ImGui::CalcTextSize(label).x * 0.5f, y), color, label);
}
} // namespace

void DecisionTreeView::drawTree() {
    const auto& nodes = experiment->tree.nodes();
    ImGui::TextWrapped("Select a node to inspect its split. True follows the shown category.");
    if (ImGui::BeginChild("TreeDiagram", ImVec2(0, 0), ImGuiChildFlags_Borders,
        ImGuiWindowFlags_HorizontalScrollbar)) {
        std::vector<GridPosition> positions(nodes.size());
        int leaves = 0;
        positionTree(nodes, positions, 0, 0, leaves);
        const auto deepest = std::ranges::max_element(positions, {}, &GridPosition::depth)->depth;

        const float availableWidth = ImGui::GetContentRegionAvail().x - 2.0f;
        const float fittedSize = availableWidth / (7.35f * static_cast<float>(leaves));
        const float fontSize = ImGui::GetFontSize();
        ImGui::PushFont(nullptr, std::clamp(fittedSize, std::min(14.0f, fontSize), fontSize));
        const float line = ImGui::GetTextLineHeight();
        const float nodeWidth = line * 6.85f;
        const float nodeHeight = line * 3.0f + 12.0f;
        const float rowHeight = nodeHeight + line * 1.85f;
        const float columnWidth = std::max(nodeWidth + line * 0.5f, availableWidth / static_cast<float>(leaves));
        const float canvasWidth = columnWidth * static_cast<float>(leaves);
        const float canvasHeight = static_cast<float>(deepest) * rowHeight + nodeHeight + 12.0f;
        const auto origin = ImGui::GetCursorScreenPos();
        const auto point = [&](std::size_t index) {
            const auto position = positions[index];
            return ImVec2(origin.x + (position.column + 0.5f) * columnWidth,
                origin.y + 6.0f + static_cast<float>(position.depth) * rowHeight);
        };
        const auto onPath = [&](std::size_t index) {
            return prediction && std::ranges::find(prediction->path, index) != prediction->path.end();
        };

        auto& canvas = *ImGui::GetWindowDrawList();
        const auto text = ImGui::GetColorU32(ImGuiCol_Text);
        const auto muted = ImGui::GetColorU32(ImGuiCol_TextDisabled);
        const auto accent = ImGui::GetColorU32(ImGuiCol_CheckMark);
        const auto border = ImGui::GetColorU32(ImGuiCol_Border);
        const auto drawBranch = [&](std::size_t parent, std::size_t child, const char* label) {
            const auto start = point(parent);
            const auto end = point(child);
            const float fork = start.y + nodeHeight + (rowHeight - nodeHeight) * 0.45f;
            const bool highlighted = onPath(child);
            const auto color = highlighted ? accent : muted;
            const float thickness = highlighted ? 2.5f : 1.0f;
            canvas.AddLine(ImVec2(start.x, start.y + nodeHeight), ImVec2(start.x, fork), color, thickness);
            canvas.AddLine(ImVec2(start.x, fork), ImVec2(end.x, fork), color, thickness);
            canvas.AddLine(ImVec2(end.x, fork), end, color, thickness);
            const float labelWidth = ImGui::CalcTextSize(label).x;
            canvas.AddText(ImVec2(end.x + (end.x < start.x ? -labelWidth - 5 : 5), fork - 1), color, label);
        };
        // Paint the active path last so its shared segments stay visible.
        for (const bool highlight : {false, true}) {
            for (std::size_t i = 0; i < nodes.size(); ++i) {
                const auto& node = nodes[i];
                if (!node.split()) continue;
                if (onPath(node.matchChild) == highlight) drawBranch(i, node.matchChild, "True");
                if (onPath(node.otherChild) == highlight) drawBranch(i, node.otherChild, "False");
            }
        }

        for (std::size_t i = 0; i < nodes.size(); ++i) {
            const auto& node = nodes[i];
            const auto top = point(i);
            const ImVec2 min(top.x - nodeWidth * 0.5f, top.y);
            const ImVec2 max(top.x + nodeWidth * 0.5f, top.y + nodeHeight);
            ImGui::SetCursorScreenPos(min);
            const auto id = std::to_string(i);
            ImGui::PushID(id.c_str());
            if (ImGui::InvisibleButton("Node", ImVec2(nodeWidth, nodeHeight), ImGuiButtonFlags_EnableNav)) {
                selectedNode = i;
                showGini = true;
            }
            const bool hovered = ImGui::IsItemHovered() || ImGui::IsItemFocused();
            const auto counts = node.analysis.counts;
            ImGui::SetItemTooltip("Training node %zu\n%zu Yes / %zu No\nGini %.6f", i + 1,
                counts.yes, counts.no, gini(counts));
            ImGui::PopID();

            const auto* split = node.split();
            const auto fill = hovered ? ImGui::GetColorU32(ImGuiCol_FrameBgHovered)
                : ImGui::GetColorU32(ImGuiCol_FrameBg);
            const auto titleColor = split ? text : (counts.majority() ? IM_COL32(120, 223, 186, 255)
                : IM_COL32(255, 164, 154, 255));
            canvas.AddRectFilled(min, max, fill, 6.0f);
            canvas.AddRect(min, max, onPath(i) || hovered ? accent : border, 6.0f);
            centeredText(canvas, top.x, top.y + 5, titleColor,
                split ? features[split->feature].name.data() : (counts.majority() ? "Play: Yes" : "Play: No"));
            const auto detail = split ? "= " + split->values() : (gini(counts) == 0.0 ? "Pure leaf" : "Majority leaf");
            centeredText(canvas, top.x, top.y + line + 5, text, detail.c_str());
            char tally[56];
            std::snprintf(tally, sizeof(tally), "%zu Yes  /  %zu No", counts.yes, counts.no);
            centeredText(canvas, top.x, top.y + line * 2 + 5, muted, tally);
        }
        ImGui::SetCursorScreenPos(origin);
        ImGui::Dummy(ImVec2(canvasWidth, canvasHeight));
        ImGui::PopFont();
    }
    ImGui::EndChild();
}
} // namespace decision_tree
