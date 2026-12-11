#include <appLayout.hpp>
#include <imgui.h>
#include <navBar.hpp>
#include <bayes.hpp>

void AppLayout::draw(){
    this->navBar.draw();

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);

    constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration
        | ImGuiWindowFlags_NoMove
        | ImGuiWindowFlags_NoSavedSettings;

    if(ImGui::Begin("Workspace", nullptr, flags)) {
        switch (navBar.getCurrentScreen()) {
            case Screen::Home: this->home.draw(); break;
            case Screen::Bayes: this->bayes.draw(); break;
            case Screen::Search: this->search.draw(); break;
            case Screen::Coloring: this->coloringView.draw(); break;
            case Screen::DecisionTree: this->decisionTreeView.draw(); break;
        }
    }
    ImGui::End();
}
