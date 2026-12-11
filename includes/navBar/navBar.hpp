#pragma once

enum class Screen {
    Home,
    Bayes,
    Search,
    Coloring,
    DecisionTree
};

class NavBar {
    public: NavBar();
    public: void draw();
    public: Screen getCurrentScreen() const noexcept;
    private: Screen currentScreen;
};
